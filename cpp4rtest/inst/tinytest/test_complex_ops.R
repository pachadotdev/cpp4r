# Tests for complex number operations

local({
  equal <- cpp4rtest:::equal_complexes_
  expect_true(equal(complex(), complex()))
  expect_true(equal(c(1+2i, NA_complex_), c(1+2i, complex(real = 1, imaginary = NA_real_))))
  expect_false(equal(1+2i, 1+3i))
  expect_false(equal(1+2i, complex()))
  expect_false(equal(NA_complex_, 1+2i))
  expect_false(equal(as.complex(NaN), as.complex(NaN)))
})

local({
  real <- c(1.0, 2.0, 3.0)
  imag <- c(4.0, 5.0, 6.0)
  result <- make_complex_(real, imag)
  expect_equal(typeof(result), "complex")
  expect_equal(length(result), 3)
  expect_equal(Re(result), real)
  expect_equal(Im(result), imag)
})

local({
  x <- complex(real = c(1, 2, 3), imaginary = c(4, 5, 6))
  result <- complex_real_(x)
  expect_equal(as.numeric(result), c(1, 2, 3))
})

local({
  x <- complex(real = c(1, 2, 3), imaginary = c(4, 5, 6))
  result <- complex_imag_(x)
  expect_equal(as.numeric(result), c(4, 5, 6))
})

local({
  x <- complex(real = c(3, 0), imaginary = c(4, 5))
  result <- complex_modulus_(x)
  expect_equal(as.numeric(result), c(5, 5))
})

local({
  x <- complex(real = c(1, 2), imaginary = c(3, 4))
  y <- complex(real = c(5, 6), imaginary = c(7, 8))
  result <- complex_add_(x, y)
  expected <- x + y
  expect_equal(Re(result), Re(expected))
  expect_equal(Im(result), Im(expected))
})

local({
  x <- complex(0)
  result <- complex_real_(x)
  expect_equal(length(result), 0)
})

local({
  value_at <- cpp4rtest:::complex_value_at_
  x <- complex(real = c(NA_real_, NaN, -0, Inf), imaginary = c(2, 3, -0, 4))
  expect_true(identical(value_at(x, 2L), x[[3]], num.eq = FALSE))
  expect_true(identical(complex_real_(x), Re(x), num.eq = FALSE))
  expect_true(identical(complex_imag_(x), Im(x), num.eq = FALSE))
  expect_error(value_at(x, -1L), "Complex index out of bounds")
  expect_error(value_at(x, length(x)), "Complex index out of bounds")
  expect_error(value_at(complex(), 0L), "Complex index out of bounds")
  expect_error(complex_add_(x, complex()), "equal lengths")
  expect_error(make_complex_(1, numeric()), "equal lengths")
  expect_identical(complex_add_(complex(), complex()), complex())
  expect_identical(complex_add_(x, rep(1 + 1i, length(x))), x + (1 + 1i))
  late <- c(rep(1 + 2i, 1025), NaN + 3i, NA_complex_, 4 - 5i)
  expect_identical(complex_add_(late, late), late + late)
})
