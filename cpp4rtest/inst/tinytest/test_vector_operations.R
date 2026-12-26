# Tests for insert.h, truncate.h, grow.h functions

local({
  for (n in c(0L, 1L, 257L)) {
    expect_identical(grow_reserved_(n), grow_(n))
    expect_identical(grow_preallocated_(n), grow_(n))
  }
  x <- c(1L, 2L, 3L, 4L)
  expect_identical(cpp4rtest:::edit_integers_(x, 1L), c(42L, 1L, 3L, 4L))
  expect_identical(cpp4rtest:::edit_integers_(x, 3L), c(42L, 1L, 2L, 3L))
  expect_error(cpp4rtest:::edit_integers_(x, 4L))
  expect_identical(x, c(1L, 2L, 3L, 4L))
  expect_identical(cpp4rtest:::reuse_named_list_(list(a = 1L, b = 2L)),
                   list(a = 1L, 42L))
})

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
