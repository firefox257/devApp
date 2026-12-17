// ./tests/lifecycle.js
async function runLifecycleTests(runtime, log) {
    // 1. JS_Memory_Growth_Resilience
    try {
        const structPtr = Number(await runtime.callExport(0, 'test_alloc_4_bytes'));
        if (structPtr && structPtr !== 0xDEADBEEF) {
            AgMem.setUint32(runtime.sharedMemory, structPtr, 0, 42);
            const oldBuffer = runtime.sharedMemory.buffer;
            runtime.sharedMemory.grow(10);
            const newBuffer = runtime.sharedMemory.buffer;
            if (oldBuffer !== newBuffer) {
                const a = AgMem.getUint32(runtime.sharedMemory, structPtr, 0);
                if (a === 42) { log({ workerId: 0, testName: 'JS_Memory_Growth_Resilience', passed: true, message: 'Data correctly persisted and was readable after WebAssembly.Memory growth (helpers refreshed views)' }); } 
                else { log({ workerId: 0, testName: 'JS_Memory_Growth_Resilience', passed: false, message: `Data mismatch after growth: a=${a}` }); }
            } else { log({ workerId: 0, testName: 'JS_Memory_Growth_Resilience', passed: false, message: 'Memory did not grow as expected' }); }
            runtime.free(structPtr);
        } else { log({ workerId: 0, testName: 'JS_Memory_Growth_Resilience', passed: false, message: 'Failed to get pointer for growth test' }); }
    } catch (e) { log({ workerId: 0, testName: 'JS_Memory_Growth_Resilience', passed: false, message: `Exception: ${e.message}` }); }

    // 2. Worker_Memory_Growth_Resilience
    try {
        const structPtr = Number(await runtime.callExport(0, 'test_alloc_4_bytes'));
        if (structPtr && structPtr !== 0xDEADBEEF) {
            AgMem.setUint32(runtime.sharedMemory, structPtr, 0, 99);
            runtime.sharedMemory.grow(5);
            const result = await runtime.callExport(0, 'test_read_4_bytes', BigInt(structPtr));
            if (result === 99) { log({ workerId: 0, testName: 'Worker_Memory_Growth_Resilience', passed: true, message: 'Worker successfully read data after main-thread WebAssembly.Memory growth' }); } 
            else { log({ workerId: 0, testName: 'Worker_Memory_Growth_Resilience', passed: false, message: `Worker read mismatch after growth: expected 99, got ${result}` }); }
            runtime.free(structPtr);
        } else { log({ workerId: 0, testName: 'Worker_Memory_Growth_Resilience', passed: false, message: 'Failed to get pointer for worker growth test' }); }
    } catch (e) { log({ workerId: 0, testName: 'Worker_Memory_Growth_Resilience', passed: false, message: `Exception: ${e.message}` }); }

    // 3. C++_Logging_Pipeline
    try {
        const logResult = await runtime.callExport(0, 'test_trigger_logs');
        if (logResult === 1) { log({ workerId: 0, testName: 'C++_Logging_Pipeline', passed: true, message: 'Successfully triggered msginfo, msgwarn, msgerr from C++ to main thread' }); } 
        else { log({ workerId: 0, testName: 'C++_Logging_Pipeline', passed: false, message: `Logging test returned ${logResult} instead of 1` }); }
    } catch (e) { log({ workerId: 0, testName: 'C++_Logging_Pipeline', passed: false, message: `Exception: ${e.message}` }); }

    // 4. JS_Shared_Memory_Pointer_Validation
    try {
        const ptr1 = Number(await runtime.callExport(0, 'test_alloc_8_bytes'));
        const ptr2 = Number(await runtime.callExport(0, 'test_alloc_8_bytes'));
        if (ptr1 !== ptr2 && ptr1 !== 0 && ptr2 !== 0) {
            AgMem.setUint32(runtime.sharedMemory, ptr1, 0, 0x12345678);
            const readVal = await runtime.callExport(0, 'test_read_4_bytes', BigInt(ptr1));
            if (readVal === 0x12345678) { log({ workerId: 0, testName: 'JS_Shared_Memory_Pointer_Validation', passed: true, message: 'Successfully validated distinct shared memory pointers and cross-boundary read/write' }); } 
            else { log({ workerId: 0, testName: 'JS_Shared_Memory_Pointer_Validation', passed: false, message: `Pointer read mismatch: expected 0x12345678, got ${readVal.toString(16)}` }); }
            runtime.free(ptr1); runtime.free(ptr2);
        } else { log({ workerId: 0, testName: 'JS_Shared_Memory_Pointer_Validation', passed: false, message: 'Failed to allocate distinct shared memory pointers' }); }
    } catch (e) { log({ workerId: 0, testName: 'JS_Shared_Memory_Pointer_Validation', passed: false, message: `Exception: ${e.message}` }); }

    // 5. JS_Memory_Helpers_Cursor (AgReader/AgWriter incremental, all primitives)
    try {
        const p = runtime.malloc(48);
        const w = runtime.writer(p);
        w.int8(-5).uint8(250).int16(-1234).uint16(60000)
         .int32(-100000).uint32(3000000000)
         .int64(-1234567890123n).uint64(1234567890123n)
         .float(1.5).double(3.14159).bool(true).char('A').ptr(0x12345678);
        const r = runtime.reader(p);
        const ok =
            r.int8() === -5 && r.uint8() === 250 && r.int16() === -1234 && r.uint16() === 60000 &&
            r.int32() === -100000 && r.uint32() === 3000000000 &&
            r.int64() === -1234567890123n && r.uint64() === 1234567890123n &&
            r.float() === 1.5 && Math.abs(r.double() - 3.14159) < 1e-9 &&
            r.bool() === true && r.char() === 'A' && r.ptr() === 0x12345678 && r.tell() === 48;
        runtime.free(p);
        log({ workerId: 0, testName: 'JS_Memory_Helpers_Cursor', passed: ok, message: ok ? 'AgWriter/AgReader round-tripped every primitive (incl. 64-bit BigInt, char, bool, ptr) with correct auto-advancing offsets' : 'Cursor helper round-trip mismatch' });
    } catch (e) { log({ workerId: 0, testName: 'JS_Memory_Helpers_Cursor', passed: false, message: `Exception: ${e.message}` }); }

    // 6. JS_Memory_Helpers_Absolute (AgMem ptr+offset, allocValue, allocCString)
    try {
        const p = runtime.malloc(8);
        AgMem.setUint32(runtime.sharedMemory, p, 0, 0xCAFEBABE);
        AgMem.setFloat32(runtime.sharedMemory, p, 4, 2.5);
        const okAbs = AgMem.getUint32(runtime.sharedMemory, p, 0) === 0xCAFEBABE && AgMem.getFloat32(runtime.sharedMemory, p, 4) === 2.5;
        runtime.free(p);
        const vp = runtime.allocValue('int32', 42);
        const okVal = AgMem.getInt32(runtime.sharedMemory, vp, 0) === 42;
        runtime.free(vp);
        const sp = runtime.allocCString("Autogen");
        const okStr = runtime.readCString(sp) === "Autogen";
        runtime.free(sp);
        const ok = okAbs && okVal && okStr;
        log({ workerId: 0, testName: 'JS_Memory_Helpers_Absolute', passed: ok, message: ok ? 'AgMem absolute ptr+offset get/set, runtime.allocValue, and allocCString/readCString all verified' : `Absolute helper mismatch (abs=${okAbs}, val=${okVal}, str=${okStr})` });
    } catch (e) { log({ workerId: 0, testName: 'JS_Memory_Helpers_Absolute', passed: false, message: `Exception: ${e.message}` }); }

    // 7. Runtime_Shutdown (must run LAST)
    try {
        if (runtime.state === 'RUNNING' || runtime.state === 'READY') {
            runtime.shutdown();
            if (runtime.state === 'SHUTDOWN') { log({ workerId: 0, testName: 'Runtime_Shutdown_State', passed: true, message: 'Runtime state correctly transitioned to SHUTDOWN' }); } 
            else { log({ workerId: 0, testName: 'Runtime_Shutdown_State', passed: false, message: `Expected SHUTDOWN state, got ${runtime.state}` }); }
            try {
                await runtime.callExport(0, 'test_alloc_4_bytes');
                log({ workerId: 0, testName: 'Runtime_Shutdown_Rejects_Calls', passed: false, message: 'Should have rejected call after shutdown' });
            } catch (e) {
                if (e.message.includes('shutdown') || e.message.includes('not ready')) { log({ workerId: 0, testName: 'Runtime_Shutdown_Rejects_Calls', passed: true, message: 'Correctly rejected call after shutdown' }); } 
                else { log({ workerId: 0, testName: 'Runtime_Shutdown_Rejects_Calls', passed: false, message: `Wrong error message: ${e.message}` }); }
            }
        } else { log({ workerId: 0, testName: 'Runtime_Shutdown', passed: false, message: `Runtime not in READY/RUNNING state before shutdown test: ${runtime.state}` }); }
    } catch (e) { log({ workerId: 0, testName: 'Runtime_Shutdown', passed: false, message: `Exception: ${e.message}` }); }
}