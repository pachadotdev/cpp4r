# Run from the repository root with `make regression`. The first run creates a
# machine-local baseline; use `CPP4R_REGRESSION_UPDATE=1 make regression` to
# replace it deliberately. Results and baseline times are in seconds per call.

local({
  work <- tempfile("cpp4r-regression-")
  dir.create(work)
  on.exit(unlink(work, recursive = TRUE))

  package <- file.path(work, "cpp4rtest")
  lib <- file.path(work, "library")
  dir.create(lib)
  if (!file.copy("cpp4rtest", work, recursive = TRUE)) {
    stop("Could not copy cpp4rtest")
  }

  # The test package normally uses vendored headers, which may be out of date.
  vendor <- file.path(package, "src", "vendor")
  unlink(vendor, recursive = TRUE)
  dir.create(vendor)
  headers <- list.files("inst/include", full.names = TRUE)
  if (!all(file.copy(headers, vendor, recursive = TRUE))) {
    stop("Could not copy cpp4r headers")
  }

  status <- system2(
    file.path(R.home("bin"), "R"),
    c("CMD", "INSTALL", "--preclean", "--no-multiarch",
      "-l", shQuote(lib), shQuote(package))
  )
  if (status != 0L) stop("Could not build cpp4rtest")
  library("cpp4rtest", lib.loc = lib, character.only = TRUE)

  set.seed(123)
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
  repeat_call <- function(reps, f) {
    function() for (i in seq_len(reps)) f()
  }
  # Matrices keep 2500 rows and vary the number of columns.
  matrix_for <- function(size) {
    ncol <- max(1L, size %/% 2500L)
    matrix(runif(2500L * ncol), nrow = 2500L, ncol = ncol)
  }

  # Only keep the current benchmark's inputs alive.
  make_benchmark <- function(name, n) {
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
      logical_negate = { x <- sample(c(FALSE, TRUE), n, replace = TRUE); function() negate_logical_(x) },
      raw_xor = { x <- as.raw(sample.int(256L, n, replace = TRUE) - 1L); function() raw_xor_(x, as.raw(255L)) },
      strings_grow = function() grow_strings_(n, 123L),
      strings_assign = function() assign_(n, 123L),
      pairlist_to_list = { x <- as.pairlist(rep(list(1L), n)); function() pairlist_to_list_(x) },
      list_of_strings = repeat_call(n, list_of_strings_),
      named_list = repeat_call(n, named_list_push_back_),
      ordered_map_to_list = { x <- runif(n); function() ordered_map_to_list_(x) },
      unordered_map_to_list = { x <- runif(n); function() unordered_map_to_list_(x) },
      data_frame = repeat_call(n, data_frame_),
      find_interval = { x <- runif(n); breaks <- seq(0, 1, length.out = 101L); function() findInterval2(x, breaks) },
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

  iterations <- 10L
  means <- vapply(names(input_sizes), function(name) {
    gc()
    benchmark <- make_benchmark(name, input_sizes[[name]])
    benchmark()
    gc()
    elapsed <- system.time(for (i in seq_len(iterations)) benchmark())[["elapsed"]]
    message(sprintf("%s: %.3f seconds, %d calls", name, elapsed, iterations))
    elapsed / iterations
  }, numeric(1))
  if (any(!is.finite(means) | means <= 0)) {
    stop("Benchmark duration is too short to measure reliably")
  }

  results <- data.frame(benchmark = names(means), mean_seconds = unname(means),
                        input_size = unname(input_sizes[names(means)]))
  results_file <- "regression/results.csv"
  baseline_file <- "regression/baseline.csv"
  write.csv(results, results_file, row.names = FALSE)
  print(results, row.names = FALSE)

  if (!file.exists(baseline_file) || identical(Sys.getenv("CPP4R_REGRESSION_UPDATE"), "1")) {
    write.csv(results, baseline_file, row.names = FALSE)
    message("Baseline saved to ", baseline_file)
    return(invisible(NULL))
  }

  baseline <- read.csv(baseline_file, stringsAsFactors = FALSE)
  if (!identical(names(baseline), names(results)) ||
      anyDuplicated(baseline$benchmark) ||
      !setequal(baseline$benchmark, results$benchmark) ||
      !is.numeric(baseline$mean_seconds) ||
      any(!is.finite(baseline$mean_seconds) | baseline$mean_seconds <= 0) ||
      !is.numeric(baseline$input_size) ||
      any(!is.finite(baseline$input_size) | baseline$input_size <= 0)) {
    stop("Invalid or incompatible baseline; update it deliberately with ",
         "CPP4R_REGRESSION_UPDATE=1 make regression")
  }
  baseline <- baseline[match(results$benchmark, baseline$benchmark), ]
  if (!identical(baseline$input_size, results$input_size)) {
    stop("Benchmark input sizes changed; update the baseline deliberately with ",
         "CPP4R_REGRESSION_UPDATE=1 make regression")
  }
  ratio <- results$mean_seconds / baseline$mean_seconds
  slower <- which(ratio > 1.05)
  if (length(slower)) {
    stop("Performance regression (>5% slower than baseline): ",
         paste(sprintf("%s (+%.1f%%)", results$benchmark[slower],
                       100 * (ratio[slower] - 1)), collapse = ", "),
         call. = FALSE)
  }
  message("No benchmark exceeded the baseline by more than 5%.")
})
