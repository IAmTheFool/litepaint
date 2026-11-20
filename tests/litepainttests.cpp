// Tests cover core/, io/ and app/app_state.hpp only: none of them include
// liteui.hpp, so no window is needed. One .inc file per domain in cases/.
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <sstream>
#include <string>

#include "app/app_state.hpp"
#include "core/brush/brush.hpp"
#include "core/document/drawing.hpp"
#include "core/notice/notice.hpp"
#include "core/viewport/viewport.hpp"
#include "io/file_name.hpp"
#include "io/litepaint_file.hpp"

namespace
{
bool near(float a, float b, float eps = 0.01f) { return std::fabs(a - b) <= eps; }
} // namespace

#include "cases/drawing.inc"
#include "cases/viewport.inc"
#include "cases/litepaint_file.inc"
#include "cases/app_state.inc"
