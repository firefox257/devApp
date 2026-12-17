// ./tests/errors.js
async function runErrorTests(runtime, log) {
	// 1. JS_Invalid_Export_Name
	try {
		await runtime.callExport(0, 'this_export_does_not_exist');
		log({ workerId: 0, testName: 'JS_Invalid_Export_Name', passed: false, message: 'Should have rejected an invalid export name' });
	} catch (e) {
		const ok = e.message.includes('Invalid function name');
		log({ workerId: 0, testName: 'JS_Invalid_Export_Name', passed: ok, message: ok ? 'Correctly rejected an invalid export name' : `Wrong error: ${e.message}` });
	}

	// 2. JS_Worker_Not_Ready
	try {
		await runtime.callExport(99, 'test_alloc_4_bytes');
		log({ workerId: 0, testName: 'JS_Worker_Not_Ready', passed: false, message: 'Should have rejected an unknown worker id' });
	} catch (e) {
		const ok = e.message.includes('not ready');
		log({ workerId: 0, testName: 'JS_Worker_Not_Ready', passed: ok, message: ok ? 'Correctly rejected a call to a non-existent worker' : `Wrong error: ${e.message}` });
	}

	// 3. CPP_Ext_Unknown_Sync (unregistered extension -> default value on error)
	try {
		const res = await runtime.callExport(0, 'test_ext_unknown_sync');
		if (res === 1) {
			log({ workerId: 0, testName: 'CPP_Ext_Unknown_Sync', passed: true, message: 'ag_ext_sync returned the default value when the extension was not registered (error path)' });
		} else {
			log({ workerId: 0, testName: 'CPP_Ext_Unknown_Sync', passed: false, message: `Unknown sync ext error path failed (got ${res})` });
		}
	} catch (e) {
		log({ workerId: 0, testName: 'CPP_Ext_Unknown_Sync', passed: false, message: `Exception: ${e.message}` });
	}

	// 4. JS_Ext_Unknown_Async_Rejects (unregistered extension -> rejected future)
	try {
		const futPtr = await runtime.callExport(0, 'test_ext_unknown_async');
		try {
			await runtime.wrapFuture(futPtr).awaitResult('int32');
			log({ workerId: 0, testName: 'JS_Ext_Unknown_Async_Rejects', passed: false, message: 'Future should have been rejected for an unregistered extension' });
		} catch (e) {
			const ok = e.message.includes('rejected');
			log({ workerId: 0, testName: 'JS_Ext_Unknown_Async_Rejects', passed: ok, message: ok ? 'Unregistered extension correctly rejected the future (0xDEADBEEF)' : `Wrong error: ${e.message}` });
		}
	} catch (e) {
		log({ workerId: 0, testName: 'JS_Ext_Unknown_Async_Rejects', passed: false, message: `Exception: ${e.message}` });
	}

	// 5. JS_Future_Rejection_ErrorCode
	try {
		const futPtr = await runtime.callExport(0, 'test_reject_future');
		const fut = runtime.wrapFuture(futPtr);
		const code = fut.errorCode; // rejected synchronously in C++ before return
		try {
			await fut.awaitResult('int32');
			log({ workerId: 0, testName: 'JS_Future_Rejection_ErrorCode', passed: false, message: 'awaitResult should have thrown for a rejected future' });
		} catch (e) {
			const ok = e.message.includes('rejected') && code === 0xDEADBEEF;
			log({ workerId: 0, testName: 'JS_Future_Rejection_ErrorCode', passed: ok, message: ok ? 'Rejected future exposed errorCode 0xDEADBEEF and awaitResult threw' : `code=${code}, err=${e.message}` });
		}
	} catch (e) {
		log({ workerId: 0, testName: 'JS_Future_Rejection_ErrorCode', passed: false, message: `Exception: ${e.message}` });
	}
}