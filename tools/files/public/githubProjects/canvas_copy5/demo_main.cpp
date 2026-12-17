// demo_main.cpp
//
// Animated Canvas2D + Autogen WASM demo.
// Renders into a Canvas2D pixel buffer and exports it to JavaScript.
//
// Build with your Autogen WASM toolchain using flags similar to:
//
//   -O2 -std=c++20 -pthread -fno-exceptions -fno-rtti
//   -matomics -mbulk-memory -mshared-memory
//
// Adjust the Canvas2D include path to match your project layout.

#include <autogen.hpp>
#include <canvas2d.cpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

// ----------------------------------------------------------------------------
// Autogen worker topology.
// This demo only uses worker 0 directly, but Autogen requires the topology
// macros before exported functions.
// ----------------------------------------------------------------------------
ag_dedicated_thread_count(1);
ag_undedicated_thread_count(2);

static Canvas2D* g_canvas = nullptr;

// ----------------------------------------------------------------------------
// Small helpers
// ----------------------------------------------------------------------------

static uint8_t demo_u8(float v) {
    if (!(v > 0.0f)) return 0;
    if (v >= 255.0f) return 255;
    return static_cast<uint8_t>(v + 0.5f);
}

static void demo_palette(int i, float& r, float& g, float& b) {
    switch (i & 7) {
        case 0:
            r = 255.0f;
            g = 110.0f;
            b = 130.0f;
            break;

        case 1:
            r = 255.0f;
            g = 185.0f;
            b =  90.0f;
            break;

        case 2:
            r = 140.0f;
            g = 255.0f;
            b = 140.0f;
            break;

        case 3:
            r =  90.0f;
            g = 210.0f;
            b = 255.0f;
            break;

        case 4:
            r = 150.0f;
            g = 130.0f;
            b = 255.0f;
            break;

        case 5:
            r = 255.0f;
            g = 120.0f;
            b = 230.0f;
            break;

        case 6:
            r =  95.0f;
            g = 255.0f;
            b = 220.0f;
            break;

        default:
            r = 255.0f;
            g = 255.0f;
            b = 255.0f;
            break;
    }
}

static void demo_reset_paint(Canvas2D& c) {
    // Important:
    // If a gradient/pattern pointer was set as a style, clear it before
    // deleting the paint server. Otherwise the canvas state may hold a
    // dangling pointer.
    c.fill_style(rgba(0, 0, 0, 0));
    c.stroke_style(rgba(0, 0, 0, 0));
}

static void demo_reset_path_state(Path2D& s) {
    s.commands.clear();

    s.current_x = 0.0f;
    s.current_y = 0.0f;
    s.start_x = 0.0f;
    s.start_y = 0.0f;
    s.has_start = false;

    s.last_cubic_x = 0.0f;
    s.last_cubic_y = 0.0f;
    s.last_quad_x = 0.0f;
    s.last_quad_y = 0.0f;
    s.has_cubic_ctrl = false;
    s.has_quad_ctrl = false;
}

static void demo_make_fullscreen(Shape2D& s, float w, float h) {
    demo_reset_path_state(s);

    s.mt(0.0f, 0.0f)
     .lt(w, 0.0f)
     .lt(w, h)
     .lt(0.0f, h)
     .close();

    s.clear_dash();
    s.set_line_width(0.0f);
}

static void demo_make_circle(Shape2D& s, float cx, float cy, float r) {
    if (!(r > 0.0f)) {
        r = 0.1f;
    }

    constexpr float TWO_PI = 6.28318530717958647692f;

    demo_reset_path_state(s);

    // Start at the rightmost point of the circle, then arc around.
    s.mt(cx + r, cy)
     .at(cx, cy, r, 0.0f, TWO_PI, false)
     .close();

    s.clear_dash();
    s.set_line_width(0.0f);
}

static void demo_make_centered_rect(Shape2D& s, float hw, float hh) {
    demo_reset_path_state(s);

    s.mt(-hw, -hh)
     .lt( hw, -hh)
     .lt( hw,  hh)
     .lt(-hw,  hh)
     .close();

    s.clear_dash();
    s.set_line_width(0.0f);
}

// ----------------------------------------------------------------------------
// Exports
// ----------------------------------------------------------------------------

ag_export(init_demo)
uint32_t init_demo(uint32_t w, uint32_t h) {
    if (g_canvas) {
        delete g_canvas;
        g_canvas = nullptr;
    }

    if (w == 0 || h == 0) {
        return 0;
    }

    g_canvas = new Canvas2D(static_cast<int>(w), static_cast<int>(h));
    return g_canvas ? 1 : 0;
}

ag_export(delete_demo)
uint32_t delete_demo() {
    if (g_canvas) {
        delete g_canvas;
        g_canvas = nullptr;
    }

    return 1;
}

ag_export(get_width)
uint32_t get_width() {
    return g_canvas ? static_cast<uint32_t>(g_canvas->get_width()) : 0;
}

ag_export(get_height)
uint32_t get_height() {
    return g_canvas ? static_cast<uint32_t>(g_canvas->get_height()) : 0;
}

ag_export(get_buffer_ptr)
uint32_t get_buffer_ptr() {
    if (!g_canvas) {
        return 0;
    }

    return static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(g_canvas->get_buffer())
    );
}

ag_export(render)
uint32_t render(uint32_t time_ms) {
    if (!g_canvas) {
        return 0;
    }

    const float w = static_cast<float>(g_canvas->get_width());
    const float h = static_cast<float>(g_canvas->get_height());

    if (!(w > 0.0f) || !(h > 0.0f)) {
        return 0;
    }

    float t = static_cast<float>(time_ms) * 0.001f;

    // Keep trig input precision bounded.
    t = std::fmod(t, 7200.0f);

    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float base = std::min(w, h);

    g_canvas->blend_mode(BlendMode::Normal)
            .composite_op(CompositeOp::SourceOver)
            .global_alpha(1.0f);

    Shape2D full;
    demo_make_fullscreen(full, w, h);

    // ------------------------------------------------------------------------
    // 1. Animated background gradient
    // ------------------------------------------------------------------------
    const float bg_pulse = 0.5f + 0.5f * std::sin(t * 0.55f);

    LinearGradient* bg = new LinearGradient(0.0f, 0.0f, 0.0f, h);

    bg->add_stop(0.0f, rgba(10, 14, 30, 255));
    bg->add_stop(0.55f, rgba(demo_u8(30.0f + 20.0f * bg_pulse),
                             18,
                             demo_u8(60.0f + 28.0f * bg_pulse),
                             255));
    bg->add_stop(1.0f, rgba(8, 8, 18, 255));

    g_canvas->fill_style(bg).path(full);

    demo_reset_paint(*g_canvas);
    delete bg;

    // ------------------------------------------------------------------------
    // 2. Center glow
    // ------------------------------------------------------------------------
    const float glow_pulse = 0.5f + 0.5f * std::sin(t * 1.7f);
    const float glow_r = base * (0.24f + 0.06f * glow_pulse);

    RadialGradient* glow = new RadialGradient(
        cx,
        cy,
        glow_r,
        cx - glow_r * 0.15f,
        cy - glow_r * 0.20f,
        0.0f
    );

    glow->add_stop(0.0f, rgba(150, 210, 255, demo_u8(60.0f + 35.0f * glow_pulse)));
    glow->add_stop(0.45f, rgba(90, 120, 255, demo_u8(28.0f + 22.0f * glow_pulse)));
    glow->add_stop(1.0f, rgba(0, 0, 40, 0));

    g_canvas->blend_mode(BlendMode::Screen)
            .fill_style(glow)
            .path(full);

    demo_reset_paint(*g_canvas);
    delete glow;

    // ------------------------------------------------------------------------
    // 3. Rotating dashed ring with conical gradient
    // ------------------------------------------------------------------------
    const float ring_r =
        base * 0.33f +
        base * 0.02f * std::sin(t * 1.15f);

    Shape2D ring;
    demo_make_circle(ring, cx, cy, ring_r);

    ring.set_line_width(base * 0.016f)
        .set_line_cap(Shape2D::CAP_ROUND)
        .set_line_join(Shape2D::JOIN_ROUND)
        .set_dash_array({28.0f, 18.0f})
        .set_dash_offset(-t * 100.0f);

    ConicalGradient* ring_paint = new ConicalGradient(cx, cy, t * 0.85f);

    ring_paint->add_stop(0.00f, rgba(255,  80,  80, 255));
    ring_paint->add_stop(0.20f, rgba(255, 200,  80, 255));
    ring_paint->add_stop(0.40f, rgba( 80, 255, 120, 255));
    ring_paint->add_stop(0.60f, rgba( 80, 180, 255, 255));
    ring_paint->add_stop(0.80f, rgba(200,  80, 255, 255));
    ring_paint->add_stop(1.00f, rgba(255,  80,  80, 255));

    g_canvas->blend_mode(BlendMode::Screen)
            .stroke_style(ring_paint)
            .path(ring);

    demo_reset_paint(*g_canvas);
    delete ring_paint;

    // ------------------------------------------------------------------------
    // 4. Orbiting glowing blobs
    // ------------------------------------------------------------------------
    Shape2D orb;

    g_canvas->blend_mode(BlendMode::Screen);

    for (int i = 0; i < 12; ++i) {
        const float fi = static_cast<float>(i);

        const float angle =
            t * (0.55f + 0.03f * fi) +
            fi * 0.5235987756f; // ~30 degrees

        const float orbit =
            base * (0.16f + 0.042f * fi) +
            base * 0.012f * std::sin(t * 0.85f + fi * 0.7f);

        const float x = cx + std::cos(angle) * orbit;
        const float y = cy + std::sin(angle) * orbit * 0.64f;

        const float pulse =
            0.5f + 0.5f * std::sin(t * 2.1f + fi * 1.3f);

        const float radius = base * (0.015f + 0.010f * pulse);

        float rr = 0.0f;
        float gg = 0.0f;
        float bb = 0.0f;
        demo_palette(i, rr, gg, bb);

        demo_make_circle(orb, x, y, radius);

        RadialGradient* orb_paint = new RadialGradient(
            x,
            y,
            radius * 2.4f,
            x - radius * 0.35f,
            y - radius * 0.35f,
            0.0f
        );

        orb_paint->add_stop(0.0f, rgba(demo_u8(rr * 0.35f + 165.0f),
                                       demo_u8(gg * 0.35f + 165.0f),
                                       demo_u8(bb * 0.35f + 165.0f),
                                       235));

        orb_paint->add_stop(0.35f, rgba(demo_u8(rr), demo_u8(gg), demo_u8(bb), 165));
        orb_paint->add_stop(1.0f, rgba(demo_u8(rr), demo_u8(gg), demo_u8(bb), 0));

        g_canvas->fill_style(orb_paint).path(orb);

        demo_reset_paint(*g_canvas);
        delete orb_paint;
    }

    // ------------------------------------------------------------------------
    // 5. Spinning shards
    // ------------------------------------------------------------------------
    Shape2D shard;
    demo_make_centered_rect(shard, base * 0.020f, base * 0.020f);

    g_canvas->blend_mode(BlendMode::Normal);

    for (int i = 0; i < 9; ++i) {
        const float fi = static_cast<float>(i);

        const float angle = t * 0.9f + fi * 0.6981317008f; // ~40 degrees

        const float x = cx + std::cos(angle) * base * 0.42f;
        const float y = cy + std::sin(angle * 1.25f) * base * 0.30f;

        const float s = 0.75f + 0.35f * std::sin(t * 2.2f + fi);

        const uint8_t alpha =
            demo_u8(135.0f + 85.0f * std::sin(t * 1.8f + fi * 0.9f));

        float rr = 0.0f;
        float gg = 0.0f;
        float bb = 0.0f;
        demo_palette(i + 3, rr, gg, bb);

        g_canvas->save();

        g_canvas->translate(x, y)
                .rotate(angle * 1.8f)
                .scale(s, s);

        g_canvas->fill_style(rgba(demo_u8(rr), demo_u8(gg), demo_u8(bb), alpha))
                .path(shard);

        g_canvas->restore();
    }

    // Final state cleanup.
    g_canvas->blend_mode(BlendMode::Normal)
            .composite_op(CompositeOp::SourceOver)
            .global_alpha(1.0f);

    demo_reset_paint(*g_canvas);

    return 1;
}