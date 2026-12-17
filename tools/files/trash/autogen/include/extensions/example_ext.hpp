// ./include/extensions/example_ext.hpp
#ifndef EXAMPLE_EXT_HPP
#define EXAMPLE_EXT_HPP

#include "autogen.hpp"

// Result type returned by the class-pointer extension test.
struct __attribute__((packed)) TestPoint { int32_t x; int32_t y; };

namespace ext {
    // Caller-defined packed argument structs. Heap-allocated, only the pointer
    // is passed to the extension. The extension owns cleanup once delivered.
    struct __attribute__((packed)) AddArgs   { int32_t a; int32_t b; };
    struct __attribute__((packed)) MulArgs   { int32_t a; int32_t b; };
    struct __attribute__((packed)) StrArgs   { uint64_t str; };     // ptr to OWNED heap C-string copy
    struct __attribute__((packed)) PointArgs { int32_t x; int32_t y; };
    struct __attribute__((packed)) FnfArgs   { uint64_t counter; }; // BORROWED counter pointer

    inline ag_future* add_async(int a, int b) {
        AddArgs* args = new AddArgs{ a, b };
        return ag_ext_async(int, ag_ext::main, "test_main_ext_add", args);
    }
    inline int add_sync(int a, int b) {
        AddArgs* args = new AddArgs{ a, b };
        return ag_ext_sync(int, ag_ext::main, "test_main_ext_add", args);
    }
    inline ag_future* add_async_promise(int a, int b) {
        AddArgs* args = new AddArgs{ a, b };
        return ag_ext_async(int, ag_ext::main, "test_main_ext_async_add", args);
    }

    inline ag_future* mul_async(int a, int b) {
        MulArgs* args = new MulArgs{ a, b };
        return ag_ext_async(int, ag_ext::worker, "test_worker_ext_mul", args);
    }
    inline int mul_sync(int a, int b) {
        MulArgs* args = new MulArgs{ a, b };
        return ag_ext_sync(int, ag_ext::worker, "test_worker_ext_mul", args);
    }
    inline ag_future* mul_async_promise(int a, int b) {
        MulArgs* args = new MulArgs{ a, b };
        return ag_ext_async(int, ag_ext::worker, "test_worker_ext_async_mul", args);
    }

    inline void fnf_increment(uint32_t* counter_ptr) {
        FnfArgs* args = new FnfArgs{ (uint64_t)(uintptr_t)counter_ptr };
        ag_ext_fire(ag_ext::worker, "test_worker_ext_fnf", args);
    }

    // New ABI coverage: ag_string argument (owned C-string copy on the wire).
    inline ag_future* strlen_async(const ag_string& s) {
        StrArgs* args = new StrArgs{ s.to_wire() };
        return ag_ext_async(int, ag_ext::main, "test_main_ext_strlen", args);
    }

    // New ABI coverage: class-pointer result (ownership transfers to C++).
    inline ag_future* make_point_async(int x, int y) {
        PointArgs* args = new PointArgs{ x, y };
        return ag_ext_async(TestPoint*, ag_ext::main, "test_main_ext_make_point", args);
    }
} // namespace ext

#endif // EXAMPLE_EXT_HPP