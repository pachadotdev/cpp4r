# Tests for environment operations

local({
  e <- new.env()
  e$x <- 42L
  e$y <- "hello"

  result <- env_get_int_(e, "x")
  expect_equal(result, 42L)

  result <- env_get_str_(e, "y")
  expect_equal(result, "hello")
})

local({
  e <- new.env()
  env_set_(e, "test", 123L)
  expect_equal(e$test, 123L)
})

local({
  e <- new.env()
  e$exists <- TRUE
  expect_true(env_exists_(e, "exists"))
  expect_false(env_exists_(e, "not_exists"))
})

local({
  .GlobalEnv$test_var <- 999L
  on.exit(rm(test_var, envir = .GlobalEnv))
  result <- global_get_("test_var")
  expect_equal(result, 999L)
})

local({
  parent <- new.env()
  parent$parent_var <- "from_parent"
  child <- new.env(parent = parent)
  child$child_var <- "from_child"
  expect_true(env_exists_(child, "child_var"))
})

local({
  e <- new.env()
  latin1 <- rawToChar(as.raw(c(0x63, 0x61, 0x66, 0xe9)))
  Encoding(latin1) <- "latin1"
  name <- enc2utf8(latin1)
  assign(name, 42L, envir = e)
  if (l10n_info()[["UTF-8"]]) {
    expect_identical(env_get_int_(e, latin1), 42L)
    expect_identical(env_get_int_(e, as.name(name)), 42L)
  }

  calls <- 0L
  makeActiveBinding("active", function() {
    calls <<- calls + 1L
    calls
  }, e)
  expect_identical(env_get_int_(e, "active"), 1L)
  expect_identical(env_get_int_(e, as.name("active")), 2L)
  delayedAssign("promise", 17L, assign.env = e)
  expect_identical(env_get_int_(e, "promise"), 17L)
  expect_error(env_get_int_(e, c("a", "b")), "string of length 1")
})
