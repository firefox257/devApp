// fetch_ext.js
// Autogen Phase 3 fetch extension (heap-pointer ABI).
//
// Handler contract (worker-local): (argsPtr) => heap pointer | 0/undefined
//   - argsPtr points to packed FetchArgs { uint32 urlCStrPtr; }
//   - The extension OWNS args cleanup once delivered: free the owned
//     C-string copy, then the args block (POD -> agFree).
//   - Returns a RAW FetchResult struct pointer (pointer result: ownership
//     transfers to C++, which frees payload + struct via fetch_free_result).
//
// NOTE: this function is serialized with toString() and eval'd inside the
// worker, so it may ONLY reference worker-scope globals:
// agReader, agWriter, agMalloc, agFree, sharedMemory, wasmInstance, workerId.

/**
 * Registers the Autogen fetch worker extension (raw binary/text payloads).
 * @param {AutogenRuntime} runtime - The active AutogenRuntime instance.
 */
export function registerFetchExtension(runtime) {
    runtime.registerWorkerExtension("fetch", async (argsPtr) => {
        // 1. Read packed FetchArgs { uint32 url; } -> { ptr, text }
        const r = agReader(argsPtr);
        const url = r.cstring();

        // 2. CLEANUP FIRST (extension responsibility). Free the owned
        //    C-string copy, then the POD args block. Doing this BEFORE any
        //    await guarantees no leak if fetch() throws (rejected future).
        agFree(url.ptr);
        agFree(argsPtr);

        // 3. Perform the network request on the worker's event loop.
        const response = await fetch(url.text);
        const bytes = new Uint8Array(await response.arrayBuffer());
        const size = bytes.length;

        // 4. Payload buffer. Empty bodies (e.g. 204) -> data_ptr = 0.
        let dataPtr = 0;
        if (size > 0) {
            dataPtr = agMalloc(size);
            // Fresh view AFTER alloc: heap growth may have detached the buffer.
            new Uint8Array(sharedMemory.buffer).set(bytes, dataPtr);
        }

        // 5. FetchResult struct: packed { ptr data_ptr; uint32 size; uint32 status; }
        //    = 12 bytes. agWriter refreshes its DataView after growth internally.
        const structPtr = agMalloc(12);
        agWriter(structPtr)
            .ptr(dataPtr)
            .uint32(size)
            .uint32(response.status);

        // 6. RAW struct pointer. Pointer results are NOT auto-freed by the
        //    runtime; C++ receives it via ag_await(FetchResult*, fut) and
        //    must free payload + struct (fetch_free_result).
        return structPtr;
    });
}