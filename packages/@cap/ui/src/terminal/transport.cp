// Origin: Ported from _ref/blood/pkg/ui/terminal/transport.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure Safe CP non-blocking terminal transport layer: bounded 4 MiB `TxQueue`, WebSocket `/api/pty`
// & persistent-pty wire framing/URL/auth validation, transport vtable abstraction (zero `anyopaque`),
// in-memory `LoopbackTransport` for testing/embedding, `CaphostdRelayTransport` remote PTY/Relay
// framing adapter, and the `--demo` rich ANSI showcase generator.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { isValidUtf8 } from "cap:unicode";
import { GridSize, HostPlatform, PixelSize } from "./input.cp";

// ============================================================================
// Constants & Bounded 4 MiB Outbound FIFO (`TxQueue`)
// ============================================================================

/// Maximum buffered outbound bytes kept per transport before `enqueue` rejects (`WouldBlock`).
pub const TX_QUEUE_CAP_BYTES: u64 = 4_194_304;
/// Per-send deadline (in milliseconds) for remote PTY sends and resize requests.
pub const WS_SEND_TIMEOUT_MS: u64 = 250;
pub const WRITE_CHUNK_BYTES: usize = 65_536;
pub const RELAY_MAGIC: u16 = 0x4350; // "CP"
pub const RELAY_HEADER_LEN: usize = 8;
pub const RELAY_MAX_PAYLOAD: usize = 1_048_576;

/// Bounded FIFO byte buffer with amortized O(1) prefix compaction for non-blocking PTY writes.
pub struct TxQueue {
    buf: OwnedBytes,
    off: usize = 0,
    cap: usize = 4_194_304,

    static fn init(alloc: std.mem.Allocator): TxQueue {
        return TxQueue.withCap(alloc, TX_QUEUE_CAP_BYTES as usize);
    }

    static fn withCap(alloc: std.mem.Allocator, cap: usize): TxQueue {
        return TxQueue{ buf: OwnedBytes.init(alloc), off: 0, cap: cap };
    }

    ~init() {
        _.buf.~init();
    }

    fn pendingLen(): usize {
        const len = _.buf.length();
        return if (_.off >= len) 0 else (len - _.off);
    }

    fn isEmpty(): bool {
        return _.pendingLen() == 0;
    }

    fn pendingView(): []const u8 {
        const sl = _.buf.asSlice();
        return if (_.off >= sl.len) &.{} else sl[_.off..];
    }

    fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.off = 0;
    }

    fn compactNow(*_) {
        const len = _.buf.length();
        if (_.off == 0) return;
        if (_.off >= len) {
            _.buf.clearRetainingCapacity();
            _.off = 0;
            return;
        }
        const rem = len - _.off;
        let mut_sl = _.buf.asMutSlice();
        let i: usize = 0;
        while (i < rem) : (i += 1) {
            mut_sl[i] = mut_sl[_.off + i];
        }
        _.buf.truncate(rem);
        _.off = 0;
    }

    /// Appends `data` if `pendingLen() + data.len <= cap`, compacting consumed prefix bytes
    /// when needed. Returns `false` without mutating the queue on overflow.
    fn enqueue(*_, data: []const u8): bool ! RaiiColError {
        const pending = _.pendingLen();
        if (pending > _.cap || data.len > _.cap - pending) return false;
        if (data.len == 0) return true;
        const total_len = _.buf.length();
        if (_.off > 0 && (_.off >= pending || total_len > _.cap || data.len > _.cap - total_len)) {
            _.compactNow();
        }
        _.buf.appendSlice(data)?;
        return true;
    }

    /// Advances the read cursor by up to `n` bytes, compacting when drained or >= 50% consumed.
    fn consume(*_, n: usize) {
        const pending = _.pendingLen();
        const take = if (n >= pending) pending else n;
        _.off += take;
        const len = _.buf.length();
        if (_.off >= len || (len - _.off) <= _.off) {
            _.compactNow();
        }
    }

    /// Drains up to `max_bytes` into `out` and advances the queue cursor.
    fn drainInto(*_, max_bytes: usize, out: *OwnedBytes): usize ! RaiiColError {
        const view = _.pendingView();
        const take = if (view.len > max_bytes) max_bytes else view.len;
        if (take == 0) return 0;
        out.appendSlice(view[0..take])?;
        _.consume(take);
        return take;
    }
}

// ============================================================================
// Endpoint, PollRead, WebSocket Framing, URL Mapping & Auth Header Validation
// ============================================================================

pub enum EndpointKind: u8 {
    Local = 0,
    WebSocket = 1,
    CaphostdRelay = 2,
    Loopback = 3,
}

pub enum PollReadKind: u8 {
    Ready = 0,
    Pending = 1,
    Eof = 2,
}

pub struct PollRead {
    kind: PollReadKind = PollReadKind.Pending,
    bytes: usize = 0,

    static fn ready(n: usize): PollRead { return PollRead{ kind: PollReadKind.Ready, bytes: n }; }
    static fn pending(): PollRead { return PollRead{ kind: PollReadKind.Pending, bytes: 0 }; }
    static fn eof(): PollRead { return PollRead{ kind: PollReadKind.Eof, bytes: 0 }; }

    fn eql(other: PollRead): bool { return _.kind == other.kind && _.bytes == other.bytes; }
}

pub enum WsFraming: u8 {
    LegacyPty = 0,
    PersistentPty = 1,
}

pub enum WsFrameKind: u8 {
    Text = 0,
    Binary = 1,
    Ping = 2,
    Pong = 3,
    Closed = 4,
}

pub enum WsIncomingKind: u8 {
    Output = 0,
    Cursor = 1,
    ControlIgnored = 2,
    Closed = 3,
    Ignored = 4,
}

/// Decoded event received from a remote PTY WebSocket.
pub struct WsIncoming {
    kind: WsIncomingKind = WsIncomingKind.Ignored,
    output: OwnedBytes,
    cursor: u64 = 0,
    close_code: u16 = 1000,

    static fn outputBytes(alloc: std.mem.Allocator, data: []const u8): WsIncoming ! RaiiColError {
        return WsIncoming{ kind: WsIncomingKind.Output, output: OwnedBytes.fromSlice(alloc, data)? };
    }

    static fn cursorVal(alloc: std.mem.Allocator, c: u64): WsIncoming {
        return WsIncoming{ kind: WsIncomingKind.Cursor, output: OwnedBytes.init(alloc), cursor: c };
    }

    static fn controlIgnored(alloc: std.mem.Allocator): WsIncoming {
        return WsIncoming{ kind: WsIncomingKind.ControlIgnored, output: OwnedBytes.init(alloc) };
    }

    static fn closed(alloc: std.mem.Allocator, code: u16): WsIncoming {
        return WsIncoming{ kind: WsIncomingKind.Closed, output: OwnedBytes.init(alloc), close_code: code };
    }

    static fn ignored(alloc: std.mem.Allocator): WsIncoming {
        return WsIncoming{ kind: WsIncomingKind.Ignored, output: OwnedBytes.init(alloc) };
    }

    ~init() {
        _.output.~init();
    }
}

pub err TransportError {
    OutOfMemory,
    WouldBlock,
    Closed,
    InvalidHeader,
    InvalidFrame,
    InvalidUrl,
}

/// Clamps `timeout_ms` to at least `1 ms` so poll deadlines never expire before reading.
pub fn wsEffectivePollMs(timeout_ms: u64): u64 {
    return if (timeout_ms == 0) 1 else timeout_ms;
}

/// Encodes JSON body for `PUT /api/pty/:ptyID`: `{"size":{"rows":R,"cols":C}}`.
pub fn encodePtyResizeJson(alloc: std.mem.Allocator, size: GridSize): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    const rows: u64 = if (size.rows == 0) 1 else size.rows;
    const cols: u64 = if (size.cols == 0) 1 else size.cols;
    out.appendFmt("{{\"size\":{{\"rows\":{d},\"cols\":{d}}}}}", .{ rows, cols })?;
    ok = true;
    return out;
}

fn asciiLower(b: u8): u8 { return if (b >= 65 && b <= 90) (b + 32) else b; }

fn hexNib(b: u8): u8? {
    if (b >= 48 && b <= 57) return b - 48;
    if (b >= 65 && b <= 70) return (b - 65) + 10;
    if (b >= 97 && b <= 102) return (b - 97) + 10;
    return null;
}

fn isConnectParamKey(alloc: std.mem.Allocator, key: []const u8): bool ! RaiiColError {
    let decoded = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < key.len) {
        const b = key[i];
        let raw = b;
        if (b == 37 && i + 2 < key.len) {
            if (hi := hexNib(key[i + 1])) {
                if (lo := hexNib(key[i + 2])) {
                    raw = (hi << 4) | lo;
                    i += 3;
                    decoded.appendByte(asciiLower(raw))?;
                    continue;
                }
            }
        }
        i += 1;
        decoded.appendByte(asciiLower(raw))?;
    }
    const v = decoded.asSlice();
    return std.mem.eql(u8, v, "cursor") || std.mem.eql(u8, v, "ticket") || std.mem.eql(u8, v, "token");
}

fn stripConnectQuery(alloc: std.mem.Allocator, query: []const u8): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    let start: usize = 0;
    while (start < query.len) {
        let end = start;
        while (end < query.len && query[end] != 38) : (end += 1) {}
        if (end > start) {
            let eq = start;
            while (eq < end && query[eq] != 61) : (eq += 1) {}
            const drop_param = isConnectParamKey(alloc, query[start..eq])?;
            if (!drop_param) {
                if (!out.isEmpty()) out.appendByte(38)?;
                out.appendSlice(query[start..end])?;
            }
        }
        start = if (end < query.len) (end + 1) else query.len;
    }
    ok = true;
    return out;
}

struct ParsedWsUrl {
    is_tls: bool = false,
    host_start: usize = 0,
    host_end: usize = 0,
    base_start: usize = 0,
    base_end: usize = 0,
    query_start: usize = 0,
    query_end: usize = 0,
    framing: WsFraming = WsFraming.LegacyPty,
}

fn parsePtyWsUrl(ws_url: []const u8): ParsedWsUrl? {
    let is_tls = false;
    let after_scheme: usize = 0;
    if (ws_url.len >= 6 && std.mem.eql(u8, ws_url[0..6], "wss://")) {
        is_tls = true;
        after_scheme = 6;
    } else if (ws_url.len >= 5 && std.mem.eql(u8, ws_url[0..5], "ws://")) {
        is_tls = false;
        after_scheme = 5;
    } else {
        return null;
    }
    let path_start = after_scheme;
    while (path_start < ws_url.len && ws_url[path_start] != 47 && ws_url[path_start] != 63) : (path_start += 1) {}
    if (path_start <= after_scheme || path_start >= ws_url.len || ws_url[path_start] != 47) return null;

    let q_idx = path_start;
    while (q_idx < ws_url.len && ws_url[q_idx] != 63) : (q_idx += 1) {}
    const path = ws_url[path_start..q_idx];
    if (!std.mem.endsWith(u8, path, "/connect")) return null;
    const base_len = path.len - 8;
    if (base_len == 0) return null;
    const base = path[0..base_len];

    let slash = base_len;
    while (slash > 0 && base[slash - 1] != 47) : (slash -= 1) {}
    if (slash == 0 || slash >= base_len) return null;
    const prefix = base[0..slash];
    let framing = WsFraming.LegacyPty;
    if (std.mem.endsWith(u8, prefix, "/persistent-pty/")) {
        framing = WsFraming.PersistentPty;
    } else if (std.mem.endsWith(u8, prefix, "/pty/")) {
        framing = WsFraming.LegacyPty;
    } else {
        return null;
    }
    return ParsedWsUrl{
        is_tls: is_tls,
        host_start: after_scheme,
        host_end: path_start,
        base_start: path_start,
        base_end: path_start + base_len,
        query_start: if (q_idx < ws_url.len) (q_idx + 1) else ws_url.len,
        query_end: ws_url.len,
        framing: framing,
    };
}

/// Infers `WsFraming` from a remote PTY WebSocket URL (`/persistent-pty/:id/connect` -> `PersistentPty`).
pub fn wsFramingForUrl(ws_url: []const u8): WsFraming {
    if (p := parsePtyWsUrl(ws_url)) return p.framing;
    return WsFraming.LegacyPty;
}

/// Maps `ws(s)://.../pty/<id>/connect?...` to `http(s)://.../pty/<id>?...`, stripping `cursor`/`ticket`/`token`.
pub fn ptyUpdateUrlFromWs(alloc: std.mem.Allocator, ws_url: []const u8): (OwnedBytes?) ! RaiiColError {
    const parsed = parsePtyWsUrl(ws_url) ?? return null;
    let filtered_q = stripConnectQuery(alloc, ws_url[parsed.query_start..parsed.query_end])?;
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    if (parsed.is_tls) out.appendSlice("https://")? else out.appendSlice("http://")?;
    out.appendSlice(ws_url[parsed.host_start..parsed.host_end])?;
    out.appendSlice(ws_url[parsed.base_start..parsed.base_end])?;
    if (!filtered_q.isEmpty()) {
        out.appendByte(63)?;
        out.appendSlice(filtered_q.asSlice())?;
    }
    ok = true;
    return out;
}

/// Validates an outbound `Authorization` header value without echoing any secret bytes.
pub fn validateAuthHeader(value: []const u8): void ! TransportError {
    if (value.len == 0) return TransportError.InvalidHeader;
    const first = value[0];
    const last = value[value.len - 1];
    if (first == 0x20 || first == 0x09 || last == 0x20 || last == 0x09) {
        return TransportError.InvalidHeader;
    }
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const b = value[i];
        if ((b <= 0x08) || (b >= 0x0A && b <= 0x1F) || b == 0x7F) {
            return TransportError.InvalidHeader;
        }
    }
}

fn findJsonU64Field(payload: []const u8, key: []const u8): u64? {
    if (payload.len < key.len + 4) return null;
    let i: usize = 0;
    while (i + key.len + 2 < payload.len) : (i += 1) {
        if (payload[i] == 34 && std.mem.eql(u8, payload[i + 1..i + 1 + key.len], key)
            && payload[i + 1 + key.len] == 34) {
            let p = i + 2 + key.len;
            while (p < payload.len && (payload[p] == 32 || payload[p] == 9 || payload[p] == 10 || payload[p] == 13)) : (p += 1) {}
            if (p >= payload.len || payload[p] != 58) continue;
            p += 1;
            while (p < payload.len && (payload[p] == 32 || payload[p] == 9 || payload[p] == 10 || payload[p] == 13)) : (p += 1) {}
            if (p >= payload.len || payload[p] < 48 || payload[p] > 57) return null;
            let val: u64 = 0;
            let digits: usize = 0;
            while (p < payload.len && payload[p] >= 48 && payload[p] <= 57) : (p += 1) {
                digits += 1;
                if (digits > 19) return null;
                val = val * 10 + ((payload[p] - 48) as u64);
            }
            return val;
        }
    }
    return null;
}

fn hasJsonStringField(payload: []const u8, key: []const u8, expected: []const u8): bool {
    let i: usize = 0;
    while (i + key.len + 2 < payload.len) : (i += 1) {
        if (payload[i] == 34 && std.mem.eql(u8, payload[i + 1..i + 1 + key.len], key)
            && payload[i + 1 + key.len] == 34) {
            let p = i + 2 + key.len;
            while (p < payload.len && (payload[p] == 32 || payload[p] == 9)) : (p += 1) {}
            if (p >= payload.len || payload[p] != 58) continue;
            p += 1;
            while (p < payload.len && (payload[p] == 32 || payload[p] == 9)) : (p += 1) {}
            if (p >= payload.len || payload[p] != 34) return false;
            p += 1;
            if (p + expected.len < payload.len
                && std.mem.eql(u8, payload[p..p + expected.len], expected)
                && payload[p + expected.len] == 34) {
                return true;
            }
            return false;
        }
    }
    return false;
}

/// Decodes one WebSocket data frame using `framing` (`LegacyPty` or `PersistentPty`).
pub fn decodeWsMessageFramed(
    alloc: std.mem.Allocator,
    framing: WsFraming,
    kind: WsFrameKind,
    payload: []const u8,
): WsIncoming ! RaiiColError {
    if (kind == WsFrameKind.Closed) return WsIncoming.closed(alloc, 1000);
    if (kind == WsFrameKind.Ping || kind == WsFrameKind.Pong) return WsIncoming.ignored(alloc);
    if (framing == WsFraming.LegacyPty) {
        if (kind == WsFrameKind.Binary) {
            if (payload.len >= 1 && payload[0] == 0) {
                if (c := findJsonU64Field(payload[1..], "cursor")) {
                    return WsIncoming.cursorVal(alloc, c);
                }
                return WsIncoming.controlIgnored(alloc);
            }
            return WsIncoming.outputBytes(alloc, payload);
        }
        return WsIncoming.outputBytes(alloc, payload);
    }
    // PersistentPty: all binary frames are raw PTY output; text frames are JSON control messages.
    if (kind == WsFrameKind.Binary) {
        return WsIncoming.outputBytes(alloc, payload);
    }
    if (hasJsonStringField(payload, "type", "replay_complete")) {
        if (c := findJsonU64Field(payload, "endOffset")) {
            return WsIncoming.cursorVal(alloc, c);
        }
    }
    return WsIncoming.controlIgnored(alloc);
}

pub fn decodeWsMessage(alloc: std.mem.Allocator, kind: WsFrameKind, payload: []const u8): WsIncoming ! RaiiColError {
    return decodeWsMessageFramed(alloc, WsFraming.LegacyPty, kind, payload);
}

// ============================================================================
// Non-Blocking Byte Stream Transport VTable (Zero `anyopaque`, Safe `usize` Handle)
// ============================================================================

pub type PollReadFn = fn (handle: usize, out: *OwnedBytes) TransportError!PollRead;
pub type SendFn = fn (handle: usize, data: []const u8) TransportError!usize;
pub type FlushTxFn = fn (handle: usize) TransportError!usize;
pub type ResizeFn = fn (handle: usize, size: GridSize, pixels: PixelSize?) TransportError!void;
pub type HasPendingTxFn = fn (handle: usize) bool;
pub type IsEofFn = fn (handle: usize) bool;
pub type CloseFn = fn (handle: usize) void;

/// Function-pointer vtable for plugging any non-blocking PTY/Relay/Loopback transport into a pane.
pub struct TransportVTable {
    poll_read: PollReadFn,
    send: SendFn,
    flush_tx: FlushTxFn,
    resize: ResizeFn,
    has_pending_tx: HasPendingTxFn,
    is_eof: IsEofFn,
    close: CloseFn,
}

/// Non-owning handle + vtable wrapper for uniform non-blocking byte stream I/O (zero `anyopaque`).
pub struct ByteTransport {
    handle: usize = 0,
    vtable: TransportVTable,

    fn pollRead(out: *OwnedBytes): PollRead ! TransportError {
        return _.vtable.poll_read(_.handle, out);
    }

    fn send(data: []const u8): usize ! TransportError {
        return _.vtable.send(_.handle, data);
    }

    fn flushTx(): usize ! TransportError {
        return _.vtable.flush_tx(_.handle);
    }

    fn resize(size: GridSize, pixels: PixelSize?): void ! TransportError {
        return _.vtable.resize(_.handle, size, pixels);
    }

    fn hasPendingTx(): bool {
        return _.vtable.has_pending_tx(_.handle);
    }

    fn isEof(): bool {
        return _.vtable.is_eof(_.handle);
    }

    fn close() {
        _.vtable.close(_.handle);
    }
}

// ============================================================================
// In-Memory Loopback Transport (Bidirectional Non-Blocking Pipe + Backpressure)
// ============================================================================

/// Resize event recorded by `LoopbackTransport` for verification and replay.
pub struct RecordedResize {
    size: GridSize = GridSize{},
    pixels: PixelSize? = null,
}

/// Pure Safe CP in-memory bidirectional non-blocking terminal transport.
/// Supports host-side `send`/`flushTx`/`pollRead`/`resize` and remote-side `injectOutput`/
/// `takeHostInput`, optional automatic echo, simulated max-write-per-flush backpressure, and EOF.
pub struct LoopbackTransport {
    tx: TxQueue,
    rx: TxQueue,
    remote_inbox: TxQueue,
    resize_log: ManagedVec<RecordedResize>,
    max_flush_bytes: usize = WRITE_CHUNK_BYTES,
    echo_enabled: bool = false,
    eof: bool = false,
    closed: bool = false,
    current_size: GridSize = GridSize{},

    static fn init(alloc: std.mem.Allocator, size: GridSize): LoopbackTransport {
        return LoopbackTransport{
            tx: TxQueue.init(alloc),
            rx: TxQueue.init(alloc),
            remote_inbox: TxQueue.init(alloc),
            resize_log: ManagedVec<RecordedResize>.init(alloc),
            current_size: size,
        };
    }

    ~init() {
        _.tx.~init();
        _.rx.~init();
        _.remote_inbox.~init();
        _.resize_log.~init();
    }

    fn setEcho(*_, enabled: bool) { _.echo_enabled = enabled; }
    fn setMaxFlushBytes(*_, cap: usize) { _.max_flush_bytes = if (cap == 0) 1 else cap; }
    fn setEof(*_) { _.eof = true; }
    fn isEof(): bool { return (_.eof || _.closed) && _.rx.isEmpty(); }
    fn hasPendingTx(): bool { return !_.tx.isEmpty(); }
    fn pendingTxLen(): usize { return _.tx.pendingLen(); }
    fn resizeCount(): usize { return _.resize_log.length(); }

    /// Remote side injects terminal output bytes (e.g. shell stdout) to be read via `pollRead`.
    fn injectOutput(*_, bytes: []const u8): bool ! RaiiColError {
        if (_.closed) return false;
        return _.rx.enqueue(bytes);
    }

    /// Remote side drains bytes sent by the terminal host via `send` / `flushTx`.
    fn takeHostInput(*_, out: *OwnedBytes): usize ! RaiiColError {
        return _.remote_inbox.drainInto(WRITE_CHUNK_BYTES, out);
    }

    /// Host side polls for available terminal output bytes without blocking.
    fn pollRead(*_, out: *OwnedBytes): PollRead ! TransportError {
        if (_.rx.isEmpty()) {
            if (_.eof || _.closed) return PollRead.eof();
            return PollRead.pending();
        }
        const n = _.rx.drainInto(WRITE_CHUNK_BYTES, out) catch return TransportError.OutOfMemory;
        return PollRead.ready(n);
    }

    /// Host side enqueues stdin bytes and performs one non-blocking flush up to `max_flush_bytes`.
    fn send(*_, data: []const u8): usize ! TransportError {
        if (_.closed) return TransportError.Closed;
        if (data.len > 0) {
            const ok = _.tx.enqueue(data) catch return TransportError.OutOfMemory;
            if (!ok) return TransportError.WouldBlock;
        }
        return _.flushTx();
    }

    /// Drains up to `max_flush_bytes` from outbound `tx` into `remote_inbox` (and optionally `rx` when echoing).
    fn flushTx(*_): usize ! TransportError {
        if (_.closed) return TransportError.Closed;
        if (_.tx.isEmpty()) return 0;
        const view = _.tx.pendingView();
        const take = if (view.len > _.max_flush_bytes) _.max_flush_bytes else view.len;
        const slice = view[0..take];
        const ok_in = _.remote_inbox.enqueue(slice) catch return TransportError.OutOfMemory;
        if (!ok_in) return 0;
        if (_.echo_enabled) {
            * = _.rx.enqueue(slice) catch return TransportError.OutOfMemory;
        }
        _.tx.consume(take);
        return take;
    }

    fn resize(*_, size: GridSize, pixels: PixelSize?): void ! TransportError {
        if (_.closed) return TransportError.Closed;
        _.current_size = size;
        _.resize_log.push(RecordedResize{ size: size, pixels: pixels }) catch return TransportError.OutOfMemory;
    }

    fn close(*_) {
        _.closed = true;
        _.eof = true;
    }
}

// ============================================================================
// `caphostd` Remote PTY / Relay Framing Adapter
// ============================================================================

/// Wire frame types for the `caphostd` remote PTY/Relay protocol.
/// Binary header layout (8 bytes, big-endian):
/// `[0..2] magic = 0x4350 ("CP")`, `[2] kind`, `[3] flags`, `[4..8] payload_len (u32 BE)`
pub enum RelayFrameKind: u8 {
    Stdin = 1,
    Stdout = 2,
    Resize = 3,
    Cursor = 4,
    Heartbeat = 5,
    Control = 6,
    Close = 7,
}

/// Decoded `caphostd` Relay frame.
pub struct RelayFrame {
    kind: RelayFrameKind = RelayFrameKind.Stdout,
    flags: u8 = 0,
    payload: OwnedBytes,

    static fn init(alloc: std.mem.Allocator, kind: RelayFrameKind, flags: u8, data: []const u8): RelayFrame ! RaiiColError {
        return RelayFrame{ kind: kind, flags: flags, payload: OwnedBytes.fromSlice(alloc, data)? };
    }

    ~init() {
        _.payload.~init();
    }
}

/// Encodes one `caphostd` Relay frame into `out`.
pub fn encodeRelayFrame(kind: RelayFrameKind, flags: u8, payload: []const u8, out: *OwnedBytes): void ! TransportError {
    if (payload.len > RELAY_MAX_PAYLOAD) return TransportError.InvalidFrame;
    const len32: u32 = payload.len as u32;
    let hdr: [8]u8 = [
        ((RELAY_MAGIC >> 8) & 0xFF) as u8,
        (RELAY_MAGIC & 0xFF) as u8,
        (@intFromEnum(kind)) as u8,
        flags,
        ((len32 >> 24) & 0xFF) as u8,
        ((len32 >> 16) & 0xFF) as u8,
        ((len32 >> 8) & 0xFF) as u8,
        (len32 & 0xFF) as u8,
    ];
    out.appendSlice(hdr[0..8]) catch return TransportError.OutOfMemory;
    if (payload.len > 0) {
        out.appendSlice(payload) catch return TransportError.OutOfMemory;
    }
}

fn relayKindFromU8(b: u8): RelayFrameKind? {
    if (b == 1) return RelayFrameKind.Stdin;
    if (b == 2) return RelayFrameKind.Stdout;
    if (b == 3) return RelayFrameKind.Resize;
    if (b == 4) return RelayFrameKind.Cursor;
    if (b == 5) return RelayFrameKind.Heartbeat;
    if (b == 6) return RelayFrameKind.Control;
    if (b == 7) return RelayFrameKind.Close;
    return null;
}

/// Pure sans-I/O `caphostd` Relay/PTY framing adapter.
/// Stages outbound framed packets in `wire_tx`, parses arbitrary streaming inbound byte chunks
/// from `feedWireBytes`, tracks absolute replay `last_cursor`, and exposes decoded PTY stdout
/// bytes via `pollRead` with zero OS/socket syscalls inside `@cap/ui`.
pub struct CaphostdRelayTransport {
    session_id: OwnedBytes,
    framing: WsFraming = WsFraming.PersistentPty,
    wire_tx: TxQueue,
    wire_rx_buf: TxQueue,
    stdout_rx: TxQueue,
    last_cursor: u64? = null,
    heartbeats_seen: u64 = 0,
    closed: bool = false,
    eof: bool = false,

    static fn init(alloc: std.mem.Allocator, session_id: []const u8, framing: WsFraming): CaphostdRelayTransport ! RaiiColError {
        return CaphostdRelayTransport{
            session_id: OwnedBytes.fromSlice(alloc, session_id)?,
            framing: framing,
            wire_tx: TxQueue.init(alloc),
            wire_rx_buf: TxQueue.init(alloc),
            stdout_rx: TxQueue.init(alloc),
        };
    }

    ~init() {
        _.session_id.~init();
        _.wire_tx.~init();
        _.wire_rx_buf.~init();
        _.stdout_rx.~init();
    }

    fn sessionId(): []const u8 { return _.session_id.asSlice(); }
    fn lastCursor(): u64? { return _.last_cursor; }
    fn isClosed(): bool { return _.closed; }
    fn isEof(): bool { return (_.eof || _.closed) && _.stdout_rx.isEmpty(); }
    fn hasPendingWireTx(): bool { return !_.wire_tx.isEmpty(); }

    /// Enqueues raw PTY stdin bytes framed as a `RelayFrameKind.Stdin` wire packet.
    fn sendInput(*_, data: []const u8): usize ! TransportError {
        if (_.closed) return TransportError.Closed;
        if (data.len == 0) return 0;
        let pkt = OwnedBytes.init(_.wire_tx.buf.alloc);
        const flags: u8 = if (isValidUtf8(data)) 1 else 0;
        encodeRelayFrame(RelayFrameKind.Stdin, flags, data, *pkt)?;
        const ok = _.wire_tx.enqueue(pkt.asSlice()) catch return TransportError.OutOfMemory;
        if (!ok) return TransportError.WouldBlock;
        return data.len;
    }

    /// Enqueues a JSON resize payload framed as `RelayFrameKind.Resize`.
    fn sendResize(*_, size: GridSize): void ! TransportError {
        if (_.closed) return TransportError.Closed;
        let json = encodePtyResizeJson(_.wire_tx.buf.alloc, size) catch return TransportError.OutOfMemory;
        let pkt = OwnedBytes.init(_.wire_tx.buf.alloc);
        encodeRelayFrame(RelayFrameKind.Resize, 0, json.asSlice(), *pkt)?;
        const ok = _.wire_tx.enqueue(pkt.asSlice()) catch return TransportError.OutOfMemory;
        if (!ok) return TransportError.WouldBlock;
    }

    /// Enqueues a graceful `RelayFrameKind.Close` frame and marks the session closed.
    fn sendClose(*_): void ! TransportError {
        if (_.closed) return;
        let pkt = OwnedBytes.init(_.wire_tx.buf.alloc);
        encodeRelayFrame(RelayFrameKind.Close, 0, &.{}, *pkt)?;
        * = _.wire_tx.enqueue(pkt.asSlice()) catch return TransportError.OutOfMemory;
        _.closed = true;
    }

    /// Drains encoded wire packets for the host network pump to write onto the relay socket.
    fn drainWireTx(*_, max_bytes: usize, out: *OwnedBytes): usize ! RaiiColError {
        return _.wire_tx.drainInto(max_bytes, out);
    }

    /// Feeds raw bytes received from the `caphostd` relay socket, decoding all complete frames.
    fn feedWireBytes(*_, raw_bytes: []const u8): usize ! TransportError {
        if (raw_bytes.len > 0) {
            const ok = _.wire_rx_buf.enqueue(raw_bytes) catch return TransportError.OutOfMemory;
            if (!ok) return TransportError.WouldBlock;
        }
        let frames_decoded: usize = 0;
        while (_.wire_rx_buf.pendingLen() >= RELAY_HEADER_LEN) {
            const view = _.wire_rx_buf.pendingView();
            const magic: u16 = ((view[0] as u16) << 8) | (view[1] as u16);
            if (magic != RELAY_MAGIC) return TransportError.InvalidFrame;
            const kind = relayKindFromU8(view[2]) ?? return TransportError.InvalidFrame;
            const plen: usize = (((view[4] as u32) << 24)
                | ((view[5] as u32) << 16)
                | ((view[6] as u32) << 8)
                | (view[7] as u32)) as usize;
            if (plen > RELAY_MAX_PAYLOAD) return TransportError.InvalidFrame;
            if (view.len < RELAY_HEADER_LEN + plen) break;
            const payload = view[RELAY_HEADER_LEN..RELAY_HEADER_LEN + plen];
            switch (kind) {
                .Stdout => {
                    if (payload.len > 0) {
                        const ok = _.stdout_rx.enqueue(payload) catch return TransportError.OutOfMemory;
                        if (!ok) return TransportError.WouldBlock;
                    }
                },
                .Cursor => {
                    if (payload.len == 8) {
                        let c: u64 = 0;
                        let bi: usize = 0;
                        while (bi < 8) : (bi += 1) {
                            c = (c << 8) | (payload[bi] as u64);
                        }
                        _.last_cursor = c;
                    } else if (c := findJsonU64Field(payload, "cursor")) {
                        _.last_cursor = c;
                    } else if (c := findJsonU64Field(payload, "endOffset")) {
                        _.last_cursor = c;
                    }
                },
                .Heartbeat => { _.heartbeats_seen += 1; },
                .Close => { _.eof = true; _.closed = true; },
                .Stdin, .Resize, .Control => {},
            }
            _.wire_rx_buf.consume(RELAY_HEADER_LEN + plen);
            frames_decoded += 1;
        }
        return frames_decoded;
    }

    /// Polls decoded PTY stdout bytes for the terminal emulator `feed()`.
    fn pollRead(*_, out: *OwnedBytes): PollRead ! TransportError {
        if (_.stdout_rx.isEmpty()) {
            if (_.eof || _.closed) return PollRead.eof();
            return PollRead.pending();
        }
        const n = _.stdout_rx.drainInto(WRITE_CHUNK_BYTES, out) catch return TransportError.OutOfMemory;
        return PollRead.ready(n);
    }
}

// ============================================================================
// Rich ANSI Showcase Stream (`buildDemoSample`)
// ============================================================================

fn demoFooter(platform: HostPlatform): string {
    if (platform == HostPlatform.MacOs) {
        return "  Cmd+F find · Cmd+C copy · Cmd+V paste · Cmd+Up/Down prompts · Shift+drag select";
    }
    return "  Ctrl+Shift+F find · Ctrl+Shift+C copy · Ctrl+Shift+V paste\r\n  Ctrl+Shift+Up/Down prompts · Shift+drag select";
}

/// Builds the rich ANSI showcase stream covering box drawing, truecolor gradients, ANSI 16,
/// text attributes, underline styles, Braille sparklines, Powerline, CJK/emoji, OSC-8 & plain links,
/// and OSC-133 prompt marks.
pub fn buildDemoSample(alloc: std.mem.Allocator): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    out.reserve(4096)?;
    out.appendSlice("\x1b]2;CapCode Terminal Demo\x07")?;
    out.appendSlice("\x1b]133;A\x07")?;
    out.appendSlice("\x1b[34m╭──────────────────────────────────────────────────────────────────────╮\x1b[0m\r\n")?;
    out.appendSlice("\x1b[34m│\x1b[0m  \x1b[1mCapCode Terminal\x1b[0m \x1b[2m· @cap/ui/terminal · Pure Safe CP VT500\x1b[0m          \x1b[34m│\x1b[0m\r\n")?;
    out.appendSlice("\x1b[34m╰──────────────────────────────────────────────────────────────────────╯\x1b[0m\r\n\r\n")?;

    out.appendSlice("\n\n\n\x1b[3A  Truecolor  ")?;
    let i: u64 = 0;
    while (i < 48) : (i += 1) {
        const r: u64 = (i * 255) / 47;
        const g: u64 = 90 + ((47 - i) * 140) / 47;
        const b: u64 = 255 - (i * 200) / 47;
        out.appendFmt("\x1b[48;2;{d};{d};{d}m ", .{ r, g, b })?;
    }
    out.appendSlice("\x1b[0m\r\n")?;

    out.appendSlice("\n\n\n\x1b[3A  ANSI 16    ")?;
    let c: u64 = 0;
    while (c < 8) : (c += 1) {
        out.appendFmt("\x1b[4{d}m   ", .{c})?;
    }
    let bi: u64 = 0;
    while (bi < 8) : (bi += 1) {
        out.appendFmt("\x1b[10{d}m   ", .{bi})?;
    }
    out.appendSlice("\x1b[0m\r\n\r\n")?;

    out.appendSlice("  Styles     \x1b[1mBold\x1b[0m  \x1b[3mItalic\x1b[0m  \x1b[2mDim\x1b[0m  \x1b[9mStrike\x1b[0m  \x1b[7m Reverse \x1b[0m\r\n")?;
    out.appendSlice("  Underlines \x1b[4:1mSingle\x1b[0m  \x1b[4:2mDouble\x1b[0m  \x1b[4:3;58;5;1mCurly\x1b[0m  \x1b[4:4;58;5;4mDotted\x1b[0m  \x1b[4:5;58;5;3mDashed\x1b[0m\r\n\r\n")?;
    out.appendSlice("  Sparkline  \x1b[36m⣀⣤⣶⣿⣶⣤⣀\x1b[32m⢀⣠⣴⣾⣷⣦⣄⡀\x1b[33m⣀⣤⣶⣿⣷⣶⣤⣀\x1b[0m  ▁▂▃▄▅▆▇█\r\n\r\n")?;
    out.appendSlice("  Unicode    日本語  终端  터미널  ·  🚀\r\n")?;
    out.appendSlice("  Links      \x1b]8;;https://opencode.ai\x1b\\\x1b[34;4mOpenCode\x1b[0m\x1b]8;;\x1b\\  ·  https://github.com/anomalyco/blood  ·  src/terminal/sessionCore.cp:42:5\r\n\r\n")?;
    out.appendSlice("\x1b]133;A\x07\x1b[32m❯\x1b[0m \x1b[1mcap run testCapUiTerminalCore.cp\x1b[0m\r\n\x1b]133;D;0\x07\r\n\x1b[2m")?;
    out.appendSlice(demoFooter(HostPlatform.current()))?;
    out.appendSlice("\x1b[0m")?;
    ok = true;
    return out;
}
