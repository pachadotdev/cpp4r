# Tests for strings.h functions

local({
  expect_identical(list_of_strings_(), list(c("hello", "world"), c("foo", "bar", "baz")))
})

local({
  result <- grow_strings_(5L, 123L)
  expect_equal(length(result), 5)
  expect_equal(typeof(result), "character")
})

local({
  result <- grow_strings_manual_(5L, 123L)
  expect_equal(length(result), 5)
  expect_equal(typeof(result), "character")
})

local({
  result <- assign_(5L, 123L)
  expect_equal(length(result), 5)
  expect_equal(typeof(result), "character")
})

local({
  res1 <- grow_strings_(10L, 42L)
  res2 <- grow_strings_manual_(10L, 42L)
  res3 <- assign_(10L, 42L)
  expect_equal(res1, res2)
  expect_equal(res1, res3)
})

local({
  latin1 <- rawToChar(as.raw(c(0x63, 0x61, 0x66, 0xe9)))
  Encoding(latin1) <- "latin1"
  env <- new.env()
  env$value <- latin1
  expect_equal(env_get_str_(env, "value"), enc2utf8(latin1))
  expect_equal(cpp4rtest:::translated_c_string_(latin1), enc2utf8(latin1))
})

local({
  text <- intToUtf8(c(99L, 97L, 102L, 233L))
  expected <- c(text, "abc", "literal", "ab", "", NA_character_)
  result <- cpp4rtest:::assign_string_inputs_(text)
  expect_identical(result, expected)
  expect_identical(Encoding(result[[1L]]), "UTF-8")
})
