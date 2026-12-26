benchmark_cases <- data.frame(
  benchmark = c("sum_double_index", "sum_double_iterator", "sum_integer_index",
                "sum_integer_iterator", "sum_double_altrep", "sum_integer_altrep",
                "add_double", "grow_double", "grow_double_preallocated",
                "matrix_columns", "matrix_rows", "matrix_add", "logical_negate",
                "raw_xor", "strings_grow", "strings_assign", "pairlist_to_list", "ordered_map_to_list",
                "unordered_map_to_list", "find_interval", "find_name", "protect_object"),
  symbol = c("sum_dbl_for_", "sum_dbl_foreach_", "sum_int_for_",
             "sum_int_foreach_", "sum_dbl_foreach_", "sum_int_foreach_",
             "add_vec_for_", "grow_", "grow_preallocated_", "col_sums_", "row_sums_",
             "matrix_add_", "negate_logical_", "raw_xor_", "grow_strings_", "assign_", "pairlist_to_list_",
             "ordered_map_to_list_", "unordered_map_to_list_", "findInterval2",
             "find_name_pos_", "protect_one_"),
  step = rep(c(1L, 2500L, 1L), c(9L, 3L, 10L)),
  max_size = c(rep(120e6, 9), rep(75e6, 4), 120e6, 2e6, 2e6,
               4e6, 1e6, 1e6, 50e6, 50e6, 50e6)
)

make_benchmark <- function(name, n, f) {
  set.seed(123)
  switch(name,
    sum_double_index =,
    sum_double_iterator = { x <- runif(n); function() f(x) },
    sum_integer_index =,
    sum_integer_iterator = { x <- sample.int(1000L, n, replace = TRUE); function() f(x) },
    # Fresh compact sequences prevent one call's materialization affecting the next.
    sum_double_altrep = function() f(as.double(seq_len(n))),
    sum_integer_altrep = function() f(seq_len(n)),
    add_double = { x <- runif(n); function() f(x, 1) },
    grow_double =,
    grow_double_preallocated = function() f(n),
    matrix_columns =,
    matrix_rows = { x <- matrix(runif(n), nrow = 2500L); function() f(x) },
    matrix_add = { x <- matrix(runif(n), nrow = 2500L); function() f(x, x) },
    logical_negate = { x <- sample(c(FALSE, TRUE, NA), n, replace = TRUE); function() f(x) },
    raw_xor = {
      x <- as.raw(sample.int(256L, n, replace = TRUE) - 1L)
      mask <- as.raw(255L)
      function() f(x, mask)
    },
    strings_grow =,
    strings_assign = function() f(n, 123L),
    pairlist_to_list = { x <- as.pairlist(rep(list(1L), n)); function() f(x) },
    ordered_map_to_list =,
    unordered_map_to_list = { x <- runif(n); function() f(x) },
    find_interval = {
      x <- runif(n)
      breaks <- seq(0, 1, length.out = 101L)
      function() f(x, breaks)
    },
    find_name = {
      x <- runif(n)
      names(x) <- rep("key", n)
      names(x)[n] <- "target"
      function() f(x, "target")
    },
    protect_object = { x <- 1; function() f(x, n) },
    stop("Unknown benchmark: ", name)
  )
}

measure_call <- function(call) {
  start <- proc.time()[["elapsed"]]
  call()
  proc.time()[["elapsed"]] - start
}

calibrate <- function(case, f, targets) {
  step <- case$step
  limit <- floor(case$max_size / step) * step
  sizes <- times <- numeric()
  probe <- function(n) {
    call <- make_benchmark(case$benchmark, n, f)
    median(replicate(3L, {
      gc()
      measure_call(call)
    }))
  }
  size <- min(limit, ceiling(10000 / step) * step)
  lapply(targets, function(target) {
    for (i in seq_len(10L)) {
      if (!size %in% sizes) {
        sizes <<- c(sizes, size)
        times <<- c(times, probe(size))
      }
      best <- which.min(abs(times - target))
      elapsed <- times[[best]]
      if (abs(elapsed - target) <= 0.15 * target) break
      factor <- min(8, max(0.25, target / max(elapsed, 0.001)))
      size <- max(step, min(limit, round(sizes[[best]] * factor / step) * step))
      if (size %in% sizes) break
    }
    list(input_size = as.integer(sizes[[best]]), calibration_seconds = times[[best]])
  })
}

regression_worker <- function(build, case, phase, sizes, runs, profile = NULL) {
  if (!is.null(build$dll)) {
    dll <- dyn.load(build$dll)
    symbol <- getNativeSymbolInfo(paste0("reg_", case$symbol), PACKAGE = dll)
    f <- function(...) .Call(symbol, ...)
  } else {
    ns <- loadNamespace(build$package, lib.loc = build$library)
    f <- getExportedValue(ns, case$symbol)
  }
  warm <- make_benchmark(case$benchmark, max(32L, case$step), f)
  warm()
  rm(warm)
  if (phase == "calibration") return(calibrate(case, f, sizes))
  if (phase == "memory") {
    source("scripts/regression-memory.R", local = TRUE)
    profile <- get(profile)
  }
  lapply(sizes, function(n) {
    call <- make_benchmark(case$benchmark, n, f)
    if (phase == "memory") {
      do.call(rbind, replicate(runs, profile(call), simplify = FALSE))
    } else {
      gc()
      replicate(runs, measure_call(call))
    }
  })
}

run_worker <- function(build, case, phase, sizes, runs = 1L, profile = NULL) {
  worker <- parallel::makePSOCKcluster(1L)
  on.exit(parallel::stopCluster(worker))
  parallel::clusterCall(worker, function(build, case, phase, sizes, runs, profile) {
    source("scripts/regression.R")
    regression_worker(build, case, phase, sizes, runs, profile)
  }, build, case, phase, sizes, runs, profile)[[1L]]
}

run_r <- function(args) {
  status <- system2(file.path(R.home("bin"), "R"), args)
  if (status != 0L) stop("R ", paste(args, collapse = " "), " failed")
}

build_cpp4r <- function(work, name, headers, version) {
  force(version)
  path <- file.path(work, name)
  dir.create(path)
  source <- "regression-cpp4r.cpp"
  stopifnot(file.copy(file.path("scripts", source), path))
  flags <- paste0("-I", shQuote(normalizePath(headers)), " -I",
                  shQuote(normalizePath("cpp4rtest/src")))
  old <- setwd(path)
  on.exit(setwd(old), add = TRUE)
  old_flags <- Sys.getenv("PKG_CPPFLAGS", unset = NA_character_)
  on.exit(if (is.na(old_flags)) Sys.unsetenv("PKG_CPPFLAGS") else
    Sys.setenv(PKG_CPPFLAGS = old_flags), add = TRUE)
  Sys.setenv(PKG_CPPFLAGS = flags)
  run_r(c("CMD", "SHLIB", source))
  list(version = version, dll = file.path(path, paste0("regression-cpp4r", .Platform$dynlib.ext)))
}

build_side <- function(work, dependency, package) {
  if (!requireNamespace(dependency, quietly = TRUE)) {
    stop("Install '", dependency, "' to run regression")
  }
  path <- file.path(work, package)
  lib <- file.path(work, paste0(package, "-library"))
  dir.create(lib)
  stopifnot(file.copy(package, work, recursive = TRUE))
  run_r(c("CMD", "INSTALL", "--preclean", "--no-multiarch", "-l", shQuote(lib), shQuote(path)))
  list(version = as.character(packageVersion(dependency)), package = package, library = lib)
}

read_count <- function(name, default) {
  value <- suppressWarnings(as.numeric(Sys.getenv(name, default)))
  if (!is.finite(value) || value < 1 || value != floor(value) ||
      value > .Machine$integer.max) {
    stop(name, " must be a positive integer")
  }
  as.integer(value)
}

main <- function() {
  runs <- read_count("CPP4R_REGRESSION_REPEATS", "100")
  memory_runs <- read_count("CPP4R_REGRESSION_MEMORY_RUNS", "1")
  cases <- benchmark_cases
  if (nzchar(Sys.getenv("CPP4R_REGRESSION_MAX_SIZE"))) {
    max_size <- read_count("CPP4R_REGRESSION_MAX_SIZE", "")
    if (max_size < max(cases$step)) stop("CPP4R_REGRESSION_MAX_SIZE must be at least 2500")
    cases$max_size <- max_size
  }
  targets <- (1:5) / 10
  work <- tempfile("cpp4r-regression-")
  dir.create(work)
  on.exit(unlink(work, recursive = TRUE))

  cran <- file.path(work, "cran-library")
  dir.create(cran)
  repo <- Sys.getenv("CPP4R_REGRESSION_CRAN", "https://cloud.r-project.org")
  utils::install.packages("cpp4r", lib = cran, repos = repo, type = "source")
  cran_headers <- file.path(cran, "cpp4r", "include")
  if (!dir.exists(cran_headers)) stop("Could not install cpp4r from ", repo)
  builds <- list(
    cpp4r_current = build_cpp4r(work, "current", "inst/include",
                              read.dcf("DESCRIPTION", fields = "Version")[[1L]]),
    cpp4r_cran = build_cpp4r(work, "cran", cran_headers,
                           as.character(packageVersion("cpp4r", lib.loc = cran))),
    cpp11 = build_side(work, "cpp11", "cpp11test"),
    Rcpp = build_side(work, "Rcpp", "Rcpptest")
  )

  records <- list()
  for (j in seq_len(nrow(cases))) {
    case <- cases[j, ]
    calibrated <- run_worker(builds$cpp4r_current, case, "calibration", targets)
    sizes <- vapply(calibrated, `[[`, 0L, "input_size")
    pilots <- vapply(calibrated, `[[`, 0, "calibration_seconds")
    message(case$benchmark, ": sizes ", paste(sizes, collapse = ", "),
            " (current pilot seconds: ", paste(pilots, collapse = ", "), ")")
    for (variant in names(builds)) {
      build <- builds[[variant]]
      times <- run_worker(build, case, "timing", sizes, runs)
      alloc <- run_worker(build, case, "memory", sizes, memory_runs, "profile_allocations")
      rss <- run_worker(build, case, "memory", sizes, memory_runs, "profile_rss")
      for (i in seq_along(targets)) {
        memory <- cbind(alloc[[i]], rss[[i]])
        records[[length(records) + 1L]] <- data.frame(
          benchmark = case$benchmark, variant = variant, version = build$version,
          target_seconds = targets[i], input_size = sizes[i], calibration_seconds = pilots[i],
          measurement = rep(c("timing", "memory"), c(runs, memory_runs)),
          repetition = c(seq_len(runs), seq_len(memory_runs)),
          seconds = c(times[[i]], rep(NA_real_, memory_runs)),
          rbind(matrix(NA_real_, runs, ncol(memory), dimnames = list(NULL, colnames(memory))),
                memory)
        )
      }
    }
  }
  output <- tempfile("benchmark-", tmpdir = "regression", fileext = ".csv")
  write.csv(do.call(rbind, records), output, row.names = FALSE)
  message("Wrote ", output)
}

if (sys.nframe() == 0L) main()
