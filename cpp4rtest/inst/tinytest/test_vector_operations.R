# Tests for insert.h, truncate.h, grow.h functions

local({
  result <- insert_(5L)
  expect_equal(length(result), 5)
  expect_equal(typeof(result), "double")
  expect_equal(as.numeric(result), c(4, 3, 2, 1, 0))
})

local({
  result <- insert_(0L)
  expect_equal(length(result), 0)
})

local({
  result <- push_and_truncate_(5L)
  expect_equal(length(result), 6)
  expect_equal(typeof(result), "double")
  expect_equal(result[6], 0)
})

local({
  result <- grow_(10L)
  expect_equal(length(result), 10)
  expect_equal(typeof(result), "double")
  expect_equal(as.numeric(result), 0:9)
})

local({
  result <- grow_(0L)
  expect_equal(length(result), 0)
  expect_equal(typeof(result), "double")
})

local({
  result <- cpp4rtest:::initializer_lists_(TRUE)
  expect_equal(result, list(c(1L, 2L, 3L), c(1.5, 2.5), c(TRUE, FALSE),
                            c("first", "second"), integer(),
                            c(missing = NA_character_, text = "NA")))
})
