// test_fetch.cpp
#include <autogen.hpp>
#include <cstring>
#include "fetch_ext.hpp"

// STEP 1: Define topology
ag_dedicated_thread_count(1);
ag_undedicated_thread_count(1);

// STEP 2: Export test function. MUST return ag_future* because it uses ag_await.
ag_export(test_fetch_url)
ag_future* test_fetch_url(const char* url) {
    msginfo << "Starting fetch for URL: " << url;

    // Dispatch: builds packed FetchArgs{ owned url copy } and passes ONLY
    // the pointer. The extension frees the args once delivered.
    ag_future* fut = fetch(url);

    // POINTER result ABI: the future resolves to the FetchResult struct
    // itself. Ownership transfers here; nothing is auto-freed.
    FetchResult* res = ag_await(FetchResult*, fut);
    if (!res) {
        msgwarn << "Fetch failed or returned null pointer (check console for JS errors)";
        ag_return 0;
    }

    // Save status BEFORE cleanup (the old version read it after free -> UAF).
    uint32_t status = res->status_code;

    if (status == 200 && res->data_ptr != 0 && res->size > 0) {
        // Null-terminated copy for logging (standard C++ malloc/free).
        char* text = (char*)malloc(res->size + 1);
        if (text) {
            memcpy(text, (const void*)(uintptr_t)res->data_ptr, res->size);
            text[res->size] = '\0';
            msginfo << "\n--- FETCHED CONTENT ---\n"
                    << text
                    << "\n-----------------------";
            free(text);
        }
    } else {
        msgwarn << "Fetch completed with status: " << status
                << ", size: " << res->size;
    }

    // CLEANUP: payload buffer + struct (both raw shared-heap POD blocks).
    fetch_free_result(res);

    ag_return status;
}