// ./test_extensions_stress.cpp
// Extension stress test for the heap-pointer ABI (packed structs, no JSON).
#include <autogen.hpp>
#include <cstring>

ag_dedicated_thread_count(1);
ag_undedicated_thread_count(2);

// ---------------------------------------------------------------------------
// Caller-defined packed payloads. Heap-allocated; only the pointer is passed.
// Field order/sizes must match the JS cursor reads exactly (packed = no padding).
// ---------------------------------------------------------------------------
struct __attribute__((packed)) StressPayload {
    int8_t   i8;
    uint8_t  u8;
    int16_t  i16;
    uint16_t u16;
    int32_t  i32;
    uint32_t u32;    // == seed
    int64_t  i64;
    uint64_t u64;
    float    f32;
    double   f64;
    uint8_t  b;      // bool
    char     c;
    uint32_t magic;  // 0xC0FFEE
};

struct __attribute__((packed)) Inner { int32_t x; int32_t y; };

struct __attribute__((packed)) ComplexPayload {
    uint32_t str;    // OWNED heap C-string copy (ag_string::to_wire)
    uint32_t inner;  // OWNED heap Inner*
    double   scale;
    uint32_t count;  // == seed
    uint8_t  flag;
};

struct __attribute__((packed)) FnfPayload { uint32_t counter; uint32_t seed; };

static inline StressPayload* make_payload(uint32_t seed) {
    return new StressPayload{
        (int8_t)(-(int32_t)(seed % 100)),
        (uint8_t)(seed % 256),
        (int16_t)(-(int32_t)(seed % 1000)),
        (uint16_t)(seed % 65536),
        -(int32_t)seed,
        seed,
        -(int64_t)seed * 1000000LL,
        (uint64_t)seed * 1000000ULL,
        (float)seed * 0.5f,
        (double)seed * 0.25,
        (uint8_t)((seed & 1) ? 1 : 0),
        (char)('A' + (seed % 26)),
        0xC0FFEEu
    };
}

// Test 1: Main Thread Async Extension (packed struct)
ag_export(test_stress_ext_main_async)
ag_future* test_stress_ext_main_async(uint32_t seed) {
    StressPayload* p = make_payload(seed);
    ag_future* fut = ag_ext_async(int32_t, ag_ext::main, "stress_main_ext", p);
    int32_t result = ag_await(int32_t, fut);
    ag_return (result == 1) ? 1 : 0;
}

// Test 2: Main Thread Sync Extension (packed struct)
ag_export(test_stress_ext_main_sync)
uint32_t test_stress_ext_main_sync(uint32_t seed) {
    StressPayload* p = make_payload(seed);
    int32_t result = ag_ext_sync(int32_t, ag_ext::main, "stress_main_ext", p);
    return (result == 1) ? 1 : 0;
}

// Test 3: Worker Local Async Extension (packed struct)
ag_export(test_stress_ext_worker_async)
ag_future* test_stress_ext_worker_async(uint32_t seed) {
    StressPayload* p = make_payload(seed);
    ag_future* fut = ag_ext_async(int32_t, ag_ext::worker, "stress_worker_ext", p);
    int32_t result = ag_await(int32_t, fut);
    ag_return (result == 1) ? 1 : 0;
}

// Test 4: Worker Local Sync Extension (packed struct)
ag_export(test_stress_ext_worker_sync)
uint32_t test_stress_ext_worker_sync(uint32_t seed) {
    StressPayload* p = make_payload(seed);
    int32_t result = ag_ext_sync(int32_t, ag_ext::worker, "stress_worker_ext", p);
    return (result == 1) ? 1 : 0;
}

// Test 5: Fire and Forget Extension (packed struct, borrowed counter).
// Worker-local fire-and-forget runs synchronously inside the import call, so
// the counter is already incremented when control returns (no busy-wait needed).
ag_export(test_stress_ext_fire_and_forget)
uint32_t test_stress_ext_fire_and_forget(uint32_t seed) {
    uint32_t* counter = (uint32_t*)malloc(sizeof(uint32_t));
    *counter = 0;
    FnfPayload* p = new FnfPayload{ (uint32_t)(uintptr_t)counter, seed };
    ag_ext_fire(ag_ext::worker, "stress_worker_ext_fnf", p);
    uint32_t result = __atomic_load_n(counter, __ATOMIC_SEQ_CST);
    free(counter); // counter is borrowed by the extension; C++ owns and frees it
    return (result == 1) ? 1 : 0;
}

// Test 6: Complex payload (ag_string + owned nested struct + special characters)
ag_export(test_stress_ext_complex)
ag_future* test_stress_ext_complex(uint32_t seed) {
    ag_string s = "line1\nline2\ttab \"quotes\" emoji:😀";
    Inner* inner = new Inner{ (int32_t)seed, -(int32_t)seed };
    ComplexPayload* p = new ComplexPayload{
        s.to_wire(),
        (uint32_t)(uintptr_t)inner,
        (double)seed * 1.5,
        seed,
        (uint8_t)((seed & 1) ? 1 : 0)
    };
    ag_future* fut = ag_ext_async(int32_t, ag_ext::main, "stress_main_ext_complex", p);
    int32_t result = ag_await(int32_t, fut);
    ag_return (result == 1) ? 1 : 0;
}

// Logging tests to verify msginfo/msgwarn/msgerr capture
ag_export(test_logging_stress)
void test_logging_stress() {
    msginfo << "Extension stress test started";
    msgwarn << "This is a warning from the stress test";
    msgerr << "This is an error from the stress test";
}