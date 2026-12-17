// ./fetch_ext.hpp
// Autogen Phase 3 fetch extension (heap-pointer ABI: no JSON, no auto-packing)
#ifndef FETCH_EXT_HPP
#define FETCH_EXT_HPP

#include <autogen.hpp>
#include <cstdint>
#include <cstdlib>

// ===========================================================================
// WIRE STRUCTS (packed => dense fields in declaration order)
// wasm32 pointers are 4 bytes; JS cursor reads/writes must match exactly.
// ===========================================================================

// Args block: heap-allocated by C++, passed by pointer ONLY.
// Once delivered, the JS extension OWNS cleanup (string copy + this block).
// JS reads: r.cstring()
struct __attribute__((packed)) FetchArgs {
    uint32_t url;         // ptr to an OWNED heap C-string copy (4 bytes)
};

// Result block: heap-allocated by the JS extension (agMalloc).
// POINTER result: ownership transfers to C++; NOT auto-freed.
// JS writes: w.ptr(dataPtr).uint32(size).uint32(status)
struct __attribute__((packed)) FetchResult {
    uint32_t data_ptr;    // ptr to raw payload bytes (0 when size == 0)
    uint32_t size;        // payload size in bytes
    uint32_t status_code; // HTTP status code (e.g. 200, 404)
};                        // total: 12 bytes, packed

// ===========================================================================
// fetch(url) -> ag_future* resolving to FetchResult* (POINTER result ABI)
//
//   FetchResult* res = ag_await(FetchResult*, fetch(url));
//   ... use res ...
//   fetch_free_result(res);   // you MUST free payload + struct
//
// Coroutine infection: any caller using ag_await MUST return ag_future*
// and use ag_return.
//
// Ownership notes:
//  - The url is COPIED into an owned heap C-string; the caller's original
//    buffer (stack / .rodata / JS-allocated) is never touched by the ext.
//  - Delivered  -> extension frees FetchArgs + string copy.
//  - NOT delivered (no handler registered) -> future rejects (0xDEADBEEF),
//    ag_await yields nullptr, and the caller retains the args block.
//    Register the extension BEFORE calling to avoid this path.
// ===========================================================================
inline ag_future* fetch(const char* url) {
    FetchArgs* args = new FetchArgs{ (uint32_t)(uintptr_t)ag_cstr_dup(url) };
    return ag_ext_async(FetchResult*, ag_ext::worker, "fetch", args);
}

// ag_string overload: to_wire() already produces an owned heap C-string copy.
inline ag_future* fetch(const ag_string& url) {
    FetchArgs* args = new FetchArgs{ url.to_wire() };
    return ag_ext_async(FetchResult*, ag_ext::worker, "fetch", args);
}

// Cleanup helper: both blocks are raw shared-heap POD allocations, so plain
// free() is correct (standard C++ free routes to the shared AtomicMalloc).
// NEVER call cppfree from C++.
inline void fetch_free_result(FetchResult* res) {
    if (!res) return;
    if (res->data_ptr) free((void*)(uintptr_t)res->data_ptr);
    free(res);
}

#endif // FETCH_EXT_HPP