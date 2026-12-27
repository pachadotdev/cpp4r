library(data.table)
library(ggplot2)

# Usage: Rscript scripts/regression-inference.R [input.rds] [output-prefix]
median_comparisons <- function(data) {
  current <- data[variant == "cpp4r_current", seconds]
  variants <- intersect(c("cpp4r_cran", "cpp11", "Rcpp"), unique(data$variant))
  if (!length(current) || !length(variants)) return(NULL)

  results <- rbindlist(lapply(variants, function(other) {
    comparison <- data[variant == other, seconds]
    pooled_median <- median(c(current, comparison))
    counts <- rbind(
      c(sum(current < pooled_median), sum(current > pooled_median)),
      c(sum(comparison < pooled_median), sum(comparison > pooled_median))
    )
    p_value <- if (all(rowSums(counts) > 0L) && all(colSums(counts) > 0L)) {
      fisher.test(counts)$p.value
    } else {
      NA_real_
    }
    current_median <- median(current)
    comparison_median <- median(comparison)
    data.table(comparator = other, cpp4r_seconds = current_median,
      comparator_seconds = comparison_median,
      difference_seconds = current_median - comparison_median,
      losing = current_median > comparison_median, p_value = p_value)
  }))
  results[, p_adjusted := p.adjust(p_value, method = "holm")]
  results[, p_value := NULL]
  results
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
  d <- setDT(readRDS(input))
  timing <- d[measurement == "timing" & is.finite(seconds)]
  if (!nrow(timing)) stop("No finite timing observations in ", input)

  # Mood's median test: omit pooled-median ties and use Fisher's exact test.
  # Holm adjustment is per benchmark and size; losing compares observed medians.
  comparisons <- timing[, median_comparisons(.SD),
    by = .(benchmark, target_bytes, input_size), .SDcols = c("variant", "seconds")]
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
    plot_data[, size_label := paste0(target_bytes / 1e6, " MB (n=", input_size, ")")]
    plot_data[, size_label := factor(size_label, levels = unique(size_label[order(target_bytes)]))]
    print(ggplot(plot_data, aes(x = variant, y = seconds, fill = variant)) +
      geom_boxplot() +
      facet_wrap(~size_label, scales = "free_y") +
      labs(title = case, x = "Variant", y = "Elapsed time (seconds)") +
      theme_bw() +
      theme(legend.position = "none", axis.text.x = element_text(angle = 30, hjust = 1)))
  }
  message("Wrote ", prefix, "-median-tests.csv, ", prefix,
    "-memory-summary.csv and ", prefix, "-boxplots.pdf")
}

if (sys.nframe() == 0L) main()
