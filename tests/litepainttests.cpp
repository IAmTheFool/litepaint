// Tests cover core/, workers/, io/ and state/ only: none of them include
// liteui.hpp, so no window is needed. One .inc file per domain in cases/.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <locale>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <typeinfo>

#include "state/app_state.hpp"
#include "state/background_state.hpp"
#include "state/file_jobs.hpp"
#include "state/document_session.hpp"
#include "state/overlays.hpp"
#include "state/pending_action.hpp"
#include "state/ports.hpp"
#include "state/status_text.hpp"
#include "state/tool_state.hpp"
#include "state/ui_state.hpp"
#include "core/brush/brush.hpp"
#include "core/color/color_picker.hpp"
#include "core/clipboard/clipboard_port.hpp"
#include "core/color/hsv.hpp"
#include "core/color/recent_colors.hpp"
#include "core/document/changed_region.hpp"
#include "core/document/drawing.hpp"
#include "core/document/history.hpp"
#include "core/document/stroke.hpp"
#include "core/document/page_size.hpp"
#include "core/geometry/smoothing.hpp"
#include "core/image/image_codec.hpp"
#include "core/image/raster_image.hpp"
#include "core/notice/notice.hpp"
#include "core/tools/ellipse_tool.hpp"
#include "core/tools/eraser_tool.hpp"
#include "core/tools/hand_tool.hpp"
#include "core/tools/line_tool.hpp"
#include "core/tools/pen_tool.hpp"
#include "core/tools/rect_tool.hpp"
#include "core/tools/shape_geometry.hpp"
#include "core/tools/shape_tool.hpp"
#include "core/tools/tool.hpp"
#include "core/tools/tool_registry.hpp"
#include "core/tools/tool_set.hpp"
#include "core/viewport/view_geometry.hpp"
#include "core/viewport/viewport.hpp"
#include "io/file_name.hpp"
#include "io/litepaint_file.hpp"
#include "io/text_numbers.hpp"
#include "workers/worker_pool.hpp"

namespace
{
bool near(float a, float b, float eps = 0.01f) { return std::fabs(a - b) <= eps; }
} // namespace

#include "cases/drawing.inc"
#include "cases/history.inc"
#include "cases/viewport.inc"
#include "cases/view_geometry.inc"
#include "cases/text_numbers.inc"
#include "cases/litepaint_file.inc"
#include "cases/litepaint_robust.inc"
#include "cases/app_state.inc"
#include "cases/state.inc"
#include "cases/overlays.inc"
#include "cases/layering.inc"
#include "cases/tools.inc"
#include "cases/shapes.inc"
#include "cases/hsv.inc"
#include "cases/brush.inc"
#include "cases/smoothing.inc"
#include "cases/page.inc"
#include "cases/workers.inc"
#include "cases/file_jobs.inc"
#include "cases/ports.inc"
