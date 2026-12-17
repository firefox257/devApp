// ./tests/extensions.js
async function runExtensionTests(runtime, log) {
    // 1. CPP_Ext_Main_Async
    try {
        const futPtr = Number(await runtime.callExport(0, 'test_ext_main_async'));
        const fut = runtime.wrapFuture(futPtr);
        const res = await fut.awaitResult('uint32');
        if (res === 1) { log({ workerId: 0, testName: 'CPP_Ext_Main_Async', passed: true, message: 'ag_ext_async passed a packed-struct pointer to the Main Thread; handler read/freed args and returned an int32 cell (10 + 25 = 35)' }); } 
        else { log({ workerId: 0, testName: 'CPP_Ext_Main_Async', passed: false, message: `Main async ext failed (got ${res})` }); }
    } catch (e) { log({ workerId: 0, testName: 'CPP_Ext_Main_Async', passed: false, message: `Exception: ${e.message}` }); }

    // 2. CPP_Ext_Main_Sync
    try {
        const res = await runtime.callExport(0, 'test_ext_main_sync');
        if (res === 1) { log({ workerId: 0, testName: 'CPP_Ext_Main_Sync', passed: true, message: 'ag_ext_sync blocked, routed a packed-struct pointer to the Main Thread, and returned the correct sync result (100 + 200 = 300)' }); } 
        else { log({ workerId: 0, testName: 'CPP_Ext_Main_Sync', passed: false, message: `Main sync ext failed (got ${res})` }); }
    } catch (e) { log({ workerId: 0, testName: 'CPP_Ext_Main_Sync', passed: false, message: `Exception: ${e.message}` }); }

    // 3. CPP_Ext_Worker_Async
    try {
        const futPtr = Number(await runtime.callExport(0, 'test_ext_worker_async'));
        const fut = runtime.wrapFuture(futPtr);
        const res = await fut.awaitResult('uint32');
        if (res === 1) { log({ workerId: 0, testName: 'CPP_Ext_Worker_Async', passed: true, message: 'ag_ext_async routed a packed-struct pointer to the local Worker context and returned the correct result (6 * 7 = 42)' }); } 
        else { log({ workerId: 0, testName: 'CPP_Ext_Worker_Async', passed: false, message: `Worker async ext failed (got ${res})` }); }
    } catch (e) { log({ workerId: 0, testName: 'CPP_Ext_Worker_Async', passed: false, message: `Exception: ${e.message}` }); }

    // 4. CPP_Ext_Worker_Sync
    try {
        const res = await runtime.callExport(0, 'test_ext_worker_sync');
        if (res === 1) { log({ workerId: 0, testName: 'CPP_Ext_Worker_Sync', passed: true, message: 'ag_ext_sync blocked, executed locally in the Worker context from a packed-struct pointer, and returned the correct result (5 * 8 = 40)' }); } 
        else { log({ workerId: 0, testName: 'CPP_Ext_Worker_Sync', passed: false, message: `Worker sync ext failed (got ${res})` }); }
    } catch (e) { log({ workerId: 0, testName: 'CPP_Ext_Worker_Sync', passed: false, message: `Exception: ${e.message}` }); }

    // 5. CPP_Ext_Fire_And_Forget
    try {
        const res = await runtime.callExport(0, 'test_ext_fire_and_forget');
        if (res === 1) { log({ workerId: 0, testName: 'CPP_Ext_Fire_And_Forget', passed: true, message: 'ag_ext_fire dispatched a one-way packed-struct pointer; worker handler incremented the borrowed counter and freed only the args' }); } 
        else { log({ workerId: 0, testName: 'CPP_Ext_Fire_And_Forget', passed: false, message: `Fire and forget ext failed (got ${res})` }); }
    } catch (e) { log({ workerId: 0, testName: 'CPP_Ext_Fire_And_Forget', passed: false, message: `Exception: ${e.message}` }); }

    // 6. CPP_Ext_Main_Async_Promise
    try {
        const futPtr = Number(await runtime.callExport(0, 'test_ext_main_async_promise'));
        const fut = runtime.wrapFuture(futPtr);
        const res = await fut.awaitResult('uint32');
        if (res === 1) { log({ workerId: 0, testName: 'CPP_Ext_Main_Async_Promise', passed: true, message: 'ag_ext_async handled a Promise-returning Main Thread extension without deadlocking (10 + 25 + 100 = 135)' }); } 
        else { log({ workerId: 0, testName: 'CPP_Ext_Main_Async_Promise', passed: false, message: `Main async promise ext failed (got ${res})` }); }
    } catch (e) { log({ workerId: 0, testName: 'CPP_Ext_Main_Async_Promise', passed: false, message: `Exception: ${e.message}` }); }

    // 7. CPP_Ext_Worker_Async_Promise
    try {
        const futPtr = Number(await runtime.callExport(0, 'test_ext_worker_async_promise'));
        if (futPtr && futPtr !== 0xDEADBEEF) {
            const fut = runtime.wrapFuture(futPtr);
            const res = await fut.awaitResult('uint32');
            if (res === 1) { log({ workerId: 0, testName: 'CPP_Ext_Worker_Async_Promise', passed: true, message: 'ag_await yielded to the JS event loop, handled an async Worker extension, and returned the correct result (6 * 7 = 42)' }); } 
            else { log({ workerId: 0, testName: 'CPP_Ext_Worker_Async_Promise', passed: false, message: `Worker async promise ext failed (got ${res})` }); }
        } else { log({ workerId: 0, testName: 'CPP_Ext_Worker_Async_Promise', passed: false, message: 'Failed to create worker async promise future' }); }
    } catch (e) { log({ workerId: 0, testName: 'CPP_Ext_Worker_Async_Promise', passed: false, message: `Exception: ${e.message}` }); }

    // 8. CPP_Ext_String_Async (ag_string -> owned C-string pointer on the wire)
    try {
        const futPtr = Number(await runtime.callExport(0, 'test_ext_string_async'));
        const fut = runtime.wrapFuture(futPtr);
        const res = await fut.awaitResult('uint32');
        if (res === 1) { log({ workerId: 0, testName: 'CPP_Ext_String_Async', passed: true, message: 'ag_string passed as a packed C-string pointer; JS read it via AgReader.cstring(), freed the copy + args, and returned length ("hello world" = 11)' }); } 
        else { log({ workerId: 0, testName: 'CPP_Ext_String_Async', passed: false, message: `String ext failed (got ${res})` }); }
    } catch (e) { log({ workerId: 0, testName: 'CPP_Ext_String_Async', passed: false, message: `Exception: ${e.message}` }); }

    // 9. CPP_Ext_Class_Ptr (pointer result + exported create/delete functions)
    try {
        const futPtr = Number(await runtime.callExport(0, 'test_ext_class_ptr'));
        const fut = runtime.wrapFuture(futPtr);
        const res = await fut.awaitResult('uint32');
        if (res === 1) { log({ workerId: 0, testName: 'CPP_Ext_Class_Ptr', passed: true, message: 'Extension returned a class pointer via exported create_TestPoint; C++ awaited it (ownership transferred), verified x=3/y=4, and destroyed it via exported delete_TestPoint (no cppfree on a class)' }); } 
        else { log({ workerId: 0, testName: 'CPP_Ext_Class_Ptr', passed: false, message: `Class pointer ext failed (got ${res})` }); }
    } catch (e) { log({ workerId: 0, testName: 'CPP_Ext_Class_Ptr', passed: false, message: `Exception: ${e.message}` }); }
}