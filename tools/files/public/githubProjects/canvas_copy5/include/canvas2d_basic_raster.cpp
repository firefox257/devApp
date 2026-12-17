// canvas2d_basic_raster.cpp
#ifndef CANVAS2D_BASIC_RASTER_CPP
#define CANVAS2D_BASIC_RASTER_CPP
#include "canvas2d_basic.hpp"

// ======================================================================
// BLENDING (no HSL modes)
// ======================================================================
uint8_t Canvas2D::blend_channel(float b, float s, BlendMode mode) {
    float r;
    switch (mode) {
    case BlendMode::Multiply: r = b * s; break;
    case BlendMode::Screen: r = 1.0f - (1.0f - b) * (1.0f - s); break;
    case BlendMode::Overlay: r = (b < 0.5f) ? (2.0f * b * s) : (1.0f - 2.0f * (1.0f - b) * (1.0f - s)); break;
    case BlendMode::Darken: r = std::min(b, s); break;
    case BlendMode::Lighten: r = std::max(b, s); break;
    case BlendMode::ColorDodge: r = (b == 0.0f) ? 0.0f : ((s == 1.0f) ? 1.0f : std::min(1.0f, b / (1.0f - s))); break;
    case BlendMode::ColorBurn: r = (b == 1.0f) ? 1.0f : ((s == 0.0f) ? 0.0f : std::max(0.0f, 1.0f - (1.0f - b) / s)); break;
    case BlendMode::HardLight: r = (s < 0.5f) ? (2.0f * b * s) : (1.0f - 2.0f * (1.0f - b) * (1.0f - s)); break;
    case BlendMode::SoftLight: {
        const float d = (b <= 0.25f) ? ((16.0f * b - 12.0f) * b + 4.0f) * b : std::sqrt(b);
        r = (s < 0.5f) ? (b - (1.0f - 2.0f * s) * b * (1.0f - b)) : (b + (2.0f * s - 1.0f) * (d - b)); break;
    }
    case BlendMode::Difference: r = std::fabs(b - s); break;
    case BlendMode::Exclusion: r = b + s - 2.0f * b * s; break;
    default: r = s; break;
    }
    return static_cast<uint8_t>(r * 255.0f + 0.5f);
}

uint32_t Canvas2D::blend_core(uint32_t bg, uint32_t fg, uint32_t fa, BlendMode mode) {
    if (fa == 0) return bg;
    const uint32_t a_bg = bg >> 24;
    if (mode == BlendMode::Normal) {
        if (fa == 255) return fg | 0xFF000000u;
        if (a_bg == 0) return (fa << 24) | (fg & 0x00FFFFFFu);
        if (a_bg == 255) {
            const uint32_t ia = 255 - fa;
            uint32_t rb = (fg & 0x00FF00FFu) * fa + (bg & 0x00FF00FFu) * ia + 0x00800080u;
            rb = ((rb + ((rb >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu;
            uint32_t g = ((fg >> 8) & 0xFFu) * fa + ((bg >> 8) & 0xFFu) * ia + 128u;
            g = ((g + (g >> 8)) >> 8) & 0xFFu;
            return 0xFF000000u | rb | (g << 8);
        }
    }
    const uint32_t r_bg = bg & 0xFF, g_bg = (bg >> 8) & 0xFF, b_bg = (bg >> 16) & 0xFF;
    float r = (fg & 0xFF) * (1.0f / 255.0f), g = ((fg >> 8) & 0xFF) * (1.0f / 255.0f), b = ((fg >> 16) & 0xFF) * (1.0f / 255.0f);
    if (mode != BlendMode::Normal) {
        r = blend_channel(r_bg / 255.0f, r, mode) / 255.0f;
        g = blend_channel(g_bg / 255.0f, g, mode) / 255.0f;
        b = blend_channel(b_bg / 255.0f, b, mode) / 255.0f;
    }
    if (a_bg == 255 && fa == 255)
        return 0xFF000000u | (static_cast<uint32_t>(b * 255.0f + 0.5f) << 16) | (static_cast<uint32_t>(g * 255.0f + 0.5f) << 8) | static_cast<uint32_t>(r * 255.0f + 0.5f);
    const float f_fa = fa * (1.0f / 255.0f), f_bgA = a_bg * (1.0f / 255.0f), inv_fa = 1.0f - f_fa;
    uint32_t outA = fa + static_cast<uint32_t>(a_bg * inv_fa);
    if (outA == 0) return 0; if (outA > 255) outA = 255;
    const float k = 255.0f / outA;
    auto mix = [&](float s, uint32_t d) { return std::min(255u, static_cast<uint32_t>(((s * 255.0f) * f_fa + d * f_bgA * inv_fa) * k + 0.5f)); };
    return (outA << 24) | (mix(b, b_bg) << 16) | (mix(g, g_bg) << 8) | mix(r, r_bg);
}

uint32_t Canvas2D::blendColors(uint32_t bg, uint32_t fg, float coverage, BlendMode mode) {
    if (coverage <= 0.0f) return bg;
    if (coverage > 1.0f) coverage = 1.0f;
    return blend_core(bg, fg, static_cast<uint32_t>((fg >> 24) * coverage + 0.5f), mode);
}

// ======================================================================
// PORTER-DUFF COMPOSITING
// ======================================================================
uint32_t Canvas2D::composite_core(uint32_t bg, uint32_t fg, uint32_t fa, BlendMode mode, CompositeOp op) {
    if (op == CompositeOp::SourceOver) return blend_core(bg, fg, fa, mode);
    const uint32_t a_bg = bg >> 24;
    const uint32_t srgb = fg & 0x00FFFFFFu, drgb = bg & 0x00FFFFFFu;
    switch (op) {
    case CompositeOp::Clear: return 0;
    case CompositeOp::Copy: return fa ? ((fa << 24) | srgb) : 0;
    case CompositeOp::SourceIn: { const uint32_t oa = (fa * a_bg + 127u) / 255u; return oa ? ((oa << 24) | srgb) : 0; }
    case CompositeOp::SourceOut: { const uint32_t oa = (fa * (255u - a_bg) + 127u) / 255u; return oa ? ((oa << 24) | srgb) : 0; }
    case CompositeOp::DestinationIn: { const uint32_t oa = (a_bg * fa + 127u) / 255u; return oa ? ((oa << 24) | drgb) : 0; }
    case CompositeOp::DestinationOut: { const uint32_t oa = (a_bg * (255u - fa) + 127u) / 255u; return oa ? ((oa << 24) | drgb) : 0; }
    default: break;
    }
    if (mode == BlendMode::Normal) {
        if (op == CompositeOp::DestinationOver) return blend_core(fg, bg, a_bg, BlendMode::Normal);
        if (op == CompositeOp::SourceAtop) {
            if (a_bg == 0) return 0;
            const uint32_t ia = 255u - fa;
            const uint32_t r = ((fg & 0xFFu) * fa + (bg & 0xFFu) * ia + 127u) / 255u;
            const uint32_t g = (((fg >> 8) & 0xFFu) * fa + ((bg >> 8) & 0xFFu) * ia + 127u) / 255u;
            const uint32_t b = (((fg >> 16) & 0xFFu) * fa + ((bg >> 16) & 0xFFu) * ia + 127u) / 255u;
            return (a_bg << 24) | (b << 16) | (g << 8) | r;
        }
        if (op == CompositeOp::DestinationAtop) {
            if (fa == 0) return 0;
            const uint32_t ia = 255u - a_bg;
            const uint32_t r = ((bg & 0xFFu) * a_bg + (fg & 0xFFu) * ia + 127u) / 255u;
            const uint32_t g = (((bg >> 8) & 0xFFu) * a_bg + ((fg >> 8) & 0xFFu) * ia + 127u) / 255u;
            const uint32_t b = (((bg >> 16) & 0xFFu) * a_bg + ((fg >> 16) & 0xFFu) * ia + 127u) / 255u;
            return (fa << 24) | (b << 16) | (g << 8) | r;
        }
    }
    // Fallback: full float path for blend+composite combos
    const float as = fa * (1.0f / 255.0f), ab = a_bg * (1.0f / 255.0f);
    float Fa, Fb;
    switch (op) {
    case CompositeOp::SourceAtop:      Fa = ab;        Fb = 1.0f - as; break;
    case CompositeOp::DestinationOver: Fa = 1.0f - ab; Fb = 1.0f;      break;
    case CompositeOp::DestinationAtop: Fa = 1.0f - ab; Fb = as;        break;
    default:                           Fa = 1.0f;      Fb = 1.0f - as; break;
    }
    float r = (fg & 0xFFu) * (1.0f / 255.0f), g = ((fg >> 8) & 0xFFu) * (1.0f / 255.0f), b = ((fg >> 16) & 0xFFu) * (1.0f / 255.0f);
    const float dr = (bg & 0xFFu) * (1.0f / 255.0f), dg = ((bg >> 8) & 0xFFu) * (1.0f / 255.0f), dbl = ((bg >> 16) & 0xFFu) * (1.0f / 255.0f);
    if (mode != BlendMode::Normal && a_bg != 0 && fa != 0) {
        r = blend_channel(dr, r, mode) * (1.0f / 255.0f);
        g = blend_channel(dg, g, mode) * (1.0f / 255.0f);
        b = blend_channel(dbl, b, mode) * (1.0f / 255.0f);
        r = (1.0f - ab) * (fg & 0xFFu) * (1.0f/255.0f) + ab * r;
        g = (1.0f - ab) * ((fg >> 8) & 0xFFu) * (1.0f/255.0f) + ab * g;
        b = (1.0f - ab) * ((fg >> 16) & 0xFFu) * (1.0f/255.0f) + ab * b;
    }
    const float ks = as * Fa, kb = ab * Fb, ao = ks + kb;
    if (ao <= 1e-6f) return 0;
    const float inv = 1.0f / ao;
    auto ch = [&](float s, float d) -> uint32_t {
        const float v = (s * ks + d * kb) * inv;
        if (v <= 0.0f) return 0u; if (v >= 1.0f) return 255u;
        return static_cast<uint32_t>(v * 255.0f + 0.5f);
    };
    uint32_t oa = static_cast<uint32_t>(ao * 255.0f + 0.5f);
    if (oa > 255u) oa = 255u; if (oa == 0u) return 0u;
    return (oa << 24) | (ch(b, dbl) << 16) | (ch(g, dg) << 8) | ch(r, dr);
}

// ======================================================================
// NON-AA RASTERIZER CORE
// ======================================================================
void Canvas2D::raw_extent(const Shape2D& s, float& x0, float& y0, float& x1, float& y1) {
    x0 = y0 = 1e30f; x1 = y1 = -1e30f;
    auto ext = [&](float x, float y) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); };
    for (const auto& sp : s.fill_subpaths) for (const auto& pt : sp) ext(pt.first, pt.second);
    for (const auto& e : s.stroke_edges) {
        ext(e.x_at_ymin, e.y_min);
        ext(e.x_at_ymin + (e.y_max - e.y_min) * e.inv_slope, e.y_max);
    }
}

template <class RowFn>
void Canvas2D::raster_scanlines(bool even_odd, RowFn&& emit_row) {
    if (m_edges.empty()) return;
    std::sort(m_edges.begin(), m_edges.end(), [](const Edge& a, const Edge& b) { return a.y_min < b.y_min; });
    float max_y = -1e30f;
    for (const auto& e : m_edges) if (e.y_max > max_y) max_y = e.y_max;
    const int start_y = std::max(m_toy, static_cast<int>(std::floor(m_edges.front().y_min)));
    const int end_y = std::min(m_toy + m_th - 1, static_cast<int>(std::ceil(max_y)));
    if (start_y > end_y) { m_edges.clear(); return; }

    struct ActiveEdge { float y_max, x, dx; int dir; };
    std::vector<ActiveEdge> active;
    const size_t ne = m_edges.size();
    size_t next = 0;

    for (int gy = start_y; gy <= end_y; ++gy) {
        const float sy = gy + 0.5f;
        // Add new edges
        while (next < ne && m_edges[next].y_min <= sy) {
            const Edge& e = m_edges[next++];
            if (e.y_max > sy) active.push_back({e.y_max, e.x_at_ymin + (sy - e.y_min) * e.inv_slope, e.inv_slope, e.dir});
        }
        // Remove dead edges
        size_t n = 0;
        for (size_t i = 0; i < active.size(); ++i) if (active[i].y_max > sy) active[n++] = active[i];
        active.resize(n);
        if (n == 0) continue;
        // Sort by X
        std::sort(active.begin(), active.end(), [](const ActiveEdge& a, const ActiveEdge& b) { return a.x < b.x; });
        // Emit spans
        if (even_odd) {
            for (size_t i = 0; i + 1 < n; i += 2)
                emit_row(gy, active[i].x, active[i + 1].x);
        } else {
            int wind = 0; float span_start = 0.0f;
            for (size_t i = 0; i < n; ++i) {
                const int prev = wind; wind += active[i].dir;
                if (prev == 0 && wind != 0) span_start = active[i].x;
                else if (prev != 0 && wind == 0) emit_row(gy, span_start, active[i].x);
            }
        }
        // Advance X
        for (size_t i = 0; i < n; ++i) active[i].x += active[i].dx;
    }
    m_edges.clear();
}

void Canvas2D::raster_edges(const Paint& paint, bool even_odd, float obj_x, float obj_y, float obj_w, float obj_h) {
    const float ga = m_global_alpha;
    if (!(ga > 0.0f)) { m_edges.clear(); return; }
    const bool solid = paint.type == Paint::SOLID;
    const bool normal = m_blend_mode == BlendMode::Normal;
    const bool full_ga = ga >= 1.0f;
    const bool fast_opaque = paint.is_solid_opaque() && normal && full_ga;
    const uint32_t solid_c = paint.color;
    Transform it; if (!solid) it = inv();

    raster_scanlines(even_odd, [&](int gy, float xl, float xr) {
        int x0 = std::max(m_tox, static_cast<int>(std::ceil(xl)));
        int x1 = std::min(m_tox + m_tw, static_cast<int>(std::ceil(xr)));
        if (x0 >= x1) return;
        uint32_t* row = m_tbuf + static_cast<size_t>(gy - m_toy) * m_tw;
        for (int x = x0; x < x1; ++x) {
            if (fast_opaque) { row[x - m_tox] = solid_c; continue; }
            uint32_t c;
            if (solid) c = solid_c;
            else {
                const float fx = static_cast<float>(x) + 0.5f, fy = static_cast<float>(gy) + 0.5f;
                c = paint.get_color(it.a * fx + it.c * fy + it.e, it.b * fx + it.d * fy + it.f, obj_x, obj_y, obj_w, obj_h, x, gy);
            }
            if (full_ga && normal && (c >> 24) == 255u) { row[x - m_tox] = c; continue; }
            row[x - m_tox] = blendColors(row[x - m_tox], c, ga, m_blend_mode);
        }
    });
}

void Canvas2D::raster_coverage(uint8_t* cov, bool even_odd) {
    raster_scanlines(even_odd, [&](int gy, float xl, float xr) {
        int x0 = std::max(m_tox, static_cast<int>(std::ceil(xl)));
        int x1 = std::min(m_tox + m_tw, static_cast<int>(std::ceil(xr)));
        uint8_t* row = cov + static_cast<size_t>(gy - m_toy) * m_tw;
        for (int x = x0; x < x1; ++x) row[x - m_tox] = 255;
    });
}

void Canvas2D::composite_buffer(const uint32_t* src, int sw, int sh, int off_x, int off_y) {
    const int start_x = std::max(m_tox, off_x), start_y = std::max(m_toy, off_y);
    const int end_x = std::min(m_tox + m_tw, off_x + sw), end_y = std::min(m_toy + m_th, off_y + sh);
    for (int y = start_y; y < end_y; ++y) {
        const uint32_t* src_row = src + static_cast<size_t>(y - off_y) * sw;
        uint32_t* dst_row = m_tbuf + static_cast<size_t>(y - m_toy) * m_tw;
        for (int x = start_x; x < end_x; ++x) {
            const uint32_t fg = src_row[x - off_x];
            if (fg >> 24) dst_row[x - m_tox] = blend_core(dst_row[x - m_tox], fg, fg >> 24, m_blend_mode);
        }
    }
}

void Canvas2D::composite_op_buffer(const uint32_t* src, int sw, int sh, int off_x, int off_y, CompositeOp op, BlendMode mode) {
    const int start_x = std::max(m_tox, off_x), start_y = std::max(m_toy, off_y);
    const int end_x = std::min(m_tox + m_tw, off_x + sw), end_y = std::min(m_toy + m_th, off_y + sh);
    for (int y = start_y; y < end_y; ++y) {
        const uint32_t* src_row = src + static_cast<size_t>(y - off_y) * sw;
        uint32_t* dst_row = m_tbuf + static_cast<size_t>(y - m_toy) * m_tw;
        for (int x = start_x; x < end_x; ++x) {
            const uint32_t fg = src_row[x - off_x];
            dst_row[x - m_tox] = composite_core(dst_row[x - m_tox], fg, fg >> 24, mode, op);
        }
    }
}

#endif // CANVAS2D_BASIC_RASTER_CPP