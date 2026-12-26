// Origin: _ref/orca/native/orca-terminal-host/src/{wire,server,pty_session}.rs & src/main/daemon/AGENTS.md (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/machine-link/ptyHandover — Pure-CP Strict-RAII `pty-bridge-v1` binary wire codec,
// live daemon handover controller (causal barrier + bounded output ring + lossless exit/input-closed queue + constant-time claim),
// and atomic Unix endpoint ownership state machine.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap frees).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";
import { ctEqual } from "cap:bin";

// ============================================================================
// Constants & Errors
// ============================================================================

pub const PTY_BRIDGE_PROTOCOL: []const u8 = "pty-bridge-v1";
pub const PTY_BRIDGE_HEADER_BYTES: usize = 5;
pub const PTY_BRIDGE_MAX_FRAME_BYTES: usize = 16 * 1024 * 1024;
pub const PTY_HANDOVER_MAX_BUFFER_BYTES: usize = 4 * 1024 * 1024;

pub const KIND_CMD_JSON: u8 = 0x01;
pub const KIND_CMD_WRITE: u8 = 0x02;
pub const KIND_CMD_FENCED_WRITE: u8 = 0x03;
pub const KIND_EVT_JSON: u8 = 0x81;
pub const KIND_EVT_DATA: u8 = 0x82;

pub err PtyHandoverError {
    OutOfMemory,
    InvalidArgument,
    FrameTooLarge,
    TruncatedFrame,
    InvalidFrameKind,
    InvalidPayload,
    InvalidState,
    Unauthorized,
    ControllerMismatch,
    BufferTooSmall,
    InvalidHexId,
}

// ============================================================================
// Big-Endian Wire Utilities (Pure Safe CP)
// ============================================================================

fn writeU32Be(dst: []u8, num: u32) {
    dst[0] = ((num >> 24) & 0xff) as u8;
    dst[1] = ((num >> 16) & 0xff) as u8;
    dst[2] = ((num >> 8) & 0xff) as u8;
    dst[3] = (num & 0xff) as u8;
}

fn readU32Be(src: []const u8): u32 {
    return ((src[0] as u32) << 24) |
        ((src[1] as u32) << 16) |
        ((src[2] as u32) << 8) |
        (src[3] as u32);
}

fn writeI32Be(dst: []u8, num: i32) {
    const bits: u32 = @bitCast(num);
    writeU32Be(dst, bits);
}

fn readI32Be(src: []const u8): i32 {
    const bits = readU32Be(src);
    return @bitCast(bits);
}

pub fn isKnownFrameKind(kind: u8): bool {
    return kind == KIND_CMD_JSON ||
        kind == KIND_CMD_WRITE ||
        kind == KIND_CMD_FENCED_WRITE ||
        kind == KIND_EVT_JSON ||
        kind == KIND_EVT_DATA;
}

// ============================================================================
// 1. `pty-bridge-v1` Binary Wire Codec
// Frame layout: [u32 BE payload_len][u8 kind][payload]
// ============================================================================

pub struct DecodedPtyFrame {
    pub kind: u8 = 0,
    pub payload: []const u8 = &.{},
    pub consumed_bytes: usize = 0,
}

pub struct DecodedPtyWrite {
    pub pty_id: u32 = 0,
    pub data: []const u8 = &.{},
    pub consumed_bytes: usize = 0,
}

pub struct DecodedPtyFencedWrite {
    pub pty_id: u32 = 0,
    pub expected_fg_pgid: i32 = 0,
    pub data: []const u8 = &.{},
    pub consumed_bytes: usize = 0,
}

pub struct DecodedPtyEvtData {
    pub pty_id: u32 = 0,
    pub fg_pgid: i32 = 0,
    pub data: []const u8 = &.{},
    pub consumed_bytes: usize = 0,
}

/// Encodes a single `pty-bridge-v1` length-prefixed binary frame:
/// `[u32 BE payload.len][u8 kind][payload]`.
pub fn encodePtyFrame(
    alloc: std.mem.Allocator,
    kind: u8,
    payload: []const u8,
): OwnedBytes ! PtyHandoverError {
    if (!isKnownFrameKind(kind)) return PtyHandoverError.InvalidFrameKind;
    if (payload.len > PTY_BRIDGE_MAX_FRAME_BYTES) return PtyHandoverError.FrameTooLarge;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.reserve(PTY_BRIDGE_HEADER_BYTES + payload.len) catch return PtyHandoverError.OutOfMemory;

    let hdr: [5]u8 = [0; 5];
    writeU32Be(hdr[0..4], payload.len as u32);
    hdr[4] = kind;
    out.appendSlice(hdr[0..]) catch return PtyHandoverError.OutOfMemory;
    if (payload.len > 0) {
        out.appendSlice(payload) catch return PtyHandoverError.OutOfMemory;
    }
    return out;
}

/// Decodes one `pty-bridge-v1` frame from the beginning of `raw`.
pub fn decodePtyFrame(raw: []const u8): DecodedPtyFrame ! PtyHandoverError {
    if (raw.len < PTY_BRIDGE_HEADER_BYTES) return PtyHandoverError.TruncatedFrame;
    const payload_len: usize = readU32Be(raw[0..4]) as usize;
    const kind = raw[4];
    if (payload_len > PTY_BRIDGE_MAX_FRAME_BYTES) return PtyHandoverError.FrameTooLarge;
    if (!isKnownFrameKind(kind)) return PtyHandoverError.InvalidFrameKind;

    const total = PTY_BRIDGE_HEADER_BYTES + payload_len;
    if (raw.len < total) return PtyHandoverError.TruncatedFrame;

    return DecodedPtyFrame {
        kind: kind,
        payload: raw[PTY_BRIDGE_HEADER_BYTES..total],
        consumed_bytes: total,
    };
}

/// Encodes a `KIND_CMD_WRITE` frame: `[u32 BE payload_len][0x02][u32 BE pty_id][data]`.
pub fn encodePtyWrite(
    alloc: std.mem.Allocator,
    pty_id: u32,
    data: []const u8,
): OwnedBytes ! PtyHandoverError {
    if (data.len > PTY_BRIDGE_MAX_FRAME_BYTES - 4) return PtyHandoverError.FrameTooLarge;
    const payload_len: usize = 4 + data.len;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.reserve(PTY_BRIDGE_HEADER_BYTES + payload_len) catch return PtyHandoverError.OutOfMemory;

    let prefix: [9]u8 = [0; 9];
    writeU32Be(prefix[0..4], payload_len as u32);
    prefix[4] = KIND_CMD_WRITE;
    writeU32Be(prefix[5..9], pty_id);
    out.appendSlice(prefix[0..]) catch return PtyHandoverError.OutOfMemory;
    if (data.len > 0) {
        out.appendSlice(data) catch return PtyHandoverError.OutOfMemory;
    }
    return out;
}

/// Decodes a `KIND_CMD_WRITE` payload (`[u32 BE pty_id][data]`).
pub fn decodePtyWritePayload(payload: []const u8): DecodedPtyWrite ! PtyHandoverError {
    if (payload.len < 4) return PtyHandoverError.InvalidPayload;
    return DecodedPtyWrite {
        pty_id: readU32Be(payload[0..4]),
        data: payload[4..],
        consumed_bytes: payload.len,
    };
}

/// Decodes a full `KIND_CMD_WRITE` wire frame.
pub fn decodePtyWrite(raw: []const u8): DecodedPtyWrite ! PtyHandoverError {
    const frame = decodePtyFrame(raw)?;
    if (frame.kind != KIND_CMD_WRITE) return PtyHandoverError.InvalidFrameKind;
    let parsed = decodePtyWritePayload(frame.payload)?;
    parsed.consumed_bytes = frame.consumed_bytes;
    return parsed;
}

/// Encodes a `KIND_CMD_FENCED_WRITE` frame:
/// `[u32 BE payload_len][0x03][u32 BE pty_id][i32 BE expected_fg_pgid][data]`.
pub fn encodePtyFencedWrite(
    alloc: std.mem.Allocator,
    pty_id: u32,
    expected_fg_pgid: i32,
    data: []const u8,
): OwnedBytes ! PtyHandoverError {
    if (data.len > PTY_BRIDGE_MAX_FRAME_BYTES - 8) return PtyHandoverError.FrameTooLarge;
    const payload_len: usize = 8 + data.len;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.reserve(PTY_BRIDGE_HEADER_BYTES + payload_len) catch return PtyHandoverError.OutOfMemory;

    let prefix: [13]u8 = [0; 13];
    writeU32Be(prefix[0..4], payload_len as u32);
    prefix[4] = KIND_CMD_FENCED_WRITE;
    writeU32Be(prefix[5..9], pty_id);
    writeI32Be(prefix[9..13], expected_fg_pgid);
    out.appendSlice(prefix[0..]) catch return PtyHandoverError.OutOfMemory;
    if (data.len > 0) {
        out.appendSlice(data) catch return PtyHandoverError.OutOfMemory;
    }
    return out;
}

/// Decodes a `KIND_CMD_FENCED_WRITE` payload (`[u32 BE pty_id][i32 BE expected_fg_pgid][data]`).
pub fn decodePtyFencedWritePayload(payload: []const u8): DecodedPtyFencedWrite ! PtyHandoverError {
    if (payload.len < 8) return PtyHandoverError.InvalidPayload;
    return DecodedPtyFencedWrite {
        pty_id: readU32Be(payload[0..4]),
        expected_fg_pgid: readI32Be(payload[4..8]),
        data: payload[8..],
        consumed_bytes: payload.len,
    };
}

/// Decodes a full `KIND_CMD_FENCED_WRITE` wire frame.
pub fn decodePtyFencedWrite(raw: []const u8): DecodedPtyFencedWrite ! PtyHandoverError {
    const frame = decodePtyFrame(raw)?;
    if (frame.kind != KIND_CMD_FENCED_WRITE) return PtyHandoverError.InvalidFrameKind;
    let parsed = decodePtyFencedWritePayload(frame.payload)?;
    parsed.consumed_bytes = frame.consumed_bytes;
    return parsed;
}

/// Encodes a `KIND_EVT_DATA` frame:
/// `[u32 BE payload_len][0x82][u32 BE pty_id][i32 BE fg_pgid][data]`.
pub fn encodePtyEvtData(
    alloc: std.mem.Allocator,
    pty_id: u32,
    fg_pgid: i32,
    data: []const u8,
): OwnedBytes ! PtyHandoverError {
    if (data.len > PTY_BRIDGE_MAX_FRAME_BYTES - 8) return PtyHandoverError.FrameTooLarge;
    const payload_len: usize = 8 + data.len;

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.reserve(PTY_BRIDGE_HEADER_BYTES + payload_len) catch return PtyHandoverError.OutOfMemory;

    let prefix: [13]u8 = [0; 13];
    writeU32Be(prefix[0..4], payload_len as u32);
    prefix[4] = KIND_EVT_DATA;
    writeU32Be(prefix[5..9], pty_id);
    writeI32Be(prefix[9..13], fg_pgid);
    out.appendSlice(prefix[0..]) catch return PtyHandoverError.OutOfMemory;
    if (data.len > 0) {
        out.appendSlice(data) catch return PtyHandoverError.OutOfMemory;
    }
    return out;
}

/// Decodes a `KIND_EVT_DATA` payload (`[u32 BE pty_id][i32 BE fg_pgid][data]`).
pub fn decodePtyEvtDataPayload(payload: []const u8): DecodedPtyEvtData ! PtyHandoverError {
    if (payload.len < 8) return PtyHandoverError.InvalidPayload;
    return DecodedPtyEvtData {
        pty_id: readU32Be(payload[0..4]),
        fg_pgid: readI32Be(payload[4..8]),
        data: payload[8..],
        consumed_bytes: payload.len,
    };
}

/// Decodes a full `KIND_EVT_DATA` wire frame.
pub fn decodePtyEvtData(raw: []const u8): DecodedPtyEvtData ! PtyHandoverError {
    const frame = decodePtyFrame(raw)?;
    if (frame.kind != KIND_EVT_DATA) return PtyHandoverError.InvalidFrameKind;
    let parsed = decodePtyEvtDataPayload(frame.payload)?;
    parsed.consumed_bytes = frame.consumed_bytes;
    return parsed;
}

// ============================================================================
// 2. Live Daemon Handover Controller (`PtyHandoverController`)
// ============================================================================

pub enum HandoverState: u8 {
    Active = 0,
    HandoverPrepared = 1,
    ClaimedBuffered = 2,
    Resumed = 3,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Active => "active",
            .HandoverPrepared => "handover-prepared",
            .ClaimedBuffered => "claimed-buffered",
            .Resumed => "resumed",
        };
    }
}

pub struct BufferedOutputChunk {
    pub pty_id: u32 = 0,
    pub fg_pgid: i32 = 0,
    pub seq: u64 = 0,
    pub data: OwnedBytes,

    pub fn dataSlice(): []const u8 {
        return _.data.asSlice();
    }
}

pub struct BufferedExitEvent {
    pub pty_id: u32 = 0,
    pub exit_code: i32 = 0,
    pub sig: i32 = 0,
    pub seq: u64 = 0,
}

pub struct BufferedInputClosedEvent {
    pub pty_id: u32 = 0,
    pub seq: u64 = 0,
}

pub struct HandoverClaimReceipt {
    pub controller_epoch: u64 = 0,
    pub adopted_pty_count: usize = 0,
    pub buffering: bool = false,
}

pub struct HandoverResumeSummary {
    pub controller_epoch: u64 = 0,
    pub drained_output_chunks: usize = 0,
    pub drained_output_bytes: usize = 0,
    pub dropped_output_bytes: u64 = 0,
    pub drained_exit_events: usize = 0,
    pub drained_input_closed_events: usize = 0,
}

pub struct PtyHandoverController {
    alloc: std.mem.Allocator,
    bearer_token: OwnedBytes,
    active_controller_id: OwnedStr,
    evicted_controller_id: OwnedStr,
    output_chunks: ManagedVec<BufferedOutputChunk>,
    exit_events: ManagedVec<BufferedExitEvent>,
    input_closed_events: ManagedVec<BufferedInputClosedEvent>,
    live_ptys: ManagedVec<u32>,
    max_buf_bytes: usize = PTY_HANDOVER_MAX_BUFFER_BYTES,
    dropped_output_bytes: u64 = 0,
    controller_epoch: u64 = 1,
    next_seq: u64 = 1,
    state: HandoverState = HandoverState.Active,
    active: bool = true,

    /// Initializes a live handover controller with a secret bearer token, initial controller id,
    /// and per-PTY max output buffer size (`0` defaults to `PTY_HANDOVER_MAX_BUFFER_BYTES` = 4 MiB).
    pub static fn init(
        alloc: std.mem.Allocator,
        initial_controller_id: []const u8,
        bearer_token: []const u8,
        max_buf_bytes: usize,
    ): PtyHandoverController ! PtyHandoverError {
        if (initial_controller_id.len == 0 || bearer_token.len == 0) {
            return PtyHandoverError.InvalidArgument;
        }
        let tok = OwnedBytes.fromSlice(alloc, bearer_token) catch return PtyHandoverError.OutOfMemory;
        errdefer tok.deinit();
        let cid = OwnedStr.fromSlice(alloc, initial_controller_id) catch return PtyHandoverError.OutOfMemory;
        errdefer cid.deinit();

        return PtyHandoverController {
            alloc: alloc,
            bearer_token: move tok,
            active_controller_id: move cid,
            evicted_controller_id: OwnedStr.init(alloc),
            output_chunks: ManagedVec<BufferedOutputChunk>.init(alloc),
            exit_events: ManagedVec<BufferedExitEvent>.init(alloc),
            input_closed_events: ManagedVec<BufferedInputClosedEvent>.init(alloc),
            live_ptys: ManagedVec<u32>.init(alloc),
            max_buf_bytes: if (max_buf_bytes > 0) max_buf_bytes else PTY_HANDOVER_MAX_BUFFER_BYTES,
            dropped_output_bytes: 0,
            controller_epoch: 1,
            next_seq: 1,
            state: HandoverState.Active,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.clearOutputChunks();
            _.output_chunks.deinit();
            _.exit_events.deinit();
            _.input_closed_events.deinit();
            _.live_ptys.deinit();
            _.evicted_controller_id.deinit();
            _.active_controller_id.deinit();
            _.bearer_token.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    fn clearOutputChunks(*_) {
        let i: usize = 0;
        while (i < _.output_chunks.length()) : (i += 1) {
            if (chunk := _.output_chunks.atMut(i)) {
                chunk.data.deinit();
            }
        }
        _.output_chunks.clearRetainingCapacity();
    }

    fn trackPty(*_, pty_id: u32): void ! PtyHandoverError {
        const items = _.live_ptys.asSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (items[i] == pty_id) return;
        }
        _.live_ptys.push(pty_id) catch return PtyHandoverError.OutOfMemory;
    }

    fn bufferedBytesForPty(pty_id: u32): usize {
        let total: usize = 0;
        const items = _.output_chunks.asSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (items[i].pty_id == pty_id) {
                total += items[i].data.length();
            }
        }
        return total;
    }

    fn evictAllOutputForPty(*_, pty_id: u32) {
        let i: usize = 0;
        while (i < _.output_chunks.length()) {
            const items = _.output_chunks.asSlice();
            if (items[i].pty_id == pty_id) {
                if (removed := _.output_chunks.orderedRemove(i)) {
                    let owned = removed;
                    _.dropped_output_bytes += owned.data.length() as u64;
                    owned.data.deinit();
                }
            } else {
                i += 1;
            }
        }
    }

    fn evictOldestOutputForPty(*_, pty_id: u32): usize {
        let i: usize = 0;
        while (i < _.output_chunks.length()) : (i += 1) {
            if (_.output_chunks.asSlice()[i].pty_id == pty_id) {
                if (removed := _.output_chunks.orderedRemove(i)) {
                    let owned = removed;
                    const freed_len = owned.data.length();
                    _.dropped_output_bytes += freed_len as u64;
                    owned.data.deinit();
                    return freed_len;
                }
            }
        }
        return 0;
    }

    /// Registers a live PTY id hosted by this daemon so handover adoption count stays exact.
    pub fn registerLivePty(*_, pty_id: u32): void ! PtyHandoverError {
        _.trackPty(pty_id)?;
    }

    /// Current handover state.
    pub fn currentState(): HandoverState {
        return _.state;
    }

    pub fn activeControllerId(): []const u8 {
        return _.active_controller_id.asSlice();
    }

    pub fn evictedControllerId(): []const u8 {
        return _.evicted_controller_id.asSlice();
    }

    pub fn controllerEpoch(): u64 {
        return _.controller_epoch;
    }

    pub fn livePtyCount(): usize {
        return _.live_ptys.length();
    }

    pub fn pendingOutputCount(): usize {
        return _.output_chunks.length();
    }

    pub fn pendingOutputBytes(): usize {
        let total: usize = 0;
        const items = _.output_chunks.asSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            total += items[i].data.length();
        }
        return total;
    }

    pub fn pendingExitCount(): usize {
        return _.exit_events.length();
    }

    pub fn pendingInputClosedCount(): usize {
        return _.input_closed_events.length();
    }

    pub fn droppedOutputBytes(): u64 {
        return _.dropped_output_bytes;
    }

    pub fn outputChunkAt(idx: usize): BufferedOutputChunk? {
        return _.output_chunks.get(idx);
    }

    pub fn exitEventAt(idx: usize): BufferedExitEvent? {
        return _.exit_events.get(idx);
    }

    pub fn inputClosedAt(idx: usize): BufferedInputClosedEvent? {
        return _.input_closed_events.get(idx);
    }

    /// Freezes streaming at a causal barrier for the active controller so output and lifecycle
    /// events accumulate cleanly while the replacement controller attaches.
    pub fn prepareHandover(*_, controller_id: []const u8): void ! PtyHandoverError {
        if (!std.mem.eql(u8, controller_id, _.active_controller_id.asSlice())) {
            return PtyHandoverError.ControllerMismatch;
        }
        if (_.state != HandoverState.Active && _.state != HandoverState.Resumed) {
            return PtyHandoverError.InvalidState;
        }
        _.state = HandoverState.HandoverPrepared;
    }

    /// Buffers PTY output during a handover or claimed-buffered window, enforcing the per-PTY
    /// `max_buf_bytes` ceiling by evicting oldest output chunks for that PTY (never dropping exits).
    pub fn bufferOutput(
        *_,
        pty_id: u32,
        fg_pgid: i32,
        data: []const u8,
    ): void ! PtyHandoverError {
        if (_.state != HandoverState.HandoverPrepared && _.state != HandoverState.ClaimedBuffered) {
            return PtyHandoverError.InvalidState;
        }
        _.trackPty(pty_id)?;
        if (data.len == 0) return;

        if (data.len >= _.max_buf_bytes) {
            _.evictAllOutputForPty(pty_id);
            _.output_chunks.reserve(1) catch return PtyHandoverError.OutOfMemory;
            const keep_from = data.len - _.max_buf_bytes;
            _.dropped_output_bytes += keep_from as u64;
            let tail = OwnedBytes.fromSlice(_.alloc, data[keep_from..]) catch return PtyHandoverError.OutOfMemory;
            const seq = _.next_seq;
            _.next_seq += 1;
            let chunk = BufferedOutputChunk {
                pty_id: pty_id,
                fg_pgid: fg_pgid,
                seq: seq,
                data: move tail,
            };
            _.output_chunks.appendAssumeCapacity(move chunk);
            return;
        }

        let current_bytes = _.bufferedBytesForPty(pty_id);
        while (current_bytes + data.len > _.max_buf_bytes) {
            const freed = _.evictOldestOutputForPty(pty_id);
            if (freed == 0) break;
            current_bytes = if (current_bytes >= freed) current_bytes - freed else 0;
        }

        _.output_chunks.reserve(1) catch return PtyHandoverError.OutOfMemory;
        let copy = OwnedBytes.fromSlice(_.alloc, data) catch return PtyHandoverError.OutOfMemory;
        const seq = _.next_seq;
        _.next_seq += 1;
        let chunk = BufferedOutputChunk {
            pty_id: pty_id,
            fg_pgid: fg_pgid,
            seq: seq,
            data: move copy,
        };
        _.output_chunks.appendAssumeCapacity(move chunk);
    }

    /// Buffers a critical PTY exit lifecycle event. ALWAYS stored and NEVER evicted even when
    /// the output buffer is saturated.
    pub fn bufferExit(
        *_,
        pty_id: u32,
        exit_code: i32,
        sig: i32,
    ): void ! PtyHandoverError {
        if (_.state != HandoverState.HandoverPrepared && _.state != HandoverState.ClaimedBuffered) {
            return PtyHandoverError.InvalidState;
        }
        _.trackPty(pty_id)?;
        const seq = _.next_seq;
        _.next_seq += 1;
        _.exit_events.push(BufferedExitEvent {
            pty_id: pty_id,
            exit_code: exit_code,
            sig: sig,
            seq: seq,
        }) catch return PtyHandoverError.OutOfMemory;
    }

    /// Buffers a critical PTY input-closed lifecycle event. ALWAYS stored and NEVER evicted.
    pub fn bufferInputClosed(*_, pty_id: u32): void ! PtyHandoverError {
        if (_.state != HandoverState.HandoverPrepared && _.state != HandoverState.ClaimedBuffered) {
            return PtyHandoverError.InvalidState;
        }
        _.trackPty(pty_id)?;
        const seq = _.next_seq;
        _.next_seq += 1;
        _.input_closed_events.push(BufferedInputClosedEvent {
            pty_id: pty_id,
            seq: seq,
        }) catch return PtyHandoverError.OutOfMemory;
    }

    /// Authenticates a replacement controller using constant-time bearer token verification,
    /// atomically evicts the previous controller, adopts all live PTYs, and enters either
    /// `ClaimedBuffered` (when `start_buffered` is true) or `Active`.
    pub fn claimController(
        *_,
        new_controller_id: []const u8,
        bearer_token: []const u8,
        claim_controller: bool,
        start_buffered: bool,
    ): HandoverClaimReceipt ! PtyHandoverError {
        if (new_controller_id.len == 0) return PtyHandoverError.InvalidArgument;
        if (!ctEqual(bearer_token, _.bearer_token.asSlice())) {
            return PtyHandoverError.Unauthorized;
        }
        if (!claim_controller) {
            return PtyHandoverError.InvalidState;
        }

        // Atomically record evicted controller and swap in new controller identity.
        _.evicted_controller_id.clearRetainingCapacity();
        _.evicted_controller_id.appendSlice(_.active_controller_id.asSlice()) catch return PtyHandoverError.OutOfMemory;

        _.active_controller_id.clearRetainingCapacity();
        _.active_controller_id.appendSlice(new_controller_id) catch return PtyHandoverError.OutOfMemory;

        _.controller_epoch += 1;
        _.state = if (start_buffered) HandoverState.ClaimedBuffered else HandoverState.Active;

        return HandoverClaimReceipt {
            controller_epoch: _.controller_epoch,
            adopted_pty_count: _.live_ptys.length(),
            buffering: start_buffered,
        };
    }

    /// Drains all buffered output chunks and critical lifecycle events for the active controller
    /// and transitions back to `Active` with zero loss of critical events.
    pub fn resumeStream(*_, controller_id: []const u8): HandoverResumeSummary ! PtyHandoverError {
        if (!std.mem.eql(u8, controller_id, _.active_controller_id.asSlice())) {
            return PtyHandoverError.ControllerMismatch;
        }
        if (_.state != HandoverState.HandoverPrepared && _.state != HandoverState.ClaimedBuffered) {
            return PtyHandoverError.InvalidState;
        }

        const summary = HandoverResumeSummary {
            controller_epoch: _.controller_epoch,
            drained_output_chunks: _.output_chunks.length(),
            drained_output_bytes: _.pendingOutputBytes(),
            dropped_output_bytes: _.dropped_output_bytes,
            drained_exit_events: _.exit_events.length(),
            drained_input_closed_events: _.input_closed_events.length(),
        };

        _.clearOutputChunks();
        _.exit_events.clearRetainingCapacity();
        _.input_closed_events.clearRetainingCapacity();
        _.dropped_output_bytes = 0;
        _.state = HandoverState.Active;

        return summary;
    }
}

// ============================================================================
// 3. Atomic Endpoint Ownership State Machine (Orca `daemon/AGENTS.md`)
// ============================================================================

pub enum EndpointProbeResult: u8 {
    Connected = 0,
    Refused = 1,
    Missing = 2,
    Timeout = 3,
    PermissionDenied = 4,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Connected => "connected",
            .Refused => "refused",
            .Missing => "missing",
            .Timeout => "timeout",
            .PermissionDenied => "permission-denied",
        };
    }
}

pub enum EndpointOwnershipDecision: u8 {
    PublishedByLink = 0,
    ReplaceDeadByAtomicRename = 1,
    DeclineLiveIncumbent = 2,
    DeclineIndeterminate = 3,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .PublishedByLink => "published-by-link",
            .ReplaceDeadByAtomicRename => "replace-dead-by-atomic-rename",
            .DeclineLiveIncumbent => "decline-live-incumbent",
            .DeclineIndeterminate => "decline-indeterminate",
        };
    }
}

/// Evaluates canonical socket takeover according to Orca `daemon/AGENTS.md` invariants:
/// - Exclusive `link` first (`link_existed == false` => `PublishedByLink`).
/// - On `EEXIST`, only `Refused` / `Missing` prove the incumbent dead => `ReplaceDeadByAtomicRename`
///   (single atomic `rename` syscall, NEVER `unlink`-then-`link`).
/// - `Connected` => `DeclineLiveIncumbent`.
/// - `Timeout` / `PermissionDenied` NEVER collapse into dead => `DeclineIndeterminate`.
pub fn evaluateEndpointTakeover(
    probe: EndpointProbeResult,
    link_existed: bool,
): EndpointOwnershipDecision {
    if (!link_existed) {
        return EndpointOwnershipDecision.PublishedByLink;
    }
    return switch (probe) {
        .Connected => EndpointOwnershipDecision.DeclineLiveIncumbent,
        .Refused => EndpointOwnershipDecision.ReplaceDeadByAtomicRename,
        .Missing => EndpointOwnershipDecision.ReplaceDeadByAtomicRename,
        .Timeout => EndpointOwnershipDecision.DeclineIndeterminate,
        .PermissionDenied => EndpointOwnershipDecision.DeclineIndeterminate,
    };
}

fn lowerHexDigit(c: u8): u8? {
    if (c >= '0' && c <= '9') return c;
    if (c >= 'a' && c <= 'f') return c;
    if (c >= 'A' && c <= 'F') return c + 32;
    return null;
}

/// Formats a private daemon scratch socket name `.p<hex>` into `dst` (staying clear of
/// legacy `.b<hex>` sweeper namespaces). Returns bytes written.
pub fn formatScratchEndpointName(
    hex_id: []const u8,
    dst: []u8,
): usize ! PtyHandoverError {
    if (hex_id.len == 0) return PtyHandoverError.InvalidHexId;
    const needed = 2 + hex_id.len;
    if (dst.len < needed) return PtyHandoverError.BufferTooSmall;

    let i: usize = 0;
    while (i < hex_id.len) : (i += 1) {
        const normalized = lowerHexDigit(hex_id[i]) orelse return PtyHandoverError.InvalidHexId;
        dst[2 + i] = normalized;
    }
    dst[0] = '.';
    dst[1] = 'p';
    return needed;
}

/// Validates that `name` follows the private `.p<lowercase-hex>` scratch naming contract.
pub fn isValidScratchEndpointName(name: []const u8): bool {
    if (name.len < 3) return false;
    if (name[0] != '.' || name[1] != 'p') return false;
    let i: usize = 2;
    while (i < name.len) : (i += 1) {
        const c = name[i];
        const ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        if (!ok) return false;
    }
    return true;
}
