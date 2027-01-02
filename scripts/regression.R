# CPP4R_REGRESSION_REPEATS=10 CPP4R_REGRESSION_TARGET_SECONDS=0.1 CPP4R_REGRESSION_MAX_MB=64 \
# CPP4R_REGRESSION_SUM_DOUBLE_INDEX=0 CPP4R_REGRESSION_SUM_DOUBLE_ITERATOR=0 \
# CPP4R_REGRESSION_SUM_INTEGER_INDEX=0 CPP4R_REGRESSION_SUM_INTEGER_ITERATOR=0 \
# CPP4R_REGRESSION_SUM_DOUBLE_ALTREP=1 CPP4R_REGRESSION_SUM_DOUBLE_ALTREP_REGIONS=1 \
# CPP4R_REGRESSION_SUM_INTEGER_ALTREP=0 CPP4R_REGRESSION_ADD_DOUBLE=0 \
# CPP4R_REGRESSION_GROW_DOUBLE=0 CPP4R_REGRESSION_GROW_DOUBLE_PREALLOCATED=0 \
# CPP4R_REGRESSION_MATRIX_COLUMNS=0 CPP4R_REGRESSION_MATRIX_ROWS=0 \
# CPP4R_REGRESSION_MATRIX_ADD=0 CPP4R_REGRESSION_LOGICAL_NEGATE=0 \
# CPP4R_REGRESSION_RAW_XOR=0 CPP4R_REGRESSION_STRINGS_GROW=0 \
# CPP4R_REGRESSION_STRINGS_ASSIGN=0 CPP4R_REGRESSION_PAIRLIST_TO_LIST=0 \
# CPP4R_REGRESSION_ORDERED_MAP_TO_LIST=0 CPP4R_REGRESSION_UNORDERED_MAP_TO_LIST=0 \
# CPP4R_REGRESSION_FIND_INTERVAL=0 CPP4R_REGRESSION_FIND_NAME=0 \
# CPP4R_REGRESSION_PROTECT_OBJECT=0 make regression

benchmark_cases <- data.frame(
  benchmark = c("sum_double_index", "sum_double_iterator", "sum_integer_index",
                "sum_integer_iterator", "sum_double_altrep", "sum_double_altrep_regions",
                "sum_integer_altrep",
                "add_double", "grow_double", "grow_double_preallocated",
                "matrix_columns", "matrix_rows", "matrix_add", "logical_negate",
                "raw_xor", "strings_grow", "strings_assign", "pairlist_to_list", "ordered_map_to_list",
                "unordered_map_to_list", "find_interval", "find_name", "protect_object"),
  symbol = c("sum_dbl_for_", "sum_dbl_foreach_", "sum_int_for_",
             "sum_int_foreach_", "sum_dbl_foreach_", "sum_dbl_regions_", "sum_int_foreach_",
             "add_vec_for_", "grow_", "grow_preallocated_", "col_sums_", "row_sums_",
             "matrix_add_", "negate_logical_", "raw_xor_", "grow_strings_", "assign_", "pairlist_to_list_",
             "ordered_map_to_list_", "unordered_map_to_list_", "findInterval2",
             "find_name_pos_", "protect_one_"),
  step = rep(c(1L, 2500L, 1L), c(10L, 3L, 10L)),
  size_basis = c("double_input", "double_input", "integer_input", "integer_input",
                 "dense_double_equivalent", "dense_double_equivalent",
                 "dense_integer_equivalent", "double_input",
                 "double_output", "double_output", rep("matrix_input", 3L), "logical_input",
                 "raw_input", "string_output", "string_output", "pairlist_nodes",
                 "map_output", "map_output", "double_input", "named_double_input",
                 "protection_operations")
)

benchmark_size <- function(case, n) {
  basis <- switch(case$size_basis,
    double_input =,
    double_output =,
    matrix_input =,
    dense_double_equivalent = numeric,
    integer_input =,
    dense_integer_equivalent = integer,
    logical_input = logical,
    raw_input = raw,
    string_output = function(n) sprintf("a%09d", seq_len(n)),
    pairlist_nodes = function(n) as.pairlist(vector("list", n)),
    # The map result contains a list of integer scalars and a double key per entry.
    map_output = function(n) list(as.list(seq_len(n)), numeric(n)),
    named_double_input = function(n) setNames(numeric(n), rep("key", n)),
    protection_operations = function(n) numeric(1L)
  )
  samples <- c(128L, 256L)
  bytes <- vapply(samples, function(n) as.numeric(object.size(basis(n))), 0)
  per_element <- diff(bytes) / diff(samples)
  overhead <- bytes[1L] - per_element * samples[1L]
  if (case$size_basis == "matrix_input") {
    overhead <- overhead + as.numeric(object.size(matrix(0))) - as.numeric(object.size(0))
  }
  data.frame(target_bytes = overhead + per_element * n, input_size = as.integer(n),
             estimated_object_bytes = overhead + per_element * n)
}

round_size <- function(n, step, limit) {
  magnitude <- 10^max(0, floor(log10(max(1, n))) - 2)
  rounded <- round(n / magnitude) * magnitude
  as.integer(max(step, min(limit, round(rounded / step) * step)))
}

calibrate_size <- function(case, measure, target_seconds, max_bytes) {
  footprint <- benchmark_size(case, c(0L, 1L))$estimated_object_bytes
  per_element <- diff(footprint)
  limit <- if (per_element == 0) .Machine$integer.max else
    min(.Machine$integer.max, floor((max_bytes - footprint[1L]) / per_element))
  limit <- floor(limit / case$step) * case$step
  if (limit < case$step) stop("Memory limit is too small for ", case$benchmark)
  size <- round_size(1e6, case$step, limit)
  sizes <- integer()
  timings <- numeric()
  for (attempt in seq_len(20L)) {
    seconds <- measure(size)
    if (!is.finite(seconds) || seconds < 0) stop("Invalid pilot timing for ", case$benchmark)
    sizes <- c(sizes, size)
    timings <- c(timings, seconds)
    message(sprintf("  pilot %d: n=%s, median %.6f s/call (goal %.3f s)",
                    attempt, format(size, big.mark = ",", scientific = FALSE),
                    seconds, target_seconds))
    if (seconds >= 0.95 * target_seconds && seconds <= 1.05 * target_seconds) break
    lower <- sizes[timings < target_seconds]
    upper <- sizes[timings > target_seconds]
    gaps <- outer(lower, upper, function(lo, hi) hi - lo)
    gaps[gaps <= 0] <- Inf
    if (length(gaps) && any(is.finite(gaps))) {
      pair <- arrayInd(which.min(gaps), dim(gaps))
      lo <- lower[pair[1L]]
      hi <- upper[pair[2L]]
      midpoint <- lo + (hi - lo) / 2
      next_size <- round_size(midpoint, case$step, limit)
      if (next_size <= lo || next_size >= hi || next_size %in% sizes) {
        next_size <- round(midpoint / case$step) * case$step
      }
      if (next_size <= lo || next_size >= hi) break
    } else {
      next_size <- round_size(size * min(20, target_seconds / max(seconds, 0.001)),
                              case$step, limit)
    }
    if (next_size %in% sizes) break
    size <- next_size
  }
  best <- which.min(abs(timings - target_seconds))
  size <- sizes[best]
  seconds <- timings[best]
  if (limit %in% sizes && all(timings < 0.95 * target_seconds)) {
    message("  size cap reached; this fixed test will run below the time goal")
  } else if (seconds < 0.95 * target_seconds || seconds > 1.05 * target_seconds) {
    message("  calibration stopped outside the 5% goal range; keeping the closest measured size")
  }
  benchmark_size(case, size)
}

make_benchmark <- function(name, n, f) {
  set.seed(123)
  switch(name,
    sum_double_index =,
    sum_double_iterator = { x <- runif(n); function() f(x) },
    sum_integer_index =,
    sum_integer_iterator = { x <- sample.int(1000L, n, replace = TRUE); function() f(x) },
    # Fresh compact sequences prevent one call's materialization affecting the next.
    sum_double_altrep =,
    sum_double_altrep_regions = function() f(as.double(seq_len(n))),
    sum_integer_altrep = function() f(seq_len(n)),
    add_double = { x <- runif(n); function() f(x, 1) },
    grow_double =,
    grow_double_preallocated = function() f(n),
    matrix_columns =,
    matrix_rows = { x <- matrix(runif(n), nrow = 2500L); function() f(x) },
    matrix_add = { x <- matrix(runif(n), nrow = 2500L); function() f(x, x) },
    logical_negate = { x <- sample(c(FALSE, TRUE, NA), n, replace = TRUE); function() f(x) },
    raw_xor = {
      x <- rep(as.raw(0:255), length.out = n)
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
    protect_object = { x <- numeric(1L); function() f(x, n) },
    stop("Unknown benchmark: ", name)
  )
}

reference_kernel <- function(name) {
  switch(name,
    sum_double_index =, sum_double_iterator =,
    sum_integer_index =, sum_integer_iterator =,
    sum_double_altrep =, sum_double_altrep_regions =,
    sum_integer_altrep = function(x) sum(as.double(x)),
    add_double = function(x, num) x + num,
    grow_double =, grow_double_preallocated = function(n) as.double(seq_len(n) - 1L),
    matrix_columns = function(x) colSums(x),
    matrix_rows = function(x) rowSums(x),
    matrix_add = function(x, y) x + y,
    logical_negate = function(x) !x,
    raw_xor = function(x, mask) as.raw(bitwXor(as.integer(x), as.integer(mask))),
    strings_grow =, strings_assign = function(n, seed) {
      set.seed(seed)
      vapply(seq_len(n), function(i) {
        paste0(letters[floor(26 * runif(10)) + 1L], collapse = "")
      }, "")
    },
    pairlist_to_list = function(x) as.list(x),
    ordered_map_to_list =, unordered_map_to_list = function(x) {
      keys <- sort(unique(x))
      counts <- tabulate(match(x, keys), length(keys))
      setNames(as.list(counts), as.character(keys))
    },
    find_interval = function(x, breaks) findInterval(x, breaks),
    find_name = function(x, name) match(name, names(x), nomatch = -1L),
    protect_object = function(x, n) invisible(NULL),
    stop("No reference for benchmark: ", name)
  )
}

validate_benchmark <- function(build, case) {
  ns <- loadNamespace(build$package, lib.loc = build$library)
  f <- getExportedValue(ns, case$symbol)
  n <- if (case$step > 1L) 2L * case$step else 32L
  actual_call <- make_benchmark(case$benchmark, n, f)
  actual <- actual_call()
  actual_seed <- if (startsWith(case$benchmark, "strings_")) .Random.seed else NULL
  # Calling twice also catches kernels that mutate their input.
  repeated <- actual_call()
  expected <- make_benchmark(case$benchmark, n, reference_kernel(case$benchmark))()
  expected_seed <- if (startsWith(case$benchmark, "strings_")) .Random.seed else NULL
  if (case$benchmark == "unordered_map_to_list") {
    actual <- actual[order(names(actual))]
    repeated <- repeated[order(names(repeated))]
    expected <- expected[order(names(expected))]
  }
  for (result in list(actual, repeated)) {
    difference <- all.equal(result, expected, tolerance = 1e-12, check.attributes = TRUE)
    if (!isTRUE(difference)) {
      stop(case$benchmark, " (", build$package, "): ", paste(difference, collapse = "; "))
    }
  }
  if (!identical(actual_seed, expected_seed)) {
    stop(case$benchmark, " (", build$package, "): RNG state differs from reference")
  }
  if (case$benchmark == "sum_double_altrep_regions") {
    for (x in list(numeric(), c(1, -3, 7), c(1, NA_real_), c(1, NaN),
                   as.double(seq_len(1025L)))) {
      if (!isTRUE(all.equal(f(x), sum(x), tolerance = 1e-12))) {
        stop(case$benchmark, " (", build$package, "): region sum mismatch")
      }
    }
  }
  if (startsWith(case$benchmark, "strings_")) {
    for (size in c(0L, 1L, 33L)) {
      result <- f(size, 123L)
      seed <- .Random.seed
      reference <- reference_kernel(case$benchmark)(size, 123L)
      if (!identical(result, reference) || !identical(seed, .Random.seed)) {
        stop(case$benchmark, " (", build$package, "): mismatch at n = ", size)
      }
    }
  }
  TRUE
}

measure_call <- function(call) {
  start <- as.numeric(Sys.time())
  call()
  as.numeric(Sys.time()) - start
}

timing_orders <- function(runs) {
  # Each four-round block balances both positions and adjacent variant pairs.
  square <- rbind(c(1L, 2L, 4L, 3L), c(2L, 3L, 1L, 4L),
                  c(3L, 4L, 2L, 1L), c(4L, 1L, 3L, 2L))
  blocks <- lapply(seq_len(ceiling(runs / 4L)), function(i) {
    block <- square[sample.int(4L), , drop = FALSE]
    block[] <- sample.int(4L)[block]
    block
  })
  do.call(rbind, blocks)[seq_len(runs), , drop = FALSE]
}

timing_state <- new.env(parent = emptyenv())

prepare_timing <- function(build, case, size) {
  timing_state$call <- NULL
  gc()
  ns <- loadNamespace(build$package, lib.loc = build$library)
  f <- getExportedValue(ns, case$symbol)
  timing_state$call <- make_benchmark(case$benchmark, size, f)
  timing_state$call()
  gc()
  invisible(NULL)
}

time_prepared <- function() {
  gc()
  measure_call(timing_state$call)
}

run_timing_workers <- function(builds, case, runs, target_seconds, max_bytes) {
  checkout <- match("cpp4r_current", names(builds))
  stopifnot(length(builds) == 4L, !is.na(checkout))
  workers <- parallel::makePSOCKcluster(length(builds))
  on.exit(parallel::stopCluster(workers))
  parallel::clusterCall(workers, source, "scripts/regression.R")

  orders <- timing_orders(max(4L, runs))
  prepared_size <- NA_integer_
  prepare_workers <- function(size) {
    for (variant in orders[1L, ]) {
      parallel::clusterCall(workers[variant], prepare_timing, builds[[variant]], case, size)
    }
  }
  time_variant <- function(variant) {
    parallel::clusterCall(workers[variant], time_prepared)[[1L]]
  }
  tier <- calibrate_size(case, function(size) {
    prepare_workers(size)
    prepared_size <<- size
    # Use a balanced block, but only checkout timings determine the input size.
    checkout_seconds <- vapply(seq_len(4L), function(round) {
      indices <- orders[round, ]
      vapply(indices, time_variant, 0)[match(checkout, indices)]
    }, 0)
    median(checkout_seconds)
  }, target_seconds, max_bytes)
  size <- tier$input_size
  bytes <- tier$estimated_object_bytes
  object_size <- if (bytes < 1e6) sprintf("%.0f bytes", bytes) else
    sprintf("%.2f MB", bytes / 1e6)
  message(sprintf("  fixed test: n=%s %s; estimated object %s",
                  format(size, big.mark = ",", scientific = FALSE),
                  if (case$benchmark == "protect_object") "operations" else "elements",
                  object_size))
  if (size != prepared_size) prepare_workers(size)
  rounds <- lapply(seq_len(runs), function(round) {
    indices <- orders[round, ]
    seconds <- vapply(indices, function(variant) {
      elapsed <- time_variant(variant)
      message(sprintf("  round %d/%d | %-14s | %.6f s/call",
                      round, runs, names(builds)[variant], elapsed))
      elapsed
    }, 0)
    data.frame(variant = names(builds)[indices], variant_order = seq_along(indices),
               repetition = round, seconds = seconds)
    })
    timing <- do.call(rbind, rounds)
    checkout_median <- median(timing$seconds[timing$variant == "cpp4r_current"])
    message(sprintf("  measured checkout median: %.6f s/call (goal %.3f s)",
                    checkout_median, target_seconds))
    list(tier = tier, timing = timing)
}

regression_worker <- function(build, case, phase, sizes, runs, profile) {
  if (phase == "validate") {
    return(vapply(seq_len(nrow(case)), function(i) validate_benchmark(build, case[i, ]),
                  logical(1)))
  }
  ns <- loadNamespace(build$package, lib.loc = build$library)
  f <- getExportedValue(ns, case$symbol)
  warm <- make_benchmark(case$benchmark, max(32L, case$step), f)
  warm()
  rm(warm)
  source("scripts/regression-memory.R", local = TRUE)
  profile <- get(profile)
  lapply(sizes, function(n) {
    call <- make_benchmark(case$benchmark, n, f)
    do.call(rbind, replicate(runs, profile(call), simplify = FALSE))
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

build_bench <- function(lib, dependency, package) {
  locations <- if (dependency == "cpp4r") lib else .libPaths()
  dependency_path <- find.package(dependency, lib.loc = locations, quiet = TRUE)
  if (!length(dependency_path)) {
    stop("Install '", dependency, "' to run regression")
  }
  version <- as.character(packageVersion(dependency, lib.loc = dirname(dependency_path)))
  message("Building ", package, " against ", dependency, " ", version, " at ", dependency_path)
  src <- tempfile("benchmark-source-", tmpdir = dirname(lib))
  dir.create(src)
  stopifnot(file.copy(package, src, recursive = TRUE))

  # The child installer resolves LinkingTo using the library for this variant first.
  old <- Sys.getenv("R_LIBS", unset = NA_character_)
  on.exit(if (is.na(old)) Sys.unsetenv("R_LIBS") else Sys.setenv(R_LIBS = old))
  Sys.setenv(R_LIBS = paste(unique(c(lib, .libPaths())), collapse = .Platform$path.sep))
  run_r(c("CMD", "INSTALL", "--preclean", "--no-multiarch", "-l", shQuote(lib),
          shQuote(file.path(src, package))))
  list(version = version, package = package, library = lib)
}

read_count <- function(name, default) {
  value <- suppressWarnings(as.numeric(Sys.getenv(name, default)))
  if (!is.finite(value) || value < 1 || value != floor(value) ||
      value > .Machine$integer.max) {
    stop(name, " must be a positive integer")
  }
  as.integer(value)
}

read_positive <- function(name, default) {
  value <- suppressWarnings(as.numeric(Sys.getenv(name, default)))
  if (!is.finite(value) || value <= 0) stop(name, " must be a positive number")
  value
}

select_benchmarks <- function(cases) {
  keys <- paste0("CPP4R_REGRESSION_", toupper(cases$benchmark))
  values <- Sys.getenv(keys, unset = "1")
  invalid <- !values %in% c("0", "1")
  if (any(invalid)) stop(paste(keys[invalid], collapse = ", "), " must be 0 or 1")
  enabled <- values == "1"
  if (!any(enabled)) stop("No benchmarks enabled; set a benchmark switch to 1 or unset it")
  cases[enabled, , drop = FALSE]
}

main <- function() {
  runs <- read_count("CPP4R_REGRESSION_REPEATS", "100")
  target_seconds <- read_positive("CPP4R_REGRESSION_TARGET_SECONDS", "0.25")
  memory_runs <- read_count("CPP4R_REGRESSION_MEMORY_RUNS", "1")
  order_seed <- read_count("CPP4R_REGRESSION_ORDER_SEED", "2026")
  cases <- select_benchmarks(benchmark_cases)
  max_bytes <- read_positive("CPP4R_REGRESSION_MAX_MB", "2500") * 1e6
  
  sources <- c("scripts/regression.R", "scripts/regression-memory.R",
               "cpp4rbench/src/benchmarks.cpp", "cpp4rbench/src/cpp4r.cpp",
               "cpp11bench/src/benchmarks.cpp", "cpp11bench/src/cpp11.cpp",
               "Rcppbench/src/benchmarks.cpp", "Rcppbench/src/RcppExports.cpp",
               list.files("inst/include", full.names = TRUE, recursive = TRUE))
  source_checksums <- tools::md5sum(sources)
  work <- tempfile("cpp4r-regression-")
  dir.create(work)
  on.exit(unlink(work, recursive = TRUE))

  libs <- setNames(file.path(work, c("current", "cran", "cpp11", "Rcpp")),
                   c("current", "cran", "cpp11", "Rcpp"))
  for (lib in libs) dir.create(lib)
  run_r(c("CMD", "INSTALL", "--no-multiarch", "-l", shQuote(libs[["current"]]), "."))
  repo <- Sys.getenv("CPP4R_REGRESSION_CRAN", "https://cloud.r-project.org")
  utils::install.packages("cpp4r", lib = libs[["cran"]], repos = repo, type = "source")
  if (!dir.exists(file.path(libs[["cran"]], "cpp4r", "include"))) {
    stop("Could not install cpp4r from ", repo)
  }
  builds <- list(
    cpp4r_current = build_bench(libs[["current"]], "cpp4r", "cpp4rbench"),
    cpp4r_cran = build_bench(libs[["cran"]], "cpp4r", "cpp4rbench"),
    cpp11 = build_bench(libs[["cpp11"]], "cpp11", "cpp11bench"),
    Rcpp = build_bench(libs[["Rcpp"]], "Rcpp", "Rcppbench")
  )

  message("Checking enabled benchmarks against a reference before measuring")
  for (build in builds) run_worker(build, cases, "validate", integer())

  records <- list()
  message(sprintf("Timing %d fixed workloads: %d rounds, goal %.3f s/call on checkout, ",
                  nrow(cases), runs, target_seconds),
          sprintf("estimated object cap %.1f MB", max_bytes / 1e6))
  set.seed(order_seed)
  for (j in seq_len(nrow(cases))) {
    case <- cases[j, ]
    message(sprintf("[%d/%d] %s", j, nrow(cases), case$benchmark))
    measured <- run_timing_workers(builds, case, runs, target_seconds, max_bytes)
    tier <- measured$tier
    size <- tier$input_size
    times <- measured$timing
    memory_order <- sample(names(builds))
    for (variant in memory_order) {
      build <- builds[[variant]]
      message("  memory | ", variant, " | ", memory_runs, " trial(s)")
      alloc <- run_worker(build, case, "memory", size, memory_runs, "profile_allocations")
      rss <- run_worker(build, case, "memory", size, memory_runs, "profile_rss")
      timing <- times[times$variant == variant, ]
      elapsed <- timing["seconds"]
      memory <- cbind(alloc[[1L]], rss[[1L]])
      records[[length(records) + 1L]] <- data.frame(
          benchmark = case$benchmark, variant = variant, version = build$version,
          variant_order = c(timing$variant_order, rep(match(variant, memory_order), memory_runs)),
          size_basis = case$size_basis, as.list(tier),
          measurement = rep(c("timing", "memory"), c(runs, memory_runs)),
          repetition = c(timing$repetition, seq_len(memory_runs)),
          rbind(elapsed, elapsed[rep(NA_integer_, memory_runs), , drop = FALSE]),
          rbind(matrix(NA_real_, runs, ncol(memory), dimnames = list(NULL, colnames(memory))),
                memory)
        )
    }
  }
  output <- commandArgs(trailingOnly = TRUE)[1L]
  result <- do.call(rbind, records)
  config <- function(key) {
    system2(file.path(R.home("bin"), "R"), c("CMD", "config", key), stdout = TRUE)
  }
  compiler_keys <- c("CXX", "CXXFLAGS", "CXX20", "CXX20FLAGS")
  attr(result, "metadata") <- list(
    timestamp = format(Sys.time(), tz = "UTC", usetz = TRUE),
    R = R.version.string, platform = R.version$platform, system = Sys.info(),
    compiler = c(setNames(lapply(compiler_keys, config), compiler_keys),
                 as.list(Sys.getenv(c("PKG_CXXFLAGS", "R_MAKEVARS_USER")))),
    sources = source_checksums,
    timing_design = "interleaved",
    timing_target_seconds = target_seconds,
    timing_unit = "single_call",
    sizing_variant = "cpp4r_current",
    max_object_bytes = max_bytes,
    order_seed = order_seed
  )
  saveRDS(result, output, compress = "xz")
  message("Wrote ", output)
}

if (sys.nframe() == 0L) main()
