// ./autogen.js
const AUTOGEN_WORKER_URL = '/githubProjects/autogen/autogen_worker.js';

const AG_TYPE_SIZES = {
    int8: 1, uint8: 1, char: 1, bool: 1,
    int16: 2, uint16: 2,
    int32: 4, uint32: 4, float: 4, float32: 4,
    int64: 8, uint64: 8, double: 8, float64: 8, ptr: 8, pointer: 8
};

class AgMem {
    static _buf(memory) { return (memory instanceof WebAssembly.Memory) ? memory.buffer : memory; }
    static _view(memory) { return new DataView(this._buf(memory)); }
    static _u8(memory) { return new Uint8Array(this._buf(memory)); }
    static sizeOf(type) { return AG_TYPE_SIZES[type] || 4; }

    static getInt8(m, p, o = 0) { return this._view(m).getInt8(p + o); }
    static getUint8(m, p, o = 0) { return this._view(m).getUint8(p + o); }
    static getInt16(m, p, o = 0) { return this._view(m).getInt16(p + o, true); }
    static getUint16(m, p, o = 0) { return this._view(m).getUint16(p + o, true); }
    static getInt32(m, p, o = 0) { return this._view(m).getInt32(p + o, true); }
    static getUint32(m, p, o = 0) { return this._view(m).getUint32(p + o, true); }
    static getInt64(m, p, o = 0) { return this._view(m).getBigInt64(p + o, true); }
    static getUint64(m, p, o = 0) { return this._view(m).getBigUint64(p + o, true); }
    static getFloat(m, p, o = 0) { return this._view(m).getFloat32(p + o, true); }
    static getFloat32(m, p, o = 0) { return this._view(m).getFloat32(p + o, true); }
    static getDouble(m, p, o = 0) { return this._view(m).getFloat64(p + o, true); }
    static getFloat64(m, p, o = 0) { return this._view(m).getFloat64(p + o, true); }
    static getChar(m, p, o = 0) { return String.fromCharCode(this._view(m).getUint8(p + o)); }
    static getBool(m, p, o = 0) { return this._view(m).getUint8(p + o) !== 0; }
    static getPtr(m, p, o = 0) { return Number(this._view(m).getBigUint64(p + o, true)); }

    static setInt8(m, p, o, v) { this._view(m).setInt8(p + o, v); }
    static setUint8(m, p, o, v) { this._view(m).setUint8(p + o, v); }
    static setInt16(m, p, o, v) { this._view(m).setInt16(p + o, v, true); }
    static setUint16(m, p, o, v) { this._view(m).setUint16(p + o, v, true); }
    static setInt32(m, p, o, v) { this._view(m).setInt32(p + o, v, true); }
    static setUint32(m, p, o, v) { this._view(m).setUint32(p + o, v, true); }
    static setInt64(m, p, o, v) { this._view(m).setBigInt64(p + o, BigInt(v), true); }
    static setUint64(m, p, o, v) { this._view(m).setBigUint64(p + o, BigInt(v), true); }
    static setFloat(m, p, o, v) { this._view(m).setFloat32(p + o, v, true); }
    static setFloat32(m, p, o, v) { this._view(m).setFloat32(p + o, v, true); }
    static setDouble(m, p, o, v) { this._view(m).setFloat64(p + o, v, true); }
    static setFloat64(m, p, o, v) { this._view(m).setFloat64(p + o, v, true); }
    static setChar(m, p, o, v) { this._view(m).setUint8(p + o, typeof v === 'string' ? v.charCodeAt(0) : v); }
    static setBool(m, p, o, v) { this._view(m).setUint8(p + o, v ? 1 : 0); }
    static setPtr(m, p, o, v) { this._view(m).setBigUint64(p + o, BigInt(v), true); }

    static get(type, m, p, o = 0) {
        switch (type) {
            case 'int8': return this.getInt8(m, p, o); case 'uint8': return this.getUint8(m, p, o);
            case 'int16': return this.getInt16(m, p, o); case 'uint16': return this.getUint16(m, p, o);
            case 'int32': return this.getInt32(m, p, o); case 'uint32': return this.getUint32(m, p, o);
            case 'int64': return this.getInt64(m, p, o); case 'uint64': return this.getUint64(m, p, o);
            case 'float': case 'float32': return this.getFloat32(m, p, o);
            case 'double': case 'float64': return this.getFloat64(m, p, o);
            case 'char': return this.getChar(m, p, o); case 'bool': return this.getBool(m, p, o);
            case 'ptr': case 'pointer': return this.getPtr(m, p, o);
            default: return this.getUint32(m, p, o);
        }
    }
    static set(type, m, p, o, v) {
        switch (type) {
            case 'int8': return this.setInt8(m, p, o, v); case 'uint8': return this.setUint8(m, p, o, v);
            case 'int16': return this.setInt16(m, p, o, v); case 'uint16': return this.setUint16(m, p, o, v);
            case 'int32': return this.setInt32(m, p, o, v); case 'uint32': return this.setUint32(m, p, o, v);
            case 'int64': return this.setInt64(m, p, o, v); case 'uint64': return this.setUint64(m, p, o, v);
            case 'float': case 'float32': return this.setFloat32(m, p, o, v);
            case 'double': case 'float64': return this.setFloat64(m, p, o, v);
            case 'char': return this.setChar(m, p, o, v); case 'bool': return this.setBool(m, p, o, v);
            case 'ptr': case 'pointer': return this.setPtr(m, p, o, v);
            default: return this.setUint32(m, p, o, v);
        }
    }

    static readCString(m, p) {
        p = Number(p); if (!p) return "";
        const u8 = this._u8(m); if (p >= u8.length) return "";
        let e = p; while (e < u8.length && u8[e] !== 0) e++;
        return new TextDecoder().decode(u8.subarray(p, e));
    }
    static writeCString(m, p, str) {
        const bytes = new TextEncoder().encode(str);
        const u8 = this._u8(m);
        u8.set(bytes, p); u8[p + bytes.length] = 0;
        return bytes.length + 1;
    }
    static cstringByteLength(str) { return new TextEncoder().encode(str).length + 1; }
}

class AgReader {
    constructor(memory, ptr = 0) { this.memory = memory; this.base = Number(ptr); this.offset = 0; this._buf = null; this._dv = null; }
    _view() {
        const buf = (this.memory instanceof WebAssembly.Memory) ? this.memory.buffer : this.memory;
        if (buf !== this._buf) { this._buf = buf; this._dv = new DataView(buf); }
        return this._dv;
    }
    tell() { return this.offset; }
    seek(off) { this.offset = off; return this; }
    skip(n) { this.offset += n; return this; }
    reset() { this.offset = 0; return this; }
    int8() { const v = this._view().getInt8(this.base + this.offset); this.offset += 1; return v; }
    uint8() { const v = this._view().getUint8(this.base + this.offset); this.offset += 1; return v; }
    int16() { const v = this._view().getInt16(this.base + this.offset, true); this.offset += 2; return v; }
    uint16() { const v = this._view().getUint16(this.base + this.offset, true); this.offset += 2; return v; }
    int32() { const v = this._view().getInt32(this.base + this.offset, true); this.offset += 4; return v; }
    uint32() { const v = this._view().getUint32(this.base + this.offset, true); this.offset += 4; return v; }
    int64() { const v = this._view().getBigInt64(this.base + this.offset, true); this.offset += 8; return v; }
    uint64() { const v = this._view().getBigUint64(this.base + this.offset, true); this.offset += 8; return v; }
    float() { const v = this._view().getFloat32(this.base + this.offset, true); this.offset += 4; return v; }
    float32() { return this.float(); }
    double() { const v = this._view().getFloat64(this.base + this.offset, true); this.offset += 8; return v; }
    float64() { return this.double(); }
    char() { const v = this._view().getUint8(this.base + this.offset); this.offset += 1; return String.fromCharCode(v); }
    bool() { const v = this._view().getUint8(this.base + this.offset); this.offset += 1; return v !== 0; }
    ptr() { const v = this._view().getBigUint64(this.base + this.offset, true); this.offset += 8; return Number(v); }
    cstring() { const p = this.ptr(); return { ptr: p, text: AgMem.readCString(this.memory, p) }; }
    bytes(n) { const u8 = new Uint8Array(this._view().buffer, this.base + this.offset, n); this.offset += n; return u8; }
}

class AgWriter {
    constructor(memory, ptr = 0) { this.memory = memory; this.base = Number(ptr); this.offset = 0; this._buf = null; this._dv = null; }
    _view() {
        const buf = (this.memory instanceof WebAssembly.Memory) ? this.memory.buffer : this.memory;
        if (buf !== this._buf) { this._buf = buf; this._dv = new DataView(buf); }
        return this._dv;
    }
    tell() { return this.offset; }
    seek(off) { this.offset = off; return this; }
    skip(n) { this.offset += n; return this; }
    reset() { this.offset = 0; return this; }
    int8(v) { this._view().setInt8(this.base + this.offset, v); this.offset += 1; return this; }
    uint8(v) { this._view().setUint8(this.base + this.offset, v); this.offset += 1; return this; }
    int16(v) { this._view().setInt16(this.base + this.offset, v, true); this.offset += 2; return this; }
    uint16(v) { this._view().setUint16(this.base + this.offset, v, true); this.offset += 2; return this; }
    int32(v) { this._view().setInt32(this.base + this.offset, v, true); this.offset += 4; return this; }
    uint32(v) { this._view().setUint32(this.base + this.offset, v, true); this.offset += 4; return this; }
    int64(v) { this._view().setBigInt64(this.base + this.offset, BigInt(v), true); this.offset += 8; return this; }
    uint64(v) { this._view().setBigUint64(this.base + this.offset, BigInt(v), true); this.offset += 8; return this; }
    float(v) { this._view().setFloat32(this.base + this.offset, v, true); this.offset += 4; return this; }
    float32(v) { return this.float(v); }
    double(v) { this._view().setFloat64(this.base + this.offset, v, true); this.offset += 8; return this; }
    float64(v) { return this.double(v); }
    char(v) { this._view().setUint8(this.base + this.offset, typeof v === 'string' ? v.charCodeAt(0) : v); this.offset += 1; return this; }
    bool(v) { this._view().setUint8(this.base + this.offset, v ? 1 : 0); this.offset += 1; return this; }
    ptr(v) { this._view().setBigUint64(this.base + this.offset, BigInt(v), true); this.offset += 8; return this; }
    bytes(arr) { new Uint8Array(this._view().buffer, this.base + this.offset, arr.length).set(arr); this.offset += arr.length; return this; }
}

class AgFuture {
    constructor(runtime, futurePtr) { this.runtime = runtime; this.futurePtr = Number(futurePtr); }
    get status() { return new DataView(this.runtime.sharedMemory.buffer).getUint32(this.futurePtr, true); }
    get resultPtr() { return Number(new DataView(this.runtime.sharedMemory.buffer).getBigUint64(this.futurePtr + 8, true)); }
    get errorCode() { return new DataView(this.runtime.sharedMemory.buffer).getUint32(this.futurePtr + 4, true); }

    async awaitResult(type = 'uint32') {
        let attempts = 0; const maxAttempts = 1000;
        while (this.status === 0) {
            if (++attempts > maxAttempts) { this.runtime.free(this.futurePtr); throw new Error('AgFuture timed out'); }
            await new Promise(r => setTimeout(r, 10));
        }
        if (this.status === 2) { const err = this.errorCode; this.runtime.free(this.futurePtr); throw new Error(`Future rejected: ${err}`); }
        const ptr = this.resultPtr;
        let value;
        if (type === 'void' || ptr === 0) {
            value = undefined;
        } else if (type === 'ptr' || type === 'pointer') {
            value = ptr;
        } else if (type === 'string' || type === 'cstring') {
            value = AgMem.readCString(this.runtime.sharedMemory, ptr);
            this.runtime.free(ptr);
        } else {
            value = AgMem.get(type, this.runtime.sharedMemory, ptr, 0);
            this.runtime.free(ptr);
        }
        this.runtime.free(this.futurePtr);
        return value;
    }
}

class AutogenRuntime {
    constructor() {
        this.sharedMemory = new WebAssembly.Memory({ initial: 256, maximum: 4096, shared: true });
        this.wasmModule = null; this.workers = new Map(); this.nextWorkerId = 1;
        this.dedicatedCount = 0; this.undedicatedCount = 0; this.state = 'UNINITIALIZED';
        this.pendingCalls = new Map(); this.onTestResult = null;
        this.mainWasmInstance = null;
        this.mainExtensions = new Map();
    }

    registerMainExtension(name, handler) { this.mainExtensions.set(name, handler); }
    
    registerWorkerExtension(name, func) {
        const funcStr = func.toString();
        for (const [id, info] of this.workers.entries()) {
            info.worker.postMessage({ type: 'REGISTER_WORKER_EXTENSION', name: name, func_str: funcStr });
        }
    }

    malloc(size) { return Number(this.mainWasmInstance.exports.cppmalloc(size)); }
    free(ptr) { if (ptr) this.mainWasmInstance.exports.cppfree(BigInt(Number(ptr))); }
    allocValue(type, value) { const p = this.malloc(AgMem.sizeOf(type)); AgMem.set(type, this.sharedMemory, p, 0, value); return p; }
    allocCString(str) { const p = this.malloc(AgMem.cstringByteLength(str)); AgMem.writeCString(this.sharedMemory, p, str); return p; }
    readCString(ptr) { return AgMem.readCString(this.sharedMemory, ptr); }
    reader(ptr) { return new AgReader(this.sharedMemory, ptr); }
    writer(ptr) { return new AgWriter(this.sharedMemory, ptr); }

    async deleteObject(workerId, fnName, ptr) { return this.callExport(workerId, fnName, ptr); }
    _readString(ptr) { return AgMem.readCString(this.sharedMemory, ptr); }

    _setFutureResult(futurePtr, resPtr) {
        const v = new DataView(this.sharedMemory.buffer);
        v.setBigUint64(futurePtr + 8, BigInt(resPtr), true); 
        v.setUint32(futurePtr, 1, true);
        Atomics.notify(new Int32Array(this.sharedMemory.buffer), futurePtr / 4, 1);
    }
    _setFutureError(futurePtr) {
        const v = new DataView(this.sharedMemory.buffer);
        v.setUint32(futurePtr + 4, 0xDEADBEEF, true); 
        v.setUint32(futurePtr, 2, true);
        Atomics.notify(new Int32Array(this.sharedMemory.buffer), futurePtr / 4, 1);
    }
    _setSyncResult(reqPtr, resPtr) {
        const v = new DataView(this.sharedMemory.buffer);
        v.setBigUint64(reqPtr + 32, BigInt(resPtr), true); 
        v.setUint32(reqPtr, 1, true);
        Atomics.notify(new Int32Array(this.sharedMemory.buffer), reqPtr / 4, 1);
    }
    _setSyncError(reqPtr) {
        const v = new DataView(this.sharedMemory.buffer);
        v.setUint32(reqPtr + 4, 0xDEADBEEF, true); 
        v.setUint32(reqPtr, 2, true);
        Atomics.notify(new Int32Array(this.sharedMemory.buffer), reqPtr / 4, 1);
    }

    _resToPtr(res) { return (typeof res === 'number') ? Number(res) : 0; }

    async initialize(wasmUrl) {
        this.state = 'CONFIGURING';
        const response = await fetch(wasmUrl);
        if (!response.ok) { this.state = 'FAILED'; throw new Error(`HTTP Error ${response.status} fetching ${wasmUrl}`); }
        this.state = 'INITIALIZING_WASM';
        this.wasmModule = await WebAssembly.compile(await response.arrayBuffer());
        
        const wasiStub = {
            proc_exit: (code) => {
                const err = new Error(`WASI proc_exit called with code ${code}`);
                err.name = 'ExitStatus'; err.code = code; throw err;
            },
            args_get: () => 0,
            args_sizes_get: (argcPtr, argvBufSizePtr) => {
                const view = new DataView(this.sharedMemory.buffer);
                view.setUint32(argcPtr, 0, true); view.setUint32(argvBufSizePtr, 0, true);
                return 0;
            },
            environ_get: () => 0,
            environ_sizes_get: (countPtr, bufSizePtr) => {
                const view = new DataView(this.sharedMemory.buffer);
                view.setUint32(countPtr, 0, true); view.setUint32(bufSizePtr, 0, true);
                return 0;
            },
            clock_res_get: (clockId, resolutionPtr) => {
                new DataView(this.sharedMemory.buffer).setBigUint64(resolutionPtr, 1000000n, true);
                return 0;
            },
            clock_time_get: (clockId, precision, timePtr) => {
                new DataView(this.sharedMemory.buffer).setBigUint64(timePtr, BigInt(Date.now()) * 1000000n, true);
                return 0;
            },
            fd_advise: () => 0, fd_allocate: () => 0, fd_close: () => 0, fd_datasync: () => 0,
            fd_fdstat_get: (fd, bufPtr) => {
                if (fd === 1 || fd === 2) {
                    const view = new DataView(this.sharedMemory.buffer);
                    view.setUint8(bufPtr, 2); view.setUint16(bufPtr + 2, 0, true);
                    view.setBigUint64(bufPtr + 8, 0xFFFFFFFFFFFFFFFFn, true);
                    view.setBigUint64(bufPtr + 16, 0xFFFFFFFFFFFFFFFFn, true);
                    return 0;
                }
                return 8;
            },
            fd_fdstat_set_flags: () => 0, fd_fdstat_set_rights: () => 0, fd_filestat_get: () => 44,
            fd_filestat_set_size: () => 0, fd_filestat_set_times: () => 0, fd_pread: () => 8,
            fd_prestat_dir_name: () => 8, fd_prestat_get: () => 8, fd_pwrite: () => 8, fd_read: () => 8,
            fd_readdir: () => 44, fd_renumber: () => 8, fd_seek: () => 8, fd_sync: () => 44, fd_tell: () => 8,
            fd_write: (fd, iovsPtr, iovsLen, nwrittenPtr) => {
                if (fd !== 1 && fd !== 2) return 8;
                const view = new DataView(this.sharedMemory.buffer);
                const mem = new Uint8Array(this.sharedMemory.buffer);
                let total = 0; const chunks = [];
                for (let i = 0; i < iovsLen; i++) {
                    const ptr = view.getUint32(iovsPtr + i * 8, true);
                    const len = view.getUint32(iovsPtr + i * 8 + 4, true);
                    chunks.push(mem.subarray(ptr, ptr + len)); total += len;
                }
                const combined = new Uint8Array(total); let offset = 0;
                for (const chunk of chunks) { combined.set(chunk, offset); offset += chunk.length; }
                const str = new TextDecoder().decode(combined);
                if (fd === 1) console.log("[WASM-MAIN]", str);
                if (fd === 2) console.error("[WASM-MAIN]", str);
                view.setUint32(nwrittenPtr, total, true); return 0;
            },
            path_create_directory: () => 44, path_filestat_get: () => 44, path_filestat_set_times: () => 44,
            path_link: () => 44, path_open: () => 44, path_readlink: () => 44, path_remove_directory: () => 44,
            path_rename: () => 44, path_symlink: () => 44, path_unlink_file: () => 44,
            poll_oneoff: (subPtr, retPtr, nSubs, nEventsPtr) => {
                const view = new DataView(this.sharedMemory.buffer); let eventsWritten = 0;
                for (let i = 0; i < nSubs; i++) {
                    const subBase = subPtr + i * 48;
                    const userdata = view.getBigUint64(subBase, true);
                    const type = view.getUint8(subBase + 8);
                    const retBase = retPtr + eventsWritten * 32;
                    view.setBigUint64(retBase, userdata, true); view.setUint8(retBase + 10, type);
                    if (type === 0) {
                        const flags = view.getUint16(subBase + 40, true);
                        let timeoutNs = view.getBigUint64(subBase + 24, true);
                        if (flags & 1) {
                            const nowNs = BigInt(Date.now()) * 1000000n;
                            const diffNs = timeoutNs - nowNs;
                            timeoutNs = diffNs > 0n ? diffNs : 0n;
                        }
                        const timeoutMs = Number(timeoutNs / 1000000n);
                        if (typeof Atomics !== 'undefined') {
                            Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, timeoutMs);
                        } else {
                            const start = Date.now(); while (Date.now() - start < timeoutMs) {}
                        }
                        view.setUint16(retBase + 8, 0, true); eventsWritten++;
                    } else {
                        view.setUint16(retBase + 8, 44, true); eventsWritten++;
                    }
                }
                view.setUint32(nEventsPtr, eventsWritten, true); return 0;
            },
            random_get: (bufPtr, bufLen) => { crypto.getRandomValues(new Uint8Array(this.sharedMemory.buffer, bufPtr, bufLen)); return 0; },
            sched_yield: () => 0, sock_accept: () => 44, sock_recv: () => 44, sock_send: () => 44, sock_shutdown: () => 44
        };

        const tempInstance = await WebAssembly.instantiate(this.wasmModule, {
            env: {
                memory: this.sharedMemory,
                js_msginfo: () => {}, js_msgwarn: () => {}, js_msgerr: () => {},
                js_report_test_result: () => {}, js_post_async_task: () => {}, js_sync_call: () => {},
                js_yield_coroutine: () => {}, js_ext_call_async: () => {}, js_ext_call_sync: () => {}, js_ext_call_fire_and_forget: () => {}
            },
            wasi_snapshot_preview1: wasiStub
        });
        this.mainWasmInstance = tempInstance;
        if (tempInstance.exports.ag_set_worker_id) tempInstance.exports.ag_set_worker_id(0);
        this.dedicatedCount = tempInstance.exports.get_dedicated_count ? tempInstance.exports.get_dedicated_count() : 1;
        this.undedicatedCount = tempInstance.exports.get_undedicated_count ? tempInstance.exports.get_undedicated_count() : 2;
        let autogenCtxPtr = 0;
        if (tempInstance.exports.ag_alloc_context) autogenCtxPtr = Number(tempInstance.exports.ag_alloc_context());
        this.state = 'CREATING_WORKERS';
        await this._createWorker('MAIN', 0, false, autogenCtxPtr);
        for (let i = 0; i < this.dedicatedCount; i++) await this._createWorker('DEDICATED', this.nextWorkerId++, true, autogenCtxPtr);
        for (let i = 0; i < this.undedicatedCount; i++) await this._createWorker('UNDEDICATED', this.nextWorkerId++, false, autogenCtxPtr);
        this.state = 'ESTABLISHING_MESSAGEPORT_MESH'; this._establishMesh();
        this.state = 'INITIALIZING_RUNTIME';
        await this._initGlobals();
        this.state = 'READY'; this.state = 'RUNNING'; console.log("AutogenRuntime: RUNNING.");
    }

    async _initGlobals() {
        const count = await this.callExport(0, 'ag_get_globals_count');
        for (let i = 0; i < count; i++) {
            const namePtr = await this.callExport(0, 'ag_get_global_name', i);
            if (!namePtr) continue;
            const name = this.readCString(namePtr);
            const sharedPtr = await this.callExport(0, `init_${name}`);
            for (const [id, info] of this.workers.entries()) {
                await this.callExport(id, `set_${name}`, sharedPtr);
            }
        }
    }

    async _createWorker(type, id, isDedicated, autogenCtxPtr = 0) {
        return new Promise((resolve, reject) => {
            const worker = new Worker(AUTOGEN_WORKER_URL);
            const channel = new MessageChannel();
            const workerInfo = { id, type, worker, port: channel.port1, isDedicated, initResolve: resolve, initReject: reject, state: 'CREATED' };
            this.workers.set(id, workerInfo);
            channel.port1.onmessage = (e) => this._handleWorkerMessage(id, e.data); channel.port1.start();
            worker.onerror = (e) => {
                let errMsg = 'Unknown worker error'; let details = [];
                if (e instanceof ErrorEvent) {
                    errMsg = e.message || 'Unknown error';
                    if (e.filename) details.push(`File: ${e.filename}`);
                    if (e.lineno) details.push(`Line: ${e.lineno}`);
                    if (e.colno) details.push(`Col: ${e.colno}`);
                    if (e.error && e.error.stack) details.push(`Stack: ${e.error.stack}`);
                } else {
                    errMsg = e.type || 'Event';
                    details.push(`Likely a script load error (404 Not Found, CORS block, or Syntax Error).`);
                    details.push(`Attempted Worker URL: ${AUTOGEN_WORKER_URL}`);
                    if (e.target && e.target.src) details.push(`Target URL: ${e.target.src}`);
                }
                const fullMsg = `${errMsg} [${details.join(' | ')}]`;
                console.error(`[Main] Worker ${id} FATAL ERROR:`, fullMsg, e);
                for (const [reqId, pending] of this.pendingCalls.entries()) {
                    if (pending.workerId === id) {
                        pending.reject(new Error(`Worker ${id} crashed: ${fullMsg}`));
                        this.pendingCalls.delete(reqId);
                    }
                }
                if (workerInfo.initReject) workerInfo.initReject(new Error(fullMsg));
                this.state = 'FAILED';
            };
            worker.onmessageerror = (e) => { console.error(`[Main] Worker ${id} message error:`, e); };
            worker.postMessage({ type: 'INIT', workerId: id, workerType: type, wasmModule: this.wasmModule, sharedMemory: this.sharedMemory, port: channel.port2, autogenCtxPtr }, [channel.port2]);
        });
    }

    _establishMesh() {
        const workerIds = Array.from(this.workers.keys());
        for (let i = 0; i < workerIds.length; i++) {
            for (let j = i + 1; j < workerIds.length; j++) {
                const channel = new MessageChannel();
                this.workers.get(workerIds[i]).worker.postMessage({ type: 'ADD_PEER', targetId: workerIds[j], port: channel.port1 }, [channel.port1]);
                this.workers.get(workerIds[j]).worker.postMessage({ type: 'ADD_PEER', targetId: workerIds[i], port: channel.port2 }, [channel.port2]);
            }
        }
    }

    _handleWorkerMessage(workerId, data) {
        const info = this.workers.get(workerId); if (!info) return;
        switch (data.type) {
            case 'READY': info.state = 'READY'; if (info.initResolve) info.initResolve(); break;
            case 'INIT_FAILED': info.state = 'FAILED'; this.state = 'FAILED'; if (info.initReject) info.initReject(new Error(data.error)); break;
            case 'MSG_INFO': console.log(`[Worker ${workerId}]`, data.msg); break;
            case 'MSG_WARN': console.warn(`[Worker ${workerId}]`, data.msg); break;
            case 'MSG_ERR': console.error(`[Worker ${workerId}]`, data.msg); break;
            case 'TEST_RESULT': if (this.onTestResult) this.onTestResult({ workerId: workerId, testName: data.testName, passed: data.passed, message: data.message }); break;
            case 'PONG_FROM_WORKER': if (this.meshTestResolve) { this.meshTestResolve({ passed: true, message: `Worker ${data.from} successfully received ping from Worker ${data.originalCaller}` }); this.meshTestResolve = null; } break;
            case 'EXPORT_RESULT': { const pending = this.pendingCalls.get(data.requestId); if (pending) { this.pendingCalls.delete(data.requestId); if (data.success) pending.resolve(data.result); else pending.reject(new Error(data.error)); } break; }
            case 'EXT_CALL_ASYNC': {
                const handler = this.mainExtensions.get(data.name);
                if (handler) {
                    try {
                        const result = handler(data.caller_worker_id, data.args_ptr);
                        const resolve = (res) => this._setFutureResult(data.future_ptr, this._resToPtr(res));
                        const reject = () => this._setFutureError(data.future_ptr);
                        if (result && typeof result.then === 'function') result.then(resolve).catch(reject);
                        else resolve(result);
                    } catch (err) { this._setFutureError(data.future_ptr); }
                } else {
                    this._setFutureError(data.future_ptr);
                }
                break;
            }
            case 'EXT_CALL_SYNC': {
                const handler = this.mainExtensions.get(data.name);
                if (handler) {
                    try {
                        const result = handler(data.caller_worker_id, data.args_ptr);
                        const resolve = (res) => this._setSyncResult(data.sync_req_ptr, this._resToPtr(res));
                        const reject = () => this._setSyncError(data.sync_req_ptr);
                        if (result && typeof result.then === 'function') result.then(resolve).catch(reject);
                        else resolve(result);
                    } catch (err) { this._setSyncError(data.sync_req_ptr); }
                } else {
                    this._setSyncError(data.sync_req_ptr);
                }
                break;
            }
            case 'EXT_CALL_FIRE_AND_FORGET': {
                const handler = this.mainExtensions.get(data.name);
                if (handler) { try { handler(data.caller_worker_id, data.args_ptr); } catch (e) {} }
                break;
            }
        }
    }

    callExport(workerId, functionName, ...args) {
        return new Promise((resolve, reject) => {
            try {
                const info = this.workers.get(workerId);
                if (!info || (info.state !== 'READY' && info.state !== 'RUNNING')) return reject(new Error(`Worker ${workerId} not ready.`));
                const requestId = Math.random().toString(36).substring(2, 15);
                this.pendingCalls.set(requestId, { resolve, reject, workerId });
                info.worker.postMessage({ type: 'CALL_EXPORT', requestId, functionName, args });
            } catch (err) { reject(err); }
        });
    }

    wrapFuture(futurePtr) { return new AgFuture(this, futurePtr); }

    shutdown() {
        if (this.state === 'SHUTDOWN' || this.state === 'FAILED' || this.state === 'UNINITIALIZED') return;
        this.state = 'SHUTDOWN'; console.log("AutogenRuntime: Initiating shutdown...");
        for (const [reqId, pending] of this.pendingCalls.entries()) pending.reject(new Error("Runtime shutdown"));
        this.pendingCalls.clear();
        for (const [id, info] of this.workers.entries()) { try { info.worker.postMessage({ type: 'SHUTDOWN' }); info.worker.terminate(); } catch (e) { console.error(`Failed to terminate worker ${id}:`, e); } }
        this.workers.clear(); this.sharedMemory = null; this.wasmModule = null; this.mainWasmInstance = null;
        console.log("AutogenRuntime: Shutdown complete.");
    }
}

globalThis.AgMem = AgMem;
globalThis.AgReader = AgReader;
globalThis.AgWriter = AgWriter;
globalThis.AgFuture = AgFuture;
globalThis.AutogenRuntime = AutogenRuntime;