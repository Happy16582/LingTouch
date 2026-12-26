// Compile the actual public entry points with access to their private opaque
// runtime fixture. No engine library is loaded and no worker is started. The
// static archive supplies other domain operations, not a substitute metadata API.
#include "../src/Runtime.cpp"
#include <cassert>

#ifdef LINGTOUCH_TEST_WRAP_THROW
static uint64_t throws = 0;
extern "C" [[noreturn]] void __real___cxa_throw(void *, void *, void (*)(void *));
extern "C" [[noreturn]] void __wrap___cxa_throw(void *exception, void *type, void (*destroy)(void *)) {
    ++throws;
    __real___cxa_throw(exception, type, destroy);
}
#endif

static ling_frame_info metadata(uint64_t sequence) {
    return {sizeof(ling_frame_info), LING_ABI_VERSION, 2, 1, 8, 1, sequence, sequence * 11, 8};
}

int main() {
    // Live policy cannot open an offline boot, accept invalid settings, or
    // schedule engine work before start/after shutdown admission.
    {
        auto offline = std::make_unique<ling_runtime>(nullptr);
        ling_error error{sizeof(error), LING_ABI_VERSION, 0, {}};
        assert(ling_runtime_network_policy(nullptr, 1, 0, &error) == LING_AGAIN);
        assert(ling_runtime_network_policy(offline.get(), 3, 0, &error) == LING_INVALID);
        assert(ling_runtime_network_policy(offline.get(), 1, 2, &error) == LING_INVALID);
        assert(ling_runtime_network_policy(offline.get(), 1, 0, &error) == LING_AGAIN);
        offline->started = true;
        assert(ling_runtime_network_policy(offline.get(), 1, 0, &error) == LING_UNSUPPORTED);
        offline->stopping = true;
        assert(ling_runtime_network_policy(offline.get(), 1, 0, &error) == LING_AGAIN);
    }
    // Exercise the actual Stop/cancel entry points without any engine: after
    // Stop owns input, the watchdog's immediate cancel and later surface-loss
    // cancels must not enqueue an engine-wide release that clips its wake pulse.
    {
        auto stopping = std::make_unique<ling_runtime>(nullptr);
        stopping->started = true;
        ling_error error{sizeof(error), LING_ABI_VERSION, 0, {}};
        assert(ling_runtime_request_shutdown(stopping.get(), &error) == LING_OK);
        assert(stopping->stopping && stopping->shutdown_requested);
        for (unsigned i = 0; i < 100; ++i)
            assert(ling_runtime_cancel_input(stopping.get(), &error) == LING_OK);
        assert(ling_runtime_button(stopping.get(), 0, 1, &error) == LING_AGAIN);
        assert(ling_runtime_pause(stopping.get(), 1, &error) == LING_AGAIN);
        assert(ling_runtime_request_shutdown(stopping.get(), &error) == LING_OK);
        stopping->done = true;
        assert(ling_runtime_destroy(stopping.release(), &error) == LING_OK);
    }
#ifdef LINGTOUCH_TEST_WRAP_THROW
    throws = 0; // The following assertions measure only normal metadata polling.
#endif
    auto runtime = std::make_unique<ling_runtime>(nullptr);
    runtime->mapping_bytes = sizeof(ling_shared_frame) + 8;
    runtime->shared = static_cast<ling_shared_frame *>(mmap(nullptr, runtime->mapping_bytes,
        PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
    assert(runtime->shared != MAP_FAILED);
    *runtime->shared = {sizeof(ling_shared_frame), LING_ABI_VERSION, 0, {}, LING_FRAME_CAPACITY};
    runtime->frame_count = 17;
    runtime->frame_sequence = 13;
    runtime->frame_timestamp = 143;
    runtime->frame_published = 19;
    runtime->pcm_captured = 23;
    runtime->pcm_pulled = 29;
    runtime->pcm.dropped = 31;
    runtime->input_id = 37;

    ling_error error{sizeof(error), LING_ABI_VERSION, 0, {}};
    ling_frame_info out = metadata(999);
    const auto original = out;
    ling_runtime_io_stats before{};
    before.size = sizeof(before);
    before.version = LING_ABI_VERSION;
    assert(ling_runtime_io_statistics(runtime.get(), &before, &error) == LING_OK);
    auto unchanged = [&] {
        ling_runtime_io_stats after{};
        after.size = sizeof(after);
        after.version = LING_ABI_VERSION;
        assert(ling_runtime_io_statistics(runtime.get(), &after, &error) == LING_OK);
        assert(memcmp(&after, &before, sizeof(after)) == 0);
    };
    auto again = [&](uint64_t since) {
        assert(ling_runtime_frame_metadata(runtime.get(), since, &out, &error) == LING_AGAIN);
        assert(error.code == LING_AGAIN && std::string(error.message) == "no newer coherent published frame");
        assert(memcmp(&out, &original, sizeof(out)) == 0);
    };
    for (unsigned i = 0; i < 1000; ++i)
        again(0); // No publication: repeated expected polling leaves output/counters untouched.
#ifdef LINGTOUCH_TEST_WRAP_THROW
    assert(throws == 0); // Fails with the old expected-AGAIN exception path.
#endif
    unchanged();

    const std::array<uint8_t, 8> pixels{1, 2, 3, 4, 5, 6, 7, 8};
    const auto published = metadata(7);
    assert(lt::publish_frame(runtime->shared, published, pixels.data(), pixels.size()));
    assert(ling_runtime_frame_metadata(runtime.get(), 6, &out, &error) == LING_OK);
    assert(error.code == LING_OK && error.message[0] == '\0');
    assert(memcmp(&out, &published, sizeof(out)) == 0);
    unchanged(); // Metadata queries do not advance producer or consumption counters.
    out = original;
    for (unsigned i = 0; i < 1000; ++i)
        again(7);
    again(8);
    again(UINT64_MAX); // Since is by value; an older frame cannot be returned as new.
    assert(ling_runtime_frame_metadata(runtime.get(), 7, &out, nullptr) == LING_AGAIN);
    assert(memcmp(&out, &original, sizeof(out)) == 0);
#ifdef LINGTOUCH_TEST_WRAP_THROW
    assert(throws == 0);
#endif

    // An interrupted publication is expected retry, not malformed metadata.
    __atomic_add_fetch(&runtime->shared->generation, 1, __ATOMIC_SEQ_CST);
    auto invalid = published;
    invalid.bytes = LING_FRAME_CAPACITY + 1;
    lt::store_frame_metadata(runtime->shared->frame, invalid);
    again(0);
#ifdef LINGTOUCH_TEST_WRAP_THROW
    assert(throws == 0); // An unstable publication is also normal polling.
#endif
    __atomic_add_fetch(&runtime->shared->generation, 1, __ATOMIC_SEQ_CST);
    assert(ling_runtime_frame_metadata(runtime.get(), 0, &out, &error) == LING_ENGINE);
    assert(error.code == LING_ENGINE && std::string(error.message) == "invalid published frame metadata");
    assert(memcmp(&out, &original, sizeof(out)) == 0);

    // Runtime validation still precedes output ABI validation; output ABI
    // validation still precedes inspecting the malformed published metadata.
    assert(ling_runtime_frame_metadata(nullptr, 0, nullptr, &error) == LING_INVALID);
    assert(std::string(error.message) == "invalid frame metadata runtime");
    assert(ling_runtime_frame_metadata(runtime.get(), 0, nullptr, &error) == LING_INVALID);
    assert(std::string(error.message) == "invalid ABI size/version");
    out.size = 0;
    const auto invalid_output = out;
    assert(ling_runtime_frame_metadata(runtime.get(), 0, &out, &error) == LING_INVALID);
    assert(std::string(error.message) == "invalid ABI size/version");
#ifdef LINGTOUCH_TEST_WRAP_THROW
    assert(throws > 0); // Real validation failures prove the throw wrapper is active.
#endif
    assert(memcmp(&out, &invalid_output, sizeof(out)) == 0);
    out = original;
    out.version = LING_ABI_VERSION + 1;
    assert(ling_runtime_frame_metadata(runtime.get(), 0, &out, &error) == LING_INVALID);
    assert(std::string(error.message) == "invalid ABI size/version");
    const auto next = metadata(8);
    assert(lt::publish_frame(runtime->shared, next, pixels.data(), pixels.size()));
    out = original;
    assert(ling_runtime_frame_metadata(runtime.get(), 7, &out, &error) == LING_OK);
    assert(memcmp(&out, &next, sizeof(out)) == 0 && error.code == LING_OK && !error.message[0]);
    unchanged();
    assert(ling_runtime_destroy(runtime.release(), &error) == LING_OK);
}
