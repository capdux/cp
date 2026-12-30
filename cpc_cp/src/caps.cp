// cpc_cp/src/caps.cp
// 1:1 lossless port of cpc/src/caps.rs:
// Package Capability & FFI Boundary Enforcement for CP (`--caps`, `--deny-ffi` [E0240],
// `--deny-unsafe` [E0241], capability denial [E0242], manifest `cap.json` loading,
// and full AST capability audit over `AstPool` + `Module`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "./span.cp";
import { StrSlice, DiagnosticBag } from "./diagnostic.cp";
import {
    IdRange,
    Module, ModuleItemId, DeclId, ClassId, FuncId, StmtId, ExprId,
    BlockStmt, Field
} from "./ast.cp";
import { AstPool } from "./ast_pool.cp";

// ============================================================================
// CapKind & PackageCaps Policy Model
// ============================================================================

pub enum CapKind: u8 {
    Fs = 0,
    Net = 1,
    Process = 2,
    Env = 3,
    Stdio = 4,
    Clock = 5,
    Random = 6,
    Ffi = 7,
    Unsafe = 8,

    pub fn asStr(): []const u8 {
        return match (_) {
            CapKind.Fs => "fs",
            CapKind.Net => "net",
            CapKind.Process => "process",
            CapKind.Env => "env",
            CapKind.Stdio => "stdio",
            CapKind.Clock => "clock",
            CapKind.Random => "random",
            CapKind.Ffi => "ffi",
            CapKind.Unsafe => "unsafe",
        };
    }

    pub fn bit(): u16 {
        const shift: u4 = @intCast(@intFromEnum(_));
        return @as(u16, 1) << shift;
    }

    pub static fn fromName(raw: []const u8): CapKind? {
        const s = trimAscii(raw);
        if (eqlAsciiLower(s, "fs") || eqlAsciiLower(s, "filesystem")) return CapKind.Fs;
        if (eqlAsciiLower(s, "net") || eqlAsciiLower(s, "network") || eqlAsciiLower(s, "http")
            || eqlAsciiLower(s, "ws") || eqlAsciiLower(s, "tls") || eqlAsciiLower(s, "dns"))
        {
            return CapKind.Net;
        }
        if (eqlAsciiLower(s, "process") || eqlAsciiLower(s, "proc")
            || eqlAsciiLower(s, "shell") || eqlAsciiLower(s, "exec"))
        {
            return CapKind.Process;
        }
        if (eqlAsciiLower(s, "env")) return CapKind.Env;
        if (eqlAsciiLower(s, "stdio") || eqlAsciiLower(s, "io")) return CapKind.Stdio;
        if (eqlAsciiLower(s, "clock") || eqlAsciiLower(s, "time")) return CapKind.Clock;
        if (eqlAsciiLower(s, "random") || eqlAsciiLower(s, "rand")) return CapKind.Random;
        if (eqlAsciiLower(s, "ffi") || eqlAsciiLower(s, "c")) return CapKind.Ffi;
        if (eqlAsciiLower(s, "unsafe")) return CapKind.Unsafe;
        return null;
    }
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

fn asciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn eqlAsciiLower(s: []const u8, lower_target: []const u8): bool {
    if (s.len != lower_target.len) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (asciiLower(s[i]) != lower_target[i]) return false;
    }
    return true;
}

pub struct CapsParseResult {
    pub ok: bool = true,
    pub caps: ManagedVec<CapKind>,
    pub caps_mask: u16 = 0,
    pub err_msg: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): CapsParseResult {
        return CapsParseResult{
            ok: true,
            caps: ManagedVec<CapKind>.init(alloc),
            caps_mask: 0,
            err_msg: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.caps.~init();
        _.err_msg.~init();
    }
}

/// Parses a comma-separated capability list (e.g. `"fs,net,clock"` or `"none"` / `""`).
pub fn parseCapsCsv(alloc: std.mem.Allocator, csv: []const u8): RaiiColError!CapsParseResult {
    let res = CapsParseResult.init(alloc);
    const trimmed = trimAscii(csv);
    if (trimmed.len == 0 || eqlAsciiLower(trimmed, "none")) {
        return res;
    }

    let start: usize = 0;
    let i: usize = 0;
    while (i <= trimmed.len) : (i += 1) {
        if (i == trimmed.len || trimmed[i] == ',') {
            const part = trimAscii(trimmed[start..i]);
            start = i + 1;
            if (part.len == 0) continue;
            if (cap := CapKind.fromName(part)) {
                const bit = cap.bit();
                if ((res.caps_mask & bit) == 0) {
                    res.caps_mask |= bit;
                    res.caps.push(cap)?;
                }
            } else {
                res.ok = false;
                res.err_msg.appendFmt(
                    "unknown capability '{s}'; valid capabilities are: fs, net, process, env, stdio, clock, random, ffi, unsafe (or 'none')",
                    .{part},
                )?;
                return res;
            }
        }
    }
    return res;
}

pub struct PackageCaps {
    /// When `false`, unrestricted for normal capabilities (full backwards compatibility).
    /// When `true`, only capabilities whose bit is set in `caps_mask` are granted.
    pub has_caps: bool = false,
    pub caps_mask: u16 = 0,
    pub allow_ffi: bool = true,
    pub allow_unsafe: bool = true,

    pub static fn unrestricted(): PackageCaps {
        return PackageCaps{
            has_caps: false,
            caps_mask: 0,
            allow_ffi: true,
            allow_unsafe: true,
        };
    }

    pub static fn fromSlice(list: []const CapKind, allow_ffi: bool, allow_unsafe: bool): PackageCaps {
        let mask: u16 = 0;
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            mask |= list[i].bit();
        }
        return PackageCaps{
            has_caps: true,
            caps_mask: mask,
            allow_ffi: allow_ffi,
            allow_unsafe: allow_unsafe,
        };
    }

    pub fn isRestricted(): bool {
        return _.has_caps || !_.allow_ffi || !_.allow_unsafe;
    }

    pub fn allowsFfi(): bool {
        if (!_.allow_ffi) return false;
        if (!_.has_caps) return true;
        return (_.caps_mask & CapKind.Ffi.bit()) != 0;
    }

    pub fn allowsUnsafe(): bool {
        if (!_.allow_unsafe) return false;
        if (!_.has_caps) return true;
        return (_.caps_mask & CapKind.Unsafe.bit()) != 0;
    }

    pub fn allowsCap(cap: CapKind): bool {
        if (cap == CapKind.Ffi) return _.allowsFfi();
        if (cap == CapKind.Unsafe) return _.allowsUnsafe();
        if (!_.has_caps) return true;
        return (_.caps_mask & cap.bit()) != 0;
    }

    pub fn withCliOverrides(
        cli_has_caps: bool,
        cli_caps_mask: u16,
        deny_ffi: bool,
        deny_unsafe: bool,
    ): PackageCaps {
        let out = _;
        if (cli_has_caps) {
            out.has_caps = true;
            out.caps_mask = cli_caps_mask;
        }
        if (deny_ffi) out.allow_ffi = false;
        if (deny_unsafe) out.allow_unsafe = false;
        return out;
    }

    pub fn formatGranted(out: *OwnedBytes): RaiiColError!void {
        if (!_.has_caps) {
            out.appendSlice("all")?;
            return;
        }
        if (_.caps_mask == 0) {
            out.appendSlice("none")?;
            return;
        }
        const order: [9]CapKind = [
            CapKind.Fs,
            CapKind.Net,
            CapKind.Process,
            CapKind.Env,
            CapKind.Stdio,
            CapKind.Clock,
            CapKind.Random,
            CapKind.Ffi,
            CapKind.Unsafe,
        ];
        let count: usize = 0;
        let i: usize = 0;
        while (i < order.len) : (i += 1) {
            if ((_.caps_mask & order[i].bit()) != 0) {
                if (count > 0) out.appendSlice(", ")?;
                out.appendSlice(order[i].asStr())?;
                count += 1;
            }
        }
    }
}

// ============================================================================
// Capability Violations & Diagnostic Integration
// ============================================================================

fn internSlice(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const start = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: start, len: s.len as u32 };
}

pub struct CapViolation {
    pub code: StrSlice = StrSlice{},
    pub cap: CapKind = CapKind.Fs,
    pub message: StrSlice = StrSlice{},
    pub file: StrSlice = StrSlice{},
    pub span: Span = Span.empty(),
    pub cause: StrSlice = StrSlice{},
    pub help: StrSlice = StrSlice{},
    pub suggestion: StrSlice = StrSlice{},

    pub fn codeText(pool: []const u8): []const u8 { return _.code.slice(pool); }
    pub fn messageText(pool: []const u8): []const u8 { return _.message.slice(pool); }
    pub fn fileText(pool: []const u8): []const u8 { return _.file.slice(pool); }
    pub fn causeText(pool: []const u8): []const u8 { return _.cause.slice(pool); }
    pub fn helpText(pool: []const u8): []const u8 { return _.help.slice(pool); }
    pub fn suggestionText(pool: []const u8): []const u8 { return _.suggestion.slice(pool); }
}

pub struct CapViolationBag {
    pub alloc: std.mem.Allocator,
    pub items: ManagedVec<CapViolation>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): CapViolationBag {
        return CapViolationBag{
            alloc: alloc,
            items: ManagedVec<CapViolation>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.items.~init();
        _.pool.~init();
    }

    pub fn count(): usize { return _.items.len; }
    pub fn isEmpty(): bool { return _.items.len == 0; }

    /// Converts all recorded violations into 3-part AI-First diagnostics inside `diags`.
    pub fn pushIntoDiagnostics(diags: *DiagnosticBag): RaiiColError!void {
        const pool = _.pool.asSlice();
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            const v = _.items.items[i];
            const idx = diags.add(v.codeText(pool), v.messageText(pool))?;
            diags.setSpan(idx, v.span);
            diags.setCause(idx, v.causeText(pool))?;
            diags.setHelp(idx, v.helpText(pool))?;
            diags.setSuggestion(idx, v.suggestionText(pool))?;
        }
    }
}

// ============================================================================
// Import Capability Mapping
// ============================================================================

/// Maps a CP import source specifier (e.g. `"cap:fs"`, `"cap:http/server"`) to its capability.
pub fn requiredCapForImport(source: []const u8): CapKind? {
    if (!std.mem.startsWith(u8, source, "cap:")) return null;
    const rest = source[4..];
    let top = rest;
    if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
        top = rest[0..slash];
    }
    top = trimAscii(top);
    if (std.mem.eql(u8, top, "fs")) return CapKind.Fs;
    if (std.mem.eql(u8, top, "net") || std.mem.eql(u8, top, "http")
        || std.mem.eql(u8, top, "ws") || std.mem.eql(u8, top, "tls")
        || std.mem.eql(u8, top, "dns"))
    {
        return CapKind.Net;
    }
    if (std.mem.eql(u8, top, "process") || std.mem.eql(u8, top, "shell")
        || std.mem.eql(u8, top, "exec"))
    {
        return CapKind.Process;
    }
    if (std.mem.eql(u8, top, "env")) return CapKind.Env;
    if (std.mem.eql(u8, top, "io") || std.mem.eql(u8, top, "stdio")) return CapKind.Stdio;
    if (std.mem.eql(u8, top, "time") || std.mem.eql(u8, top, "clock")) return CapKind.Clock;
    if (std.mem.eql(u8, top, "rand") || std.mem.eql(u8, top, "random")) return CapKind.Random;
    return null;
}

// ============================================================================
// cap.json Manifest Capability Loader (Zero-Dependency JSON Scanner)
// ============================================================================

struct CapsJsonCursor {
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

    fn consume(*_, ch: u8): bool {
        if (_.pos < _.src.len && _.src[_.pos] == ch) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn readStringSlice(*_): ([]const u8)? {
        if (!_.consume('"')) return null;
        const start = _.pos;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '\\' && _.pos + 1 < _.src.len) {
                _.pos += 2;
                continue;
            }
            if (c == '"') {
                const res = _.src[start.._.pos];
                _.pos += 1;
                return res;
            }
            _.pos += 1;
        }
        return null;
    }

    fn readBool(*_): bool? {
        if (std.mem.startsWith(u8, _.src[_.pos..], "true")) {
            _.pos += 4;
            return true;
        }
        if (std.mem.startsWith(u8, _.src[_.pos..], "false")) {
            _.pos += 5;
            return false;
        }
        return null;
    }

    fn skipValue(*_): bool {
        _.skipWs();
        if (_.pos >= _.src.len) return false;
        const b = _.src[_.pos];
        if (b == '"') return _.readStringSlice() != null;
        if (b == '{') {
            _.pos += 1;
            let first = true;
            while (true) {
                _.skipWs();
                if (_.peek() == '}') { _.pos += 1; return true; }
                if (!first) { if (!_.consume(',')) return false; _.skipWs(); }
                first = false;
                if (_.readStringSlice() == null) return false;
                _.skipWs();
                if (!_.consume(':')) return false;
                if (!_.skipValue()) return false;
            }
        }
        if (b == '[') {
            _.pos += 1;
            let first = true;
            while (true) {
                _.skipWs();
                if (_.peek() == ']') { _.pos += 1; return true; }
                if (!first) { if (!_.consume(',')) return false; _.skipWs(); }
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

struct ParsedCapFields {
    saw_any: bool = false,
    has_caps: bool = false,
    caps_mask: u16 = 0,
    allow_ffi: bool = true,
    allow_unsafe: bool = true,
}

fn parseCapObjectFields(cur: *CapsJsonCursor): ParsedCapFields? {
    cur.skipWs();
    if (!cur.consume('{')) return null;
    let out = ParsedCapFields{};
    let first = true;
    while (true) {
        cur.skipWs();
        if (cur.peek() == '}') {
            cur.pos += 1;
            break;
        }
        if (!first) {
            if (!cur.consume(',')) return null;
            cur.skipWs();
        }
        first = false;
        const key = cur.readStringSlice() orelse return null;
        cur.skipWs();
        if (!cur.consume(':')) return null;
        cur.skipWs();

        if (std.mem.eql(u8, key, "caps")) {
            out.saw_any = true;
            if (cur.peek() == '[') {
                cur.pos += 1;
                out.has_caps = true;
                let first_el = true;
                while (true) {
                    cur.skipWs();
                    if (cur.peek() == ']') { cur.pos += 1; break; }
                    if (!first_el) { if (!cur.consume(',')) return null; cur.skipWs(); }
                    first_el = false;
                    if (cur.peek() == '"') {
                        const s = cur.readStringSlice() orelse return null;
                        if (ck := CapKind.fromName(s)) {
                            out.caps_mask |= ck.bit();
                        }
                    } else {
                        if (!cur.skipValue()) return null;
                    }
                }
            } else {
                if (!cur.skipValue()) return null;
            }
        } else if (std.mem.eql(u8, key, "allow_ffi")) {
            out.saw_any = true;
            if (b := cur.readBool()) {
                out.allow_ffi = b;
            } else {
                if (!cur.skipValue()) return null;
            }
        } else if (std.mem.eql(u8, key, "allow_unsafe")) {
            out.saw_any = true;
            if (b := cur.readBool()) {
                out.allow_unsafe = b;
            } else {
                if (!cur.skipValue()) return null;
            }
        } else {
            if (!cur.skipValue()) return null;
        }
    }
    return out;
}

/// Parses capability fields from `cap.json` text (supports both top-level and nested
/// `"capabilities": { ... }` object). Returns `null` if unrestricted or absent.
pub fn parseManifestCapsJson(json_text: []const u8): PackageCaps? {
    let cur = CapsJsonCursor{ src: json_text, pos: 0 };
    cur.skipWs();
    if (!cur.consume('{')) return null;

    let top = ParsedCapFields{};
    let nested_found = false;
    let nested = ParsedCapFields{};

    let first = true;
    while (true) {
        cur.skipWs();
        if (cur.peek() == '}') {
            cur.pos += 1;
            break;
        }
        if (!first) {
            if (!cur.consume(',')) return null;
            cur.skipWs();
        }
        first = false;
        const key = cur.readStringSlice() orelse return null;
        cur.skipWs();
        if (!cur.consume(':')) return null;
        cur.skipWs();

        if (std.mem.eql(u8, key, "capabilities") && cur.peek() == '{') {
            if (nf := parseCapObjectFields(&cur)) {
                nested = nf;
                nested_found = true;
            } else {
                return null;
            }
        } else if (std.mem.eql(u8, key, "caps")) {
            top.saw_any = true;
            if (cur.peek() == '[') {
                cur.pos += 1;
                top.has_caps = true;
                let first_el = true;
                while (true) {
                    cur.skipWs();
                    if (cur.peek() == ']') { cur.pos += 1; break; }
                    if (!first_el) { if (!cur.consume(',')) return null; cur.skipWs(); }
                    first_el = false;
                    if (cur.peek() == '"') {
                        const s = cur.readStringSlice() orelse return null;
                        if (ck := CapKind.fromName(s)) {
                            top.caps_mask |= ck.bit();
                        }
                    } else {
                        if (!cur.skipValue()) return null;
                    }
                }
            } else {
                if (!cur.skipValue()) return null;
            }
        } else if (std.mem.eql(u8, key, "allow_ffi")) {
            top.saw_any = true;
            if (b := cur.readBool()) {
                top.allow_ffi = b;
            } else {
                if (!cur.skipValue()) return null;
            }
        } else if (std.mem.eql(u8, key, "allow_unsafe")) {
            top.saw_any = true;
            if (b := cur.readBool()) {
                top.allow_unsafe = b;
            } else {
                if (!cur.skipValue()) return null;
            }
        } else {
            if (!cur.skipValue()) return null;
        }
    }

    const chosen = if (nested_found) nested else top;
    if (!chosen.saw_any) return null;
    const policy = PackageCaps{
        has_caps: chosen.has_caps,
        caps_mask: chosen.caps_mask,
        allow_ffi: chosen.allow_ffi,
        allow_unsafe: chosen.allow_unsafe,
    };
    if (policy.isRestricted()) return policy;
    return null;
}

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

fn pathParent(p: []const u8): ([]const u8)? {
    if (p.len == 0 || std.mem.eql(u8, p, "/")) return null;
    let end = p.len;
    while (end > 1 && p[end - 1] == '/') : (end -= 1) {}
    if (idx := std.mem.lastIndexOfScalar(u8, p[0..end], '/')) {
        if (idx == 0) return "/";
        return p[0..idx];
    }
    return null;
}

/// Walks upward from `file_path` to locate the nearest `cap.json` and loads its capability policy.
pub fn loadCapsFromManifest(alloc: std.mem.Allocator, file_path: []const u8): RaiiColError!PackageCaps? {
    const io = std.Io.Threaded.global_single_threaded.io();
    let abs_buf = OwnedBytes.init(alloc);

    let rp_tmp: [4096]u8 = [0; 4096];
    if (rp_len := std.Io.Dir.realPathFile(.cwd(), io, file_path, &rp_tmp) catch null) {
        abs_buf.appendSlice(rp_tmp[0..rp_len])?;
    } else if (file_path.len > 0 && file_path[0] == '/') {
        abs_buf.appendSlice(file_path)?;
    } else {
        if (cwd_len := std.Io.Dir.realPath(.cwd(), io, &rp_tmp) catch null) {
            abs_buf.appendSlice(rp_tmp[0..cwd_len])?;
            if (file_path.len > 0) {
                abs_buf.appendByte('/')?;
                abs_buf.appendSlice(file_path)?;
            }
        } else {
            abs_buf.appendSlice(file_path)?;
        }
    }

    const abs_path = abs_buf.asSlice();
    let cur_dir: ([]const u8)? = null;
    if (st := std.Io.Dir.statFile(.cwd(), io, abs_path, .{}) catch null) {
        if (st.kind == .directory) {
            cur_dir = abs_path;
        } else {
            cur_dir = pathParent(abs_path);
        }
    } else {
        cur_dir = pathParent(abs_path);
    }

    let manifest_path = OwnedBytes.init(alloc);
    let content_buf = OwnedBytes.init(alloc);
    while (dir := cur_dir) {
        manifest_path.clear();
        manifest_path.appendSlice(dir)?;
        if (!std.mem.endsWith(u8, dir, "/")) {
            manifest_path.appendByte('/')?;
        }
        manifest_path.appendSlice("cap.json")?;
        const mpath = manifest_path.asSlice();
        if (st := std.Io.Dir.statFile(.cwd(), io, mpath, .{}) catch null) {
            if (st.kind == .file) {
                if (readFileInto(mpath, &content_buf)) {
                    return parseManifestCapsJson(content_buf.asSlice());
                }
                return null;
            }
        }
        cur_dir = pathParent(dir);
    }
    return null;
}

// ============================================================================
// AST Capability Checker (1:1 parity with cpc/src/caps.rs::CapChecker)
// ============================================================================

struct CapChecker {
    alloc: std.mem.Allocator,
    file_path: []const u8,
    source: []const u8,
    pool: &AstPool,
    policy: PackageCaps,
    bag: CapViolationBag,
    seen: ManagedStringMap<bool>,
    key_scratch: OwnedBytes,
    msg_scratch: OwnedBytes,
    cause_scratch: OwnedBytes,
    help_scratch: OwnedBytes,
    sug_scratch: OwnedBytes,

    static fn init(
        alloc: std.mem.Allocator,
        file_path: []const u8,
        source: []const u8,
        pool: &AstPool,
        policy: PackageCaps,
    ): CapChecker {
        return CapChecker{
            alloc: alloc,
            file_path: file_path,
            source: source,
            pool: pool,
            policy: policy,
            bag: CapViolationBag.init(alloc),
            seen: ManagedStringMap<bool>.init(alloc),
            key_scratch: OwnedBytes.init(alloc),
            msg_scratch: OwnedBytes.init(alloc),
            cause_scratch: OwnedBytes.init(alloc),
            help_scratch: OwnedBytes.init(alloc),
            sug_scratch: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.bag.~init();
        _.seen.~init();
        _.key_scratch.~init();
        _.msg_scratch.~init();
        _.cause_scratch.~init();
        _.help_scratch.~init();
        _.sug_scratch.~init();
    }

    fn pushViolation(
        *_,
        code: []const u8,
        cap: CapKind,
        message: []const u8,
        span: Span,
        cause: []const u8,
        help: []const u8,
        suggestion: []const u8,
    ): RaiiColError!void {
        _.key_scratch.clear();
        _.key_scratch.appendFmt("{s}:{d}:{d}", .{ code, span.start, span.end })?;
        const key = _.key_scratch.asSlice();
        if (_.seen.contains(key)) return;
        _.seen.put(key, true)?;

        const v = CapViolation{
            code: internSlice(&_.bag.pool, code)?,
            cap: cap,
            message: internSlice(&_.bag.pool, message)?,
            file: internSlice(&_.bag.pool, _.file_path)?,
            span: span,
            cause: internSlice(&_.bag.pool, cause)?,
            help: internSlice(&_.bag.pool, help)?,
            suggestion: internSlice(&_.bag.pool, suggestion)?,
        };
        _.bag.items.push(v)?;
    }

    fn emitCapDenied(*_, cap: CapKind, import_src: []const u8, span: Span): RaiiColError!void {
        let granted = OwnedBytes.init(_.alloc);
        _.policy.formatGranted(&granted)?;
        const cap_s = cap.asStr();

        _.msg_scratch.clear();
        _.msg_scratch.appendFmt(
            "import '{s}' requires capability '{s}', which is not granted by package policy",
            .{ import_src, cap_s },
        )?;
        _.cause_scratch.clear();
        _.cause_scratch.appendFmt(
            "active capability policy grants [{s}], but '{s}' requires '{s}'.",
            .{ granted.asSlice(), import_src, cap_s },
        )?;
        _.help_scratch.clear();
        _.help_scratch.appendFmt(
            "declare '{s}' in cap.json \"caps\" array or pass `--caps={s}` to cpc check, or remove the '{s}' import for pure/sandboxed modules.",
            .{ cap_s, cap_s, import_src },
        )?;
        _.sug_scratch.clear();
        _.sug_scratch.appendFmt(
            "add \"{s}\" to cap.json \"caps\" (e.g. {{\"caps\": [\"{s}\"]}}) or inject the dependency from a privileged caller",
            .{ cap_s, cap_s },
        )?;
        _.pushViolation(
            "E0242",
            cap,
            _.msg_scratch.asSlice(),
            span,
            _.cause_scratch.asSlice(),
            _.help_scratch.asSlice(),
            _.sug_scratch.asSlice(),
        )?;
    }

    fn emitFfiDenied(*_, construct: []const u8, span: Span): RaiiColError!void {
        _.msg_scratch.clear();
        _.msg_scratch.appendFmt(
            "FFI boundary construct '{s}' is forbidden by package capability policy",
            .{construct},
        )?;
        _.cause_scratch.clear();
        _.cause_scratch.appendFmt(
            "this package enforces an FFI boundary (allow_ffi=false or missing 'ffi' capability), disallowing '{s}'.",
            .{construct},
        )?;
        _.sug_scratch.clear();
        _.sug_scratch.appendFmt(
            "remove '{s}' or grant FFI access via cap.json (\"allow_ffi\": true, \"caps\": [..., \"ffi\"])",
            .{construct},
        )?;
        _.pushViolation(
            "E0240",
            CapKind.Ffi,
            _.msg_scratch.asSlice(),
            span,
            _.cause_scratch.asSlice(),
            "keep FFI declarations isolated inside dedicated @cap/* binding packages with \"allow_ffi\": true / \"ffi\" capability.",
            _.sug_scratch.asSlice(),
        )?;
    }

    fn emitUnsafeDenied(*_, construct: []const u8, span: Span): RaiiColError!void {
        _.msg_scratch.clear();
        _.msg_scratch.appendFmt(
            "unsafe escape construct '{s}' is forbidden by package capability policy",
            .{construct},
        )?;
        _.cause_scratch.clear();
        _.cause_scratch.appendFmt(
            "this package disallows unsafe escape hatches (allow_unsafe=false or missing 'unsafe' capability), rejecting '{s}'.",
            .{construct},
        )?;
        _.sug_scratch.clear();
        _.sug_scratch.appendFmt(
            "replace '{s}' with safe CP code, or explicitly enable it in cap.json (\"allow_unsafe\": true, \"caps\": [..., \"unsafe\"])",
            .{construct},
        )?;
        _.pushViolation(
            "E0241",
            CapKind.Unsafe,
            _.msg_scratch.asSlice(),
            span,
            _.cause_scratch.asSlice(),
            "use Safe CP RAII containers and standard library APIs instead of `unsafe { ... }` or `zig { ... }`.",
            _.sug_scratch.asSlice(),
        )?;
    }

    fn checkImportSource(*_, src: []const u8, span: Span): RaiiColError!void {
        if (cap := requiredCapForImport(src)) {
            if (!_.policy.allowsCap(cap)) {
                _.emitCapDenied(cap, src, span)?;
            }
        }
    }

    fn findFfiMeta(meta: IdRange): u32? {
        const mids = _.pool.getIdSlice(meta);
        let i: usize = 0;
        while (i < mids.len) : (i += 1) {
            const m = _.pool.getMetaItem(mids[i]);
            const name = _.pool.identText(_.source, m.name);
            if (std.mem.eql(u8, name, "extern") || std.mem.eql(u8, name, "c")) {
                return mids[i];
            }
        }
        return null;
    }

    fn checkModule(*_, module: Module): RaiiColError!void {
        const ids = _.pool.getIdSlice(module.body);
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            _.checkModuleItem(ids[i])?;
        }
    }

    fn checkModuleItem(*_, item_id: ModuleItemId): RaiiColError!void {
        if (item_id == NO_NODE) return;
        switch (_.pool.getItem(item_id)) {
            .Import iid => {
                const imp = _.pool.getImport(iid);
                _.checkImportSource(_.pool.strSlice(_.source, imp.source), imp.span)?;
            },
            .Export eid => {
                const exp = _.pool.getExport(eid);
                if (sref := exp.source) {
                    _.checkImportSource(_.pool.strSlice(_.source, sref), exp.span)?;
                }
            },
            .Decl did => { _.checkDecl(did)?; },
            .Stmt sid => { _.checkStmt(sid)?; },
        }
    }

    fn checkDecl(*_, decl_id: DeclId): RaiiColError!void {
        if (decl_id == NO_NODE) return;
        switch (_.pool.getDecl(decl_id)) {
            .Func fid => { _.checkFunction(fid)?; },
            .Class cid => { _.checkClass(cid)?; },
            .Enum eid => {
                const e = _.pool.getEnum(eid);
                if (!_.policy.allowsUnsafe() && !e.extra_zig.isEmpty()) {
                    _.emitUnsafeDenied("zig { ... }", e.span)?;
                }
                const vids = _.pool.getIdSlice(e.variants);
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    const v = _.pool.getEnumVariant(vids[vi]);
                    if (flds := v.fields) {
                        const fids = _.pool.getIdSlice(flds);
                        let fi: usize = 0;
                        while (fi < fids.len) : (fi += 1) {
                            const fld: Field = _.pool.getField(fids[fi]);
                            if (fld.default_expr != NO_NODE) _.checkExpr(fld.default_expr)?;
                        }
                    }
                    if (v.value != NO_NODE) _.checkExpr(v.value)?;
                }
                const mids = _.pool.getIdSlice(e.methods);
                let mi: usize = 0;
                while (mi < mids.len) : (mi += 1) {
                    _.checkFunction(mids[mi])?;
                }
                const tids = _.pool.getIdSlice(e.test_blocks);
                let ti: usize = 0;
                while (ti < tids.len) : (ti += 1) {
                    _.checkBlock(_.pool.getContainerTest(tids[ti]).body)?;
                }
            },
            .Trait tid => {
                const t = _.pool.getTrait(tid);
                const mids = _.pool.getIdSlice(t.methods);
                let i: usize = 0;
                while (i < mids.len) : (i += 1) {
                    const m = _.pool.getMethodSig(mids[i]);
                    if (m.is_unsafe && !_.policy.allowsUnsafe()) {
                        _.emitUnsafeDenied("unsafe fn", m.span)?;
                    }
                    if (body := m.default_body) {
                        _.checkBlock(body)?;
                    }
                }
            },
            .Impl iid => {
                const imp = _.pool.getImpl(iid);
                const mids = _.pool.getIdSlice(imp.methods);
                let i: usize = 0;
                while (i < mids.len) : (i += 1) {
                    _.checkFunction(mids[i])?;
                }
            },
            .Interface ifid => {
                const iface = _.pool.getInterface(ifid);
                const mids = _.pool.getIdSlice(iface.methods);
                let i: usize = 0;
                while (i < mids.len) : (i += 1) {
                    const m = _.pool.getMethodSig(mids[i]);
                    if (m.is_unsafe && !_.policy.allowsUnsafe()) {
                        _.emitUnsafeDenied("unsafe fn", m.span)?;
                    }
                }
            },
            .CInclude ci => {
                if (!_.policy.allowsFfi()) {
                    let cbuf = OwnedBytes.init(_.alloc);
                    cbuf.appendFmt("@cInclude(\"{s}\")", .{_.pool.strSlice(_.source, ci.header)})?;
                    _.emitFfiDenied(cbuf.asSlice(), ci.span)?;
                }
            },
            .Macro macid => {
                const mac = _.pool.getMacroDef(macid);
                _.checkBlock(mac.body)?;
                const mids = _.pool.getIdSlice(mac.methods);
                let i: usize = 0;
                while (i < mids.len) : (i += 1) {
                    _.checkFunction(mids[i])?;
                }
            },
            .Dec ddid => { _.checkBlock(_.pool.getDecDef(ddid).body)?; },
            .Fuzz fzid => { _.checkBlock(_.pool.getFuzz(fzid).body)?; },
            .CfgIf cfgid => {
                const cfg = _.pool.getCfgIf(cfgid);
                _.checkExpr(cfg.cond)?;
                const then_ids = _.pool.getIdSlice(cfg.then_items);
                let i: usize = 0;
                while (i < then_ids.len) : (i += 1) {
                    _.checkModuleItem(then_ids[i])?;
                }
                const else_ids = _.pool.getIdSlice(cfg.else_items);
                let j: usize = 0;
                while (j < else_ids.len) : (j += 1) {
                    _.checkModuleItem(else_ids[j])?;
                }
            },
            else => {},
        }
    }

    fn checkClass(*_, class_id: ClassId): RaiiColError!void {
        if (class_id == NO_NODE) return;
        const c = _.pool.getClass(class_id);
        if (!_.policy.allowsFfi()) {
            if (mid := _.findFfiMeta(c.meta)) {
                const m = _.pool.getMetaItem(mid);
                let cbuf = OwnedBytes.init(_.alloc);
                cbuf.appendFmt("{s} struct {s}", .{
                    _.pool.identText(_.source, m.name),
                    _.pool.identText(_.source, c.ident),
                })?;
                _.emitFfiDenied(cbuf.asSlice(), m.span)?;
            }
        }
        if (!_.policy.allowsUnsafe() && !c.extra_zig.isEmpty()) {
            _.emitUnsafeDenied("zig { ... }", c.span)?;
        }
        const fids = _.pool.getIdSlice(c.fields);
        let fi: usize = 0;
        while (fi < fids.len) : (fi += 1) {
            const fld: Field = _.pool.getField(fids[fi]);
            if (fld.default_expr != NO_NODE) _.checkExpr(fld.default_expr)?;
        }
        const mids = _.pool.getIdSlice(c.methods);
        let mi: usize = 0;
        while (mi < mids.len) : (mi += 1) {
            _.checkFunction(mids[mi])?;
        }
        const nids = _.pool.getIdSlice(c.nested_classes);
        let ni: usize = 0;
        while (ni < nids.len) : (ni += 1) {
            _.checkClass(nids[ni])?;
        }
        const tids = _.pool.getIdSlice(c.test_blocks);
        let ti: usize = 0;
        while (ti < tids.len) : (ti += 1) {
            _.checkBlock(_.pool.getContainerTest(tids[ti]).body)?;
        }
    }

    fn checkFunction(*_, func_id: FuncId): RaiiColError!void {
        if (func_id == NO_NODE) return;
        const f = _.pool.getFunc(func_id);
        if (!_.policy.allowsFfi()) {
            if (mid := _.findFfiMeta(f.meta)) {
                const m = _.pool.getMetaItem(mid);
                let cbuf = OwnedBytes.init(_.alloc);
                cbuf.appendFmt("{s} fn {s}", .{
                    _.pool.identText(_.source, m.name),
                    _.pool.identText(_.source, f.ident),
                })?;
                _.emitFfiDenied(cbuf.asSlice(), f.span)?;
            }
        }
        if (f.is_unsafe && !_.policy.allowsUnsafe()) {
            let cbuf = OwnedBytes.init(_.alloc);
            cbuf.appendFmt("unsafe fn {s}", .{_.pool.identText(_.source, f.ident)})?;
            _.emitUnsafeDenied(cbuf.asSlice(), f.span)?;
        }
        const pids = _.pool.getIdSlice(f.params);
        let pi: usize = 0;
        while (pi < pids.len) : (pi += 1) {
            const p = _.pool.getParam(pids[pi]);
            if (p.default_expr != NO_NODE) _.checkExpr(p.default_expr)?;
        }
        _.checkBlock(f.body)?;
    }

    fn checkBlock(*_, block: BlockStmt): RaiiColError!void {
        const sids = _.pool.getIdSlice(block.body);
        let i: usize = 0;
        while (i < sids.len) : (i += 1) {
            _.checkStmt(sids[i])?;
        }
    }

    fn checkExprRange(*_, range: IdRange): RaiiColError!void {
        const ids = _.pool.getIdSlice(range);
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            _.checkExpr(ids[i])?;
        }
    }

    fn checkObjectFields(*_, range: IdRange): RaiiColError!void {
        const ids = _.pool.getIdSlice(range);
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            _.checkExpr(_.pool.getObjectField(ids[i]).val)?;
        }
    }

    fn checkMatch(*_, match_id: u32): RaiiColError!void {
        if (match_id == NO_NODE) return;
        const m = _.pool.getMatchExpr(match_id);
        _.checkExpr(m.disc)?;
        const aids = _.pool.getIdSlice(m.arms);
        let i: usize = 0;
        while (i < aids.len) : (i += 1) {
            const arm = _.pool.getMatchArm(aids[i]);
            if (arm.guard != NO_NODE) _.checkExpr(arm.guard)?;
            _.checkStmt(arm.body)?;
        }
    }

    fn checkStmt(*_, stmt_id: StmtId): RaiiColError!void {
        if (stmt_id == NO_NODE) return;
        switch (_.pool.getStmt(stmt_id)) {
            .Expr eid => { _.checkExpr(eid)?; },
            .Var vid => {
                const v = _.pool.getVarDecl(vid);
                if ((v.is_extern || v.is_c) && !_.policy.allowsFfi()) {
                    _.emitFfiDenied("extern declaration", v.span)?;
                }
                if (v.init_expr != NO_NODE) _.checkExpr(v.init_expr)?;
            },
            .Return r => {
                if (r.arg != NO_NODE) _.checkExpr(r.arg)?;
            },
            .Break => {},
            .Continue => {},
            .If iid => {
                const is = _.pool.getIfStmt(iid);
                _.checkExpr(is.cond)?;
                _.checkStmt(is.cons)?;
                if (is.alt != NO_NODE) _.checkStmt(is.alt)?;
            },
            .While wid => {
                const ws = _.pool.getWhileStmt(wid);
                _.checkExpr(ws.cond)?;
                if (ws.continue_expr != NO_NODE) _.checkExpr(ws.continue_expr)?;
                _.checkStmt(ws.body)?;
            },
            .For fid => {
                const fs = _.pool.getForStmt(fid);
                _.checkExpr(fs.expr)?;
                _.checkStmt(fs.body)?;
            },
            .Match mid => { _.checkMatch(mid)?; },
            .Spawn sid => {
                const sp = _.pool.getSpawnExpr(sid);
                _.checkExpr(sp.callee)?;
                _.checkExprRange(sp.args)?;
            },
            .Defer sid => { _.checkStmt(sid)?; },
            .ErrDefer sid => { _.checkStmt(sid)?; },
            .UnsafeBlock blk => {
                if (!_.policy.allowsUnsafe()) {
                    _.emitUnsafeDenied("unsafe { ... }", blk.span)?;
                }
                _.checkBlock(blk)?;
            },
            .ComptimeBlock blk => { _.checkBlock(blk)?; },
            .Block blk => { _.checkBlock(blk)?; },
            .ArenaBlock blk => { _.checkBlock(blk)?; },
            .TryCatch tcid => {
                const tc = _.pool.getTryCatch(tcid);
                _.checkBlock(tc.try_block)?;
                if (tc.catch_body != NO_NODE) _.checkStmt(tc.catch_body)?;
            },
            .Func fid => { _.checkFunction(fid)?; },
            .Fuzz fzid => { _.checkBlock(_.pool.getFuzz(fzid).body)?; },
        }
    }

    fn checkExpr(*_, expr_id: ExprId): RaiiColError!void {
        if (expr_id == NO_NODE) return;
        switch (_.pool.getExpr(expr_id)) {
            .Bin b => {
                _.checkExpr(b.left)?;
                _.checkExpr(b.right)?;
            },
            .Call c => {
                _.checkExpr(c.callee)?;
                _.checkExprRange(c.args)?;
            },
            .New c => {
                _.checkExpr(c.callee)?;
                _.checkExprRange(c.args)?;
            },
            .OptCall c => {
                _.checkExpr(c.callee)?;
                _.checkExprRange(c.args)?;
            },
            .Member mid => { _.checkMember(mid)?; },
            .OptMember mid => { _.checkMember(mid)?; },
            .Slice s => {
                _.checkExpr(s.obj)?;
                if (s.start != NO_NODE) _.checkExpr(s.start)?;
                if (s.end != NO_NODE) _.checkExpr(s.end)?;
                if (s.sentinel != NO_NODE) _.checkExpr(s.sentinel)?;
            },
            .Match mid => { _.checkMatch(mid)?; },
            .Spawn sid => {
                const sp = _.pool.getSpawnExpr(sid);
                _.checkExpr(sp.callee)?;
                _.checkExprRange(sp.args)?;
            },
            .Zig z => {
                if (!_.policy.allowsUnsafe()) {
                    _.emitUnsafeDenied("zig { ... }", z.span)?;
                }
                if (!_.policy.allowsFfi()) {
                    const code = _.pool.strSlice(_.source, z.code);
                    if (std.mem.indexOf(u8, code, "@cImport") != null) {
                        _.emitFfiDenied("@cImport", z.span)?;
                    } else if (std.mem.indexOf(u8, code, "std.c.") != null) {
                        _.emitFfiDenied("std.c.*", z.span)?;
                    } else if (std.mem.indexOf(u8, code, "extern ") != null) {
                        _.emitFfiDenied("extern", z.span)?;
                    }
                }
            },
            .Unsafe blk => {
                if (!_.policy.allowsUnsafe()) {
                    _.emitUnsafeDenied("unsafe { ... }", blk.span)?;
                }
                _.checkBlock(blk)?;
            },
            .InlineAsm ia => {
                if (!_.policy.allowsUnsafe()) {
                    _.emitUnsafeDenied("asm { ... }", ia.span)?;
                }
            },
            .Builtin b => {
                const raw_name = _.pool.strSlice(_.source, b.name);
                const norm = if (raw_name.len > 0 && raw_name[0] == '@') raw_name[1..] else raw_name;
                const args = _.pool.getIdSlice(b.args);
                if (std.mem.eql(u8, norm, "import") && args.len == 1) {
                    switch (_.pool.getExpr(args[0])) {
                        .Lit lit => {
                            switch (lit) {
                                .Str sref => {
                                    _.checkImportSource(_.pool.strSlice(_.source, sref), b.span)?;
                                },
                                else => {},
                            }
                        },
                        else => {},
                    }
                } else if ((std.mem.eql(u8, norm, "cImport") || std.mem.eql(u8, norm, "cInclude")
                    || std.mem.eql(u8, norm, "cDefine") || std.mem.eql(u8, norm, "cUndef")
                    || std.mem.eql(u8, norm, "extern")) && !_.policy.allowsFfi())
                {
                    _.emitFfiDenied(raw_name, b.span)?;
                }
                _.checkExprRange(b.args)?;
            },
            .Question e => { _.checkExpr(e)?; },
            .ErrWrap e => { _.checkExpr(e)?; },
            .BoxNew e => { _.checkExpr(e)?; },
            .Await e => { _.checkExpr(e)?; },
            .Move e => { _.checkExpr(e)?; },
            .Borrow b => { _.checkExpr(b.expr)?; },
            .ReflectOf ro => { _.checkExpr(ro.expr)?; },
            .Deref e => { _.checkExpr(e)?; },
            .Unwrap e => { _.checkExpr(e)?; },
            .BitNot e => { _.checkExpr(e)?; },
            .Neg e => { _.checkExpr(e)?; },
            .ComptimeExpr e => { _.checkExpr(e)?; },
            .QuestionFallback qf => {
                _.checkExpr(qf.expr)?;
                _.checkExpr(qf.fallback)?;
            },
            .NullCoalesce nc => {
                _.checkExpr(nc.left)?;
                _.checkExpr(nc.right)?;
            },
            .Catch cid => {
                const ce = _.pool.getCatchExpr(cid);
                _.checkExpr(ce.expr)?;
                _.checkStmt(ce.body)?;
            },
            .Downcast did => { _.checkExpr(_.pool.getDowncastExpr(did).obj)?; },
            .Array items => { _.checkExprRange(items)?; },
            .ArrayRepeat ar => {
                _.checkExpr(ar.val)?;
                _.checkExpr(ar.count)?;
            },
            .Object flds => { _.checkObjectFields(flds)?; },
            .Dict flds => { _.checkObjectFields(flds)?; },
            .Index idx => {
                _.checkExpr(idx.obj)?;
                _.checkExpr(idx.index)?;
            },
            .Arrow aid => {
                const ar = _.pool.getArrowExpr(aid);
                switch (ar.body) {
                    .Expr eid => { _.checkExpr(eid)?; },
                    .Block blk => { _.checkBlock(blk)?; },
                }
            },
            .EnumInit eid => {
                const ei = _.pool.getEnumInit(eid);
                if (flds := ei.fields) {
                    const fids = _.pool.getIdSlice(flds);
                    let i: usize = 0;
                    while (i < fids.len) : (i += 1) {
                        _.checkExpr(_.pool.getEnumInitField(fids[i]).val)?;
                    }
                }
                if (targs := ei.tuple_args) {
                    _.checkExprRange(targs)?;
                }
            },
            .Template tid => { _.checkExprRange(_.pool.getTemplate(tid).expressions)?; },
            .Range r => {
                _.checkExpr(r.start)?;
                _.checkExpr(r.end)?;
            },
            .Cast c => { _.checkExpr(c.expr)?; },
            .Comptime blk => { _.checkBlock(blk)?; },
            .Arena blk => { _.checkBlock(blk)?; },
            .If iid => {
                const ie = _.pool.getIfExpr(iid);
                _.checkExpr(ie.cond)?;
                _.checkExpr(ie.cons)?;
                if (ie.alt != NO_NODE) _.checkExpr(ie.alt)?;
            },
            .Break br => { if (br.value != NO_NODE) _.checkExpr(br.value)?; },
            .Return ret => { if (ret.value != NO_NODE) _.checkExpr(ret.value)?; },
            .LabeledBreak lbid => {
                const lb = _.pool.getLabeledBreak(lbid);
                if (lb.value != NO_NODE) _.checkExpr(lb.value)?;
            },
            .LabeledBlock lkid => { _.checkBlock(_.pool.getLabeledBlock(lkid).block)?; },
            .While wh => {
                const ws = _.pool.getWhileStmt(wh.stmt);
                _.checkExpr(ws.cond)?;
                if (ws.continue_expr != NO_NODE) _.checkExpr(ws.continue_expr)?;
                _.checkStmt(ws.body)?;
                if (wh.else_expr != NO_NODE) _.checkExpr(wh.else_expr)?;
            },
            .ComptimeMap cm => { _.checkObjectFields(cm.entries)?; },
            else => {},
        }
    }

    fn checkMember(*_, mid: u32): RaiiColError!void {
        const m = _.pool.getMemberExpr(mid);
        if (!_.policy.allowsFfi() && m.obj != NO_NODE) {
            switch (_.pool.getExpr(m.obj)) {
                .Ident obj_id => {
                    if (std.mem.eql(u8, _.pool.identText(_.source, obj_id), "std")
                        && std.mem.eql(u8, _.pool.identText(_.source, m.prop), "c"))
                    {
                        _.emitFfiDenied("std.c.*", m.span)?;
                    }
                },
                else => {},
            }
        }
        _.checkExpr(m.obj)?;
    }
}

/// Runs static capability, FFI boundary, and unsafe-block audit over `module`.
pub fn checkCapabilities(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    source: []const u8,
    pool: &AstPool,
    module: Module,
    policy: PackageCaps,
): RaiiColError!CapViolationBag {
    if (!policy.isRestricted()) {
        return CapViolationBag.init(alloc);
    }
    let checker = CapChecker.init(alloc, file_path, source, pool, policy);
    checker.checkModule(module)?;
    const out = move checker.bag;
    checker.bag = CapViolationBag.init(alloc);
    return out;
}
