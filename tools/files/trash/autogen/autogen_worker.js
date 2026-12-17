// ./autogen_worker.js
let wasmInstance = null;
let workerId = 0;
let mainThreadPort = null;
let sharedMemory = null;
let peerPorts = new Map();
let isReady = false;

const SharedViews = {
    _currentBuffer: null, _uint8: null, _dataView: null, _int32: null,
    refresh() {
        if (this._currentBuffer !== sharedMemory.buffer) {
            this._currentBuffer = sharedMemory.buffer;
            this._uint8 = new Uint8Array(this._currentBuffer);
            this._dataView = new DataView(this._currentBuffer);
            this._int32 = new Int32Array(this._currentBuffer);
        }
    },
    get uint8() { this.refresh(); return this._uint8; },
    get dataView() { this.refresh(); return this._dataView; },
    get int32() { this.refresh(); return this._int32; }
};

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
        const u8 = this._u8(m); u8.set(bytes, p); u8[p + bytes.length] = 0;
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

function agMalloc(n) { return Number(wasmInstance.exports.cppmalloc(n)); }
function agFree(p) { if (p) wasmInstance.exports.cppfree(BigInt(Number(p))); }
function agAllocValue(type, v) { const p = agMalloc(AgMem.sizeOf(type)); AgMem.set(type, sharedMemory, p, 0, v); return p; }
function agAllocCString(s) { const p = agMalloc(AgMem.cstringByteLength(s)); AgMem.writeCString(sharedMemory, p, s); return p; }
function agReadCString(p) { return AgMem.readCString(sharedMemory, p); }
function agReader(ptr) { return new AgReader(sharedMemory, ptr); }
function agWriter(ptr) { return new AgWriter(sharedMemory, ptr); }
function _agResToPtr(res) { return (typeof res === 'number') ? Number(res) : 0; }

const workerLocalExtensions = new Map();

self.onmessage = async function(e) { await handleWorkerMessage(e.data); };

self.onerror = function(event) {
    let msg = 'Unknown error'; let details = [];
    if (event instanceof ErrorEvent) {
        msg = event.message || 'Unknown error';
        if (event.filename) details.push(`File: ${event.filename}`);
        if (event.lineno) details.push(`Line: ${event.lineno}`);
        if (event.colno) details.push(`Col: ${event.colno}`);
        if (event.error && event.error.stack) details.push(`Stack: ${event.error.stack}`);
    } else {
        msg = event.type || 'Event';
        try { let eventProps = {}; for (let key in event) { try { eventProps[key] = event[key]; } catch(err) {} } details.push(`Event: ${JSON.stringify(eventProps)}`); } 
        catch (err) { details.push(`Event: ${String(event)}`); }
    }
    const fullMsg = `${msg} [${details.join(', ')}]`;
    sendToMain({ type: 'MSG_ERR', msg: `Worker ${workerId !== undefined ? workerId : 'UNKNOWN'} uncaught error: ${fullMsg}` });
};

self.onunhandledrejection = function(event) {
    let reason = event.reason; let msg = "Unknown rejection";
    if (reason instanceof Error) { msg = `${reason.name}: ${reason.message}\n${reason.stack || ''}`; } 
    else if (reason && typeof reason === 'object') { try { msg = `Rejected Object: ${JSON.stringify(reason)}`; } catch(e) { msg = String(reason); } } 
    else { msg = String(reason); }
    sendToMain({ type: 'MSG_ERR', msg: `Worker ${workerId !== undefined ? workerId : 'UNKNOWN'} unhandled promise rejection: ${msg}` });
};

async function handleWorkerMessage(data) {
    if (data.type === 'INIT') {
        workerId = data.workerId; sharedMemory = data.sharedMemory;
        if (data.port) { mainThreadPort = data.port; mainThreadPort.onmessage = (e) => handleWorkerMessage(e.data); mainThreadPort.start(); }
        
        const wasiStub = {
            proc_exit: (code) => { const err = new Error(`WASI proc_exit called with code ${code}`); err.name = 'ExitStatus'; err.code = code; throw err; },
            args_get: () => 0,
            args_sizes_get: (argcPtr, argvBufSizePtr) => { const view = SharedViews.dataView; view.setUint32(argcPtr, 0, true); view.setUint32(argvBufSizePtr, 0, true); return 0; },
            environ_get: () => 0,
            environ_sizes_get: (countPtr, bufSizePtr) => { const view = SharedViews.dataView; view.setUint32(countPtr, 0, true); view.setUint32(bufSizePtr, 0, true); return 0; },
            clock_res_get: (clockId, resolutionPtr) => { SharedViews.dataView.setBigUint64(resolutionPtr, 1000000n, true); return 0; },
            clock_time_get: (clockId, precision, timePtr) => { SharedViews.dataView.setBigUint64(timePtr, BigInt(Date.now()) * 1000000n, true); return 0; },
            fd_advise: () => 0, fd_allocate: () => 0, fd_close: () => 0, fd_datasync: () => 0,
            fd_fdstat_get: (fd, bufPtr) => {
                if (fd === 1 || fd === 2) {
                    const view = SharedViews.dataView;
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
                const mem = SharedViews.uint8; const view = SharedViews.dataView;
                let total = 0; const chunks = [];
                for (let i = 0; i < iovsLen; i++) {
                    const ptr = view.getUint32(iovsPtr + i * 8, true);
                    const len = view.getUint32(iovsPtr + i * 8 + 4, true);
                    chunks.push(mem.subarray(ptr, ptr + len)); total += len;
                }
                const combined = new Uint8Array(total); let offset = 0;
                for (const chunk of chunks) { combined.set(chunk, offset); offset += chunk.length; }
                const str = new TextDecoder().decode(combined);
                if (fd === 1) sendToMain({ type: 'MSG_INFO', msg: str });
                if (fd === 2) sendToMain({ type: 'MSG_ERR', msg: str });
                view.setUint32(nwrittenPtr, total, true); return 0;
            },
            path_create_directory: () => 44, path_filestat_get: () => 44, path_filestat_set_times: () => 44,
            path_link: () => 44, path_open: () => 44, path_readlink: () => 44, path_remove_directory: () => 44,
            path_rename: () => 44, path_symlink: () => 44, path_unlink_file: () => 44,
            poll_oneoff: (subPtr, retPtr, nSubs, nEventsPtr) => {
                const view = SharedViews.dataView; let eventsWritten = 0;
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
                            const diffNs = timeoutNs - nowNs; timeoutNs = diffNs > 0n ? diffNs : 0n;
                        }
                        const timeoutMs = Number(timeoutNs / 1000000n);
                        if (typeof Atomics !== 'undefined') { Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, timeoutMs); } 
                        else { const start = Date.now(); while (Date.now() - start < timeoutMs) {} }
                        view.setUint16(retBase + 8, 0, true); eventsWritten++;
                    } else { view.setUint16(retBase + 8, 44, true); eventsWritten++; }
                }
                view.setUint32(nEventsPtr, eventsWritten, true); return 0;
            },
            random_get: (bufPtr, bufLen) => { crypto.getRandomValues(new Uint8Array(SharedViews.uint8.buffer, bufPtr, bufLen)); return 0; },
            sched_yield: () => 0, sock_accept: () => 44, sock_recv: () => 44, sock_send: () => 44, sock_shutdown: () => 44
        };

        const importObject = {
            env: {
                memory: sharedMemory,
                js_msginfo: (ptr) => sendToMain({ type: 'MSG_INFO', msg: readString(Number(ptr)) }),
                js_msgwarn: (ptr) => sendToMain({ type: 'MSG_WARN', msg: readString(Number(ptr)) }),
                js_msgerr: (ptr) => sendToMain({ type: 'MSG_ERR', msg: readString(Number(ptr)) }),
                js_report_test_result: (name_ptr, passed, msg_ptr) => { sendToMain({ type: 'TEST_RESULT', testName: readString(Number(name_ptr)), passed: passed !== 0, message: readString(Number(msg_ptr)) }); },
                js_post_async_task: (target_worker_id, dispatcher_ptr, this_ptr, args_ptr, future_ptr) => {
                    const targetId = target_worker_id >>> 0; const targetPort = peerPorts.get(targetId);
                    const d = Number(dispatcher_ptr); const t = Number(this_ptr); const a = Number(args_ptr); const f = Number(future_ptr);
                    if (targetPort) { targetPort.postMessage({ type: 'POST_ASYNC_TASK', dispatcher_ptr: d, this_ptr: t, args_ptr: a, future_ptr: f }); }
                    else {
                        const view = SharedViews.dataView;
                        view.setBigUint64(f + 8, 0n, true); view.setUint32(f + 4, 0xDEADBEEF, true); view.setUint32(f, 2, true);
                        if (a !== 0 && wasmInstance.exports.cppfree) { wasmInstance.exports.cppfree(BigInt(a)); }
                        Atomics.notify(SharedViews.int32, f / 4, 1);
                    }
                },
                js_sync_call: (target_id, dispatcher_ptr, this_ptr, args_ptr, sync_req_ptr) => {
                    const port = peerPorts.get(target_id >>> 0);
                    const d = Number(dispatcher_ptr); const t = Number(this_ptr); const a = Number(args_ptr); const r = Number(sync_req_ptr);
                    if (port) { port.postMessage({ type: 'SYNC_CALL', dispatcher_ptr: d, this_ptr: t, args_ptr: a, sync_req_ptr: r }); }
                    else {
                        const view = SharedViews.dataView; 
                        view.setBigUint64(r + 32, 0n, true); view.setUint32(r + 4, 0xDEADBEEF, true); view.setUint32(r, 2, true);
                        if (a !== 0 && wasmInstance.exports.cppfree) { wasmInstance.exports.cppfree(BigInt(a)); }
                        Atomics.notify(SharedViews.int32, r / 4, 1);
                    }
                },
                js_yield_coroutine: (coro_handle_ptr) => { 
                    const h = Number(coro_handle_ptr);
                    setTimeout(() => { if (wasmInstance.exports.ag_resume_coroutine) { wasmInstance.exports.ag_resume_coroutine(BigInt(h)); } }, 0); 
                },
                js_ext_call_async: (context, name_ptr, args_ptr, future_ptr) => {
                    const name = readString(Number(name_ptr));
                    const f = Number(future_ptr); const a = Number(args_ptr);
                    const view = SharedViews.dataView;
                    const resolve = (res) => { view.setBigUint64(f + 8, BigInt(_agResToPtr(res)), true); view.setUint32(f, 1, true); Atomics.notify(SharedViews.int32, f / 4, 1); };
                    const reject = () => { view.setUint32(f + 4, 0xDEADBEEF, true); view.setUint32(f, 2, true); Atomics.notify(SharedViews.int32, f / 4, 1); };
                    const handler = (context === 1) ? workerLocalExtensions.get(name) : null;
                    if (context === 1 && handler) {
                        try {
                            const result = handler(a);
                            if (result && typeof result.then === 'function') result.then(resolve).catch(reject);
                            else resolve(result);
                        } catch (err) { reject(); }
                    } else if (context === 0) {
                        sendToMain({ type: 'EXT_CALL_ASYNC', name: name, args_ptr: a, future_ptr: f, caller_worker_id: workerId });
                    } else { reject(); }
                },
                js_ext_call_sync: (context, name_ptr, args_ptr, sync_req_ptr) => {
                    const name = readString(Number(name_ptr));
                    const r = Number(sync_req_ptr); const a = Number(args_ptr);
                    const view = SharedViews.dataView;
                    const resolve = (res) => { view.setBigUint64(r + 32, BigInt(_agResToPtr(res)), true); view.setUint32(r, 1, true); Atomics.notify(SharedViews.int32, r / 4, 1); };
                    const reject = () => { view.setUint32(r + 4, 0xDEADBEEF, true); view.setUint32(r, 2, true); Atomics.notify(SharedViews.int32, r / 4, 1); };
                    const handler = (context === 1) ? workerLocalExtensions.get(name) : null;
                    if (context === 1 && handler) {
                        try {
                            const result = handler(a);
                            if (result && typeof result.then === 'function') result.then(resolve).catch(reject);
                            else resolve(result);
                        } catch (err) { reject(); }
                    } else if (context === 0) {
                        sendToMain({ type: 'EXT_CALL_SYNC', name: name, args_ptr: a, sync_req_ptr: r, caller_worker_id: workerId });
                    } else { reject(); }
                },
                js_ext_call_fire_and_forget: (context, name_ptr, args_ptr) => {
                    const name = readString(Number(name_ptr)); const a = Number(args_ptr);
                    const handler = (context === 1) ? workerLocalExtensions.get(name) : null;
                    if (context === 1 && handler) { try { handler(a); } catch (e) {} } 
                    else if (context === 0) { sendToMain({ type: 'EXT_CALL_FIRE_AND_FORGET', name: name, args_ptr: a, caller_worker_id: workerId }); }
                }
            },
            wasi_snapshot_preview1: wasiStub
        };

        try {
            wasmInstance = await WebAssembly.instantiate(data.wasmModule, importObject);
            if (wasmInstance.exports.ag_call_ctors) wasmInstance.exports.ag_call_ctors();
            else if (wasmInstance.exports.__wasm_call_ctors) wasmInstance.exports.__wasm_call_ctors();
            if (wasmInstance.exports.__initSharedAllocator) wasmInstance.exports.__initSharedAllocator();
            if (wasmInstance.exports.__initProcess) wasmInstance.exports.__initProcess(workerId);
            if (wasmInstance.exports.ag_set_worker_id) wasmInstance.exports.ag_set_worker_id(workerId);
            if (data.autogenCtxPtr && wasmInstance.exports.set_autogen_context) wasmInstance.exports.set_autogen_context(BigInt(data.autogenCtxPtr));
            if (wasmInstance.exports.ag_ensure_context) wasmInstance.exports.ag_ensure_context();
            if (wasmInstance.exports.init_shared_globals) wasmInstance.exports.init_shared_globals();
            isReady = true; sendToMain({ type: 'READY' });
        } catch (err) {
            let errMsg = "Unknown initialization error";
            if (err instanceof Error) { errMsg = `${err.name}: ${err.message}\nStack: ${err.stack}`; } 
            else if (err && typeof err === 'object') { errMsg = `Thrown Object: ${err.name || 'Unknown'}`; if (err.code !== undefined) errMsg += ` (Code: ${err.code})`; try { errMsg += `\nDetails: ${JSON.stringify(err)}`; } catch(e) {} } 
            else { errMsg = String(err); }
            console.error(`[Worker ${workerId}] INIT_FAILED:`, errMsg);
            sendToMain({ type: 'INIT_FAILED', error: errMsg });
        }
    } else if (data.type === 'ADD_PEER') {
        const port = data.port; peerPorts.set(data.targetId, port); port.onmessage = (e) => handlePeerMessage(data.targetId, e.data); port.start();
    } else if (data.type === 'CALL_EXPORT') {
        if (!isReady) {
            const callerPort = peerPorts.get(data.originalCallerId || 0);
            if (callerPort) callerPort.postMessage({ type: 'EXPORT_RESULT', requestId: data.requestId, success: false, error: 'AG_ERR_INVALID_CALL_STATE' });
            else sendToMain({ type: 'EXPORT_RESULT', requestId: data.requestId, success: false, error: 'AG_ERR_INVALID_CALL_STATE' });
            return;
        }
        try {
            const func = wasmInstance.exports[data.functionName];
            if (typeof func !== 'function') throw new Error(`Invalid function name: ${data.functionName}`);
            const result = func(...(data.args || []));
            const callerPort = peerPorts.get(data.originalCallerId || 0);
            if (callerPort) callerPort.postMessage({ type: 'EXPORT_RESULT', requestId: data.requestId, success: true, result });
            else sendToMain({ type: 'EXPORT_RESULT', requestId: data.requestId, success: true, result });
        } catch (err) {
            let errMsg = "Unknown export error";
            if (err instanceof Error) { errMsg = `${err.name}: ${err.message}\n${err.stack || ''}`; } 
            else if (err && typeof err === 'object') { errMsg = `Thrown Object: ${err.name || 'Unknown'} (Code: ${err.code})`; } 
            else { errMsg = String(err); }
            console.error(`[Worker ${workerId}] CALL_EXPORT error:`, errMsg);
            const callerPort = peerPorts.get(data.originalCallerId || 0);
            if (callerPort) callerPort.postMessage({ type: 'EXPORT_RESULT', requestId: data.requestId, success: false, error: errMsg });
            else sendToMain({ type: 'EXPORT_RESULT', requestId: data.requestId, success: false, error: errMsg });
        }
    } else if (data.type === 'PING_PEER') {
        const targetPort = peerPorts.get(data.targetId);
        if (targetPort) { targetPort.postMessage({ type: 'PING_RECEIVED', from: workerId }); }
        else { sendToMain({ type: 'MSG_ERR', msg: `Worker ${workerId} failed to ping ${data.targetId}: peer not found` }); }
    } else if (data.type === 'REGISTER_WORKER_EXTENSION') {
        try { const func = eval('(' + data.func_str + ')'); workerLocalExtensions.set(data.name, func); } 
        catch (e) { sendToMain({ type: 'MSG_ERR', msg: `Worker ${workerId} failed to register extension: ${e.message}` }); }
    } else if (data.type === 'SHUTDOWN') {
        if (wasmInstance && wasmInstance.exports.autogen_shutdown) { try { wasmInstance.exports.autogen_shutdown(); } catch (e) {} }
        self.close();
    }
}

function handlePeerMessage(callerId, data) {
    if (data.type === 'POST_ASYNC_TASK') {
        const future_ptr = Number(data.future_ptr); const view = SharedViews.dataView;
        if (!isReady) { view.setBigUint64(future_ptr + 8, 0n, true); view.setUint32(future_ptr + 4, 0xDEADBEEF, true); view.setUint32(future_ptr, 2, true); Atomics.notify(SharedViews.int32, future_ptr / 4, 1); return; }
        try {
            const dispatcher_ptr = Number(data.dispatcher_ptr);
            const result = wasmInstance.exports.autogen_dispatch(BigInt(dispatcher_ptr), 0, BigInt(data.this_ptr ?? 0), BigInt(data.args_ptr ?? 0));
            if (result === 0xBADF00Dn || result === 0xBADF00D) {
                view.setBigUint64(future_ptr + 8, 0n, true); view.setUint32(future_ptr + 4, 0xDEADBEEF, true); view.setUint32(future_ptr, 2, true);
                if (Number(data.args_ptr) !== 0 && wasmInstance.exports.cppfree) { wasmInstance.exports.cppfree(BigInt(data.args_ptr)); }
            } else { 
                view.setBigUint64(future_ptr + 8, result, true); view.setUint32(future_ptr, 1, true); 
            }
        } catch (err) {
            let errMsg = "Unknown dispatch error";
            if (err instanceof Error) { errMsg = `${err.name}: ${err.message}`; } 
            else if (err && typeof err === 'object') { errMsg = `Thrown Object: ${err.name || 'Unknown'} (Code: ${err.code})`; } 
            else { errMsg = String(err); }
            console.error(`[Worker ${workerId}] Dispatch error:`, errMsg);
            sendToMain({ type: 'MSG_ERR', msg: `Worker ${workerId} dispatch error: ${errMsg}` });
            view.setBigUint64(future_ptr + 8, 0n, true); view.setUint32(future_ptr + 4, 0xDEADBEEF, true); view.setUint32(future_ptr, 2, true);
            if (Number(data.args_ptr) !== 0 && wasmInstance.exports.cppfree) { wasmInstance.exports.cppfree(BigInt(data.args_ptr)); }
        }
        Atomics.notify(SharedViews.int32, future_ptr / 4, 1);
        if (wasmInstance.exports.agresume_future) { wasmInstance.exports.agresume_future(BigInt(future_ptr)); }
    } else if (data.type === 'SYNC_CALL') {
        const sync_req_ptr = Number(data.sync_req_ptr); const view = SharedViews.dataView;
        try {
            const dispatcher_ptr = Number(data.dispatcher_ptr);
            const result = wasmInstance.exports.autogen_dispatch(BigInt(dispatcher_ptr), 0, BigInt(data.this_ptr ?? 0), BigInt(data.args_ptr ?? 0));
            view.setBigUint64(sync_req_ptr + 32, result, true); view.setUint32(sync_req_ptr, 1, true);
        } catch (err) {
            let errMsg = "Unknown dispatch error";
            if (err instanceof Error) { errMsg = `${err.name}: ${err.message}`; } 
            else if (err && typeof err === 'object') { errMsg = `Thrown Object: ${err.name || 'Unknown'} (Code: ${err.code})`; } 
            else { errMsg = String(err); }
            console.error(`[Worker ${workerId}] Sync dispatch error:`, errMsg);
            sendToMain({ type: 'MSG_ERR', msg: `Worker ${workerId} sync dispatch error: ${errMsg}` });
            view.setBigUint64(sync_req_ptr + 32, 0n, true); view.setUint32(sync_req_ptr + 4, 0xDEADBEEF, true); view.setUint32(sync_req_ptr, 2, true);
            if (Number(data.args_ptr) !== 0 && wasmInstance.exports.cppfree) { wasmInstance.exports.cppfree(BigInt(data.args_ptr)); }
        }
        Atomics.notify(SharedViews.int32, sync_req_ptr / 4, 1);
    } else if (data.type === 'PING_RECEIVED') { sendToMain({ type: 'PONG_FROM_WORKER', from: workerId, originalCaller: callerId }); }
    else if (data.type === 'EXPORT_RESULT') { sendToMain({ type: 'EXPORT_RESULT', requestId: data.requestId, success: data.success, result: data.result, error: data.error }); }
}

function sendToMain(data) { if (mainThreadPort) mainThreadPort.postMessage(data); else self.postMessage(data); }

function readString(ptr) {
    ptr = Number(ptr); if (!sharedMemory || !ptr) return "";
    try {
        const memory = SharedViews.uint8; if (ptr >= memory.length) return "[INVALID PTR]";
        let str = ""; for (let i = ptr; i < memory.length && memory[i] !== 0; i++) { if (str.length > 4096) { str += "...[TRUNCATED]"; break; } str += String.fromCharCode(memory[i]); } return str;
    } catch (err) { return `[readString error: ${err.message}]`; }
}