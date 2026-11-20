// The single translation unit of the litecode test executable (litecode_test).
//
// The whole application lives in src/main.cpp (it also defines
// LITEUI_IMPLEMENTATION), so the tests simply #include it: every class and
// helper in it is then directly testable. main() is renamed so that the
// Catch2WithMain library's own main() is the one that runs.
//
// To add a test file: create tests/cases/<name>.inc and add an #include below.
// Nothing else needs to change (CMake globs tests/cases/*.inc so edits trigger
// a rebuild).

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// Do not define main() twice: Catch2WithMain provides the real one.
#define main litecode_app_main
#include "../src/main.cpp"
#undef main

// |x - v| <= tol (absolute). Use: CHECK(x == within(v, tol));
inline Catch::Approx within(double v, double tol) {
  return Catch::Approx(v).margin(tol).epsilon(0.0);
}

