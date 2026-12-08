// The one translation unit that compiles liteui's implementation: the platform
// backend (Win32, or Wayland + Cairo + Pango + EGL) and its ~19,000 lines.
//
// It includes nothing of the app on purpose. Everything else (main.cpp and the
// headers it pulls in) sees only liteui's declarations, so editing the app does
// not recompile the library, and editing the library does not recompile the
// app's own code. liteui allows exactly one such file per program.
#define LITEUI_IMPLEMENTATION
#include "liteui.hpp"
