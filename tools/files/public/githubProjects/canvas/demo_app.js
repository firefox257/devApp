// demo_app.js
//
// WebGL2 presentation + profiling + adaptive resolution.

const screenCanvas = document.getElementById('demo_screen');

let runtime = null;
let gl = null;
let program = null;
let texture = null;
let vao = null;

let width = 0;
let height = 0;
let ptr = 0;

let cssWidth = 0;
let cssHeight = 0;

let currentMemoryBuffer = null;
let sabView = null;

let busy = false;
let running = false;
let resizing = false;

// ----------------------------------------------------------------------------
// Profiling / adaptive resolution
// ----------------------------------------------------------------------------

const PERF_FLOATS = 8;

const MAX_DPR = window.devicePixelRatio || 1;

// If you want to force native resolution always, set:
// const MIN_DPR = MAX_DPR;
//
// For speed, allow fallback down to 1.5x.
const MIN_DPR = Math.min(1.5, MAX_DPR);

// Start at native DPR. If too slow, adaptive logic will reduce it.
const START_NATIVE = true;

let currentDpr = START_NATIVE ? MAX_DPR : Math.min(2.0, MAX_DPR);

let frames = 0;
let framesSinceLog = 0;

let lastFrameStart = 0;
let lastLogTime = performance.now();

let emaRenderMs = 0;
let emaDrawMs = 0;
let emaFrameMs = 16.7;

let resizeCooldown = 0;

let perfPtr = 0;
let perfView = null;
let perfBuffer = null;

// ----------------------------------------------------------------------------
// Utilities
// ----------------------------------------------------------------------------

function toNumber(value) {
    if (typeof value === 'bigint') return Number(value);
    if (typeof value === 'number') return value;
    return Number(value);
}

function debounce(fn, delay) {
    let timer;
    return function(...args) {
        clearTimeout(timer);
        timer = setTimeout(() => fn.apply(this, args), delay);
    };
}

// ----------------------------------------------------------------------------
// WebGL2 setup
// ----------------------------------------------------------------------------

function initWebGL() {
    gl = screenCanvas.getContext('webgl2', {
        alpha: false,
        antialias: false,
        depth: false,
        stencil: false,
        premultipliedAlpha: false,
        preserveDrawingBuffer: false,
        powerPreference: 'high-performance'
    });

    if (!gl) {
        console.error('WebGL2 not supported');
        return false;
    }

    const vsSource = `#version 300 es
    in vec2 a_position;
    out vec2 v_texCoord;
    void main() {
        v_texCoord = vec2(a_position.x * 0.5 + 0.5, 0.5 - a_position.y * 0.5);
        gl_Position = vec4(a_position, 0.0, 1.0);
    }`;

    const fsSource = `#version 300 es
    precision highp float;
    in vec2 v_texCoord;
    out vec4 outColor;
    uniform sampler2D u_texture;
    void main() {
        outColor = texture(u_texture, v_texCoord);
    }`;

    function compileShader(type, source) {
        const shader = gl.createShader(type);
        gl.shaderSource(shader, source);
        gl.compileShader(shader);

        if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) {
            console.error('Shader compile error:', gl.getShaderInfoLog(shader));
            gl.deleteShader(shader);
            return null;
        }

        return shader;
    }

    const vs = compileShader(gl.VERTEX_SHADER, vsSource);
    const fs = compileShader(gl.FRAGMENT_SHADER, fsSource);

    if (!vs || !fs) {
        return false;
    }

    program = gl.createProgram();
    gl.attachShader(program, vs);
    gl.attachShader(program, fs);
    gl.linkProgram(program);

    if (!gl.getProgramParameter(program, gl.LINK_STATUS)) {
        console.error('Program link error:', gl.getProgramInfoLog(program));
        return false;
    }

    const vertices = new Float32Array([
        -1, -1,
         3, -1,
        -1,  3
    ]);

    vao = gl.createVertexArray();
    gl.bindVertexArray(vao);

    const vbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.bufferData(gl.ARRAY_BUFFER, vertices, gl.STATIC_DRAW);

    const loc = gl.getAttribLocation(program, 'a_position');
    gl.enableVertexAttribArray(loc);
    gl.vertexAttribPointer(loc, 2, gl.FLOAT, false, 0, 0);

    texture = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, texture);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);

    gl.useProgram(program);

    return true;
}

// ----------------------------------------------------------------------------
// Canvas / C++ buffer sizing
// ----------------------------------------------------------------------------

async function updateCanvasSize() {
    if (!runtime || !gl) return;

    const w = window.visualViewport
        ? window.visualViewport.width
        : window.innerWidth;

    const h = window.visualViewport
        ? window.visualViewport.height
        : window.innerHeight;

    if (w <= 0 || h <= 0) return;

    cssWidth = w;
    cssHeight = h;

    const renderWidth = Math.floor(w * currentDpr);
    const renderHeight = Math.floor(h * currentDpr);

    if (renderWidth !== width || renderHeight !== height) {
        console.log(
            `[resize] C++ canvas ${renderWidth}x${renderHeight} ` +
            `(CSS ${w}x${h}, DPR ${currentDpr.toFixed(2)})`
        );

        const initResult = await runtime.callExport(
            0,
            'init_demo',
            renderWidth,
            renderHeight
        );

        if (toNumber(initResult) !== 1) {
            console.error('init_demo failed on resize');
            return;
        }

        width = toNumber(await runtime.callExport(0, 'get_width'));
        height = toNumber(await runtime.callExport(0, 'get_height'));
        ptr = toNumber(await runtime.callExport(0, 'get_buffer_ptr'));

        if (!width || !height || !ptr) {
            console.error('Failed to read Canvas2D buffer metadata');
            return;
        }

        screenCanvas.width = width;
        screenCanvas.height = height;

        screenCanvas.style.width = cssWidth + 'px';
        screenCanvas.style.height = cssHeight + 'px';

        gl.viewport(0, 0, width, height);

        // Force views/textures to refresh.
        sabView = null;
        currentMemoryBuffer = null;
        perfView = null;

        // Refresh perf pointer. It is usually stable, but this is safe.
        perfPtr = toNumber(await runtime.callExport(0, 'get_perf_ptr'));
    }
}

async function changeDpr(newDpr) {
    if (resizing) return;

    resizing = true;
    currentDpr = newDpr;

    try {
        await updateCanvasSize();
    } finally {
        resizing = false;
    }
}

// ----------------------------------------------------------------------------
// Profiling helpers
// ----------------------------------------------------------------------------

function readCppPerf() {
    if (!runtime || !perfPtr) return null;

    const memoryBuffer = runtime.sharedMemory
        ? runtime.sharedMemory.buffer
        : runtime.wasmInstance.exports.memory.buffer;

    if (!perfView || perfBuffer !== memoryBuffer) {
        perfBuffer = memoryBuffer;
        perfView = new Float32Array(memoryBuffer, perfPtr, PERF_FLOATS);
    }

    return perfView;
}

function logPerf() {
    const now = performance.now();
    const elapsed = now - lastLogTime;

    const fps = elapsed > 0
        ? (framesSinceLog * 1000 / elapsed)
        : 0;

    console.log(
        `[perf] fps=${fps.toFixed(1)} ` +
        `dpr=${currentDpr.toFixed(2)} ` +
        `jsRender=${emaRenderMs.toFixed(2)}ms ` +
        `gpuSubmit=${emaDrawMs.toFixed(2)}ms ` +
        `frame=${emaFrameMs.toFixed(2)}ms`
    );

    const p = readCppPerf();

    if (p) {
        if (p[1] > 0 || p[2] > 0 || p[3] > 0) {
            console.log(
                `[cpp] avgFrames=${p[0]} ` +
                `total=${p[1].toFixed(2)}ms ` +
                `clear=${p[2].toFixed(2)}ms ` +
                `glow=${p[3].toFixed(2)}ms ` +
                `ring=${p[4].toFixed(2)}ms ` +
                `orbs=${p[5].toFixed(2)}ms ` +
                `shards=${p[6].toFixed(2)}ms ` +
                `totalFrames=${p[7]}`
            );
        } else {
            console.warn(
                '[cpp] section timers reported 0. ' +
                'std::chrono may be unavailable in this WASM environment.'
            );
        }
    }

    framesSinceLog = 0;
    lastLogTime = now;
}

function adaptQuality() {
    if (frames < 90 || resizeCooldown > 0 || resizing) {
        return;
    }

    // If C++ render call is too slow, reduce resolution.
    if (emaRenderMs > 16.0 && currentDpr > MIN_DPR) {
        const next = Math.max(MIN_DPR, currentDpr - 0.25);

        resizeCooldown = 240;

        console.warn(
            `[perf] slow render ${emaRenderMs.toFixed(1)}ms, ` +
            `reducing DPR ${currentDpr.toFixed(2)} -> ${next.toFixed(2)}`
        );

        void changeDpr(next);
        return;
    }

    // If there is lots of headroom, try to increase resolution.
    if (emaRenderMs < 7.0 && currentDpr < MAX_DPR) {
        const next = Math.min(MAX_DPR, currentDpr + 0.25);

        resizeCooldown = 360;

        console.log(
            `[perf] render headroom ${emaRenderMs.toFixed(1)}ms, ` +
            `increasing DPR ${currentDpr.toFixed(2)} -> ${next.toFixed(2)}`
        );

        void changeDpr(next);
    }
}

// ----------------------------------------------------------------------------
// Init
// ----------------------------------------------------------------------------

async function init() {
    try {
        if (!crossOriginIsolated) {
            console.error(
                'ERROR: SharedArrayBuffer unavailable. Serve with COOP/COEP headers.'
            );
            return;
        }

        if (typeof AutogenRuntime === 'undefined') {
            console.error('ERROR: autogen.js not loaded.');
            return;
        }

        if (!initWebGL()) {
            console.error('Failed to initialize WebGL2');
            return;
        }

        runtime = new AutogenRuntime();

        console.log('Initializing Autogen runtime...');
        await runtime.initialize('./demo_main.wasm');

        await updateCanvasSize();

        perfPtr = toNumber(await runtime.callExport(0, 'get_perf_ptr'));

        console.log(
            `Running with initial DPR ${currentDpr.toFixed(2)} ` +
            `(device DPR ${MAX_DPR.toFixed(2)}, min DPR ${MIN_DPR.toFixed(2)})`
        );

        running = true;
        lastLogTime = performance.now();
        requestAnimationFrame(frame);

        window.addEventListener('resize', debounce(() => {
            void updateCanvasSize();
        }, 200));

        if (window.visualViewport) {
            window.visualViewport.addEventListener('resize', debounce(() => {
                void updateCanvasSize();
            }, 200));
        }

    } catch (err) {
        console.error(err);
    }
}

// ----------------------------------------------------------------------------
// Rendering
// ----------------------------------------------------------------------------

function ensureImageView() {
    if (!runtime || !width || !height || !ptr) return;

    const memoryBuffer = runtime.sharedMemory
        ? runtime.sharedMemory.buffer
        : runtime.wasmInstance.exports.memory.buffer;

    const byteLength = width * height * 4;

    if (
        !sabView ||
        memoryBuffer !== currentMemoryBuffer ||
        sabView.length !== byteLength
    ) {
        currentMemoryBuffer = memoryBuffer;

        sabView = new Uint8Array(memoryBuffer, ptr, byteLength);

        gl.bindTexture(gl.TEXTURE_2D, texture);
        gl.texImage2D(
            gl.TEXTURE_2D,
            0,
            gl.RGBA8,
            width,
            height,
            0,
            gl.RGBA,
            gl.UNSIGNED_BYTE,
            null
        );
    }
}

function drawToScreen() {
    ensureImageView();

    if (!gl || !sabView || !texture) return;

    gl.bindTexture(gl.TEXTURE_2D, texture);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
    gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false);
    gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false);

    gl.texSubImage2D(
        gl.TEXTURE_2D,
        0,
        0,
        0,
        width,
        height,
        gl.RGBA,
        gl.UNSIGNED_BYTE,
        sabView
    );

    gl.bindVertexArray(vao);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
}

async function frame(timeMs) {
    if (!running) return;

    if (busy || resizing) {
        requestAnimationFrame(frame);
        return;
    }

    busy = true;

    const frameStart = performance.now();

    if (lastFrameStart > 0) {
        const delta = frameStart - lastFrameStart;
        emaFrameMs = emaFrameMs * 0.9 + delta * 0.1;
    }

    lastFrameStart = frameStart;

    try {
        const renderStart = performance.now();

        await runtime.callExport(
            0,
            'render',
            Math.floor(timeMs || 0)
        );

        const renderEnd = performance.now();

        drawToScreen();

        const drawEnd = performance.now();

        const renderMs = renderEnd - renderStart;
        const drawMs = drawEnd - renderEnd;

        emaRenderMs = emaRenderMs === 0
            ? renderMs
            : emaRenderMs * 0.9 + renderMs * 0.1;

        emaDrawMs = emaDrawMs === 0
            ? drawMs
            : emaDrawMs * 0.9 + drawMs * 0.1;

        ++frames;
        ++framesSinceLog;

        if (resizeCooldown > 0) {
            --resizeCooldown;
        }

        adaptQuality();

        if (framesSinceLog >= 120) {
            logPerf();
        }

    } catch (err) {
        console.error(err);
        running = false;
        return;
    }

    busy = false;
    requestAnimationFrame(frame);
}

init();