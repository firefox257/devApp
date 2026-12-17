// canvas2d_basic_styles.hpp
#ifndef CANVAS2D_BASIC_STYLES_HPP
#define CANVAS2D_BASIC_STYLES_HPP
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <vector>
#include <utility>
#include <initializer_list>
#include "path2d.hpp"
#include "shape2d.hpp"
#include "font.hpp"
#include "image.cpp"
#undef e
#undef epuc
#undef BM
#undef f2f
#undef float2fixed
#undef PNG_TYPE
#undef MARKER_none

constexpr uint32_t rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b) << 16) |
           (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
}

// ======================================================================
// TRANSFORM
// ======================================================================
struct Transform {
    float a = 1.0f, b = 0.0f, c = 0.0f, d = 1.0f, e = 0.0f, f = 0.0f;
    Transform() = default;
    Transform(float ma, float mb, float mc, float md, float me, float mf)
        : a(ma), b(mb), c(mc), d(md), e(me), f(mf) {}
    void multiply(const Transform& t) {
        const float na = a * t.a + c * t.b, nb = b * t.a + d * t.b;
        const float nc = a * t.c + c * t.d, nd = b * t.c + d * t.d;
        const float ne = a * t.e + c * t.f + e, nf = b * t.e + d * t.f + f;
        a = na; b = nb; c = nc; d = nd; e = ne; f = nf;
    }
    void translate(float tx, float ty) { e += a * tx + c * ty; f += b * tx + d * ty; }
    void scale(float sx, float sy) { a *= sx; b *= sx; c *= sy; d *= sy; }
    void rotate(float angle) { const float cs = std::cos(angle), sn = std::sin(angle); multiply(Transform(cs, sn, -sn, cs, 0.0f, 0.0f)); }
    void skew_x(float angle) { multiply(Transform(1.0f, 0.0f, std::tan(angle), 1.0f, 0.0f, 0.0f)); }
    void skew_y(float angle) { multiply(Transform(1.0f, std::tan(angle), 0.0f, 1.0f, 0.0f, 0.0f)); }
    void transform(float ta, float tb, float tc, float td, float te, float tf) { multiply(Transform(ta, tb, tc, td, te, tf)); }
    void set_transform(float ta, float tb, float tc, float td, float te, float tf) { a = ta; b = tb; c = tc; d = td; e = te; f = tf; }
    void reset() { *this = Transform(); }
    inline void apply(float& x, float& y) const {
        const float nx = a * x + c * y + e, ny = b * x + d * y + f;
        x = nx; y = ny;
    }
    float determinant() const { return a * d - b * c; }
    float average_scale() const {
        const float s = (std::sqrt(a * a + b * b) + std::sqrt(c * c + d * d)) * 0.5f;
        return (s > 1e-6f) ? s : 1e-6f;
    }
    bool invertible() const { return std::fabs(determinant()) > 1e-12f; }
    Transform inverse() const {
        const float det = determinant();
        if (std::fabs(det) < 1e-12f) return Transform();
        const float id = 1.0f / det;
        return Transform(d * id, -b * id, -c * id, a * id, (c * f - d * e) * id, (b * e - a * f) * id);
    }
};

// ======================================================================
// GRADIENT (simplified: point-sample only, no footprint AA, no dithering)
// ======================================================================
struct GradientStop { float offset; uint32_t color; };

class Gradient {
    struct PM { float r, g, b, a;
        PM operator+(const PM& o) const { return {r + o.r, g + o.g, b + o.b, a + o.a}; }
        PM operator-(const PM& o) const { return {r - o.r, g - o.g, b - o.b, a - o.a}; }
        PM operator*(float s) const { return {r * s, g * s, b * s, a * s}; }
    };
public:
    enum class Spread { Pad, Reflect, Repeat };
    std::vector<GradientStop> stops;
    Transform transform;
    Spread spread = Spread::Pad;
    virtual ~Gradient() = default;

    Gradient& add_stop(float offset, uint32_t color) {
        if (!(offset > 0.0f)) offset = 0.0f; else if (offset > 1.0f) offset = 1.0f;
        auto it = std::upper_bound(stops.begin(), stops.end(), offset,
            [](float o, const GradientStop& s) { return o < s.offset; });
        stops.insert(it, GradientStop{offset, color});
        m_lut_valid = false; return *this;
    }
    Gradient& set_spread(Spread s) { spread = s; return *this; }
    Spread get_spread() const { return spread; }
    Gradient& set_transform(float a, float b, float c, float d, float e, float f) {
        transform.set_transform(a, b, c, d, e, f); m_inv_dirty = true; return *this;
    }
    Gradient& set_transform(const Transform& t) { transform = t; m_inv_dirty = true; return *this; }
    void invalidate() { m_lut_valid = false; m_inv_dirty = true; }
    void prepare() const { if (!m_lut_valid) build(); }

    virtual float param(float gx, float gy) const = 0;
    virtual bool affine_param(float&, float&, float&) const { return false; }
    virtual bool wraps() const { return false; }
    virtual bool has_nan_domain() const { return false; }
    virtual bool is_opaque() const {
        for (const auto& s : stops) if ((s.color >> 24) != 255) return false;
        return true;
    }

    uint32_t get_color(float x, float y, int px = 0, int py = 0) const {
        float tx = x, ty = y; inv_transform().apply(tx, ty);
        const float t = param(tx, ty);
        return (t != t) ? 0u : sample(t);
    }
    uint32_t lookup(float t) const { return sample(t); }

    inline uint32_t sample(float t) const {
        if (!m_lut_valid) build();
        if (m_pm.empty()) return 0u;
        PM c = point_color(t);
        if (!(c.a > 0.0f)) return 0u;
        const uint32_t ai = q8(c.a);
        if (ai == 0u) return 0u;
        const float inv = (c.a >= 255.0f) ? 1.0f : 255.0f / c.a;
        return (ai << 24) | (q8(c.b * inv) << 16) | (q8(c.g * inv) << 8) | q8(c.r * inv);
    }

    const Transform& inv_transform() const {
        const Transform& s = m_inv_src;
        if (m_inv_dirty || s.a != transform.a || s.b != transform.b || s.c != transform.c ||
            s.d != transform.d || s.e != transform.e || s.f != transform.f) {
            m_inv_src = transform; m_inv_transform = transform.inverse(); m_inv_dirty = false;
        }
        return m_inv_transform;
    }

private:
    static constexpr int LUT_SIZE = 2048;
    mutable std::vector<PM> m_lut, m_pm;
    mutable bool m_lut_valid = false, m_hard = false;
    mutable Transform m_inv_transform, m_inv_src;
    mutable bool m_inv_dirty = true;

    static inline uint32_t q8(float v) { return v <= 0.0f ? 0u : (v >= 255.0f ? 255u : static_cast<uint32_t>(v + 0.5f)); }

    PM eval_pm(float t) const {
        const size_t n = m_pm.size();
        if (n == 1 || t <= stops.front().offset) return m_pm.front();
        if (t >= stops.back().offset) return m_pm.back();
        size_t lo = 0, hi = n - 1;
        while (hi - lo > 1) { const size_t mid = (lo + hi) >> 1; if (stops[mid].offset <= t) lo = mid; else hi = mid; }
        const float f = (t - stops[lo].offset) / (stops[hi].offset - stops[lo].offset);
        return m_pm[lo] + (m_pm[hi] - m_pm[lo]) * f;
    }

    PM point_color(float t) const {
        if (spread == Spread::Repeat) t -= std::floor(t);
        else if (spread == Spread::Reflect) { t = std::fabs(t); t -= 2.0f * std::floor(t * 0.5f); if (t > 1.0f) t = 2.0f - t; }
        if (!(t > 0.0f)) t = 0.0f; else if (t > 1.0f) t = 1.0f;
        if (m_hard) return eval_pm(t);
        const float u = t * LUT_SIZE; int i = static_cast<int>(u);
        if (i >= LUT_SIZE) i = LUT_SIZE - 1;
        const float f = u - static_cast<float>(i);
        return m_lut[i] + (m_lut[i + 1] - m_lut[i]) * f;
    }

    void build() const {
        const size_t n = stops.size();
        m_pm.resize(n); m_hard = false;
        for (size_t i = 0; i < n; ++i) {
            const uint32_t c = stops[i].color; const float a = static_cast<float>(c >> 24), k = a * (1.0f / 255.0f);
            m_pm[i] = PM{static_cast<float>(c & 255u) * k, static_cast<float>((c >> 8) & 255u) * k,
                         static_cast<float>((c >> 16) & 255u) * k, a};
            if (i && stops[i].offset == stops[i - 1].offset) m_hard = true;
        }
        m_lut.resize(LUT_SIZE + 1);
        if (n) for (int i = 0; i <= LUT_SIZE; ++i) m_lut[i] = eval_pm(static_cast<float>(i) / LUT_SIZE);
        m_lut_valid = true;
    }
};

class LinearGradient : public Gradient {
public:
    float x1, y1, x2, y2;
    LinearGradient(float ax, float ay, float bx, float by) : x1(ax), y1(ay), x2(bx), y2(by) {}
    bool affine_param(float& ka, float& kb, float& kc) const override {
        const float dx = x2 - x1, dy = y2 - y1, l2 = dx * dx + dy * dy;
        if (l2 < 1e-6f) { ka = kb = kc = 0.0f; return true; }
        ka = dx / l2; kb = dy / l2; kc = -(x1 * ka + y1 * kb); return true;
    }
    float param(float gx, float gy) const override {
        float ka, kb, kc; affine_param(ka, kb, kc); return ka * gx + kb * gy + kc;
    }
};

class RadialGradient : public Gradient {
public:
    float cx, cy, r, fx, fy, fr;
    RadialGradient(float acx, float acy, float ar, float afx, float afy, float afr = 0.0f)
        : cx(acx), cy(acy), r(ar), fx(afx), fy(afy), fr(afr) {}
    float param(float tx, float ty) const override {
        constexpr float NaN = std::numeric_limits<float>::quiet_NaN();
        if (r < 1e-6f && fr < 1e-6f) return 0.0f;
        const float dx = tx - fx, dy = ty - fy, ddx = cx - fx, ddy = cy - fy, rd = r - fr;
        const float A = rd * rd - (ddx * ddx + ddy * ddy);
        const float B = 2.0f * (dx * ddx + dy * ddy + fr * rd);
        const float C = fr * fr - (dx * dx + dy * dy);
        float t1, t2;
        if (std::fabs(A) < 1e-9f) {
            if (std::fabs(B) < 1e-12f) return NaN;
            t1 = t2 = -C / B;
        } else {
            const float disc = B * B - 4.0f * A * C;
            if (disc < 0.0f) return NaN;
            const float sq = std::sqrt(disc);
            const float q = -0.5f * (B + (B >= 0.0f ? sq : -sq));
            if (q == 0.0f) t1 = t2 = 0.0f; else { t1 = q / A; t2 = C / q; }
        }
        const bool ok1 = fr + t1 * rd >= 0.0f, ok2 = fr + t2 * rd >= 0.0f;
        if (ok1 && ok2) return t1 > t2 ? t1 : t2;
        if (ok1) return t1;
        if (ok2) return t2;
        return NaN;
    }
    bool has_nan_domain() const override { return true; }
};

class ConicalGradient : public Gradient {
public:
    float cx, cy, startAngle;
    ConicalGradient(float acx, float acy, float aStart = 0.0f) : cx(acx), cy(acy), startAngle(aStart) {}
    float param(float tx, float ty) const override {
        const float t = (std::atan2(ty - cy, tx - cx) - startAngle) * 0.15915494309f;
        return t - std::floor(t);
    }
    bool wraps() const override { return true; }
};

// ======================================================================
// PATTERN (simplified: nearest-neighbor tile sampling)
// ======================================================================
class Pattern;
class Canvas2D;

struct Paint {
    enum Type { SOLID, GRADIENT, PATTERN };
    Type type; uint32_t color; Gradient* gradient; Pattern* pattern;
    Paint(uint32_t c) : type(SOLID), color(c), gradient(nullptr), pattern(nullptr) {}
    Paint(Gradient* g) : type(GRADIENT), color(0), gradient(g), pattern(nullptr) {}
    Paint(Pattern* p) : type(PATTERN), color(0), gradient(nullptr), pattern(p) {}
    inline uint32_t get_color(float x, float y, float obj_x = 0.0f, float obj_y = 0.0f, float obj_w = 1.0f, float obj_h = 1.0f, int px = 0, int py = 0) const;
    bool is_solid_opaque() const { return type == SOLID && (color >> 24) == 255; }
    bool is_opaque() const { return type == SOLID ? (color >> 24) == 255 : (gradient && gradient->is_opaque()); }
    inline bool is_visible() const;
};

class Pattern {
public:
    enum class Units { UserSpaceOnUse, ObjectBoundingBox };
    enum class ContentUnits { UserSpaceOnUse, ObjectBoundingBox };
    struct Item {
        const Shape2D* shape; Paint fill, stroke; const Image* image; const uint32_t* pixels;
        int pix_w, pix_h; float x, y, w, h;
        Item(const Shape2D* s, const Paint& f, const Paint& st)
            : shape(s), fill(f), stroke(st), image(nullptr), pixels(nullptr), pix_w(0), pix_h(0), x(0), y(0), w(0), h(0) {}
        Item(const Image* im, float ax, float ay, float aw, float ah)
            : shape(nullptr), fill(rgba(0,0,0,0)), stroke(rgba(0,0,0,0)), image(im), pixels(nullptr), pix_w(0), pix_h(0), x(ax), y(ay), w(aw), h(ah) {}
        Item(const uint32_t* px, int pw, int ph, float ax, float ay, float aw, float ah)
            : shape(nullptr), fill(rgba(0,0,0,0)), stroke(rgba(0,0,0,0)), image(nullptr), pixels(px), pix_w(pw), pix_h(ph), x(ax), y(ay), w(aw), h(ah) {}
    };
    Image* image; float x, y, width, height; Transform transform;
    Units units; ContentUnits content_units; bool repeat_x, repeat_y;
    std::vector<Item> m_items;
    mutable std::vector<uint32_t> m_buffer;
    mutable int m_buf_w = 0, m_buf_h = 0;
    mutable bool m_dirty = true;
    mutable float m_last_obj_x = -1e30f, m_last_obj_y = -1e30f, m_last_obj_w = -1.0f, m_last_obj_h = -1.0f;

    Pattern(Image* img, float w, float h, Units u = Units::UserSpaceOnUse, bool rx = true, bool ry = true)
        : image(img), x(0), y(0), width(w), height(h), units(u), content_units(ContentUnits::UserSpaceOnUse), repeat_x(rx), repeat_y(ry) {}
    Pattern(float w, float h, Units u = Units::UserSpaceOnUse, ContentUnits cu = ContentUnits::UserSpaceOnUse, bool rx = true, bool ry = true)
        : image(nullptr), x(0), y(0), width(w), height(h), units(u), content_units(cu), repeat_x(rx), repeat_y(ry) {}
    virtual ~Pattern() = default;

    void set_transform(float a, float b, float c, float d, float e, float f) { transform.set_transform(a, b, c, d, e, f); }
    Pattern& set_content_units(ContentUnits cu) { content_units = cu; m_dirty = true; return *this; }
    ContentUnits get_content_units() const { return content_units; }
    Pattern& add(const Shape2D& s, const Paint& f, const Paint& st = Paint(rgba(0,0,0,0))) { m_items.emplace_back(&s, f, st); m_dirty = true; return *this; }
    Pattern& add(const Image& img, float ix, float iy, float iw = 0.0f, float ih = 0.0f) { m_items.emplace_back(&img, ix, iy, iw, ih); m_dirty = true; return *this; }
    Pattern& add(const uint32_t* px, int pw, int ph, float ix, float iy, float iw = 0.0f, float ih = 0.0f) {
        if (px && pw > 0 && ph > 0) m_items.emplace_back(px, pw, ph, ix, iy, iw, ih);
        m_dirty = true; return *this;
    }
    inline Pattern& add(const Canvas2D& c, float ix = 0.0f, float iy = 0.0f, float iw = 0.0f, float ih = 0.0f);
    Pattern& clear() { m_items.clear(); m_dirty = true; return *this; }
    bool empty() const { return m_items.empty() && !image; }
    void prepare(float obj_x, float obj_y, float obj_w, float obj_h) const;

    uint32_t get_color(float px, float py, float obj_x = 0.0f, float obj_y = 0.0f, float obj_w = 1.0f, float obj_h = 1.0f) const {
        prepare(obj_x, obj_y, obj_w, obj_h);
        if (!image && m_items.empty()) return 0;
        float tx = px, ty = py;
        const Transform pinv = transform.inverse(); pinv.apply(tx, ty);
        if (units == Units::ObjectBoundingBox) {
            tx = (tx - obj_x) / (obj_w > 0 ? obj_w : 1.0f); ty = (ty - obj_y) / (obj_h > 0 ? obj_h : 1.0f);
        } else { tx -= x; ty -= y; }
        if (repeat_x) { tx = std::fmod(tx, width); if (tx < 0) tx += width; }
        if (repeat_y) { ty = std::fmod(ty, height); if (ty < 0) ty += height; }
        if (!repeat_x && (tx < 0 || tx >= width)) return 0;
        if (!repeat_y && (ty < 0 || ty >= height)) return 0;
        if (m_buf_w > 0 && m_buf_h > 0 && !m_buffer.empty()) {
            // Nearest-neighbor tile sampling
            int sx = (int)(tx / width * m_buf_w);
            int sy = (int)(ty / height * m_buf_h);
            sx = std::max(0, std::min(m_buf_w - 1, sx));
            sy = std::max(0, std::min(m_buf_h - 1, sy));
            return m_buffer[sy * m_buf_w + sx];
        }
        if (!image || image->getWidth() <= 0 || image->getHeight() <= 0) return 0;
        // Nearest-neighbor from source image
        const int iw = image->getWidth(), ih = image->getHeight(), ch = image->getChannels();
        const uint8_t* src = image->getData();
        int sx = (int)(tx / width * iw), sy = (int)(ty / height * ih);
        sx = std::max(0, std::min(iw - 1, sx)); sy = std::max(0, std::min(ih - 1, sy));
        const uint8_t* p = src + (size_t)sy * iw * ch + (size_t)sx * ch;
        const uint32_t r = p[0], g = ch > 2 ? p[1] : r, b = ch > 2 ? p[2] : r;
        const uint32_t a = (ch == 4) ? p[3] : (ch == 2 ? p[1] : 255);
        return (a << 24) | (b << 16) | (g << 8) | r;
    }
    bool is_opaque() const { return false; }
};

inline uint32_t Paint::get_color(float x, float y, float obj_x, float obj_y, float obj_w, float obj_h, int px, int py) const {
    if (type == SOLID) return color;
    if (type == GRADIENT) return gradient ? gradient->get_color(x, y, px, py) : 0u;
    if (type == PATTERN) return pattern ? pattern->get_color(x, y, obj_x, obj_y, obj_w, obj_h) : 0u;
    return 0u;
}
inline bool Paint::is_visible() const {
    if (type == SOLID) return (color >> 24) > 0;
    if (type == GRADIENT) return gradient != nullptr && !gradient->stops.empty();
    if (type == PATTERN) return pattern != nullptr && !pattern->empty();
    return false;
}

// ======================================================================
// MASK (simplified)
// ======================================================================
class Mask {
public:
    enum class Type { Luminance, Alpha, MatchSource };
    enum class Units { UserSpaceOnUse, ObjectBoundingBox };
    struct Item {
        const Shape2D* shape; Paint fill, stroke; const Image* image; const uint32_t* pixels;
        int pix_w, pix_h; float x, y, w, h;
        Item(const Shape2D* s, const Paint& f, const Paint& st) : shape(s), fill(f), stroke(st), image(nullptr), pixels(nullptr), pix_w(0), pix_h(0), x(0), y(0), w(0), h(0) {}
        Item(const Image* im, float ax, float ay, float aw, float ah) : shape(nullptr), fill(rgba(0,0,0,0)), stroke(rgba(0,0,0,0)), image(im), pixels(nullptr), pix_w(0), pix_h(0), x(ax), y(ay), w(aw), h(ah) {}
        Item(const uint32_t* px, int pw, int ph, float ax, float ay, float aw, float ah) : shape(nullptr), fill(rgba(0,0,0,0)), stroke(rgba(0,0,0,0)), image(nullptr), pixels(px), pix_w(pw), pix_h(ph), x(ax), y(ay), w(aw), h(ah) {}
    };
    Mask() = default;
    Mask& set_type(Type t) { m_type = t; return *this; }
    Type type() const { return m_type; }
    Type effective_type() const {
        if (m_type != Type::MatchSource) return m_type;
        for (const auto& it : m_items) if (it.shape) return Type::Luminance;
        return m_items.empty() ? Type::Luminance : Type::Alpha;
    }
    Mask& set_units(Units u) { m_units = u; return *this; }
    Units units() const { return m_units; }
    Mask& set_content_units(Units u) { m_content_units = u; return *this; }
    Units content_units() const { return m_content_units; }
    Mask& set_region(float x, float y, float w, float h) { m_rx = x; m_ry = y; m_rw = w; m_rh = h; m_region_set = true; return *this; }
    Mask& reset_region() { m_rx = -0.1f; m_ry = -0.1f; m_rw = 1.2f; m_rh = 1.2f; m_region_set = false; return *this; }
    bool has_region() const { return m_region_set; }
    float region_x() const { return m_rx; } float region_y() const { return m_ry; }
    float region_w() const { return m_rw; } float region_h() const { return m_rh; }
    Mask& set_transform(float a, float b, float c, float d, float e, float f) { m_transform.set_transform(a, b, c, d, e, f); return *this; }
    Transform& transform() { return m_transform; }
    const Transform& transform() const { return m_transform; }
    Mask& add_shape(const Shape2D& s, const Paint& fill, const Paint& stroke = Paint(rgba(0,0,0,0))) { m_items.emplace_back(&s, fill, stroke); return *this; }
    Mask& add_image(const Image& img, float x, float y, float w = 0.0f, float h = 0.0f) { m_items.emplace_back(&img, x, y, w, h); return *this; }
    Mask& add_pixels(const uint32_t* px, int pw, int ph, float x, float y, float w = 0.0f, float h = 0.0f) {
        if (px && pw > 0 && ph > 0) m_items.emplace_back(px, pw, ph, x, y, w, h); return *this;
    }
    Mask& add(const Shape2D& s, const Paint& fill, const Paint& stroke = Paint(rgba(0,0,0,0))) { return add_shape(s, fill, stroke); }
    Mask& add(const Image& img, float x, float y, float w = 0.0f, float h = 0.0f) { return add_image(img, x, y, w, h); }
    inline Mask& add(const Canvas2D& c, float x = 0.0f, float y = 0.0f, float w = 0.0f, float h = 0.0f);
    Mask& clear() { m_items.clear(); return *this; }
    bool empty() const { return m_items.empty(); }
    size_t size() const { return m_items.size(); }
    const std::vector<Item>& items() const { return m_items; }

    inline uint8_t value(uint32_t c, Type t) const {
        const uint32_t a = c >> 24; if (a == 0) return 0;
        if (t == Type::Alpha) return static_cast<uint8_t>(a);
        const uint32_t r = c & 0xFFu, g = (c >> 8) & 0xFFu, b = (c >> 16) & 0xFFu;
        uint32_t l = (13933u * r + 46871u * g + 4732u * b + 32768u) >> 16;
        if (l > 255u) l = 255u;
        return static_cast<uint8_t>((l * a + 127u) / 255u);
    }
    inline uint8_t value(uint32_t c) const { return value(c, effective_type()); }

private:
    Type m_type = Type::Luminance; Units m_units = Units::ObjectBoundingBox; Units m_content_units = Units::UserSpaceOnUse;
    float m_rx = -0.1f, m_ry = -0.1f, m_rw = 1.2f, m_rh = 1.2f; bool m_region_set = false;
    Transform m_transform; std::vector<Item> m_items;
};

// ======================================================================
// CLIP PATH (simplified)
// ======================================================================
class ClipPath {
public:
    enum class Units { UserSpaceOnUse, ObjectBoundingBox };
    enum class Rule { NonZero, EvenOdd };
    struct Item { const Shape2D* shape; Rule rule; Item(const Shape2D* s, Rule r) : shape(s), rule(r) {} };
    ClipPath() = default;
    ClipPath& set_units(Units u) { m_units = u; return *this; }
    Units units() const { return m_units; }
    ClipPath& set_transform(float a, float b, float c, float d, float e, float f) { m_transform.set_transform(a, b, c, d, e, f); return *this; }
    Transform& transform() { return m_transform; }
    const Transform& transform() const { return m_transform; }
    ClipPath& add(const Shape2D& s, Rule r = Rule::NonZero) { m_items.emplace_back(&s, r); return *this; }
    ClipPath& add(Shape2D&&, Rule = Rule::NonZero) = delete;
    ClipPath& add_shape(const Shape2D& s, Rule r = Rule::NonZero) { return add(s, r); }
    ClipPath& set_clip_path(ClipPath* p) { m_parent = p; return *this; }
    ClipPath* clip_path() const { return m_parent; }
    ClipPath& clear() { m_items.clear(); m_parent = nullptr; return *this; }
    bool empty() const { return m_items.empty(); }
    size_t size() const { return m_items.size(); }
    const std::vector<Item>& items() const { return m_items; }
private:
    Units m_units = Units::UserSpaceOnUse; Transform m_transform; ClipPath* m_parent = nullptr; std::vector<Item> m_items;
};

#endif // CANVAS2D_BASIC_STYLES_HPP