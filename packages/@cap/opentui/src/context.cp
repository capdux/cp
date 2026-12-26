// Origin: /data/dev/capcode/_ref/opentui (56d3791, anomalyco/opentui, MIT)
// @cap/opentui — Safe Strict-RAII Context, Session, Buffer, Terminal & Unicode wrappers
// Pure Safe Strict-RAII wrapper module.

import * as sys from "./_sys.cp";
import * as bridge from "./_bridge.cp";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const ABI_VERSION: u32 = sys.OT_CONTEXT_ABI_VERSION;
pub const WIDTH_METHOD_WCWIDTH: u32 = sys.OT_WIDTH_METHOD_WCWIDTH;
pub const WIDTH_METHOD_UNICODE: u32 = sys.OT_WIDTH_METHOD_UNICODE;
pub const WIDTH_METHOD_NO_ZWJ: u32 = sys.OT_WIDTH_METHOD_NO_ZWJ;
pub const WIDTH_METHOD_UNICODE_WIDE: u32 = sys.OT_WIDTH_METHOD_UNICODE_WIDE;
pub const SESSION_BUFFER_CURRENT: u32 = sys.OT_SESSION_BUFFER_CURRENT;
pub const SESSION_BUFFER_NEXT: u32 = sys.OT_SESSION_BUFFER_NEXT;
pub const RENDER_PRESENTED: u32 = sys.OT_RENDER_PRESENTED;
pub const RENDER_PENDING: u32 = sys.OT_RENDER_PENDING;
pub const RENDER_SKIPPED: u32 = sys.OT_RENDER_SKIPPED;
pub const RENDER_FAILED: u32 = sys.OT_RENDER_FAILED;

pub const COLOR_RGB: u32 = sys.OT_COLOR_RGB;
pub const COLOR_INDEXED: u32 = sys.OT_COLOR_INDEXED;
pub const COLOR_DEFAULT: u32 = sys.OT_COLOR_DEFAULT;

pub const ATTR_BOLD: u32 = sys.OT_ATTR_BOLD;
pub const ATTR_DIM: u32 = sys.OT_ATTR_DIM;
pub const ATTR_ITALIC: u32 = sys.OT_ATTR_ITALIC;
pub const ATTR_UNDERLINE: u32 = sys.OT_ATTR_UNDERLINE;
pub const ATTR_BLINK: u32 = sys.OT_ATTR_BLINK;
pub const ATTR_INVERSE: u32 = sys.OT_ATTR_INVERSE;
pub const ATTR_HIDDEN: u32 = sys.OT_ATTR_HIDDEN;
pub const ATTR_STRIKETHROUGH: u32 = sys.OT_ATTR_STRIKETHROUGH;

pub type OtHandle = sys.ot_handle;
pub type OtDiagnostic = sys.ot_diagnostic;
pub type OtUnicodeChar = sys.ot_unicode_char;
pub type OtOutputTicket = sys.ot_output_ticket;
pub type OtSessionRendererState = sys.ot_session_renderer_state;
pub type OtSessionCapabilities = sys.ot_session_capabilities;
pub type OtSessionPumpResult = sys.ot_session_pump_result;
pub type OtInputEvent = sys.ot_input_event;
pub type OtInputDrain = sys.ot_input_drain;
pub type OtSplitControl = sys.ot_split_control;
pub type OtSplitSnapshot = sys.ot_split_snapshot;

/// RAII-owned byte buffer returned by OpenTUI string/text queries (auto-freed via `~init()`).
pub struct OtBytes {
    pub inner: OwnedBytes;

    pub fn asSlice(): []const u8 {
        return _.inner.asSlice();
    }

    pub fn length(): usize {
        return _.inner.length();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.inner.deinit();
    }
}

/// RAII-owned typed list returned by OpenTUI array queries (auto-freed via `~init()`).
pub struct OtList<T> {
    pub inner: ManagedVec<T>;

    pub fn asSlice(): []const T {
        return _.inner.asSlice();
    }

    pub fn length(): usize {
        return _.inner.length();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn get(idx: usize): T? {
        return _.inner.get(idx);
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.inner.deinit();
    }
}

pub err OtError {
    InvalidArgument,
    UnsupportedVersion,
    OutOfMemory,
    WrongThread,
    InternalError,
    ContextBusy,
    WrongContext,
    WrongKind,
    StaleHandle,
    WrongSession,
    OutputBackpressure,
    SessionClosed,
    OutputBusy,
    StaleOutput,
    OutputFailed,
    ObjectLimit,
    RendererAttached,
    RendererNotAttached,
    InvalidPhase,
    ControlPacketLimit,
    LeaseLimit,
    LeaseBytesLimit,
    StaleLease,
    UnsupportedResource,
    StaleFrame,
    LayoutLimit,
    FrameBusy,
    FrameRequestLimit,
    ImageError,
    VideoFailed,
    AudioError,
    UnknownStatus,
    NotAlive,
}

pub fn checkStatus(code: i32): void ! OtError {
    if (code == sys.OT_OK) return;
    if (code == sys.OT_INVALID_ARGUMENT) return OtError.InvalidArgument;
    if (code == sys.OT_UNSUPPORTED_VERSION) return OtError.UnsupportedVersion;
    if (code == sys.OT_OUT_OF_MEMORY) return OtError.OutOfMemory;
    if (code == sys.OT_WRONG_THREAD) return OtError.WrongThread;
    if (code == sys.OT_INTERNAL_ERROR) return OtError.InternalError;
    if (code == sys.OT_CONTEXT_BUSY) return OtError.ContextBusy;
    if (code == sys.OT_WRONG_CONTEXT) return OtError.WrongContext;
    if (code == sys.OT_WRONG_KIND) return OtError.WrongKind;
    if (code == sys.OT_STALE_HANDLE) return OtError.StaleHandle;
    if (code == sys.OT_WRONG_SESSION) return OtError.WrongSession;
    if (code == sys.OT_OUTPUT_BACKPRESSURE) return OtError.OutputBackpressure;
    if (code == sys.OT_SESSION_CLOSED) return OtError.SessionClosed;
    if (code == sys.OT_OUTPUT_BUSY) return OtError.OutputBusy;
    if (code == sys.OT_STALE_OUTPUT) return OtError.StaleOutput;
    if (code == sys.OT_OUTPUT_FAILED) return OtError.OutputFailed;
    if (code == sys.OT_OBJECT_LIMIT) return OtError.ObjectLimit;
    if (code == sys.OT_RENDERER_ATTACHED) return OtError.RendererAttached;
    if (code == sys.OT_RENDERER_NOT_ATTACHED) return OtError.RendererNotAttached;
    if (code == sys.OT_INVALID_PHASE) return OtError.InvalidPhase;
    if (code == sys.OT_CONTROL_PACKET_LIMIT) return OtError.ControlPacketLimit;
    if (code == sys.OT_LEASE_LIMIT) return OtError.LeaseLimit;
    if (code == sys.OT_LEASE_BYTES_LIMIT) return OtError.LeaseBytesLimit;
    if (code == sys.OT_STALE_LEASE) return OtError.StaleLease;
    if (code == sys.OT_UNSUPPORTED_RESOURCE) return OtError.UnsupportedResource;
    if (code == sys.OT_STALE_FRAME) return OtError.StaleFrame;
    if (code == sys.OT_LAYOUT_LIMIT) return OtError.LayoutLimit;
    if (code == sys.OT_FRAME_BUSY) return OtError.FrameBusy;
    if (code == sys.OT_FRAME_REQUEST_LIMIT) return OtError.FrameRequestLimit;
    if (code <= sys.OT_IMAGE_UNSUPPORTED_FORMAT && code >= sys.OT_IMAGE_BUSY) return OtError.ImageError;
    if (code == sys.OT_VIDEO_FAILED) return OtError.VideoFailed;
    if (code == sys.OT_AUDIO_DECODE_FAILED || code == sys.OT_AUDIO_DEVICE_FAILED) return OtError.AudioError;
    return OtError.UnknownStatus;
}

/// Packed OpenTUI RGBA color word helper (matches C ABI uint16_t[4] color intent).
pub struct OtColor {
    pub words: [4]u16 = .{ 0, 0, 0, 255 };

    pub static fn rgb(r: u8, g: u8, b: u8, a: u8): OtColor {
        return OtColor{ words: .{ r as u16, g as u16, b as u16, a as u16 } };
    }

    pub static fn indexed(slot: u8, r: u8, g: u8, b: u8, a: u8): OtColor {
        const w0: u16 = (r as u16) | ((slot as u16) << 8);
        const w1: u16 = (g as u16) | ((sys.OT_COLOR_INDEXED as u16) << 8);
        return OtColor{ words: .{ w0, w1, b as u16, a as u16 } };
    }

    pub static fn defaultColor(r: u8, g: u8, b: u8, a: u8): OtColor {
        const w1: u16 = (g as u16) | ((sys.OT_COLOR_DEFAULT as u16) << 8);
        return OtColor{ words: .{ r as u16, w1, b as u16, a as u16 } };
    }

    pub static fn white(): OtColor {
        return OtColor.rgb(255, 255, 255, 255);
    }

    pub static fn black(): OtColor {
        return OtColor.rgb(0, 0, 0, 255);
    }

    pub static fn transparent(): OtColor {
        return OtColor.rgb(0, 0, 0, 0);
    }

    pub fn toWords(): [4]u16 {
        return _.words;
    }
}

pub struct OtBuildOptions {
    pub gpa_safe_stats: bool = false;
    pub gpa_memory_limit_tracking: bool = false;
}

pub struct OtAllocatorStats {
    pub total_requested_bytes: u64 = 0;
    pub active_allocations: u64 = 0;
    pub small_allocations: u64 = 0;
    pub large_allocations: u64 = 0;
    pub requested_bytes_valid: bool = false;
}

/// Returns the native OpenTUI C ABI version (`OT_CONTEXT_ABI_VERSION`, currently 2).
pub fn otAbiVersion(): u32 {
    return bridge.contextAbiVersion();
}

/// Returns standalone native arena allocated bytes from `runtime-abi.zig`.
pub fn otArenaAllocatedBytes(): u64 {
    return bridge.getArenaAllocatedBytes();
}

/// Returns native build options from `runtime-abi.zig`.
pub fn otBuildOptions(): OtBuildOptions {
    const raw = bridge.getBuildOptions();
    return OtBuildOptions{
        gpa_safe_stats: raw.gpa_safe_stats,
        gpa_memory_limit_tracking: raw.gpa_memory_limit_tracking,
    };
}

/// Returns process-level native allocator statistics from `runtime-abi.zig`.
pub fn otAllocatorStats(): OtAllocatorStats {
    const raw = bridge.getAllocatorStats();
    return OtAllocatorStats{
        total_requested_bytes: raw.total_requested_bytes,
        active_allocations: raw.active_allocations,
        small_allocations: raw.small_allocations,
        large_allocations: raw.large_allocations,
        requested_bytes_valid: raw.requested_bytes_valid,
    };
}

/// Registers or clears (`0`) the native logger callback.
pub fn otSetLogCallback(callback_addr: usize) {
    bridge.setLogCallback(callback_addr);
}

/// Safe RAII owner of an `ot_context*`. Automatically destroyed on scope exit via `~init()`.
pub struct OtContext {
    pub raw: usize = 0;
    pub alive: bool = false;

    pub static fn create(object_capacity: u32, render_cells_max: u32): OtContext ! OtError {
        let opts: sys.ot_context_options = .{
            struct_size: @sizeOf(sys.ot_context_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            flags: 0,
            object_capacity: object_capacity,
            render_cells_max: render_cells_max,
        };
        let ptr: usize = 0;
        checkStatus(bridge.contextCreate(opts, &ptr))?;
        return OtContext{ raw: ptr, alive: ptr != 0 };
    }

    pub static fn createDefault(): OtContext ! OtError {
        return OtContext.create(256, 262144);
    }

    pub fn rawHandle(): usize {
        return _.raw;
    }

    pub fn isAlive(): bool {
        return _.alive && _.raw != 0;
    }

    pub fn lastError(): i32 ! OtError {
        if (!_.isAlive()) return OtError.NotAlive;
        let err_rec: sys.ot_context_error = .{
            struct_size: @sizeOf(sys.ot_context_error) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            status: sys.OT_OK,
            reserved: 0,
        };
        checkStatus(bridge.contextGetLastError(_.raw, &err_rec))?;
        return err_rec.status;
    }

    pub fn groupSet(*_, names: []const u8, name_end_bytes: []const u32): u32 ! OtError {
        if (!_.isAlive()) return OtError.NotAlive;
        let out_id: u32 = 0;
        checkStatus(bridge.contextGroupSet(_.raw, names, name_end_bytes, &out_id))?;
        return out_id;
    }

    pub fn setSelectionColors(*_, bg: ([4]u16)?, fg: ([4]u16)?): void ! OtError {
        if (!_.isAlive()) return OtError.NotAlive;
        checkStatus(bridge.contextSetSelectionColors(_.raw, bg, fg))?;
    }

    pub fn getLinkUrl(alloc: std.mem.Allocator, link_id: u32): OtBytes ! OtError {
        if (!_.isAlive()) return OtError.NotAlive;
        let count: u32 = 0;
        let empty: [0]u8 = undefined;
        checkStatus(bridge.contextGetLinkUrl(_.raw, link_id, empty[0..], &count))?;
        let out = OwnedBytes.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let written: u32 = 0;
            checkStatus(bridge.contextGetLinkUrl(_.raw, link_id, out.buf[0..count as usize], &written))?;
            out.len = written as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn drainDiagnostics(*_, alloc: std.mem.Allocator, max_records: u32): OtList<OtDiagnostic> ! OtError {
        if (!_.isAlive()) return OtError.NotAlive;
        let out = ManagedVec<OtDiagnostic>.init(alloc);
        if (max_records > 0) {
            out.reserve(max_records as usize) catch return OtError.OutOfMemory;
            let drain: sys.ot_diagnostic_drain = .{
                struct_size: @sizeOf(sys.ot_diagnostic_drain) as u32,
                abi_version: sys.OT_CONTEXT_ABI_VERSION,
            };
            checkStatus(bridge.contextDrainDiagnostics(_.raw, out.buf[0..max_records as usize], &drain))?;
            out.len = drain.count as usize;
            out.items = out.buf[0..out.len];
        }
        return OtList<OtDiagnostic>{ inner: move out };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.raw != 0) {
            * = bridge.contextDestroy(_.raw);
            _.raw = 0;
            _.alive = false;
        }
    }
}

/// Process-wide terminal utilities.
pub static struct OtTerminal {
    fn flushInput(): void ! OtError {
        checkStatus(bridge.terminalFlushInput())?;
    }
}

/// Safe RAII wrapper over a Context-owned Unicode grapheme sequence (`ot_unicode_*`).
pub struct OtUnicode {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub alive: bool = false;

    pub static fn create(context: OtContext, text: []const u8, width_method: u32): OtUnicode ! OtError {
        if (!context.isAlive()) return OtError.NotAlive;
        let h: OtHandle = .{};
        checkStatus(bridge.unicodeCreate(context.raw, text, width_method, &h))?;
        return OtUnicode{ context_raw: context.raw, handle: h, alive: true };
    }

    pub fn count(): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let n: u32 = 0;
        let empty: [0]OtUnicodeChar = undefined;
        checkStatus(bridge.unicodeGet(_.context_raw, _.handle, empty[0..], &n))?;
        return n;
    }

    pub fn chars(alloc: std.mem.Allocator): OtList<OtUnicodeChar> ! OtError {
        if (!_.alive) return OtError.NotAlive;
        const n = _.count()?;
        let out = ManagedVec<OtUnicodeChar>.init(alloc);
        if (n > 0) {
            out.reserve(n as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.unicodeGet(_.context_raw, _.handle, out.buf[0..n as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtList<OtUnicodeChar>{ inner: move out };
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.unicodeDestroy(_.context_raw, _.handle);
            _.alive = false;
        }
    }
}

/// Safe RAII buffer storage lease. Releases automatically via `~init()` so Context destruction never blocks.
pub struct OtBufferLease {
    pub context_raw: usize = 0;
    pub lease: OtHandle = .{};
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub generation: u64 = 0;
    pub char_ptr: u64 = 0;
    pub fg_ptr: u64 = 0;
    pub bg_ptr: u64 = 0;
    pub attributes_ptr: u64 = 0;
    pub alive: bool = false;

    pub fn validate(): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.bufferLeaseValidate(_.context_raw, _.lease))?;
    }

    pub fn resolveChars(alloc: std.mem.Allocator, add_line_breaks: bool): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        const lb: u32 = if (add_line_breaks) 1 else 0;
        let needed: u32 = 0;
        checkStatus(bridge.bufferLeaseGetRealCharSize(_.context_raw, _.lease, lb, &needed))?;
        let out = OwnedBytes.init(alloc);
        if (needed > 0) {
            out.reserve(needed as usize) catch return OtError.OutOfMemory;
            let written: u32 = 0;
            checkStatus(bridge.bufferLeaseWriteResolvedChars(_.context_raw, _.lease, out.buf[0..needed as usize], lb, &written))?;
            out.len = written as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.bufferLeaseRelease(_.context_raw, _.lease);
            _.alive = false;
        }
    }
}

/// Safe RAII wrapper over a Context-owned offscreen framebuffer (`ot_buffer_*`).
pub struct OtBuffer {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub alive: bool = false;

    pub static fn create(
        context: OtContext,
        width: u32,
        height: u32,
        width_method: u32,
        respect_alpha: bool
    ): OtBuffer ! OtError {
        if (!context.isAlive()) return OtError.NotAlive;
        let opts: sys.ot_buffer_options = .{
            struct_size: @sizeOf(sys.ot_buffer_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            width: width,
            height: height,
            width_method: width_method,
            flags: if (respect_alpha) sys.OT_BUFFER_RESPECT_ALPHA else 0,
        };
        let h: OtHandle = .{};
        checkStatus(bridge.bufferCreate(context.raw, opts, &h))?;
        return OtBuffer{ context_raw: context.raw, handle: h, alive: true };
    }

    pub fn resize(*_, width: u32, height: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.bufferResize(_.context_raw, _.handle, width, height))?;
    }

    pub fn clear(*_, bg: [4]u16): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let rec: sys.ot_buffer_draw_clear = .{
            header: .{
                struct_size: @sizeOf(sys.ot_buffer_draw_clear) as u32,
                abi_version: sys.OT_CONTEXT_ABI_VERSION,
                operation: sys.OT_BUFFER_DRAW_CLEAR,
                flags: 0,
            },
            background: bg,
        };
        checkStatus(bridge.bufferDrawClear(_.context_raw, _.handle, rec))?;
    }

    pub fn fill(*_, x: i32, y: i32, width: u32, height: u32, bg: [4]u16): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let rec: sys.ot_buffer_draw_fill = .{
            header: .{
                struct_size: @sizeOf(sys.ot_buffer_draw_fill) as u32,
                abi_version: sys.OT_CONTEXT_ABI_VERSION,
                operation: sys.OT_BUFFER_DRAW_FILL,
                flags: 0,
            },
            x: x,
            y: y,
            width: width,
            height: height,
            background: bg,
        };
        checkStatus(bridge.bufferDrawFill(_.context_raw, _.handle, rec))?;
    }

    pub fn drawText(
        *_,
        x: i32,
        y: i32,
        text: []const u8,
        fg: [4]u16,
        bg: ([4]u16)?,
        attributes: u32,
        max_width: u32
    ): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let flags: u32 = 0;
        let bg_words: [4]u16 = [0; 4];
        if (b := bg) {
            flags = sys.OT_BUFFER_DRAW_HAS_BACKGROUND;
            bg_words = b;
        }
        let rec: sys.ot_buffer_draw_text_record = .{
            header: .{
                struct_size: @sizeOf(sys.ot_buffer_draw_text_record) as u32,
                abi_version: sys.OT_CONTEXT_ABI_VERSION,
                operation: sys.OT_BUFFER_DRAW_TEXT,
                flags: flags,
            },
            x: x,
            y: y,
            attributes: attributes,
            foreground: fg,
            background: bg_words,
            max_width: max_width,
        };
        checkStatus(bridge.bufferDrawText(_.context_raw, _.handle, rec, text))?;
    }

    pub fn drawCell(*_, x: i32, y: i32, ch: u32, fg: [4]u16, bg: [4]u16, attributes: u32, blend: bool): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let rec: sys.ot_buffer_draw_cell = .{
            header: .{
                struct_size: @sizeOf(sys.ot_buffer_draw_cell) as u32,
                abi_version: sys.OT_CONTEXT_ABI_VERSION,
                operation: if (blend) sys.OT_BUFFER_DRAW_CELL_BLEND else sys.OT_BUFFER_DRAW_CELL,
                flags: 0,
            },
            x: x,
            y: y,
            character: ch,
            attributes: attributes,
            foreground: fg,
            background: bg,
        };
        checkStatus(bridge.bufferDrawCell(_.context_raw, _.handle, rec))?;
    }

    pub fn drawUnicode(
        *_,
        unicode: OtUnicode,
        index: u32,
        x: i32,
        y: i32,
        fg: [4]u16,
        bg: [4]u16,
        attributes: u32
    ): void ! OtError {
        if (!_.alive || !unicode.alive) return OtError.NotAlive;
        checkStatus(bridge.bufferDrawUnicode(_.context_raw, _.handle, unicode.handle, index, x, y, fg, bg, attributes))?;
    }

    pub fn drawTextView(*_, view_handle: OtHandle, x: i32, y: i32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.bufferDrawTextView(_.context_raw, _.handle, view_handle, x, y))?;
    }

    pub fn drawEditorView(*_, view_handle: OtHandle, x: i32, y: i32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.bufferDrawEditorView(_.context_raw, _.handle, view_handle, x, y))?;
    }

    pub fn drawSceneBody(*_, node_handle: OtHandle, x: i32, y: i32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.bufferDrawSceneBody(_.context_raw, _.handle, node_handle, x, y))?;
    }

    pub fn pushScissor(*_, x: i32, y: i32, width: u32, height: u32): f32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out_op: f32 = 1.0;
        checkStatus(bridge.bufferStack(_.context_raw, _.handle, sys.OT_BUFFER_STACK_PUSH_SCISSOR, x, y, width, height, null, &out_op))?;
        return out_op;
    }

    pub fn popScissor(*_): f32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out_op: f32 = 1.0;
        checkStatus(bridge.bufferStack(_.context_raw, _.handle, sys.OT_BUFFER_STACK_POP_SCISSOR, 0, 0, 0, 0, null, &out_op))?;
        return out_op;
    }

    pub fn pushOpacity(*_, opacity: f32): f32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out_op: f32 = 1.0;
        checkStatus(bridge.bufferStack(_.context_raw, _.handle, sys.OT_BUFFER_STACK_PUSH_OPACITY, 0, 0, 0, 0, opacity, &out_op))?;
        return out_op;
    }

    pub fn popOpacity(*_): f32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out_op: f32 = 1.0;
        checkStatus(bridge.bufferStack(_.context_raw, _.handle, sys.OT_BUFFER_STACK_POP_OPACITY, 0, 0, 0, 0, null, &out_op))?;
        return out_op;
    }

    pub fn acquireLease(): OtBufferLease ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let snap: sys.ot_buffer_lease_snapshot = .{
            struct_size: @sizeOf(sys.ot_buffer_lease_snapshot) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.bufferAcquireLease(_.context_raw, _.handle, &snap))?;
        return OtBufferLease{
            context_raw: _.context_raw,
            lease: snap.lease,
            width: snap.width,
            height: snap.height,
            generation: snap.generation,
            char_ptr: snap.char_ptr,
            fg_ptr: snap.fg_ptr,
            bg_ptr: snap.bg_ptr,
            attributes_ptr: snap.attributes_ptr,
            alive: true,
        };
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.bufferDestroy(_.context_raw, _.handle);
            _.alive = false;
        }
    }
}

/// Safe RAII wrapper over a Context-owned terminal session (`ot_session_*`).
pub struct OtSession {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub alive: bool = false;

    pub static fn create(
        context: OtContext,
        chunk_size: u32,
        span_capacity: u32,
        max_bytes: u64,
        control_capacity: u32
    ): OtSession ! OtError {
        if (!context.isAlive()) return OtError.NotAlive;
        let opts: sys.ot_session_options = .{
            struct_size: @sizeOf(sys.ot_session_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            chunk_size: chunk_size,
            span_capacity: span_capacity,
            max_bytes: max_bytes,
            control_capacity: control_capacity,
            reserved: 0,
        };
        let h: OtHandle = .{};
        checkStatus(bridge.sessionCreate(context.raw, opts, &h))?;
        return OtSession{ context_raw: context.raw, handle: h, alive: true };
    }

    pub fn attachRenderer(*_, width: u32, height: u32, remote: bool): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let opts: sys.ot_session_renderer_options = .{
            struct_size: @sizeOf(sys.ot_session_renderer_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            width: width,
            height: height,
            remote: if (remote) 1 else 0,
            reserved: 0,
        };
        checkStatus(bridge.sessionAttachRenderer(_.context_raw, _.handle, opts))?;
    }

    pub fn resizeRenderer(*_, width: u32, height: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionResizeRenderer(_.context_raw, _.handle, width, height))?;
    }

    pub fn render(*_, force: bool): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let result: u32 = 0;
        checkStatus(bridge.sessionRender(_.context_raw, _.handle, if (force) 1 else 0, &result))?;
        return result;
    }

    pub fn setScreen(*_, alternate: bool, width: u32, height: u32, trailing_output: []const u8): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionSetScreen(_.context_raw, _.handle, if (alternate) 1 else 0, width, height, trailing_output))?;
    }

    pub fn setupTerminal(*_, flags: u32, kitty_keyboard_flags: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let opts: sys.ot_session_terminal_options = .{
            struct_size: @sizeOf(sys.ot_session_terminal_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            flags: flags,
            kitty_keyboard_flags: kitty_keyboard_flags,
        };
        checkStatus(bridge.sessionSetupTerminal(_.context_raw, _.handle, opts))?;
    }

    pub fn suspendTerminal(*_): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionSuspend(_.context_raw, _.handle))?;
    }

    pub fn resumeTerminal(*_): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionResume(_.context_raw, _.handle))?;
    }

    pub fn terminalState(): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let phase: u32 = 0;
        checkStatus(bridge.sessionGetTerminalState(_.context_raw, _.handle, &phase))?;
        return phase;
    }

    pub fn state(): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let st: u32 = 0;
        checkStatus(bridge.sessionGetState(_.context_raw, _.handle, &st))?;
        return st;
    }

    pub fn rendererState(): OtSessionRendererState ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtSessionRendererState = .{
            struct_size: @sizeOf(OtSessionRendererState) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sessionGetRendererState(_.context_raw, _.handle, &out))?;
        return out;
    }

    pub fn capabilities(): OtSessionCapabilities ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtSessionCapabilities = .{
            struct_size: @sizeOf(OtSessionCapabilities) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sessionGetCapabilities(_.context_raw, _.handle, &out))?;
        return out;
    }

    pub fn writeLimit(): u64 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let limit: u64 = 0;
        checkStatus(bridge.sessionGetWriteLimit(_.context_raw, _.handle, &limit))?;
        return limit;
    }

    pub fn write(*_, bytes: []const u8): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionWrite(_.context_raw, _.handle, bytes))?;
    }

    pub fn readOutput(*_, buf: []u8): OtOutputTicket ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let ticket: OtOutputTicket = .{};
        checkStatus(bridge.sessionReadOutput(_.context_raw, _.handle, buf, &ticket))?;
        return ticket;
    }

    pub fn completeOutput(*_, ticket: OtOutputTicket, success: bool): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionCompleteOutput(_.context_raw, _.handle, ticket, if (success) 1 else 0))?;
    }

    pub fn drainStdout(*_, max_bytes: u32): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let written: u32 = 0;
        checkStatus(bridge.sessionDrainStdout(_.context_raw, _.handle, max_bytes, &written))?;
        return written;
    }

    pub fn pump(*_, now_ns: u64, work_budget: u32): OtSessionPumpResult ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtSessionPumpResult = .{
            struct_size: @sizeOf(OtSessionPumpResult) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sessionPump(_.context_raw, _.handle, now_ns, work_budget, &out))?;
        return out;
    }

    pub fn inputExpect(*_, flags: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionInputExpect(_.context_raw, _.handle, flags))?;
    }

    pub fn inputReset(*_, flags: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionInputReset(_.context_raw, _.handle, flags))?;
    }

    pub fn inputFeed(
        *_,
        bytes: []const u8,
        now_ns: u64,
        records: []OtInputEvent,
        payload: []u8
    ): OtInputDrain ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let drain: OtInputDrain = .{
            struct_size: @sizeOf(OtInputDrain) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sessionInputFeed(_.context_raw, _.handle, bytes, now_ns, records, payload, &drain))?;
        return drain;
    }

    pub fn drawBuffer(*_, source: OtBuffer, x: i32, y: i32): void ! OtError {
        if (!_.alive || !source.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionDrawBuffer(_.context_raw, _.handle, source.handle, x, y))?;
    }

    pub fn getLinkId(x: i32, y: i32): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let id: u32 = 0;
        checkStatus(bridge.sessionGetLinkId(_.context_raw, _.handle, x, y, &id))?;
        return id;
    }

    pub fn acquireBufferLease(which: u32): OtBufferLease ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let snap: sys.ot_buffer_lease_snapshot = .{
            struct_size: @sizeOf(sys.ot_buffer_lease_snapshot) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sessionAcquireBufferLease(_.context_raw, _.handle, which, &snap))?;
        return OtBufferLease{
            context_raw: _.context_raw,
            lease: snap.lease,
            width: snap.width,
            height: snap.height,
            generation: snap.generation,
            char_ptr: snap.char_ptr,
            fg_ptr: snap.fg_ptr,
            bg_ptr: snap.bg_ptr,
            attributes_ptr: snap.attributes_ptr,
            alive: true,
        };
    }

    pub fn splitControl(*_, ctrl: OtSplitControl): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out_offset: u32 = 0;
        checkStatus(bridge.sessionSplitControl(_.context_raw, _.handle, ctrl, &out_offset))?;
        return out_offset;
    }

    pub fn renderSplit(
        *_,
        frame: sys.ot_scene_frame_request?,
        snapshots: []const OtSplitSnapshot,
        pinned_offset: u32,
        force: bool
    ): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out_status: u32 = 0;
        checkStatus(bridge.sessionRenderSplit(_.context_raw, _.handle, frame, snapshots, pinned_offset, if (force) 1 else 0, &out_status))?;
        return out_status;
    }

    pub fn syncDetached(*_, parent: OtSession): void ! OtError {
        if (!_.alive || !parent.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionSyncDetached(_.context_raw, _.handle, parent.handle))?;
    }

    pub fn setTitle(*_, title: []const u8): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let opts: sys.ot_session_control_options = .{
            struct_size: @sizeOf(sys.ot_session_control_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            kind: sys.OT_CONTROL_TITLE,
            argument: 0,
            reserved: 0,
        };
        checkStatus(bridge.sessionControl(_.context_raw, _.handle, opts, title))?;
    }

    pub fn setClipboard(*_, target: u32, bytes: []const u8): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let written: u32 = 0;
        checkStatus(bridge.sessionClipboard(_.context_raw, _.handle, target, bytes, &written))?;
        return written;
    }

    pub fn sendNotification(*_, message: []const u8, title: []const u8): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let written: u32 = 0;
        checkStatus(bridge.sessionNotification(_.context_raw, _.handle, message, title, &written))?;
        return written;
    }

    pub fn close(*_): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionClose(_.context_raw, _.handle))?;
    }

    pub fn cancel(*_): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sessionCancel(_.context_raw, _.handle))?;
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn contextRaw(): usize {
        return _.context_raw;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            const st = bridge.sessionDestroy(_.context_raw, _.handle);
            if (st != sys.OT_OK && st != sys.OT_STALE_HANDLE) {
                * = bridge.sessionCancel(_.context_raw, _.handle);
                * = bridge.sessionDestroy(_.context_raw, _.handle);
            }
            _.alive = false;
        }
    }
}
