#ifndef LINGTOUCH_H
#define LINGTOUCH_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define LING_ABI_VERSION 1u
#define LING_MAX_CONTACTS 8u
#define LING_FRAME_CAPACITY (4096u * 4096u * 4u)
/* Host deadlines begin after requesting semantic guest shutdown, separately
 * from import/startup. Callers may extend observation; never shorten to infer a
 * clean exit. Confirmed cleanup may finish sooner. Kill/timeout retains dirty. */
#define LING_SHUTDOWN_CONFIRMATION_TIMEOUT_MS 30000u
#define LING_SHUTDOWN_GRACE_MS 35000u
/* A Stop before a booting guest's agent first answers (on a device whose agent
 * answered on an earlier boot) waits up to this long for it before asking iOS;
 * callers count their deadlines from when iOS is asked (shutdown_route set). */
#define LING_SHUTDOWN_AGENT_WAIT_MS 20000u
#define LING_INIT(type) {sizeof(type), LING_ABI_VERSION}
typedef enum {
    LING_OK = 0,
    LING_INVALID = 1,
    LING_IO = 2,
    LING_BUSY = 3,
    LING_UNSUPPORTED = 4,
    LING_ENGINE = 5,
    LING_DIRTY = 6,
    LING_CANCELLED = 7,
    LING_AGAIN = 8
} ling_status;
typedef struct {
    uint32_t size, version;
    int32_t code;
    char message[512];
} ling_error;
typedef struct ling_device ling_device;
typedef struct ling_runtime ling_runtime;
typedef struct ling_library ling_library;
/* Durable private device library. Records retain independent immutable bases,
 * writable state and asset copies. Selection is native, atomic and persistent.
 * All callers serialize handle lifetime; cross-process mutations use flock. */
typedef struct {
    uint32_t size, version;
    const char *root_path;
} ling_library_config;
typedef struct {
    uint32_t size, version;
    char id[64], display_name[128], board[32], build[32], base_sha256[65];
    char base_path[1024], state_path[1024], bootrom_path[1024], guest_package_path[1024];
    uint32_t selected, dirty;
} ling_record_info;
ling_status ling_library_open(const ling_library_config *, ling_library **, ling_error *);
void ling_library_close(ling_library *);
ling_status ling_library_count(ling_library *, uint32_t *, ling_error *);
ling_status ling_library_record_at(ling_library *, uint32_t index, ling_record_info *, ling_error *);
ling_status ling_library_select(ling_library *, const char *record_id, ling_error *);
ling_status ling_library_selected(ling_library *, ling_record_info *, ling_error *);
ling_status ling_library_device_open(ling_library *, const char *record_id, uint32_t allow_dirty, ling_device **, ling_error *);
/* Rename a record (1..127 bytes of UTF-8). Allowed while the device runs. */
ling_status ling_library_rename(ling_library *, const char *record_id, const char *display_name, ling_error *);
/* Move a record to [index] in the list (clamped to the last place), running or not. The order is the library's
 * (its `.order` file): ling_library_record_at follows it, new records go last, removed ones drop out, and IDs it names
 * that aren't records are ignored. */
ling_status ling_library_move(ling_library *, const char *record_id, uint32_t index, ling_error *);
/* Permanently delete a stopped record: base, writable state and assets. LING_BUSY while its device
 * is open. If it was selected, the first remaining record (if any) becomes selected. */
ling_status ling_library_remove(ling_library *, const char *record_id, ling_error *);
/* The fake cellular network of a board with a modem (iPhone 3GS, iPhone 4, iPhone 5; the original iPhone's has it built in), per
 * device: saved in its record (carrier.json), applied at every boot as -global ios-baseband.<property>=<value>, and
 * written to a running modem when it changes (ling_runtime_reload_carrier). Synthetic values; the defaults are the 3GPP
 * test network (MCC/MNC 001/01). The rules are the modem's own (qemu-ios hw/misc/ios_baseband_core.c). */
typedef struct {
    uint32_t size, version;
    char carrier[64];     /* 1-32 bytes of UTF-8, no control character or '"' */
    char mcc_mnc[8];      /* MCC (3 digits) + MNC (2 or 3) */
    uint32_t registered, sim_present;
    uint32_t bars;        /* signal, 0-5 */
    char last_caller[32], last_sender[32]; /* the numbers the app's Call and Send text last used ("" for none) */
} ling_carrier;
/* 1 when the board (ling_record_info.board) has a modem: only those devices take carrier settings. */
uint32_t ling_board_has_modem(const char *board);
void ling_carrier_defaults(ling_carrier *);
/* LING_INVALID with a message for the user when the modem would refuse a value. */
ling_status ling_carrier_check(const ling_carrier *, ling_error *);
/* A caller or SMS sender: 1-20 digits, optionally after a '+'. */
uint32_t ling_carrier_number_ok(const char *number);
/* How much of one SMS a text takes: GSM 7-bit septets of 160 when every character is in that alphabet (escaped ones
 * count twice), else UTF-16 units of 70. *limit is 0 for text the modem can't send (characters beyond U+FFFF). */
uint32_t ling_carrier_sms_length(const char *utf8, uint32_t *limit);
/* The record's saved settings, or the defaults. LING_UNSUPPORTED for a board without a modem. */
ling_status ling_library_carrier(ling_library *, const char *record_id, ling_carrier *, ling_error *);
/* Validate (ling_carrier_check) and save. Allowed while the device runs; ling_runtime_reload_carrier applies them. */
ling_status ling_library_set_carrier(ling_library *, const char *record_id, const ling_carrier *, ling_error *);

/* All paths UTF-8, absolute, private app-owned directories. Destination must not
 * exist. Imports stage beside destination and atomically publish after validation.
 * expected_sha256 is mandatory for archives; folder import verifies lock outputs.
 * Progress callback may cancel by returning nonzero, called on importing thread. */
typedef int (*ling_progress_fn)(void *, uint64_t, uint64_t);
typedef struct {
    uint32_t size, version;
    const char *source, *destination, *expected_sha256;
    uint64_t max_bytes;
    ling_progress_fn progress;
    void *opaque;
} ling_import_config;
typedef struct {
    uint32_t size, version;
    const char *source_path, *expected_sha256, *display_name, *bootrom_path, *guest_package_path;
    uint64_t max_bytes;
    ling_progress_fn progress;
    void *opaque;
} ling_library_import_config;
ling_status ling_library_import(ling_library *, const ling_library_import_config *, ling_record_info *, ling_error *);
/* Replace a stopped record's guest package (assets/guest.itpack and its pinned SHA-256), keeping
 * its base and state: the guest's loader installs the new package over the existing system at the
 * next boot. LING_BUSY while the record's device is open. path must be a regular ITPACK01 file. */
ling_status ling_library_set_guest_package(ling_library *, const char *record_id, const char *path, ling_record_info *,
                                       ling_error *);
/* Transactionally copy a stopped legacy base/state into a new record while
 * holding its writer lease. Preserves old data, including dirty/pin/overlay.
 * Library must be empty to avoid accidentally adopting legacy data twice. */
ling_status ling_library_adopt_legacy(ling_library *, const ling_library_import_config *, const char *legacy_state_path,
                                  ling_record_info *, ling_error *);
ling_status ling_import_archive(const ling_import_config *, ling_error *);
ling_status ling_import_directory(const ling_import_config *, ling_error *);
/* Additive phase observer; existing config/callback ABI remains unchanged.
 * phase is hashing, extracting, or verifying; done/total refer to that phase.
 * A nonzero return cancels before publication and removes staging. */
typedef int (*ling_import_phase_fn)(void *, const char *phase, uint64_t done, uint64_t total);
ling_status ling_import_archive_observed(const ling_import_config *, ling_import_phase_fn, void *, ling_error *);
ling_status ling_import_directory_observed(const ling_import_config *, ling_import_phase_fn, void *, ling_error *);
/* ling_library_import, reporting each phase ("extracting", "verifying", ...) with its bytes done and total. */
ling_status ling_library_import_observed(ling_library *, const ling_library_import_config *, ling_import_phase_fn, void *,
                                     ling_record_info *, ling_error *);
/* ling_library_import_observed for a preparer's output folder (device.lock.json with every file's digest, as
 * firmwarekit create writes it) on the library's own storage: the folder is moved in as the record's base, not
 * copied, and admitted against its lock's digests without being read again; the new record's state keeps them, so
 * its first start reads nothing either. The folder is consumed, or handed back where it was on failure. */
ling_status ling_library_adopt_prepared(ling_library *, const ling_library_import_config *, ling_import_phase_fn, void *,
                                    ling_record_info *, ling_error *);
/* Device transfer (Transfer.cpp): a stopped record as one ZIP64 file (deflate; lingtouch-device.json first, then
 * record.json, base/, assets/, carrier.json, state/), and such a file added as a new record with a fresh id and its
 * name made unique (" (2)"). Both stream in order, so the descriptor may be a pipe. The observer sees phase
 * "exporting", or "importing" then "finishing", with bytes done and total; a nonzero return cancels (LING_CANCELLED)
 * and removes what was written (a named export file, or the import's stage). LING_BUSY while the device runs. */
typedef struct {
    uint32_t size, version;
    const char *record_id;
    /* The file to write (made as path.partial, renamed when complete), or NULL to write to fd instead. */
    const char *path;
    int32_t fd;
    /* Who exported it, for the manifest ("Ling Touch 0.0.15 (Android)"). */
    const char *app;
} ling_export_config;
ling_status ling_library_export(ling_library *, const ling_export_config *, ling_import_phase_fn, void *, ling_error *);
typedef struct {
    uint32_t size, version;
    /* The file to read, or NULL to read fd (left open). */
    const char *path;
    int32_t fd;
} ling_transfer_import_config;
ling_status ling_library_import_device(ling_library *, const ling_transfer_import_config *, ling_import_phase_fn, void *,
                                   ling_record_info *, ling_error *);
/* Validate/freeze and atomically publish an already-written private sibling
 * stage without copying it. Stage must be an owned 0700 directory; descendants
 * must be owned regular single-link files/directories with no external writers.
 * Failure/cancellation before publication retains the stage for caller cleanup;
 * permissions may already be frozen. Publication consumes the stage path. A
 * subsequent parent-sync error can return failure with destination published.
 * Concurrent mutation of stage during the call is forbidden. */
typedef struct {
    uint32_t size, version;
    const char *stage, *destination;
} ling_finalize_import_config;
ling_status ling_finalize_import(const ling_finalize_import_config *, ling_error *);
ling_status ling_finalize_import_observed(const ling_finalize_import_config *, ling_import_phase_fn, void *, ling_error *);
ling_status ling_sha256_file(const char *path, char hex[65], ling_error *);
/* Device handle holds an exclusive flock lease until close. Base must be separate
 * from state. State is pinned to base lock checksum. Dirty state is never erased:
 * allow_dirty permits cold recovery with existing overlay, otherwise LING_DIRTY. */
typedef struct {
    uint32_t size, version;
    const char *base_path, *state_path;
    uint32_t allow_dirty;
} ling_device_config;
typedef struct {
    uint32_t size, version;
    char board[32], build[32], boot_strategy[32], base_sha256[65];
    uint32_t dirty;
} ling_device_info;
ling_status ling_device_open(const ling_device_config *, ling_device **, ling_error *);
/* Optional synchronous admission observer. Bytes count original asset digest
 * input, with monotonic done/total; (0,0) may report initial enumeration.
 * Nonzero callback return cancels between hash chunks/stages with LING_CANCELLED,
 * null output and released lease. Do not reenter device/library APIs from the
 * callback. A null observer preserves ordinary opening and every integrity,
 * mode/path/identity/dirty check; progress completion is not admission success. */
ling_status ling_device_open_observed(const ling_device_config *, ling_progress_fn, void *opaque,
                                  ling_device **, ling_error *);
ling_status ling_library_device_open_observed(ling_library *, const char *record_id, uint32_t allow_dirty,
                                          ling_progress_fn, void *opaque, ling_device **, ling_error *);
/* Engine-owned hardware facts. Call before boot; machine is selected by board
 * from engine discovery when boot.machine is null. Cap bits: 1 accel,2 guest
 * gyro MODEL,4 multi-touch,8 frame copy. Frontends feed host sensors only for
 * the bits a board sets. Host sensor presence is reported separately. */
typedef struct {
    uint32_t size, version;
    char machine[32], board[16];
    uint32_t width, height, scale, orientation, max_contacts;
    uint64_t capabilities;
} ling_board_info;
ling_status ling_engine_board(const char *engine_library, const char *board, ling_board_info *, ling_error *);
ling_status ling_device_describe(ling_device *, ling_device_info *, ling_error *);
void ling_device_close(ling_device *);
/* Engine facts select the machine; product never invents a machine name. ROM and
 * package remain caller supplied private assets. Shared domain assembles argv. */
typedef struct {
    uint32_t size, version;
    const char *machine, *bootrom_path, *guest_package_path;
    const char *serial_path;
    uint32_t audio_enabled;
    /* Headphones in the jack: set only where the board reports LING_BOARD_HEADPHONES. */
    uint32_t headphones;
    /* App-owned network policy. Off (zero) blocks guest egress. Direct permits
     * NAT; archive permits only the dated HTTP proxy. Proxy path is a private
     * Unix socket, not a shell command; given with Off too, the guest can be
     * switched on live once the app listens there. No frontend-supplied QEMU
     * arguments. */
    uint32_t network_mode; /* 0 off, 1 direct, 2 archive */
    uint32_t network_local;
    const char *network_socket;
} ling_boot_config;
/* ling_board_info.capabilities: the engine models this board's headphone jack. */
#define LING_BOARD_HEADPHONES (1ull << 4)
#define LING_BOARD_USB_KEYBOARD (1ull << 5)
ling_status ling_device_boot_argv(ling_device *, const ling_boot_config *, int *argc, const char *const **argv, ling_error *);
/* Owned argv remains valid until device close or next boot_argv call. */
typedef enum {
    LING_STOPPED = 0,
    LING_STARTING = 1,
    LING_RUNNING = 2,
    LING_PAUSED = 3,
    LING_STOPPING = 4,
    LING_FAILED = 5
} ling_state;
typedef struct {
    uint32_t size, version;
    uint32_t state, guest_shutdown_confirmed, storage_failed, dirty;
    int32_t engine_exit;
    uint64_t frames;
} ling_runtime_status;
typedef struct {
    uint32_t size, version;
    const char *engine_library;
    ling_device *device;
    ling_boot_config boot;
    /* A save state of the device's record (ling_state_info.id) to start from instead of booting, or NULL. Checked at
     * create (LING_INVALID with a sentence for the user when it doesn't match); ling_runtime_start then puts its storage in
     * place of the device's and loads it (ling_runtime_state_progress). boot.headphones is the state's own. */
    const char *load_state;
} ling_runtime_config;
/* One start per OS process; create negotiates engine ABI before any start.
 * Engine runs on owned background thread. A stopped runtime cannot restart:
 * launch a fresh service/worker process. device outlives runtime. */
ling_status ling_runtime_create(const ling_runtime_config *, ling_runtime **, ling_error *);
ling_status ling_runtime_start(ling_runtime *, ling_error *);
/* Explicit diagnostic opt-in before start; compiled OFF unless
 * LIGHTTOUCH_ENABLE_DEBUG_QMP is enabled. No caller argv/path/command accepted.
 * Socket is derived private state/work/qmp-PID.sock. Long socket paths require
 * a client directory-FD alias (backend fixed readonly snapshot client handles
 * this). Does not expose arbitrary monitor commands through this product ABI. */
ling_status ling_runtime_debug_qmp_enable(ling_runtime *, ling_error *);
ling_status ling_runtime_debug_qmp_path(ling_runtime *, char *path, uint32_t capacity, ling_error *);
/* Optional pre-start wire diagnosis behind the same debug build gate.
 * Enables only ipod_touch_multitouch_log; accepts no caller argv or command.
 * Guest virtual-time wire reads are distinct from host/model acknowledgments. */
ling_status ling_runtime_debug_touch_trace_enable(ling_runtime *, ling_error *);
ling_status ling_runtime_poll(ling_runtime *, ling_runtime_status *, ling_error *);
/* Display power is separate from black pixels. Shutdown phase: 0 idle,
 * 1 host queued,2 cancelling inputs,3 engine request,4 admitted,5 PMU confirmed.
 * route: 0 none,1 agent halt,2 engine board power-off gesture. A guest reply or
 * dark screen never alone means clean shutdown. Values are observer snapshots. */
typedef struct {
    uint32_t size, version;
    uint32_t engine_ready, display_sleeping;
    int32_t backlight_level;
    /* shutdown_phase: 0 idle, 1 requested, 2 cancel, 3 submit, 4 await halt,
     * 5 confirmed, 6 await agent refresh (inside the original grace period). */
    uint32_t agent_status, shutdown_phase, shutdown_route;
    int32_t shutdown_reply_status;
    uint32_t shutdown_reply_received;
} ling_runtime_diagnostics;
ling_status ling_runtime_diagnose(ling_runtime *, ling_runtime_diagnostics *, ling_error *);
/* Producer/pull observations, not guest receipt or audible playback evidence.
 * frame_timestamp_ns uses host CLOCK_MONOTONIC on Linux/Android, as does
 * frame_published_monotonic_ns. PCM timestamps below use a separate capture
 * generation-relative epoch and cannot be subtracted from these timestamps.
 * input_requests counts attempted batches, not delivered contacts. */
typedef struct {
    uint32_t size, version;
    uint64_t frame_count, frame_sequence, frame_timestamp_ns, frame_published_monotonic_ns;
    uint64_t pcm_captured_frames, pcm_pulled_frames, pcm_dropped_frames, input_requests;
    uint32_t pcm_queued_packets, reserved;
} ling_runtime_io_stats;
ling_status ling_runtime_io_statistics(ling_runtime *, ling_runtime_io_stats *, ling_error *);
/* Guest storage since the engine loaded: the NAND page reads, programs and erases
 * its flash controller issued, with the host ns spent serving each kind. Running
 * totals; difference two samples for rates. LING_UNSUPPORTED from older engines. */
typedef struct {
    uint32_t size, version;
    uint64_t read_ops, read_bytes, read_ns;
    uint64_t write_ops, write_bytes, write_ns;
    uint64_t erase_ops, erase_ns;
} ling_runtime_storage_stats;
ling_status ling_runtime_storage_statistics(ling_runtime *, ling_runtime_storage_stats *, ling_error *);

/* Optional engine recording; one active host-path capture per worker. Empty
 * path stops and flushes it. Status is 1 active, 0 idle, negative host errno. */
ling_status ling_runtime_profile(ling_runtime *, const char *path, ling_error *);
ling_status ling_runtime_profile_status(ling_runtime *, int32_t *status, ling_error *);
ling_status ling_runtime_pause(ling_runtime *, uint32_t paused, ling_error *);
/* Queue a live NAT/LAN policy on the engine loop: 0 off, 1 direct, 2 archive.
 * Requires an enabled proxy endpoint at boot; LING_AGAIN before engine readiness.
 * The frontend also updates its shared Proxy configuration. No guest tools or
 * Wi-Fi reconfiguration is needed. Callers serialize this with proxy changes. */
ling_status ling_runtime_network_policy(ling_runtime *, uint32_t mode, uint32_t local_network, ling_error *);
/* Stop requests semantic guest shutdown; poll confirmation. Timeout/kill leaves
 * dirty marker. destroy only after terminal state; returns LING_BUSY otherwise. */
ling_status ling_runtime_request_shutdown(ling_runtime *, ling_error *);
ling_status ling_runtime_destroy(ling_runtime *, ling_error *);
/* Latest frame wins. copy_frame copies under engine mutex to caller storage.
 * BGRA8888, top-left, y down, stride >= width*4. No borrowed pointer crosses ABI.
 * since_sequence in/out; LING_AGAIN when unchanged. Any caller thread, serialized. */
typedef struct {
    uint32_t size, version;
    uint32_t width, height, stride, format;
    uint64_t sequence, timestamp_ns, bytes;
} ling_frame_info;
ling_status ling_runtime_copy_frame(ling_runtime *, void *pixels, uint64_t capacity, uint64_t *since_sequence,
                                ling_frame_info *, ling_error *);
/* Bounded coherent query of published shared metadata; copies NO pixels.
 * LING_OK describes a frame newer than since_sequence; LING_AGAIN means no newer
 * coherent publication is available. since_sequence is never advanced.
 * Publication may lag the engine: required storage can change before copy_frame.
 * Callers must bound growth/retries and validate the actual successful copy.
 * This additive query preserves the existing layouts and copy_frame contract. */
ling_status ling_runtime_frame_metadata(ling_runtime *, uint64_t since_sequence, ling_frame_info *, ling_error *);
/* Wakeup for presenters that would otherwise poll frame_metadata. listener runs
 * on the runtime's publisher thread right after each publication, with the new
 * sequence; it must not block or call into the runtime. NULL clears it; once
 * this returns, no call to the previous listener is in flight. Clear it before
 * ling_runtime_destroy. Additive; existing layouts are unchanged. */
typedef void (*ling_frame_listener)(void *opaque, uint64_t sequence);
ling_status ling_runtime_set_frame_listener(ling_runtime *, ling_frame_listener, void *opaque, ling_error *);
/* Export a private bounded shared-frame FD. Caller owns fd and closes it.
 * mmap read-only; header followed by capacity bytes; generation seqlock must be
 * equal/even before and after copying. Producer never waits for consumer. */
typedef struct {
    uint32_t size, version;
    uint64_t generation;
    ling_frame_info frame;
    uint64_t capacity;
} ling_shared_frame;
ling_status ling_runtime_frame_fd(ling_runtime *, int *fd, uint64_t *mapping_bytes, ling_error *);
/* Screenshot only (no emulator snapshot): atomically write actual copied BGRA
 * pixels as a top-down BMP. Pure encoder works for either frontend; runtime
 * convenience copies under engine frame mutex and fails if no frame exists. */
ling_status ling_frame_write_bmp(const ling_frame_info *, const void *pixels, uint64_t capacity, const char *private_path,
                             ling_error *);
ling_status ling_runtime_write_screenshot(ling_runtime *, const char *private_path, ling_frame_info *, ling_error *);

/* Stable IDs, whole batch admission, normalized screen coords y down. One
 * CLOCK_MONOTONIC timestamp per batch. Phases 0 down,1 move,2 up,3 cancel. */
typedef struct {
    uint32_t size, version;
    uint32_t id, phase;
    double x, y;
} ling_contact;
typedef struct {
    uint32_t size, version;
    uint64_t timestamp_ns;
    uint32_t count, reserved;
    ling_contact contacts[LING_MAX_CONTACTS];
} ling_touch_batch;
ling_status ling_runtime_touch(ling_runtime *, const ling_touch_batch *, ling_error *);
/* Touch call returns queued admission only. Poll newest batch result: state
 * 0 unknown,1 queued,2 delivered,3 rejected. No guest receipt claim from queue. */
typedef struct {
    uint32_t size, version;
    uint64_t request_id;
    uint32_t state;
    int32_t engine_result;
} ling_input_status;
ling_status ling_runtime_input_status(ling_runtime *, ling_input_status *, ling_error *);
ling_status ling_runtime_cancel_input(ling_runtime *, ling_error *);
ling_status ling_runtime_button(ling_runtime *, uint32_t button, uint32_t down, ling_error *);
/* The host keyboard as a USB HID keyboard in the guest, on boards whose ling_board_info.capabilities has
 * LING_BOARD_USB_KEYBOARD (iPod touch 4G, iPhone 4, iPad); LING_UNSUPPORTED elsewhere and with older engines. While it is
 * plugged in iOS hides its on-screen keyboard, so plug it in (1) only while the host types and take it out (0) after.
 * ling_runtime_key sends one key by USB HID usage (page 7: 0x04 A, 0x28 Return, 0x2a Backspace, 0x4f..0x52 arrows,
 * 0xe1 left Shift), pressed or released; iOS reads usages as a US keyboard's. Events keep their order and are fed to
 * the guest at its pace; LING_AGAIN while no keyboard is plugged in or too many wait. */
ling_status ling_runtime_keyboard(ling_runtime *, uint32_t attached, ling_error *);
ling_status ling_runtime_key(ling_runtime *, uint32_t usage, uint32_t down, ling_error *);
/* Guest portrait axes: x right, y up, z toward viewer. Acceleration m/s^2,
 * angular velocity rad/s. Kind bits 1 acceleration,2 gyro. Samples are live,
 * timestamps CLOCK_MONOTONIC (Android adapter converts BOOTTIME using current
 * clock offset), max 200 Hz; discarded while paused/stale (>250ms), never persisted. */
typedef struct {
    uint32_t size, version;
    uint64_t timestamp_ns;
    uint32_t kinds, reserved;
    double acceleration[3], angular_velocity[3];
} ling_motion;
ling_status ling_runtime_motion(ling_runtime *, const ling_motion *, ling_error *);
/* Display mapping excludes letterboxes; rotation 0/90/180/270 clockwise. */
/* Sensor frame conversion and clock-domain conversion live in native domain.
 * source_timestamp_ns and source_now_ns use the same adapter clock; monotonic
 * now is sampled here, preserving age across Android suspend offsets. */
ling_status ling_map_motion(uint32_t rotation, uint64_t source_timestamp_ns, uint64_t source_now_ns, const ling_motion *raw,
                        ling_motion *portrait, ling_error *);
ling_status ling_map_contact(double px, double py, double left, double top, double width, double height, uint32_t rotation,
                         double *x, double *y);
/* Bounded PCM pull. Interleaved signed little-endian 16-bit; caller owns buffer.
 * frames counts sample frames (channels samples each). timestamp_ns is relative
 * to the active capture generation, not the frame/input host monotonic epoch.
 * LING_UNSUPPORTED until engine advertises PCM callback; never synthesizes audio. */
typedef struct {
    uint32_t size, version;
    uint32_t sample_rate, channels, frames, reserved;
    uint64_t timestamp_ns, dropped_frames;
} ling_pcm_info;
ling_status ling_runtime_pcm(ling_runtime *, int16_t *, uint32_t capacity_frames, ling_pcm_info *, ling_error *);
/* The host's microphone into the guest's capture port (iPhone 3GS, iPhone 4, iPod touch 4G, iPad). Interleaved
 * stereo S16 at LING_MIC_RATE, count frames; a mono source is duplicated by the caller, and the engine resamples to
 * the port's rate. LING_AGAIN when the guest is not running or its ring had no room for the whole block (the guest
 * is not recording: a dropped block, not an error). LING_UNSUPPORTED from engines before the microphone input, whose
 * guests hear silence. Any thread. */
#define LING_MIC_RATE 44100
typedef struct {
    uint32_t size, version;
    uint32_t sample_rate;      /* the capture port's rate; 0 before the guest starts recording */
    uint32_t queued_frames, capturing;
    uint64_t pushed_frames, dropped_frames;
} ling_mic_info;
ling_status ling_runtime_mic_write(ling_runtime *, const int16_t *frames, uint32_t count, ling_error *);
ling_status ling_runtime_mic_info(ling_runtime *, ling_mic_info *, ling_error *);
/* Drop what was pushed and not yet taken: a recorder that stops does this, so the next recording starts at the
 * microphone and not with the tail of the last one. */
ling_status ling_runtime_mic_flush(ling_runtime *, ling_error *);
/* The device's vibration motor (an iPhone's; the iPods and the iPad have none and never run it): on while the guest
 * runs it, and pulses, how many times it has started since the engine loaded, so a poller that missed a short buzz
 * between two reads still sees it. A paused guest leaves it as it was. LING_UNSUPPORTED from engines before the
 * motor. Any thread; two atomic reads. */
typedef struct {
    uint32_t size, version;
    uint32_t on, reserved;
    uint64_t pulses;
} ling_vibrator_info;
ling_status ling_runtime_vibrator(ling_runtime *, ling_vibrator_info *, ling_error *);
/* Holds (hold != 0) or releases the engine's periodic sync of the device's storage to the host disk, around an app
 * install: the sync made the guest's writes wait, and an install cut short is lost anyway. Holds nest; stopping the
 * device still syncs everything. Engines without the hook ignore it. Any thread. */
ling_status ling_runtime_hold_storage_sync(ling_runtime *, int hold, ling_error *);
/* The running modem (devices whose board ling_board_has_modem). LING_UNSUPPORTED without a modem or from engines without
 * its hooks.
 * reload_carrier: read the record's saved carrier settings again and write the properties that changed to the modem;
 * before the engine is ready it waits and applies them at the next ling_runtime_poll that finds it ready.
 * modem: a network-side event: "incoming-call" (value: the caller), "remote-answer" and "remote-hangup" (the other
 * end picks up the call the phone is making, or ends any call; value ignored) and "incoming-sms" (value
 * "<sender>|<text>"); the GPS position is ling_runtime_set_location's. Values are checked with the modem's rules first
 * (LING_INVALID). LING_AGAIN before the engine is ready. Queued: the modem's own refusal (no channel to ring on, not
 * registered) shows as "error" in a later status.
 * modem_status: the modem's state as a JSON object (carrier, mcc-mnc, registered, sim-present, signal-dbm,
 * call-state: idle|dialing|alerting|incoming|active|held, emergency-call, last-dialed, last-mo-sms "<number>|<text>",
 * mo-sms-count, gps, gps-fix, gps-session, attached, power-offs, and error: the refusal of the last write it
 * reflects). The engine refreshes it after each call, so poll it; "pending": true while a write since is not reflected yet (its error not
 * known). LING_AGAIN before the first refresh. */
ling_status ling_runtime_reload_carrier(ling_runtime *, ling_error *);
ling_status ling_runtime_modem(ling_runtime *, const char *action, const char *value, ling_error *);
ling_status ling_runtime_modem_status(ling_runtime *, char *json, uint32_t capacity, ling_error *);
/* The device's position: one app-wide setting (Settings > Location), not part of a device's carrier settings. A device
 * whose modem has a GPS receiver (the iPhone 3GS's and iPhone 5's) reports it to iOS; others keep it unused. */
typedef struct {
    uint32_t size, version;
    double latitude, longitude; /* degrees, WGS84 (-90..90, -180..180) */
    double altitude;            /* meters above the WGS84 ellipsoid, when has_altitude */
    double speed;               /* m/s, < 0 unknown */
    double course;              /* degrees clockwise from true north, < 0 unknown */
    double accuracy;            /* meters, horizontal; <= 0 unknown */
    uint32_t has_altitude, reserved;
} ling_location;
/* Apple Park, Cupertino, with nothing else known. */
void ling_location_defaults(ling_location *);
/* Where this runtime's device is, from now on; a runtime starts at ling_location_defaults. Allowed before start: the
 * receiver gets it once the engine is ready, at every change after, and again after a save state loads (a state
 * keeps the position it was saved with). LING_INVALID for a latitude or longitude out of range; the other fields are
 * brought within the receiver's ranges. Any board: one without a receiver keeps it and does nothing with it. */
ling_status ling_runtime_set_location(ling_runtime *, const ling_location *, ling_error *);
/* Whether iOS is asking the GPS receiver for fixes now (*active 1) or not (0): a host with a position source of its own
 * (a phone's GPS) runs it only while this is 1. LING_UNSUPPORTED for a device without a receiver; LING_AGAIN before the
 * engine reports. A paused guest keeps its session: the caller decides what pausing means for its source. Engines
 * without the hook report *active 1 while the device runs (LING_OK), so a source still works with them. Polls the engine:
 * the value is a call old. Any thread. */
ling_status ling_runtime_location_session(ling_runtime *, uint32_t *active, ling_error *);
/* Small typed guest operations use the existing agent, never a host/guest shell.
 * Requests are async, at most one pending; caller polls completion. Lost/timeout
 * mutations are not retried. Launch builtin IDs are limited to com.apple.*;
 * A preserved gyro probe API requires an explicitly authorized already-installed workload and
 * actual engine guest gyro capability. No probe binary is synthesized. */
typedef enum {
    LING_GUEST_PING = 0,
    LING_GUEST_FRONTMOST = 1,
    LING_GUEST_LAUNCH_BUILTIN = 2,
    LING_GUEST_TYPE_TEXT = 3,
    LING_GUEST_SYNC = 4,
    LING_GUEST_LAUNCH_GYRO_PROBE = 5,
    LING_GUEST_NETWORK_CERTIFICATE = 6,
    LING_GUEST_NETWORK_TRUST = 7,
    LING_GUEST_NETWORK_ROUTE = 8,
    /* argument: decimal offset, final 0/1, base64 bytes (at most 2048).
     * Only the fixed bundled network helper destinations are permitted. */
    LING_GUEST_NETWORK_TRUST_CHUNK = 9,
    LING_GUEST_NETWORK_ROUTE_CHUNK = 10,
    /* argument: an installed app's bundle ID (any app, not only com.apple.*): benchmark harnesses open games by ID
     * instead of tapping icons. */
    LING_GUEST_LAUNCH_APP = 11,
    /* No argument; output "locked=0|1 passcode=0|1": whether the lock screen is up (benchmarks unlock until 0). */
    LING_GUEST_LOCK_STATUS = 12,
    /* Media import (GuestMedia.hpp). The helpers' uploads, as the network chunks: "offset final base64" (at most
     * 2048 bytes) to /tmp/lingtouch-itmedia or -itphoto. */
    LING_GUEST_MEDIA_ITMEDIA_CHUNK = 13,
    LING_GUEST_MEDIA_ITPHOTO_CHUNK = 14,
    /* "" or a staging ID (a lowercase UUID): make /var/mobile/Media/LingTouch[/ID] mobile's. */
    LING_GUEST_MEDIA_OWNER = 15,
    /* "music ID" or "photo ID": run itmedia on LingTouch/ID/metadata.plist, or itphoto on LingTouch/ID/image.jpg.
     * The output ends in "imported\n" (or "already-imported\n") when the item is in the library; a long one keeps
     * its end. */
    LING_GUEST_MEDIA_IMPORT = 16,
    /* Argument: how many characters to delete (decimal, at most 1000; empty is one), before the cursor in the text
     * field that has focus in the app in front, as Backspace does. Guest tools older than serial 50 delete one
     * whatever the count. LING_GUEST_TYPE_TEXT's argument is the UTF-8 text to insert there (under 4096 bytes). Both need the
     * guest's typing hook (it_typein); the guest status is a negative errno: -13 locked, -19 no focused field, -35 the
     * app isn't ready, -3 no app in front, -78 the field takes no typed text, -60 the hook didn't answer. */
    LING_GUEST_BACKSPACE = 17
} ling_guest_operation;
typedef struct {
    uint32_t size, version;
    uint32_t operation, timeout_ms;
    const char *argument;
} ling_guest_request;
typedef struct {
    uint32_t size, version;
    uint64_t request_id;
    uint32_t state;
    int32_t guest_status;
    uint32_t bytes, reserved;
    char output[4096];
} ling_guest_result;
/* Guest result states: 0 unknown,1 queued,2 complete,3 rejected,4 cancelled,
 * 5 timed out (outcome unknown). output bytes UTF-8; caller owns buffer. */
ling_status ling_runtime_guest_status(ling_runtime *, uint32_t *status, ling_error *);
ling_status ling_runtime_guest_request(ling_runtime *, const ling_guest_request *, uint64_t *request_id, ling_error *);
ling_status ling_runtime_guest_poll(ling_runtime *, uint64_t request_id, ling_guest_result *, ling_error *);
ling_status ling_runtime_guest_cancel(ling_runtime *, uint64_t request_id, ling_error *);
/* Save states (States.cpp): a running device's whole machine (memory, every device, its GL state) and its storage at
 * that moment, kept with its record (records/<id>/states/<state id>/: state.json, thumbnail.png, state.zip), and
 * started from later instead of a cold boot. A state loads only into its own record, over the prepared base, guest
 * package and engine build it was saved with, on the same kind of host (a computer, or Android). Loading replaces the
 * device's storage with the saved one: what the guest wrote since is gone. Deleting the record deletes its states. */
typedef struct {
    uint32_t size, version;
    char id[40], name[128], app[64]; /* app: who saved it ("Ling Touch 0.0.16 (Android)") */
    int64_t created_ms;              /* Unix time */
    uint64_t bytes;                  /* on disk */
    uint32_t thumbnail_width, thumbnail_height;
    char thumbnail_path[1024]; /* the screen when it was saved (PNG), "" without one */
} ling_state_info;
/* The record's states, newest first: up to capacity of them into out, and how many there are into count. */
ling_status ling_library_states(ling_library *, const char *record_id, ling_state_info *out, uint32_t capacity, uint32_t *count,
                            ling_error *);
/* Rename a state (1..127 bytes of UTF-8), or delete it. Allowed while the device runs. */
ling_status ling_library_rename_state(ling_library *, const char *record_id, const char *state_id, const char *name,
                                  ling_error *);
ling_status ling_library_delete_state(ling_library *, const char *record_id, const char *state_id, ling_error *);
typedef struct {
    uint32_t size, version;
    const char *name; /* NULL or "": the date and time */
    const char *app;  /* who saves it, for the state's manifest */
} ling_state_save_config;
/* Save the running guest as a new state of its record. The guest stops while its memory and storage are written, then
 * runs on (a paused guest stays paused). The observer sees phase "saving" with bytes done and an estimated total; a
 * nonzero return cancels. Blocking: call it off the UI thread. LING_AGAIN before the engine is ready. */
ling_status ling_runtime_save_state(ling_runtime *, const ling_state_save_config *, ling_import_phase_fn, void *, ling_state_info *,
                                ling_error *);
/* Whether a state of this runtime's record would load in a fresh process (ling_runtime_config.load_state): LING_INVALID
 * with the reason for the user otherwise. A frontend asks before ending a running device to load one. */
ling_status ling_runtime_check_state(ling_runtime *, const char *state_id, ling_error *);
/* End the engine at once, without shutting the guest down (the device stays marked unclean), to load a state over it:
 * then destroy the runtime as after any stop. */
ling_status ling_runtime_discard(ling_runtime *, ling_error *);
/* Loading a state (ling_runtime_config.load_state): active while it restores the storage (phase "restoring") and then
 * the machine ("loading"), with bytes done and total; 0 once the guest runs, or the load failed (ling_runtime_poll
 * reports the reason). */
typedef struct {
    uint32_t size, version;
    uint32_t active, reserved;
    char phase[32];
    uint64_t done, total;
} ling_state_progress;
ling_status ling_runtime_state_progress(ling_runtime *, ling_state_progress *, ling_error *);
uint32_t ling_abi_version(void);
#ifdef __cplusplus
}
#endif
#endif
