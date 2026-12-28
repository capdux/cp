// Origin: Design absorbed from _ref/blood/docs/guide/packages.md & ffi.md (MIT, anomalyco/blood)
// lib/security/capsAudit.cp
// Pure Safe CP Package Capability Manifest Parser & Static Source Capability Auditor

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

/// Granular host and unsafe/FFI capability categories for package auditing.
pub enum CapKind: u8 {
    Fs,
    Net,
    Process,
    Env,
    Stdio,
    Clock,
    Random,
    Ffi,
    Unsafe,

    pub fn bit(): u32 {
        return switch (_) {
            .Fs => 1 << 0,
            .Net => 1 << 1,
            .Process => 1 << 2,
            .Env => 1 << 3,
            .Stdio => 1 << 4,
            .Clock => 1 << 5,
            .Random => 1 << 6,
            .Ffi => 1 << 7,
            .Unsafe => 1 << 8,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Fs => "fs",
            .Net => "net",
            .Process => "process",
            .Env => "env",
            .Stdio => "stdio",
            .Clock => "clock",
            .Random => "random",
            .Ffi => "ffi",
            .Unsafe => "unsafe",
        };
    }

    pub static fn fromName(raw_name: []const u8): CapKind? {
        if (eqlAsciiIgnoreCase(raw_name, "fs") || eqlAsciiIgnoreCase(raw_name, "cap:fs")) return CapKind.Fs;
        if (eqlAsciiIgnoreCase(raw_name, "net") || eqlAsciiIgnoreCase(raw_name, "http") || eqlAsciiIgnoreCase(raw_name, "cap:net") || eqlAsciiIgnoreCase(raw_name, "cap:http")) return CapKind.Net;
        if (eqlAsciiIgnoreCase(raw_name, "process") || eqlAsciiIgnoreCase(raw_name, "proc") || eqlAsciiIgnoreCase(raw_name, "cap:process")) return CapKind.Process;
        if (eqlAsciiIgnoreCase(raw_name, "env") || eqlAsciiIgnoreCase(raw_name, "cap:env")) return CapKind.Env;
        if (eqlAsciiIgnoreCase(raw_name, "stdio") || eqlAsciiIgnoreCase(raw_name, "io") || eqlAsciiIgnoreCase(raw_name, "cap:stdio") || eqlAsciiIgnoreCase(raw_name, "cap:io")) return CapKind.Stdio;
        if (eqlAsciiIgnoreCase(raw_name, "clock") || eqlAsciiIgnoreCase(raw_name, "time") || eqlAsciiIgnoreCase(raw_name, "cap:clock") || eqlAsciiIgnoreCase(raw_name, "cap:time")) return CapKind.Clock;
        if (eqlAsciiIgnoreCase(raw_name, "random") || eqlAsciiIgnoreCase(raw_name, "rand") || eqlAsciiIgnoreCase(raw_name, "cap:random") || eqlAsciiIgnoreCase(raw_name, "cap:rand")) return CapKind.Random;
        if (eqlAsciiIgnoreCase(raw_name, "ffi")) return CapKind.Ffi;
        if (eqlAsciiIgnoreCase(raw_name, "unsafe")) return CapKind.Unsafe;
        return null;
    }
}

/// Package capability policy parsed from a `cap.json` manifest.
pub struct CapsManifestPolicy {
    unrestricted: bool = true,
    allowed_mask: u32 = 0,
    allow_ffi: bool = true,
    allow_unsafe: bool = true,

    pub static fn denyAll(): CapsManifestPolicy {
        return CapsManifestPolicy{
            unrestricted: false,
            allowed_mask: 0,
            allow_ffi: false,
            allow_unsafe: false,
        };
    }

    pub static fn allowAll(): CapsManifestPolicy {
        return CapsManifestPolicy{
            unrestricted: true,
            allowed_mask: 0x1FF,
            allow_ffi: true,
            allow_unsafe: true,
        };
    }

    pub fn allowCap(*_, kind: CapKind) {
        _.allowed_mask |= kind.bit();
        if (kind == CapKind.Ffi) {
            _.allow_ffi = true;
        } else if (kind == CapKind.Unsafe) {
            _.allow_unsafe = true;
        }
    }

    pub fn allows(kind: CapKind): bool {
        if (kind == CapKind.Ffi) {
            return _.allow_ffi || ((_.allowed_mask & CapKind.Ffi.bit()) != 0);
        }
        if (kind == CapKind.Unsafe) {
            return _.allow_unsafe || ((_.allowed_mask & CapKind.Unsafe.bit()) != 0);
        }
        if (_.unrestricted) return true;
        return (_.allowed_mask & kind.bit()) != 0;
    }
}

/// Single capability audit violation finding.
pub struct CapsFinding {
    kind: CapKind,
    line: usize,
    detail: OwnedBytes,
}

/// Aggregated result of auditing a CP source file against a `CapsManifestPolicy`.
pub struct CapsAuditReport {
    passed: bool,
    findings: ManagedVec<CapsFinding>,

    pub fn findingCount(): usize {
        return _.findings.len;
    }

    pub fn hasKind(kind: CapKind): bool {
        let i: usize = 0;
        while (i < _.findings.len) : (i += 1) {
            if (_.findings.buf[i].kind == kind) return true;
        }
        return false;
    }

    ~init() {
        let i: usize = 0;
        while (i < _.findings.len) : (i += 1) {
            _.findings.buf[i].detail.~init();
        }
        _.findings.~init();
    }
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn eqlAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isIdentChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

fn skipWs(src: []const u8, pos_in: usize): usize {
    let p = pos_in;
    while (p < src.len && isSpace(src[p])) : (p += 1) {}
    return p;
}

/// Parses a JSON string token starting at opening `"` and returns (slice_inside_quotes, next_pos_after_closing_quote).
fn readJsonString(src: []const u8, pos_in: usize, out_slice: *([]const u8)): usize? {
    if (pos_in >= src.len || src[pos_in] != '"') return null;
    let p = pos_in + 1;
    const start = p;
    while (p < src.len) {
        const c = src[p];
        if (c == '\\' && p + 1 < src.len) {
            p += 2;
            continue;
        }
        if (c == '"') {
            out_slice.* = src[start..p];
            return p + 1;
        }
        p += 1;
    }
    return null;
}

/// Skips any JSON value (object, array, string, bool, null, number) starting at `pos_in`.
fn skipJsonValue(src: []const u8, pos_in: usize): usize {
    let p = skipWs(src, pos_in);
    if (p >= src.len) return p;
    const c = src[p];
    if (c == '"') {
        let dummy: []const u8 = "";
        if (next_p := readJsonString(src, p, *dummy)) {
            return next_p;
        }
        return src.len;
    }
    if (c == '{' || c == '[') {
        let depth: usize = 1;
        p += 1;
        while (p < src.len && depth > 0) {
            const ch = src[p];
            if (ch == '"') {
                let dummy: []const u8 = "";
                if (next_p := readJsonString(src, p, *dummy)) {
                    p = next_p;
                    continue;
                }
                return src.len;
            }
            if (ch == '{' || ch == '[') {
                depth += 1;
            } else if (ch == '}' || ch == ']') {
                depth -= 1;
            }
            p += 1;
        }
        return p;
    }
    while (p < src.len) : (p += 1) {
        const ch = src[p];
        if (ch == ',' || ch == '}' || ch == ']' || isSpace(ch)) break;
    }
    return p;
}

fn parseJsonBool(src: []const u8, pos_in: usize, out_val: *bool): usize? {
    const p = skipWs(src, pos_in);
    if (p + 4 <= src.len && std.mem.eql(u8, src[p .. p + 4], "true")) {
        out_val.* = true;
        return p + 4;
    }
    if (p + 5 <= src.len && std.mem.eql(u8, src[p .. p + 5], "false")) {
        out_val.* = false;
        return p + 5;
    }
    return null;
}

/// Parses `caps`, `allow_ffi`, and `allow_unsafe` fields from a JSON package manifest.
/// Omitting `caps` yields an unrestricted policy (matching Blood's `packages.md` rule);
/// providing `"caps": []` yields a deny-all capability policy.
pub fn parseManifestCaps(manifest_json: []const u8): CapsManifestPolicy {
    let has_caps = false;
    let allowed_mask: u32 = 0;
    let has_explicit_ffi = false;
    let explicit_ffi = false;
    let has_explicit_unsafe = false;
    let explicit_unsafe = false;

    let p = skipWs(manifest_json, 0);
    if (p < manifest_json.len && manifest_json[p] == '{') {
        p += 1;
        while (p < manifest_json.len) {
            p = skipWs(manifest_json, p);
            if (p >= manifest_json.len || manifest_json[p] == '}') break;
            if (manifest_json[p] == ',') {
                p += 1;
                continue;
            }
            let key: []const u8 = "";
            if (after_key := readJsonString(manifest_json, p, *key)) {
                p = skipWs(manifest_json, after_key);
                if (p >= manifest_json.len || manifest_json[p] != ':') break;
                p = skipWs(manifest_json, p + 1);

                if (std.mem.eql(u8, key, "caps")) {
                    if (p < manifest_json.len && manifest_json[p] == '[') {
                        has_caps = true;
                        p += 1;
                        while (p < manifest_json.len) {
                            p = skipWs(manifest_json, p);
                            if (p >= manifest_json.len || manifest_json[p] == ']') {
                                if (p < manifest_json.len) p += 1;
                                break;
                            }
                            if (manifest_json[p] == ',') {
                                p += 1;
                                continue;
                            }
                            let item: []const u8 = "";
                            if (after_item := readJsonString(manifest_json, p, *item)) {
                                if (cap_kind := CapKind.fromName(item)) {
                                    allowed_mask |= cap_kind.bit();
                                }
                                p = after_item;
                            } else {
                                p = skipJsonValue(manifest_json, p);
                            }
                        }
                    } else {
                        p = skipJsonValue(manifest_json, p);
                    }
                } else if (std.mem.eql(u8, key, "allow_ffi")) {
                    let b: bool = false;
                    if (after_b := parseJsonBool(manifest_json, p, *b)) {
                        has_explicit_ffi = true;
                        explicit_ffi = b;
                        p = after_b;
                    } else {
                        p = skipJsonValue(manifest_json, p);
                    }
                } else if (std.mem.eql(u8, key, "allow_unsafe")) {
                    let b: bool = false;
                    if (after_b := parseJsonBool(manifest_json, p, *b)) {
                        has_explicit_unsafe = true;
                        explicit_unsafe = b;
                        p = after_b;
                    } else {
                        p = skipJsonValue(manifest_json, p);
                    }
                } else {
                    p = skipJsonValue(manifest_json, p);
                }
            } else {
                break;
            }
        }
    }

    const unrestricted = !has_caps;
    const allow_ffi = if (has_explicit_ffi) explicit_ffi else if (has_caps) ((allowed_mask & CapKind.Ffi.bit()) != 0) else true;
    const allow_unsafe = if (has_explicit_unsafe) explicit_unsafe else if (has_caps) ((allowed_mask & CapKind.Unsafe.bit()) != 0) else true;

    return CapsManifestPolicy{
        unrestricted: unrestricted,
        allowed_mask: allowed_mask,
        allow_ffi: allow_ffi,
        allow_unsafe: allow_unsafe,
    };
}

/// Strips `//` and `/* ... */` comments while preserving newlines and string literals.
fn stripCommentsPreserveLines(alloc: std.mem.Allocator, src: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    out.ensureUnusedCapacity(src.len)?;

    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c == '"' || c == '\'' || c == '`') {
            const quote = c;
            out.appendByte(c)?;
            i += 1;
            while (i < src.len) {
                const sc = src[i];
                out.appendByte(sc)?;
                if (sc == '\\' && i + 1 < src.len) {
                    i += 1;
                    out.appendByte(src[i])?;
                    i += 1;
                    continue;
                }
                i += 1;
                if (sc == quote) break;
            }
            continue;
        }
        if (c == '/' && i + 1 < src.len && src[i + 1] == '/') {
            i += 2;
            while (i < src.len && src[i] != '\n') : (i += 1) {}
            continue;
        }
        if (c == '/' && i + 1 < src.len && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.len) : (i += 1) {
                if (src[i] == '*' && src[i + 1] == '/') {
                    i += 2;
                    break;
                }
                if (src[i] == '\n') {
                    out.appendByte('\n')?;
                }
            }
            out.appendByte(' ')?;
            continue;
        }
        out.appendByte(c)?;
        i += 1;
    }

    return out;
}

/// Strips string literal bodies from a single comment-stripped line so code-keyword scanners
/// never false-positive on text inside quotes.
fn stripStringsOnLine(alloc: std.mem.Allocator, line: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    out.ensureUnusedCapacity(line.len)?;
    let i: usize = 0;
    while (i < line.len) {
        const c = line[i];
        if (c == '"' || c == '\'' || c == '`') {
            const quote = c;
            out.appendByte(' ')?;
            i += 1;
            while (i < line.len) {
                const sc = line[i];
                if (sc == '\\' && i + 1 < line.len) {
                    i += 2;
                    continue;
                }
                i += 1;
                if (sc == quote) break;
            }
            continue;
        }
        out.appendByte(c)?;
        i += 1;
    }
    return out;
}

fn hasQuotedToken(line: []const u8, token: []const u8): bool {
    if (token.len + 2 > line.len) return false;
    let pos: usize = 0;
    while (pos + token.len <= line.len) {
        if (idx := std.mem.indexOfPos(u8, line, pos, token)) {
            const left_q = idx > 0 && (line[idx - 1] == '"' || line[idx - 1] == '\'');
            const right_idx = idx + token.len;
            const right_q = right_idx < line.len && (line[right_idx] == '"' || line[right_idx] == '\'' || line[right_idx] == '/');
            if (left_q && right_q) return true;
            pos = idx + 1;
        } else {
            break;
        }
    }
    return false;
}

fn hasWordFollowedBy(line: []const u8, kw: []const u8, delim: u8): bool {
    if (kw.len == 0 || kw.len > line.len) return false;
    let pos: usize = 0;
    while (pos + kw.len <= line.len) {
        if (idx := std.mem.indexOfPos(u8, line, pos, kw)) {
            const left_ok = (idx == 0) || !isIdentChar(line[idx - 1]);
            if (left_ok) {
                let k = idx + kw.len;
                while (k < line.len && (line[k] == ' ' || line[k] == '\t')) : (k += 1) {}
                if (k < line.len && line[k] == delim) return true;
            }
            pos = idx + 1;
        } else {
            break;
        }
    }
    return false;
}

fn hasKeywordToken(line: []const u8, kw: []const u8): bool {
    if (kw.len == 0 || kw.len > line.len) return false;
    let pos: usize = 0;
    while (pos + kw.len <= line.len) {
        if (idx := std.mem.indexOfPos(u8, line, pos, kw)) {
            const left_ok = (idx == 0) || !isIdentChar(line[idx - 1]);
            const right_idx = idx + kw.len;
            const right_ok = (right_idx < line.len) && (line[right_idx] == ' ' || line[right_idx] == '\t' || line[right_idx] == '"');
            if (left_ok && right_ok) return true;
            pos = idx + 1;
        } else {
            break;
        }
    }
    return false;
}

fn hasBuiltinToken(line: []const u8, token: []const u8): bool {
    if (token.len == 0 || token.len > line.len) return false;
    let pos: usize = 0;
    while (pos + token.len <= line.len) {
        if (idx := std.mem.indexOfPos(u8, line, pos, token)) {
            const right_idx = idx + token.len;
            const right_ok = (right_idx >= line.len) || !isIdentChar(line[right_idx]);
            if (right_ok) return true;
            pos = idx + 1;
        } else {
            break;
        }
    }
    return false;
}

fn recordViolation(
    alloc: std.mem.Allocator,
    findings: *ManagedVec<CapsFinding>,
    policy: CapsManifestPolicy,
    kind: CapKind,
    line_no: usize,
    reason: []const u8
)! {
    if (policy.allows(kind)) return;
    let detail = OwnedBytes.fromSlice(alloc, reason)?;
    findings.push(CapsFinding{
        kind: kind,
        line: line_no,
        detail: move detail,
    })?;
}

/// Scans CP source lines for capability imports (`cap:fs`, `cap:net`, `cap:http`, `cap:process`,
/// `cap:env`, `cap:time`, `cap:rand`, `cap:stdio`/`cap:io`) and FFI/unsafe escape hatches
/// (`extern `, `@cImport`, `@c {`, `unsafe {`, `unsafe fn`, `zig {`), reporting every violation
/// against `policy`.
pub fn auditSourceCaps(
    alloc: std.mem.Allocator,
    source: []const u8,
    policy: CapsManifestPolicy
): CapsAuditReport! {
    let findings = ManagedVec<CapsFinding>.init(alloc);
    const cleaned = stripCommentsPreserveLines(alloc, source)?;
    const text = cleaned.asSlice();

    let line_no: usize = 1;
    let line_start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) : (i += 1) {
        if (i == text.len || text[i] == '\n') {
            const line = text[line_start..i];

            // 1. Quoted capability module imports
            if (hasQuotedToken(line, "cap:fs")) {
                recordViolation(alloc, *findings, policy, CapKind.Fs, line_no, "denied capability 'fs': import \"cap:fs\"")?;
            }
            if (hasQuotedToken(line, "cap:net")) {
                recordViolation(alloc, *findings, policy, CapKind.Net, line_no, "denied capability 'net': import \"cap:net\"")?;
            }
            if (hasQuotedToken(line, "cap:http")) {
                recordViolation(alloc, *findings, policy, CapKind.Net, line_no, "denied capability 'net': import \"cap:http\"")?;
            }
            if (hasQuotedToken(line, "cap:process")) {
                recordViolation(alloc, *findings, policy, CapKind.Process, line_no, "denied capability 'process': import \"cap:process\"")?;
            }
            if (hasQuotedToken(line, "cap:env")) {
                recordViolation(alloc, *findings, policy, CapKind.Env, line_no, "denied capability 'env': import \"cap:env\"")?;
            }
            if (hasQuotedToken(line, "cap:stdio") || hasQuotedToken(line, "cap:io")) {
                recordViolation(alloc, *findings, policy, CapKind.Stdio, line_no, "denied capability 'stdio': import \"cap:io\"/\"cap:stdio\"")?;
            }
            if (hasQuotedToken(line, "cap:time") || hasQuotedToken(line, "cap:clock")) {
                recordViolation(alloc, *findings, policy, CapKind.Clock, line_no, "denied capability 'clock': import \"cap:time\"")?;
            }
            if (hasQuotedToken(line, "cap:rand") || hasQuotedToken(line, "cap:random")) {
                recordViolation(alloc, *findings, policy, CapKind.Random, line_no, "denied capability 'random': import \"cap:rand\"")?;
            }

            // 2. Code-level FFI / unsafe / zig escape hatches (excluding string literals)
            const code_only = stripStringsOnLine(alloc, line)?;
            const code_line = code_only.asSlice();

            if (hasKeywordToken(code_line, "extern")) {
                recordViolation(alloc, *findings, policy, CapKind.Ffi, line_no, "denied capability 'ffi': extern declaration")?;
            }
            if (hasBuiltinToken(code_line, "@cImport")) {
                recordViolation(alloc, *findings, policy, CapKind.Ffi, line_no, "denied capability 'ffi': @cImport")?;
            }
            if (hasWordFollowedBy(code_line, "@c", '{')) {
                recordViolation(alloc, *findings, policy, CapKind.Ffi, line_no, "denied capability 'ffi': @c block")?;
            }
            if (hasWordFollowedBy(code_line, "unsafe", '{') || hasKeywordToken(code_line, "unsafe fn")) {
                recordViolation(alloc, *findings, policy, CapKind.Unsafe, line_no, "denied capability 'unsafe': unsafe block/fn")?;
            }
            if (hasWordFollowedBy(code_line, "zig", '{')) {
                recordViolation(alloc, *findings, policy, CapKind.Unsafe, line_no, "denied capability 'unsafe': zig escape hatch")?;
            }

            line_no += 1;
            line_start = i + 1;
        }
    }

    const passed = findings.len == 0;
    return CapsAuditReport{
        passed: passed,
        findings: move findings,
    };
}
