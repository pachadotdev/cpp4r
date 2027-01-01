script <- c("scripts/regression.R", "../scripts/regression.R")
script <- script[file.exists(script)]
# The scripts directory is excluded from built R packages.
if (length(script)) {
  regression <- new.env()
  sys.source(script[1L], envir = regression)
  case <- regression$benchmark_cases[
    regression$benchmark_cases$benchmark == "pairlist_to_list", ]

  samples <- c(0.3, 5, 0.4)
  i <- 0L
  stopifnot(regression$measure_pilot(function() {
    i <<- i + 1L
    samples[i]
  }) == 0.4, i == 3L)

  tried <- integer()
  result <- suppressMessages(regression$calibrate_size(case, function(n) {
    tried <<- c(tried, n)
    if (n == 1000000) 0.018636 else if (n == 20000000) 0.328246 else
      if (n > 50000000) 2.522655 else if (n > 30000000) 1 else
        stop("Unexpected pilot size")
  }, 1, 6e9))
  stopifnot(length(tried) == 4L, tried[3L] > 50000000L,
            tried[4L] > tried[2L], tried[4L] < tried[3L],
            result$input_size == tried[4L])

  for (initial in c(0.94, 1.06)) {
    tried <- integer()
    result <- suppressMessages(regression$calibrate_size(case, function(n) {
      tried <<- c(tried, n)
      if (length(tried) == 1L) initial else 1
    }, 1, 6e9))
    stopifnot(length(tried) == 2L, result$input_size == tried[2L])
  }
  for (initial in c(0.95, 1.05)) {
    tried <- integer()
    result <- suppressMessages(regression$calibrate_size(case, function(n) {
      tried <<- c(tried, n)
      initial
    }, 1, 6e9))
    stopifnot(length(tried) == 1L, result$input_size == tried[1L])
  }

  tried <- integer()
  timings <- numeric()
  result <- suppressMessages(regression$calibrate_size(case, function(n) {
    tried <<- c(tried, n)
    seconds <- if (n < 40000000) 0.4 else 2.4
    timings <<- c(timings, seconds)
    seconds
  }, 1, 6e9))
  stopifnot(result$input_size == tried[which.min(abs(timings - 1))],
            any(tried > 20000000 & tried < 70000000),
            length(tried) == length(unique(tried)), length(tried) <= 20L)

  case <- regression$benchmark_cases[
    regression$benchmark_cases$benchmark == "matrix_columns", ]
  tried <- integer()
  result <- suppressMessages(regression$calibrate_size(case, function(n) {
    tried <<- c(tried, n)
    if (n < 700000L) 0.4 else 2.4
  }, 1, 1e8))
  stopifnot(all(tried %% case$step == 0L),
            length(tried) == length(unique(tried)),
            result$input_size < 700000L)

  cap <- regression$benchmark_size(case, 1750000L)$estimated_object_bytes
  result <- suppressMessages(regression$calibrate_size(case, function(n) {
    n / 1500000
  }, 1, cap))
  stopifnot(result$input_size == 1500000L, result$estimated_object_bytes <= cap)

  tried <- integer()
  result <- suppressMessages(regression$calibrate_size(case, function(n) {
    tried <<- c(tried, n)
    0.01
  }, 1, 1e6))
  stopifnot(length(tried) == 1L, result$input_size == tried[1L],
            result$input_size %% case$step == 0L,
            result$estimated_object_bytes <= 1e6)
}
