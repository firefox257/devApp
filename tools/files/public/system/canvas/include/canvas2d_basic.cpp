// canvas2d_basic.cpp
#ifndef CANVAS2D_BASIC_CPP
#define CANVAS2D_BASIC_CPP
#include "canvas2d_basic.hpp"
#include "canvas2d_basic_styles.hpp"
#include "canvas2d_basic_raster.cpp"
#include "canvas2d_basic_text.cpp"

// ======================================================================
// STATE STACK
// ======================================================================
Canvas2D& Canvas2D::save() {
    m_state_stack.push_back(CanvasState{
        m_transform, m_fill_style, m_stroke_style, m_fill_rule, m_font, m_stroke_curve_steps,
        m_blend_mode, m_composite_op, m_global_alpha,
        m_line_dash, m_line_dash_offset, m_mask, m_clip,
        m_image_smoothing, m_image_smoothing_quality, m_text_style, m_font_set});
    return *this;
}
Canvas2D& Canvas2D::restore() {
    if (m_state_stack.empty()) return *this;
    CanvasState& s = m_state_stack.back();
    m_transform = s.transform; m_inv_dirty = true;
    m_fill_style = s.fill_style; m_stroke_style = s.stroke_style; m_fill_rule = s.fill_rule;
    m_font = s.font; m_stroke_curve_steps = s.stroke_curve_steps;
    m_blend_mode = s.blend_mode; m_composite_op = s.composite_op; m_global_alpha = s.global_alpha;
    m_line_dash = std::move(s.line_dash); m_line_dash_offset = s.line_dash_offset;
    m_mask = s.mask; m_clip = s.clip;
    m_image_smoothing = s.image_smoothing; m_image_smoothing_quality = s.image_smoothing_quality;
    m_text_style = std::move(s.text_style); m_font_set = s.font_set;
    m_state_stack.pop_back();
    return *this;
}

// ======================================================================
// PATTERN PREPARATION
// ======================================================================
void Pattern::prepare(float obj_x, float obj_y, float obj_w, float obj_h) const {
    if (!m_dirty && m_last_obj_x == obj_x && m_last_obj_y == obj_y &&
        m_last_obj_w == obj_w && m_last_obj_h == obj_h) return;
    m_last_obj_x = obj_x; m_last_obj_y = obj_y; m_last_obj_w = obj_w; m_last_obj_h = obj_h;
    if (m_items.empty()) { m_buf_w = 0; m_buf_h = 0; m_buffer.clear(); m_dirty = false; return; }
    if (!(width > 0.0f) || !(height > 0.0f)) { m_buf_w = 0; m_buf_h = 0; m_buffer.clear(); m_dirty = false; return; }
    int bw = (int)std::ceil(width), bh = (int)std::ceil(height);
    if (bw < 1) bw = 1; if (bh < 1) bh = 1;
    if (bw > 2048) bw = 2048; if (bh > 2048) bh = 2048;
    m_buffer.assign(static_cast<size_t>(bw) * bh, 0u);
    m_buf_w = bw; m_buf_h = bh;
    Canvas2D ctx(bw, bh); ctx.clear(0);
    const float sx = static_cast<float>(bw) / width;
    const float sy = static_cast<float>(bh) / height;
    Transform ct; ct.scale(sx, sy); ct.translate(-x, -y);
    ctx.setTransform(ct.a, ct.b, ct.c, ct.d, ct.e, ct.f);
    auto set_paint = [&](const Paint& p, bool is_fill) {
        if (p.type == Paint::GRADIENT && p.gradient) {
            p.gradient->prepare();
            if (is_fill) ctx.fill_style(p.gradient); else ctx.stroke_style(p.gradient);
        } else if (p.type == Paint::PATTERN && p.pattern) {
            if (is_fill) ctx.fill_style(p.pattern); else ctx.stroke_style(p.pattern);
        } else {
            const uint32_t c = (p.type == Paint::SOLID) ? p.color : 0u;
            if (is_fill) ctx.fill_style(c); else ctx.stroke_style(c);
        }
    };
    for (const auto& item : m_items) {
        if (item.shape) {
            set_paint(item.fill, true); set_paint(item.stroke, false);
            ctx.path(*item.shape);
        } else if (item.image) {
            const float w = (item.w != 0.0f) ? item.w : static_cast<float>(item.image->getWidth());
            const float h = (item.h != 0.0f) ? item.h : static_cast<float>(item.image->getHeight());
            ctx.draw_image(*item.image, item.x, item.y, w, h);
        } else if (item.pixels) {
            const float w = (item.w != 0.0f) ? item.w : static_cast<float>(item.pix_w);
            const float h = (item.h != 0.0f) ? item.h : static_cast<float>(item.pix_h);
            ctx.draw_pixels(item.pixels, item.pix_w, item.pix_h, item.x, item.y, w, h);
        }
    }
    std::memcpy(m_buffer.data(), ctx.get_buffer(), static_cast<size_t>(bw) * bh * 4);
    m_dirty = false;
}

// ======================================================================
// BOUNDS, CLIPS & MASKS
// ======================================================================
void Canvas2D::shape_bounds(const Shape2D& s, float ox, float oy, float sx, float sy, float db[4], float ub[4]) const {
    float dx0 = 1e30f, dy0 = 1e30f, dx1 = -1e30f, dy1 = -1e30f;
    float ux0 = 1e30f, uy0 = 1e30f, ux1 = -1e30f, uy1 = -1e30f;
    const Transform it = m_transform.inverse();
    auto ext = [&](float x, float y) {
        dx0 = std::min(dx0, x); dx1 = std::max(dx1, x); dy0 = std::min(dy0, y); dy1 = std::max(dy1, y);
        const float ux = it.a * x + it.c * y + it.e, uy = it.b * x + it.d * y + it.f;
        ux0 = std::min(ux0, ux); ux1 = std::max(ux1, ux); uy0 = std::min(uy0, uy); uy1 = std::max(uy1, uy);
    };
    for (const auto& sp : s.fill_subpaths) for (const auto& pt : sp) ext(pt.first * sx + ox, pt.second * sy + oy);
    for (const auto& e : s.stroke_edges) {
        ext(e.x_at_ymin * sx + ox, e.y_min * sy + oy);
        ext((e.x_at_ymin + (e.y_max - e.y_min) * e.inv_slope) * sx + ox, e.y_max * sy + oy);
    }
    if (dx0 > dx1 || dy0 > dy1) { dx0 = dy0 = ux0 = uy0 = 0.0f; dx1 = dy1 = ux1 = uy1 = 0.0f; }
    db[0] = dx0; db[1] = dy0; db[2] = dx1; db[3] = dy1;
    ub[0] = ux0; ub[1] = uy0; ub[2] = ux1; ub[3] = uy1;
}

void Canvas2D::clip_union(ClipPath* cp, int bx0, int by0, int bw, int bh, const float ub[4], uint8_t* out, int depth) {
    if (!cp || depth > CLIP_MAX_DEPTH) return;
    Transform ct = m_transform; ct.multiply(cp->transform());
    if (cp->units() == ClipPath::Units::ObjectBoundingBox) {
        const float uw = (ub[2] > ub[0]) ? (ub[2] - ub[0]) : 1.0f;
        const float uh = (ub[3] > ub[1]) ? (ub[3] - ub[1]) : 1.0f;
        ct.multiply(Transform(uw, 0.0f, 0.0f, uh, ub[0], ub[1]));
    }
    const int s_tw = m_tw, s_th = m_th, s_ox = m_tox, s_oy = m_toy;
    m_tw = bw; m_th = bh; m_tox = bx0; m_toy = by0;
    const size_t n = static_cast<size_t>(bw) * static_cast<size_t>(bh);
    std::vector<uint8_t> tmp(n);
    for (const auto& item : cp->items()) {
        if (!item.shape) continue;
        Shape2D s = prepare_shape(*item.shape, ct, false, false);
        m_edges.clear();
        for (const auto& sp : s.fill_subpaths) {
            const size_t np = sp.size(); if (np < 2) continue;
            for (size_t i = 0; i < np; ++i) {
                const auto& p = sp[i]; const auto& q = sp[i + 1 == np ? 0 : i + 1];
                add_edge(p.first, p.second, q.first, q.second, 1);
            }
        }
        if (m_edges.empty()) continue;
        std::fill(tmp.begin(), tmp.end(), 0);
        raster_coverage(tmp.data(), item.rule == ClipPath::Rule::EvenOdd);
        for (size_t i = 0; i < n; ++i) if (tmp[i] > out[i]) out[i] = tmp[i];
    }
    m_tw = s_tw; m_th = s_th; m_tox = s_ox; m_toy = s_oy;
    if (ClipPath* par = cp->clip_path()) {
        std::vector<uint8_t> pv(n, 0u);
        clip_union(par, bx0, by0, bw, bh, ub, pv.data(), depth + 1);
        for (size_t i = 0; i < n; ++i) out[i] = static_cast<uint8_t>((out[i] * pv[i] + 127u) / 255u);
    }
}

void Canvas2D::render_mask_content(Mask* mk, int bx0, int by0, int bw, int bh, const float ub[4]) {
    const Transform saved_t = m_transform; const BlendMode saved_b = m_blend_mode;
    Mask* saved_mask = m_mask; ClipPath* saved_clip = m_clip;
    const float saved_ga = m_global_alpha;
    m_mask = nullptr; m_clip = nullptr; m_blend_mode = BlendMode::Normal;
    m_global_alpha = 1.0f;
    Transform ct = m_transform; ct.multiply(mk->transform());
    if (mk->content_units() == Mask::Units::ObjectBoundingBox) {
        const float uw = (ub[2] > ub[0]) ? (ub[2] - ub[0]) : 1.0f;
        const float uh = (ub[3] > ub[1]) ? (ub[3] - ub[1]) : 1.0f;
        ct.multiply(Transform(uw, 0.0f, 0.0f, uh, ub[0], ub[1]));
    }
    m_transform = ct; m_inv_dirty = true;
    set_target(m_mask_buf.data(), bw, bh, bx0, by0);
    for (const auto& item : mk->items()) {
        if (item.shape) {
            const bool ds = item.stroke.is_visible() && item.shape->line_width > 0.0f;
            Shape2D s = prepare_shape(*item.shape, ct, ds, false);
            draw_shape(s, item.fill, item.stroke);
        } else if (item.image) {
            const int iw = item.image->getWidth(), ih = item.image->getHeight();
            if (iw <= 0 || ih <= 0) continue;
            const float w = (item.w != 0.0f) ? item.w : static_cast<float>(iw);
            const float h = (item.h != 0.0f) ? item.h : static_cast<float>(ih);
            draw_pixels_impl(item.image->getData(), iw, ih, item.image->getChannels(), item.x, item.y, w, h);
        } else if (item.pixels) {
            const float w = (item.w != 0.0f) ? item.w : static_cast<float>(item.pix_w);
            const float h = (item.h != 0.0f) ? item.h : static_cast<float>(item.pix_h);
            draw_pixels_impl(reinterpret_cast<const uint8_t*>(item.pixels), item.pix_w, item.pix_h, 4, item.x, item.y, w, h);
        }
    }
    reset_target();
    m_transform = saved_t; m_inv_dirty = true;
    m_blend_mode = saved_b; m_mask = saved_mask; m_clip = saved_clip;
    m_global_alpha = saved_ga;
}

// ======================================================================
// LAYERED DRAWING ORCHESTRATOR
// ======================================================================
template <class F>
void Canvas2D::draw_layered(const float db[4], const float ub[4], F&& draw_fn) {
    ClipPath* cp = m_clip; Mask* mk = m_mask;
    const CompositeOp op = m_composite_op; const bool comp = (op != CompositeOp::SourceOver);
    if (!cp && !mk && !comp) { draw_fn(); return; }
    if (comp && op == CompositeOp::Clear) { std::fill(m_tbuf, m_tbuf + static_cast<size_t>(m_tw) * m_th, 0u); return; }
    if (!comp && cp && cp->empty()) return;
    if (!comp && mk && mk->empty()) return;

    int bx0 = static_cast<int>(std::floor(db[0])), by0 = static_cast<int>(std::floor(db[1]));
    int bx1 = static_cast<int>(std::ceil(db[2])), by1 = static_cast<int>(std::ceil(db[3]));
    bx0 = std::max(bx0, m_tox); by0 = std::max(by0, m_toy);
    bx1 = std::min(bx1, m_tox + m_tw); by1 = std::min(by1, m_toy + m_th);
    if (bx0 >= bx1 || by0 >= by1) return;
    const int bw = bx1 - bx0, bh = by1 - by0; const size_t n = static_cast<size_t>(bw) * static_cast<size_t>(bh);
    m_layer.assign(n, 0u); if (mk) m_mask_buf.assign(n, 0u); if (cp) m_clip_cov.assign(n, 0u);
    m_clip = nullptr; m_mask = nullptr;
    const BlendMode saved_blend = m_blend_mode;
    if (comp) { m_blend_mode = BlendMode::Normal; m_composite_op = CompositeOp::SourceOver; }
    set_target(m_layer.data(), bw, bh, bx0, by0); draw_fn(); reset_target();
    m_clip = cp; m_mask = mk;
    if (mk) render_mask_content(mk, bx0, by0, bw, bh, ub);
    if (cp) {
        std::fill(m_clip_cov.begin(), m_clip_cov.end(), 0);
        clip_union(cp, bx0, by0, bw, bh, ub, m_clip_cov.data(), 0);
    }
    if (comp) { m_blend_mode = saved_blend; m_composite_op = op; }
    const Mask::Type mt = mk ? mk->effective_type() : Mask::Type::Alpha;
    uint32_t* layer = m_layer.data(); const uint32_t* mb = mk ? m_mask_buf.data() : nullptr; const uint8_t* cv = cp ? m_clip_cov.data() : nullptr;
    for (size_t i = 0; i < n; ++i) {
        const uint32_t c = layer[i]; const uint32_t a = c >> 24; if (a == 0) continue;
        uint32_t f = 255;
        if (mb) f = mk->value(mb[i], mt);
        if (cv) f = (f * cv[i] + 127u) / 255u;
        if (f == 255) continue;
        layer[i] = (((a * f + 127u) / 255u) << 24) | (c & 0x00FFFFFFu);
    }
    if (comp) composite_op_buffer(layer, bw, bh, bx0, by0, op, saved_blend);
    else composite_buffer(layer, bw, bh, bx0, by0);
}

// ======================================================================
// SHAPE / PIXEL DRAW IMPLEMENTATIONS
// ======================================================================
void Canvas2D::draw_shape_impl(const Shape2D& shape, const Paint& fill_paint, const Paint& stroke_paint, float offset_x, float offset_y, float scale_x, float scale_y) {
    float obj_x = 0.0f, obj_y = 0.0f, obj_w = 1.0f, obj_h = 1.0f;
    if (fill_paint.type == Paint::PATTERN || stroke_paint.type == Paint::PATTERN) {
        float mnx, mny, mxx, mxy; raw_extent(shape, mnx, mny, mxx, mxy);
        obj_x = (mnx < mxx) ? mnx : 0.0f; obj_y = (mny < mxy) ? mny : 0.0f;
        obj_w = (mxx > mnx) ? (mxx - mnx) : 1.0f; obj_h = (mxy > mny) ? (mxy - mny) : 1.0f;
        if (fill_paint.type == Paint::PATTERN && fill_paint.pattern) fill_paint.pattern->prepare(obj_x, obj_y, obj_w, obj_h);
        if (stroke_paint.type == Paint::PATTERN && stroke_paint.pattern) stroke_paint.pattern->prepare(obj_x, obj_y, obj_w, obj_h);
    }
    if (!shape.fill_subpaths.empty() && fill_paint.is_visible()) {
        const bool even_odd = (shape.fill_rule_set ? shape.fill_rule : m_fill_rule) == FillRule::EvenOdd;
        m_edges.clear();
        for (const auto& sp : shape.fill_subpaths) {
            const size_t n = sp.size(); if (n < 2) continue;
            for (size_t i = 0; i < n; ++i) {
                const auto& p = sp[i]; const auto& q = sp[i + 1 == n ? 0 : i + 1];
                add_edge(p.first * scale_x + offset_x, p.second * scale_y + offset_y, q.first * scale_x + offset_x, q.second * scale_y + offset_y, 1);
            }
        }
        if (!m_edges.empty()) raster_edges(fill_paint, even_odd, obj_x, obj_y, obj_w, obj_h);
    }
    if (!shape.stroke_edges.empty() && stroke_paint.is_visible() && shape.line_width > 0.0f) {
        m_edges.clear(); m_edges.reserve(shape.stroke_edges.size());
        for (const auto& e : shape.stroke_edges) {
            add_edge(e.x_at_ymin * scale_x + offset_x, e.y_min * scale_y + offset_y,
                     (e.x_at_ymin + (e.y_max - e.y_min) * e.inv_slope) * scale_x + offset_x, e.y_max * scale_y + offset_y, e.dir);
        }
        if (!m_edges.empty()) raster_edges(stroke_paint, false, obj_x, obj_y, obj_w, obj_h);
    }
}

// ======================================================================
// IMAGE RENDERING (nearest-neighbor or bilinear only)
// ======================================================================
void Canvas2D::draw_pixels_impl(const uint8_t* src, int iw, int ih, int ch, float x, float y, float w, float h) {
    if (!src || iw <= 0 || ih <= 0 || ch <= 0 || w == 0.0f || h == 0.0f || !(m_global_alpha > 0.0f)) return;
    const Transform& T = m_transform;
    float min_x = 1e30f, max_x = -1e30f, min_y = 1e30f, max_y = -1e30f;
    for (int i = 0; i < 4; ++i) {
        float px = x + ((i == 1 || i == 2) ? w : 0.0f), py = y + ((i >= 2) ? h : 0.0f);
        T.apply(px, py);
        min_x = std::min(min_x, px); max_x = std::max(max_x, px); min_y = std::min(min_y, py); max_y = std::max(max_y, py);
    }
    const int x0 = std::max(m_tox, (int)std::floor(min_x)), x1 = std::min(m_tox + m_tw, (int)std::ceil(max_x));
    const int y0 = std::max(m_toy, (int)std::floor(min_y)), y1 = std::min(m_toy + m_th, (int)std::ceil(max_y));
    if (x0 >= x1 || y0 >= y1) return;
    if (!T.invertible()) return;
    const Transform it = T.inverse();
    const float inv_w = 1.0f / w, inv_h = 1.0f / h;
    const float fiw = static_cast<float>(iw), fih = static_cast<float>(ih);
    const bool nearest = !m_image_smoothing;
    const size_t stride = static_cast<size_t>(iw) * ch;

    for (int py = y0; py < y1; ++py) {
        uint32_t* dst = m_tbuf + static_cast<size_t>(py - m_toy) * m_tw;
        const float fy = py + 0.5f, fx0 = x0 + 0.5f;
        float ux = it.a * fx0 + it.c * fy + it.e, uy = it.b * fx0 + it.d * fy + it.f;
        for (int px = x0; px < x1; ++px, ux += it.a, uy += it.b) {
            const float u = (ux - x) * inv_w, v = (uy - y) * inv_h;
            if (u < 0.0f || u >= 1.0f || v < 0.0f || v >= 1.0f) continue;
            uint32_t col;
            if (nearest) {
                int sx = (int)(u * fiw), sy = (int)(v * fih);
                sx = std::max(0, std::min(iw - 1, sx)); sy = std::max(0, std::min(ih - 1, sy));
                const uint8_t* p = src + static_cast<size_t>(sy) * stride + static_cast<size_t>(sx) * ch;
                const uint32_t r = p[0], g = ch > 2 ? p[1] : r, b = ch > 2 ? p[2] : r;
                const uint32_t a = (ch == 4) ? p[3] : (ch == 2 ? p[1] : 255);
                col = (a << 24) | (b << 16) | (g << 8) | r;
            } else {
                // Bilinear
                const float su = u * fiw - 0.5f, sv = v * fih - 0.5f;
                const int ix = (int)std::floor(su), iy = (int)std::floor(sv);
                const float fx = su - ix, fy2 = sv - iy;
                auto fetch = [&](int sx2, int sy2) -> uint32_t {
                    sx2 = std::max(0, std::min(iw - 1, sx2)); sy2 = std::max(0, std::min(ih - 1, sy2));
                    const uint8_t* p = src + static_cast<size_t>(sy2) * stride + static_cast<size_t>(sx2) * ch;
                    const uint32_t r = p[0], g = ch > 2 ? p[1] : r, b = ch > 2 ? p[2] : r;
                    const uint32_t a = (ch == 4) ? p[3] : (ch == 2 ? p[1] : 255);
                    return (a << 24) | (b << 16) | (g << 8) | r;
                };
                // Simple bilinear on straight alpha
                uint32_t c00 = fetch(ix, iy), c10 = fetch(ix+1, iy), c01 = fetch(ix, iy+1), c11 = fetch(ix+1, iy+1);
                auto lerp_ch = [&](uint32_t a, uint32_t b, uint32_t c, uint32_t d, int shift) -> uint32_t {
                    float v00 = (a >> shift) & 0xFF, v10 = (b >> shift) & 0xFF, v01 = (c >> shift) & 0xFF, v11 = (d >> shift) & 0xFF;
                    float top = v00 + (v10 - v00) * fx, bot = v01 + (v11 - v01) * fx;
                    return (uint32_t)(top + (bot - top) * fy2 + 0.5f);
                };
                uint32_t rr = lerp_ch(c00, c10, c01, c11, 0);
                uint32_t gg = lerp_ch(c00, c10, c01, c11, 8);
                uint32_t bb = lerp_ch(c00, c10, c01, c11, 16);
                uint32_t aa = lerp_ch(c00, c10, c01, c11, 24);
                col = (aa << 24) | (bb << 16) | (gg << 8) | rr;
            }
            const uint32_t a = col >> 24;
            if (a == 0) continue;
            const uint32_t fa = (m_global_alpha >= 1.0f) ? a : static_cast<uint32_t>(static_cast<float>(a) * m_global_alpha + 0.5f);
            if (fa == 0) continue;
            dst[px - m_tox] = blend_core(dst[px - m_tox], col, fa, m_blend_mode);
        }
    }
}

// ======================================================================
// SHARED DRAW PLUMBING
// ======================================================================
Shape2D Canvas2D::prepare_shape(const Shape2D& shape, const Transform& T, bool do_stroke, bool context_dash, int curve_steps) const {
    Shape2D t; t.commands.reserve(shape.commands.size());
    const float sx = std::sqrt(T.a * T.a + T.b * T.b);
    const float sy = std::sqrt(T.c * T.c + T.d * T.d);
    const float maxs = std::max(std::max(sx, sy), 1e-6f);
    const float tol = 0.05f / maxs;
    constexpr float TWO_PI = 6.28318530717958647692f;
    float px = 0.0f, py = 0.0f, spx = 0.0f, spy = 0.0f; bool has = false;
    auto emit_cmd = [&](const Path2D::Command& c) {
        Path2D::Command o = c; T.apply(o.x1, o.y1);
        if (c.type == 2 || c.type == 3) T.apply(o.x2, o.y2);
        if (c.type == 3) T.apply(o.x3, o.y3);
        t.commands.push_back(o);
    };
    auto emit_pt = [&](int type, float x, float y) {
        Path2D::Command o{type, x, y, 0, 0, 0, 0}; T.apply(o.x1, o.y1); t.commands.push_back(o);
    };
    for (const auto& c : shape.commands) {
        if (c.type == 4) { emit_pt(4, spx, spy); px = spx; py = spy; has = true; continue; }
        if (c.type != 5) {
            emit_cmd(c);
            switch (c.type) {
            case 0: px = spx = c.x1; py = spy = c.y1; has = true; break;
            case 1: px = c.x1; py = c.y1; has = true; break;
            case 2: px = c.x2; py = c.y2; has = true; break;
            case 3: px = c.x3; py = c.y3; has = true; break;
            }
            continue;
        }
        const float acx = c.x1, acy = c.y1, r = c.x2, a0 = c.y2, a1 = c.x3;
        const bool ccw = c.y3 >= 0.5f;
        const float asx = acx + r * std::cos(a0), asy = acy + r * std::sin(a0);
        const float aex = acx + r * std::cos(a1), aey = acy + r * std::sin(a1);
        const bool at_center = has && ((px - acx) * (px - acx) + (py - acy) * (py - acy) < 0.25f);
        if (at_center && !t.commands.empty()) {
            float tx = asx, ty = asy; T.apply(tx, ty);
            Path2D::Command& last = t.commands.back();
            if (last.type == 2) { last.x2 = tx; last.y2 = ty; }
            else if (last.type == 3) { last.x3 = tx; last.y3 = ty; }
            else { last.x1 = tx; last.y1 = ty; }
            spx = asx; spy = asy; px = asx; py = asy;
        } else if (!has) { emit_pt(0, asx, asy); spx = asx; spy = asy; px = asx; py = asy; has = true; }
        else if ((px - asx) * (px - asx) + (py - asy) * (py - asy) > 0.25f) { emit_pt(1, asx, asy); px = asx; py = asy; }
        else { px = asx; py = asy; }
        if (r > 1e-6f) {
            float diff = a1 - a0; const bool full = std::fabs(std::fabs(diff) - TWO_PI) < 1e-4f; float eff = diff;
            if (full) eff = ccw ? -TWO_PI : TWO_PI;
            else if (ccw) { while (eff > 0.0f) eff -= TWO_PI; }
            else { while (eff < 0.0f) eff += TWO_PI; }
            if (eff != 0.0f || full) {
                float da = 2.0f * std::acos(1.0f - std::min(1.0f, tol / r)); if (da < 1e-4f) da = 1e-4f;
                int n = static_cast<int>(std::ceil(std::fabs(eff) / da));
                if (n < 4) n = 4; if (n > 4096) n = 4096;
                const float step = eff / n;
                for (int i = 1; i <= n; ++i) {
                    const float ang = a0 + i * step;
                    emit_pt(1, acx + r * std::cos(ang), acy + r * std::sin(ang));
                }
            }
        }
        px = aex; py = aey;
    }
    t.line_width = do_stroke ? shape.line_width * T.average_scale() : 0.0f;
    t.line_cap = shape.line_cap; t.line_join = shape.line_join; t.miter_limit = shape.miter_limit;
    t.fill_rule = shape.fill_rule; t.fill_rule_set = shape.fill_rule_set;
    if (do_stroke) {
        const bool shape_dash = !shape.dash_array.empty();
        if (shape_dash || context_dash) {
            const std::vector<float>& dsrc = shape_dash ? shape.dash_array : m_line_dash;
            if (!dsrc.empty()) {
                const float ds = T.average_scale(); t.dash_array = dsrc;
                for (float& v : t.dash_array) v *= ds;
                t.dash_offset = (shape_dash ? shape.dash_offset : m_line_dash_offset) * ds;
            }
        }
    }
    int steps = curve_steps > 0 ? curve_steps : m_stroke_curve_steps;
    {
        float m2 = 0.0f, cx = 0.0f, cy = 0.0f, sx0 = 0.0f, sy0 = 0.0f;
        for (const auto& c : t.commands) {
            switch (c.type) {
            case 0: cx = sx0 = c.x1; cy = sy0 = c.y1; break;
            case 1: cx = c.x1; cy = c.y1; break;
            case 2: { const float ax = cx - 2 * c.x1 + c.x2, ay = cy - 2 * c.y1 + c.y2;
                m2 = std::max(m2, ax * ax + ay * ay); cx = c.x2; cy = c.y2; break; }
            case 3: { const float ax = cx - 2 * c.x1 + c.x2, ay = cy - 2 * c.y1 + c.y2;
                const float bx = c.x1 - 2 * c.x2 + c.x3, by = c.y1 - 2 * c.y2 + c.y3;
                m2 = std::max(m2, std::max(ax * ax + ay * ay, bx * bx + by * by));
                cx = c.x3; cy = c.y3; break; }
            case 4: cx = sx0; cy = sy0; break;
            }
        }
        const int n = static_cast<int>(std::ceil(std::sqrt(0.75f * std::sqrt(m2) / 0.05f))) + 1;
        if (n < steps) steps = n < 4 ? 4 : n;
    }
    t.compile(steps);
    return t;
}

void Canvas2D::paint_shape(const Shape2D& t, bool do_fill, bool do_stroke) {
    if (do_fill)   draw_shape(t, m_fill_style, Paint(rgba(0, 0, 0, 0)));
    if (do_stroke) draw_shape(t, Paint(rgba(0, 0, 0, 0)), m_stroke_style);
}

void Canvas2D::emit(const Shape2D& t, bool do_fill, bool do_stroke) {
    if (m_mask || m_clip || m_composite_op != CompositeOp::SourceOver) {
        float db[4], ub[4]; shape_bounds(t, 0.0f, 0.0f, 1.0f, 1.0f, db, ub);
        draw_layered(db, ub, [&]() { paint_shape(t, do_fill, do_stroke); }); return;
    }
    paint_shape(t, do_fill, do_stroke);
}

// ======================================================================
// PUBLIC DRAW ENTRY POINTS
// ======================================================================
Canvas2D& Canvas2D::draw_image(const Image& img, float x, float y) {
    return draw_image(img, x, y, static_cast<float>(img.getWidth()), static_cast<float>(img.getHeight()));
}
Canvas2D& Canvas2D::draw_image(const Image& img, float x, float y, float w, float h) {
    return draw_pixels(img.getData(), img.getWidth(), img.getHeight(), img.getChannels(), x, y, w, h);
}
Canvas2D& Canvas2D::draw_pixels(const uint8_t* src, int iw, int ih, int ch, float x, float y, float w, float h) {
    if (!src || iw <= 0 || ih <= 0 || ch <= 0 || w == 0.0f || h == 0.0f) return *this;
    if (m_mask || m_clip || m_composite_op != CompositeOp::SourceOver) {
        float db[4], ub[4];
        // Simple bounds for image
        float min_x = 1e30f, max_x = -1e30f, min_y = 1e30f, max_y = -1e30f;
        for (int i = 0; i < 4; ++i) {
            float px = x + ((i == 1 || i == 2) ? w : 0.0f), py = y + ((i >= 2) ? h : 0.0f);
            m_transform.apply(px, py);
            min_x = std::min(min_x, px); max_x = std::max(max_x, px);
            min_y = std::min(min_y, py); max_y = std::max(max_y, py);
        }
        db[0] = min_x; db[1] = min_y; db[2] = max_x; db[3] = max_y;
        const Transform it = m_transform.inverse();
        float ux0 = 1e30f, uy0 = 1e30f, ux1 = -1e30f, uy1 = -1e30f;
        for (int i = 0; i < 4; ++i) {
            float px = x + ((i == 1 || i == 2) ? w : 0.0f), py = y + ((i >= 2) ? h : 0.0f);
            float ux = it.a * px + it.c * py + it.e, uy = it.b * px + it.d * py + it.f;
            ux0 = std::min(ux0, ux); ux1 = std::max(ux1, ux); uy0 = std::min(uy0, uy); uy1 = std::max(uy1, uy);
        }
        ub[0] = ux0; ub[1] = uy0; ub[2] = ux1; ub[3] = uy1;
        draw_layered(db, ub, [&]() { draw_pixels_impl(src, iw, ih, ch, x, y, w, h); }); return *this;
    }
    draw_pixels_impl(src, iw, ih, ch, x, y, w, h); return *this;
}
Canvas2D& Canvas2D::draw_shape(const Shape2D& shape, const Paint& fill_paint, const Paint& stroke_paint, float offset_x, float offset_y, float scale_x, float scale_y) {
    if (m_mask || m_clip || m_composite_op != CompositeOp::SourceOver) {
        float db[4], ub[4]; shape_bounds(shape, offset_x, offset_y, scale_x, scale_y, db, ub);
        draw_layered(db, ub, [&]() { draw_shape_impl(shape, fill_paint, stroke_paint, offset_x, offset_y, scale_x, scale_y); }); return *this;
    }
    draw_shape_impl(shape, fill_paint, stroke_paint, offset_x, offset_y, scale_x, scale_y); return *this;
}

#endif // CANVAS2D_BASIC_CPP