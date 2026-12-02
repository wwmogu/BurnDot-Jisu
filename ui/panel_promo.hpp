#pragma once

#include "burndot/panel_layout.hpp"
#include <d2d1.h>
#include <dwrite.h>

namespace ui {
// Bounds and hit regions are card-local DIPs. Painting adds the panel shadow inset.
burndot::DipRect panel_promo_disable_rect(const burndot::DipRect& bounds);
void paint_panel_promo(ID2D1RenderTarget&, IDWriteFactory*, const burndot::DipRect& bounds, int campaign_index,
                       bool focused, bool disable_focused = false);
void release_panel_promo_resources();
}  // namespace ui
