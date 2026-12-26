// Origin: /data/dev/capcode/src/lsp/diagnosticsLoop.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// @cap/lsp-client/diagnosticsLoop — Pure-CP Strict-RAII incremental `didOpen`/`didChange` framing,
// chunked `Content-Length` wire stream ingestion (`publishDiagnostics`), per-URI content-hash staleness
// tracking, and `SelfHealVerdict` LLM repair feedback engine.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

const LOOP_MAX_FRAME_SIZE: usize = 16 * 1024 * 1024;
const LOOP_MAX_HEADER_SIZE: usize = 16 * 1024;
const LOOP_MAX_JSON_DEPTH: usize = 64;

pub err LspLoopError {
    OutOfMemory,
    EncodeFailed,
    ParseFailed,
}

fn loopFnv1a(data: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= data[i] as u64;
        h = h *% 1099511628211;
    }
    return h;
}

fn loopLowerAscii(c: u8): u8 {
    return if (c >= 'A' && c <= 'Z') (c + 32) else c;
}

fn loopEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (loopLowerAscii(a[i]) != loopLowerAscii(b[i])) return false;
    }
    return true;
}

fn loopTrimSpacesTabs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t')) : (start += 1) {}
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t')) : (end -= 1) {}
    return s[start..end];
}

fn loopParseUsizeStrict(s: []const u8): usize ! LspLoopError {
    if (s.len == 0) return LspLoopError.ParseFailed;
    let acc: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return LspLoopError.ParseFailed;
        const digit = (c - '0') as usize;
        acc = std.math.mul(usize, acc, 10) catch return LspLoopError.ParseFailed;
        acc = std.math.add(usize, acc, digit) catch return LspLoopError.ParseFailed;
    }
    return acc;
}

fn loopIsJsonWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn loopHexVal(c: u8): u16? {
    if (c >= '0' && c <= '9') return (c - '0') as u16;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u16;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u16;
    return null;
}

fn loopAppendUtf8(out: *OwnedBytes, cp: u32): void ! LspLoopError {
    if (cp <= 0x7F) {
        out.appendByte(cp as u8) catch return LspLoopError.OutOfMemory;
    } else if (cp <= 0x7FF) {
        out.appendByte((0xC0 | ((cp >> 6) & 0x1F)) as u8) catch return LspLoopError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return LspLoopError.OutOfMemory;
    } else if (cp <= 0xFFFF) {
        out.appendByte((0xE0 | ((cp >> 12) & 0x0F)) as u8) catch return LspLoopError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return LspLoopError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return LspLoopError.OutOfMemory;
    } else if (cp <= 0x10FFFF) {
        out.appendByte((0xF0 | ((cp >> 18) & 0x07)) as u8) catch return LspLoopError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 12) & 0x3F)) as u8) catch return LspLoopError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return LspLoopError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return LspLoopError.OutOfMemory;
    }
}

fn loopAppendJsonQuoted(out: *OwnedBytes, s: []const u8): void ! LspLoopError {
    out.appendByte('"') catch return LspLoopError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => out.appendSlice("\\\"") catch return LspLoopError.OutOfMemory,
            '\\' => out.appendSlice("\\\\") catch return LspLoopError.OutOfMemory,
            '\n' => out.appendSlice("\\n") catch return LspLoopError.OutOfMemory,
            '\r' => out.appendSlice("\\r") catch return LspLoopError.OutOfMemory,
            '\t' => out.appendSlice("\\t") catch return LspLoopError.OutOfMemory,
            0x08 => out.appendSlice("\\b") catch return LspLoopError.OutOfMemory,
            0x0C => out.appendSlice("\\f") catch return LspLoopError.OutOfMemory,
            else => {
                if (c < 0x20) {
                    const hex = "0123456789abcdef";
                    out.appendSlice("\\u00") catch return LspLoopError.OutOfMemory;
                    out.appendByte(hex[(c >> 4) & 0x0F]) catch return LspLoopError.OutOfMemory;
                    out.appendByte(hex[c & 0x0F]) catch return LspLoopError.OutOfMemory;
                } else {
                    out.appendByte(c) catch return LspLoopError.OutOfMemory;
                }
            },
        }
    }
    out.appendByte('"') catch return LspLoopError.OutOfMemory;
}

fn loopFrameOwned(alloc: std.mem.Allocator, body: []const u8): OwnedBytes ! LspLoopError {
    let framed = OwnedBytes.init(alloc);
    errdefer framed.deinit();
    framed.reserve(32 + body.len) catch return LspLoopError.OutOfMemory;
    framed.appendFmt("Content-Length: {d}\r\n\r\n", .{body.len}) catch return LspLoopError.OutOfMemory;
    framed.appendSlice(body) catch return LspLoopError.OutOfMemory;
    return framed;
}

fn loopStripFileUriPrefix(uri: []const u8): []const u8 {
    if (uri.len >= 7 && std.mem.eql(u8, uri[0..7], "file://")) {
        return uri[7..];
    }
    return uri;
}

fn loopSeverityLabel(sev: u8): []const u8 {
    return switch (sev) {
        1 => "ERROR",
        2 => "WARN",
        3 => "INFO",
        4 => "HINT",
        else => "ERROR",
    };
}

fn loopAppendSingleLine(out: *OwnedBytes, msg: []const u8): void ! LspLoopError {
    let i: usize = 0;
    while (i < msg.len) : (i += 1) {
        const c = msg[i];
        if (c == '\r' || c == '\n' || c == '\t') {
            out.appendByte(' ') catch return LspLoopError.OutOfMemory;
        } else {
            out.appendByte(c) catch return LspLoopError.OutOfMemory;
        }
    }
}

struct LoopJsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len && loopIsJsonWs(_.src[_.pos])) : (_.pos += 1) {}
    }

    fn expectChar(*_, expected: u8): void ! LspLoopError {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != expected) return LspLoopError.ParseFailed;
        _.pos += 1;
    }

    fn parseRawStringSlice(*_): ([]const u8) ! LspLoopError {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return LspLoopError.ParseFailed;
        _.pos += 1;
        const start = _.pos;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '"') {
                const slice = _.src[start.._.pos];
                _.pos += 1;
                return slice;
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) return LspLoopError.ParseFailed;
                const esc = _.src[_.pos];
                if (esc == 'u') {
                    if (_.pos + 4 >= _.src.len) return LspLoopError.ParseFailed;
                    let h: usize = 1;
                    while (h <= 4) : (h += 1) {
                        if (loopHexVal(_.src[_.pos + h]) == null) return LspLoopError.ParseFailed;
                    }
                    _.pos += 5;
                } else if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' || esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') {
                    _.pos += 1;
                } else {
                    return LspLoopError.ParseFailed;
                }
            } else if (c < 0x20) {
                return LspLoopError.ParseFailed;
            } else {
                _.pos += 1;
            }
        }
        return LspLoopError.ParseFailed;
    }

    fn parseOwnedString(*_, alloc: std.mem.Allocator): OwnedBytes ! LspLoopError {
        const raw = _.parseRawStringSlice() catch |e| return e;
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.reserve(raw.len) catch return LspLoopError.OutOfMemory;

        let i: usize = 0;
        while (i < raw.len) {
            const c = raw[i];
            if (c == '\\') {
                i += 1;
                const esc = raw[i];
                if (esc == '"') {
                    out.appendByte('"') catch return LspLoopError.OutOfMemory;
                } else if (esc == '\\') {
                    out.appendByte('\\') catch return LspLoopError.OutOfMemory;
                } else if (esc == '/') {
                    out.appendByte('/') catch return LspLoopError.OutOfMemory;
                } else if (esc == 'b') {
                    out.appendByte(0x08) catch return LspLoopError.OutOfMemory;
                } else if (esc == 'f') {
                    out.appendByte(0x0C) catch return LspLoopError.OutOfMemory;
                } else if (esc == 'n') {
                    out.appendByte('\n') catch return LspLoopError.OutOfMemory;
                } else if (esc == 'r') {
                    out.appendByte('\r') catch return LspLoopError.OutOfMemory;
                } else if (esc == 't') {
                    out.appendByte('\t') catch return LspLoopError.OutOfMemory;
                } else if (esc == 'u') {
                    const h0 = loopHexVal(raw[i + 1]) orelse return LspLoopError.ParseFailed;
                    const h1 = loopHexVal(raw[i + 2]) orelse return LspLoopError.ParseFailed;
                    const h2 = loopHexVal(raw[i + 3]) orelse return LspLoopError.ParseFailed;
                    const h3 = loopHexVal(raw[i + 4]) orelse return LspLoopError.ParseFailed;
                    const cp: u32 = ((h0 as u32) << 12) | ((h1 as u32) << 8) | ((h2 as u32) << 4) | (h3 as u32);
                    loopAppendUtf8(*out, cp) catch |e| return e;
                    i += 4;
                }
                i += 1;
            } else {
                out.appendByte(c) catch return LspLoopError.OutOfMemory;
                i += 1;
            }
        }
        return out;
    }

    fn parseInt64(*_): i64 ! LspLoopError {
        _.skipWs();
        if (_.pos >= _.src.len) return LspLoopError.ParseFailed;
        let neg = false;
        if (_.src[_.pos] == '-') {
            neg = true;
            _.pos += 1;
        }
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') return LspLoopError.ParseFailed;
        let acc: u64 = 0;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') : (_.pos += 1) {
            const digit: u64 = (_.src[_.pos] - '0') as u64;
            if (acc > 922337203685477580) return LspLoopError.ParseFailed;
            acc = acc * 10 + digit;
        }
        return if (neg) -(acc as i64) else (acc as i64);
    }

    fn parseU32(*_): u32 ! LspLoopError {
        const v = _.parseInt64() catch |e| return e;
        if (v < 0 || v > 4294967295) return LspLoopError.ParseFailed;
        return v as u32;
    }

    fn skipNumber(*_): void ! LspLoopError {
        _.skipWs();
        if (_.pos >= _.src.len) return LspLoopError.ParseFailed;
        if (_.src[_.pos] == '-') _.pos += 1;
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') return LspLoopError.ParseFailed;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') : (_.pos += 1) {}
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            _.pos += 1;
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') return LspLoopError.ParseFailed;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') : (_.pos += 1) {}
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) _.pos += 1;
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') return LspLoopError.ParseFailed;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') : (_.pos += 1) {}
        }
    }

    fn skipValue(*_, depth: usize): void ! LspLoopError {
        if (depth > LOOP_MAX_JSON_DEPTH) return LspLoopError.ParseFailed;
        _.skipWs();
        if (_.pos >= _.src.len) return LspLoopError.ParseFailed;
        const c = _.src[_.pos];
        if (c == '"') {
            * = _.parseRawStringSlice() catch |e| return e;
            return;
        }
        if (c == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                * = _.parseRawStringSlice() catch |e| return e;
                _.expectChar(':') catch |e| return e;
                _.skipValue(depth + 1) catch |e| return e;
                _.skipWs();
                if (_.pos >= _.src.len) return LspLoopError.ParseFailed;
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return;
                }
                return LspLoopError.ParseFailed;
            }
        }
        if (c == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(depth + 1) catch |e| return e;
                _.skipWs();
                if (_.pos >= _.src.len) return LspLoopError.ParseFailed;
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return;
                }
                return LspLoopError.ParseFailed;
            }
        }
        if (c == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                _.pos += 4;
                return;
            }
            return LspLoopError.ParseFailed;
        }
        if (c == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                _.pos += 5;
                return;
            }
            return LspLoopError.ParseFailed;
        }
        if (c == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
                return;
            }
            return LspLoopError.ParseFailed;
        }
        _.skipNumber() catch |e| return e;
    }

    fn captureRawValue(*_, depth: usize): ([]const u8) ! LspLoopError {
        _.skipWs();
        const start = _.pos;
        _.skipValue(depth) catch |e| return e;
        return _.src[start.._.pos];
    }
}

struct LoopDiagnosticItem {
    line: u32 = 0,
    character: u32 = 0,
    severity: u8 = 1,
    code: OwnedBytes,
    source: OwnedBytes,
    message: OwnedBytes,
    active: bool = true,

    static fn init(alloc: std.mem.Allocator): LoopDiagnosticItem {
        return LoopDiagnosticItem {
            code: OwnedBytes.init(alloc),
            source: OwnedBytes.init(alloc),
            message: OwnedBytes.init(alloc),
            active: true,
        };
    }

    fn deinit(*_) {
        if (_.active) {
            _.code.deinit();
            _.source.deinit();
            _.message.deinit();
            _.active = false;
        }
    }
}

struct LoopUriBucket {
    uri: OwnedBytes,
    items: ManagedVec<LoopDiagnosticItem>,
    active: bool = true,

    fn deinit(*_) {
        if (_.active) {
            let i: usize = 0;
            while (i < _.items.length()) : (i += 1) {
                if (d := _.items.atMut(i)) d.deinit();
            }
            _.items.deinit();
            _.uri.deinit();
            _.active = false;
        }
    }
}

fn parseRangeStart(cur: *LoopJsonCursor, line_out: *u32, char_out: *u32): void ! LspLoopError {
    cur.expectChar('{') catch |e| return e;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
        return;
    }
    while (true) {
        const key = cur.parseRawStringSlice() catch |e| return e;
        cur.expectChar(':') catch |e| return e;
        if (std.mem.eql(u8, key, "start")) {
            cur.expectChar('{') catch |e| return e;
            cur.skipWs();
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
                cur.pos += 1;
            } else {
                while (true) {
                    const pkey = cur.parseRawStringSlice() catch |e| return e;
                    cur.expectChar(':') catch |e| return e;
                    if (std.mem.eql(u8, pkey, "line")) {
                        line_out.* = cur.parseU32() catch |e| return e;
                    } else if (std.mem.eql(u8, pkey, "character")) {
                        char_out.* = cur.parseU32() catch |e| return e;
                    } else {
                        cur.skipValue(0) catch |e| return e;
                    }
                    cur.skipWs();
                    if (cur.pos >= cur.src.len) return LspLoopError.ParseFailed;
                    if (cur.src[cur.pos] == ',') {
                        cur.pos += 1;
                        continue;
                    }
                    if (cur.src[cur.pos] == '}') {
                        cur.pos += 1;
                        break;
                    }
                    return LspLoopError.ParseFailed;
                }
            }
        } else {
            cur.skipValue(0) catch |e| return e;
        }
        cur.skipWs();
        if (cur.pos >= cur.src.len) return LspLoopError.ParseFailed;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return LspLoopError.ParseFailed;
    }
}

fn parseLoopDiagnostic(alloc: std.mem.Allocator, cur: *LoopJsonCursor): LoopDiagnosticItem ! LspLoopError {
    cur.expectChar('{') catch |e| return e;
    cur.skipWs();
    let item = LoopDiagnosticItem.init(alloc);
    errdefer item.deinit();

    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
        return item;
    }
    while (true) {
        const key = cur.parseRawStringSlice() catch |e| return e;
        cur.expectChar(':') catch |e| return e;
        if (std.mem.eql(u8, key, "range")) {
            parseRangeStart(cur, *item.line, *item.character) catch |e| return e;
        } else if (std.mem.eql(u8, key, "severity")) {
            const sv = cur.parseInt64() catch |e| return e;
            item.severity = if (sv >= 1 && sv <= 4) (sv as u8) else 1;
        } else if (std.mem.eql(u8, key, "code")) {
            cur.skipWs();
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                let s = cur.parseOwnedString(alloc) catch |e| return e;
                item.code.deinit();
                item.code = move s;
            } else if (cur.pos < cur.src.len && (cur.src[cur.pos] == '-' || (cur.src[cur.pos] >= '0' && cur.src[cur.pos] <= '9'))) {
                const n = cur.parseInt64() catch |e| return e;
                item.code.clearRetainingCapacity();
                item.code.appendFmt("{d}", .{n}) catch return LspLoopError.OutOfMemory;
            } else {
                cur.skipValue(0) catch |e| return e;
            }
        } else if (std.mem.eql(u8, key, "source")) {
            cur.skipWs();
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                let s = cur.parseOwnedString(alloc) catch |e| return e;
                item.source.deinit();
                item.source = move s;
            } else {
                cur.skipValue(0) catch |e| return e;
            }
        } else if (std.mem.eql(u8, key, "message")) {
            let s = cur.parseOwnedString(alloc) catch |e| return e;
            item.message.deinit();
            item.message = move s;
        } else {
            cur.skipValue(0) catch |e| return e;
        }
        cur.skipWs();
        if (cur.pos >= cur.src.len) return LspLoopError.ParseFailed;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return LspLoopError.ParseFailed;
    }
    return item;
}

/// Structured post-patch self-healing evaluation result for a workspace URI.
pub struct SelfHealVerdict {
    pub needs_heal: bool = false,
    pub error_count: usize = 0,
    pub warning_count: usize = 0,
    pub total_diagnostics: usize = 0,
    pub feedback: OwnedBytes,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SelfHealVerdict {
        return SelfHealVerdict {
            feedback: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.feedback.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn feedbackSlice(): []const u8 {
        return _.feedback.asSlice();
    }
}

/// Container-shared LSP diagnostic collector and post-patch self-healing feedback engine.
/// Handles `didOpen`/`didChange` Content-Length framing, split-chunk `publishDiagnostics`
/// ingestion, per-URI content-hash staleness tracking, and severity-prioritized LLM feedback.
pub struct LspDiagnosticsLoop {
    alloc: std.mem.Allocator,
    wire_buf: OwnedBytes,
    wire_read_pos: usize = 0,
    buckets: ManagedVec<LoopUriBucket>,
    content_hashes: ManagedStringMap<u64>,
    next_doc_version: i64 = 1,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): LspDiagnosticsLoop {
        return LspDiagnosticsLoop {
            alloc: alloc,
            wire_buf: OwnedBytes.init(alloc),
            wire_read_pos: 0,
            buckets: ManagedVec<LoopUriBucket>.init(alloc),
            content_hashes: ManagedStringMap<u64>.init(alloc),
            next_doc_version: 1,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.clearAll();
            _.buckets.deinit();
            _.content_hashes.deinit();
            _.wire_buf.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn docVersion(): i64 {
        return _.next_doc_version;
    }

    pub fn pendingWireBytes(): usize {
        if (_.wire_read_pos >= _.wire_buf.length()) return 0;
        return _.wire_buf.length() - _.wire_read_pos;
    }

    /// Returns true if `content` differs from the last synced content hash for `uri`.
    pub fn hasContentChanged(uri: []const u8, content: []const u8): bool {
        const h = loopFnv1a(content);
        if (prev := _.content_hashes.get(uri)) {
            return prev != h;
        }
        return true;
    }

    /// Builds a Content-Length framed LSP `textDocument/didOpen` notification for a workspace file.
    pub fn encodeDidOpen(
        *_,
        alloc: std.mem.Allocator,
        uri: []const u8,
        lang_id: []const u8,
        content: []const u8,
    ): OwnedBytes ! LspLoopError {
        const ver = _.next_doc_version;
        _.next_doc_version += 1;
        _.content_hashes.put(uri, loopFnv1a(content)) catch return LspLoopError.OutOfMemory;

        let body = OwnedBytes.init(alloc);
        defer body.deinit();
        body.appendSlice("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":{\"textDocument\":{\"uri\":") catch return LspLoopError.EncodeFailed;
        loopAppendJsonQuoted(*body, uri) catch return LspLoopError.EncodeFailed;
        body.appendSlice(",\"languageId\":") catch return LspLoopError.EncodeFailed;
        loopAppendJsonQuoted(*body, lang_id) catch return LspLoopError.EncodeFailed;
        body.appendFmt(",\"version\":{d},\"text\":", .{ver}) catch return LspLoopError.EncodeFailed;
        loopAppendJsonQuoted(*body, content) catch return LspLoopError.EncodeFailed;
        body.appendSlice("}}}") catch return LspLoopError.EncodeFailed;

        return loopFrameOwned(alloc, body.asSlice());
    }

    /// Builds a Content-Length framed LSP `textDocument/didChange` notification after `apply_patch`.
    pub fn encodeDidChange(
        *_,
        alloc: std.mem.Allocator,
        uri: []const u8,
        new_content: []const u8,
    ): OwnedBytes ! LspLoopError {
        const ver = _.next_doc_version;
        _.next_doc_version += 1;
        _.content_hashes.put(uri, loopFnv1a(new_content)) catch return LspLoopError.OutOfMemory;

        let body = OwnedBytes.init(alloc);
        defer body.deinit();
        body.appendSlice("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didChange\",\"params\":{\"textDocument\":{\"uri\":") catch return LspLoopError.EncodeFailed;
        loopAppendJsonQuoted(*body, uri) catch return LspLoopError.EncodeFailed;
        body.appendFmt(",\"version\":{d}}},\"contentChanges\":[{{\"text\":", .{ver}) catch return LspLoopError.EncodeFailed;
        loopAppendJsonQuoted(*body, new_content) catch return LspLoopError.EncodeFailed;
        body.appendSlice("}]}}") catch return LspLoopError.EncodeFailed;

        return loopFrameOwned(alloc, body.asSlice());
    }

    fn compactWireIfNeeded(*_) {
        if (_.wire_read_pos == 0) return;
        const total = _.wire_buf.length();
        if (_.wire_read_pos >= total) {
            _.wire_buf.clearRetainingCapacity();
            _.wire_read_pos = 0;
            return;
        }
        if (_.wire_read_pos >= 4096) {
            const rem = total - _.wire_read_pos;
            let dst = _.wire_buf.asMutSlice();
            std.mem.copyForwards(u8, dst[0..rem], dst[_.wire_read_pos..total]);
            _.wire_buf.truncate(rem);
            _.wire_read_pos = 0;
        }
    }

    fn popNextFrame(*_, out_frame: *OwnedBytes): bool ! LspLoopError {
        const full = _.wire_buf.asSlice();
        if (_.wire_read_pos >= full.len) return false;
        const available = full[_.wire_read_pos..];

        let header_end_opt: usize? = null;
        if (available.len >= 4) {
            let i: usize = 0;
            const limit = available.len - 3;
            while (i < limit) : (i += 1) {
                if (available[i] == '\r' && available[i + 1] == '\n' && available[i + 2] == '\r' && available[i + 3] == '\n') {
                    header_end_opt = i;
                    break;
                }
            }
        }
        if (header_end_opt == null) {
            if (available.len > LOOP_MAX_HEADER_SIZE) return LspLoopError.ParseFailed;
            return false;
        }
        const header_end = header_end_opt orelse return false;
        if (header_end > LOOP_MAX_HEADER_SIZE) return LspLoopError.ParseFailed;

        const header_block = available[0..header_end];
        let content_length_opt: usize? = null;
        let pos: usize = 0;
        while (pos <= header_block.len) {
            let line_end = header_block.len;
            let k = pos;
            while (k + 1 < header_block.len) : (k += 1) {
                if (header_block[k] == '\r' && header_block[k + 1] == '\n') {
                    line_end = k;
                    break;
                }
            }
            const line = header_block[pos..line_end];
            if (line.len > 0) {
                let colon_idx: usize? = null;
                let c_i: usize = 0;
                while (c_i < line.len) : (c_i += 1) {
                    if (line[c_i] == ':') {
                        colon_idx = c_i;
                        break;
                    }
                }
                const colon = colon_idx orelse return LspLoopError.ParseFailed;
                const name = loopTrimSpacesTabs(line[0..colon]);
                const val = loopTrimSpacesTabs(line[colon + 1 ..]);
                if (name.len == 0) return LspLoopError.ParseFailed;
                if (loopEqlIgnoreCase(name, "Content-Length")) {
                    content_length_opt = loopParseUsizeStrict(val) catch |e| return e;
                }
            }
            if (line_end >= header_block.len) break;
            pos = line_end + 2;
        }

        const content_length = content_length_opt orelse return LspLoopError.ParseFailed;
        if (content_length > LOOP_MAX_FRAME_SIZE) return LspLoopError.ParseFailed;

        const body_start = header_end + 4;
        if (available.len - body_start < content_length) return false;

        out_frame.clearRetainingCapacity();
        out_frame.appendSlice(available[body_start .. body_start + content_length]) catch return LspLoopError.OutOfMemory;
        _.wire_read_pos += body_start + content_length;
        _.compactWireIfNeeded();
        return true;
    }

    fn ingestPublishDiagnosticsJson(*_, json_msg: []const u8): usize ! LspLoopError {
        let cur = LoopJsonCursor { src: json_msg, pos: 0 };
        cur.expectChar('{') catch |e| return e;
        cur.skipWs();
        if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') return 0;

        let method_ok = false;
        let params_raw_opt: ([]const u8)? = null;
        while (true) {
            const key = cur.parseRawStringSlice() catch |e| return e;
            cur.expectChar(':') catch |e| return e;
            if (std.mem.eql(u8, key, "method")) {
                const m = cur.parseRawStringSlice() catch |e| return e;
                if (std.mem.eql(u8, m, "textDocument/publishDiagnostics")) {
                    method_ok = true;
                }
            } else if (std.mem.eql(u8, key, "params")) {
                params_raw_opt = cur.captureRawValue(0) catch |e| return e;
            } else {
                cur.skipValue(0) catch |e| return e;
            }
            cur.skipWs();
            if (cur.pos >= cur.src.len) return LspLoopError.ParseFailed;
            if (cur.src[cur.pos] == ',') {
                cur.pos += 1;
                continue;
            }
            if (cur.src[cur.pos] == '}') {
                cur.pos += 1;
                break;
            }
            return LspLoopError.ParseFailed;
        }
        if (!method_ok) return 0;
        const params_raw = params_raw_opt orelse return 0;

        let pcur = LoopJsonCursor { src: params_raw, pos: 0 };
        pcur.expectChar('{') catch |e| return e;
        pcur.skipWs();
        if (pcur.pos < pcur.src.len && pcur.src[pcur.pos] == '}') return 0;

        let uri_owned = OwnedBytes.init(_.alloc);
        let has_uri = false;
        let new_items = ManagedVec<LoopDiagnosticItem>.init(_.alloc);
        let has_diags = false;

        errdefer {
            let k: usize = 0;
            while (k < new_items.length()) : (k += 1) {
                if (d := new_items.atMut(k)) d.deinit();
            }
            new_items.deinit();
            uri_owned.deinit();
        }

        while (true) {
            const pkey = pcur.parseRawStringSlice() catch |e| return e;
            pcur.expectChar(':') catch |e| return e;
            if (std.mem.eql(u8, pkey, "uri")) {
                let parsed_uri = pcur.parseOwnedString(_.alloc) catch |e| return e;
                uri_owned.deinit();
                uri_owned = move parsed_uri;
                has_uri = true;
            } else if (std.mem.eql(u8, pkey, "diagnostics")) {
                pcur.expectChar('[') catch |e| return e;
                pcur.skipWs();
                has_diags = true;
                if (pcur.pos < pcur.src.len && pcur.src[pcur.pos] == ']') {
                    pcur.pos += 1;
                } else {
                    while (true) {
                        let diag = parseLoopDiagnostic(_.alloc, *pcur) catch |e| return e;
                        new_items.push(move diag) catch return LspLoopError.OutOfMemory;
                        pcur.skipWs();
                        if (pcur.pos >= pcur.src.len) return LspLoopError.ParseFailed;
                        if (pcur.src[pcur.pos] == ',') {
                            pcur.pos += 1;
                            continue;
                        }
                        if (pcur.src[pcur.pos] == ']') {
                            pcur.pos += 1;
                            break;
                        }
                        return LspLoopError.ParseFailed;
                    }
                }
            } else {
                pcur.skipValue(0) catch |e| return e;
            }
            pcur.skipWs();
            if (pcur.pos >= pcur.src.len) return LspLoopError.ParseFailed;
            if (pcur.src[pcur.pos] == ',') {
                pcur.pos += 1;
                continue;
            }
            if (pcur.src[pcur.pos] == '}') {
                pcur.pos += 1;
                break;
            }
            return LspLoopError.ParseFailed;
        }

        if (!has_uri || !has_diags) {
            let k: usize = 0;
            while (k < new_items.length()) : (k += 1) {
                if (d := new_items.atMut(k)) d.deinit();
            }
            new_items.deinit();
            uri_owned.deinit();
            return 0;
        }

        const ingested = new_items.length();
        let found_idx: usize? = null;
        let idx: usize = 0;
        while (idx < _.buckets.length()) : (idx += 1) {
            if (b := _.buckets.atMut(idx)) {
                if (std.mem.eql(u8, b.uri.asSlice(), uri_owned.asSlice())) {
                    found_idx = idx;
                    break;
                }
            }
        }

        if (ingested == 0) {
            if (fi := found_idx) {
                if (removed := _.buckets.orderedRemove(fi)) {
                    let dead = removed;
                    dead.deinit();
                }
            }
            new_items.deinit();
            uri_owned.deinit();
            return 0;
        }

        let bucket = LoopUriBucket {
            uri: move uri_owned,
            items: move new_items,
            active: true,
        };
        if (fi := found_idx) {
            if (old := _.buckets.atMut(fi)) {
                old.deinit();
                old.* = move bucket;
            }
        } else {
            _.buckets.push(move bucket) catch return LspLoopError.OutOfMemory;
        }
        return ingested;
    }

    /// Feeds raw LSP stdout wire bytes (supports split/partial TCP/pipe chunks),
    /// extracts complete JSON-RPC frames, and ingests `publishDiagnostics` notifications.
    /// Returns total diagnostics ingested from newly completed frames.
    pub fn feedWireBytes(*_, chunk: []const u8): usize ! LspLoopError {
        if (chunk.len > 0) {
            _.compactWireIfNeeded();
            _.wire_buf.appendSlice(chunk) catch return LspLoopError.OutOfMemory;
        }
        let frame = OwnedBytes.init(_.alloc);
        defer frame.deinit();
        let ingested: usize = 0;
        while (true) {
            const has_frame = _.popNextFrame(*frame) catch |e| return e;
            if (!has_frame) break;
            const n = _.ingestPublishDiagnosticsJson(frame.asSlice()) catch 0;
            ingested += n;
        }
        return ingested;
    }

    /// Evaluates current LSP diagnostics for `uri` and returns a structured `SelfHealVerdict`
    /// with a severity-prioritized, `max_chars`-bounded LLM repair prompt block when diagnostics exist.
    pub fn evaluateSelfHeal(
        *_,
        alloc: std.mem.Allocator,
        uri: []const u8,
        max_chars: usize,
    ): SelfHealVerdict ! LspLoopError {
        let verdict = SelfHealVerdict.init(alloc);
        errdefer verdict.deinit();

        let bucket_idx: usize? = null;
        const slice = _.buckets.asSlice();
        let bi: usize = 0;
        while (bi < slice.len) : (bi += 1) {
            if (std.mem.eql(u8, slice[bi].uri.asSlice(), uri)) {
                bucket_idx = bi;
                break;
            }
        }
        const bidx = bucket_idx orelse return verdict;
        const diags = slice[bidx].items.asSlice();
        verdict.total_diagnostics = diags.len;

        let i: usize = 0;
        while (i < diags.len) : (i += 1) {
            if (diags[i].severity == 1) {
                verdict.error_count += 1;
            } else if (diags[i].severity == 2) {
                verdict.warning_count += 1;
            }
        }

        verdict.needs_heal = verdict.error_count > 0;
        if (verdict.total_diagnostics == 0) return verdict;

        const cap_chars: usize = if (max_chars == 0) 2048 else max_chars;
        const display_path = loopStripFileUriPrefix(uri);
        const severities: [4]u8 = [1, 2, 3, 4];

        let line_buf = OwnedBytes.init(alloc);
        defer line_buf.deinit();

        let emitted: usize = 0;
        let truncated = false;
        let s_idx: usize = 0;
        while (s_idx < severities.len && !truncated) : (s_idx += 1) {
            const target_sev = severities[s_idx];
            let d_idx: usize = 0;
            while (d_idx < diags.len && !truncated) : (d_idx += 1) {
                const diag = &diags[d_idx];
                if (diag.severity != target_sev) continue;
                if (emitted >= 32) {
                    truncated = true;
                    break;
                }

                line_buf.clearRetainingCapacity();
                if (verdict.feedback.length() > 0) {
                    line_buf.appendByte('\n') catch return LspLoopError.OutOfMemory;
                }
                line_buf.appendFmt(
                    "{s}:{d}:{d} [{s}]",
                    .{ display_path, (diag.line as usize) + 1, (diag.character as usize) + 1, loopSeverityLabel(diag.severity) },
                ) catch return LspLoopError.OutOfMemory;
                const src_s = diag.source.asSlice();
                const code_s = diag.code.asSlice();
                if (src_s.len > 0 || code_s.len > 0) {
                    line_buf.appendSlice(" (") catch return LspLoopError.OutOfMemory;
                    if (src_s.len > 0) line_buf.appendSlice(src_s) catch return LspLoopError.OutOfMemory;
                    if (src_s.len > 0 && code_s.len > 0) line_buf.appendByte(' ') catch return LspLoopError.OutOfMemory;
                    if (code_s.len > 0) line_buf.appendSlice(code_s) catch return LspLoopError.OutOfMemory;
                    line_buf.appendByte(')') catch return LspLoopError.OutOfMemory;
                }
                line_buf.appendByte(' ') catch return LspLoopError.OutOfMemory;
                loopAppendSingleLine(*line_buf, diag.message.asSlice()) catch |e| return e;

                const cur_len = verdict.feedback.length();
                const line_s = line_buf.asSlice();
                if (cur_len + line_s.len <= cap_chars) {
                    verdict.feedback.appendSlice(line_s) catch return LspLoopError.OutOfMemory;
                    emitted += 1;
                } else {
                    const remaining = if (cap_chars > cur_len) (cap_chars - cur_len) else 0;
                    if (remaining >= 4 && line_s.len > 0) {
                        const take = remaining - 3;
                        verdict.feedback.appendSlice(line_s[0..take]) catch return LspLoopError.OutOfMemory;
                        verdict.feedback.appendSlice("...") catch return LspLoopError.OutOfMemory;
                    } else if (remaining > 0) {
                        const take = if (remaining < line_s.len) remaining else line_s.len;
                        verdict.feedback.appendSlice(line_s[0..take]) catch return LspLoopError.OutOfMemory;
                    }
                    truncated = true;
                    break;
                }
            }
        }

        return verdict;
    }

    /// Clears diagnostics for a URI (e.g. after a self-healing patch resolves all errors).
    pub fn clearUri(*_, uri: []const u8): bool {
        let i: usize = 0;
        while (i < _.buckets.length()) : (i += 1) {
            const matches = if (b := _.buckets.atMut(i)) std.mem.eql(u8, b.uri.asSlice(), uri) else false;
            if (matches) {
                if (removed := _.buckets.orderedRemove(i)) {
                    let dead = removed;
                    dead.deinit();
                    return true;
                }
            }
        }
        return false;
    }

    pub fn clearAll(*_) {
        let i: usize = 0;
        while (i < _.buckets.length()) : (i += 1) {
            if (b := _.buckets.atMut(i)) b.deinit();
        }
        _.buckets.clearRetainingCapacity();
    }

    pub fn uriDiagnosticCount(uri: []const u8): usize {
        const slice = _.buckets.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (std.mem.eql(u8, slice[i].uri.asSlice(), uri)) return slice[i].items.length();
        }
        return 0;
    }

    pub fn totalErrors(): usize {
        let cnt: usize = 0;
        const slice = _.buckets.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            const diags = slice[i].items.asSlice();
            let j: usize = 0;
            while (j < diags.len) : (j += 1) {
                if (diags[j].severity == 1) cnt += 1;
            }
        }
        return cnt;
    }

    pub fn totalWarnings(): usize {
        let cnt: usize = 0;
        const slice = _.buckets.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            const diags = slice[i].items.asSlice();
            let j: usize = 0;
            while (j < diags.len) : (j += 1) {
                if (diags[j].severity == 2) cnt += 1;
            }
        }
        return cnt;
    }
}
