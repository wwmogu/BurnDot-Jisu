#pragma once

#include <windows.h>

namespace jisu {
struct Rng;
}

namespace ui {
HWND open_arcade(HWND owner, HINSTANCE instance, jisu::Rng& rng, void (*disable_ads)(), void (*on_close)(),
                 bool parcels_first = false);
}
