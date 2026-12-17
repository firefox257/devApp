// ./system/canvasui/canvasui.js
const RAW = { DOWN:1, UP:2, MOVE:3, WHEEL:4, KEYDOWN:5, KEYUP:6, CHAR:7, CANCEL:8, LEAVE:9, PASTE:10 };
const SPECIAL_KEYS = { Backspace:8,Tab:9,Enter:13,Shift:16,Control:17,Alt:18,Escape:27,' ':32,End:35,Home:36,ArrowLeft:37,ArrowUp:38,ArrowRight:39,ArrowDown:40,Delete:46,Meta:91 };
// ---------------------------------------------------------------------------
// WebGL presenter.
// Scene descriptors carry TWO sizes:
//   tw/th : physical pixel dimensions of the C++ buffer (texture upload size)
//   x/y/w/h : logical CSS-space quad rectangle (geometry only)
// Textures are persistent and only re-uploaded when `ver` changes.
// ---------------------------------------------------------------------------
class WebGLPresenter {
	constructor(canvas, logicalW, logicalH) {
		this.canvas = canvas;
		this.logicalW = logicalW || 800;
		this.logicalH = logicalH || 600;
		const opts = { alpha: false, antialias: false, depth: false, stencil: false, preserveDrawingBuffer: false };
		this.gl = canvas.getContext('webgl2', opts) || canvas.getContext('webgl', opts);
		if (!this.gl) throw new Error('WebGL unavailable');
		const gl = this.gl;
		const vs = `attribute vec2 a_pos; attribute vec2 a_uv; varying vec2 v_uv; void main() { v_uv = a_uv; gl_Position = vec4(a_pos, 0.0, 1.0); }`;
		const fs = `precision mediump float; varying vec2 v_uv; uniform sampler2D u_tex; uniform float u_alpha; void main() { gl_FragColor = texture2D(u_tex, v_uv) * u_alpha; }`;
		const compile = (type, src) => {
			const s = gl.createShader(type);
			gl.shaderSource(s, src);
			gl.compileShader(s);
			if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
			return s;
		};
		const prog = gl.createProgram();
		gl.attachShader(prog, compile(gl.VERTEX_SHADER, vs));
		gl.attachShader(prog, compile(gl.FRAGMENT_SHADER, fs));
		gl.linkProgram(prog);
		if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(prog));
		gl.useProgram(prog);
		this.prog = prog;
		this.buf = gl.createBuffer();
		gl.bindBuffer(gl.ARRAY_BUFFER, this.buf);
		this.vertArray = new Float32Array(24);
		gl.bufferData(gl.ARRAY_BUFFER, this.vertArray.byteLength, gl.DYNAMIC_DRAW);
		const pLoc = gl.getAttribLocation(prog, 'a_pos');
		const uvLoc = gl.getAttribLocation(prog, 'a_uv');
		gl.enableVertexAttribArray(pLoc);
		gl.vertexAttribPointer(pLoc, 2, gl.FLOAT, false, 16, 0);
		gl.enableVertexAttribArray(uvLoc);
		gl.vertexAttribPointer(uvLoc, 2, gl.FLOAT, false, 16, 8);
		this.texLoc = gl.getUniformLocation(prog, 'u_tex');
		this.alphaLoc = gl.getUniformLocation(prog, 'u_alpha');
		gl.uniform1i(this.texLoc, 0);
		gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
		gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, true);
		gl.disable(gl.DEPTH_TEST);
		gl.enable(gl.BLEND);
		gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
		gl.activeTexture(gl.TEXTURE0);
		this.textures = new Map();
		this.kind = 'webgl';
	}
	_upload(memory, d, live) {
		const tw = d.tw | 0, th = d.th | 0;
		if (!d || !d.ptr || tw <= 0 || th <= 0) return null;
		live.add(d.ptr);
		const gl = this.gl;
		let t = this.textures.get(d.ptr);
		if (!t) {
			t = { tex: gl.createTexture(), w: 0, h: 0, ver: -1 };
			gl.bindTexture(gl.TEXTURE_2D, t.tex);
			gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
			gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
			gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
			gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
			this.textures.set(d.ptr, t);
		}
		gl.bindTexture(gl.TEXTURE_2D, t.tex);
		if (t.w !== tw || t.h !== th) {
			gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, tw, th, 0, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(memory.buffer, d.ptr, tw * th * 4));
			t.w = tw; t.h = th; t.ver = d.ver;
		} else if (t.ver !== d.ver) {
			gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, tw, th, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(memory.buffer, d.ptr, tw * th * 4));
			t.ver = d.ver;
		}
		return t;
	}
	_gc(live) {
		for (const [ptr, t] of this.textures) {
			if (!live.has(ptr)) { this.gl.deleteTexture(t.tex); this.textures.delete(ptr); }
		}
	}
	_drawQuad(t, x, y, w, h, alpha) {
		const gl = this.gl;
		const ndcX = (x / this.logicalW) * 2 - 1;
		const ndcY = 1 - (y / this.logicalH) * 2;
		const ndcW = (w / this.logicalW) * 2;
		const ndcH = (h / this.logicalH) * 2;
		const v = this.vertArray;
		v[0] = ndcX; v[1] = ndcY; v[2] = 0; v[3] = 0;
		v[4] = ndcX + ndcW; v[5] = ndcY; v[6] = 1; v[7] = 0;
		v[8] = ndcX; v[9] = ndcY - ndcH; v[10] = 0; v[11] = 1;
		v[12] = ndcX + ndcW; v[13] = ndcY; v[14] = 1; v[15] = 0;
		v[16] = ndcX + ndcW; v[17] = ndcY - ndcH; v[18] = 1; v[19] = 1;
		v[20] = ndcX; v[21] = ndcY - ndcH; v[22] = 0; v[23] = 1;
		gl.bindBuffer(gl.ARRAY_BUFFER, this.buf);
		gl.bufferSubData(gl.ARRAY_BUFFER, 0, v);
		gl.bindTexture(gl.TEXTURE_2D, t.tex);
		gl.uniform1f(this.alphaLoc, alpha);
		gl.drawArrays(gl.TRIANGLES, 0, 6);
	}
	presentScene(memory, scene) {
		this.logicalW = scene.lw || this.logicalW;
		this.logicalH = scene.lh || this.logicalH;
		const bg = scene.bg;
		if (!bg) return;
		const gl = this.gl;
		const cw = bg.tw | 0, ch = bg.th | 0;
		if (cw <= 0 || ch <= 0) return;
		if (this.canvas.width !== cw || this.canvas.height !== ch) { this.canvas.width = cw; this.canvas.height = ch; }
		const live = new Set();
		const bgTex = this._upload(memory, bg, live);
		const tbTex = this._upload(memory, scene.tb, live);
		const winTex = [];
		for (const win of (scene.wins || [])) { const t = this._upload(memory, win, live); if (t) winTex.push({ t, win }); }
		this._gc(live);
		gl.viewport(0, 0, cw, ch);
		gl.clearColor(0, 0, 0, 1);
		gl.clear(gl.COLOR_BUFFER_BIT);
		gl.useProgram(this.prog);
		gl.activeTexture(gl.TEXTURE0);
		gl.uniform1i(this.texLoc, 0);
		if (bgTex) this._drawQuad(bgTex, 0, 0, this.logicalW, this.logicalH, 1);
		for (const { t, win } of winTex) { if (win.w <= 0 || win.h <= 0) continue; this._drawQuad(t, win.x, win.y, win.w, win.h, win.a !== undefined ? win.a : 1); }
		if (tbTex && scene.tb) this._drawQuad(tbTex, scene.tb.x, scene.tb.y, scene.tb.w, scene.tb.h, 1);
	}
	dispose() {
		const gl = this.gl;
		if (gl) {
			for (const t of this.textures.values()) gl.deleteTexture(t.tex);
			this.textures.clear();
			const ext = gl.getExtension('WEBGL_lose_context');
			if (ext) ext.loseContext();
		}
	}
}
class Canvas2DPresenter {
	constructor(canvas, logicalW, logicalH) {
		this.canvas = canvas;
		this.logicalW = logicalW || 800;
		this.logicalH = logicalH || 600;
		this.ctx = canvas.getContext('2d');
		this.caches = new Map();
		this.kind = '2d';
	}
	_sync(memory, d, live) {
		const tw = d ? (d.tw | 0) : 0, th = d ? (d.th | 0) : 0;
		if (!d || !d.ptr || tw <= 0 || th <= 0) return null;
		live.add(d.ptr);
		let c = this.caches.get(d.ptr);
		if (!c) {
			const cv = document.createElement('canvas');
			c = { cv, ctx: cv.getContext('2d'), w: 0, h: 0, ver: -1, img: null };
			this.caches.set(d.ptr, c);
		}
		if (c.w !== tw || c.h !== th) {
			c.cv.width = tw; c.cv.height = th;
			c.img = c.ctx.createImageData(tw, th);
			c.w = tw; c.h = th; c.ver = -1;
		}
		if (c.ver !== d.ver) {
			c.img.data.set(new Uint8Array(memory.buffer, d.ptr, tw * th * 4));
			c.ctx.putImageData(c.img, 0, 0);
			c.ver = d.ver;
		}
		return c;
	}
	presentScene(memory, scene) {
		this.logicalW = scene.lw || this.logicalW;
		this.logicalH = scene.lh || this.logicalH;
		const bg = scene.bg;
		if (!bg) return;
		const cw = bg.tw | 0, ch = bg.th | 0;
		if (cw <= 0 || ch <= 0) return;
		if (this.canvas.width !== cw || this.canvas.height !== ch) { this.canvas.width = cw; this.canvas.height = ch; }
		const live = new Set();
		const bgC = this._sync(memory, bg, live);
		const tbC = this._sync(memory, scene.tb, live);
		const wins = [];
		for (const win of (scene.wins || [])) { const c = this._sync(memory, win, live); if (c) wins.push({ c, win }); }
		for (const [ptr] of this.caches) if (!live.has(ptr)) this.caches.delete(ptr);
		const dpr = this.logicalW > 0 ? cw / this.logicalW : 1;
		const ctx = this.ctx;
		ctx.globalAlpha = 1;
		if (bgC) ctx.drawImage(bgC.cv, 0, 0);
		for (const { c, win } of wins) {
			if (win.w <= 0 || win.h <= 0) continue;
			ctx.globalAlpha = win.a !== undefined ? win.a : 1;
			ctx.drawImage(c.cv, win.x * dpr, win.y * dpr, win.w * dpr, win.h * dpr);
		}
		ctx.globalAlpha = 1;
		if (tbC && scene.tb) ctx.drawImage(tbC.cv, scene.tb.x * dpr, scene.tb.y * dpr, scene.tb.w * dpr, scene.tb.h * dpr);
	}
	dispose() { this.caches.clear(); }
}
class UISound {
	constructor() { this.ctx = null; this.master = null; this.muted = false; }
	ensure() {
		if (!this.ctx) {
			const AC = window.AudioContext || window.webkitAudioContext;
			if (!AC) return;
			this.ctx = new AC();
			this.master = this.ctx.createGain();
			this.master.gain.value = this.muted ? 0 : 0.5;
			this.master.connect(this.ctx.destination);
		}
		if (this.ctx.state === 'suspended') this.ctx.resume();
	}
	setMuted(m) { this.muted = m; if (this.master) this.master.gain.value = m ? 0 : 0.5; }
	blip(f0, f1, dur, type, vol) {
		if (!this.ctx || this.muted) return;
		const t = this.ctx.currentTime, o = this.ctx.createOscillator(), g = this.ctx.createGain();
		o.type = type;
		o.frequency.setValueAtTime(f0, t);
		o.frequency.exponentialRampToValueAtTime(Math.max(40, f1), t + dur);
		g.gain.setValueAtTime(vol, t);
		g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
		o.connect(g); g.connect(this.master);
		o.start(t); o.stop(t + dur + 0.02);
	}
	play(name) {
		this.ensure();
		switch (name) {
			case 'click': this.blip(2100, 1300, 0.045, 'triangle', 0.14); break;
			case 'toggle': this.blip(660, 880, 0.07, 'sine', 0.13); break;
			case 'tick': this.blip(2600, 2400, 0.02, 'triangle', 0.07); break;
			case 'open': this.blip(320, 900, 0.13, 'sine', 0.12); break;
			case 'close': this.blip(880, 300, 0.12, 'sine', 0.11); break;
			case 'pop': this.blip(1200, 1500, 0.05, 'triangle', 0.1); break;
		}
	}
}
export class CanvasUIHost {
	constructor(runtime, container, opts = {}) {
		this.runtime = runtime;
		this.container = container;
		this.wasmUrl = opts.wasmUrl || './canvasui.wasm';
		this.backend = opts.backend || 'webgl';
		this.fontUrl = opts.fontUrl || './MonospaceTypewriter.ttf';
		this.pixelBudget = opts.pixelBudget || 9e6;
		this.maxDpr = opts.maxDpr || 3;
		this.onStatus = opts.onStatus || (() => {});
		this.onError = opts.onError || ((e) => console.error(e));
		this.onPresent = opts.onPresent || (() => {});
		this.onFont = opts.onFont || (() => {});
		this.onFontMissing = opts.onFontMissing || (() => {});
		this.onDpr = opts.onDpr || (() => {});
		this.sound = new UISound();
		this.presenter = null;
		this.canvas = null;
		this._raf = 0;
		this._tickInFlight = false;
		this._abort = null;
		this._ro = null;
		this._lastW = 0;
		this._lastH = 0;
		this._dpr = 1;
		this._disposed = false;
		this._textRects = [];
		this._proxy = null;
		this._proxyActive = false;
		this.fontLoaded = false;
		this._proxyWanted = false;
		this._proxyRetries = 0;
	}
	async start() {
		if (!window.crossOriginIsolated) throw new Error('crossOriginIsolated is false. Serve COOP: same-origin and COEP: require-corp headers.');
		this.onStatus('loading wasm...');
		await this.runtime.initialize(this.wasmUrl);
		this._registerExtensions();
		this._makeProxy();
		this._makeCanvas(this.backend);
		this._resize();
		const ok = await this.runtime.callExport(1, 'ui_init', this._lastW, this._lastH, this._dpr);
		if (!ok) throw new Error('ui_init failed');
		this.onStatus('running');
		this._loadFontAuto();
		this._loop();
	}
	_makeProxy() {
		if (this._proxy) return;
		const p = document.createElement('input');
		p.type = 'text';
		p.autocomplete = 'off';
		p.autocapitalize = 'off';
		p.autocorrect = 'off';
		p.spellcheck = false;
		p.setAttribute('aria-hidden', 'true');
		p.tabIndex = -1;
		p.style.cssText = 'position:fixed;left:0;top:0;width:2px;height:2px;opacity:0;pointer-events:none;border:0;padding:0;margin:0;background:transparent;color:transparent;caret-color:transparent;font-size:16px;z-index:-1;';
		document.body.appendChild(p);
		this._proxy = p;
		p.addEventListener('blur', () => {
				this._proxyActive = false;
				if (this._proxyWanted && this._proxyRetries < 2) { this._proxyRetries++; p.focus({ preventScroll: true }); this._proxyActive = true; }
			});
		p.addEventListener('beforeinput', (e) => {
				e.preventDefault();
				const t = e.inputType || '';
				if (t.startsWith('delete')) {
					const kc = t === 'deleteContentForward' ? 46 : 8;
					this._sendEvent({ type: RAW.KEYDOWN, keyCode: kc });
					this._sendEvent({ type: RAW.KEYUP, keyCode: kc });
				} else if (t === 'insertLineBreak' || t === 'insertParagraph') {
					this._sendEvent({ type: RAW.KEYDOWN, keyCode: 13 });
					this._sendEvent({ type: RAW.KEYUP, keyCode: 13 });
				} else if (e.data) {
					this._pushText(RAW.PASTE, e.data);
				}
				p.value = '';
			});
		p.addEventListener('keydown', (e) => {
				const m = (e.shiftKey ? 1 : 0) | (e.ctrlKey ? 2 : 0) | (e.altKey ? 4 : 0) | (e.metaKey ? 8 : 0);
				const ctrl = e.ctrlKey || e.metaKey;
				let kc = SPECIAL_KEYS[e.key];
				if (kc === undefined) kc = e.key.length === 1 ? e.key.toUpperCase().charCodeAt(0) : 0;
				if (ctrl && ['a', 'c', 'x', 'z', 'A', 'C', 'X', 'Z'].includes(e.key)) {
					this._sendEvent({ type: RAW.KEYDOWN, keyCode: kc, mods: m });
					e.preventDefault();
					return;
				}
				if (['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Home', 'End', 'Enter', 'Tab', 'Escape'].includes(e.key)) {
					this._sendEvent({ type: RAW.KEYDOWN, keyCode: kc, mods: m });
					this._sendEvent({ type: RAW.KEYUP, keyCode: kc, mods: m });
					e.preventDefault();
					return;
				}
			});
	}
	_hitText(p) {
		for (const r of this._textRects) {
			if (p.x >= r[0] && p.x < r[0] + r[2] && p.y >= r[1] && p.y < r[1] + r[3]) return true;
		}
		return false;
	}
	_focusProxy() {
		this._proxyWanted = true;
		this._proxyRetries = 0;
		if (!this._proxyActive) { this._proxy.value = ''; this._proxy.focus({ preventScroll: true }); this._proxyActive = true; }
	}
	_blurProxy() {
		this._proxyWanted = false;
		if (this._proxyActive) { this._proxy.blur(); this._proxyActive = false; }
	}
	_makeCanvas(backend) {
		if (this._abort) this._abort.abort();
		if (this.presenter) this.presenter.dispose();
		if (this.canvas) this.canvas.remove();
		const c = document.createElement('canvas');
		c.tabIndex = 0;
		c.setAttribute('role', 'application');
		c.setAttribute('aria-label', 'CanvasUI C++ engine viewport');
		c.style.cssText = 'position:absolute;inset:0;width:100%;height:100%;display:block;outline:none;touch-action:none;-webkit-user-select:none;user-select:none;';
		this.container.appendChild(c);
		this.canvas = c;
		try {
			this.presenter = backend === '2d' ? new Canvas2DPresenter(c, this._lastW, this._lastH) : new WebGLPresenter(c, this._lastW, this._lastH);
		} catch (e) {
			this.presenter = new Canvas2DPresenter(c, this._lastW, this._lastH);
			backend = '2d';
		}
		this.backend = this.presenter.kind;
		this._bindInput(c);
		if (!this._ro) {
			this._ro = new ResizeObserver(() => this._resize());
			this._ro.observe(this.container);
		}
	}
	async setBackend(backend) {
		this._makeCanvas(backend);
		this._resize(true);
		await this._presentLatest();
	}
	setQuality(budget) {
		this.pixelBudget = budget;
		this._resize(true);
	}
	async _presentLatest() {
		await this.runtime.callExport(1, 'ui_repaint');
	}
	_resize(force) {
		const rect = this.container.getBoundingClientRect();
		const cssW = Math.max(320, Math.floor(rect.width));
		const cssH = Math.max(240, Math.floor(rect.height));
		let dpr = Math.min(window.devicePixelRatio || 1, this.maxDpr);
		dpr = Math.min(dpr, Math.sqrt(this.pixelBudget / (cssW * cssH)));
		dpr = Math.max(1, Math.round(dpr * 100) / 100);
		if (!force && cssW === this._lastW && cssH === this._lastH && dpr === this._dpr) return;
		this._lastW = cssW;
		this._lastH = cssH;
		this._dpr = dpr;
		this.onDpr(dpr, cssW, cssH);
		this.canvas.width = Math.ceil(cssW * dpr);
		this.canvas.height = Math.ceil(cssH * dpr);
		if (this.runtime.state === 'RUNNING') this.runtime.callExport(1, 'ui_resize', cssW, cssH, dpr).catch(this.onError);
	}
	// Inside class CanvasUIHost in canvasui.js
	_malloc(bytes) {
		const ptr = this.runtime.mainWasmInstance.exports.cppmalloc(bytes);
		if (!ptr) {
			console.error(`[CanvasUI] WASM OOM! Failed to allocate ${bytes} bytes.`);
			throw new Error("WASM Heap Exhausted");
		}
		return ptr >>> 0;
	}
	getPointerCoords(e, c) {
		const rect = c.getBoundingClientRect();
		const cssX = e.clientX - rect.left;
		const cssY = e.clientY - rect.top;
		return { x: cssX, y: cssY, hit: true };
	}
	_sendEvent(f) {
		const ptr = this._malloc(64);
		if (!ptr) return;
		// Fresh DataView AFTER cppmalloc: heap growth may have detached old views.
		const dv = new DataView(this.runtime.sharedMemory.buffer, ptr, 64);
		dv.setUint32(0, f.type >>> 0, true);
		dv.setUint32(4, 0, true);
		dv.setFloat32(8, f.x || 0, true);
		dv.setFloat32(12, f.y || 0, true);
		dv.setFloat32(16, f.dx || 0, true);
		dv.setFloat32(20, f.dy || 0, true);
		dv.setUint32(24, f.button || 0, true);
		dv.setUint32(28, f.buttons || 0, true);
		dv.setUint32(32, f.mods || 0, true);
		dv.setUint32(36, f.keyCode || 0, true);
		dv.setUint32(40, f.codePoint || 0, true);
		dv.setUint32(44, f.pointerId || 0, true);
		dv.setUint32(48, f.pointerType || 0, true);
		dv.setFloat32(52, f.pressure || 0, true);
		dv.setUint32(56, 0, true);
		dv.setUint32(60, 0, true);
		// OWNERSHIP: the Autogen core releases pointer args after callExport completes.
		// Do NOT cppfree(ptr) here — that was the double-free trap. The C++ export
		// only copies the struct; it never frees ptr either. Single owner: the core.
		this.runtime.callExport(1, 'ui_push_event', ptr).catch(this.onError);
	}
	_bindInput(c) {
		this._abort = new AbortController();
		const sig = { signal: this._abort.signal };
		const mods = (e) => (e.shiftKey ? 1 : 0) | (e.ctrlKey ? 2 : 0) | (e.altKey ? 4 : 0) | (e.metaKey ? 8 : 0);
		const ptype = (e) => e.pointerType === 'touch' ? 1 : e.pointerType === 'pen' ? 2 : 0;
		document.addEventListener('pointerdown', (e) => {
				if (e.target !== this._proxy && e.target !== c) this._proxyWanted = false;
			}, { capture: true, signal: this._abort.signal });
		c.addEventListener('mousedown', (e) => {
				if (this._proxyWanted) e.preventDefault();
			}, sig);
		c.addEventListener('focus', () => {
				if (this._proxyWanted && document.activeElement === c) { this._proxy.focus({ preventScroll: true }); this._proxyActive = true; }
			}, sig);
		c.addEventListener('pointerdown', (e) => {
				if (!e.isPrimary) return;
				this.sound.ensure();
				const p = this.getPointerCoords(e, c);
				if (this._hitText(p)) this._focusProxy();
				else { this._blurProxy(); c.focus({ preventScroll: true }); }
				c.setPointerCapture(e.pointerId);
				this._sendEvent({
						type: RAW.DOWN, x: p.x, y: p.y, button: e.button, buttons: e.buttons,
						mods: mods(e), pointerId: e.pointerId, pointerType: ptype(e), pressure: e.pressure
					});
				e.preventDefault();
			}, sig);
		c.addEventListener('pointermove', (e) => {
				if (!e.isPrimary) return;
				const p = this.getPointerCoords(e, c);
				this._sendEvent({
						type: RAW.MOVE, x: p.x, y: p.y, dx: e.movementX || 0, dy: e.movementY || 0,
						buttons: e.buttons, mods: mods(e), pointerId: e.pointerId, pointerType: ptype(e), pressure: e.pressure
					});
			}, sig);
		const up = (e) => {
			if (!e.isPrimary) return;
			const p = this.getPointerCoords(e, c);
			this._sendEvent({
					type: RAW.UP, x: p.x, y: p.y, button: e.button, mods: mods(e),
					pointerId: e.pointerId, pointerType: ptype(e)
				});
		};
		c.addEventListener('pointerup', up, sig);
		c.addEventListener('pointercancel', (e) => this._sendEvent({ type: RAW.CANCEL, pointerId: e.pointerId }), sig);
		c.addEventListener('pointerleave', () => this._sendEvent({ type: RAW.LEAVE }), sig);
		c.addEventListener('contextmenu', (e) => e.preventDefault(), sig);
		c.addEventListener('wheel', (e) => {
				const p = this.getPointerCoords(e, c);
				const scale = e.deltaMode === 1 ? 16 : 1;
				this._sendEvent({
						type: RAW.WHEEL, x: p.x, y: p.y, dx: e.deltaX * scale, dy: e.deltaY * scale, mods: mods(e)
					});
				e.preventDefault();
			}, { passive: false, signal: this._abort.signal });
		c.addEventListener('keydown', (e) => {
				const m = mods(e);
				let kc = SPECIAL_KEYS[e.key];
				if (kc === undefined) kc = e.key.length === 1 ? e.key.toUpperCase().charCodeAt(0) : 0;
				this._sendEvent({ type: RAW.KEYDOWN, keyCode: kc, mods: m });
				const ctrl = e.ctrlKey || e.metaKey;
				if (e.key.length === 1 && !ctrl && !e.altKey) this._sendEvent({ type: RAW.CHAR, codePoint: e.key.codePointAt(0), mods: m });
				const block = ['Tab', 'ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Home', 'End', 'Backspace', 'Delete', 'Enter', ' ', 'Escape'];
				if (block.includes(e.key) || (ctrl && ['a', 'c', 'x', 'z', 'A', 'C', 'X', 'Z'].includes(e.key))) e.preventDefault();
			}, sig);
		c.addEventListener('keyup', (e) => {
				let kc = SPECIAL_KEYS[e.key];
				if (kc === undefined) kc = e.key.length === 1 ? e.key.toUpperCase().charCodeAt(0) : 0;
				this._sendEvent({ type: RAW.KEYUP, keyCode: kc, mods: mods(e) });
			}, sig);
		c.addEventListener('paste', (e) => {
				const text = (e.clipboardData || window.clipboardData)?.getData('text') || '';
				if (text) this._pushText(RAW.PASTE, text);
				e.preventDefault();
			}, sig);
		c.addEventListener('blur', () => this._sendEvent({ type: RAW.LEAVE }), sig);
	}
	_pushText(type, text) {
		const bytes = new TextEncoder().encode(text);
		const ptr = this._malloc(bytes.length + 1);
		if (!ptr) return;
		new Uint8Array(this.runtime.sharedMemory.buffer).set(bytes, ptr);
		// OWNERSHIP: same rule as _sendEvent — the core frees ptr after callExport.
		// Never cppfree it here.
		this.runtime.callExport(1, 'ui_push_text', type, ptr, bytes.length).catch(this.onError);
	}
	_registerExtensions() {
		const rt = this.runtime;
		rt.registerMainExtension('canvasui_present', (wId, json) => {
				if (this._disposed) return;
				let scene;
				try { scene = JSON.parse(json); } catch (e) { console.error('Failed to parse scene JSON:', e); return; }
				this.presenter.presentScene(rt.sharedMemory, scene);
				this.onPresent(scene.seq);
			});
		rt.registerMainExtension('canvasui_text_rects', (wId, json) => {
				try { this._textRects = JSON.parse(json); } catch (e) { this._textRects = []; }
			});
		rt.registerMainExtension('canvasui_cursor', (wId, cursor) => {
				if (this.canvas) this.canvas.style.cursor = cursor || 'default';
			});
		rt.registerMainExtension('canvasui_sound', (wId, name) => this.sound.play(name));
		rt.registerMainExtension('canvasui_title', (wId, title) => {
				document.title = title ? `${title} — CanvasUI` : 'CanvasUI';
			});
		rt.registerMainExtension('canvasui_clipboard_write', (wId, text) => {
				if (navigator.clipboard?.writeText) navigator.clipboard.writeText(text).catch(() => this._copyFallback(text));
				else this._copyFallback(text);
			});
		rt.registerMainExtension('canvasui_export', async (wId) => {
				const ptr = await rt.callExport(1, 'ui_snapshot');
				const w = await rt.callExport(1, 'ui_get_frame_width');
				const h = await rt.callExport(1, 'ui_get_frame_height');
				if (!ptr || !w || !h) return;
				const data = new Uint8ClampedArray(new Uint8Array(rt.sharedMemory.buffer, ptr, w * h * 4));
				const c = document.createElement('canvas');
				c.width = w; c.height = h;
				c.getContext('2d').putImageData(new ImageData(data, w, h), 0, 0);
				c.toBlob((blob) => {
						if (!blob) return;
						const a = document.createElement('a');
						a.href = URL.createObjectURL(blob);
						a.download = `canvasui-${Date.now()}.png`;
						a.click();
						setTimeout(() => URL.revokeObjectURL(a.href), 4000);
					}, 'image/png');
			});
	}
	_copyFallback(text) {
		const ta = document.createElement('textarea');
		ta.value = text;
		ta.style.cssText = 'position:fixed;opacity:0;';
		document.body.appendChild(ta);
		ta.select();
		try { document.execCommand('copy'); } catch (e) {}
		ta.remove();
	}
	async loadFontData(arrayBuffer, label) {
		const bytes = new Uint8Array(arrayBuffer);
		const ptr = this._malloc(bytes.length);
		if (!ptr) return false;
		new Uint8Array(this.runtime.sharedMemory.buffer).set(bytes, ptr);
		// OWNERSHIP: ptr is a callExport pointer arg — the Autogen core frees it.
		// The old `finally { cppfree(ptr) }` here was a latent double-free; removed.
		const ok = await this.runtime.callExport(1, 'ui_load_font', ptr, bytes.length);
		if (ok) { this.fontLoaded = true; this.onFont(label || 'custom'); }
		return !!ok;
	}
	async _loadFontAuto() {
		const candidates = [
			this.fontUrl, './font.ttf', './font.otf',
			'/system/fonts/MonospaceTypewriter.ttf', '/system/fonts/Inter-Regular.ttf', '/system/fonts/Roboto-Regular.ttf',
			'/system/fonts/Inter.ttf', '/system/fonts/Roboto.ttf', '/system/assets/fonts/Inter-Regular.ttf',
			'/fonts/Inter-Regular.ttf', '/public/system/fonts/Inter-Regular.ttf', '/public/fonts/Inter-Regular.ttf'
		];
		for (const url of candidates) {
			try {
				const res = await fetch(url);
				if (!res.ok) continue;
				const buf = await res.arrayBuffer();
				if (buf.byteLength < 1000) continue;
				if (await this.loadFontData(buf, url.split('/').pop())) return;
			} catch (e) {}
		}
		this.fontLoaded = false;
		this.onFontMissing();
	}
	_loop() {
		const step = (t) => {
			if (this._disposed) return;
			this._raf = requestAnimationFrame(step);
			if (this._tickInFlight || this.runtime.state !== 'RUNNING') return;
			this._tickInFlight = true;
			this.runtime.callExport(1, 'ui_tick', t >>> 0)
			.then(() => { this._tickInFlight = false; })
			.catch((e) => { this._tickInFlight = false; this.onError(e); });
		};
		this._raf = requestAnimationFrame(step);
	}
	dispose() {
		this._disposed = true;
		cancelAnimationFrame(this._raf);
		if (this._abort) this._abort.abort();
		if (this._ro) this._ro.disconnect();
		if (this.presenter) this.presenter.dispose();
		if (this._proxy) this._proxy.remove();
		if (this.runtime.state === 'RUNNING') this.runtime.callExport(1, 'ui_shutdown').catch(() => {});
	}
}