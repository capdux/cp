// Source: hermes-agent/tools/code_execution_tool.py (and sibling code_execution_rpc.py, results.py)
//
// @agent/harness/ptcRpc — Programmatic Tool Calling (PTC) Batch RPC Protocol,
// Bounded Sequential/Concurrent Executor, Auth/Allowlist/Quota/Timeout Guardrails,
// and 40/60 Head-Tail Byte Truncation with Disk Spill.
//
// 100% Pure Safe CP, Zero-FFI, Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";
import { exists, mkdir, writeFileSync } from "cap:fs";

pub const PTC_WIRE_MAGIC: []const u8 = "PTC1";
pub const PTC_WIRE_VERSION: u8 = 1;
pub const PTC_DEFAULT_TIMEOUT_MS: i64 = 300_000;
pub const PTC_DEFAULT_MAX_TOOL_CALLS: u32 = 50;
pub const PTC_DEFAULT_MAX_STDOUT_BYTES: usize = 50_000;
pub const PTC_DEFAULT_MAX_STDERR_BYTES: usize = 10_000;
pub const PTC_MAX_SPILLED_STDOUT_BYTES: usize = 5_000_000;
pub const PTC_MAX_RPC_REQUEST_BYTES: usize = 64 * 1024 * 1024;
pub const PTC_HEAD_RATIO_NUM: usize = 40;
pub const PTC_HEAD_RATIO_DEN: usize = 100;

const PTC_FNV_OFFSET: u64 = 0xcbf29ce484222325;
const PTC_FNV_PRIME: u64 = 0x100000001b3;
const HEX_DIGITS: []const u8 = "0123456789abcdef";

pub err PtcRpcError {
    OutOfMemory,
    EmptyToolName,
    EmptyBatchId,
    InvalidToken,
    Unauthorized,
    ToolNotAllowed,
    CallQuotaExceeded,
    BatchTimeout,
    InvalidWireFrame,
    RequestTooLarge,
    InvalidBudget,
    InvalidConcurrency,
    InvalidJsonLine,
}

// ============================================================================
// 0. Internal RAII String, Byte & UTF-8 Boundary Helpers (Zero-Unsafe)
// ============================================================================

fn dupStr(alloc: std.mem.Allocator, src: []const u8): OwnedStr! {
    return OwnedStr.fromSlice(alloc, src) catch return PtcRpcError.OutOfMemory;
}

fn appendStr(out: *OwnedStr, src: []const u8): void! {
    if (src.len == 0) return;
    out.appendSlice(src) catch return PtcRpcError.OutOfMemory;
}

fn appendByte(out: *OwnedStr, b: u8): void! {
    out.appendByte(b) catch return PtcRpcError.OutOfMemory;
}

fn appendUsizeDec(out: *OwnedStr, value: usize): void! {
    let buf: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(buf[0..], "{d}", .{value}) catch return PtcRpcError.OutOfMemory;
    appendStr(out, rendered)?;
}

fn appendU64Dec(out: *OwnedStr, value: u64): void! {
    let buf: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(buf[0..], "{d}", .{value}) catch return PtcRpcError.OutOfMemory;
    appendStr(out, rendered)?;
}

fn appendI64Dec(out: *OwnedStr, value: i64): void! {
    let buf: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(buf[0..], "{d}", .{value}) catch return PtcRpcError.OutOfMemory;
    appendStr(out, rendered)?;
}

fn appendJsonEscaped(out: *OwnedStr, src: []const u8): void! {
    appendByte(out, '"')?;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        switch (c) {
            '"' => appendStr(out, "\\\"")?,
            '\\' => appendStr(out, "\\\\")?,
            '\n' => appendStr(out, "\\n")?,
            '\r' => appendStr(out, "\\r")?,
            '\t' => appendStr(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    appendStr(out, "\\u00")?;
                    appendByte(out, HEX_DIGITS[(c >> 4) & 0xF])?;
                    appendByte(out, HEX_DIGITS[c & 0xF])?;
                } else {
                    appendByte(out, c)?;
                }
            },
        }
    }
    appendByte(out, '"')?;
}

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = PTC_FNV_OFFSET;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h = (h ^ (data[i] as u64)) *% PTC_FNV_PRIME;
    }
    return h;
}

fn computeDigestHex12(data: []const u8): [12]u8 {
    const h = fnv1a64(data);
    let out: [12]u8 = [0; 12];
    let i: usize = 0;
    while (i < 12) : (i += 1) {
        const shift: u6 = ((11 - i) * 4) as u6;
        out[i] = HEX_DIGITS[((h >> shift) & 0xF) as usize];
    }
    return out;
}

fn utf8FloorBoundary(data: []const u8, cut: usize): usize {
    let pos = if (cut > data.len) data.len else cut;
    while (pos > 0 && pos < data.len && (data[pos] & 0xC0) == 0x80) : (pos -= 1) {}
    return pos;
}

fn utf8CeilBoundary(data: []const u8, cut: usize): usize {
    let pos = if (cut > data.len) data.len else cut;
    while (pos < data.len && (data[pos] & 0xC0) == 0x80) : (pos += 1) {}
    return pos;
}

/// Constant-time token equality check; empty expected token fails closed.
pub fn constantTimeTokenEq(expected: []const u8, provided: []const u8): bool {
    if (expected.len == 0) return false;
    let diff: u8 = if (expected.len == provided.len) 0 else 1;
    const min_len = if (expected.len < provided.len) expected.len else provided.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        diff |= expected[i] ^ provided[i];
    }
    return diff == 0;
}

fn appendBinU8(out: *OwnedBytes, v: u8): void! {
    out.appendByte(v) catch return PtcRpcError.OutOfMemory;
}

fn appendBinU32LE(out: *OwnedBytes, v: u32): void! {
    let tmp: [4]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
    out.appendSlice(tmp[0..4]) catch return PtcRpcError.OutOfMemory;
}

fn appendBinU64LE(out: *OwnedBytes, v: u64): void! {
    let tmp: [8]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 56) & 0xFF) as u8,
    ];
    out.appendSlice(tmp[0..8]) catch return PtcRpcError.OutOfMemory;
}

fn appendBinI64LE(out: *OwnedBytes, v: i64): void! {
    appendBinU64LE(out, @bitCast(v))?;
}

fn appendBinSlice(out: *OwnedBytes, s: []const u8): void! {
    if (s.len > 0xFFFF_FFFF) return PtcRpcError.RequestTooLarge;
    appendBinU32LE(out, s.len as u32)?;
    if (s.len > 0) {
        out.appendSlice(s) catch return PtcRpcError.OutOfMemory;
    }
}

struct PtcBinReader {
    data: []const u8,
    pos: usize = 0,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return PtcRpcError.InvalidWireFrame;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return PtcRpcError.InvalidWireFrame;
        const p = _.pos;
        const v = (_.data[p] as u32) |
            ((_.data[p + 1] as u32) << 8) |
            ((_.data[p + 2] as u32) << 16) |
            ((_.data[p + 3] as u32) << 24);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return PtcRpcError.InvalidWireFrame;
        const p = _.pos;
        const v = (_.data[p] as u64) |
            ((_.data[p + 1] as u64) << 8) |
            ((_.data[p + 2] as u64) << 16) |
            ((_.data[p + 3] as u64) << 24) |
            ((_.data[p + 4] as u64) << 32) |
            ((_.data[p + 5] as u64) << 40) |
            ((_.data[p + 6] as u64) << 48) |
            ((_.data[p + 7] as u64) << 56);
        _.pos += 8;
        return v;
    }

    fn readI64(*_): i64! {
        const raw = _.readU64()?;
        return @bitCast(raw);
    }

    fn readSlice(*_): []const u8! {
        const n = (_.readU32()?) as usize;
        if (_.pos + n > _.data.len) return PtcRpcError.InvalidWireFrame;
        const slice = _.data[_.pos .. _.pos + n];
        _.pos += n;
        return slice;
    }
}

// ============================================================================
// 1. 40/60 Head-Tail Byte Truncation & Disk Spill
// ============================================================================

pub struct HeadTailBudget {
    pub head_bytes: usize,
    pub tail_bytes: usize,
}

/// Splits `max_bytes` into 40% head and 60% tail budgets (exact Hermes ratio).
pub fn computeHeadTailSplit(max_bytes: usize): HeadTailBudget {
    const head = (max_bytes * PTC_HEAD_RATIO_NUM) / PTC_HEAD_RATIO_DEN;
    return HeadTailBudget {
        head_bytes: head,
        tail_bytes: max_bytes - head,
    };
}

pub struct PtcTruncationResult {
    pub text: OwnedStr,
    pub truncated: bool = false,
    pub bytes_total: usize = 0,
    pub bytes_captured: usize = 0,
    pub bytes_omitted: usize = 0,
    pub head_bytes_kept: usize = 0,
    pub tail_bytes_kept: usize = 0,
    pub spill_path: OwnedStr,
    pub spill_capped: bool = false,
    pub content_digest_hex: [12]u8 = [0; 12],
    pub warning: OwnedStr,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.text.deinit();
            _.spill_path.deinit();
            _.warning.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn asSlice(): []const u8 { return _.text.asSlice(); }
    pub fn spillPathSlice(): []const u8 { return _.spill_path.asSlice(); }
    pub fn warningSlice(): []const u8 { return _.warning.asSlice(); }
}

/// Caps `raw_stdout` by bytes using a 40% head / 60% tail UTF-8-safe split with an
/// explicit inline truncation notice. When `spill_dir` is non-empty and truncation
/// occurs, spills the full output (or a capped prefix up to `max_spilled_bytes`) to
/// `<spill_dir>/ptc-stdout-<digest12>.txt` so identical reruns coalesce.
pub fn truncateStdoutHeadTail(
    alloc: std.mem.Allocator,
    raw_stdout: []const u8,
    max_bytes: usize,
    max_spilled_bytes: usize,
    spill_dir: []const u8,
): PtcTruncationResult! {
    if (max_bytes == 0) return PtcRpcError.InvalidBudget;

    const total = raw_stdout.len;
    const digest = computeDigestHex12(raw_stdout);

    if (total <= max_bytes) {
        let copy_text = dupStr(alloc, raw_stdout)?;
        errdefer copy_text.deinit();
        let empty_spill = OwnedStr.init(alloc);
        errdefer empty_spill.deinit();
        let empty_warn = OwnedStr.init(alloc);
        errdefer empty_warn.deinit();
        return PtcTruncationResult {
            text: move copy_text,
            truncated: false,
            bytes_total: total,
            bytes_captured: total,
            bytes_omitted: 0,
            head_bytes_kept: total,
            tail_bytes_kept: 0,
            spill_path: move empty_spill,
            spill_capped: false,
            content_digest_hex: digest,
            warning: move empty_warn,
            active: true,
        };
    }

    const split = computeHeadTailSplit(max_bytes);
    const head_end = utf8FloorBoundary(raw_stdout, split.head_bytes);
    const raw_tail_start = if (split.tail_bytes >= total) 0 else (total - split.tail_bytes);
    let tail_start = utf8CeilBoundary(raw_stdout, raw_tail_start);
    if (tail_start < head_end) tail_start = head_end;

    const tail_len = total - tail_start;
    const captured = head_end + tail_len;
    const omitted = total - captured;

    let inline_text = OwnedStr.init(alloc);
    errdefer inline_text.deinit();
    appendStr(&inline_text, raw_stdout[0..head_end])?;
    appendStr(&inline_text, "\n\n... [OUTPUT TRUNCATED - ")?;
    appendUsizeDec(&inline_text, omitted)?;
    appendStr(&inline_text, " bytes omitted out of ")?;
    appendUsizeDec(&inline_text, total)?;
    appendStr(&inline_text, " total] ...\n\n")?;
    appendStr(&inline_text, raw_stdout[tail_start..total])?;

    let spill_path = OwnedStr.init(alloc);
    errdefer spill_path.deinit();
    let warning = OwnedStr.init(alloc);
    errdefer warning.deinit();
    let spill_capped = false;

    if (spill_dir.len > 0) {
        if (!exists(spill_dir)) {
            mkdir(spill_dir);
        }
        appendStr(&spill_path, spill_dir)?;
        if (spill_dir[spill_dir.len - 1] != '/') {
            appendByte(&spill_path, '/')?;
        }
        appendStr(&spill_path, "ptc-stdout-")?;
        appendStr(&spill_path, digest[0..12])?;
        appendStr(&spill_path, ".txt")?;

        const effective_cap = if (max_spilled_bytes == 0) PTC_MAX_SPILLED_STDOUT_BYTES else max_spilled_bytes;
        if (total > effective_cap) {
            spill_capped = true;
            const cut_end = utf8FloorBoundary(raw_stdout, effective_cap);
            let spill_buf = OwnedStr.init(alloc);
            defer spill_buf.deinit();
            appendStr(&spill_buf, raw_stdout[0..cut_end])?;
            appendStr(&spill_buf, "\n\n[... spill capped at ")?;
            appendUsizeDec(&spill_buf, effective_cap)?;
            appendStr(&spill_buf, " bytes ...]")?;
            writeFileSync(spill_path.asSlice(), spill_buf.asSlice());

            appendStr(&warning, "PTC stdout truncated (40/60 head/tail shown). Partial prefix saved to ")?;
            appendStr(&warning, spill_path.asSlice())?;
            appendStr(&warning, " (INCOMPLETE; spill capped).")?;
        } else {
            writeFileSync(spill_path.asSlice(), raw_stdout);

            appendStr(&warning, "PTC stdout truncated (40/60 head/tail shown). FULL output saved to ")?;
            appendStr(&warning, spill_path.asSlice())?;
            appendStr(&warning, " — inspect with read_file instead of re-running.")?;
        }
    } else {
        appendStr(&warning, "PTC stdout truncated (40/60 head/tail shown); only captured head/tail output is included.")?;
    }

    return PtcTruncationResult {
        text: move inline_text,
        truncated: true,
        bytes_total: total,
        bytes_captured: captured,
        bytes_omitted: omitted,
        head_bytes_kept: head_end,
        tail_bytes_kept: tail_len,
        spill_path: move spill_path,
        spill_capped: spill_capped,
        content_digest_hex: digest,
        warning: move warning,
        active: true,
    };
}

// ============================================================================
// 2. PTC RPC Protocol Types & Wire Codec (Binary "PTC1" + NDJSON Line)
// ============================================================================

pub enum PtcDispatchMode: u8 {
    Sequential = 0,
    Concurrent = 1,

    pub static fn fromU8(v: u8): PtcDispatchMode! {
        return switch (v) {
            0 => .Sequential,
            1 => .Concurrent,
            else => PtcRpcError.InvalidWireFrame,
        };
    }
}

pub enum PtcCallStatus: u8 {
    Ok = 0,
    ToolError = 1,
    Denied = 2,
    QuotaExceeded = 3,
    TimedOut = 4,
    Unauthorized = 5,

    pub static fn fromU8(v: u8): PtcCallStatus! {
        return switch (v) {
            0 => .Ok,
            1 => .ToolError,
            2 => .Denied,
            3 => .QuotaExceeded,
            4 => .TimedOut,
            5 => .Unauthorized,
            else => PtcRpcError.InvalidWireFrame,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Ok => "ok",
            .ToolError => "tool_error",
            .Denied => "denied",
            .QuotaExceeded => "quota_exceeded",
            .TimedOut => "timed_out",
            .Unauthorized => "unauthorized",
        };
    }
}

pub struct PtcRpcConfig {
    pub timeout_ms: i64 = PTC_DEFAULT_TIMEOUT_MS,
    pub max_tool_calls: u32 = PTC_DEFAULT_MAX_TOOL_CALLS,
    pub max_stdout_bytes: usize = PTC_DEFAULT_MAX_STDOUT_BYTES,
    pub max_spilled_bytes: usize = PTC_MAX_SPILLED_STDOUT_BYTES,
    pub max_concurrency: u32 = 4,
    pub dispatch_mode: PtcDispatchMode = .Sequential,
    pub require_auth_token: bool = true,
    pub allow_all_tools: bool = false,
    pub spill_dir: []const u8 = "",
}

pub struct PtcRpcRequest {
    pub seq: u64 = 0,
    pub tool_name: OwnedStr,
    pub args_json: OwnedStr,
    pub rpc_token: OwnedStr,
    pub timeout_ms: i64 = 0,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        seq: u64,
        tool_name: []const u8,
        args_json: []const u8,
        rpc_token: []const u8,
        timeout_ms: i64,
    ): PtcRpcRequest! {
        if (tool_name.len == 0) return PtcRpcError.EmptyToolName;
        let tn = dupStr(alloc, tool_name)?;
        errdefer tn.deinit();
        let aj = dupStr(alloc, if (args_json.len == 0) "{}" else args_json)?;
        errdefer aj.deinit();
        let tk = dupStr(alloc, rpc_token)?;
        errdefer tk.deinit();
        return PtcRpcRequest {
            seq: seq,
            tool_name: move tn,
            args_json: move aj,
            rpc_token: move tk,
            timeout_ms: timeout_ms,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.tool_name.deinit();
            _.args_json.deinit();
            _.rpc_token.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    /// Encodes a single RPC request as a Hermes-compatible NDJSON line.
    pub fn encodeNdjsonLine(alloc: std.mem.Allocator): OwnedStr! {
        let out = OwnedStr.init(alloc);
        errdefer out.deinit();
        appendStr(&out, "{\"seq\":")?;
        appendU64Dec(&out, _.seq)?;
        appendStr(&out, ",\"tool\":")?;
        appendJsonEscaped(&out, _.tool_name.asSlice())?;
        appendStr(&out, ",\"args\":")?;
        appendStr(&out, _.args_json.asSlice())?;
        appendStr(&out, ",\"token\":")?;
        appendJsonEscaped(&out, _.rpc_token.asSlice())?;
        if (_.timeout_ms > 0) {
            appendStr(&out, ",\"timeout_ms\":")?;
            appendI64Dec(&out, _.timeout_ms)?;
        }
        appendStr(&out, "}\n")?;
        return out;
    }
}

pub struct PtcRpcResponse {
    pub seq: u64 = 0,
    pub tool_name: OwnedStr,
    pub status: PtcCallStatus = .Ok,
    pub payload: OwnedStr,
    pub error_msg: OwnedStr,
    pub duration_ms: i64 = 0,
    pub stdout_truncated: bool = false,
    pub bytes_omitted: usize = 0,
    pub stdout_spill_path: OwnedStr,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.tool_name.deinit();
            _.payload.deinit();
            _.error_msg.deinit();
            _.stdout_spill_path.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn isOk(): bool { return _.status == .Ok; }
    pub fn payloadSlice(): []const u8 { return _.payload.asSlice(); }
    pub fn errorSlice(): []const u8 { return _.error_msg.asSlice(); }
    pub fn spillPathSlice(): []const u8 { return _.stdout_spill_path.asSlice(); }
}

pub struct PtcBatchRequest {
    alloc: std.mem.Allocator,
    pub batch_id: OwnedStr,
    pub rpc_token: OwnedStr,
    pub dispatch_mode: PtcDispatchMode = .Sequential,
    pub max_concurrency: u32 = 4,
    pub timeout_ms: i64 = PTC_DEFAULT_TIMEOUT_MS,
    pub calls: ManagedVec<PtcRpcRequest>,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        batch_id: []const u8,
        rpc_token: []const u8,
        dispatch_mode: PtcDispatchMode,
        max_concurrency: u32,
        timeout_ms: i64,
    ): PtcBatchRequest! {
        if (batch_id.len == 0) return PtcRpcError.EmptyBatchId;
        if (max_concurrency == 0) return PtcRpcError.InvalidConcurrency;
        let bid = dupStr(alloc, batch_id)?;
        errdefer bid.deinit();
        let tk = dupStr(alloc, rpc_token)?;
        errdefer tk.deinit();
        return PtcBatchRequest {
            alloc: alloc,
            batch_id: move bid,
            rpc_token: move tk,
            dispatch_mode: dispatch_mode,
            max_concurrency: max_concurrency,
            timeout_ms: timeout_ms,
            calls: ManagedVec<PtcRpcRequest>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.calls.items.len) : (i += 1) {
                _.calls.items[i].deinit();
            }
            _.calls.deinit();
            _.batch_id.deinit();
            _.rpc_token.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn len(): usize { return _.calls.items.len; }

    pub fn addCall(
        *_,
        tool_name: []const u8,
        args_json: []const u8,
        timeout_ms: i64,
    ): u64! {
        const seq = (_.calls.items.len as u64) + 1;
        let req = PtcRpcRequest.init(_.alloc, seq, tool_name, args_json, _.rpc_token.asSlice(), timeout_ms)?;
        errdefer req.deinit();
        _.calls.push(move req) catch return PtcRpcError.OutOfMemory;
        return seq;
    }

    /// Serializes the batch request into the deterministic `"PTC1"` binary wire frame.
    pub fn encodeWire(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice(PTC_WIRE_MAGIC) catch return PtcRpcError.OutOfMemory;
        appendBinU8(&out, PTC_WIRE_VERSION)?;
        appendBinU8(&out, @intFromEnum(_.dispatch_mode))?;
        appendBinU32LE(&out, _.max_concurrency)?;
        appendBinI64LE(&out, _.timeout_ms)?;
        appendBinSlice(&out, _.batch_id.asSlice())?;
        appendBinSlice(&out, _.rpc_token.asSlice())?;
        appendBinU32LE(&out, _.calls.items.len as u32)?;

        let i: usize = 0;
        while (i < _.calls.items.len) : (i += 1) {
            const c = &_.calls.items[i];
            appendBinU64LE(&out, c.seq)?;
            appendBinI64LE(&out, c.timeout_ms)?;
            appendBinSlice(&out, c.tool_name.asSlice())?;
            appendBinSlice(&out, c.args_json.asSlice())?;
            appendBinSlice(&out, c.rpc_token.asSlice())?;
        }
        return out;
    }

    /// Decodes a `"PTC1"` binary wire frame into a `PtcBatchRequest`.
    pub static fn decodeWire(alloc: std.mem.Allocator, raw: []const u8): PtcBatchRequest! {
        if (raw.len > PTC_MAX_RPC_REQUEST_BYTES) return PtcRpcError.RequestTooLarge;
        if (raw.len < 22) return PtcRpcError.InvalidWireFrame;
        if (!std.mem.eql(u8, raw[0..4], PTC_WIRE_MAGIC)) return PtcRpcError.InvalidWireFrame;

        let reader = PtcBinReader { data: raw, pos: 4 };
        const ver = reader.readU8()?;
        if (ver != PTC_WIRE_VERSION) return PtcRpcError.InvalidWireFrame;

        const mode = PtcDispatchMode.fromU8(reader.readU8()?)?;
        const max_conc = reader.readU32()?;
        const timeout_ms = reader.readI64()?;
        const batch_id = reader.readSlice()?;
        const rpc_token = reader.readSlice()?;
        const call_count = (reader.readU32()?) as usize;

        let batch = PtcBatchRequest.init(alloc, batch_id, rpc_token, mode, max_conc, timeout_ms)?;
        errdefer batch.deinit();

        let i: usize = 0;
        while (i < call_count) : (i += 1) {
            const seq = reader.readU64()?;
            const c_timeout = reader.readI64()?;
            const tool_name = reader.readSlice()?;
            const args_json = reader.readSlice()?;
            const c_token = reader.readSlice()?;
            let req = PtcRpcRequest.init(alloc, seq, tool_name, args_json, c_token, c_timeout)?;
            errdefer req.deinit();
            batch.calls.push(move req) catch return PtcRpcError.OutOfMemory;
        }
        return batch;
    }
}

pub struct PtcBatchResponse {
    pub batch_id: OwnedStr,
    pub responses: ManagedVec<PtcRpcResponse>,
    pub calls_executed: u32 = 0,
    pub calls_succeeded: u32 = 0,
    pub calls_failed: u32 = 0,
    pub calls_denied: u32 = 0,
    pub calls_timed_out: u32 = 0,
    pub waves_dispatched: u32 = 0,
    pub quota_exhausted: bool = false,
    pub batch_timed_out: bool = false,
    pub elapsed_ms: i64 = 0,
    active: bool = true,

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.responses.items.len) : (i += 1) {
                _.responses.items[i].deinit();
            }
            _.responses.deinit();
            _.batch_id.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn len(): usize { return _.responses.items.len; }

    /// Serializes the batch response into a `"PTC1"` response wire frame.
    pub fn encodeWire(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice(PTC_WIRE_MAGIC) catch return PtcRpcError.OutOfMemory;
        appendBinU8(&out, PTC_WIRE_VERSION)?;
        appendBinU8(&out, if (_.quota_exhausted) 1 else 0)?;
        appendBinU8(&out, if (_.batch_timed_out) 1 else 0)?;
        appendBinU32LE(&out, _.calls_executed)?;
        appendBinU32LE(&out, _.calls_succeeded)?;
        appendBinU32LE(&out, _.calls_failed)?;
        appendBinU32LE(&out, _.calls_denied)?;
        appendBinU32LE(&out, _.calls_timed_out)?;
        appendBinI64LE(&out, _.elapsed_ms)?;
        appendBinSlice(&out, _.batch_id.asSlice())?;
        appendBinU32LE(&out, _.responses.items.len as u32)?;

        let i: usize = 0;
        while (i < _.responses.items.len) : (i += 1) {
            const r = &_.responses.items[i];
            appendBinU64LE(&out, r.seq)?;
            appendBinU8(&out, @intFromEnum(r.status))?;
            appendBinU8(&out, if (r.stdout_truncated) 1 else 0)?;
            appendBinI64LE(&out, r.duration_ms)?;
            appendBinSlice(&out, r.tool_name.asSlice())?;
            appendBinSlice(&out, r.payload.asSlice())?;
            appendBinSlice(&out, r.error_msg.asSlice())?;
            appendBinSlice(&out, r.stdout_spill_path.asSlice())?;
        }
        return out;
    }
}

// ============================================================================
// 3. PTC RPC Executor (Auth, Allowlist, Quota, Timeout, Error Isolation, Waves)
// ============================================================================

pub struct PtcDispatchOutcome {
    pub status: PtcCallStatus = .Ok,
    pub duration_ms: i64 = 0,
}

/// Zero-anyopaque tool dispatch callback for `PtcRpcExecutor`.
/// Implementations write output into `out_payload` (on `.Ok`) or an error message
/// into `out_error` (on `.ToolError` / `.TimedOut`), isolating per-call failures.
pub type PtcToolDispatchFn = *const fn (
    handler_ctx: usize,
    tool_name: []const u8,
    args_json: []const u8,
    timeout_ms: i64,
    out_payload: *OwnedStr,
    out_error: *OwnedStr,
): PtcDispatchOutcome;

pub struct PtcCallLogEntry {
    pub seq: u64,
    pub tool_name: OwnedStr,
    pub status: PtcCallStatus,
    pub duration_ms: i64,
    pub error_summary: OwnedStr,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.tool_name.deinit();
            _.error_summary.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
}

pub struct PtcRpcExecutor {
    alloc: std.mem.Allocator,
    pub config: PtcRpcConfig,
    auth_token: OwnedStr,
    spill_dir_owned: OwnedStr,
    allowed_tools: ManagedStringMap<bool>,
    call_log: ManagedVec<PtcCallLogEntry>,
    first_quota_error: OwnedStr,
    in_flight_tool: OwnedStr,
    calls_used: u32 = 0,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        config: PtcRpcConfig,
        auth_token: []const u8,
    ): PtcRpcExecutor! {
        if (config.max_concurrency == 0) return PtcRpcError.InvalidConcurrency;
        if (config.max_stdout_bytes == 0) return PtcRpcError.InvalidBudget;
        let tk = dupStr(alloc, auth_token)?;
        errdefer tk.deinit();
        let sdir = dupStr(alloc, config.spill_dir)?;
        errdefer sdir.deinit();
        let qerr = OwnedStr.init(alloc);
        errdefer qerr.deinit();
        let inflight = OwnedStr.init(alloc);
        errdefer inflight.deinit();
        return PtcRpcExecutor {
            alloc: alloc,
            config: config,
            auth_token: move tk,
            spill_dir_owned: move sdir,
            allowed_tools: ManagedStringMap<bool>.init(alloc),
            call_log: ManagedVec<PtcCallLogEntry>.init(alloc),
            first_quota_error: move qerr,
            in_flight_tool: move inflight,
            calls_used: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.call_log.items.len) : (i += 1) {
                _.call_log.items[i].deinit();
            }
            _.call_log.deinit();
            _.allowed_tools.deinit();
            _.auth_token.deinit();
            _.spill_dir_owned.deinit();
            _.first_quota_error.deinit();
            _.in_flight_tool.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    pub fn allowTool(*_, tool_name: []const u8): void! {
        if (tool_name.len == 0) return PtcRpcError.EmptyToolName;
        _.allowed_tools.put(tool_name, true) catch return PtcRpcError.OutOfMemory;
    }

    pub fn allowTools(*_, names: []const []const u8): void! {
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            _.allowTool(names[i])?;
        }
    }

    pub fn isToolAllowed(tool_name: []const u8): bool {
        if (_.config.allow_all_tools) return true;
        return _.allowed_tools.contains(tool_name);
    }

    pub fn verifyToken(candidate: []const u8): bool {
        if (!_.config.require_auth_token) return true;
        return constantTimeTokenEq(_.auth_token.asSlice(), candidate);
    }

    pub fn callsUsed(): u32 { return _.calls_used; }

    pub fn remainingQuota(): u32 {
        if (_.calls_used >= _.config.max_tool_calls) return 0;
        return _.config.max_tool_calls - _.calls_used;
    }

    pub fn resetQuota(*_) {
        _.calls_used = 0;
        _.first_quota_error.clearRetainingCapacity();
    }

    pub fn callLogCount(): usize { return _.call_log.items.len; }
    pub fn firstQuotaErrorSlice(): []const u8 { return _.first_quota_error.asSlice(); }
    pub fn inFlightToolSlice(): []const u8 { return _.in_flight_tool.asSlice(); }

    fn makeRefusalResponse(
        *_,
        seq: u64,
        tool_name: []const u8,
        status: PtcCallStatus,
        msg: []const u8,
    ): PtcRpcResponse! {
        let tn = dupStr(_.alloc, tool_name)?;
        errdefer tn.deinit();
        let payload = OwnedStr.init(_.alloc);
        errdefer payload.deinit();
        let err_s = dupStr(_.alloc, msg)?;
        errdefer err_s.deinit();
        let spill = OwnedStr.init(_.alloc);
        errdefer spill.deinit();
        return PtcRpcResponse {
            seq: seq,
            tool_name: move tn,
            status: status,
            payload: move payload,
            error_msg: move err_s,
            duration_ms: 0,
            stdout_truncated: false,
            bytes_omitted: 0,
            stdout_spill_path: move spill,
            active: true,
        };
    }

    fn recordLog(*_, seq: u64, tool_name: []const u8, status: PtcCallStatus, duration_ms: i64, err_msg: []const u8): void! {
        let tn = dupStr(_.alloc, tool_name)?;
        errdefer tn.deinit();
        const capped_len = if (err_msg.len > 300) 300 else err_msg.len;
        let es = dupStr(_.alloc, err_msg[0..capped_len])?;
        errdefer es.deinit();
        let entry = PtcCallLogEntry {
            seq: seq,
            tool_name: move tn,
            status: status,
            duration_ms: duration_ms,
            error_summary: move es,
            active: true,
        };
        errdefer entry.deinit();
        _.call_log.push(move entry) catch return PtcRpcError.OutOfMemory;
    }

    /// Executes a single RPC call under auth, allowlist, quota, timeout, and 40/60
    /// stdout truncation/spill guardrails. Errors are isolated inside `PtcRpcResponse`.
    pub fn executeSingle(
        *_,
        req: *const PtcRpcRequest,
        handler_ctx: usize,
        dispatch_fn: PtcToolDispatchFn,
        remaining_batch_ms: i64,
    ): PtcRpcResponse! {
        const tname = req.tool_name.asSlice();

        if (!_.verifyToken(req.rpc_token.asSlice())) {
            return _.makeRefusalResponse(req.seq, tname, .Unauthorized, "Unauthorized RPC request");
        }
        if (!_.isToolAllowed(tname)) {
            return _.makeRefusalResponse(req.seq, tname, .Denied, "Tool is not allowed in PTC sandbox");
        }
        if (_.calls_used >= _.config.max_tool_calls) {
            if (_.first_quota_error.length() == 0) {
                appendStr(&_.first_quota_error, "Tool call quota reached for ")?;
                appendStr(&_.first_quota_error, tname)?;
            }
            return _.makeRefusalResponse(req.seq, tname, .QuotaExceeded, "Tool call quota exceeded");
        }
        if (remaining_batch_ms <= 0) {
            return _.makeRefusalResponse(req.seq, tname, .TimedOut, "Batch timeout budget exhausted");
        }

        let effective_timeout = if (req.timeout_ms > 0) req.timeout_ms else _.config.timeout_ms;
        if (effective_timeout > remaining_batch_ms) {
            effective_timeout = remaining_batch_ms;
        }

        _.in_flight_tool.clearRetainingCapacity();
        appendStr(&_.in_flight_tool, tname)?;

        let raw_payload = OwnedStr.init(_.alloc);
        errdefer raw_payload.deinit();
        let err_msg = OwnedStr.init(_.alloc);
        errdefer err_msg.deinit();

        const outcome = dispatch_fn(
            handler_ctx,
            tname,
            req.args_json.asSlice(),
            effective_timeout,
            &raw_payload,
            &err_msg,
        );

        _.calls_used += 1;
        _.in_flight_tool.clearRetainingCapacity();

        let final_status = outcome.status;
        if (final_status == .Ok && outcome.duration_ms > effective_timeout) {
            final_status = .TimedOut;
            if (err_msg.length() == 0) {
                appendStr(&err_msg, "Tool call exceeded per-call timeout")?;
            }
        }

        let final_payload = OwnedStr.init(_.alloc);
        errdefer final_payload.deinit();
        let spill_path = OwnedStr.init(_.alloc);
        errdefer spill_path.deinit();
        let truncated = false;
        let bytes_omitted: usize = 0;

        if (raw_payload.length() > _.config.max_stdout_bytes) {
            let trunc = truncateStdoutHeadTail(
                _.alloc,
                raw_payload.asSlice(),
                _.config.max_stdout_bytes,
                _.config.max_spilled_bytes,
                _.spill_dir_owned.asSlice(),
            )?;
            defer trunc.deinit();
            appendStr(&final_payload, trunc.asSlice())?;
            appendStr(&spill_path, trunc.spillPathSlice())?;
            truncated = trunc.truncated;
            bytes_omitted = trunc.bytes_omitted;
        } else {
            appendStr(&final_payload, raw_payload.asSlice())?;
        }

        raw_payload.deinit();

        _.recordLog(req.seq, tname, final_status, outcome.duration_ms, err_msg.asSlice())?;

        let tn = dupStr(_.alloc, tname)?;
        errdefer tn.deinit();
        return PtcRpcResponse {
            seq: req.seq,
            tool_name: move tn,
            status: final_status,
            payload: move final_payload,
            error_msg: move err_msg,
            duration_ms: outcome.duration_ms,
            stdout_truncated: truncated,
            bytes_omitted: bytes_omitted,
            stdout_spill_path: move spill_path,
            active: true,
        };
    }

    /// Executes a `PtcBatchRequest` in either `.Sequential` mode or bounded-concurrency
    /// `.Concurrent` wave mode, with per-call error isolation, quota caps, and batch timeout.
    pub fn executeBatch(
        *_,
        batch: *const PtcBatchRequest,
        handler_ctx: usize,
        dispatch_fn: PtcToolDispatchFn,
    ): PtcBatchResponse! {
        let bid = dupStr(_.alloc, batch.batch_id.asSlice())?;
        errdefer bid.deinit();

        let resp = PtcBatchResponse {
            batch_id: move bid,
            responses: ManagedVec<PtcRpcResponse>.init(_.alloc),
            active: true,
        };
        errdefer resp.deinit();

        const budget_ms = if (batch.timeout_ms > 0) batch.timeout_ms else _.config.timeout_ms;
        const wave_width: usize = if (batch.dispatch_mode == .Concurrent) (
            if (batch.max_concurrency > 0) (batch.max_concurrency as usize) else (_.config.max_concurrency as usize)
        ) else 1;

        let idx: usize = 0;
        let elapsed_ms: i64 = 0;
        const total_calls = batch.calls.items.len;

        while (idx < total_calls) {
            const wave_end = if (idx + wave_width < total_calls) (idx + wave_width) else total_calls;
            resp.waves_dispatched += 1;

            let wave_max_dur: i64 = 0;
            let wave_sum_dur: i64 = 0;
            let w: usize = idx;
            while (w < wave_end) : (w += 1) {
                const remaining = if (elapsed_ms < budget_ms) (budget_ms - elapsed_ms) else 0;
                if (remaining <= 0) {
                    resp.batch_timed_out = true;
                }
                let call_resp = _.executeSingle(&batch.calls.items[w], handler_ctx, dispatch_fn, remaining)?;
                errdefer call_resp.deinit();

                const d = call_resp.duration_ms;
                if (d > wave_max_dur) wave_max_dur = d;
                wave_sum_dur += d;

                switch (call_resp.status) {
                    .Ok => {
                        resp.calls_executed += 1;
                        resp.calls_succeeded += 1;
                    },
                    .ToolError => {
                        resp.calls_executed += 1;
                        resp.calls_failed += 1;
                    },
                    .Denied, .Unauthorized => {
                        resp.calls_denied += 1;
                    },
                    .QuotaExceeded => {
                        resp.calls_denied += 1;
                        resp.quota_exhausted = true;
                    },
                    .TimedOut => {
                        resp.calls_timed_out += 1;
                        if (remaining <= 0) resp.batch_timed_out = true;
                    },
                }

                resp.responses.push(move call_resp) catch return PtcRpcError.OutOfMemory;
            }

            // Concurrent wave advances wall clock by max(wave_durations); sequential by sum.
            elapsed_ms += if (batch.dispatch_mode == .Concurrent) wave_max_dur else wave_sum_dur;
            if (elapsed_ms >= budget_ms && wave_end < total_calls) {
                resp.batch_timed_out = true;
            }
            idx = wave_end;
        }

        resp.elapsed_ms = elapsed_ms;
        return resp;
    }
}
