//! Raw bindings to `Portable/include/lingtouch.h` (ABI 1). Layouts mirror the header field for field; every
//! struct starts with `size, version` and must be initialized through its `new()` (the `LING_INIT` macro).
#![allow(non_camel_case_types)]
use std::ffi::{c_char, c_int, c_void};

extern crate libz_sys;
// OpenSSL 3 for the web proxy (src/network.cpp); this crate links it, vendored for packaged builds.
extern crate openssl_sys;

pub const LING_ABI_VERSION: u32 = 1;
pub const LING_MAX_CONTACTS: usize = 8;
pub const LING_SHUTDOWN_CONFIRMATION_TIMEOUT_MS: u32 = 30000;
pub const LING_SHUTDOWN_GRACE_MS: u32 = 35000;
pub const LING_SHUTDOWN_AGENT_WAIT_MS: u32 = 20000;
pub const LING_BOARD_HEADPHONES: u64 = 1 << 4;
pub const LING_BOARD_USB_KEYBOARD: u64 = 1 << 5;

pub type ling_status = c_int;
pub const LING_OK: ling_status = 0;
pub const LING_INVALID: ling_status = 1;
pub const LING_IO: ling_status = 2;
pub const LING_BUSY: ling_status = 3;
pub const LING_UNSUPPORTED: ling_status = 4;
pub const LING_ENGINE: ling_status = 5;
pub const LING_DIRTY: ling_status = 6;
pub const LING_CANCELLED: ling_status = 7;
pub const LING_AGAIN: ling_status = 8;

pub const LING_STOPPED: u32 = 0;
pub const LING_STARTING: u32 = 1;
pub const LING_RUNNING: u32 = 2;
pub const LING_PAUSED: u32 = 3;
pub const LING_STOPPING: u32 = 4;
pub const LING_FAILED: u32 = 5;

pub const LING_GUEST_PING: u32 = 0;
pub const LING_GUEST_FRONTMOST: u32 = 1;
pub const LING_GUEST_LAUNCH_BUILTIN: u32 = 2;
pub const LING_GUEST_TYPE_TEXT: u32 = 3;
pub const LING_GUEST_SYNC: u32 = 4;
pub const LING_GUEST_LAUNCH_GYRO_PROBE: u32 = 5;
pub const LING_GUEST_NETWORK_CERTIFICATE: u32 = 6;
pub const LING_GUEST_NETWORK_TRUST: u32 = 7;
pub const LING_GUEST_NETWORK_ROUTE: u32 = 8;
pub const LING_GUEST_NETWORK_TRUST_CHUNK: u32 = 9;
pub const LING_GUEST_NETWORK_ROUTE_CHUNK: u32 = 10;
pub const LING_GUEST_LAUNCH_APP: u32 = 11;
pub const LING_GUEST_LOCK_STATUS: u32 = 12;
pub const LING_GUEST_MEDIA_ITMEDIA_CHUNK: u32 = 13;
pub const LING_GUEST_MEDIA_ITPHOTO_CHUNK: u32 = 14;
pub const LING_GUEST_MEDIA_OWNER: u32 = 15;
pub const LING_GUEST_MEDIA_IMPORT: u32 = 16;
pub const LING_GUEST_BACKSPACE: u32 = 17;

macro_rules! abi_struct {
    ($name:ident { $($field:ident : $ty:ty),* $(,)? }) => {
        #[repr(C)]
        #[derive(Clone, Copy)]
        pub struct $name {
            pub size: u32,
            pub version: u32,
            $(pub $field: $ty,)*
        }
        impl $name {
            pub fn new() -> Self {
                // SAFETY: every field is plain data (integers, arrays, nullable pointers, Option<fn>).
                let mut value: Self = unsafe { std::mem::zeroed() };
                value.size = std::mem::size_of::<Self>() as u32;
                value.version = LING_ABI_VERSION;
                value
            }
        }
        impl Default for $name {
            fn default() -> Self { Self::new() }
        }
    };
}

abi_struct!(ling_error { code: i32, message: [c_char; 512] });

#[repr(C)]
pub struct ling_device {
    _private: [u8; 0],
}
#[repr(C)]
pub struct ling_runtime {
    _private: [u8; 0],
}
#[repr(C)]
pub struct ling_library {
    _private: [u8; 0],
}

pub type ling_progress_fn = Option<unsafe extern "C" fn(*mut c_void, u64, u64) -> c_int>;
pub type ling_import_phase_fn = Option<unsafe extern "C" fn(*mut c_void, *const c_char, u64, u64) -> c_int>;
pub type ling_frame_listener = Option<unsafe extern "C" fn(*mut c_void, u64)>;

abi_struct!(ling_library_config { root_path: *const c_char });
abi_struct!(ling_record_info {
    id: [c_char; 64],
    display_name: [c_char; 128],
    board: [c_char; 32],
    build: [c_char; 32],
    base_sha256: [c_char; 65],
    base_path: [c_char; 1024],
    state_path: [c_char; 1024],
    bootrom_path: [c_char; 1024],
    guest_package_path: [c_char; 1024],
    selected: u32,
    dirty: u32,
});
abi_struct!(ling_import_config {
    source: *const c_char,
    destination: *const c_char,
    expected_sha256: *const c_char,
    max_bytes: u64,
    progress: ling_progress_fn,
    opaque: *mut c_void,
});
abi_struct!(ling_library_import_config {
    source_path: *const c_char,
    expected_sha256: *const c_char,
    display_name: *const c_char,
    bootrom_path: *const c_char,
    guest_package_path: *const c_char,
    max_bytes: u64,
    progress: ling_progress_fn,
    opaque: *mut c_void,
});
abi_struct!(ling_export_config { record_id: *const c_char, path: *const c_char, fd: i32, app: *const c_char });
abi_struct!(ling_transfer_import_config { path: *const c_char, fd: i32 });
abi_struct!(ling_finalize_import_config { stage: *const c_char, destination: *const c_char });
abi_struct!(ling_device_config { base_path: *const c_char, state_path: *const c_char, allow_dirty: u32 });
abi_struct!(ling_device_info {
    board: [c_char; 32],
    build: [c_char; 32],
    boot_strategy: [c_char; 32],
    base_sha256: [c_char; 65],
    dirty: u32,
});
abi_struct!(ling_board_info {
    machine: [c_char; 32],
    board: [c_char; 16],
    width: u32,
    height: u32,
    scale: u32,
    orientation: u32,
    max_contacts: u32,
    capabilities: u64,
});
abi_struct!(ling_boot_config {
    machine: *const c_char,
    bootrom_path: *const c_char,
    guest_package_path: *const c_char,
    serial_path: *const c_char,
    audio_enabled: u32,
    headphones: u32,
    network_mode: u32,
    network_local: u32,
    network_socket: *const c_char,
});
abi_struct!(ling_runtime_status {
    state: u32,
    guest_shutdown_confirmed: u32,
    storage_failed: u32,
    dirty: u32,
    engine_exit: i32,
    frames: u64,
});
abi_struct!(ling_runtime_config {
    engine_library: *const c_char,
    device: *mut ling_device,
    boot: ling_boot_config,
    load_state: *const c_char,
});
abi_struct!(ling_runtime_diagnostics {
    engine_ready: u32,
    display_sleeping: u32,
    backlight_level: i32,
    agent_status: u32,
    shutdown_phase: u32,
    shutdown_route: u32,
    shutdown_reply_status: i32,
    shutdown_reply_received: u32,
});
abi_struct!(ling_runtime_io_stats {
    frame_count: u64,
    frame_sequence: u64,
    frame_timestamp_ns: u64,
    frame_published_monotonic_ns: u64,
    pcm_captured_frames: u64,
    pcm_pulled_frames: u64,
    pcm_dropped_frames: u64,
    input_requests: u64,
    pcm_queued_packets: u32,
    reserved: u32,
});
abi_struct!(ling_runtime_storage_stats {
    read_ops: u64,
    read_bytes: u64,
    read_ns: u64,
    write_ops: u64,
    write_bytes: u64,
    write_ns: u64,
    erase_ops: u64,
    erase_ns: u64,
});
abi_struct!(ling_frame_info {
    width: u32,
    height: u32,
    stride: u32,
    format: u32,
    sequence: u64,
    timestamp_ns: u64,
    bytes: u64,
});

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct ling_contact {
    pub size: u32,
    pub version: u32,
    pub id: u32,
    pub phase: u32,
    pub x: f64,
    pub y: f64,
}
impl ling_contact {
    pub fn new(id: u32, phase: u32, x: f64, y: f64) -> Self {
        Self { size: std::mem::size_of::<Self>() as u32, version: LING_ABI_VERSION, id, phase, x, y }
    }
}
abi_struct!(ling_touch_batch { timestamp_ns: u64, count: u32, reserved: u32, contacts: [ling_contact; LING_MAX_CONTACTS] });
abi_struct!(ling_input_status { request_id: u64, state: u32, engine_result: i32 });
abi_struct!(ling_motion {
    timestamp_ns: u64,
    kinds: u32,
    reserved: u32,
    acceleration: [f64; 3],
    angular_velocity: [f64; 3],
});
abi_struct!(ling_pcm_info {
    sample_rate: u32,
    channels: u32,
    frames: u32,
    reserved: u32,
    timestamp_ns: u64,
    dropped_frames: u64,
});
abi_struct!(ling_mic_info {
    sample_rate: u32,
    queued_frames: u32,
    capturing: u32,
    pushed_frames: u64,
    dropped_frames: u64,
});
abi_struct!(ling_vibrator_info { on: u32, reserved: u32, pulses: u64 });
abi_struct!(ling_carrier {
    carrier: [c_char; 64],
    mcc_mnc: [c_char; 8],
    registered: u32,
    sim_present: u32,
    bars: u32,
    last_caller: [c_char; 32],
    last_sender: [c_char; 32],
});
abi_struct!(ling_location {
    latitude: f64,
    longitude: f64,
    altitude: f64,
    speed: f64,
    course: f64,
    accuracy: f64,
    has_altitude: u32,
    reserved: u32,
});
abi_struct!(ling_guest_request { operation: u32, timeout_ms: u32, argument: *const c_char });
abi_struct!(ling_state_info {
    id: [c_char; 40],
    name: [c_char; 128],
    app: [c_char; 64],
    created_ms: i64,
    bytes: u64,
    thumbnail_width: u32,
    thumbnail_height: u32,
    thumbnail_path: [c_char; 1024],
});
abi_struct!(ling_state_save_config { name: *const c_char, app: *const c_char });
abi_struct!(ling_state_progress { active: u32, reserved: u32, phase: [c_char; 32], done: u64, total: u64 });
abi_struct!(ling_guest_result {
    request_id: u64,
    state: u32,
    guest_status: i32,
    bytes: u32,
    reserved: u32,
    output: [c_char; 4096],
});

unsafe extern "C" {
    pub fn ling_abi_version() -> u32;

    pub fn ling_library_open(
        config: *const ling_library_config,
        out: *mut *mut ling_library,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_close(library: *mut ling_library);
    pub fn ling_library_count(library: *mut ling_library, count: *mut u32, error: *mut ling_error) -> ling_status;
    pub fn ling_library_record_at(
        library: *mut ling_library,
        index: u32,
        info: *mut ling_record_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_select(library: *mut ling_library, record_id: *const c_char, error: *mut ling_error) -> ling_status;
    pub fn ling_library_selected(library: *mut ling_library, info: *mut ling_record_info, error: *mut ling_error) -> ling_status;
    pub fn ling_library_rename(
        library: *mut ling_library,
        record_id: *const c_char,
        display_name: *const c_char,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_move(
        library: *mut ling_library,
        record_id: *const c_char,
        index: u32,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_remove(library: *mut ling_library, record_id: *const c_char, error: *mut ling_error) -> ling_status;
    pub fn ling_library_adopt_prepared(
        library: *mut ling_library,
        config: *const ling_library_import_config,
        phase: ling_import_phase_fn,
        opaque: *mut c_void,
        info: *mut ling_record_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_export(
        library: *mut ling_library,
        config: *const ling_export_config,
        phase: ling_import_phase_fn,
        opaque: *mut c_void,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_import_device(
        library: *mut ling_library,
        config: *const ling_transfer_import_config,
        phase: ling_import_phase_fn,
        opaque: *mut c_void,
        info: *mut ling_record_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_set_guest_package(
        library: *mut ling_library,
        record_id: *const c_char,
        path: *const c_char,
        info: *mut ling_record_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_adopt_legacy(
        library: *mut ling_library,
        config: *const ling_library_import_config,
        legacy_state_path: *const c_char,
        info: *mut ling_record_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_device_open_observed(
        library: *mut ling_library,
        record_id: *const c_char,
        allow_dirty: u32,
        progress: ling_progress_fn,
        opaque: *mut c_void,
        device: *mut *mut ling_device,
        error: *mut ling_error,
    ) -> ling_status;

    pub fn ling_engine_board(
        engine_library: *const c_char,
        board: *const c_char,
        info: *mut ling_board_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_device_describe(device: *mut ling_device, info: *mut ling_device_info, error: *mut ling_error) -> ling_status;
    pub fn ling_device_close(device: *mut ling_device);

    pub fn ling_runtime_create(
        config: *const ling_runtime_config,
        out: *mut *mut ling_runtime,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_start(runtime: *mut ling_runtime, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_poll(runtime: *mut ling_runtime, status: *mut ling_runtime_status, error: *mut ling_error)
    -> ling_status;
    pub fn ling_runtime_diagnose(
        runtime: *mut ling_runtime,
        diagnostics: *mut ling_runtime_diagnostics,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_io_statistics(
        runtime: *mut ling_runtime,
        stats: *mut ling_runtime_io_stats,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_storage_statistics(
        runtime: *mut ling_runtime,
        stats: *mut ling_runtime_storage_stats,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_profile(runtime: *mut ling_runtime, path: *const c_char, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_profile_status(runtime: *mut ling_runtime, status: *mut i32, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_pause(runtime: *mut ling_runtime, paused: u32, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_network_policy(
        runtime: *mut ling_runtime,
        mode: u32,
        local_network: u32,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_request_shutdown(runtime: *mut ling_runtime, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_destroy(runtime: *mut ling_runtime, error: *mut ling_error) -> ling_status;
    pub fn ling_library_states(
        library: *mut ling_library,
        record_id: *const c_char,
        out: *mut ling_state_info,
        capacity: u32,
        count: *mut u32,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_rename_state(
        library: *mut ling_library,
        record_id: *const c_char,
        state_id: *const c_char,
        name: *const c_char,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_delete_state(
        library: *mut ling_library,
        record_id: *const c_char,
        state_id: *const c_char,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_save_state(
        runtime: *mut ling_runtime,
        config: *const ling_state_save_config,
        phase: ling_import_phase_fn,
        opaque: *mut c_void,
        info: *mut ling_state_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_check_state(runtime: *mut ling_runtime, state_id: *const c_char, error: *mut ling_error)
    -> ling_status;
    pub fn ling_runtime_discard(runtime: *mut ling_runtime, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_state_progress(
        runtime: *mut ling_runtime,
        progress: *mut ling_state_progress,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_copy_frame(
        runtime: *mut ling_runtime,
        pixels: *mut c_void,
        capacity: u64,
        since_sequence: *mut u64,
        info: *mut ling_frame_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_frame_metadata(
        runtime: *mut ling_runtime,
        since_sequence: u64,
        info: *mut ling_frame_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_set_frame_listener(
        runtime: *mut ling_runtime,
        listener: ling_frame_listener,
        opaque: *mut c_void,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_write_screenshot(
        runtime: *mut ling_runtime,
        private_path: *const c_char,
        info: *mut ling_frame_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_touch(runtime: *mut ling_runtime, batch: *const ling_touch_batch, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_input_status(
        runtime: *mut ling_runtime,
        status: *mut ling_input_status,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_cancel_input(runtime: *mut ling_runtime, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_button(runtime: *mut ling_runtime, button: u32, down: u32, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_keyboard(runtime: *mut ling_runtime, attached: u32, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_key(runtime: *mut ling_runtime, usage: u32, down: u32, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_motion(runtime: *mut ling_runtime, motion: *const ling_motion, error: *mut ling_error) -> ling_status;
    pub fn ling_map_contact(
        px: f64,
        py: f64,
        left: f64,
        top: f64,
        width: f64,
        height: f64,
        rotation: u32,
        x: *mut f64,
        y: *mut f64,
    ) -> ling_status;
    pub fn ling_runtime_pcm(
        runtime: *mut ling_runtime,
        samples: *mut i16,
        capacity_frames: u32,
        info: *mut ling_pcm_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_mic_write(
        runtime: *mut ling_runtime,
        frames: *const i16,
        count: u32,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_mic_info(runtime: *mut ling_runtime, info: *mut ling_mic_info, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_mic_flush(runtime: *mut ling_runtime, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_vibrator(
        runtime: *mut ling_runtime,
        info: *mut ling_vibrator_info,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_hold_storage_sync(runtime: *mut ling_runtime, hold: c_int, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_reload_carrier(runtime: *mut ling_runtime, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_modem(
        runtime: *mut ling_runtime,
        action: *const c_char,
        value: *const c_char,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_modem_status(
        runtime: *mut ling_runtime,
        json: *mut c_char,
        capacity: u32,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_location_defaults(location: *mut ling_location);
    pub fn ling_runtime_set_location(
        runtime: *mut ling_runtime,
        location: *const ling_location,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_location_session(runtime: *mut ling_runtime, active: *mut u32, error: *mut ling_error) -> ling_status;
    pub fn ling_board_has_modem(board: *const c_char) -> u32;
    pub fn ling_carrier_defaults(carrier: *mut ling_carrier);
    pub fn ling_carrier_check(carrier: *const ling_carrier, error: *mut ling_error) -> ling_status;
    pub fn ling_carrier_number_ok(number: *const c_char) -> u32;
    pub fn ling_carrier_sms_length(text: *const c_char, limit: *mut u32) -> u32;
    pub fn ling_library_carrier(
        library: *mut ling_library,
        record_id: *const c_char,
        carrier: *mut ling_carrier,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_library_set_carrier(
        library: *mut ling_library,
        record_id: *const c_char,
        carrier: *const ling_carrier,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_guest_status(runtime: *mut ling_runtime, status: *mut u32, error: *mut ling_error) -> ling_status;
    pub fn ling_runtime_guest_request(
        runtime: *mut ling_runtime,
        request: *const ling_guest_request,
        request_id: *mut u64,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_guest_poll(
        runtime: *mut ling_runtime,
        request_id: u64,
        result: *mut ling_guest_result,
        error: *mut ling_error,
    ) -> ling_status;
    pub fn ling_runtime_guest_cancel(runtime: *mut ling_runtime, request_id: u64, error: *mut ling_error) -> ling_status;
}

/// The guest web proxy (`Portable/network`) through `src/network.cpp`. One per running device.
#[repr(C)]
pub struct ling_net_proxy {
    _private: [u8; 0],
}

#[repr(C)]
pub struct ling_net_activity {
    pub connections: u64,
    pub active: u64,
    pub completed: u64,
    pub failed: u64,
    pub last_result_error: u32,
    pub summary: [c_char; 160],
    pub last_result: [c_char; 512],
}

unsafe extern "C" {
    pub fn ling_net_valid_date(date: *const c_char) -> c_int;
    /// mode 1 direct, 2 archive. Null on failure, with the reason in `error`.
    pub fn ling_net_secure(proxy: *const ling_net_proxy) -> i32;
    pub fn ling_net_set_location(latitude: f64, longitude: f64, accuracy: f64);
    pub fn ling_net_location_requests() -> u64;
    pub fn ling_net_create(
        directory: *const c_char,
        mode: u32,
        date: *const c_char,
        local_network: u32,
        error: *mut c_char,
        capacity: usize,
    ) -> *mut ling_net_proxy;
    pub fn ling_net_configure(
        proxy: *mut ling_net_proxy,
        mode: u32,
        date: *const c_char,
        local_network: u32,
        error: *mut c_char,
        capacity: usize,
    ) -> c_int;
    pub fn ling_net_listen(proxy: *mut ling_net_proxy, path: *const c_char, error: *mut c_char, capacity: usize) -> c_int;
    pub fn ling_net_certificate(proxy: *const ling_net_proxy, out: *mut u8, capacity: usize) -> usize;
    pub fn ling_net_fingerprint(proxy: *const ling_net_proxy, out: *mut c_char, capacity: usize);
    pub fn ling_net_activity_read(proxy: *const ling_net_proxy, out: *mut ling_net_activity);
    pub fn ling_net_destroy(proxy: *mut ling_net_proxy);
    /// Windows only: the ROOT certificate store as a PEM file. How many were written, or -1.
    pub fn ling_net_export_system_roots(path: *const c_char, error: *mut c_char, capacity: usize) -> c_int;
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn abi_version_matches() {
        assert_eq!(unsafe { ling_abi_version() }, LING_ABI_VERSION);
    }

    unsafe extern "C" {
        fn ling_rust_layout(out: *mut u32, capacity: u32) -> u32;
    }

    #[test]
    fn layouts_match_the_header() {
        use std::mem::size_of;
        let rust = [
            size_of::<ling_error>(),
            size_of::<ling_library_config>(),
            size_of::<ling_record_info>(),
            size_of::<ling_import_config>(),
            size_of::<ling_library_import_config>(),
            size_of::<ling_finalize_import_config>(),
            size_of::<ling_device_config>(),
            size_of::<ling_device_info>(),
            size_of::<ling_board_info>(),
            size_of::<ling_boot_config>(),
            size_of::<ling_runtime_status>(),
            size_of::<ling_runtime_config>(),
            size_of::<ling_runtime_diagnostics>(),
            size_of::<ling_runtime_io_stats>(),
            size_of::<ling_runtime_storage_stats>(),
            size_of::<ling_frame_info>(),
            size_of::<ling_contact>(),
            size_of::<ling_touch_batch>(),
            size_of::<ling_input_status>(),
            size_of::<ling_motion>(),
            size_of::<ling_pcm_info>(),
            size_of::<ling_mic_info>(),
            size_of::<ling_guest_request>(),
            size_of::<ling_guest_result>(),
            size_of::<ling_carrier>(),
            size_of::<ling_export_config>(),
            size_of::<ling_transfer_import_config>(),
            size_of::<ling_vibrator_info>(),
            size_of::<ling_state_info>(),
            size_of::<ling_state_save_config>(),
            size_of::<ling_state_progress>(),
        ];
        let mut c = [0u32; 32];
        let count = unsafe { ling_rust_layout(c.as_mut_ptr(), c.len() as u32) } as usize;
        assert_eq!(count, rust.len());
        for (index, (r, c)) in rust.iter().zip(c.iter()).enumerate() {
            assert_eq!(*r as u32, *c, "struct #{index} differs");
        }
    }
}
