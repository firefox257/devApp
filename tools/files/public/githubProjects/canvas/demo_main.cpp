// demo_main.cpp
//
// Speed-optimized animated Canvas2D + Autogen WASM demo with profiling.
//
// Build with your Autogen WASM toolchain using flags similar to:
//
//   -O2 -std=c++20 -pthread -fno-exceptions -fno-rtti
//   -matomics -mbulk-memory -mshared-memory
//

#include <autogen.hpp>
#include "canvas2d.hpp"

// Include implementation so all Canvas2D methods are compiled into this module.
#include "canvas2d.cpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>

// ----------------------------------------------------------------------------
// Autogen worker topology.
// ----------------------------------------------------------------------------
ag_dedicated_thread_count(1);
ag_undedicated_thread_count(2);

static Canvas2D* g_canvas = nullptr;

// Cached paint servers. Do NOT allocate/free these every frame.
static RadialGradient* g_glow = nullptr;

// ----------------------------------------------------------------------------
// Profiling data
//
// Layout of g_perf as Float32Array:
//
//   [0] = frames averaged
//   [1] = total C++ render average ms
//   [2] = clear average ms
//   [3] = glow average ms
//   [4] = ring average ms
//   [5] = orbs average ms
//   [6] = shards average ms
//   [7] = total rendered frames
//
// ----------------------------------------------------------------------------
static float* g_perf = nullptr;

static uint32_t g_total_frames = 0;
static uint32_t g_acc_frames = 0;

// Indices:
// 0 unused
// 1 total
// 2 clear
// 3 glow
// 4 ring
// 5 orbs
// 6 shards
static double g_acc[7] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};

static constexpr uint32_t PERF_FLOATS = 8;
static constexpr uint32_t PERF_UPDATE_FRAMES = 30;

// ----------------------------------------------------------------------------
// Quality/perf knobs
// ----------------------------------------------------------------------------

// Reduced counts for speed. Increase if you have headroom.
static constexpr int ORB_COUNT = 8;
static constexpr int SHARD_COUNT = 6;

// Screen blending is more expensive than normal alpha blending.
// Keep this false for maximum speed.
static constexpr bool USE_SCREEN_ORBS = false;

// ----------------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------------

static uint8_t demo_u8(float v) {
    if (!(v > 0.0f)) return 0;
    if (v >= 255.0f) return 255;
    return static_cast<uint8_t>(v + 0.5f);
}

static double demo_now_ms() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double, std::milli>(
        clock::now().time_since_epoch()
    ).count();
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

static void demo_make_circle(Shape2D& s, float cx, float cy, float r) {
    if (!(r > 0.0f)) {
        r = 0.1f;
    }

    constexpr float TWO_PI = 6.28318530717958647692f;

    demo_reset_path_state(s);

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

    if (!g_perf) {
        g_perf = static_cast<float*>(std::malloc(sizeof(float) * PERF_FLOATS));
    }

    if (g_perf) {
        for (uint32_t i = 0; i < PERF_FLOATS; ++i) {
            g_perf[i] = 0.0f;
        }
    }

    g_total_frames = 0;
    g_acc_frames = 0;

    for (int i = 0; i < 7; ++i) {
        g_acc[i] = 0.0;
    }

    return g_canvas ? 1 : 0;
}

ag_export(delete_demo)
uint32_t delete_demo() {
    if (g_canvas) {
        delete g_canvas;
        g_canvas = nullptr;
    }

    if (g_glow) {
        delete g_glow;
        g_glow = nullptr;
    }

    if (g_perf) {
        std::free(g_perf);
        g_perf = nullptr;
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

ag_export(get_perf_ptr)
uint32_t get_perf_ptr() {
    if (!g_perf) {
        g_perf = static_cast<float*>(std::malloc(sizeof(float) * PERF_FLOATS));

        if (g_perf) {
            for (uint32_t i = 0; i < PERF_FLOATS; ++i) {
                g_perf[i] = 0.0f;
            }
        }
    }

    return static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(g_perf)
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
    t = std::fmod(t, 7200.0f);

    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float base = std::min(w, h);

    const double frame_start = demo_now_ms();
    double section_start = frame_start;

    g_canvas->blend_mode(BlendMode::Normal)
            .composite_op(CompositeOp::SourceOver)
            .global_alpha(1.0f);

    // ------------------------------------------------------------------------
    // Section: clear
    // ------------------------------------------------------------------------
    g_canvas->clear(rgba(8, 10, 20, 255));

    double now = demo_now_ms();
    g_acc[2] += now - section_start;
    section_start = now;

    // ------------------------------------------------------------------------
    // Section: center glow
    //
    // Uses one cached radial gradient. The gradient stops are built once.
    // Only geometry fields are changed per frame.
    // ------------------------------------------------------------------------
    const float glow_pulse = 0.5f + 0.5f * std::sin(t * 1.7f);
    const float glow_r = base * (0.22f + 0.05f * glow_pulse);

    if (!g_glow) {
        g_glow = new RadialGradient(
            cx,
            cy,
            glow_r,
            cx - glow_r * 0.12f,
            cy - glow_r * 0.16f,
            0.0f
        );

        g_glow->add_stop(0.0f, rgba(150, 210, 255, 235));
        g_glow->add_stop(0.45f, rgba(90, 120, 255, 110));
        g_glow->add_stop(1.0f, rgba(0, 0, 40, 0));
    }

    g_glow->cx = cx;
    g_glow->cy = cy;
    g_glow->r = glow_r;
    g_glow->fx = cx - glow_r * 0.12f;
    g_glow->fy = cy - glow_r * 0.16f;
    g_glow->fr = 0.0f;

    Shape2D glow_shape;
    demo_make_circle(glow_shape, cx, cy, glow_r);

    g_canvas->blend_mode(BlendMode::Screen)
            .global_alpha(0.28f + 0.18f * glow_pulse)
            .fill_style(g_glow)
            .path(glow_shape);

    g_canvas->blend_mode(BlendMode::Normal)
            .global_alpha(1.0f);

    demo_reset_paint(*g_canvas);

    now = demo_now_ms();
    g_acc[3] += now - section_start;
    section_start = now;

    // ------------------------------------------------------------------------
    // Section: dashed ring
    //
    // Solid stroke is much cheaper than a gradient stroke.
    // ------------------------------------------------------------------------
    const float ring_r =
        base * 0.34f +
        base * 0.015f * std::sin(t * 1.1f);

    Shape2D ring;
    demo_make_circle(ring, cx, cy, ring_r);

    ring.set_line_width(base * 0.012f)
        .set_line_cap(Shape2D::CAP_ROUND)
        .set_line_join(Shape2D::JOIN_ROUND)
        .set_dash_array({24.0f, 16.0f})
        .set_dash_offset(-t * 80.0f);

    float rr = 0.0f;
    float gg = 0.0f;
    float bb = 0.0f;
    demo_palette(3, rr, gg, bb);

    g_canvas->stroke_style(rgba(demo_u8(rr), demo_u8(gg), demo_u8(bb), 210))
            .path(ring);

    g_canvas->stroke_style(rgba(0, 0, 0, 0));

    now = demo_now_ms();
    g_acc[4] += now - section_start;
    section_start = now;

    // ------------------------------------------------------------------------
    // Section: orbiting blobs
    //
    // Solid fills are significantly faster than many radial gradients.
    // ------------------------------------------------------------------------
    Shape2D orb;

    const BlendMode orb_blend =
        USE_SCREEN_ORBS ? BlendMode::Screen : BlendMode::Normal;

    g_canvas->blend_mode(orb_blend);

    for (int i = 0; i < ORB_COUNT; ++i) {
        const float fi = static_cast<float>(i);

        const float angle =
            t * (0.55f + 0.035f * fi) +
            fi * 0.7853981634f;

        const float orbit =
            base * (0.16f + 0.05f * fi) +
            base * 0.012f * std::sin(t * 0.85f + fi * 0.7f);

        const float x = cx + std::cos(angle) * orbit;
        const float y = cy + std::sin(angle) * orbit * 0.64f;

        const float pulse =
            0.5f + 0.5f * std::sin(t * 2.1f + fi * 1.3f);

        const float radius = base * (0.014f + 0.008f * pulse);

        demo_palette(i, rr, gg, bb);

        demo_make_circle(orb, x, y, radius);

        const float alpha = 0.35f + 0.35f * pulse;

        g_canvas->global_alpha(alpha)
                .fill_style(rgba(demo_u8(rr), demo_u8(gg), demo_u8(bb), 255))
                .path(orb);
    }

    g_canvas->blend_mode(BlendMode::Normal)
            .global_alpha(1.0f);

    demo_reset_paint(*g_canvas);

    now = demo_now_ms();
    g_acc[5] += now - section_start;
    section_start = now;

    // ------------------------------------------------------------------------
    // Section: spinning shards
    // ------------------------------------------------------------------------
    Shape2D shard;
    demo_make_centered_rect(shard, base * 0.018f, base * 0.018f);

    for (int i = 0; i < SHARD_COUNT; ++i) {
        const float fi = static_cast<float>(i);

        const float angle = t * 0.9f + fi * 1.0471975512f; // ~60 degrees

        const float x = cx + std::cos(angle) * base * 0.42f;
        const float y = cy + std::sin(angle * 1.25f) * base * 0.30f;

        const float s = 0.75f + 0.35f * std::sin(t * 2.2f + fi);

        const uint8_t alpha =
            demo_u8(120.0f + 80.0f * std::sin(t * 1.8f + fi * 0.9f));

        demo_palette(i + 3, rr, gg, bb);

        g_canvas->save();

        g_canvas->translate(x, y)
                .rotate(angle * 1.8f)
                .scale(s, s);

        g_canvas->fill_style(rgba(demo_u8(rr), demo_u8(gg), demo_u8(bb), alpha))
                .path(shard);

        g_canvas->restore();
    }

    demo_reset_paint(*g_canvas);

    now = demo_now_ms();
    g_acc[6] += now - section_start;

    // ------------------------------------------------------------------------
    // Profiling update
    // ------------------------------------------------------------------------
    const double frame_end = demo_now_ms();

    g_acc[1] += frame_end - frame_start;

    ++g_acc_frames;
    ++g_total_frames;

    if (g_perf && g_acc_frames >= PERF_UPDATE_FRAMES) {
        const double inv = 1.0 / static_cast<double>(g_acc_frames);

        g_perf[0] = static_cast<float>(g_acc_frames);
        g_perf[1] = static_cast<float>(g_acc[1] * inv);
        g_perf[2] = static_cast<float>(g_acc[2] * inv);
        g_perf[3] = static_cast<float>(g_acc[3] * inv);
        g_perf[4] = static_cast<float>(g_acc[4] * inv);
        g_perf[5] = static_cast<float>(g_acc[5] * inv);
        g_perf[6] = static_cast<float>(g_acc[6] * inv);
        g_perf[7] = static_cast<float>(g_total_frames);

        for (int i = 1; i < 7; ++i) {
            g_acc[i] = 0.0;
        }

        g_acc_frames = 0;
    }

    return 1;
}