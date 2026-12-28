library(data.table)
library(ggplot2)

# Usage: Rscript scripts/regression-inference.R [input.rds] [output-prefix]
median_comparisons <- function(data, paired, min_slowdown_pct) {
  current <- data[variant == "cpp4r_current"]
  variants <- intersect(c("cpp4r_cran", "cpp11", "Rcpp"), unique(data$variant))
  if (!nrow(current) || !length(variants)) return(NULL)
  if (paired && (anyNA(data$repetition) || anyDuplicated(data[, .(variant, repetition)]))) {
    stop("Interleaved timing data must have one observation per variant and round")
  }

  rbindlist(lapply(variants, function(other) {
    comparison <- data[variant == other]
    pairs <- NA_integer_
    slowdown_pct <- p_value <- NA_real_
    if (paired) {
      matched <- match(current$repetition, comparison$repetition)
      complete <- !is.na(matched)
      current_seconds <- current$seconds[complete]
      comparison_seconds <- comparison$seconds[matched[complete]]
      pairs <- length(current_seconds)
      if (pairs > 0L) {
        slowdown_pct <- 100 * (median(current_seconds / comparison_seconds) - 1)
        # One-sided sign test; ties at the margin do not count as losses.
        above <- sum(current_seconds > comparison_seconds * (1 + min_slowdown_pct / 100))
        p_value <- pbinom(above - 1L, pairs, 0.5, lower.tail = FALSE)
      }
    }
    current_median <- median(current$seconds)
    comparison_median <- median(comparison$seconds)
    data.table(comparator = other, cpp4r_seconds = current_median,
      comparator_seconds = comparison_median,
      difference_seconds = current_median - comparison_median,
      pairs = pairs, slowdown_pct = slowdown_pct, min_slowdown_pct = min_slowdown_pct,
      p_value = p_value)
  }))
}

read_min_slowdown_pct <- function() {
  name <- "CPP4R_REGRESSION_MIN_SLOWDOWN_PCT"
  value <- suppressWarnings(as.numeric(Sys.getenv(name, "5")))
  if (!is.finite(value) || value < 0) stop(name, " must be a nonnegative number")
  value
}

median_or_na <- function(x) {
  x <- x[is.finite(x)]
  if (length(x)) median(x) else NA_real_
}

main <- function() {
  args <- commandArgs(trailingOnly = TRUE)
  if (length(args) > 2L) stop("Usage: Rscript scripts/regression-inference.R [input.rds] [output-prefix]")
  input <- if (length(args)) args[1L] else "regression/benchmark-2cad22d17c956.rds"
  prefix <- if (length(args) == 2L) args[2L] else sub("\\.[Rr][Dd][Ss]$", "", input)
  min_slowdown_pct <- read_min_slowdown_pct()
  d <- readRDS(input)
  single_call <- identical(attr(d, "metadata")$timing_unit, "single_call")
  paired <- identical(attr(d, "metadata")$timing_design, "interleaved")
  setDT(d)
  timing <- d[measurement == "timing" & is.finite(seconds)]
  if (paired) {
    timing <- timing[seconds > 0]
  } else {
    message("Legacy timing data has no matched rounds; reporting descriptive medians only")
  }
  if (!nrow(timing)) stop("No usable timing observations in ", input)

  comparisons <- timing[, median_comparisons(.SD, paired, min_slowdown_pct),
    by = .(benchmark, target_bytes, input_size), .SDcols = c("variant", "repetition", "seconds")]
  if (!nrow(comparisons)) stop("No comparable timing observations in ", input)
  comparisons[, p_adjusted := p.adjust(p_value, method = "holm")]
  comparisons[, losing := p_adjusted <= 0.05]
  fwrite(comparisons, paste0(prefix, "-median-tests.csv"))

  memory_columns <- c("r_alloc_bytes", "r_new_pages", "rss_before_bytes",
    "rss_peak_bytes", "rss_increase_bytes", "rss_held_bytes", "rss_after_gc_bytes")
  memory <- d[measurement == "memory", c(
    list(trials = .N), lapply(.SD, median_or_na)),
    by = .(benchmark, target_bytes, input_size, variant, version),
    .SDcols = memory_columns]
  fwrite(memory, paste0(prefix, "-memory-summary.csv"))

  pdf(paste0(prefix, "-boxplots.pdf"), width = 13, height = 7)
  on.exit(dev.off(), add = TRUE)
  for (case in unique(timing$benchmark)) {
    plot_data <- timing[benchmark == case]
    if (single_call) {
      plot_data[, size_label := paste0("n=", input_size,
        ifelse(size_basis == "protection_operations", " operations", " elements"),
        "; estimated object ", ifelse(estimated_object_bytes < 1e6,
          paste0(estimated_object_bytes, " bytes"),
          paste0(round(estimated_object_bytes / 1e6, 2), " MB")))]
    } else {
      plot_data[, size_label := paste0(target_bytes / 1e6, " MB (n=", input_size, ")")]
    }
    plot_data[, size_label := factor(size_label, levels = unique(size_label[order(target_bytes)]))]
    print(ggplot(plot_data, aes(x = variant, y = seconds, fill = variant)) +
      geom_boxplot() +
      facet_wrap(~size_label, scales = "free_y") +
      labs(title = case, x = "Variant", y = "Elapsed time per call (seconds)") +
      theme_bw() +
      theme(legend.position = "none", axis.text.x = element_text(angle = 30, hjust = 1)))
  }
  message("Wrote ", prefix, "-median-tests.csv, ", prefix,
    "-memory-summary.csv and ", prefix, "-boxplots.pdf")
}

if (sys.nframe() == 0L) main()
