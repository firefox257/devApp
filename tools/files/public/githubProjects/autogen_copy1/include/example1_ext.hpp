// ./include/example1_ext.hpp
#ifndef EXAMPLE1_EXT_HPP
#define EXAMPLE1_EXT_HPP

#include "autogen.hpp"

namespace ext {

    // Caller-defined packed argument structs. Heap-allocated; ONLY the pointer
    // is passed to the extension. Once delivered, the extension owns cleanup.
    struct __attribute__((packed)) UiLogArgs { uint32_t level; uint32_t value; };
    struct __attribute__((packed)) FetchArgs { uint32_t request_id; };

    // Fire-and-Forget: send a log message to the Main Thread UI.
    inline void ui_add_log(uint32_t level, uint32_t value) {
        UiLogArgs* args = new UiLogArgs{ level, value };
        ag_ext_fire(ag_ext::main, "ui_add_log", args);
    }

    // Synchronous: get a random seed from the Main Thread (no arguments).
    inline uint32_t get_main_thread_seed() {
        return ag_ext_sync(uint32_t, ag_ext::main, "get_main_thread_seed");
    }

    // Asynchronous: perform a mock computation on the local Worker.
    inline ag_future* worker_mock_fetch(uint32_t request_id) {
        FetchArgs* args = new FetchArgs{ request_id };
        return ag_ext_async(uint32_t, ag_ext::worker, "worker_mock_fetch", args);
    }

} // namespace ext

#endif // EXAMPLE1_EXT_HPP