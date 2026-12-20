// Source: Absorbed from /data/dev/capdux/src/beam/audit_ops.cp | Synced: 2026-12-03
// Reference: SPDX License List 3.25, Gitleaks/TruffleHog Entropy Scanner, YARA Rule Patterns, CycloneDX SBOM 1.5, Capdux Safe-CP Gate
// Capdux 9-Gate Production Security, Copyright Compliance & Reproducible SBOM Audit Engine (Pure CP)

import { HashAlg, StreamingHasher } from "cap:crypto";

const AUD_SEP: u8 = 0x1F;
const AUD_MAX_SOURCE_BYTES: usize = 524288;
const AUD_MAX_NESTING_DEPTH: usize = 64;
const AUD_MAX_STACK_ARRAY_LEN: u64 = 1000000;
const AUD_ENTROPY_MIN_LEN: usize = 20;
const AUD_ENTROPY_THRESHOLD: f64 = 4.5;

pub struct AuditPolicy {
    allow_gpl: bool = false,
    allow_http: bool = false,
    allow_tool: bool = false,
    allow_spawn: bool = false,
    allow_fs_read: bool = false,
    deny_copyleft: bool = true,
}

pub struct AuditGate {
    id: u8,
    name: []const u8,
    passed: bool,
    detail: []u8,
}

pub struct AuditLicenseInfo {
    spdx: []u8,
    is_copyleft: bool,
    is_proprietary: bool,
    has_explicit_spdx: bool,
}

fn audContains(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn audToLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn audContainsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) : (j += 1) {
            if (audToLowerAscii(haystack[i + j]) != audToLowerAscii(needle[j])) {
                matched = false;
                break;
            }
        }
        if (matched) return true;
    }
    return false;
}

fn audIndexOfIgnoreCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) : (j += 1) {
            if (audToLowerAscii(haystack[i + j]) != audToLowerAscii(needle[j])) {
                matched = false;
                break;
            }
        }
        if (matched) return i;
    }
    return null;
}

fn audIsIdentChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

fn audIsSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn audTrimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && audIsSpace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && audIsSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn audHasWord(haystack: []const u8, word: []const u8): bool {
    if (word.len == 0 || word.len > haystack.len) return false;
    let pos: usize = 0;
    while (pos + word.len <= haystack.len) {
        if (idx := std.mem.indexOfPos(u8, haystack, pos, word)) {
            const left_ok = (idx == 0) || !audIsIdentChar(haystack[idx - 1]);
            const right_idx = idx + word.len;
            const right_ok = (right_idx >= haystack.len) || !audIsIdentChar(haystack[right_idx]);
            if (left_ok && right_ok) {
                return true;
            }
            pos = idx + 1;
        } else {
            break;
        }
    }
    return false;
}

fn audHasKeywordBeforeDelim(haystack: []const u8, kw: []const u8, delim: u8): bool {
    if (kw.len == 0 || kw.len > haystack.len) return false;
    let pos: usize = 0;
    while (pos + kw.len <= haystack.len) {
        if (idx := std.mem.indexOfPos(u8, haystack, pos, kw)) {
            const left_ok = (idx == 0) || !audIsIdentChar(haystack[idx - 1]);
            if (left_ok) {
                let k = idx + kw.len;
                while (k < haystack.len && audIsSpace(haystack[k])) : (k += 1) {}
                if (k < haystack.len && haystack[k] == delim) {
                    return true;
                }
            }
            pos = idx + 1;
        } else {
            break;
        }
    }
    return false;
}

fn audAppendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8)! {
    const hex_digits = "0123456789abcdef";
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"")?;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\")?;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n")?;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r")?;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t")?;
        } else if (c < 0x20) {
            out.appendSlice(alloc, "\\u00")?;
            out.append(alloc, hex_digits[(c >> 4) & 0x0F])?;
            out.append(alloc, hex_digits[c & 0x0F])?;
        } else {
            out.append(alloc, c)?;
        }
    }
}

/// Strip `//` and `/* ... */` comments while preserving string literals intact.
fn audStripComments(alloc: std.mem.Allocator, src: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.ensureTotalCapacity(alloc, src.len)?;

    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c == '"' || c == '\'' || c == '`') {
            const quote = c;
            out.append(alloc, c)?;
            i += 1;
            while (i < src.len) {
                const sc = src[i];
                out.append(alloc, sc)?;
                if (sc == '\\' && i + 1 < src.len) {
                    i += 1;
                    out.append(alloc, src[i])?;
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
            if (i < src.len && src[i] == '\n') {
                out.append(alloc, '\n')?;
                i += 1;
            }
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
                    out.append(alloc, '\n')?;
                }
            }
            out.append(alloc, ' ')?;
            continue;
        }
        out.append(alloc, c)?;
        i += 1;
    }

    return out.toOwnedSlice(alloc)?;
}

/// Strip comments AND replace string/char literal bodies with spaces so syntax scanners
/// never false-positive on text inside string constants.
fn audStripCommentsAndStrings(alloc: std.mem.Allocator, src: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.ensureTotalCapacity(alloc, src.len)?;

    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c == '"' || c == '\'' || c == '`') {
            const quote = c;
            out.append(alloc, ' ')?;
            i += 1;
            while (i < src.len) {
                const sc = src[i];
                if (sc == '\\' && i + 1 < src.len) {
                    i += 2;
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
            if (i < src.len && src[i] == '\n') {
                out.append(alloc, '\n')?;
                i += 1;
            }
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
                    out.append(alloc, '\n')?;
                }
            }
            out.append(alloc, ' ')?;
            continue;
        }
        out.append(alloc, c)?;
        i += 1;
    }

    return out.toOwnedSlice(alloc)?;
}

pub fn parseAuditPolicy(flags: []const u8): AuditPolicy {
    let p = AuditPolicy{};
    if (audContains(flags, "allow_gpl")) {
        p.allow_gpl = true;
        p.deny_copyleft = false;
    }
    if (audContains(flags, "deny_copyleft")) {
        p.deny_copyleft = true;
        p.allow_gpl = false;
    }
    if (audContains(flags, "allow_http")) {
        p.allow_http = true;
    }
    if (audContains(flags, "allow_tool")) {
        p.allow_tool = true;
    }
    if (audContains(flags, "allow_spawn")) {
        p.allow_spawn = true;
    }
    if (audContains(flags, "allow_fs_read")) {
        p.allow_fs_read = true;
    }
    return p;
}

/// Gate 1: SPDX License List 3.25 & Copyright Compliance
pub fn detectSpdxLicense(alloc: std.mem.Allocator, src: []const u8): AuditLicenseInfo! {
    let spdx_raw: []const u8 = "UNKNOWN";
    let has_explicit = false;

    if (idx := audIndexOfIgnoreCase(src, "SPDX-License-Identifier:")) {
        const after_start = idx + 24;
        if (after_start < src.len) {
            let line_end = after_start;
            while (line_end < src.len && src[line_end] != '\n' && src[line_end] != '\r') : (line_end += 1) {}
            let cand = audTrimAscii(src[after_start..line_end]);
            if (c_end := std.mem.indexOf(u8, cand, "*/")) {
                cand = audTrimAscii(cand[0..c_end]);
            }
            if (cand.len > 0) {
                if (cand.len > 64) {
                    cand = cand[0..64];
                }
                spdx_raw = cand;
                has_explicit = true;
            }
        }
    }

    let is_copyleft = false;
    let is_proprietary = false;

    if (has_explicit) {
        if (audContainsIgnoreCase(spdx_raw, "AGPL") ||
            audContainsIgnoreCase(spdx_raw, "GPL") ||
            audContainsIgnoreCase(spdx_raw, "SSPL"))
        {
            if (!audContainsIgnoreCase(spdx_raw, "LGPL")) {
                is_copyleft = true;
            }
        }
        if (audContainsIgnoreCase(spdx_raw, "PROPRIETARY") ||
            audContainsIgnoreCase(spdx_raw, "UNLICENSED"))
        {
            is_proprietary = true;
        }
    } else {
        if (audContainsIgnoreCase(src, "GNU AFFERO GENERAL PUBLIC LICENSE") ||
            audContainsIgnoreCase(src, "AGPL-3.0"))
        {
            spdx_raw = "AGPL-3.0";
            is_copyleft = true;
        } else if (audContainsIgnoreCase(src, "Server Side Public License") ||
            audContainsIgnoreCase(src, "SSPL-1.0"))
        {
            spdx_raw = "SSPL-1.0";
            is_copyleft = true;
        } else if (audContainsIgnoreCase(src, "GNU GENERAL PUBLIC LICENSE") ||
            audContainsIgnoreCase(src, "GPL-3.0") ||
            audContainsIgnoreCase(src, "GPL-2.0"))
        {
            spdx_raw = "GPL-3.0";
            is_copyleft = true;
        } else if (audContainsIgnoreCase(src, "GNU LESSER GENERAL PUBLIC LICENSE") ||
            audContainsIgnoreCase(src, "LGPL-3.0") ||
            audContainsIgnoreCase(src, "LGPL-2.1"))
        {
            spdx_raw = "LGPL-3.0";
        } else if (audContainsIgnoreCase(src, "Apache License") ||
            audContainsIgnoreCase(src, "Apache-2.0"))
        {
            spdx_raw = "Apache-2.0";
        } else if (audContainsIgnoreCase(src, "Permission is hereby granted, free of charge") ||
            audContainsIgnoreCase(src, "MIT License"))
        {
            spdx_raw = "MIT";
        } else if (audContainsIgnoreCase(src, "Mozilla Public License") ||
            audContainsIgnoreCase(src, "MPL-2.0"))
        {
            spdx_raw = "MPL-2.0";
        } else if (audContainsIgnoreCase(src, "Redistribution and use in source and binary forms")) {
            spdx_raw = "BSD-3-Clause";
        } else if (audContainsIgnoreCase(src, "ISC License")) {
            spdx_raw = "ISC";
        }
    }

    if (audContainsIgnoreCase(src, "All Rights Reserved") ||
        audContainsIgnoreCase(src, "CONFIDENTIAL - DO NOT DISTRIBUTE"))
    {
        is_proprietary = true;
        if (!has_explicit && std.mem.eql(u8, spdx_raw, "UNKNOWN")) {
            spdx_raw = "Proprietary";
        }
    }

    const spdx_owned = alloc.dupe(u8, spdx_raw)?;
    return AuditLicenseInfo{
        spdx: spdx_owned,
        is_copyleft: is_copyleft,
        is_proprietary: is_proprietary,
        has_explicit_spdx: has_explicit,
    };
}

fn audRunGate1License(alloc: std.mem.Allocator, lic: AuditLicenseInfo, policy: AuditPolicy): AuditGate! {
    if (lic.is_copyleft && policy.deny_copyleft) {
        const msg = std.fmt.allocPrint(
            alloc,
            "Blocked strong copyleft license ({s}) under policy",
            .{lic.spdx},
        )?;
        return AuditGate{ id: 1, name: "copyright_license", passed: false, detail: msg };
    }
    if (lic.is_proprietary) {
        const msg = std.fmt.allocPrint(
            alloc,
            "Blocked unauthorized proprietary / All Rights Reserved copyright notice ({s})",
            .{lic.spdx},
        )?;
        return AuditGate{ id: 1, name: "copyright_license", passed: false, detail: msg };
    }
    const msg = std.fmt.allocPrint(alloc, "License compliant: {s}", .{lic.spdx})?;
    return AuditGate{ id: 1, name: "copyright_license", passed: true, detail: msg };
}

/// Gate 2: Capability Manifest Enforcement
fn audRunGate2Capability(alloc: std.mem.Allocator, code_no_comments: []const u8, policy: AuditPolicy): AuditGate! {
    let violations: std.ArrayListUnmanaged(u8) = .empty;
    errdefer violations.deinit(alloc);

    let vcount: usize = 0;
    if (!policy.allow_http && audContains(code_no_comments, "_.http(")) {
        if (vcount > 0) violations.appendSlice(alloc, ", ")?;
        violations.appendSlice(alloc, "_.http")?;
        vcount += 1;
    }
    if (!policy.allow_tool && audContains(code_no_comments, "_.tool(")) {
        if (vcount > 0) violations.appendSlice(alloc, ", ")?;
        violations.appendSlice(alloc, "_.tool")?;
        vcount += 1;
    }
    if (!policy.allow_spawn && audContains(code_no_comments, "_.spawn(")) {
        if (vcount > 0) violations.appendSlice(alloc, ", ")?;
        violations.appendSlice(alloc, "_.spawn")?;
        vcount += 1;
    }
    if (!policy.allow_fs_read && audContains(code_no_comments, "_.fs_read(")) {
        if (vcount > 0) violations.appendSlice(alloc, ", ")?;
        violations.appendSlice(alloc, "_.fs_read")?;
        vcount += 1;
    }

    if (vcount > 0) {
        const vslice = violations.items;
        const msg = std.fmt.allocPrint(alloc, "Unauthorized capability call(s): {s}", .{vslice})?;
        violations.deinit(alloc);
        return AuditGate{ id: 2, name: "capability_manifest", passed: false, detail: msg };
    }
    violations.deinit(alloc);
    const msg = alloc.dupe(u8, "All capability invocations match policy manifest")?;
    return AuditGate{ id: 2, name: "capability_manifest", passed: true, detail: msg };
}

pub fn calcShannonEntropy(s: []const u8): f64 {
    if (s.len == 0) return 0.0;
    let counts: [256]usize = undefined;
    let ci: usize = 0;
    while (ci < 256) : (ci += 1) {
        counts[ci] = 0;
    }
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        counts[s[i]] += 1;
    }
    const total = @as(f64, @floatFromInt(s.len));
    let entropy: f64 = 0.0;
    let b: usize = 0;
    while (b < 256) : (b += 1) {
        const cnt = counts[b];
        if (cnt > 0) {
            const p = @as(f64, @floatFromInt(cnt)) / total;
            entropy -= p * std.math.log2(p);
        }
    }
    return entropy;
}

fn audHasMixedSecretCharset(s: []const u8): bool {
    let has_upper = false;
    let has_lower = false;
    let has_digit = false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            return false;
        }
        if (c >= 'A' && c <= 'Z') {
            has_upper = true;
        } else if (c >= 'a' && c <= 'z') {
            has_lower = true;
        } else if (c >= '0' && c <= '9') {
            has_digit = true;
        }
    }
    return has_upper && has_lower && has_digit;
}

fn audHasConnStringCreds(src: []const u8): bool {
    const schemes: [6][]const u8 = [
        "postgres://",
        "postgresql://",
        "mysql://",
        "mongodb://",
        "redis://",
        "amqp://",
    ];
    let si: usize = 0;
    while (si < schemes.len) : (si += 1) {
        const scheme = schemes[si];
        let pos: usize = 0;
        while (pos + scheme.len < src.len) {
            if (idx := std.mem.indexOfPos(u8, src, pos, scheme)) {
                const rest_start = idx + scheme.len;
                let end = rest_start;
                while (end < src.len && !audIsSpace(src[end]) && src[end] != '"' && src[end] != '\'' && src[end] != '`') : (end += 1) {}
                const authority = src[rest_start..end];
                if (at_pos := std.mem.indexOfScalar(u8, authority, '@')) {
                    const userinfo = authority[0..at_pos];
                    if (colon_pos := std.mem.indexOfScalar(u8, userinfo, ':')) {
                        if (colon_pos + 1 < userinfo.len) {
                            return true;
                        }
                    }
                }
                pos = idx + scheme.len;
            } else {
                break;
            }
        }
    }
    return false;
}

fn audHasPemPrivateKey(src: []const u8): bool {
    let pos: usize = 0;
    while (pos < src.len) {
        if (idx := std.mem.indexOfPos(u8, src, pos, "BEGIN ")) {
            let line_end = idx + 6;
            while (line_end < src.len && src[line_end] != '\n' && src[line_end] != '\r') : (line_end += 1) {}
            if (audContains(src[idx..line_end], "PRIVATE KEY")) {
                return true;
            }
            pos = idx + 6;
        } else {
            break;
        }
    }
    return false;
}

fn audHasOpenAiKey(src: []const u8): bool {
    let pos: usize = 0;
    while (pos + 3 < src.len) {
        if (idx := std.mem.indexOfPos(u8, src, pos, "sk-")) {
            let k = idx + 3;
            let token_len: usize = 0;
            while (k < src.len) : (k += 1) {
                const c = src[k];
                if (audIsIdentChar(c) || c == '-') {
                    token_len += 1;
                } else {
                    break;
                }
            }
            if (token_len >= 12) {
                return true;
            }
            pos = idx + 3;
        } else {
            break;
        }
    }
    return false;
}

fn audScanHighEntropyLiterals(src: []const u8): f64 {
    let max_hit: f64 = 0.0;
    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c == '"' || c == '`') {
            const quote = c;
            const start = i + 1;
            i += 1;
            while (i < src.len) {
                if (src[i] == '\\' && i + 1 < src.len) {
                    i += 2;
                    continue;
                }
                if (src[i] == quote) break;
                i += 1;
            }
            if (i < src.len && i > start) {
                const lit = src[start..i];
                if (lit.len >= AUD_ENTROPY_MIN_LEN && audHasMixedSecretCharset(lit)) {
                    const ent = calcShannonEntropy(lit);
                    if (ent >= AUD_ENTROPY_THRESHOLD && ent > max_hit) {
                        max_hit = ent;
                    }
                }
            }
            if (i < src.len) i += 1;
            continue;
        }
        i += 1;
    }
    return max_hit;
}

/// Gate 3: Secret & Credential Scanner (Gitleaks/TruffleHog patterns + Shannon entropy)
fn audHasTelegramBotToken(src: []const u8): bool {
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        if (src[i] == ':') {
            // Count preceding decimal digits (8..12 digits for Telegram Bot ID)
            let d_start: usize = i;
            while (d_start > 0 && src[d_start - 1] >= '0' && src[d_start - 1] <= '9') {
                d_start -= 1;
            }
            const digit_count = i - d_start;
            if (digit_count >= 8 && digit_count <= 12) {
                // Boundary check before digits: must not be a digit, and if alpha only allow "bot" prefix
                let valid_prefix = true;
                if (d_start > 0) {
                    const prev = src[d_start - 1];
                    if ((prev >= 'a' && prev <= 'z') || (prev >= 'A' && prev <= 'Z') || prev == '_') {
                        valid_prefix = d_start >= 3 &&
                            (src[d_start - 3] == 'b' || src[d_start - 3] == 'B') &&
                            (src[d_start - 2] == 'o' || src[d_start - 2] == 'O') &&
                            (src[d_start - 1] == 't' || src[d_start - 1] == 'T');
                    }
                }
                if (valid_prefix) {
                    let t_end: usize = i + 1;
                    while (t_end < src.len) : (t_end += 1) {
                        const c = src[t_end];
                        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                            (c >= '0' && c <= '9') || c == '_' || c == '-';
                        if (!ok) break;
                    }
                    if (t_end - (i + 1) >= 24) {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

fn audHasCloudflareToken(src: []const u8): bool {
    return audContains(src, "cfut_") || audContainsIgnoreCase(src, "cf_api_token");
}

fn audHasPlaintextCloudSecret(src: []const u8): bool {
    return audContains(src, "sk-ant-") ||
        audContains(src, "sk-proj-") ||
        audContains(src, "AIzaSy") ||
        audContains(src, "ghp_") ||
        audContains(src, "gho_") ||
        audContains(src, "github_pat_") ||
        audContains(src, "xoxb-") ||
        audContains(src, "xoxp-") ||
        audContains(src, "xoxa-") ||
        audHasCloudflareToken(src) ||
        audHasTelegramBotToken(src) ||
        audHasOpenAiKey(src);
}

fn audParseIpv4Octet(s: []const u8, start: usize, end: *usize): u16? {
    let i: usize = start;
    if (i >= s.len || s[i] < '0' || s[i] > '9') return null;
    let val: u16 = 0;
    let digits: usize = 0;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {
        digits += 1;
        if (digits > 3) return null;
        val = val * 10 + ((s[i] - '0') as u16);
    }
    if (val > 255) return null;
    end.* = i;
    return val;
}

fn audIsPrivateOrReservedIpv4(a: u16, b: u16): bool {
    if (a == 0 || a == 10 || a == 127 || a >= 224) return true;
    if (a == 169 && b == 254) return true;
    if (a == 172 && b >= 16 && b <= 31) return true;
    if (a == 192 && b == 168) return true;
    if (a == 100 && b >= 64 && b <= 127) return true;
    return false;
}

/// Scans string literals for hardcoded public (non-RFC1918) IPv4 addresses (e.g. "http://8.8.8.8/..." or "1.2.3.4:443").
fn audHasHardcodedPublicIpv4InStrings(src: []const u8): bool {
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        if (src[i] == '"') {
            let j: usize = i + 1;
            while (j < src.len && src[j] != '"' && src[j] != '\n') : (j += 1) {
                if (src[j] == '\\' && j + 1 < src.len) {
                    j += 1;
                    continue;
                }
                if (src[j] >= '1' && src[j] <= '9') {
                    // Must not be preceded by alphanumeric, '.', or 'v'/'V' (avoids version strings like v1.2.3.4)
                    if (j > i + 1) {
                        const prev = src[j - 1];
                        if ((prev >= '0' && prev <= '9') || (prev >= 'a' && prev <= 'z') || (prev >= 'A' && prev <= 'Z') || prev == '.') {
                            continue;
                        }
                    }
                    let p: usize = j;
                    const o1 = audParseIpv4Octet(src, p, &p) orelse continue;
                    if (p >= src.len || src[p] != '.') continue;
                    p += 1;
                    const o2 = audParseIpv4Octet(src, p, &p) orelse continue;
                    if (p >= src.len || src[p] != '.') continue;
                    p += 1;
                    * = audParseIpv4Octet(src, p, &p) orelse continue;
                    if (p >= src.len || src[p] != '.') continue;
                    p += 1;
                    * = audParseIpv4Octet(src, p, &p) orelse continue;
                    // Trailing boundary must not be digit, '.', or letter
                    if (p < src.len) {
                        const nxt = src[p];
                        if ((nxt >= '0' && nxt <= '9') || (nxt >= 'a' && nxt <= 'z') || (nxt >= 'A' && nxt <= 'Z') || nxt == '.') {
                            continue;
                        }
                    }
                    if (!audIsPrivateOrReservedIpv4(o1, o2)) {
                        return true;
                    }
                }
            }
            i = j;
        }
    }
    return false;
}

fn audHasUnwhitelistedEgressTunnel(src: []const u8): bool {
    if (audContainsIgnoreCase(src, "@egress-allow:") || audContainsIgnoreCase(src, "egress_allowlist")) {
        return false;
    }
    if (audHasHardcodedPublicIpv4InStrings(src)) return true;
    return audContainsIgnoreCase(src, "hooks.slack.com") ||
        audContainsIgnoreCase(src, "discord.com/api/webhooks") ||
        audContainsIgnoreCase(src, "discordapp.com/api/webhooks") ||
        audContainsIgnoreCase(src, "webhook.site") ||
        audContainsIgnoreCase(src, "ngrok.io") ||
        audContainsIgnoreCase(src, "ngrok-free.app") ||
        audContainsIgnoreCase(src, "trycloudflare.com") ||
        audContainsIgnoreCase(src, "localtunnel.me") ||
        audContainsIgnoreCase(src, "serveo.net") ||
        audContainsIgnoreCase(src, "pipedream.net") ||
        audContainsIgnoreCase(src, "oastify.com");
}

fn audRunGate3SecretScan(alloc: std.mem.Allocator, src: []const u8): AuditGate! {
    let hits: std.ArrayListUnmanaged(u8) = .empty;
    errdefer hits.deinit(alloc);
    let hcount: usize = 0;

    if (audContains(src, "AKIA")) {
        hits.appendSlice(alloc, "aws_access_key")?;
        hcount += 1;
    }
    if (audContains(src, "ghp_") || audContains(src, "gho_") || audContains(src, "github_pat_")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "github_token")?;
        hcount += 1;
    }
    if (audContains(src, "sk-ant-")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "anthropic_api_key")?;
        hcount += 1;
    }
    if (audContains(src, "sk-proj-") || audHasOpenAiKey(src)) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "api_sk_key")?;
        hcount += 1;
    }
    if (audContains(src, "AIzaSy")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "google_api_key")?;
        hcount += 1;
    }
    if (audContains(src, "xoxb-") || audContains(src, "xoxp-") || audContains(src, "xoxa-")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "slack_token")?;
        hcount += 1;
    }
    if (audHasCloudflareToken(src)) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "cloudflare_api_token")?;
        hcount += 1;
    }
    if (audHasTelegramBotToken(src)) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "telegram_bot_token")?;
        hcount += 1;
    }
    if (audHasPemPrivateKey(src)) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "pem_private_key")?;
        hcount += 1;
    }
    if (audHasConnStringCreds(src)) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "credential_uri")?;
        hcount += 1;
    }

    const max_ent = audScanHighEntropyLiterals(src);
    if (max_ent >= AUD_ENTROPY_THRESHOLD) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        const ent_tag = std.fmt.allocPrint(alloc, "high_entropy_literal({d:.2}b)", .{max_ent})?;
        defer alloc.free(ent_tag);
        hits.appendSlice(alloc, ent_tag)?;
        hcount += 1;
    }

    if (hcount > 0) {
        const msg = std.fmt.allocPrint(alloc, "Detected potential secret(s): {s}", .{hits.items})?;
        hits.deinit(alloc);
        return AuditGate{ id: 3, name: "secret_scan", passed: false, detail: msg };
    }
    hits.deinit(alloc);
    const msg = alloc.dupe(u8, "No hardcoded credentials or high-entropy secrets detected")?;
    return AuditGate{ id: 3, name: "secret_scan", passed: true, detail: msg };
}

/// Gate 4: YARA-Style Anomalous Command & Behavior Patterns
fn audRunGate4MalwareYara(alloc: std.mem.Allocator, src: []const u8): AuditGate! {
    let hits: std.ArrayListUnmanaged(u8) = .empty;
    errdefer hits.deinit(alloc);
    let hcount: usize = 0;

    if (audContains(src, "/dev/tcp/")) {
        hits.appendSlice(alloc, "net_dev_tcp")?;
        hcount += 1;
    }
    if (audContains(src, "bash -i")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "interactive_bash")?;
        hcount += 1;
    }
    if (audContains(src, "nc -e") || audContains(src, "ncat -e")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "netcat_exec")?;
        hcount += 1;
    }
    if (audContains(src, "rm -rf /")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "destructive_rm_root")?;
        hcount += 1;
    }
    if (audContains(src, "/etc/shadow")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "etc_shadow_access")?;
        hcount += 1;
    }
    if (audContains(src, "curl ") && (audContains(src, "| sh") || audContains(src, "| bash"))) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "curl_pipe_shell")?;
        hcount += 1;
    }
    if (audContains(src, "chmod 777")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "chmod_777")?;
        hcount += 1;
    }

    if (hcount > 0) {
        const msg = std.fmt.allocPrint(alloc, "Blocked anomalous behavior pattern(s): {s}", .{hits.items})?;
        hits.deinit(alloc);
        return AuditGate{ id: 4, name: "malware_yara", passed: false, detail: msg };
    }
    hits.deinit(alloc);
    const msg = alloc.dupe(u8, "No anomalous shell/system patterns matched")?;
    return AuditGate{ id: 4, name: "malware_yara", passed: true, detail: msg };
}

fn audDepAllowed(dep: []const u8): bool {
    if (std.mem.eql(u8, dep, "std")) return true;
    if (std.mem.startsWith(u8, dep, "cap:")) return true;
    if (std.mem.startsWith(u8, dep, "capdux:")) return true;
    if (std.mem.startsWith(u8, dep, "./")) return true;
    if (std.mem.startsWith(u8, dep, "../")) return true;
    return false;
}

fn audExtractImports(alloc: std.mem.Allocator, code_no_comments: []const u8): std.ArrayListUnmanaged([]const u8)! {
    let deps: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer deps.deinit(alloc);

    let pos: usize = 0;
    while (pos < code_no_comments.len) {
        if (imp_idx := std.mem.indexOfPos(u8, code_no_comments, pos, "import")) {
            const left_ok = (imp_idx == 0) || !audIsIdentChar(code_no_comments[imp_idx - 1]);
            const after_imp = imp_idx + 6;
            const right_ok = (after_imp < code_no_comments.len) && audIsSpace(code_no_comments[after_imp]);
            if (left_ok && right_ok) {
                let stmt_end = after_imp;
                while (stmt_end < code_no_comments.len && code_no_comments[stmt_end] != ';' && code_no_comments[stmt_end] != '\n') : (stmt_end += 1) {}
                const stmt = code_no_comments[after_imp..stmt_end];
                if (from_idx := std.mem.indexOf(u8, stmt, "from")) {
                    let q1 = from_idx + 4;
                    while (q1 < stmt.len && stmt[q1] != '"') : (q1 += 1) {}
                    if (q1 < stmt.len && stmt[q1] == '"') {
                        const dep_start = q1 + 1;
                        let q2 = dep_start;
                        while (q2 < stmt.len && stmt[q2] != '"') : (q2 += 1) {}
                        if (q2 < stmt.len && q2 > dep_start) {
                            const dep = stmt[dep_start..q2];
                            let seen = false;
                            let di: usize = 0;
                            while (di < deps.items.len) : (di += 1) {
                                if (std.mem.eql(u8, deps.items[di], dep)) {
                                    seen = true;
                                    break;
                                }
                            }
                            if (!seen) {
                                deps.append(alloc, dep)?;
                            }
                        }
                    }
                }
                pos = stmt_end;
                continue;
            }
            pos = imp_idx + 6;
        } else {
            break;
        }
    }
    return deps;
}

/// Gate 5: Import Dependency Whitelist
fn audRunGate5Deps(alloc: std.mem.Allocator, deps: []const []const u8): AuditGate! {
    let bad: std.ArrayListUnmanaged(u8) = .empty;
    errdefer bad.deinit(alloc);
    let bad_count: usize = 0;

    let i: usize = 0;
    while (i < deps.len) : (i += 1) {
        const dep = deps[i];
        if (!audDepAllowed(dep)) {
            if (bad_count > 0) bad.appendSlice(alloc, ", ")?;
            bad.appendSlice(alloc, dep)?;
            bad_count += 1;
        }
    }

    if (bad_count > 0) {
        const msg = std.fmt.allocPrint(alloc, "Disallowed third-party import(s): {s}", .{bad.items})?;
        bad.deinit(alloc);
        return AuditGate{ id: 5, name: "dependency_whitelist", passed: false, detail: msg };
    }
    bad.deinit(alloc);
    const msg = std.fmt.allocPrint(alloc, "Verified {d} import(s) against whitelist", .{deps.len})?;
    return AuditGate{ id: 5, name: "dependency_whitelist", passed: true, detail: msg };
}

/// Gate 6: Capdux Safe-CP Sandbox Gate
fn audRunGate6SafeCp(alloc: std.mem.Allocator, code_sanitized: []const u8): AuditGate! {
    let hits: std.ArrayListUnmanaged(u8) = .empty;
    errdefer hits.deinit(alloc);
    let hcount: usize = 0;

    if (audHasKeywordBeforeDelim(code_sanitized, "unsafe", '{')) {
        hits.appendSlice(alloc, "unsafe{}")?;
        hcount += 1;
    }
    if (audContains(code_sanitized, "@c {") || audContains(code_sanitized, "@c{")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "@c{}")?;
        hcount += 1;
    }
    if (audHasKeywordBeforeDelim(code_sanitized, "zig", '{')) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "zig{}")?;
        hcount += 1;
    }
    if (audContains(code_sanitized, "@ptrCast")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "@ptrCast")?;
        hcount += 1;
    }
    if (audContains(code_sanitized, "@intToPtr") || audContains(code_sanitized, "@ptrFromInt")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "@intToPtr/@ptrFromInt")?;
        hcount += 1;
    }
    if (audHasWord(code_sanitized, "syscall")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "syscall")?;
        hcount += 1;
    }
    if (audHasKeywordBeforeDelim(code_sanitized, "asm", '(') || audContains(code_sanitized, "asm volatile")) {
        if (hcount > 0) hits.appendSlice(alloc, ", ")?;
        hits.appendSlice(alloc, "inline_asm")?;
        hcount += 1;
    }

    if (hcount > 0) {
        const msg = std.fmt.allocPrint(alloc, "Blocked unsafe sandbox escape primitive(s): {s}", .{hits.items})?;
        hits.deinit(alloc);
        return AuditGate{ id: 6, name: "safe_cp_sandbox", passed: false, detail: msg };
    }
    hits.deinit(alloc);
    const msg = alloc.dupe(u8, "Safe-CP sandbox invariant verified (0 escape primitives)")?;
    return AuditGate{ id: 6, name: "safe_cp_sandbox", passed: true, detail: msg };
}

fn audHasUnboundedWhileTrue(code_sanitized: []const u8): bool {
    let pos: usize = 0;
    while (pos + 5 < code_sanitized.len) {
        if (idx := std.mem.indexOfPos(u8, code_sanitized, pos, "while")) {
            const left_ok = (idx == 0) || !audIsIdentChar(code_sanitized[idx - 1]);
            let k = idx + 5;
            const right_ok = (k < code_sanitized.len) && !audIsIdentChar(code_sanitized[k]);
            if (left_ok && right_ok) {
                while (k < code_sanitized.len && audIsSpace(code_sanitized[k])) : (k += 1) {}
                if (k < code_sanitized.len && code_sanitized[k] == '(') {
                    k += 1;
                    while (k < code_sanitized.len && audIsSpace(code_sanitized[k])) : (k += 1) {}
                    if (k + 4 <= code_sanitized.len && std.mem.eql(u8, code_sanitized[k..k + 4], "true")) {
                        k += 4;
                        while (k < code_sanitized.len && audIsSpace(code_sanitized[k])) : (k += 1) {}
                        if (k < code_sanitized.len && code_sanitized[k] == ')') {
                            k += 1;
                            while (k < code_sanitized.len && audIsSpace(code_sanitized[k])) : (k += 1) {}
                            if (k < code_sanitized.len && code_sanitized[k] == '{') {
                                const body_start = k + 1;
                                let depth: usize = 1;
                                k += 1;
                                while (k < code_sanitized.len && depth > 0) : (k += 1) {
                                    if (code_sanitized[k] == '{') {
                                        depth += 1;
                                    } else if (code_sanitized[k] == '}') {
                                        depth -= 1;
                                    }
                                }
                                const body_end = if (k > body_start) k - 1 else body_start;
                                const body = code_sanitized[body_start..body_end];
                                if (!audHasWord(body, "break") &&
                                    !audHasWord(body, "return") &&
                                    !audHasWord(body, "await"))
                                {
                                    return true;
                                }
                            }
                        }
                    }
                }
            }
            pos = idx + 5;
        } else {
            break;
        }
    }
    return false;
}

fn audMaxBracketDepth(code_sanitized: []const u8): usize {
    let cur: usize = 0;
    let max_d: usize = 0;
    let i: usize = 0;
    while (i < code_sanitized.len) : (i += 1) {
        const c = code_sanitized[i];
        if (c == '{' || c == '(' || c == '[') {
            cur += 1;
            if (cur > max_d) max_d = cur;
        } else if (c == '}' || c == ')' || c == ']') {
            if (cur > 0) cur -= 1;
        }
    }
    return max_d;
}

fn audHasOversizedStackArray(code_sanitized: []const u8): bool {
    let i: usize = 0;
    while (i < code_sanitized.len) : (i += 1) {
        if (code_sanitized[i] == '[') {
            let k = i + 1;
            while (k < code_sanitized.len && audIsSpace(code_sanitized[k])) : (k += 1) {}
            if (k < code_sanitized.len && code_sanitized[k] >= '0' && code_sanitized[k] <= '9') {
                let val: u64 = 0;
                let digits: usize = 0;
                while (k < code_sanitized.len) : (k += 1) {
                    const ch = code_sanitized[k];
                    if (ch >= '0' && ch <= '9') {
                        if (val < AUD_MAX_STACK_ARRAY_LEN) {
                            val = val * 10 + @as(u64, ch - '0');
                        }
                        digits += 1;
                    } else if (ch == '_') {
                        continue;
                    } else {
                        break;
                    }
                }
                while (k < code_sanitized.len && audIsSpace(code_sanitized[k])) : (k += 1) {}
                if (digits > 0 && val >= AUD_MAX_STACK_ARRAY_LEN && k < code_sanitized.len && code_sanitized[k] == ']') {
                    return true;
                }
            }
        }
    }
    return false;
}

/// Gate 7: Resource Exhaustion & Stack-Overflow Protection
fn audRunGate7ResourceExhaustion(alloc: std.mem.Allocator, src: []const u8, code_sanitized: []const u8): AuditGate! {
    let issues: std.ArrayListUnmanaged(u8) = .empty;
    errdefer issues.deinit(alloc);
    let icount: usize = 0;

    if (src.len > AUD_MAX_SOURCE_BYTES) {
        const s = std.fmt.allocPrint(alloc, "source_too_large({d}B>{d}B)", .{ src.len, AUD_MAX_SOURCE_BYTES })?;
        defer alloc.free(s);
        issues.appendSlice(alloc, s)?;
        icount += 1;
    }
    if (audHasUnboundedWhileTrue(code_sanitized)) {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "unbounded_while_true")?;
        icount += 1;
    }
    const max_depth = audMaxBracketDepth(code_sanitized);
    if (max_depth > AUD_MAX_NESTING_DEPTH) {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        const d = std.fmt.allocPrint(alloc, "nesting_depth({d}>{d})", .{ max_depth, AUD_MAX_NESTING_DEPTH })?;
        defer alloc.free(d);
        issues.appendSlice(alloc, d)?;
        icount += 1;
    }
    if (audHasOversizedStackArray(code_sanitized)) {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "oversized_stack_array(>=1000000)")?;
        icount += 1;
    }

    if (icount > 0) {
        const msg = std.fmt.allocPrint(alloc, "Resource exhaustion risk(s): {s}", .{issues.items})?;
        issues.deinit(alloc);
        return AuditGate{ id: 7, name: "resource_exhaustion", passed: false, detail: msg };
    }
    issues.deinit(alloc);
    const msg = std.fmt.allocPrint(
        alloc,
        "Within limits (size={d}B, max_depth={d})",
        .{ src.len, max_depth },
    )?;
    return AuditGate{ id: 7, name: "resource_exhaustion", passed: true, detail: msg };
}

/// Gate 8: Reproducible CycloneDX 1.5 Lightweight SBOM
fn audRunGate8Sbom(
    alloc: std.mem.Allocator,
    src_len: usize,
    sbom_sha256: []const u8,
    deps_count: usize,
    spdx: []const u8,
): AuditGate! {
    if (src_len == 0 || sbom_sha256.len != 64) {
        const msg = alloc.dupe(u8, "Empty source cannot generate reproducible CycloneDX SBOM")?;
        return AuditGate{ id: 8, name: "sbom_reproducible", passed: false, detail: msg };
    }
    const prefix = sbom_sha256[0..16];
    const msg = std.fmt.allocPrint(
        alloc,
        "CycloneDX-1.5 sha256={s}... deps={d} license={s}",
        .{ prefix, deps_count, spdx },
    )?;
    return AuditGate{ id: 8, name: "sbom_reproducible", passed: true, detail: msg };
}

/// Gate 9: Shadow Compliance (Brace Balance, SSRF Cloud Metadata, Actor Structural Integrity)
fn audRunGate9ShadowCompliance(alloc: std.mem.Allocator, src: []const u8, code_sanitized: []const u8): AuditGate! {
    let issues: std.ArrayListUnmanaged(u8) = .empty;
    errdefer issues.deinit(alloc);
    let icount: usize = 0;

    // 1. Brace balance check
    let balance: i64 = 0;
    let unbalanced = false;
    let i: usize = 0;
    while (i < code_sanitized.len) : (i += 1) {
        if (code_sanitized[i] == '{') {
            balance += 1;
        } else if (code_sanitized[i] == '}') {
            balance -= 1;
            if (balance < 0) {
                unbalanced = true;
                break;
            }
        }
    }
    if (balance != 0) unbalanced = true;
    if (unbalanced) {
        issues.appendSlice(alloc, "unbalanced_braces")?;
        icount += 1;
    }

    // 2. Cloud metadata SSRF endpoint check
    if (audContains(src, "169.254.169.254") ||
        audContainsIgnoreCase(src, "metadata.google.internal") ||
        audContains(src, "169.254.170.2") ||
        audContainsIgnoreCase(src, "metadata.azure.com"))
    {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "ssrf_cloud_metadata")?;
        icount += 1;
    }

    // 2b. Zero-plaintext cloud secret linkage (Rule 9 / Gate 3 synergy for TS->CP & Dux sandboxes)
    if (audHasPlaintextCloudSecret(src)) {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "plaintext_cloud_secret")?;
        icount += 1;
    }

    // 2c. Undeclared public IPv4 or unwhitelisted webhook/tunnel egress check
    if (audHasUnwhitelistedEgressTunnel(src)) {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "undeclared_public_egress")?;
        icount += 1;
    }

    // 3. Actor / Dux / WebDux / module structural integrity check
    const has_actor = audHasWord(code_sanitized, "class") &&
        (audContains(code_sanitized, "extends Actor") ||
         audContains(code_sanitized, "extends WebActor") ||
         audContains(code_sanitized, "extends Dux") ||
         audContains(code_sanitized, "extends WebDux"));
    const has_fn = audHasWord(code_sanitized, "fn");
    const has_struct = audHasWord(code_sanitized, "struct");
    if (!has_actor && !has_fn && !has_struct) {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "missing_actor_or_fn_structure")?;
        icount += 1;
    } else if (has_actor &&
        !audHasWord(code_sanitized, "onMessage") &&
        !audHasWord(code_sanitized, "onRequest") &&
        !audHasWord(code_sanitized, "onFetch") &&
        !audHasWord(code_sanitized, "fn"))
    {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "incomplete_actor_handler")?;
        icount += 1;
    }

    if (icount > 0) {
        const msg = std.fmt.allocPrint(alloc, "Shadow compliance failure(s): {s}", .{issues.items})?;
        issues.deinit(alloc);
        return AuditGate{ id: 9, name: "shadow_compliance", passed: false, detail: msg };
    }
    issues.deinit(alloc);
    const msg = alloc.dupe(u8, "Balanced braces, zero SSRF/plaintext secrets/undeclared egress, valid Actor/Dux/module structure")?;
    return AuditGate{ id: 9, name: "shadow_compliance", passed: true, detail: msg };
}

fn audHasSharedPlatformLlmKey(src: []const u8): bool {
    return audContainsIgnoreCase(src, "SHARED_OPENAI_KEY") ||
        audContainsIgnoreCase(src, "PLATFORM_API_KEY") ||
        audContainsIgnoreCase(src, "GLOBAL_LLM_KEY") ||
        audContainsIgnoreCase(src, "SHARED_LLM_KEY") ||
        audContainsIgnoreCase(src, "MASTER_API_KEY");
}

fn audHasDirectLlmBypassEgress(src: []const u8): bool {
    if (audContainsIgnoreCase(src, "@egress-allow:") || audContainsIgnoreCase(src, "egress_allowlist")) {
        return false;
    }
    if (audHasUnwhitelistedEgressTunnel(src)) return true;
    return audContainsIgnoreCase(src, "https://api.openai.com") ||
        audContainsIgnoreCase(src, "https://api.anthropic.com") ||
        audContainsIgnoreCase(src, "https://generativelanguage.googleapis.com") ||
        audContainsIgnoreCase(src, "https://api.deepseek.com") ||
        audContainsIgnoreCase(src, "https://openrouter.ai/api");
}

fn audHasTenantIsolationViolation(src: []const u8, code_sanitized: []const u8): bool {
    // 1. Mutable global tenant state anti-patterns
    if (audContains(code_sanitized, "let g_tenant") ||
        audContains(code_sanitized, "let current_tenant") ||
        audContains(code_sanitized, "let active_tenant") ||
        audContains(code_sanitized, "let global_tenant"))
    {
        return true;
    }
    // 2. Hardcoded privileged / wildcard cross-tenant override literals
    return audContains(src, "tenant_id = \"*\"") ||
        audContains(src, "tenant_id = \"admin\"") ||
        audContains(src, "tenant_id = \"root\"") ||
        audContains(src, "tenant_id = \"system\"") ||
        audContains(src, "tenant_id: \"*\"") ||
        audContains(src, "tenant_id: \"admin\"") ||
        audContains(src, "tenant_id: \"root\"");
}

/// Gate 10: AI Agent Rule 9 & TS->CP Transpilation Compliance
/// (Zero plaintext/shared LLM keys, User-Edge egress enforcement, multi-tenant isolation,
///  @generated_from_ts SPDX provenance & prompt-boundary guard)
fn audRunGate10AgentRule9Ts2Cp(
    alloc: std.mem.Allocator,
    src: []const u8,
    code_sanitized: []const u8,
    lic: AuditLicenseInfo,
): AuditGate! {
    let issues: std.ArrayListUnmanaged(u8) = .empty;
    errdefer issues.deinit(alloc);
    let icount: usize = 0;

    // 1. Zero plaintext LLM keys & shared platform key declarations
    if (audHasPlaintextCloudSecret(src) || audHasSharedPlatformLlmKey(src)) {
        issues.appendSlice(alloc, "shared_or_plaintext_llm_key")?;
        icount += 1;
    }

    // 2. User-Edge egress allowlist enforcement (blocks direct LLM/public egress unless @egress-allow:)
    if (audHasDirectLlmBypassEgress(src)) {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "bypass_user_edge_egress")?;
        icount += 1;
    }

    // 3. Multi-tenant isolation: forbid hardcoded privileged tenant_id or global mutable tenant state
    if (audHasTenantIsolationViolation(src, code_sanitized)) {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "tenant_isolation_violation")?;
        icount += 1;
    }

    // 4. @generated_from_ts provenance & prompt-boundary integrity
    if (audContains(src, "@generated_from_ts")) {
        const has_origin = audContainsIgnoreCase(src, "Source:") ||
            audContainsIgnoreCase(src, "Origin:") ||
            audContains(src, "@generated_from_ts:");
        if (!lic.has_explicit_spdx || !has_origin) {
            if (icount > 0) issues.appendSlice(alloc, ", ")?;
            issues.appendSlice(alloc, "ts2cp_missing_spdx_provenance")?;
            icount += 1;
        }
    }

    if (audContainsIgnoreCase(src, "dump_system_prompt") ||
        audContainsIgnoreCase(src, "leak_prompt") ||
        (audContainsIgnoreCase(src, "system_prompt") && audHasUnwhitelistedEgressTunnel(src)))
    {
        if (icount > 0) issues.appendSlice(alloc, ", ")?;
        issues.appendSlice(alloc, "prompt_boundary_violation")?;
        icount += 1;
    }

    if (icount > 0) {
        const msg = std.fmt.allocPrint(alloc, "Agent Rule 9 / TS->CP violation(s): {s}", .{issues.items})?;
        issues.deinit(alloc);
        return AuditGate{ id: 10, name: "agent_rule9_ts2cp", passed: false, detail: msg };
    }
    issues.deinit(alloc);
    const msg = alloc.dupe(u8, "Rule 9 BYOK/egress, tenant isolation, TS->CP provenance & prompt boundary verified")?;
    return AuditGate{ id: 10, name: "agent_rule9_ts2cp", passed: true, detail: msg };
}

/// 9-Gate Automated Security, Copyright Compliance & Reproducible SBOM Audit Entry Point.
/// Input format: `policy_flags\x1frepo_name\x1ffile_path\x1fsource_code` or raw `source_code`.
/// Returns owned JSON report string allocated by `alloc`.
pub fn handleAuditScan(alloc: std.mem.Allocator, payload: []const u8): ([]u8)! {
    let policy_flags: []const u8 = "strict";
    let repo_name: []const u8 = "default";
    let file_path: []const u8 = "agent.cp";
    let source_code: []const u8 = payload;

    if (s1 := std.mem.indexOfScalar(u8, payload, AUD_SEP)) {
        policy_flags = payload[0..s1];
        const rest1 = payload[s1 + 1..payload.len];
        if (s2 := std.mem.indexOfScalar(u8, rest1, AUD_SEP)) {
            repo_name = rest1[0..s2];
            const rest2 = rest1[s2 + 1..rest1.len];
            if (s3 := std.mem.indexOfScalar(u8, rest2, AUD_SEP)) {
                file_path = rest2[0..s3];
                source_code = rest2[s3 + 1..rest2.len];
            } else {
                source_code = rest2;
            }
        } else {
            source_code = rest1;
        }
    }

    const policy = parseAuditPolicy(policy_flags);

    const code_no_comments = audStripComments(alloc, source_code)?;
    defer alloc.free(code_no_comments);

    const code_sanitized = audStripCommentsAndStrings(alloc, source_code)?;
    defer alloc.free(code_sanitized);

    // Compute deterministic SHA-256 SBOM fingerprint
    let hasher = StreamingHasher.init(HashAlg.Sha256);
    hasher.update(source_code);
    const sbom_sha256 = hasher.finalHex(alloc)?;
    defer alloc.free(sbom_sha256);

    // Extract imports once (shared by Gate 5 & Gate 8)
    let deps = audExtractImports(alloc, code_no_comments)?;
    defer deps.deinit(alloc);

    // Detect SPDX license once (shared by Gate 1 & Gate 8)
    const lic = detectSpdxLicense(alloc, source_code)?;
    defer alloc.free(lic.spdx);

    // Execute all 10 gates
    const g1 = audRunGate1License(alloc, lic, policy)?;
    defer alloc.free(g1.detail);
    const g2 = audRunGate2Capability(alloc, code_no_comments, policy)?;
    defer alloc.free(g2.detail);
    const g3 = audRunGate3SecretScan(alloc, source_code)?;
    defer alloc.free(g3.detail);
    const g4 = audRunGate4MalwareYara(alloc, source_code)?;
    defer alloc.free(g4.detail);
    const g5 = audRunGate5Deps(alloc, deps.items)?;
    defer alloc.free(g5.detail);
    const g6 = audRunGate6SafeCp(alloc, code_sanitized)?;
    defer alloc.free(g6.detail);
    const g7 = audRunGate7ResourceExhaustion(alloc, source_code, code_sanitized)?;
    defer alloc.free(g7.detail);
    const g8 = audRunGate8Sbom(alloc, source_code.len, sbom_sha256, deps.items.len, lic.spdx)?;
    defer alloc.free(g8.detail);
    const g9 = audRunGate9ShadowCompliance(alloc, source_code, code_sanitized)?;
    defer alloc.free(g9.detail);
    const g10 = audRunGate10AgentRule9Ts2Cp(alloc, source_code, code_sanitized, lic)?;
    defer alloc.free(g10.detail);

    const gates: [10]AuditGate = [ g1, g2, g3, g4, g5, g6, g7, g8, g9, g10 ];

    let failed_gates: usize = 0;
    let gi: usize = 0;
    while (gi < 10) : (gi += 1) {
        if (!gates[gi].passed) {
            failed_gates += 1;
        }
    }

    const passed = failed_gates == 0;
    const score: usize = if (failed_gates == 0) 100 else if (failed_gates >= 10) 0 else 100 - failed_gates * 10;

    // Build escaped JSON response
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const hdr = std.fmt.allocPrint(
        alloc,
        "{{\"passed\":{s},\"score\":{d},\"repo\":\"",
        .{ if (passed) "true" else "false", score },
    )?;
    defer alloc.free(hdr);
    out.appendSlice(alloc, hdr)?;

    audAppendJsonEscaped(alloc, &out, repo_name)?;
    out.appendSlice(alloc, "\",\"file\":\"")?;
    audAppendJsonEscaped(alloc, &out, file_path)?;
    out.appendSlice(alloc, "\",\"spdx_license\":\"")?;
    audAppendJsonEscaped(alloc, &out, lic.spdx)?;
    out.appendSlice(alloc, "\",\"sbom_sha256\":\"")?;
    audAppendJsonEscaped(alloc, &out, sbom_sha256)?;
    out.appendSlice(alloc, "\",\"deps\":[")?;

    let di: usize = 0;
    while (di < deps.items.len) : (di += 1) {
        if (di > 0) out.append(alloc, ',')?;
        out.append(alloc, '"')?;
        audAppendJsonEscaped(alloc, &out, deps.items[di])?;
        out.append(alloc, '"')?;
    }

    const mid = std.fmt.allocPrint(alloc, "],\"failed_gates\":{d},\"gates\":[", .{failed_gates})?;
    defer alloc.free(mid);
    out.appendSlice(alloc, mid)?;

    gi = 0;
    while (gi < 10) : (gi += 1) {
        if (gi > 0) out.append(alloc, ',')?;
        const g = gates[gi];
        const g_head = std.fmt.allocPrint(
            alloc,
            "{{\"id\":{d},\"name\":\"{s}\",\"passed\":{s},\"detail\":\"",
            .{ g.id, g.name, if (g.passed) "true" else "false" },
        )?;
        defer alloc.free(g_head);
        out.appendSlice(alloc, g_head)?;
        audAppendJsonEscaped(alloc, &out, g.detail)?;
        out.appendSlice(alloc, "\"}")?;
    }

    out.appendSlice(alloc, "]}")?;
    return out.toOwnedSlice(alloc)?;
}


/// Structured 9-gate security, license & SBOM audit helper (avoids manual \x1f payload framing).
pub fn scanSource(
    alloc: std.mem.Allocator,
    policy_flags: []const u8,
    repo_name: []const u8,
    file_path: []const u8,
    source_code: []const u8,
): ([]u8)! {
    const payload = std.fmt.allocPrint(
        alloc,
        "{s}\x1f{s}\x1f{s}\x1f{s}",
        .{ policy_flags, repo_name, file_path, source_code },
    )?;
    defer alloc.free(payload);
    return handleAuditScan(alloc, payload)?;
}
