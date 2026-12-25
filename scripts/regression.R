# `make regression` remeasures the headers from the commit that last updated
# baseline.csv. Set CPP4R_REGRESSION_REF to compare with another Git revision.
# CPP4R_REGRESSION_UPDATE=1 saves a new baseline; commit it with its headers.

local({
  work <- tempfile("cpp4r-regression-")
  dir.create(work)
  on.exit(unlink(work, recursive = TRUE))

  results_file <- "regression/results.csv"
  baseline_file <- "regression/baseline.csv"
  update <- !file.exists(baseline_file) ||
    identical(Sys.getenv("CPP4R_REGRESSION_UPDATE"), "1")
  side_packages <- c(cpp11 = "cpp11test", Rcpp = "Rcpptest")
  for (dep in names(side_packages)) {
    if (!requireNamespace(dep, quietly = TRUE)) stop("Install '", dep, "' to run regression")
  }
  sources <- c(current = "inst/include")
  if (!update) {
    ref <- Sys.getenv("CPP4R_REGRESSION_REF")
    if (!nzchar(ref)) {
      ref <- system2("git", c("log", "-1", "--format=%H", "--", baseline_file),
                     stdout = TRUE)
    }
    if (length(ref) != 1L || !nzchar(ref) || startsWith(ref, "-")) {
      stop("Set CPP4R_REGRESSION_REF to a baseline Git revision")
    }
    message("Remeasuring baseline headers from ", ref)
    archive <- file.path(work, "baseline.tar")
    if (system2("git", c("archive", "--format=tar", shQuote(ref),
                        "inst/include", "cpp4rtest"),
                stdout = archive) != 0L) {
      stop("Could not extract baseline headers and test harness")
    }
    utils::untar(archive, exdir = work)
    sources["baseline"] <- file.path(work, "inst/include")
  }

  current_src <- file.path(work, "current-src")
  dir.create(current_src)
  # The current harness can exercise new header APIs without requiring them in
  # the baseline build. Both are timed with the same R workloads below.
  if (!file.copy("cpp4rtest", current_src, recursive = TRUE)) {
    stop("Could not copy cpp4rtest")
  }
  harnesses <- c(current = file.path(current_src, "cpp4rtest"),
                 baseline = file.path(work, "cpp4rtest"))
  packages <- c(setNames(rep("cpp4rtest", length(sources)), names(sources)), side_packages)
  libs <- setNames(file.path(work, names(packages)), names(packages))
  install <- function(path, lib) {
    dir.create(lib)
    status <- system2(
      file.path(R.home("bin"), "R"),
      c("CMD", "INSTALL", "--preclean", "--no-multiarch",
        "-l", shQuote(lib), shQuote(path))
    )
    if (status != 0L) stop("Could not build ", basename(path))
  }
  for (variant in names(sources)) {
    package <- harnesses[[variant]]
    vendor <- file.path(package, "src", "vendor")
    unlink(vendor, recursive = TRUE)
    dir.create(vendor)
    headers <- list.files(sources[[variant]], full.names = TRUE)
    if (!length(headers) || !all(file.copy(headers, vendor, recursive = TRUE))) {
      stop("Could not copy cpp4r headers")
    }

    install(package, libs[[variant]])
  }
  for (variant in names(side_packages)) {
    path <- side_packages[[variant]]
    if (!file.copy(path, work, recursive = TRUE)) stop("Could not copy ", path)
    install(file.path(work, path), libs[[variant]])
  }

  # Input sizes (or repetitions for fixed-work functions) are chosen so that
  # each benchmark call takes roughly 0.1 seconds on the baseline machine.
  input_sizes <- c(
    sum_double_index = 85000000L, sum_double_iterator = 80000000L,
    sum_integer_index = 90000000L, sum_integer_iterator = 92000000L,
    add_double = 40000000L, grow_double = 17000000L,
    matrix_columns = 35000000L, matrix_rows = 17000000L, matrix_add = 20000000L,
    complex_sum = 500000L, complex_add = 100000L, grow_complex = 500000L,
    logical_negate = 14000000L, raw_xor = 90000000L,
    strings_grow = 240000L, strings_assign = 180000L,
    pairlist_to_list = 4000000L, list_of_strings = 43000L, named_list = 7000L,
    ordered_map_to_list = 130000L, unordered_map_to_list = 220000L,
    data_frame = 39000L, find_interval = 2800000L, find_name = 25000000L,
    environment_get = 65000L, protect_object = 1100000L,
    external_pointer = 210000L, weak_reference = 50000L
  )
  complex_cases <- c("complex_sum", "complex_add", "grow_complex")
  variants_for <- function(name) {
    if (name %in% complex_cases) setdiff(names(packages), "cpp11") else names(packages)
  }
  # Matrices keep 2500 rows and vary the number of columns.
  matrix_for <- function(size) {
    ncol <- max(1L, size %/% 2500L)
    matrix(runif(2500L * ncol), nrow = 2500L, ncol = ncol)
  }

  # Only keep the current benchmark's inputs alive.
  make_benchmark <- function(name, n) {
    repeat_call <- function(reps, f) {
      function() for (i in seq_len(reps)) f()
    }
    switch(name,
      sum_double_index = { x <- runif(n); function() sum_dbl_for_(x) },
      sum_double_iterator = { x <- runif(n); function() sum_dbl_foreach_(x) },
      sum_integer_index = { x <- sample.int(1000L, n, replace = TRUE); function() sum_int_for_(x) },
      sum_integer_iterator = { x <- sample.int(1000L, n, replace = TRUE); function() sum_int_foreach_(x) },
      add_double = { x <- runif(n); function() add_vec_for_(x, 1) },
      grow_double = function() grow_(n),
      matrix_columns = { x <- matrix_for(n); function() col_sums_(x) },
      matrix_rows = { x <- matrix_for(n); function() row_sums_(x) },
      matrix_add = { x <- matrix_for(n); function() matrix_add_(x, x) },
      complex_sum = { x <- complex(real = runif(n), imaginary = runif(n)); function() sum_cplx_foreach_(x) },
      complex_add = { x <- complex(real = runif(n), imaginary = runif(n)); function() complex_add_(x, x) },
      grow_complex = function() grow_cplx_(n),
      logical_negate = {
        x <- sample(c(FALSE, TRUE), n, replace = TRUE)
        function() negate_logical_(x)
      },
      raw_xor = { x <- as.raw(sample.int(256L, n, replace = TRUE) - 1L); function() raw_xor_(x, as.raw(255L)) },
      strings_grow = function() grow_strings_(n, 123L),
      strings_assign = function() assign_(n, 123L),
      pairlist_to_list = {
        x <- as.pairlist(rep(list(1L), n))
        function() pairlist_to_list_(x)
      },
      list_of_strings = repeat_call(n, list_of_strings_),
      named_list = repeat_call(n, named_list_push_back_),
      ordered_map_to_list = { x <- runif(n); function() ordered_map_to_list_(x) },
      unordered_map_to_list = { x <- runif(n); function() unordered_map_to_list_(x) },
      data_frame = repeat_call(n, data_frame_),
      find_interval = {
        x <- runif(n)
        breaks <- seq(0, 1, length.out = 101L)
        function() findInterval2(x, breaks)
      },
      find_name = {
        x <- runif(n)
        names(x) <- rep("key", n)
        names(x)[n] <- "target"
        function() find_name_pos_(x, "target")
      },
      environment_get = {
        env <- new.env(); env$value <- 123L
        repeat_call(n, function() env_get_int_(env, "value"))
      },
      protect_object = { x <- 1; function() protect_one_(x, n) },
      external_pointer = repeat_call(n, nullable_extptr_1),
      weak_reference = {
        env <- new.env()
        repeat_call(n, function() weak_ref_make_alive_(env, 1))
      },
      stop("Unknown benchmark: ", name)
    )
  }

  # Keep both versions on the same core where CPU affinity is supported.
  cpu <- NULL
  if (Sys.info()[["sysname"]] == "Linux") {
    cpu <- tail(parallel::mcaffinity(), 1L)
  }

  # Start clean R sessions for each benchmark and each confirmation so heap
  # size and GC history from previous tests cannot favour one implementation.
  sample_batches <- function(name, n, count, variants = variants_for(name)) {
    workers <- parallel::makePSOCKcluster(length(variants))
    on.exit(parallel::stopCluster(workers))
    for (i in seq_along(variants)) {
      variant <- variants[i]
      parallel::clusterCall(workers[i], function(package, lib, cpu, name, n) {
        if (length(cpu)) parallel::mcaffinity(cpu)
        library(package, lib.loc = lib, character.only = TRUE)
        set.seed(123)
        benchmark <<- make_benchmark(name, n)
        benchmark()
        calls_per_batch <<- 3L
        if (name %in% c("complex_sum", "complex_add", "grow_complex")) {
          elapsed <- system.time(for (i in 1:3) benchmark(), gcFirst = FALSE)[["elapsed"]]
          calls_per_batch <<- as.integer(min(300, max(3, ceiling(0.3 / max(elapsed, 0.001)))))
        }
        NULL
      }, packages[[variant]], libs[[variant]], cpu, name, n)
    }

    measure <- function() {
      gc()
      elapsed <- system.time(for (i in seq_len(calls_per_batch)) benchmark(),
                             gcFirst = FALSE)[["elapsed"]]
      elapsed / calls_per_batch
    }
    times <- matrix(NA_real_, count, length(variants), dimnames = list(NULL, variants))
    for (batch in seq_len(count)) {
      order <- seq_along(variants)
      if (batch %% 2L == 0L) order <- rev(order)
      for (i in order) {
        times[batch, i] <- parallel::clusterCall(workers[i], measure)[[1L]]
      }
    }
    if (any(!is.finite(times) | times <= 0)) stop("Invalid benchmark timing")
    times
  }

  results <- data.frame(benchmark = names(input_sizes), median_seconds = NA_real_,
                        input_size = unname(input_sizes))
  side_columns <- paste0(names(side_packages), "_seconds")
  results[side_columns] <- NA_real_
  if (!update) {
    results$baseline_seconds <- NA_real_
    results$paired_ratio <- NA_real_
    results$p_value <- 1
  }
  for (j in seq_along(input_sizes)) {
    name <- names(input_sizes)[j]
    times <- sample_batches(name, input_sizes[[name]], 8L)
    medians <- apply(times, 2, median)
    variants <- intersect(names(side_packages), names(medians))
    results[j, paste0(variants, "_seconds")] <- medians[variants]
    batches <- nrow(times)
    if (!update) {
      paired <- times[, names(sources), drop = FALSE]
      ratios <- paired[, "current"] / paired[, "baseline"]
      if (median(ratios) > 1.05) {
        # Only pay for confirmation when the first eight pairs suggest a
        # regression. Test the full 24 pairs against the 5% margin, not zero.
        paired <- rbind(paired, sample_batches(name, input_sizes[[name]], 16L,
                                               variants = names(sources)))
        ratios <- paired[, "current"] / paired[, "baseline"]
        results$p_value[j] <- binom.test(sum(ratios > 1.05), length(ratios),
                                         alternative = "greater")$p.value
        medians[names(sources)] <- apply(paired, 2, median)
        batches <- nrow(paired)
      }
      results$baseline_seconds[j] <- medians[["baseline"]]
      results$paired_ratio[j] <- median(ratios)
    }
    results$median_seconds[j] <- medians[["current"]]
    message(name, ": ", paste(sprintf("%s %.4fs", names(medians), medians),
                              collapse = ", "), " (", batches, " cpp4r batches)")
  }

  if (update) {
    write.csv(results, results_file, row.names = FALSE)
    write.csv(results[setdiff(names(results), side_columns)], baseline_file, row.names = FALSE)
    message("Baseline saved to ", baseline_file)
    return(invisible(NULL))
  }

  # Control false alarms across the whole suite, including unscreened tests.
  results$adjusted_p <- p.adjust(results$p_value, method = "holm")
  write.csv(results, results_file, row.names = FALSE)
  slower <- which(results$adjusted_p < 0.05)
  if (length(slower)) {
    stop("Performance regression (>5% slower than baseline): ",
         paste(sprintf("%s (+%.1f%%)", results$benchmark[slower],
                       100 * (results$paired_ratio[slower] - 1)), collapse = ", "),
         call. = FALSE)
  }
  message("No consistent performance regression above 5%.")
})
