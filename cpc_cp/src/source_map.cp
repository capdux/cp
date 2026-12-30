// cpc_cp/src/source_map.cp
// 1:1 lossless port of cpc/src/source_map.rs (SourceMap v1 JSON, lookup, stack-trace demangler)
// plus standard Base64-VLQ encoder/decoder and SourceMap v3 emitter for CP -> Zig mapping.

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { StrSlice, appendJsonEscaped } from "./diagnostic.cp";

pub err SourceMapError {
    OutOfMemory,
    InvalidJson,
    InvalidVlq,
    IoError,
}

// ============================================================================
// Base64-VLQ Encoding & Decoding (SourceMap v3 Specification)
// ============================================================================

const B64_CHARS: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

fn b64DecodeChar(ch: u8): i32? {
    if (ch >= 'A' && ch <= 'Z') return (ch - 'A') as i32;
    if (ch >= 'a' && ch <= 'z') return (ch - 'a' + 26) as i32;
    if (ch >= '0' && ch <= '9') return (ch - '0' + 52) as i32;
    if (ch == '+') return 62;
    if (ch == '/') return 63;
    return null;
}

/// Encodes a signed integer `value` into Base64-VLQ bytes appended to `out`.
pub fn encodeVlq(out: *OwnedBytes, value: i64): RaiiColError!void {
    let vlq: u64 = if (value < 0) ((@as(u64, @intCast(-value)) << 1) | 1) else (@as(u64, @intCast(value)) << 1);
    while (true) {
        let digit: u64 = vlq & 0x1F;
        vlq >>= 5;
        if (vlq > 0) {
            digit |= 0x20;
        }
        out.appendByte(B64_CHARS[digit as usize])?;
        if (vlq == 0) break;
    }
}

pub struct VlqDecodeResult {
    pub value: i64 = 0,
    pub next_pos: usize = 0,
}

/// Decodes a single Base64-VLQ signed integer starting at `input[pos]`.
pub fn decodeVlq(input: []const u8, pos: usize): SourceMapError!VlqDecodeResult {
    let idx = pos;
    let result: u64 = 0;
    let shift: u6 = 0;
    while (idx < input.len) {
        const digit_opt = b64DecodeChar(input[idx]);
        if (digit_opt == null) return SourceMapError.InvalidVlq;
        const digit = digit_opt.? as u64;
        idx += 1;
        const cont = (digit & 0x20) != 0;
        result |= (digit & 0x1F) << shift;
        if (!cont) {
            const is_neg = (result & 1) != 0;
            const mag = (result >> 1) as i64;
            return VlqDecodeResult{
                value: if (is_neg) -mag else mag,
                next_pos: idx,
            };
        }
        if (shift >= 55) return SourceMapError.InvalidVlq;
        shift += 5;
    }
    return SourceMapError.InvalidVlq;
}

// ============================================================================
// SourceMap Data Structures (Arena-backed, Strict-RAII 0-leak)
// ============================================================================

fn internStr(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const start = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: start, len: s.len as u32 };
}

pub struct SourceMapEntry {
    pub zig_line: u32 = 0,
    pub zig_col: u32 = 0,
    pub cp_file: StrSlice = StrSlice{},
    pub cp_line: u32 = 0,
    pub cp_col: u32 = 0,
    pub has_symbol: bool = false,
    pub symbol: StrSlice = StrSlice{},

    pub fn cpFileText(pool: []const u8): []const u8 {
        return _.cp_file.slice(pool);
    }

    pub fn symbolText(pool: []const u8): ([]const u8)? {
        if (!_.has_symbol) return null;
        return _.symbol.slice(pool);
    }
}

pub struct SourceMap {
    pub alloc: std.mem.Allocator,
    pub version: u32 = 1,
    pub cp_source: StrSlice = StrSlice{},
    pub zig_target: StrSlice = StrSlice{},
    pub mappings: ManagedVec<SourceMapEntry>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, cp_source: []const u8, zig_target: []const u8): RaiiColError!SourceMap {
        let pool = OwnedBytes.init(alloc);
        const cp_s = internStr(&pool, cp_source)?;
        const zig_s = internStr(&pool, zig_target)?;
        return SourceMap{
            alloc: alloc,
            version: 1,
            cp_source: cp_s,
            zig_target: zig_s,
            mappings: ManagedVec<SourceMapEntry>.init(alloc),
            pool: pool,
        };
    }

    ~init() {
        _.mappings.~init();
        _.pool.~init();
    }

    pub fn cpSourceText(): []const u8 {
        return _.cp_source.slice(_.pool.asSlice());
    }

    pub fn zigTargetText(): []const u8 {
        return _.zig_target.slice(_.pool.asSlice());
    }

    pub fn addEntry(
        *_,
        zig_line: u32,
        zig_col: u32,
        cp_file: []const u8,
        cp_line: u32,
        cp_col: u32,
        symbol: ([]const u8)?,
    ): RaiiColError!void {
        const f_ref = internStr(&_.pool, cp_file)?;
        let has_sym = false;
        let sym_ref = StrSlice{};
        if (s := symbol) {
            has_sym = true;
            sym_ref = internStr(&_.pool, s)?;
        }
        _.mappings.push(SourceMapEntry{
            zig_line: zig_line,
            zig_col: zig_col,
            cp_file: f_ref,
            cp_line: cp_line,
            cp_col: cp_col,
            has_symbol: has_sym,
            symbol: sym_ref,
        })?;
    }

    /// Lookup best matching CP source entry for a given Zig line number (1:1 parity with `SourceMap::lookup`).
    pub fn lookup(zig_line: u32): SourceMapEntry? {
        if (_.mappings.len == 0) return null;
        let has_best = false;
        let best = SourceMapEntry{};
        let i: usize = 0;
        while (i < _.mappings.len) : (i += 1) {
            const entry = _.mappings.items[i];
            if (entry.zig_line <= zig_line) {
                if (!has_best || entry.zig_line >= best.zig_line) {
                    best = entry;
                    has_best = true;
                }
            }
        }
        if (has_best) return best;
        return null;
    }

    /// Serializes this `SourceMap` to pretty JSON (1:1 parity with `cpc/src/source_map.rs::to_json`).
    pub fn toJson(out: *OwnedBytes): RaiiColError!void {
        const pool = _.pool.asSlice();
        out.appendFmt("{{\n  \"version\": {d},\n  \"cp_source\": ", .{_.version})?;
        appendJsonEscaped(out, _.cp_source.slice(pool))?;
        out.appendSlice(",\n  \"zig_target\": ")?;
        appendJsonEscaped(out, _.zig_target.slice(pool))?;
        out.appendSlice(",\n  \"mappings\": [")?;
        if (_.mappings.len > 0) {
            out.appendByte('\n')?;
        }
        let i: usize = 0;
        while (i < _.mappings.len) : (i += 1) {
            const e = _.mappings.items[i];
            out.appendFmt("    {{\n      \"zig_line\": {d},\n      \"zig_col\": {d},\n      \"cp_file\": ", .{ e.zig_line, e.zig_col })?;
            appendJsonEscaped(out, e.cp_file.slice(pool))?;
            out.appendFmt(",\n      \"cp_line\": {d},\n      \"cp_col\": {d}", .{ e.cp_line, e.cp_col })?;
            if (e.has_symbol) {
                out.appendSlice(",\n      \"symbol\": ")?;
                appendJsonEscaped(out, e.symbol.slice(pool))?;
            }
            out.appendSlice("\n    }")?;
            if (i + 1 < _.mappings.len) {
                out.appendByte(',')?;
            }
            out.appendByte('\n')?;
        }
        if (_.mappings.len > 0) {
            out.appendSlice("  ]\n}")?;
        } else {
            out.appendSlice("]\n}")?;
        }
    }

    /// Emits a standard SourceMap v3 JSON document with Base64-VLQ `mappings` for CP -> Zig mapping.
    pub fn toSourceMapV3Json(out: *OwnedBytes): RaiiColError!void {
        const pool = _.pool.asSlice();
        let src_index = ManagedStringMap<u32>.init(_.alloc);
        let sources = ManagedVec<StrSlice>.init(_.alloc);
        let name_index = ManagedStringMap<u32>.init(_.alloc);
        let names = ManagedVec<StrSlice>.init(_.alloc);

        // Register primary cp_source first if non-empty
        if (!_.cp_source.isEmpty()) {
            const s = _.cp_source.slice(pool);
            src_index.put(s, 0)?;
            sources.push(_.cp_source)?;
        }

        let i: usize = 0;
        while (i < _.mappings.len) : (i += 1) {
            const e = _.mappings.items[i];
            const ftxt = e.cp_file.slice(pool);
            if (!src_index.contains(ftxt)) {
                const idx = sources.len as u32;
                src_index.put(ftxt, idx)?;
                sources.push(e.cp_file)?;
            }
            if (e.has_symbol) {
                const stxt = e.symbol.slice(pool);
                if (!name_index.contains(stxt)) {
                    const nidx = names.len as u32;
                    name_index.put(stxt, nidx)?;
                    names.push(e.symbol)?;
                }
            }
        }

        // Build VLQ mappings string (sorted by zig_line/zig_col order as appended)
        let vlq_buf = OwnedBytes.init(_.alloc);
        let cur_gen_line: u32 = 1;
        let prev_gen_col: i64 = 0;
        let prev_src_idx: i64 = 0;
        let prev_orig_line: i64 = 0;
        let prev_orig_col: i64 = 0;
        let prev_name_idx: i64 = 0;
        let line_has_seg = false;

        let mi: usize = 0;
        while (mi < _.mappings.len) : (mi += 1) {
            const e = _.mappings.items[mi];
            const gen_line = if (e.zig_line > 0) e.zig_line else 1;
            while (cur_gen_line < gen_line) : (cur_gen_line += 1) {
                vlq_buf.appendByte(';')?;
                prev_gen_col = 0;
                line_has_seg = false;
            }
            if (line_has_seg) {
                vlq_buf.appendByte(',')?;
            }
            const gen_col: i64 = if (e.zig_col > 0) ((e.zig_col - 1) as i64) else 0;
            const s_idx: i64 = (src_index.get(e.cp_file.slice(pool)) orelse 0) as i64;
            const orig_line: i64 = if (e.cp_line > 0) ((e.cp_line - 1) as i64) else 0;
            const orig_col: i64 = if (e.cp_col > 0) ((e.cp_col - 1) as i64) else 0;

            encodeVlq(&vlq_buf, gen_col - prev_gen_col)?;
            encodeVlq(&vlq_buf, s_idx - prev_src_idx)?;
            encodeVlq(&vlq_buf, orig_line - prev_orig_line)?;
            encodeVlq(&vlq_buf, orig_col - prev_orig_col)?;

            prev_gen_col = gen_col;
            prev_src_idx = s_idx;
            prev_orig_line = orig_line;
            prev_orig_col = orig_col;

            if (e.has_symbol) {
                const n_idx: i64 = (name_index.get(e.symbol.slice(pool)) orelse 0) as i64;
                encodeVlq(&vlq_buf, n_idx - prev_name_idx)?;
                prev_name_idx = n_idx;
            }
            line_has_seg = true;
        }

        out.appendSlice("{\"version\":3,\"file\":")?;
        appendJsonEscaped(out, _.zig_target.slice(pool))?;
        out.appendSlice(",\"sources\":[")?;
        let si: usize = 0;
        while (si < sources.len) : (si += 1) {
            if (si > 0) out.appendByte(',')?;
            appendJsonEscaped(out, sources.items[si].slice(pool))?;
        }
        out.appendSlice("],\"names\":[")?;
        let ni: usize = 0;
        while (ni < names.len) : (ni += 1) {
            if (ni > 0) out.appendByte(',')?;
            appendJsonEscaped(out, names.items[ni].slice(pool))?;
        }
        out.appendSlice("],\"mappings\":")?;
        appendJsonEscaped(out, vlq_buf.asSlice())?;
        out.appendByte('}')?;
    }

    /// Parses a `SourceMap` from JSON text (1:1 parity with `SourceMap::from_json`).
    pub static fn fromJson(alloc: std.mem.Allocator, json_str: []const u8): SourceMapError!SourceMap {
        let p = SmJsonParser{ src: json_str, pos: 0 };
        p.skipWs();
        if (!p.expectByte('{')) return SourceMapError.InvalidJson;

        let sm = SourceMap.init(alloc, "", "") catch return SourceMapError.OutOfMemory;
        let key_buf = OwnedBytes.init(alloc);
        let val_buf = OwnedBytes.init(alloc);

        let first = true;
        while (true) {
            p.skipWs();
            if (p.peek() == '}') {
                p.pos += 1;
                break;
            }
            if (!first) {
                if (!p.expectByte(',')) return SourceMapError.InvalidJson;
                p.skipWs();
            }
            first = false;

            key_buf.clear();
            if (!p.parseString(&key_buf)) return SourceMapError.InvalidJson;
            p.skipWs();
            if (!p.expectByte(':')) return SourceMapError.InvalidJson;
            p.skipWs();

            const key = key_buf.asSlice();
            if (std.mem.eql(u8, key, "version")) {
                const v = p.parseU32() orelse return SourceMapError.InvalidJson;
                sm.version = v;
            } else if (std.mem.eql(u8, key, "cp_source")) {
                val_buf.clear();
                if (!p.parseString(&val_buf)) return SourceMapError.InvalidJson;
                sm.cp_source = internStr(&sm.pool, val_buf.asSlice()) catch return SourceMapError.OutOfMemory;
            } else if (std.mem.eql(u8, key, "zig_target")) {
                val_buf.clear();
                if (!p.parseString(&val_buf)) return SourceMapError.InvalidJson;
                sm.zig_target = internStr(&sm.pool, val_buf.asSlice()) catch return SourceMapError.OutOfMemory;
            } else if (std.mem.eql(u8, key, "mappings")) {
                if (!p.expectByte('[')) return SourceMapError.InvalidJson;
                let first_m = true;
                while (true) {
                    p.skipWs();
                    if (p.peek() == ']') {
                        p.pos += 1;
                        break;
                    }
                    if (!first_m) {
                        if (!p.expectByte(',')) return SourceMapError.InvalidJson;
                        p.skipWs();
                    }
                    first_m = false;
                    parseMappingEntry(&p, alloc, &sm)?;
                }
            } else {
                if (!p.skipValue()) return SourceMapError.InvalidJson;
            }
        }
        return sm;
    }

    /// Loads a `SourceMap` from a `.map` JSON file on disk (1:1 parity with `SourceMap::from_file`).
    pub static fn fromFile(alloc: std.mem.Allocator, path: []const u8): SourceMapError!SourceMap {
        let content = OwnedBytes.init(alloc);
        if (!readFileInto(path, &content)) return SourceMapError.IoError;
        return SourceMap.fromJson(alloc, content.asSlice());
    }
}

// ============================================================================
// Minimal Strict JSON Parser for SourceMap
// ============================================================================

struct SmJsonParser {
    src: []const u8,
    pos: usize = 0,

    fn peek(): u8 {
        if (_.pos >= _.src.len) return 0;
        return _.src[_.pos];
    }

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const b = _.src[_.pos];
            if (b == ' ' || b == '\t' || b == '\r' || b == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn expectByte(*_, ch: u8): bool {
        if (_.pos < _.src.len && _.src[_.pos] == ch) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn parseString(*_, out: *OwnedBytes): bool {
        if (!_.expectByte('"')) return false;
        while (_.pos < _.src.len) {
            const b = _.src[_.pos];
            _.pos += 1;
            if (b == '"') return true;
            if (b == '\\') {
                if (_.pos >= _.src.len) return false;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') { out.appendByte('"') catch return false; }
                else if (esc == '\\') { out.appendByte('\\') catch return false; }
                else if (esc == '/') { out.appendByte('/') catch return false; }
                else if (esc == 'n') { out.appendByte('\n') catch return false; }
                else if (esc == 'r') { out.appendByte('\r') catch return false; }
                else if (esc == 't') { out.appendByte('\t') catch return false; }
                else if (esc == 'u' && _.pos + 4 <= _.src.len) {
                    const hex = _.src[_.pos .. _.pos + 4];
                    _.pos += 4;
                    const cp = std.fmt.parseInt(u21, hex, 16) catch return false;
                    let ubuf: [4]u8 = [0; 4];
                    const n = std.unicode.utf8Encode(cp, &ubuf) catch return false;
                    out.appendSlice(ubuf[0..n]) catch return false;
                } else {
                    out.appendByte(esc) catch return false;
                }
            } else {
                out.appendByte(b) catch return false;
            }
        }
        return false;
    }

    fn parseU32(*_): u32? {
        const start = _.pos;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') : (_.pos += 1) {}
        if (_.pos == start) return null;
        return std.fmt.parseInt(u32, _.src[start.._.pos], 10) catch null;
    }

    fn skipValue(*_): bool {
        _.skipWs();
        if (_.pos >= _.src.len) return false;
        const b = _.src[_.pos];
        if (b == '"') {
            _.pos += 1;
            while (_.pos < _.src.len) {
                const c = _.src[_.pos];
                _.pos += 1;
                if (c == '\\' && _.pos < _.src.len) { _.pos += 1; continue; }
                if (c == '"') return true;
            }
            return false;
        }
        if (b == '{') {
            _.pos += 1;
            let first = true;
            while (true) {
                _.skipWs();
                if (_.peek() == '}') { _.pos += 1; return true; }
                if (!first) { if (!_.expectByte(',')) return false; _.skipWs(); }
                first = false;
                if (!_.skipValue()) return false;
                _.skipWs();
                if (!_.expectByte(':')) return false;
                if (!_.skipValue()) return false;
            }
        }
        if (b == '[') {
            _.pos += 1;
            let first = true;
            while (true) {
                _.skipWs();
                if (_.peek() == ']') { _.pos += 1; return true; }
                if (!first) { if (!_.expectByte(',')) return false; _.skipWs(); }
                first = false;
                if (!_.skipValue()) return false;
            }
        }
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ',' || c == '}' || c == ']' || c == ' ' || c == '\t' || c == '\r' || c == '\n') break;
            _.pos += 1;
        }
        return true;
    }
}

fn parseMappingEntry(p: *SmJsonParser, alloc: std.mem.Allocator, sm: *SourceMap): SourceMapError!void {
    if (!p.expectByte('{')) return SourceMapError.InvalidJson;
    let zig_line: u32 = 0;
    let zig_col: u32 = 0;
    let cp_line: u32 = 0;
    let cp_col: u32 = 0;
    let cp_file = OwnedBytes.init(alloc);
    let sym = OwnedBytes.init(alloc);
    let has_sym = false;
    let key_buf = OwnedBytes.init(alloc);

    let first = true;
    while (true) {
        p.skipWs();
        if (p.peek() == '}') {
            p.pos += 1;
            break;
        }
        if (!first) {
            if (!p.expectByte(',')) return SourceMapError.InvalidJson;
            p.skipWs();
        }
        first = false;

        key_buf.clear();
        if (!p.parseString(&key_buf)) return SourceMapError.InvalidJson;
        p.skipWs();
        if (!p.expectByte(':')) return SourceMapError.InvalidJson;
        p.skipWs();

        const key = key_buf.asSlice();
        if (std.mem.eql(u8, key, "zig_line")) {
            zig_line = p.parseU32() orelse return SourceMapError.InvalidJson;
        } else if (std.mem.eql(u8, key, "zig_col")) {
            zig_col = p.parseU32() orelse return SourceMapError.InvalidJson;
        } else if (std.mem.eql(u8, key, "cp_line")) {
            cp_line = p.parseU32() orelse return SourceMapError.InvalidJson;
        } else if (std.mem.eql(u8, key, "cp_col")) {
            cp_col = p.parseU32() orelse return SourceMapError.InvalidJson;
        } else if (std.mem.eql(u8, key, "cp_file")) {
            cp_file.clear();
            if (!p.parseString(&cp_file)) return SourceMapError.InvalidJson;
        } else if (std.mem.eql(u8, key, "symbol")) {
            if (std.mem.startsWith(u8, p.src[p.pos..], "null")) {
                p.pos += 4;
                has_sym = false;
            } else {
                sym.clear();
                if (!p.parseString(&sym)) return SourceMapError.InvalidJson;
                has_sym = true;
            }
        } else {
            if (!p.skipValue()) return SourceMapError.InvalidJson;
        }
    }

    const sym_opt: ([]const u8)? = if (has_sym) sym.asSlice() else null;
    sm.addEntry(zig_line, zig_col, cp_file.asSlice(), cp_line, cp_col, sym_opt) catch return SourceMapError.OutOfMemory;
}

// ============================================================================
// File I/O & Stack Trace Demangler (1:1 parity with cpc/src/source_map.rs)
// ============================================================================

fn readFileInto(path: []const u8, out: *OwnedBytes): bool {
    out.clear();
    const io = std.Io.Threaded.global_single_threaded.io();
    const f = std.Io.Dir.openFile(.cwd(), io, path, .{}) catch return false;
    defer f.close(io);
    const st = f.stat(io) catch return false;
    const size = st.size as usize;
    if (size == 0) return true;
    out.reserve(size) catch return false;
    out.len = size;
    out.items = out.buf[0..size];
    const n = f.readPositionalAll(io, out.items, 0) catch {
        out.clear();
        return false;
    };
    out.truncate(n);
    return true;
}

fn pathBasename(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[idx + 1 ..];
    }
    return path;
}

fn trimLeftSpaces(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r')) : (i += 1) {}
    return s[i..];
}

fn trimBothSpaces(s: []const u8): []const u8 {
    const left = trimLeftSpaces(s);
    let end = left.len;
    while (end > 0 && (left[end - 1] == ' ' || left[end - 1] == '\t' || left[end - 1] == '\r')) : (end -= 1) {}
    return left[0..end];
}

fn appendReplaced(out: *OwnedBytes, input: []const u8, needle: []const u8, replacement: []const u8): RaiiColError!void {
    if (needle.len == 0) {
        out.appendSlice(input)?;
        return;
    }
    let pos: usize = 0;
    while (pos < input.len) {
        if (rel := std.mem.indexOf(u8, input[pos..], needle)) {
            out.appendSlice(input[pos .. pos + rel])?;
            out.appendSlice(replacement)?;
            pos += rel + needle.len;
        } else {
            out.appendSlice(input[pos..])?;
            break;
        }
    }
}

pub struct ParsedTraceLine {
    pub prefix: []const u8 = "",
    pub zig_file: []const u8 = "",
    pub zig_line: u32 = 0,
    pub zig_col: u32 = 0,
    pub rest: []const u8 = "",
}

pub fn parseTraceLine(line: []const u8): ParsedTraceLine? {
    let colons: [64]usize = [0; 64];
    let n_colons: usize = 0;
    let i: usize = 0;
    while (i < line.len && n_colons < colons.len) : (i += 1) {
        if (line[i] == ':') {
            colons[n_colons] = i;
            n_colons += 1;
        }
    }
    if (n_colons < 3) return null;

    let k: usize = 0;
    while (k + 2 < n_colons) : (k += 1) {
        const c1 = colons[k];
        const c2 = colons[k + 1];
        const c3 = colons[k + 2];

        const file_part = line[0..c1];
        const line_part = line[c1 + 1 .. c2];
        const col_part = line[c2 + 1 .. c3];
        const rest_part = line[c3 + 1 ..];

        const l_num = std.fmt.parseInt(u32, line_part, 10) catch continue;
        const c_num = std.fmt.parseInt(u32, col_part, 10) catch continue;
        const trimmed_file = trimBothSpaces(file_part);
        if (std.mem.endsWith(u8, trimmed_file, ".zig")) {
            const trimmed_left = trimLeftSpaces(file_part);
            const prefix_len = file_part.len - trimmed_left.len;
            return ParsedTraceLine{
                prefix: file_part[0..prefix_len],
                zig_file: trimmed_file,
                zig_line: l_num,
                zig_col: c_num,
                rest: rest_part,
            };
        }
    }
    return null;
}

pub fn findSourceMapForZig(alloc: std.mem.Allocator, zig_path: []const u8): SourceMap? {
    let cand = OwnedBytes.init(alloc);
    // 1. <stem>.zig.map or <zig_path>.map
    cand.appendSlice(zig_path) catch return null;
    cand.appendSlice(".map") catch return null;
    if (sm := SourceMap.fromFile(alloc, cand.asSlice()) catch null) {
        return sm;
    }
    // 2. <stem>.map (replace .zig with .map)
    if (std.mem.endsWith(u8, zig_path, ".zig")) {
        cand.clear();
        cand.appendSlice(zig_path[0 .. zig_path.len - 4]) catch return null;
        cand.appendSlice(".map") catch return null;
        if (sm := SourceMap.fromFile(alloc, cand.asSlice()) catch null) {
            return sm;
        }
    }
    return null;
}

fn splitLines(alloc: std.mem.Allocator, text: []const u8): RaiiColError!ManagedVec<[]const u8> {
    let lines = ManagedVec<[]const u8>.init(alloc);
    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\n') {
            let end = i;
            if (end > start && text[end - 1] == '\r') end -= 1;
            lines.push(text[start..end])?;
            start = i + 1;
        }
    }
    if (start < text.len) {
        let end = text.len;
        if (end > start && text[end - 1] == '\r') end -= 1;
        lines.push(text[start..end])?;
    }
    return lines;
}

/// Demangles a Zig stack trace string back to CP file/line/col locations using source maps.
pub fn demangleStackTrace(
    alloc: std.mem.Allocator,
    trace: []const u8,
    explicit_map: (&SourceMap)?,
): RaiiColError!OwnedBytes {
    let lines = splitLines(alloc, trace)?;
    let out = OwnedBytes.init(alloc);
    let cp_buf = OwnedBytes.init(alloc);
    let out_lines: usize = 0;
    let i: usize = 0;

    while (i < lines.len) {
        const line = lines.items[i];
        let matched = false;

        if (parsed := parseTraceLine(line)) {
            let owned_map: SourceMap? = null;
            let entry_opt: SourceMapEntry? = null;
            let entry_pool: []const u8 = "";

            if (em := explicit_map) {
                entry_opt = em.lookup(parsed.zig_line);
                entry_pool = em.pool.asSlice();
            } else {
                owned_map = findSourceMapForZig(alloc, parsed.zig_file);
                if (om := owned_map) {
                    entry_opt = om.lookup(parsed.zig_line);
                    entry_pool = om.pool.asSlice();
                }
            }

            if (entry := entry_opt) {
                const cp_file_display = entry.cpFileText(entry_pool);
                const short_cp = pathBasename(cp_file_display);
                const zig_short = pathBasename(parsed.zig_file);

                if (out_lines > 0) out.appendByte('\n')?;
                out.appendSlice(parsed.prefix)?;
                out.appendFmt("{s}:{d}:{d}:", .{ cp_file_display, entry.cp_line, entry.cp_col })?;
                appendReplaced(&out, parsed.rest, zig_short, short_cp)?;
                out_lines += 1;

                if (i + 1 < lines.len && std.mem.indexOf(u8, lines.items[i + 1], "0x") == null) {
                    if (readFileInto(cp_file_display, &cp_buf)) {
                        let cp_lines = splitLines(alloc, cp_buf.asSlice())?;
                        if (entry.cp_line > 0 && (entry.cp_line as usize) <= cp_lines.len) {
                            const code_line = cp_lines.items[(entry.cp_line - 1) as usize];
                            out.appendSlice("\n    ")?;
                            out.appendSlice(code_line)?;
                            out.appendByte('\n')?;
                            const spaces: usize = (if (entry.cp_col > 0) (entry.cp_col - 1) else 0) as usize + 4;
                            let sp: usize = 0;
                            while (sp < spaces) : (sp += 1) {
                                out.appendByte(' ')?;
                            }
                            out.appendByte('^')?;
                            out_lines += 2;
                            i += 1;
                            if (i + 1 < lines.len && std.mem.startsWith(u8, trimLeftSpaces(lines.items[i + 1]), "^")) {
                                i += 1;
                            }
                        }
                    }
                }
                if (owned_map != null) {
                    let om_mut = owned_map.?;
                    om_mut.~init();
                }
                matched = true;
                i += 1;
            } else {
                if (owned_map != null) {
                    let om_mut = owned_map.?;
                    om_mut.~init();
                }
            }
        }

        if (!matched) {
            if (out_lines > 0) out.appendByte('\n')?;
            out.appendSlice(line)?;
            out_lines += 1;
            i += 1;
        }
    }

    return out;
}
