// ./test_extensions_stress.cpp
#include <autogen.hpp>
#include <cstring>

ag_dedicated_thread_count(1);
ag_undedicated_thread_count(2);

// Forward declarations for extensions
extern "C" {
    void js_ext_call_async(uint32_t context, const char* name, uint32_t args_ptr, uint32_t future_ptr);
    void js_ext_call_sync(uint32_t context, const char* name, uint32_t args_ptr, uint32_t sync_req_ptr);
    void js_ext_call_fire_and_forget(uint32_t context, const char* name, uint32_t args_ptr);
}

// Test 1: Main Thread Async Extension with JSON String
ag_export(test_stress_ext_main_async)
ag_future* test_stress_ext_main_async() {
    // Create a JSON string object
    const char* json_str = "{\"type\":\"test\",\"value\":42,\"nested\":{\"a\":1,\"b\":2}}";
    ag_future* fut = ag_ext_async(int32_t, ag_ext::main, "stress_main_ext_json", json_str);
    int32_t result = ag_await(int32_t, fut);
    ag_return (result == 1) ? 1 : 0;
}

// Test 2: Main Thread Sync Extension with JSON String
ag_export(test_stress_ext_main_sync)
uint32_t test_stress_ext_main_sync() {
    const char* json_str = "{\"operation\":\"sync\",\"data\":[1,2,3,4,5]}";
    int32_t result = ag_ext_sync(int32_t, ag_ext::main, "stress_main_ext_json", json_str);
    return (result == 1) ? 1 : 0;
}

// Test 3: Worker Local Async Extension with JSON String
ag_export(test_stress_ext_worker_async)
ag_future* test_stress_ext_worker_async() {
    const char* json_str = "{\"worker\":true,\"count\":100,\"items\":[\"a\",\"b\",\"c\"]}";
    ag_future* fut = ag_ext_async(int32_t, ag_ext::worker, "stress_worker_ext_json", json_str);
    int32_t result = ag_await(int32_t, fut);
    ag_return (result == 1) ? 1 : 0;
}

// Test 4: Worker Local Sync Extension with JSON String
ag_export(test_stress_ext_worker_sync)
uint32_t test_stress_ext_worker_sync() {
    const char* json_str = "{\"sync\":true,\"value\":999}";
    int32_t result = ag_ext_sync(int32_t, ag_ext::worker, "stress_worker_ext_json", json_str);
    return (result == 1) ? 1 : 0;
}

// Test 5: Fire and Forget Extension with JSON String
ag_export(test_stress_ext_fire_and_forget)
uint32_t test_stress_ext_fire_and_forget() {
    uint32_t* counter = (uint32_t*)malloc(sizeof(uint32_t));
    *counter = 0;
    const char* json_str = "{\"fire\":\"forget\",\"id\":12345}";
    ag_ext_fire(ag_ext::worker, "stress_worker_ext_fnf_json", (uint32_t)(uintptr_t)counter, json_str);
    // Give it a moment to execute
    for (int i = 0; i < 1000; i++) {}
    uint32_t result = *counter;
    free(counter);
    return (result >= 1) ? 1 : 0;
}

// Test 6: Complex nested JSON with special characters
ag_export(test_stress_ext_complex_json)
ag_future* test_stress_ext_complex_json() {
    const char* json_str = "{\"escaped\":\"line1\\nline2\\ttab\",\"quotes\":\"he said \\\"hello\\\"\",\"unicode\":\"emoji:\\ud83d\\ude00\",\"array\":[1,2,3,{\"nested\":true}]}";
    ag_future* fut = ag_ext_async(int32_t, ag_ext::main, "stress_main_ext_json", json_str);
    int32_t result = ag_await(int32_t, fut);
    ag_return (result == 1) ? 1 : 0;
}

// Logging tests to verify msginfo/msgwarn/msgerr capture
ag_export(test_logging_stress)
void test_logging_stress() {
    msginfo << "JSON stress test started";
    msgwarn << "This is a warning from JSON test";
    msgerr << "This is an error from JSON test";
}