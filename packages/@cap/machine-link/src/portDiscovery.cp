// Origin: _ref/orca/src/main/ports/ (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/machine-link/portDiscovery — Pure-CP Strict-RAII Local Dev-Server Port Auto-Discovery & Diff Tracker.
// Zero-allocation Linux `/proc/net/tcp` & `/proc/net/tcp6` line parsers, live `/proc` scanner,
// previewable dev-server filter, stateful Opened/Closed diff tracker, and JSON snapshot serializer.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap frees).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

// ============================================================================
// Constants & Errors
// ============================================================================

pub const PROC_NET_TCP_PATH: []const u8 = "/proc/net/tcp";
pub const PROC_NET_TCP6_PATH: []const u8 = "/proc/net/tcp6";
pub const PROC_NET_MAX_BYTES: usize = 8 * 1024 * 1024;
pub const PRIVILEGED_PORT_LIMIT: u16 = 1024;
pub const DEFAULT_IGNORE_PORTS: [4]u16 = [22, 53, 9830, 9841];

pub err PortDiscoveryError {
    OutOfMemory,
    InvalidInput,
    ReadFailed,
}

// ============================================================================
// Core Types & Enums
// ============================================================================

pub enum PortBindScope: u8 {
    Loopback = 0,
    Wildcard = 1,
    NonLoopback = 2,

    pub fn asName(): []const u8 {
        return switch (_) {
            .Loopback => "loopback",
            .Wildcard => "wildcard",
            .NonLoopback => "non_loopback",
        };
    }
}

pub enum PortDiffKind: u8 {
    Opened = 0,
    Closed = 1,

    pub fn asName(): []const u8 {
        return switch (_) {
            .Opened => "opened",
            .Closed => "closed",
        };
    }
}

pub struct DiscoveredPort {
    pub port: u16 = 0,
    pub is_ipv6: bool = false,
    pub bind_scope: PortBindScope = PortBindScope.Loopback,
    pub inode: u64 = 0,
    pub pid: i32 = 0,
    pub host_buf: [64]u8 = [0; 64],
    pub host_len: usize = 0,
    pub label_buf: [48]u8 = [0; 48],
    pub label_len: usize = 0,

    pub static fn make(
        port: u16,
        is_ipv6: bool,
        bind_scope: PortBindScope,
        host: []const u8,
        inode: u64,
        pid: i32,
    ): DiscoveredPort {
        let entry = DiscoveredPort {
            port: port,
            is_ipv6: is_ipv6,
            bind_scope: bind_scope,
            inode: inode,
            pid: pid,
        };
        entry.setHost(host);
        return entry;
    }

    pub fn hostSlice(): []const u8 {
        return _.host_buf[0.._.host_len];
    }

    pub fn labelSlice(): []const u8 {
        return _.label_buf[0.._.label_len];
    }

    pub fn setHost(*_, host: []const u8) {
        _.host_len = copyFixed(_.host_buf[0..], host);
    }

    pub fn setLabel(*_, label: []const u8) {
        _.label_len = copyFixed(_.label_buf[0..], label);
    }
}

pub struct PortDiffEvent {
    pub kind: PortDiffKind = PortDiffKind.Opened,
    pub port: u16 = 0,
    pub is_ipv6: bool = false,
    pub bind_scope: PortBindScope = PortBindScope.Loopback,
    pub preview_url_buf: [128]u8 = [0; 128],
    pub preview_url_len: usize = 0,

    pub fn previewUrlSlice(): []const u8 {
        return _.preview_url_buf[0.._.preview_url_len];
    }
}

// ============================================================================
// Pure Safe Zero-Allocation Parsing & Formatting Helpers
// ============================================================================

fn copyFixed(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r';
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn parseHexByte(hi_ch: u8, lo_ch: u8): u8? {
    const hi = hexNibble(hi_ch) orelse return null;
    const lo = hexNibble(lo_ch) orelse return null;
    return (hi << 4) | lo;
}

fn parseHexU16(s: []const u8): u16? {
    if (s.len == 0 || s.len > 4) return null;
    let acc: u16 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const nib = hexNibble(s[i]) orelse return null;
        acc = (acc << 4) | (nib as u16);
    }
    return acc;
}

fn parseDecimalU64(s: []const u8): u64? {
    if (s.len == 0 || s.len > 20) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        const digit: u64 = (c - '0') as u64;
        const mul = std.math.mul(u64, acc, 10) catch return null;
        acc = std.math.add(u64, mul, digit) catch return null;
    }
    return acc;
}

fn isListenStateToken(tok: []const u8): bool {
    if (tok.len != 2) return false;
    return tok[0] == '0' && (tok[1] == 'A' || tok[1] == 'a');
}

fn writeU64DecimalBuf(dst: []u8, num: u64): usize {
    if (dst.len == 0) return 0;
    if (num == 0) {
        dst[0] = '0';
        return 1;
    }
    let tmp: [24]u8 = [0; 24];
    let n = num;
    let pos: usize = 0;
    while (n > 0 && pos < tmp.len) {
        tmp[pos] = ('0' + ((n % 10) as u8));
        n = n / 10;
        pos += 1;
    }
    let written: usize = 0;
    while (pos > 0 && written < dst.len) {
        pos -= 1;
        dst[written] = tmp[pos];
        written += 1;
    }
    return written;
}

fn writeU16LowerHexBuf(dst: []u8, num: u16): usize {
    if (dst.len == 0) return 0;
    if (num == 0) {
        dst[0] = '0';
        return 1;
    }
    const hex_chars = "0123456789abcdef";
    let tmp: [4]u8 = [0; 4];
    let n = num;
    let pos: usize = 0;
    while (n > 0 && pos < tmp.len) {
        tmp[pos] = hex_chars[(n & 0x0f) as usize];
        n = n >> 4;
        pos += 1;
    }
    let written: usize = 0;
    while (pos > 0 && written < dst.len) {
        pos -= 1;
        dst[written] = tmp[pos];
        written += 1;
    }
    return written;
}

fn formatIpv4Into(dst: []u8, a: u8, b: u8, c: u8, d: u8): usize {
    let pos: usize = 0;
    pos += writeU64DecimalBuf(dst[pos..], a as u64);
    if (pos < dst.len) { dst[pos] = '.'; pos += 1; }
    pos += writeU64DecimalBuf(dst[pos..], b as u64);
    if (pos < dst.len) { dst[pos] = '.'; pos += 1; }
    pos += writeU64DecimalBuf(dst[pos..], c as u64);
    if (pos < dst.len) { dst[pos] = '.'; pos += 1; }
    pos += writeU64DecimalBuf(dst[pos..], d as u64);
    return pos;
}

fn formatIpv6GroupsInto(dst: []u8, bytes: [16]u8): usize {
    let pos: usize = 0;
    let g: usize = 0;
    while (g < 8) : (g += 1) {
        if (g > 0 && pos < dst.len) {
            dst[pos] = ':';
            pos += 1;
        }
        const hi: u16 = (bytes[g * 2] as u16) << 8;
        const lo: u16 = bytes[g * 2 + 1] as u16;
        pos += writeU16LowerHexBuf(dst[pos..], hi | lo);
    }
    return pos;
}

/// Formats the canonical local loopback preview URL (`http://127.0.0.1:<port>`) into `dst`.
pub fn formatPreviewUrl(dst: []u8, port: u16): usize {
    const prefix = "http://127.0.0.1:";
    if (dst.len < prefix.len + 1) return 0;
    @memcpy(dst[0..prefix.len], prefix);
    const num_len = writeU64DecimalBuf(dst[prefix.len..], port as u64);
    return prefix.len + num_len;
}

fn classifyIpv4Scope(a: u8, b: u8, c: u8, d: u8): PortBindScope {
    if (a == 127) return PortBindScope.Loopback;
    if (a == 0 && b == 0 && c == 0 && d == 0) return PortBindScope.Wildcard;
    return PortBindScope.NonLoopback;
}

/// Zero-allocation scanner extracting whitespace-delimited columns [0..10) from a `/proc/net/tcp*` line.
struct ProcNetLineColumns {
    pub col0: []const u8 = &.{},
    pub local_addr: []const u8 = &.{},
    pub state_hex: []const u8 = &.{},
    pub inode_str: []const u8 = &.{},
    pub count: usize = 0,
}

fn extractProcNetColumns(line: []const u8): ProcNetLineColumns {
    let cols = ProcNetLineColumns {};
    let idx: usize = 0;
    let col_idx: usize = 0;
    while (idx < line.len && col_idx < 10) {
        while (idx < line.len && isAsciiSpace(line[idx])) : (idx += 1) {}
        if (idx >= line.len) break;
        const start = idx;
        while (idx < line.len && !isAsciiSpace(line[idx])) : (idx += 1) {}
        const tok = line[start..idx];
        if (col_idx == 0) {
            cols.col0 = tok;
        } else if (col_idx == 1) {
            cols.local_addr = tok;
        } else if (col_idx == 3) {
            cols.state_hex = tok;
        } else if (col_idx == 9) {
            cols.inode_str = tok;
        }
        col_idx += 1;
    }
    cols.count = col_idx;
    return cols;
}

fn parseProcNetTcpLine(line: []const u8): DiscoveredPort? {
    const cols = extractProcNetColumns(line);
    if (cols.count < 10) return null;
    if (!isListenStateToken(cols.state_hex)) return null;

    const colon = std.mem.indexOfScalar(u8, cols.local_addr, ':') orelse return null;
    const addr_hex = cols.local_addr[0..colon];
    const port_hex = cols.local_addr[colon + 1 ..];
    if (addr_hex.len != 8) return null;

    const port = parseHexU16(port_hex) orelse return null;
    if (port == 0) return null;

    const inode = parseDecimalU64(cols.inode_str) orelse return null;

    // Linux /proc/net/tcp stores IPv4 addresses as little-endian 32-bit hex:
    // e.g. `0100007F` -> bytes [0x7F, 0x00, 0x00, 0x01] -> `127.0.0.1`.
    const a = parseHexByte(addr_hex[6], addr_hex[7]) orelse return null;
    const b = parseHexByte(addr_hex[4], addr_hex[5]) orelse return null;
    const c = parseHexByte(addr_hex[2], addr_hex[3]) orelse return null;
    const d = parseHexByte(addr_hex[0], addr_hex[1]) orelse return null;

    let entry = DiscoveredPort {
        port: port,
        is_ipv6: false,
        bind_scope: classifyIpv4Scope(a, b, c, d),
        inode: inode,
        pid: 0,
    };
    entry.host_len = formatIpv4Into(entry.host_buf[0..], a, b, c, d);
    return entry;
}

fn parseProcNetTcp6Line(line: []const u8): DiscoveredPort? {
    const cols = extractProcNetColumns(line);
    if (cols.count < 10) return null;
    if (!isListenStateToken(cols.state_hex)) return null;

    const colon = std.mem.indexOfScalar(u8, cols.local_addr, ':') orelse return null;
    const addr_hex = cols.local_addr[0..colon];
    const port_hex = cols.local_addr[colon + 1 ..];
    if (addr_hex.len != 32) return null;

    const port = parseHexU16(port_hex) orelse return null;
    if (port == 0) return null;

    const inode = parseDecimalU64(cols.inode_str) orelse return null;

    // Linux /proc/net/tcp6 stores IPv6 addresses as four 32-bit little-endian hex words.
    let bytes: [16]u8 = [0; 16];
    let w: usize = 0;
    while (w < 4) : (w += 1) {
        const base = w * 8;
        bytes[w * 4 + 0] = parseHexByte(addr_hex[base + 6], addr_hex[base + 7]) orelse return null;
        bytes[w * 4 + 1] = parseHexByte(addr_hex[base + 4], addr_hex[base + 5]) orelse return null;
        bytes[w * 4 + 2] = parseHexByte(addr_hex[base + 2], addr_hex[base + 3]) orelse return null;
        bytes[w * 4 + 3] = parseHexByte(addr_hex[base + 0], addr_hex[base + 1]) orelse return null;
    }

    let all_zero_prefix10 = true;
    let i: usize = 0;
    while (i < 10) : (i += 1) {
        if (bytes[i] != 0) {
            all_zero_prefix10 = false;
            break;
        }
    }

    let entry = DiscoveredPort {
        port: port,
        is_ipv6: true,
        bind_scope: PortBindScope.NonLoopback,
        inode: inode,
        pid: 0,
    };

    const is_all_zero = all_zero_prefix10 &&
        bytes[10] == 0 && bytes[11] == 0 &&
        bytes[12] == 0 && bytes[13] == 0 && bytes[14] == 0 && bytes[15] == 0;
    const is_loopback_v6 = all_zero_prefix10 &&
        bytes[10] == 0 && bytes[11] == 0 &&
        bytes[12] == 0 && bytes[13] == 0 && bytes[14] == 0 && bytes[15] == 1;
    const is_ipv4_mapped = all_zero_prefix10 &&
        bytes[10] == 0xff && bytes[11] == 0xff;

    if (is_all_zero) {
        entry.bind_scope = PortBindScope.Wildcard;
        entry.setHost("::");
    } else if (is_loopback_v6) {
        entry.bind_scope = PortBindScope.Loopback;
        entry.setHost("::1");
    } else if (is_ipv4_mapped) {
        const a = bytes[12];
        const b = bytes[13];
        const c = bytes[14];
        const d = bytes[15];
        entry.bind_scope = classifyIpv4Scope(a, b, c, d);
        const mapped_prefix = "::ffff:";
        @memcpy(entry.host_buf[0..mapped_prefix.len], mapped_prefix);
        const ip_len = formatIpv4Into(entry.host_buf[mapped_prefix.len..], a, b, c, d);
        entry.host_len = mapped_prefix.len + ip_len;
    } else {
        entry.bind_scope = PortBindScope.NonLoopback;
        entry.host_len = formatIpv6GroupsInto(entry.host_buf[0..], bytes);
    }

    return entry;
}

// ============================================================================
// Public `/proc/net/tcp` & `/proc/net/tcp6` Parsers & Live Scanner
// ============================================================================

/// Parses Linux `/proc/net/tcp` text into listening IPv4 `DiscoveredPort` entries (`st == 0A`).
/// Skips header lines and non-listening sockets with zero per-line heap allocations.
pub fn parseProcNetTcpListening(
    alloc: std.mem.Allocator,
    proc_text: []const u8,
): ManagedVec<DiscoveredPort> ! PortDiscoveryError {
    let out = ManagedVec<DiscoveredPort>.init(alloc);
    errdefer out.deinit();

    let it = std.mem.splitScalar(u8, proc_text, '\n');
    let line_num: usize = 0;
    while (raw_line := it.next()) {
        const is_header_line = line_num == 0 && std.mem.indexOf(u8, raw_line, "local_address") != null;
        line_num += 1;
        if (is_header_line) continue;
        if (entry := parseProcNetTcpLine(raw_line)) {
            out.push(entry) catch return PortDiscoveryError.OutOfMemory;
        }
    }
    return out;
}

/// Parses Linux `/proc/net/tcp6` text into listening IPv6 `DiscoveredPort` entries (`st == 0A`).
/// Classifies `::1` and `::ffff:127.0.0.1` as `.Loopback`, `::` as `.Wildcard`, others as `.NonLoopback`.
pub fn parseProcNetTcp6Listening(
    alloc: std.mem.Allocator,
    proc_text: []const u8,
): ManagedVec<DiscoveredPort> ! PortDiscoveryError {
    let out = ManagedVec<DiscoveredPort>.init(alloc);
    errdefer out.deinit();

    let it = std.mem.splitScalar(u8, proc_text, '\n');
    let line_num: usize = 0;
    while (raw_line := it.next()) {
        const is_header_line = line_num == 0 && std.mem.indexOf(u8, raw_line, "local_address") != null;
        line_num += 1;
        if (is_header_line) continue;
        if (entry := parseProcNetTcp6Line(raw_line)) {
            out.push(entry) catch return PortDiscoveryError.OutOfMemory;
        }
    }
    return out;
}

fn readAbsoluteProcFile(
    alloc: std.mem.Allocator,
    abs_path: []const u8,
): OwnedBytes ! PortDiscoveryError {
    const io = std.Io.Threaded.global_single_threaded.io();
    const file = std.Io.Dir.openFileAbsolute(io, abs_path, .{}) catch return PortDiscoveryError.ReadFailed;
    defer file.close(io);

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let buf: [4096]u8 = [0; 4096];
    while (true) {
        const n = file.readStreaming(io, &.{&buf}) catch break;
        if (n == 0) break;
        out.appendSlice(buf[0..n]) catch return PortDiscoveryError.OutOfMemory;
        if (out.length() >= PROC_NET_MAX_BYTES) break;
    }
    return out;
}

fn appendSystemProcFile(
    alloc: std.mem.Allocator,
    abs_path: []const u8,
    is_ipv6: bool,
    combined: *ManagedVec<DiscoveredPort>,
): bool ! PortDiscoveryError {
    let raw = readAbsoluteProcFile(alloc, abs_path) catch return false;
    defer raw.deinit();

    let parsed = if (is_ipv6)
        parseProcNetTcp6Listening(alloc, raw.asSlice())?
    else
        parseProcNetTcpListening(alloc, raw.asSlice())?;
    defer parsed.deinit();

    if (parsed.length() > 0) {
        combined.appendSlice(parsed.asSlice()) catch return PortDiscoveryError.OutOfMemory;
    }
    return true;
}

/// Reads live `/proc/net/tcp` and `/proc/net/tcp6` on Linux and merges all listening TCP sockets.
pub fn scanSystemListeningPorts(
    alloc: std.mem.Allocator,
): ManagedVec<DiscoveredPort> ! PortDiscoveryError {
    let combined = ManagedVec<DiscoveredPort>.init(alloc);
    errdefer combined.deinit();

    const read4 = appendSystemProcFile(alloc, PROC_NET_TCP_PATH, false, *combined)?;
    const read6 = appendSystemProcFile(alloc, PROC_NET_TCP6_PATH, true, *combined)?;

    if (!read4 && !read6) return PortDiscoveryError.ReadFailed;
    return combined;
}

// ============================================================================
// Dev-Server Port Filter & Live Diff Tracker (`PortDiscoveryTracker`)
// ============================================================================

fn shouldPreferCandidate(existing: DiscoveredPort, candidate: DiscoveredPort): bool {
    // Prefer Loopback over Wildcard over NonLoopback for preview safety/clarity.
    const ex_rank = existing.bind_scope as u8;
    const ca_rank = candidate.bind_scope as u8;
    if (ca_rank < ex_rank) return true;
    if (ca_rank > ex_rank) return false;
    // Prefer IPv4 when both IPv4 and IPv6 sockets bind the same port.
    if (existing.is_ipv6 && !candidate.is_ipv6) return true;
    if (!existing.is_ipv6 && candidate.is_ipv6) return false;
    // Prefer richer metadata (known PID or non-empty label).
    if (existing.pid == 0 && candidate.pid > 0) return true;
    if (existing.label_len == 0 && candidate.label_len > 0) return true;
    return false;
}

fn sortPortsAscending(items: []DiscoveredPort) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].port > key.port) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn containsPort(items: []const DiscoveredPort, port: u16): bool {
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (items[i].port == port) return true;
    }
    return false;
}

fn makeDiffEvent(kind: PortDiffKind, entry: DiscoveredPort): PortDiffEvent {
    let ev = PortDiffEvent {
        kind: kind,
        port: entry.port,
        is_ipv6: entry.is_ipv6,
        bind_scope: entry.bind_scope,
    };
    ev.preview_url_len = formatPreviewUrl(ev.preview_url_buf[0..], entry.port);
    return ev;
}

fn appendU64Decimal(out: *OwnedBytes, num: u64): void ! PortDiscoveryError {
    let buf: [24]u8 = [0; 24];
    const n = writeU64DecimalBuf(buf[0..], num);
    out.appendSlice(buf[0..n]) catch return PortDiscoveryError.OutOfMemory;
}

fn appendI32Decimal(out: *OwnedBytes, num: i32): void ! PortDiscoveryError {
    if (num < 0) {
        out.appendByte('-') catch return PortDiscoveryError.OutOfMemory;
        const abs_val: u64 = (-(num as i64)) as u64;
        appendU64Decimal(out, abs_val)?;
        return;
    }
    appendU64Decimal(out, num as u64)?;
}

fn appendJsonEscapedString(out: *OwnedBytes, text: []const u8): void ! PortDiscoveryError {
    const hex_chars = "0123456789abcdef";
    out.appendByte('"') catch return PortDiscoveryError.OutOfMemory;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return PortDiscoveryError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return PortDiscoveryError.OutOfMemory;
        } else if (c == '\b') {
            out.appendSlice("\\b") catch return PortDiscoveryError.OutOfMemory;
        } else if (c == '\x0c') {
            out.appendSlice("\\f") catch return PortDiscoveryError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return PortDiscoveryError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return PortDiscoveryError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return PortDiscoveryError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = [
                '\\', 'u', '0', '0',
                hex_chars[((c >> 4) & 0x0f) as usize],
                hex_chars[(c & 0x0f) as usize],
            ];
            out.appendSlice(esc[0..]) catch return PortDiscoveryError.OutOfMemory;
        } else {
            out.appendByte(c) catch return PortDiscoveryError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return PortDiscoveryError.OutOfMemory;
}

pub struct PortDiscoveryTracker {
    alloc: std.mem.Allocator,
    pub ignore_ports: ManagedVec<u16>,
    pub allow_non_loopback: bool = false,
    pub allow_privileged: bool = false,
    active_ports: ManagedVec<DiscoveredPort>,
    initialized: bool = true,

    /// Initializes a tracker pre-configured with default ignored system/control ports
    /// (SSH 22, DNS 53, Capdux admin 9830, `cap-hostd` hook 9841) and `allow_non_loopback = false`.
    pub static fn init(alloc: std.mem.Allocator): PortDiscoveryTracker ! PortDiscoveryError {
        let ignores = ManagedVec<u16>.init(alloc);
        errdefer ignores.deinit();
        ignores.appendSlice(DEFAULT_IGNORE_PORTS[0..]) catch return PortDiscoveryError.OutOfMemory;

        return PortDiscoveryTracker {
            alloc: alloc,
            ignore_ports: move ignores,
            allow_non_loopback: false,
            allow_privileged: false,
            active_ports: ManagedVec<DiscoveredPort>.init(alloc),
            initialized: true,
        };
    }

    ~init() {
        if (_.initialized) {
            _.active_ports.deinit();
            _.ignore_ports.deinit();
            _.initialized = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn isIgnoredPort(port: u16): bool {
        const list = _.ignore_ports.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i] == port) return true;
        }
        return false;
    }

    pub fn addIgnorePort(*_, port: u16): void ! PortDiscoveryError {
        if (_.isIgnoredPort(port)) return;
        _.ignore_ports.push(port) catch return PortDiscoveryError.OutOfMemory;
    }

    pub fn removeIgnorePort(*_, port: u16): bool {
        const list = _.ignore_ports.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i] == port) {
                * = _.ignore_ports.swapRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn setAllowNonLoopback(*_, allow: bool) {
        _.allow_non_loopback = allow;
    }

    pub fn setAllowPrivileged(*_, allow: bool) {
        _.allow_privileged = allow;
    }

    /// Returns true iff `entry` is a safe, previewable dev-server port under current filter policy.
    pub fn isPreviewableDevPort(entry: DiscoveredPort): bool {
        if (entry.port == 0) return false;
        if (!_.allow_privileged && entry.port < PRIVILEGED_PORT_LIMIT) return false;
        if (_.isIgnoredPort(entry.port)) return false;
        if (!_.allow_non_loopback && entry.bind_scope == PortBindScope.NonLoopback) return false;
        return true;
    }

    /// Filters and deduplicates `observed` by port, computes exact `Opened` and `Closed` diff events
    /// against the previous snapshot, and updates the active snapshot atomically.
    pub fn updateSnapshot(
        *_,
        alloc: std.mem.Allocator,
        observed: []const DiscoveredPort,
    ): ManagedVec<PortDiffEvent> ! PortDiscoveryError {
        let next_active = ManagedVec<DiscoveredPort>.init(_.alloc);
        defer next_active.deinit();

        let i: usize = 0;
        while (i < observed.len) : (i += 1) {
            const candidate = observed[i];
            if (!_.isPreviewableDevPort(candidate)) continue;

            let found_idx: usize? = null;
            let j: usize = 0;
            while (j < next_active.length()) : (j += 1) {
                if (existing := next_active.get(j)) {
                    if (existing.port == candidate.port) {
                        found_idx = j;
                        break;
                    }
                }
            }

            if (idx := found_idx) {
                if (slot := next_active.atMut(idx)) {
                    if (shouldPreferCandidate(slot.*, candidate)) {
                        slot.* = candidate;
                    }
                }
            } else {
                next_active.push(candidate) catch return PortDiscoveryError.OutOfMemory;
            }
        }

        if (next_active.length() > 1) {
            sortPortsAscending(next_active.asMutSlice());
        }

        let events = ManagedVec<PortDiffEvent>.init(alloc);
        errdefer events.deinit();

        const prev_slice = _.active_ports.asSlice();
        const next_slice = next_active.asSlice();

        // Opened ports (present in next_slice, absent in prev_slice).
        let n_idx: usize = 0;
        while (n_idx < next_slice.len) : (n_idx += 1) {
            const entry = next_slice[n_idx];
            if (!containsPort(prev_slice, entry.port)) {
                events.push(makeDiffEvent(PortDiffKind.Opened, entry)) catch return PortDiscoveryError.OutOfMemory;
            }
        }

        // Closed ports (present in prev_slice, absent in next_slice).
        let p_idx: usize = 0;
        while (p_idx < prev_slice.len) : (p_idx += 1) {
            const entry = prev_slice[p_idx];
            if (!containsPort(next_slice, entry.port)) {
                events.push(makeDiffEvent(PortDiffKind.Closed, entry)) catch return PortDiscoveryError.OutOfMemory;
            }
        }

        // Reserve before clearing so OOM never leaves active_ports partially cleared.
        if (next_slice.len > _.active_ports.capacity()) {
            _.active_ports.reserve(next_slice.len - _.active_ports.length()) catch return PortDiscoveryError.OutOfMemory;
        }
        _.active_ports.clearRetainingCapacity();
        if (next_slice.len > 0) {
            _.active_ports.appendSlice(next_slice) catch return PortDiscoveryError.OutOfMemory;
        }

        return events;
    }

    pub fn activePorts(): []const DiscoveredPort {
        return _.active_ports.asSlice();
    }

    pub fn activePortCount(): usize {
        return _.active_ports.length();
    }

    /// Serializes the active discovered dev-server ports into a JSON payload tagged with `host_id`.
    pub fn serializeActivePortsJson(
        alloc: std.mem.Allocator,
        host_id: []const u8,
    ): OwnedBytes ! PortDiscoveryError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        const list = _.active_ports.asSlice();
        out.appendSlice("{\"host_id\":") catch return PortDiscoveryError.OutOfMemory;
        appendJsonEscapedString(*out, host_id)?;
        out.appendSlice(",\"count\":") catch return PortDiscoveryError.OutOfMemory;
        appendU64Decimal(*out, list.len as u64)?;
        out.appendSlice(",\"ports\":[") catch return PortDiscoveryError.OutOfMemory;

        let url_buf: [128]u8 = [0; 128];
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            const entry = list[i];
            if (i > 0) {
                out.appendByte(',') catch return PortDiscoveryError.OutOfMemory;
            }
            out.appendSlice("{\"port\":") catch return PortDiscoveryError.OutOfMemory;
            appendU64Decimal(*out, entry.port as u64)?;
            out.appendSlice(",\"host\":") catch return PortDiscoveryError.OutOfMemory;
            appendJsonEscapedString(*out, entry.hostSlice())?;
            out.appendSlice(",\"is_ipv6\":") catch return PortDiscoveryError.OutOfMemory;
            out.appendSlice(if (entry.is_ipv6) "true" else "false") catch return PortDiscoveryError.OutOfMemory;
            out.appendSlice(",\"bind_scope\":") catch return PortDiscoveryError.OutOfMemory;
            appendJsonEscapedString(*out, entry.bind_scope.asName())?;
            out.appendSlice(",\"inode\":") catch return PortDiscoveryError.OutOfMemory;
            appendU64Decimal(*out, entry.inode)?;
            out.appendSlice(",\"pid\":") catch return PortDiscoveryError.OutOfMemory;
            appendI32Decimal(*out, entry.pid)?;
            out.appendSlice(",\"label\":") catch return PortDiscoveryError.OutOfMemory;
            appendJsonEscapedString(*out, entry.labelSlice())?;
            out.appendSlice(",\"preview_url\":") catch return PortDiscoveryError.OutOfMemory;
            const url_len = formatPreviewUrl(url_buf[0..], entry.port);
            appendJsonEscapedString(*out, url_buf[0..url_len])?;
            out.appendByte('}') catch return PortDiscoveryError.OutOfMemory;
        }

        out.appendSlice("]}") catch return PortDiscoveryError.OutOfMemory;
        return out;
    }
}
