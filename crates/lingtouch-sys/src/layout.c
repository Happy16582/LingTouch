// sizeof() of every ABI struct as the C compiler lays it out, for the Rust layout test.
#include "lingtouch.h"
#include <stdint.h>
#define S(t) (uint32_t)sizeof(t)
uint32_t ling_rust_layout(uint32_t *out, uint32_t capacity) {
    const uint32_t sizes[] = {
        S(ling_error), S(ling_library_config), S(ling_record_info), S(ling_import_config), S(ling_library_import_config),
        S(ling_finalize_import_config), S(ling_device_config), S(ling_device_info), S(ling_board_info), S(ling_boot_config),
        S(ling_runtime_status), S(ling_runtime_config), S(ling_runtime_diagnostics), S(ling_runtime_io_stats),
        S(ling_runtime_storage_stats), S(ling_frame_info), S(ling_contact), S(ling_touch_batch), S(ling_input_status), S(ling_motion), S(ling_pcm_info),
        S(ling_mic_info), S(ling_guest_request), S(ling_guest_result), S(ling_carrier), S(ling_export_config),
        S(ling_transfer_import_config), S(ling_vibrator_info), S(ling_state_info), S(ling_state_save_config),
        S(ling_state_progress)};
    const uint32_t count = sizeof(sizes) / sizeof(sizes[0]);
    for (uint32_t i = 0; i < count && i < capacity; i++)
        out[i] = sizes[i];
    return count;
}
