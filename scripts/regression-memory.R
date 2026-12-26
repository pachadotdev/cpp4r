# Each measurement covers one original workload, not a timed batch.
profile_allocations <- function(f) {
  if (!capabilities("profmem")) return(c(r_alloc_bytes = NA_real_, r_new_pages = NA_real_))
  path <- tempfile()
  on.exit(unlink(path))
  gc()
  Rprofmem(path, threshold = 0)
  tryCatch(value <- f(), finally = Rprofmem(NULL))
  log <- readLines(path, warn = FALSE)
  sizes <- grep("^[0-9]+", log, value = TRUE)
  # Small objects are reported as page events without a byte count.
  c(r_alloc_bytes = sum(as.numeric(sub(" .*", "", sizes))),
    r_new_pages = sum(startsWith(log, "new page")))
}

profile_rss <- function(f) {
  unavailable <- c(rss_before_bytes = NA_real_, rss_peak_bytes = NA_real_,
                   rss_increase_bytes = NA_real_, rss_held_bytes = NA_real_,
                   rss_after_gc_bytes = NA_real_)
  if (Sys.info()[["sysname"]] != "Linux" || file.access("/proc/self/status", 4) != 0L ||
      file.access("/proc/self/clear_refs", 2) != 0L) {
    return(unavailable)
  }
  rss <- function() {
    lines <- grep("^Vm(HWM|RSS):", readLines("/proc/self/status"), value = TRUE)
    values <- as.numeric(sub("^.*:\\s*([0-9]+).*", "\\1", lines)) * 1024
    setNames(values, sub(":.*", "", lines))[c("VmRSS", "VmHWM")]
  }
  # Exclude startup, input construction and warm-up from the high-water mark.
  for (i in 1:4) rss()
  gc()
  reset <- tryCatch({
    writeLines("5", "/proc/self/clear_refs")
    TRUE
  }, warning = function(w) FALSE, error = function(e) FALSE)
  if (!reset) return(unavailable)
  before <- rss()[["VmRSS"]]
  value <- f()
  held <- rss()
  rm(value)
  gc()
  peak <- held[["VmHWM"]]
  c(rss_before_bytes = before, rss_peak_bytes = peak, rss_increase_bytes = peak - before,
    rss_held_bytes = held[["VmRSS"]], rss_after_gc_bytes = rss()[["VmRSS"]])
}

