#include "panel_promo.hpp"

#include "jisu/ads.hpp"
#include "theme.hpp"
#include "utf.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace ui {
namespace {
using Style = jisu::CreativeStyle;
using Rect = D2D1_RECT_F;

template <class T>
void release(T*& resource) {
    if (resource) resource->Release();
    resource = nullptr;
}

// Convert the bundled BGR images to top-down opaque BGRA once. D2D bitmaps
// are uploaded from this copy whenever the panel obtains a new render target.
struct Pixels {
    UINT width{}, height{};
    std::vector<std::uint32_t> pixels;
    explicit Pixels(int id) {
        HBITMAP source = static_cast<HBITMAP>(
            LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(id), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
        DIBSECTION section{};
        if (source && GetObjectW(source, sizeof(section), &section)) {
            const auto& s = section.dsBm;
            const int stride = s.bmBitsPixel / 8;
            if (s.bmBits && s.bmWidth > 0 && s.bmHeight > 0 && (stride == 3 || stride == 4)) {
                width = static_cast<UINT>(s.bmWidth);
                height = static_cast<UINT>(s.bmHeight);
                pixels.resize(static_cast<std::size_t>(width) * height);
                for (UINT y = 0; y < height; ++y) {
                    const auto row = section.dsBmih.biHeight < 0 ? y : height - 1 - y;
                    const auto* src =
                        static_cast<const BYTE*>(s.bmBits) + static_cast<std::size_t>(row) * s.bmWidthBytes;
                    auto* dst = pixels.data() + static_cast<std::size_t>(y) * width;
                    for (UINT x = 0; x < width; ++x, src += stride)
                        dst[x] = 0xff000000u | (src[2] << 16) | (src[1] << 8) | src[0];
                }
            }
        }
        if (source) DeleteObject(source);
    }
};

const Pixels& photo(Style style) {
    if (style == Style::Takeout) {
        static const Pixels rice(361);
        return rice;
    }
    if (style == Style::Drama) {
        static const Pixels actors(362);
        return actors;
    }
    static const Pixels parcel(363);
    return parcel;
}

enum Face { Tag, Action, Heading, CompactHeading, Amount, CompactAmount, FaceCount };
struct FontSpec {
    float size;
    DWRITE_FONT_WEIGHT weight;
    const wchar_t* family;
};
constexpr FontSpec fonts[] = {
    {11, DWRITE_FONT_WEIGHT_MEDIUM, L"Microsoft YaHei UI"}, {13, DWRITE_FONT_WEIGHT_BOLD, L"Microsoft YaHei UI"},
    {21, DWRITE_FONT_WEIGHT_BOLD, L"Microsoft YaHei UI"},   {16, DWRITE_FONT_WEIGHT_BOLD, L"Microsoft YaHei UI"},
    {43, DWRITE_FONT_WEIGHT_BLACK, L"Arial Black"},         {26, DWRITE_FONT_WEIGHT_BLACK, L"Arial Black"}};

struct Resources {
    ID2D1RenderTarget* target{};
    IDWriteFactory* factory{};
    ID2D1SolidColorBrush* brush{};
    std::array<ID2D1Bitmap*, 3> images{};
    std::array<IDWriteTextFormat*, FaceCount> faces{};

    void clear_target() {
        for (auto& image : images) release(image);
        release(brush);
        release(target);
    }
    void clear_fonts() {
        for (auto& face : faces) release(face);
        release(factory);
    }
    ~Resources() {
        clear_target();
        clear_fonts();
    }

    void bind(ID2D1RenderTarget& rt, IDWriteFactory* dw) {
        if (target != &rt) {
            clear_target();
            target = &rt;
            target->AddRef();
        }
        if (!brush) rt.CreateSolidColorBrush(D2D1::ColorF(0u), &brush);
        if (factory != dw) {
            clear_fonts();
            factory = dw;
            if (factory) factory->AddRef();
        }
    }

    IDWriteTextFormat* format(Face face) {
        auto& result = faces[face];
        if (factory && !result) {
            const auto& spec = fonts[face];
            if (SUCCEEDED(factory->CreateTextFormat(spec.family, nullptr, spec.weight, DWRITE_FONT_STYLE_NORMAL,
                                                    DWRITE_FONT_STRETCH_NORMAL, spec.size, L"zh-CN", &result))) {
                result->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                result->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            }
        }
        return result;
    }

    ID2D1Bitmap* bitmap(Style style) {
        auto& bitmap = images[style == Style::Takeout ? 0 : style == Style::Drama ? 1 : 2];
        if (!bitmap) {
            const auto& src = photo(style);
            const auto props = D2D1::BitmapProperties(
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
            if (!src.pixels.empty())
                target->CreateBitmap(D2D1::SizeU(src.width, src.height), src.pixels.data(),
                                     src.width * sizeof(std::uint32_t), props, &bitmap);
        }
        return bitmap;
    }
};

Resources& resources() {
    static Resources cache;
    return cache;
}

struct Palette {
    unsigned bg, ink, action, action_ink;
};
Palette palette(Style style, bool contrast) {
    if (contrast)
        return {theme::system_rgb(COLOR_WINDOW), theme::system_rgb(COLOR_WINDOWTEXT),
                theme::system_rgb(COLOR_HIGHLIGHT), theme::system_rgb(COLOR_HIGHLIGHTTEXT)};
    switch (style) {
        case Style::Takeout:
            return {0xffcf32, 0x291d13, 0xbc291c, 0xffffff};
        case Style::Drama:
            return {0x6a153b, 0xfff6e7, 0xffedd5, 0x651b32};
        case Style::BlindBox:
            return {0x174dac, 0xffffff, 0xff9237, 0x27160c};
        default:
            return {0xa31c2d, 0xfff8e6, 0xffedb7, 0x651b1c};
    }
}

Rect screen(burndot::DipRect r) {
    const auto offset = [](int n) { return static_cast<float>(n + theme::shadow); };
    return {offset(r.x), offset(r.y), offset(r.right()), offset(r.bottom())};
}
Rect inset(Rect r, float d) { return {r.left + d, r.top + d, r.right - d, r.bottom - d}; }

struct Banner {
    Resources& res;
    ID2D1SolidColorBrush* color(unsigned value) const {
        res.brush->SetColor(D2D1::ColorF(value));
        return res.brush;
    }
    void words(std::wstring_view value, Face face, Rect box, unsigned ink, bool center = false) const {
        if (box.right <= box.left || box.bottom <= box.top) return;
        if (auto* font = res.format(face)) {
            font->SetTextAlignment(center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
            res.target->DrawText(value.data(), static_cast<UINT32>(value.size()), font, box, color(ink),
                                 D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }
    void pill(Rect box, float radius, unsigned fill) const {
        res.target->FillRoundedRectangle(D2D1::RoundedRect(box, radius, radius), color(fill));
    }
    void ring(Rect box, float radius, unsigned ink, float thickness) const {
        res.target->DrawRoundedRectangle(D2D1::RoundedRect(box, radius, radius), color(ink), thickness);
    }
    void picture(Style style, Rect dest) const {
        auto* image = res.bitmap(style);
        if (!image) return;
        const auto size = image->GetSize();
        const float ratio = (dest.right - dest.left) / (dest.bottom - dest.top);
        // Subject centres in the originals are to the right of the caption space.
        const float w = std::min(size.width * .75f, size.height * ratio);
        const float h = w / ratio;
        const float x = std::clamp(size.width * .73f - w / 2, 0.f, size.width - w);
        const float y = std::clamp(size.height * (style == Style::Drama ? .46f : .51f) - h / 2, 0.f, size.height - h);
        res.target->DrawBitmap(image, dest, 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,
                               D2D1::RectF(x, y, x + w, y + h));
    }
    void ticket(Rect dest, const Palette& p, bool compact, bool contrast) const {
        const auto paper = contrast ? p.bg : 0xffefcc;
        const auto ink = contrast ? p.ink : 0xa71d2c;
        res.target->FillRectangle(dest, color(paper));
        for (float y = dest.top + 3; y < dest.bottom - 1; y += 6.f)
            res.target->DrawLine({dest.left + 4, y}, {dest.left + 4, y + 3}, color(ink), 1.f);
        Rect amount{dest.left + 8, dest.top + (compact ? 18.f : 20.f), dest.right - 5, dest.bottom - 1};
        const float cx = (amount.left + amount.right) / 2;
        const float half = compact ? 23.f : 34.f;
        words(L"8", compact ? CompactAmount : Amount, {cx - half, amount.top, cx + 1, amount.bottom}, ink, true);
        words(L"分钟", Action, {cx + 1, amount.top + (compact ? 2.f : 10.f), amount.right, amount.bottom}, ink);
    }
};
}  // namespace

burndot::DipRect panel_promo_disable_rect(const burndot::DipRect& bounds) {
    const int w = std::min(84, std::max(0, bounds.w - 8));
    return {bounds.right() - 4 - w, bounds.y + 3, w, std::min(21, std::max(0, bounds.h - 6))};
}

void paint_panel_promo(ID2D1RenderTarget& rt, IDWriteFactory* dw, const burndot::DipRect& bounds, int campaign_index,
                       bool focused, bool disable_focused) {
    const auto& catalog = jisu::popup_catalog();
    if (bounds.w <= 0 || bounds.h <= 0 || campaign_index < 0 ||
        static_cast<std::size_t>(campaign_index) >= catalog.size())
        return;
    const auto& campaign = catalog[campaign_index];
    if (campaign.frames.empty()) return;
    auto& cache = resources();
    cache.bind(rt, dw);
    if (!cache.brush) return;
    const auto style = campaign.style;
    const bool contrast = theme::high_contrast();
    const Palette p = palette(style, contrast);
    const Banner b{cache};
    const auto r = screen(bounds);
    rt.PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED);
    rt.FillRectangle(r, b.color(p.bg));
    const bool compact = bounds.h < 80;
    const float image_start = r.left + bounds.w * (compact ? .69f : .54f);
    const Rect artwork{image_start, r.top, r.right, r.bottom};
    if (style == Style::Coupon)
        b.ticket(artwork, p, compact, contrast);
    else
        b.picture(style, artwork);

    const float left = r.left + 10;
    const float clearance = image_start - 6;
    const auto& frame = campaign.frames.front();
    const auto text = [](const char* id) { return widen(jisu::tr("zh", id)); };
    b.words(text("adBadge"), Tag, {left, r.top + 2, clearance, r.top + 21}, p.ink);
    const float action_width = 91;
    const float action_height = compact ? 24.f : 25.f;
    const float action_x = compact ? clearance - action_width : left;
    const float action_y = compact ? (r.top + r.bottom - action_height) / 2 : r.bottom - action_height - 7;
    const Rect action{action_x, action_y, action_x + action_width, action_y + action_height};
    const Rect title{left, r.top + (compact ? 18.f : 20.f), compact ? action_x - 4 : clearance,
                     compact ? r.bottom - 2 : action_y - 1};
    b.words(text(frame.title_id), compact ? CompactHeading : Heading, title, p.ink);
    b.pill(action, style == Style::Coupon ? 3.f : 10.f, p.action);
    b.words(text(frame.action_id), Action, action, p.action_ink, true);
    if (!compact) {
        const wchar_t* detail = style == Style::Takeout    ? L"虚构尝鲜价"
                                : style == Style::Drama    ? L"共三集"
                                : style == Style::BlindBox ? L"内含隐藏款"
                                                           : L"满八小时可领";
        b.words(detail, Tag, {action.right + 6, action.top, clearance, action.bottom}, p.ink);
    }

    const auto disable = screen(panel_promo_disable_rect(bounds));
    const auto disable_ink = contrast ? theme::system_rgb(COLOR_BTNTEXT) : 0x28221fu;
    const auto disable_bg = contrast ? theme::system_rgb(COLOR_BTNFACE) : 0xfffcf5u;
    b.pill(disable, 4.f, disable_bg);
    b.words(text("disableAdsNow"), Tag, disable, disable_ink, true);
    if (contrast) b.ring(inset(r, 1), 1, p.ink, 1.f);
    if (focused || disable_focused) {
        const Rect active = disable_focused ? disable : r;
        b.ring(inset(active, 1.5f), 2, contrast ? p.bg : 0x151515, 2.f);
        b.ring(inset(active, 3.f), 2, contrast ? p.ink : 0xffffff, 1.5f);
    }
    rt.PopAxisAlignedClip();
}

void release_panel_promo_resources() {
    resources().clear_target();
    resources().clear_fonts();
}
}  // namespace ui
