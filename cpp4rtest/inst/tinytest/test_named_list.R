# Tests for named list operations

local({
  res1 <- named_list_push_back_()
  res2 <- named_list_c_style_()

  expect_equal(res1, res2)

  expect_equal(res1[[1]], 1.0)
  expect_equal(res1[[2]], 2.0)
  expect_equal(res1[[3]], 3.0)
  expect_equal(res1[[4]], 4L)
  expect_equal(res1[[5]], FALSE)

  expect_equal(res2[["six"]], "six")
  expect_equal(res2[["seven"]], "seven")
  expect_equal(res2[["eight"]], rep(8L, 3L))
  expect_equal(res2[["nine"]], rep(9.0, 3L))
  expect_equal(res2[["ten"]], rep("ten", 2L))
})

local({
  result <- cpp4rtest:::named_list_shared_names_()
  expect_identical(result[[1]], list(1L, two = 2L, three = 3L, 5L, last = 6L))
  expect_identical(result[[2]], list(1L, two = 2L, 4L))
})
