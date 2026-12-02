#pragma once

// User-visible product identity for the BurnDot 极速版 fork. The BurnDot core
// still reports kVersion 0.5.1 for log-format compatibility; UI, CLI banners,
// and the version resource use these labels.

namespace jisu {

inline constexpr const char* kProductName = "BurnDot 极速版";
inline constexpr const char* kProductId = "BurnDot-Jisu";
inline constexpr const char* kProductVersion = "0.5.1-jisu1";

}  // namespace jisu
