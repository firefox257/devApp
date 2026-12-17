// demo_app.js

const screenCanvas = document.getElementById('demo_screen');

let runtime = null;
let gl = null;
let program = null;
let texture = null;
let vao = null;

let width = 0;
let height = 0;
let ptr = 0;
let dpr = 1;
let cssWidth = 0;
let cssHeight = 0;

let currentMemoryBuffer = null;
let sabView = null; // Uint8Array view into SharedArrayBuffer

let busy = false;
let running = false;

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

function initWebGL() {
    // Request WebGL2 context with optimal settings for raw pixel blitting
    gl = screenCanvas.getContext('webgl2', {
        alpha: false,
        antialias: false,
        depth: false,
        stencil: false,
        premultipliedAlpha: false, // Canvas2D outputs straight (unpremultiplied) alpha
        preserveDrawingBuffer: false,
        powerPreference: 'high-performance'
    });

    if (!gl) {
        console.error('WebGL2 not supported on this device/browser');
        return false;
    }

    // Simple shaders for a fullscreen textured triangle
    const vsSource = `#version 300 es
    in vec2 a_position;
    out vec2 v_texCoord;
    void main() {
        // Flip Y: Canvas2D is top-down, WebGL textures are bottom-up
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
    if (!vs || !fs) return false;

    program = gl.createProgram();
    gl.attachShader(program, vs);
    gl.attachShader(program, fs);
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS)) {
        console.error('Program link error:', gl.getProgramInfoLog(program));
        return false;
    }

    // A single oversized triangle is faster than a 2-triangle quad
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

    // Setup texture
    texture = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, texture);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);

    gl.useProgram(program);
    
    return true;
}

async function updateCanvasSize() {
    if (!runtime || !gl) return;

    const w = window.visualViewport ? window.visualViewport.width : window.innerWidth;
    const h = window.visualViewport ? window.visualViewport.height : window.innerHeight;

    if (w <= 0 || h <= 0) return;

    cssWidth = w;
    cssHeight = h;

    const renderWidth = Math.floor(w * dpr);
    const renderHeight = Math.floor(h * dpr);

    if (renderWidth !== width || renderHeight !== height) {
        console.log(`Resizing canvas to ${renderWidth}x${renderHeight} (CSS: ${w}x${h}, DPR: ${dpr})`);
        
        const initResult = await runtime.callExport(0, 'init_demo', renderWidth, renderHeight);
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
        
        // Force texture and view reallocation on next frame
        sabView = null;
        currentMemoryBuffer = null;
    }
}

async function init() {
    try {
        if (!crossOriginIsolated) {
            console.error('ERROR: SharedArrayBuffer unavailable. Serve with COOP/COEP headers.');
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

        dpr = window.devicePixelRatio || 1;
        
        await updateCanvasSize();

        console.log('Running');
        running = true;
        requestAnimationFrame(frame);

        window.addEventListener('resize', debounce(updateCanvasSize, 200));
        if (window.visualViewport) {
            window.visualViewport.addEventListener('resize', debounce(updateCanvasSize, 200));
        }

    } catch (err) {
        console.error(err);
    }
}

function ensureImageView() {
    if (!runtime || !width || !height || !ptr) return;

    const memoryBuffer = runtime.sharedMemory
        ? runtime.sharedMemory.buffer
        : runtime.wasmInstance.exports.memory.buffer;

    const byteLength = width * height * 4;

    if (!sabView || memoryBuffer !== currentMemoryBuffer || sabView.length !== byteLength) {
        currentMemoryBuffer = memoryBuffer;

        // Use standard Uint8Array (not Clamped) for WebGL UNSIGNED_BYTE
        sabView = new Uint8Array(memoryBuffer, ptr, byteLength);

        // Reallocate GPU texture storage to match new C++ buffer size
        gl.bindTexture(gl.TEXTURE_2D, texture);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, width, height, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
    }
}

function drawToScreen() {
    ensureImageView();
    if (!gl || !sabView || !texture) return;

    gl.bindTexture(gl.TEXTURE_2D, texture);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
    gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false); // Handled in vertex shader
    gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false);
    
    // Upload pixels directly from SharedArrayBuffer to GPU texture
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, width, height, gl.RGBA, gl.UNSIGNED_BYTE, sabView);
    
    // Draw the fullscreen triangle
    gl.bindVertexArray(vao);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
}

async function frame(timeMs) {
    if (!running) return;
    if (busy) {
        requestAnimationFrame(frame);
        return;
    }

    busy = true;

    try {
        await runtime.callExport(0, 'render', Math.floor(timeMs || 0));
        drawToScreen();
    } catch (err) {
        console.error(err);
        running = false;
        return;
    }

    busy = false;
    requestAnimationFrame(frame);
}

init();