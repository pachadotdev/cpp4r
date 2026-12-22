local({
  latin1 <- rawToChar(as.raw(c(0x63, 0x61, 0x66, 0xe9)))
  Encoding(latin1) <- "latin1"
  x <- c("", latin1, "hello")
  expect_equal(cpp4rtest:::roundtrip_cpp_strings_(x), enc2utf8(x))
  expect_equal(cpp4rtest:::roundtrip_cpp_strings_(character()), character())
  expect_equal(cpp4rtest:::roundtrip_cpp_strings_(as.character(1:1000)),
               as.character(1:1000))
  expect_error(cpp4rtest:::roundtrip_cpp_strings_(1L))
})

local({
  x <- c(1 + 2i, -3 - 4i, NA_complex_)
  expect_equal(cpp4rtest:::roundtrip_cpp_complexes_(x), x)
  expect_equal(cpp4rtest:::roundtrip_cpp_complexes_(complex()), complex())
  expect_error(cpp4rtest:::roundtrip_cpp_complexes_(1))
})

local({
  x <- 1:1000
  expect_equal(cpp4rtest:::roundtrip_cpp_integers_(x), x)
  expect_equal(cpp4rtest:::roundtrip_cpp_integers_(integer()), integer())
})
