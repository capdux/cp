// Source: Absorbed from _ref/playwright/packages/playwright-core/src/client/locator.ts | Synced: 2026-11-28
// ============================================================================
// packages/playwright/src/locator.cp — Playwright Locator & Selector Engine
// Supports role/text/label/placeholder/testId compilation, chaining,
// filtering, auto-waiting semantics, and CDP Runtime/Input dispatch.
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import {
    CdpEndpoint,
    CdpConnectionState,
    CdpFrameScanner,
    RuntimeDomain,
    RuntimeEvaluateParams,
    InputDomain,
    InputMouseEventParams,
    InputKeyEventParams,
} from "cap:cdp";
import { readFileSync, exists } from "cap:fs";
import { USKeyboardLayout } from "cap:web/keyboard";
import { PlaywrightError } from "./network";
import { Selectors } from "./selectors";
import { JSHandle, ElementHandle, ScreenshotOptions } from "./js_handle";
import { AriaSnapshot, AriaSnapshotOptions, AriaRefMapping, formatAriaSnapshotWithOptions, parseCdpAxNodesIntoSnapshot } from "./aria";
import {
    ActionabilityState,
    ActionabilityCheckKind,
    ActionabilityOptions,
    ActionabilityReport,
    ActionabilityEngine,
    ElementBox,
} from "./actionability";

type LocVec16 = @Vector(16, u8);

let g_last_strict_error_buf: [1024]u8 = undefined;
let g_last_strict_error_len: usize = 0;
let g_locator_to_string_buf: [2100]u8 = undefined;
let g_last_call_log_buf: [2048]u8 = undefined;
let g_last_call_log_len: usize = 0;

pub fn lastStrictViolation(): []const u8 {
    return g_last_strict_error_buf[0..g_last_strict_error_len];
}

pub fn lastCallLog(): []const u8 {
    return g_last_call_log_buf[0..g_last_call_log_len];
}

pub fn resetCallLog() {
    g_last_call_log_len = 0;
}

pub fn recordCallLogLine(line: []const u8) {
    if (line.len == 0) return;
    const sep: usize = if (g_last_call_log_len > 0) 1 else 0;
    if (g_last_call_log_len + sep + line.len > g_last_call_log_buf.len) return;
    if (sep > 0) {
        g_last_call_log_buf[g_last_call_log_len] = '\n';
        g_last_call_log_len += 1;
    }
    @memcpy(g_last_call_log_buf[g_last_call_log_len .. g_last_call_log_len + line.len], line);
    g_last_call_log_len += line.len;
}

fn unescapeJsonString(alloc: std.mem.Allocator, raw: []const u8): ([]u8)!PlaywrightError {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        if (raw[i] == '\\' && i + 1 < raw.len) {
            i += 1;
            const c = raw[i];
            if (c == 'n') {
                out.appendByte('\n') catch return PlaywrightError.OutOfMemory;
            } else if (c == 'r') {
                out.appendByte('\r') catch return PlaywrightError.OutOfMemory;
            } else if (c == 't') {
                out.appendByte('\t') catch return PlaywrightError.OutOfMemory;
            } else if (c == '"' || c == '\\' || c == '/') {
                out.appendByte(c) catch return PlaywrightError.OutOfMemory;
            } else if (c == 'b') {
                out.appendByte(0x08) catch return PlaywrightError.OutOfMemory;
            } else if (c == 'f') {
                out.appendByte(0x0c) catch return PlaywrightError.OutOfMemory;
            } else if (c == 'u' && i + 4 < raw.len) {
                const hex_slice = raw[i + 1 .. i + 5];
                const cp = std.fmt.parseInt(u21, hex_slice, 16) catch 0;
                if (cp < 0x80) {
                    out.appendByte(cp as u8) catch return PlaywrightError.OutOfMemory;
                } else {
                    let utf8_buf: [4]u8 = undefined;
                    const ulen = std.unicode.utf8Encode(cp, &utf8_buf) catch 0;
                    if (ulen > 0) {
                        out.appendSlice(utf8_buf[0..ulen]) catch return PlaywrightError.OutOfMemory;
                    }
                }
                i += 4;
            } else {
                out.appendByte(c) catch return PlaywrightError.OutOfMemory;
            }
        } else {
            out.appendByte(raw[i]) catch return PlaywrightError.OutOfMemory;
        }
    }
    return out.toOwnedSlice() catch return PlaywrightError.OutOfMemory;
}

const LocatorTimespec = extern struct {
    tv_sec: isize = 0,
    tv_nsec: isize = 0,
};

struct ModifierSpec {
    bit: i32 = 0,
    key: []const u8 = "",
    code: []const u8 = "",
}

fn sleepMs(ms: u32) {
    if (ms == 0) return;
    const ts = LocatorTimespec{
        tv_sec: (ms / 1000) as isize,
        tv_nsec: ((ms % 1000) as isize) * 1_000_000,
    };
    const ts_ptr: *const std.c.timespec = unsafe { @ptrCast(&ts) };
    * = std.c.nanosleep(ts_ptr, null);
}

fn monotonicNowMs(): u64 {
    let ts = LocatorTimespec{};
    const ts_ptr: *std.c.timespec = unsafe { @ptrCast(&ts) };
    if (std.c.clock_gettime(std.c.CLOCK.MONOTONIC, ts_ptr) != 0) return 0;
    const sec_u: u64 = if (ts.tv_sec > 0) (ts.tv_sec as u64) else 0;
    const nsec_u: u64 = if (ts.tv_nsec > 0) (ts.tv_nsec as u64) else 0;
    return sec_u * 1000 + (nsec_u / 1_000_000);
}

fn escapeJsSingleQuoted(src: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
    let pos: usize = 0;
    for (b of src) {
        switch (b) {
            '\\' => {
                if (pos + 2 > out_buf.len) return PlaywrightError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = '\\';
                pos += 2;
            },
            '\'' => {
                if (pos + 2 > out_buf.len) return PlaywrightError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = '\'';
                pos += 2;
            },
            '\n' => {
                if (pos + 2 > out_buf.len) return PlaywrightError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = 'n';
                pos += 2;
            },
            '\r' => {
                if (pos + 2 > out_buf.len) return PlaywrightError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = 'r';
                pos += 2;
            },
            '\t' => {
                if (pos + 2 > out_buf.len) return PlaywrightError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = 't';
                pos += 2;
            },
            0 => {
                if (pos + 2 > out_buf.len) return PlaywrightError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = '0';
                pos += 2;
            },
            else => {
                if (pos + 1 > out_buf.len) return PlaywrightError.BufferTooSmall;
                out_buf[pos] = b;
                pos += 1;
            },
        }
    }
    return out_buf[0..pos];
}

fn escapeJsonStr(src: []const u8, out_buf: []u8): []const u8 {
    let pos: usize = 0;
    for (b of src) {
        switch (b) {
            '\\' => {
                if (pos + 2 > out_buf.len) break;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = '\\';
                pos += 2;
            },
            '"' => {
                if (pos + 2 > out_buf.len) break;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = '"';
                pos += 2;
            },
            '\r' => {
                if (pos + 2 > out_buf.len) break;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = 'r';
                pos += 2;
            },
            '\n' => {
                if (pos + 2 > out_buf.len) break;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = 'n';
                pos += 2;
            },
            '\t' => {
                if (pos + 2 > out_buf.len) break;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = 't';
                pos += 2;
            },
            else => {
                if (pos + 1 > out_buf.len) break;
                out_buf[pos] = b;
                pos += 1;
            },
        }
    }
    return out_buf[0..pos];
}

fn parseModifierToken(tok: []const u8): ModifierSpec? {
    if (std.mem.eql(u8, tok, "Alt")) {
        return ModifierSpec{ bit: 1, key: "Alt", code: "AltLeft" };
    }
    if (std.mem.eql(u8, tok, "Control") || std.mem.eql(u8, tok, "Ctrl")) {
        return ModifierSpec{ bit: 2, key: "Control", code: "ControlLeft" };
    }
    if (std.mem.eql(u8, tok, "Meta") || std.mem.eql(u8, tok, "Command") || std.mem.eql(u8, tok, "ControlOrMeta")) {
        return ModifierSpec{ bit: 4, key: "Meta", code: "MetaLeft" };
    }
    if (std.mem.eql(u8, tok, "Shift")) {
        return ModifierSpec{ bit: 8, key: "Shift", code: "ShiftLeft" };
    }
    return null;
}

pub enum WaitForState {
    Visible,
    Hidden,
    Attached,
    Detached,
}

pub struct WaitForOptions {
    pub state: WaitForState = WaitForState.Visible,
    pub timeout_ms: u32 = 30000,
    pub strict: bool? = null,
}

pub struct AbortSignal {
    aborted_flag: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    reason_buf: [256]u8 = undefined,
    reason_len: usize = 0,

    pub static fn init(): AbortSignal {
        return AbortSignal{};
    }

    pub static fn aborted(msg: []const u8): AbortSignal {
        let s = AbortSignal{};
        s.abort(msg);
        return s;
    }

    pub fn abort(*_, msg: []const u8) {
        const n = if (msg.len <= _.reason_buf.len) msg.len else _.reason_buf.len;
        if (n > 0) @memcpy(_.reason_buf[0..n], msg[0..n]);
        _.reason_len = n;
        _.aborted_flag.store(true, .release);
    }

    pub fn isAborted(): bool {
        return _.aborted_flag.load(.acquire);
    }

    pub fn reason(): []const u8 {
        if (_.reason_len == 0) return "Aborted";
        return _.reason_buf[0.._.reason_len];
    }
}

pub struct WaitForFunctionOptions {
    pub timeout_ms: u32 = 30000,
    pub polling_ms: u32 = 25,
    pub strict: bool = true,
    pub signal: (*AbortSignal)? = null,
}

pub struct StrictOptions {
    pub strict: bool = false,
    pub timeout_ms: u32 = 30000,
}

pub struct ByRoleOptions {
    pub name: []const u8 = "",
    pub exact: bool = false,
    pub checked: bool? = null,
    pub disabled: bool? = null,
    pub pressed: bool? = null,
    pub selected: bool? = null,
    pub level: i32 = 0,
    pub include_hidden: bool = false,
    pub description: []const u8 = "",
}

pub struct LocatorOptions {
    pub has_text: []const u8 = "",
    pub has_not_text: []const u8 = "",
    pub has: Locator? = null,
    pub has_not: Locator? = null,
    pub visible: bool? = null,
}

pub struct DropOptions {
    pub files: []const []const u8 = &.{},
    pub data_type: []const u8 = "text/plain",
    pub data: []const u8 = "",
}

fn appendRaw(out_buf: []u8, pos: *usize, s: []const u8): void!PlaywrightError {
    if (pos.* + s.len > out_buf.len) return PlaywrightError.BufferTooSmall;
    @memcpy(out_buf[pos.* .. pos.* + s.len], s);
    pos.* += s.len;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\n' || s[start] == '\r')) : (start += 1) {}
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\n' || s[end - 1] == '\r')) : (end -= 1) {}
    return s[start..end];
}

fn unescapeQuoted(src: []const u8, quote: u8, out_buf: []u8): ([]const u8)!PlaywrightError {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        if (src[i] == '\\' && i + 1 < src.len) {
            const nxt = src[i + 1];
            if (nxt == quote || nxt == '\\') {
                if (pos + 1 > out_buf.len) return PlaywrightError.BufferTooSmall;
                out_buf[pos] = nxt;
                pos += 1;
                i += 1;
                continue;
            }
        }
        if (pos + 1 > out_buf.len) return PlaywrightError.BufferTooSmall;
        out_buf[pos] = src[i];
        pos += 1;
    }
    return out_buf[0..pos];
}

fn splitChainSegments(selector: []const u8, out_segs: *[16][]const u8): usize {
    let count: usize = 0;
    let seg_start: usize = 0;
    let in_single: bool = false;
    let in_double: bool = false;
    let escaped: bool = false;
    let paren_depth: usize = 0;
    let bracket_depth: usize = 0;
    let i: usize = 0;
    while (i < selector.len) : (i += 1) {
        const b = selector[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (b == '\\' && (in_single || in_double)) {
            escaped = true;
            continue;
        }
        if (in_single) {
            if (b == '\'') in_single = false;
            continue;
        }
        if (in_double) {
            if (b == '"') in_double = false;
            continue;
        }
        if (b == '\'' || b == '"') {
            let allow_quote = (paren_depth > 0 || bracket_depth > 0 || i == seg_start);
            if (!allow_quote && i > seg_start) {
                const prev = selector[i - 1];
                if (prev == '=') {
                    allow_quote = true;
                } else {
                    // Check if only whitespace between seg_start and i
                    let all_ws = true;
                    let wi = seg_start;
                    while (wi < i) : (wi += 1) {
                        if (selector[wi] != ' ' && selector[wi] != '\t') { all_ws = false; break; }
                    }
                    if (all_ws) allow_quote = true;
                }
            }
            if (allow_quote) {
                // Only treat as quoted string if a matching closing quote exists
                let has_close = false;
                let qi = i + 1;
                while (qi < selector.len) : (qi += 1) {
                    if (selector[qi] == '\\' && qi + 1 < selector.len) { qi += 1; continue; }
                    if (selector[qi] == b) { has_close = true; break; }
                }
                if (has_close) {
                    if (b == '\'') in_single = true else in_double = true;
                    continue;
                }
            }
        }
        if (b == '(') {
            paren_depth += 1;
            continue;
        }
        if (b == ')' && paren_depth > 0) {
            paren_depth -= 1;
            continue;
        }
        if (b == '[') {
            bracket_depth += 1;
            continue;
        }
        if (b == ']' && bracket_depth > 0) {
            bracket_depth -= 1;
            continue;
        }
        if (paren_depth == 0 && bracket_depth == 0 && b == '>' && i + 1 < selector.len && selector[i + 1] == '>') {
            const part = trimAscii(selector[seg_start..i]);
            if (part.len > 0 && count < 16) {
                out_segs.*[count] = part;
                count += 1;
            }
            i += 1;
            seg_start = i + 1;
        }
    }
    if (seg_start <= selector.len) {
        const tail = trimAscii(selector[seg_start..]);
        if (tail.len > 0 && count < 16) {
            out_segs.*[count] = tail;
            count += 1;
        }
    }
    return count;
}

fn findTopLevelSubstr(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0 || needle.len > haystack.len) return null;
    let in_single: bool = false;
    let in_double: bool = false;
    let escaped: bool = false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        const b = haystack[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (b == '\\' && (in_single || in_double)) {
            escaped = true;
            continue;
        }
        if (in_single) {
            if (b == '\'') in_single = false;
            continue;
        }
        if (in_double) {
            if (b == '"') in_double = false;
            continue;
        }
        if (b == '\'') {
            in_single = true;
            continue;
        }
        if (b == '"') {
            in_double = true;
            continue;
        }
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

fn findMatchingParen(s: []const u8, open_idx: usize): usize? {
    if (open_idx >= s.len || s[open_idx] != '(') return null;
    let depth: usize = 0;
    let in_single: bool = false;
    let in_double: bool = false;
    let escaped: bool = false;
    let i: usize = open_idx;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (b == '\\' && (in_single || in_double)) {
            escaped = true;
            continue;
        }
        if (in_single) {
            if (b == '\'') in_single = false;
            continue;
        }
        if (in_double) {
            if (b == '"') in_double = false;
            continue;
        }
        if (b == '\'') {
            in_single = true;
            continue;
        }
        if (b == '"') {
            in_double = true;
            continue;
        }
        if (b == '(') {
            depth += 1;
        } else if (b == ')') {
            if (depth == 0) return null;
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

fn findLastTopLevelComma(s: []const u8): usize? {
    let found: usize? = null;
    let paren_depth: usize = 0;
    let bracket_depth: usize = 0;
    let in_single: bool = false;
    let in_double: bool = false;
    let escaped: bool = false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (b == '\\' && (in_single || in_double)) {
            escaped = true;
            continue;
        }
        if (in_single) {
            if (b == '\'') in_single = false;
            continue;
        }
        if (in_double) {
            if (b == '"') in_double = false;
            continue;
        }
        if (b == '\'') {
            in_single = true;
            continue;
        }
        if (b == '"') {
            in_double = true;
            continue;
        }
        if (b == '(') {
            paren_depth += 1;
        } else if (b == ')' && paren_depth > 0) {
            paren_depth -= 1;
        } else if (b == '[') {
            bracket_depth += 1;
        } else if (b == ']' && bracket_depth > 0) {
            bracket_depth -= 1;
        } else if (b == ',' && paren_depth == 0 && bracket_depth == 0) {
            found = i;
        }
    }
    return found;
}

fn parseSignedInt(s: []const u8): i64? {
    const trimmed = trimAscii(s);
    if (trimmed.len == 0) return null;
    let idx: usize = 0;
    let neg: bool = false;
    if (trimmed[0] == '-') {
        neg = true;
        idx = 1;
    } else if (trimmed[0] == '+') {
        idx = 1;
    }
    if (idx >= trimmed.len) return null;
    let acc: i64 = 0;
    while (idx < trimmed.len) : (idx += 1) {
        const b = trimmed[idx];
        if (b < '0' || b > '9') return null;
        acc = acc * 10 + ((b - '0') as i64);
    }
    return if (neg) -acc else acc;
}

fn extractQuotedText(raw: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
    const trimmed = trimAscii(raw);
    if (trimmed.len >= 2 && ((trimmed[0] == '"' && trimmed[trimmed.len - 1] == '"') || (trimmed[0] == '\'' && trimmed[trimmed.len - 1] == '\''))) {
        return unescapeQuoted(trimmed[1 .. trimmed.len - 1], trimmed[0], out_buf);
    }
    if (trimmed.len > out_buf.len) return PlaywrightError.BufferTooSmall;
    @memcpy(out_buf[0..trimmed.len], trimmed);
    return out_buf[0..trimmed.len];
}

pub struct SelectorCompiler {
    pub static fn compileRole(role: []const u8, opts: ByRoleOptions, out_buf: []u8): ([]const u8)!PlaywrightError {
        let pos: usize = 0;
        const head = std.fmt.bufPrint(out_buf[pos..], "internal:role={s}", .{role}) catch return PlaywrightError.BufferTooSmall;
        pos += head.len;

        if (opts.name.len > 0) {
            const exact_str: []const u8 = if (opts.exact) "s" else "i";
            const part = std.fmt.bufPrint(out_buf[pos..], "[name=\"{s}\"{s}]", .{ opts.name, exact_str }) catch return PlaywrightError.BufferTooSmall;
            pos += part.len;
        }
        if (c := opts.checked) {
            const cs: []const u8 = if (c) "true" else "false";
            const part = std.fmt.bufPrint(out_buf[pos..], "[checked={s}]", .{cs}) catch return PlaywrightError.BufferTooSmall;
            pos += part.len;
        }
        if (d := opts.disabled) {
            const ds: []const u8 = if (d) "true" else "false";
            const part = std.fmt.bufPrint(out_buf[pos..], "[disabled={s}]", .{ds}) catch return PlaywrightError.BufferTooSmall;
            pos += part.len;
        }
        if (p := opts.pressed) {
            const ps: []const u8 = if (p) "true" else "false";
            const part = std.fmt.bufPrint(out_buf[pos..], "[pressed={s}]", .{ps}) catch return PlaywrightError.BufferTooSmall;
            pos += part.len;
        }
        if (s := opts.selected) {
            const ss: []const u8 = if (s) "true" else "false";
            const part = std.fmt.bufPrint(out_buf[pos..], "[selected={s}]", .{ss}) catch return PlaywrightError.BufferTooSmall;
            pos += part.len;
        }
        if (opts.level > 0) {
            const part = std.fmt.bufPrint(out_buf[pos..], "[level={d}]", .{opts.level}) catch return PlaywrightError.BufferTooSmall;
            pos += part.len;
        }
        if (opts.include_hidden) {
            const part = std.fmt.bufPrint(out_buf[pos..], "[include-hidden=true]", .{}) catch return PlaywrightError.BufferTooSmall;
            pos += part.len;
        }
        if (opts.description.len > 0) {
            const part = std.fmt.bufPrint(out_buf[pos..], "[description=\"{s}\"]", .{opts.description}) catch return PlaywrightError.BufferTooSmall;
            pos += part.len;
        }
        return out_buf[0..pos];
    }

    pub static fn compileText(text: []const u8, exact: bool, out_buf: []u8): ([]const u8)!PlaywrightError {
        const suffix: []const u8 = if (exact) "s" else "";
        return std.fmt.bufPrint(out_buf, "internal:text=\"{s}\"{s}", .{ text, suffix }) catch return PlaywrightError.BufferTooSmall;
    }

    pub static fn compileLabel(text: []const u8, exact: bool, out_buf: []u8): ([]const u8)!PlaywrightError {
        const suffix: []const u8 = if (exact) "s" else "";
        return std.fmt.bufPrint(out_buf, "internal:label=\"{s}\"{s}", .{ text, suffix }) catch return PlaywrightError.BufferTooSmall;
    }

    pub static fn compilePlaceholder(text: []const u8, exact: bool, out_buf: []u8): ([]const u8)!PlaywrightError {
        const op: []const u8 = if (exact) "=" else "*=";
        return std.fmt.bufPrint(out_buf, "internal:attr=[placeholder{s}\"{s}\"]", .{ op, text }) catch return PlaywrightError.BufferTooSmall;
    }

    pub static fn compileAltText(text: []const u8, exact: bool, out_buf: []u8): ([]const u8)!PlaywrightError {
        const op: []const u8 = if (exact) "=" else "*=";
        return std.fmt.bufPrint(out_buf, "internal:attr=[alt{s}\"{s}\"]", .{ op, text }) catch return PlaywrightError.BufferTooSmall;
    }

    pub static fn compileTitle(text: []const u8, exact: bool, out_buf: []u8): ([]const u8)!PlaywrightError {
        const op: []const u8 = if (exact) "=" else "*=";
        return std.fmt.bufPrint(out_buf, "internal:attr=[title{s}\"{s}\"]", .{ op, text }) catch return PlaywrightError.BufferTooSmall;
    }

    pub static fn compileTestId(test_id: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
        const attr = Selectors.testIdAttribute();
        return std.fmt.bufPrint(out_buf, "internal:testid=[{s}=\"{s}\"]", .{ attr, test_id }) catch return PlaywrightError.BufferTooSmall;
    }

    pub static fn chainSelector(base: []const u8, sub: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
        if (base.len == 0) {
            return std.fmt.bufPrint(out_buf, "{s}", .{sub}) catch return PlaywrightError.BufferTooSmall;
        }
        return std.fmt.bufPrint(out_buf, "{s} >> {s}", .{ base, sub }) catch return PlaywrightError.BufferTooSmall;
    }

    static fn parseEnginePrefix(seg: []const u8): usize? {
        const eq = std.mem.indexOfScalar(u8, seg, '=') orelse return null;
        if (eq == 0) return null;
        const prefix = trimAscii(seg[0..eq]);
        if (prefix.len == 0) return null;
        const first = prefix[0];
        if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_')) return null;
        for (c of prefix) {
            const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
            if (!ok) return null;
        }
        return eq;
    }

    static fn isKnownBuiltinEngine(prefix: []const u8): bool {
        return std.mem.eql(u8, prefix, "css")
            || std.mem.eql(u8, prefix, "xpath")
            || std.mem.eql(u8, prefix, "text")
            || std.mem.eql(u8, prefix, "id")
            || std.mem.eql(u8, prefix, "role")
            || std.mem.eql(u8, prefix, "aria-ref")
            || std.mem.eql(u8, prefix, "nth")
            || std.mem.eql(u8, prefix, "visible")
            || std.mem.eql(u8, prefix, "data-testid")
            || std.mem.eql(u8, prefix, "data-test-id")
            || std.mem.eql(u8, prefix, "data-test");
    }

    static fn stripCapturePrefix(seg: []const u8): ([]const u8)? {
        const trimmed = trimAscii(seg);
        if (trimmed.len > 2 && trimmed[0] == '*') {
            const rest = trimAscii(trimmed[1..]);
            if (SelectorCompiler.parseEnginePrefix(rest) != null) {
                return rest;
            }
        }
        return null;
    }

    static fn isAutoXPath(seg: []const u8): bool {
        if (std.mem.startsWith(u8, seg, "xpath=")) return true;
        if (std.mem.startsWith(u8, seg, "//")) return true;
        if (std.mem.eql(u8, seg, "..") || std.mem.startsWith(u8, seg, "../") || std.mem.startsWith(u8, seg, "./")) return true;
        if (seg.len >= 3 && seg[0] == '(') {
            let idx: usize = 0;
            while (idx < seg.len && (seg[idx] == '(' || seg[idx] == ' ' || seg[idx] == '\t')) : (idx += 1) {}
            if (idx < seg.len && seg[idx] == '/') return true;
        }
        return false;
    }

    static fn isAutoQuotedText(seg: []const u8): bool {
        return seg.len >= 2 && ((seg[0] == '"' && seg[seg.len - 1] == '"') || (seg[0] == '\'' && seg[seg.len - 1] == '\''));
    }

    static fn findTextPseudo(css: []const u8): usize? {
        const pseudos: [4][]const u8 = .{ ":has-text(", ":text-is(", ":text-matches(", ":text(" };
        let best: usize? = null;
        for (p of pseudos) {
            if (idx := std.mem.indexOf(u8, css, p)) {
                if (b := best) {
                    if (idx < b) best = idx;
                } else {
                    best = idx;
                }
            }
        }
        return best;
    }

    static fn emitCssQueryJs(css_raw: []const u8, root_expr: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        const css_trimmed = trimAscii(css_raw);
        if (css_trimmed.len == 0) return PlaywrightError.InvalidSelector;

        // Handle Playwright custom text pseudo-classes: :text(...), :text-is(...), :text-matches(...), :has-text(...)
        if (pidx := SelectorCompiler.findTextPseudo(css_trimmed)) {
            const after_colon = css_trimmed[pidx..];
            let pkind: u8 = 0; // 1=text, 2=text-is, 3=text-matches, 4=has-text
            let open_off: usize = 0;
            if (std.mem.startsWith(u8, after_colon, ":has-text(")) { pkind = 4; open_off = 10; }
            else if (std.mem.startsWith(u8, after_colon, ":text-is(")) { pkind = 2; open_off = 9; }
            else if (std.mem.startsWith(u8, after_colon, ":text-matches(")) { pkind = 3; open_off = 14; }
            else if (std.mem.startsWith(u8, after_colon, ":text(")) { pkind = 1; open_off = 6; }

            if (pkind != 0) {
                // Find matching ')' respecting quotes
                let depth: i32 = 1;
                let in_q: u8 = 0;
                let k: usize = open_off;
                while (k < after_colon.len && depth > 0) : (k += 1) {
                    const ch = after_colon[k];
                    if (in_q != 0) {
                        if (ch == '\\' && k + 1 < after_colon.len) { k += 1; continue; }
                        if (ch == in_q) in_q = 0;
                    } else {
                        if (ch == '"' || ch == '\'') in_q = ch;
                        else if (ch == '(') depth += 1;
                        else if (ch == ')') depth -= 1;
                    }
                }
                if (depth != 0) return PlaywrightError.InvalidSelector;
                const arg_raw = trimAscii(after_colon[open_off .. k - 1]);
                const base_raw = trimAscii(css_trimmed[0..pidx]);
                const base_css: []const u8 = if (base_raw.len > 0) base_raw else "*";
                let base_esc_buf: [1024]u8 = undefined;
                const base_esc = escapeJsSingleQuoted(base_css, &base_esc_buf)?;

                let tmp_arg_buf: [1024]u8 = undefined;
                let esc_arg_buf: [1024]u8 = undefined;

                appendRaw(out_buf, pos, "((r)=>{const norm=s=>(s||'').replace(/\\s+/g,' ').trim();const getT=e=>{if(e.tagName==='INPUT'){const tp=(e.type||'').toLowerCase();if(tp==='button'||tp==='submit'||tp==='reset')return norm(e.value);}let acc='';const w=n=>{if(n.nodeType===3){acc+=n.nodeValue||'';return;}if(n.nodeType===1&&n.tagName!=='SCRIPT'&&n.tagName!=='STYLE'&&n.tagName!=='TITLE'&&n.tagName!=='NOSCRIPT'&&n.tagName!=='HEAD'){for(let c=n.firstChild;c;c=c.nextSibling)w(c);}};w(e);return norm(acc);};const out=[];const add=e=>{if(e&&!out.includes(e))out.push(e);};const visit=root=>{if(!root||!root.querySelectorAll)return;for(const e of root.querySelectorAll('")?;
                appendRaw(out_buf, pos, base_esc)?;
                appendRaw(out_buf, pos, "'))add(e);for(const e of root.querySelectorAll('*')){if(e.shadowRoot)visit(e.shadowRoot);}if(root.shadowRoot)visit(root.shadowRoot);};visit(r);")?;

                if (pkind == 3) {
                    // :text-matches("pat", "flags") or :text-matches("pat")
                    let pat_raw = arg_raw;
                    let fl_raw: []const u8 = "";
                    // Split top-level comma outside quotes
                    let iq: u8 = 0;
                    let ci: usize = 0;
                    while (ci < arg_raw.len) : (ci += 1) {
                        const c = arg_raw[ci];
                        if (iq != 0) {
                            if (c == '\\' && ci + 1 < arg_raw.len) { ci += 1; continue; }
                            if (c == iq) iq = 0;
                        } else {
                            if (c == '"' || c == '\'') iq = c;
                            else if (c == ',') {
                                pat_raw = trimAscii(arg_raw[0..ci]);
                                fl_raw = trimAscii(arg_raw[ci + 1 ..]);
                                break;
                            }
                        }
                    }
                    const pat_val = extractQuotedText(pat_raw, &tmp_arg_buf)?;
                    let fl_tmp_buf: [64]u8 = undefined;
                    const fl_val = if (fl_raw.len > 0) (extractQuotedText(fl_raw, &fl_tmp_buf)?) else "";
                    const esc_pat = escapeJsSingleQuoted(pat_val, &esc_arg_buf)?;
                    let esc_fl_buf: [64]u8 = undefined;
                    const esc_fl = escapeJsSingleQuoted(fl_val, &esc_fl_buf)?;
                    appendRaw(out_buf, pos, "const rx=new RegExp('")?;
                    appendRaw(out_buf, pos, esc_pat)?;
                    appendRaw(out_buf, pos, "','")?;
                    appendRaw(out_buf, pos, esc_fl)?;
                    appendRaw(out_buf, pos, "');const m=e=>{if(!e||e.nodeType!==1)return false;const t=e.tagName;if(t==='SCRIPT'||t==='STYLE'||t==='TITLE'||t==='NOSCRIPT'||t==='HEAD')return false;return rx.test(getT(e));};const __m=out.filter(e=>m(e)&&!Array.from(e.children).some(m));")?;
                } else {
                    const needle_val = extractQuotedText(arg_raw, &tmp_arg_buf)?;
                    const esc_needle = escapeJsSingleQuoted(needle_val, &esc_arg_buf)?;
                    appendRaw(out_buf, pos, "const q=norm('")?;
                    appendRaw(out_buf, pos, esc_needle)?;
                    if (pkind == 2) {
                        appendRaw(out_buf, pos, "');const m=e=>{if(!e||e.nodeType!==1)return false;const t=e.tagName;if(t==='SCRIPT'||t==='STYLE'||t==='TITLE'||t==='NOSCRIPT'||t==='HEAD')return false;if(t==='INPUT'){const tp=(e.type||'').toLowerCase();if(tp==='button'||tp==='submit'||tp==='reset')return norm(e.value)===q;return false;}let seg='';let segs=[];for(let c=e.firstChild;c;c=c.nextSibling){if(c.nodeType===3){seg+=(c.nodeValue||'');}else if(c.nodeType===1){if(seg.length){segs.push(seg);seg='';}}}if(seg.length)segs.push(seg);if(segs.length===0)return q==='';return segs.some(p=>norm(p)===q);};const __m=out.filter(e=>m(e));")?;
                    } else if (pkind == 4) {
                        appendRaw(out_buf, pos, "');const m=e=>{if(!e||e.nodeType!==1)return false;const t=e.tagName;if(t==='SCRIPT'||t==='STYLE'||t==='TITLE'||t==='NOSCRIPT'||t==='HEAD')return false;const v=getT(e);return v.toLowerCase().includes(q.toLowerCase());};const __m=out.filter(e=>m(e));")?;
                    } else {
                        appendRaw(out_buf, pos, "');const m=e=>{if(!e||e.nodeType!==1)return false;const t=e.tagName;if(t==='SCRIPT'||t==='STYLE'||t==='TITLE'||t==='NOSCRIPT'||t==='HEAD')return false;const v=getT(e);return v.toLowerCase().includes(q.toLowerCase());};const __m=out.filter(e=>m(e)&&!Array.from(e.children).some(m));")?;
                    }
                }
                const tail_after = after_colon[k..];
                const tail_trimmed = trimAscii(tail_after);
                if (tail_trimmed.len == 0) {
                    appendRaw(out_buf, pos, "return __m;})(")?;
                } else {
                    appendRaw(out_buf, pos, "const __res=[];for(const __x of __m){for(const __y of (")?;
                    SelectorCompiler.emitCssQueryJs(tail_trimmed, "__x", out_buf, pos)?;
                    appendRaw(out_buf, pos, ")){if(!__res.includes(__y))__res.push(__y);}}return __res;})(")?;
                }
                appendRaw(out_buf, pos, root_expr)?;
                appendRaw(out_buf, pos, ")")?;
                return;
            }
        }

        const has_leading_comb = css_trimmed[0] == '>' || css_trimmed[0] == '+' || css_trimmed[0] == '~';
        const has_scope = has_leading_comb || std.mem.indexOf(u8, css_trimmed, ":scope") != null;
        let prefixed_buf: [1024]u8 = undefined;
        let esc_buf: [2048]u8 = undefined;
        const effective_css: []const u8 = if (has_leading_comb)
            (std.fmt.bufPrint(&prefixed_buf, ":scope {s}", .{css_trimmed}) catch return PlaywrightError.BufferTooSmall)
        else
            css_trimmed;
        const esc = escapeJsSingleQuoted(effective_css, &esc_buf)?;
        // Check if selector has top-level combinators, commas, or :scope (needs Shadow-DOM-piercing / :scope-aware matcher)
        let has_comb_or_comma = has_scope;
        if (!has_comb_or_comma) {
            let dp: i32 = 0;
            let db: i32 = 0;
            let qch: u8 = 0;
            let ci: usize = 0;
            while (ci < css_trimmed.len) : (ci += 1) {
                const c = css_trimmed[ci];
                if (qch != 0) {
                    if (c == '\\' && ci + 1 < css_trimmed.len) { ci += 1; continue; }
                    if (c == qch) qch = 0;
                    continue;
                }
                if (c == '"' || c == '\'') { qch = c; continue; }
                if (c == '(') { dp += 1; } else if (c == ')') { dp -= 1; }
                else if (c == '[') { db += 1; } else if (c == ']') { db -= 1; }
                else if (dp == 0 && db == 0 && (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '>' || c == '+' || c == '~' || c == ',')) {
                    has_comb_or_comma = true;
                    break;
                }
            }
        }
        if (has_comb_or_comma) {
            appendRaw(out_buf, pos, "((r,sel)=>{const sp=s=>{const ps=[];let c='',dp=0,db=0,q='';for(let i=0;i<s.length;i++){const ch=s[i];if(q){c+=ch;if(ch==='\\\\'&&i+1<s.length)c+=s[++i];else if(ch===q)q='';continue;}if(ch==='\"'||ch===\"'\"){q=ch;c+=ch;continue;}if(ch==='(')dp++;else if(ch===')')dp--;else if(ch==='[')db++;else if(ch===']')db--;if(dp===0&&db===0&&ch===','){if(c.trim())ps.push(c.trim());c='';continue;}c+=ch;}if(c.trim())ps.push(c.trim());return ps;};const tk=s=>{const ts=[];let c='',dp=0,db=0,q='',pc='';for(let i=0;i<s.length;i++){const ch=s[i];if(q){c+=ch;if(ch==='\\\\'&&i+1<s.length)c+=s[++i];else if(ch===q)q='';continue;}if(ch==='\"'||ch===\"'\"){q=ch;c+=ch;continue;}if(ch==='(')dp++;else if(ch===')')dp--;else if(ch==='[')db++;else if(ch===']')db--;if(dp===0&&db===0){if(ch==='>'||ch==='+'||ch==='~'){if(c){ts.push(c);c='';}pc=ch;continue;}if(ch===' '||ch==='\\t'||ch==='\\n'||ch==='\\r'){if(c){ts.push(c);c='';}if(!pc&&ts.length)pc=' ';continue;}}if(pc&&ts.length){ts.push(pc);pc='';}c+=ch;}if(c)ts.push(c);return ts;};const topSc=tok=>{let dp=0,db=0,q='';for(let i=0;i<tok.length;i++){const ch=tok[i];if(q){if(ch==='\\\\')i++;else if(ch===q)q='';continue;}if(ch==='\"'||ch===\"'\"){q=ch;continue;}if(ch==='(')dp++;else if(ch===')')dp--;else if(ch==='[')db++;else if(ch===']')db--;if(dp===0&&db===0&&tok.startsWith(':scope',i)){const nx=tok[i+6]||'';if(!/[a-zA-Z0-9_-]/.test(nx))return true;}}return false;};const stripTopSc=tok=>{let out='',dp=0,db=0,q='';for(let i=0;i<tok.length;i++){const ch=tok[i];if(q){out+=ch;if(ch==='\\\\'&&i+1<tok.length)out+=tok[++i];else if(ch===q)q='';continue;}if(ch==='\"'||ch===\"'\"){q=ch;out+=ch;continue;}if(ch==='(')dp++;else if(ch===')')dp--;else if(ch==='[')db++;else if(ch===']')db--;if(dp===0&&db===0&&tok.startsWith(':scope',i)){const nx=tok[i+6]||'';if(!/[a-zA-Z0-9_-]/.test(nx)){i+=5;continue;}}out+=ch;}return out;};const parts=sp(sel).map(tk).filter(t=>t.length>0);const anySc=parts.some(ts=>ts.some(topSc));const scopeEl=(r&&r.nodeType===9)?r.documentElement:r;const par=n=>n?(n.parentElement||(n.parentNode&&n.parentNode.host)||null):null;const isDesc=(anc,el)=>{let p=par(el);while(p){if(p===anc)return true;p=par(p);}return false;};const mTok=(e,tok)=>{if(!e||e.nodeType!==1)return false;if(topSc(tok)){if(e!==scopeEl)return false;const rest=stripTopSc(tok);return rest.length===0?true:e.matches(rest);}return e.matches(tok);};const m=(e,ts,idx,stop)=>{if(!mTok(e,ts[idx]))return false;if(idx===0)return true;const cb=ts[idx-1];if(cb==='>'){const p=par(e);return Boolean(p&&p!==stop&&m(p,ts,idx-2,stop));}if(cb===' '){let p=par(e);while(p&&p!==stop){if(m(p,ts,idx-2,stop))return true;p=par(p);}return false;}if(cb==='+'){const p=e.previousElementSibling;return Boolean(p&&m(p,ts,idx-2,stop));}if(cb==='~'){let p=e.previousElementSibling;while(p){if(m(p,ts,idx-2,stop))return true;p=p.previousElementSibling;}return false;}return false;};const walkRoot=(anySc&&r&&r.nodeType===1)?(par(r)||(r.getRootNode&&r.getRootNode())||r):r;const all=[];const walk=n=>{if(!n)return;if(n.nodeType===1){if(anySc||n!==r)all.push(n);if(n.shadowRoot){for(const c of n.shadowRoot.children)walk(c);}}if(n.children){for(const c of n.children)walk(c);}};walk(walkRoot);const defStop=(r&&r.nodeType===1)?par(r):null;return all.filter(e=>parts.some(ts=>{const hasSc=ts.some(topSc);if(!hasSc&&r&&r.nodeType===1&&(e===r||!isDesc(r,e)))return false;return m(e,ts,ts.length-1,hasSc?null:defStop);}));})(")?;
        } else {
            appendRaw(out_buf, pos, "((r,sel)=>{const out=[];const add=e=>{if(e&&!out.includes(e))out.push(e);};const visit=root=>{if(!root||!root.querySelectorAll)return;for(const e of root.querySelectorAll(sel))add(e);for(const e of root.querySelectorAll('*')){if(e.shadowRoot)visit(e.shadowRoot);}if(root.shadowRoot)visit(root.shadowRoot);};visit(r);return out;})(")?;
        }
        appendRaw(out_buf, pos, root_expr)?;
        appendRaw(out_buf, pos, ",'")?;
        appendRaw(out_buf, pos, esc)?;
        appendRaw(out_buf, pos, "')")?;
    }

    static fn emitTextRegexQueryJs(pat: []const u8, flags: []const u8, root_expr: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        let esc_pat_buf: [1024]u8 = undefined;
        let esc_fl_buf: [64]u8 = undefined;
        const esc_pat = escapeJsSingleQuoted(pat, &esc_pat_buf)?;
        const esc_fl = escapeJsSingleQuoted(flags, &esc_fl_buf)?;
        appendRaw(out_buf, pos, "((r)=>{const norm=s=>(s||'').replace(/\\s+/g,' ').trim();const getT=e=>{if(e.tagName==='INPUT'){const tp=(e.type||'').toLowerCase();if(tp==='button'||tp==='submit'||tp==='reset')return norm(e.value);}let acc='';const w=n=>{if(n.nodeType===3){acc+=n.nodeValue||'';return;}if(n.nodeType===1&&n.tagName!=='SCRIPT'&&n.tagName!=='STYLE'&&n.tagName!=='TITLE'&&n.tagName!=='NOSCRIPT'&&n.tagName!=='HEAD'){for(let c=n.firstChild;c;c=c.nextSibling)w(c);}};w(e);return norm(acc);};const rx=new RegExp('")?;
        appendRaw(out_buf, pos, esc_pat)?;
        appendRaw(out_buf, pos, "','")?;
        appendRaw(out_buf, pos, esc_fl)?;
        appendRaw(out_buf, pos, "');const m=e=>{if(!e||e.nodeType!==1)return false;const t=e.tagName;if(t==='SCRIPT'||t==='STYLE'||t==='TITLE'||t==='NOSCRIPT'||t==='HEAD')return false;return rx.test(getT(e));};const all=[];const collect=root=>{if(!root)return;if(root.nodeType===1)all.push(root);if(root.querySelectorAll){for(const e of root.querySelectorAll('*')){all.push(e);if(e.shadowRoot)collect(e.shadowRoot);}}if(root.shadowRoot)collect(root.shadowRoot);};collect(r);return all.filter(e=>m(e)&&!Array.from(e.children).some(m));})(")?;
        appendRaw(out_buf, pos, root_expr)?;
        appendRaw(out_buf, pos, ")")?;
    }

    static fn emitTextQueryJs(needle: []const u8, exact: bool, root_expr: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        let esc_buf: [1024]u8 = undefined;
        const esc = escapeJsSingleQuoted(needle, &esc_buf)?;
        if (exact) {
            appendRaw(out_buf, pos, "((r)=>{const norm=s=>(s||'').replace(/\\s+/g,' ').trim();const q=norm('")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "');const m=e=>{if(!e||e.nodeType!==1)return false;const t=e.tagName;if(t==='SCRIPT'||t==='STYLE'||t==='TITLE'||t==='NOSCRIPT'||t==='HEAD')return false;if(t==='INPUT'){const tp=(e.type||'').toLowerCase();if(tp==='button'||tp==='submit'||tp==='reset')return norm(e.value)===q;return false;}let seg='';let segs=[];for(let c=e.firstChild;c;c=c.nextSibling){if(c.nodeType===3){seg+=(c.nodeValue||'');}else if(c.nodeType===1){if(seg.length){segs.push(seg);seg='';}}}if(seg.length)segs.push(seg);if(segs.length===0)return q==='';return segs.some(p=>norm(p)===q);};const all=[];const collect=root=>{if(!root)return;if(root.nodeType===1)all.push(root);if(root.querySelectorAll){for(const e of root.querySelectorAll('*')){all.push(e);if(e.shadowRoot)collect(e.shadowRoot);}}if(root.shadowRoot)collect(root.shadowRoot);};collect(r);return all.filter(e=>m(e));})(")?;
        } else {
            appendRaw(out_buf, pos, "((r)=>{const norm=s=>(s||'').replace(/\\s+/g,' ').trim();const getT=e=>{if(e.tagName==='INPUT'){const tp=(e.type||'').toLowerCase();if(tp==='button'||tp==='submit'||tp==='reset')return norm(e.value);}let acc='';const w=n=>{if(n.nodeType===3){acc+=n.nodeValue||'';return;}if(n.nodeType===1&&n.tagName!=='SCRIPT'&&n.tagName!=='STYLE'&&n.tagName!=='TITLE'&&n.tagName!=='NOSCRIPT'&&n.tagName!=='HEAD'){for(let c=n.firstChild;c;c=c.nextSibling)w(c);}};w(e);return norm(acc);};const q=norm('")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "');const m=e=>{if(!e||e.nodeType!==1)return false;const t=e.tagName;if(t==='SCRIPT'||t==='STYLE'||t==='TITLE'||t==='NOSCRIPT'||t==='HEAD')return false;const v=getT(e);return v.toLowerCase().includes(q.toLowerCase());};const all=[];const collect=root=>{if(!root)return;if(root.nodeType===1)all.push(root);if(root.querySelectorAll){for(const e of root.querySelectorAll('*')){all.push(e);if(e.shadowRoot)collect(e.shadowRoot);}}if(root.shadowRoot)collect(root.shadowRoot);};collect(r);return all.filter(e=>m(e)&&!Array.from(e.children).some(m));})(")?;
        }
        appendRaw(out_buf, pos, root_expr)?;
        appendRaw(out_buf, pos, ")")?;
    }

    static fn emitInternalTextQueryJs(needle: []const u8, exact: bool, root_expr: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        let esc_buf: [1024]u8 = undefined;
        const esc = escapeJsSingleQuoted(needle, &esc_buf)?;
        appendRaw(out_buf, pos, "((r)=>{const norm=s=>(s||'').replace(/\\s+/g,' ').trim();const getT=e=>{if(e.tagName==='INPUT'){const tp=(e.type||'').toLowerCase();if(tp==='button'||tp==='submit'||tp==='reset')return norm(e.value);}let acc='';const w=n=>{if(n.nodeType===3){acc+=n.nodeValue||'';return;}if(n.nodeType===1&&n.tagName!=='SCRIPT'&&n.tagName!=='STYLE'&&n.tagName!=='TITLE'&&n.tagName!=='NOSCRIPT'&&n.tagName!=='HEAD'){for(let c=n.firstChild;c;c=c.nextSibling)w(c);}};w(e);return norm(acc);};const q=norm('")?;
        appendRaw(out_buf, pos, esc)?;
        appendRaw(out_buf, pos, "');const m=e=>{if(!e||e.nodeType!==1)return false;const t=e.tagName;if(t==='SCRIPT'||t==='STYLE'||t==='TITLE'||t==='NOSCRIPT'||t==='HEAD')return false;const v=getT(e);return ")?;
        if (exact) {
            appendRaw(out_buf, pos, "v===q;")?;
        } else {
            appendRaw(out_buf, pos, "v.toLowerCase().includes(q.toLowerCase());")?;
        }
        appendRaw(out_buf, pos, "};const all=[];const collect=root=>{if(!root)return;if(root.nodeType===1)all.push(root);if(root.querySelectorAll){for(const e of root.querySelectorAll('*')){all.push(e);if(e.shadowRoot)collect(e.shadowRoot);}}if(root.shadowRoot)collect(root.shadowRoot);};collect(r);return all.filter(e=>m(e)&&!Array.from(e.children).some(m));})(")?;
        appendRaw(out_buf, pos, root_expr)?;
        appendRaw(out_buf, pos, ")")?;
    }

    static fn emitSegmentMatchesJs(seg_raw: []const u8, root_expr: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        let seg = trimAscii(seg_raw);
        if (seg.len == 0) {
            return PlaywrightError.InvalidSelector;
        }
        if (stripped := SelectorCompiler.stripCapturePrefix(seg)) {
            seg = stripped;
        }

        let tmp_buf: [1024]u8 = undefined;
        let esc_buf: [1024]u8 = undefined;

        // 0. Custom registered selector engine or unknown engine rejection (<name>=<body>)
        if (!std.mem.startsWith(u8, seg, "internal:")) {
            if (eq := SelectorCompiler.parseEnginePrefix(seg)) {
                const eng_name = trimAscii(seg[0..eq]);
                const eng_body = trimAscii(seg[eq + 1 ..]);
                if (Selectors.hasEngine(eng_name)) {
                    if (script := Selectors.findScript(eng_name)) {
                        const esc_body = escapeJsSingleQuoted(eng_body, &esc_buf)?;
                        appendRaw(out_buf, pos, "((r,q)=>{const f=(")?;
                        appendRaw(out_buf, pos, script)?;
                        appendRaw(out_buf, pos, ");const e=typeof f==='function'?f():f;if(e&&e.queryAll)return Array.from(e.queryAll(r,q)||[]);if(e&&e.query){const x=e.query(r,q);return x?[x]:[];}return [];})(")?;
                        appendRaw(out_buf, pos, root_expr)?;
                        appendRaw(out_buf, pos, ",'")?;
                        appendRaw(out_buf, pos, esc_body)?;
                        appendRaw(out_buf, pos, "')")?;
                        return;
                    }
                } else if (!SelectorCompiler.isKnownBuiltinEngine(eng_name)) {
                    return PlaywrightError.InvalidSelector;
                }
            }
        }

        // 1. :nth-match(<inner>, <1-based-index>)
        if (std.mem.startsWith(u8, seg, ":nth-match(") && seg[seg.len - 1] == ')') {
            const inside = seg[11 .. seg.len - 1];
            if (comma_idx := findLastTopLevelComma(inside)) {
                const inner_sel = trimAscii(inside[0..comma_idx]);
                const idx_str = trimAscii(inside[comma_idx + 1 ..]);
                if (n_val := parseSignedInt(idx_str)) {
                    if (n_val <= 0) {
                        appendRaw(out_buf, pos, "[]")?;
                        return;
                    }
                    const zero_idx = n_val - 1;
                    let idx_buf: [32]u8 = undefined;
                    const idx_s = std.fmt.bufPrint(&idx_buf, "{d}", .{zero_idx}) catch return PlaywrightError.BufferTooSmall;
                    appendRaw(out_buf, pos, "((a)=>a[")?;
                    appendRaw(out_buf, pos, idx_s)?;
                    appendRaw(out_buf, pos, "]?[a[")?;
                    appendRaw(out_buf, pos, idx_s)?;
                    appendRaw(out_buf, pos, "]]:[])(")?;
                    SelectorCompiler.emitSegmentMatchesJs(inner_sel, root_expr, out_buf, pos)?;
                    appendRaw(out_buf, pos, ")")?;
                    return;
                }
            }
        }

        const eng_eq = SelectorCompiler.parseEnginePrefix(seg);
        const eng_name: []const u8 = if (eq := eng_eq) trimAscii(seg[0..eq]) else "";
        const eng_body_raw: []const u8 = if (eq := eng_eq) seg[eq + 1 ..] else "";
        const eng_body: []const u8 = trimAscii(eng_body_raw);

        // 2. css=<selector> (handles arbitrary spaces around '=')
        if (std.mem.eql(u8, eng_name, "css")) {
            SelectorCompiler.emitCssQueryJs(eng_body, root_expr, out_buf, pos)?;
            return;
        }

        // 2b. id=<value>
        if (std.mem.eql(u8, eng_name, "id")) {
            const needle = extractQuotedText(eng_body, &tmp_buf)?;
            const esc = escapeJsSingleQuoted(needle, &esc_buf)?;
            appendRaw(out_buf, pos, "((r,v)=>{const out=[];const add=e=>{if(e&&!out.includes(e))out.push(e);};const visit=root=>{if(!root||!root.querySelectorAll)return;for(const e of root.querySelectorAll('[id]')){if(e.id===v)add(e);if(e.shadowRoot)visit(e.shadowRoot);}if(root.shadowRoot)visit(root.shadowRoot);};visit(r);return out;})(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ",'")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "')")?;
            return;
        }

        // 2c. data-testid=<val> / data-test-id=<val> / data-test=<val>
        if (std.mem.eql(u8, eng_name, "data-testid") || std.mem.eql(u8, eng_name, "data-test-id") || std.mem.eql(u8, eng_name, "data-test")) {
            const needle = extractQuotedText(eng_body, &tmp_buf)?;
            let attr_esc_buf: [64]u8 = undefined;
            const esc_attr = escapeJsSingleQuoted(eng_name, &attr_esc_buf)?;
            const esc_val = escapeJsSingleQuoted(needle, &esc_buf)?;
            appendRaw(out_buf, pos, "((r,a,v)=>{const out=[];const add=e=>{if(e&&!out.includes(e))out.push(e);};const visit=root=>{if(!root||!root.querySelectorAll)return;for(const e of root.querySelectorAll('['+a+']')){if(e.getAttribute(a)===v)add(e);}for(const e of root.querySelectorAll('*')){if(e.shadowRoot)visit(e.shadowRoot);}if(root.shadowRoot)visit(root.shadowRoot);};visit(r);return out;})(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ",'")?;
            appendRaw(out_buf, pos, esc_attr)?;
            appendRaw(out_buf, pos, "','")?;
            appendRaw(out_buf, pos, esc_val)?;
            appendRaw(out_buf, pos, "')")?;
            return;
        }

        // 3. text=<txt>, text=/pat/flags, or auto-detected quoted text ("..." / '...')
        if (std.mem.eql(u8, eng_name, "text") || SelectorCompiler.isAutoQuotedText(seg)) {
            const raw_txt = if (std.mem.eql(u8, eng_name, "text")) eng_body_raw else seg;
            if (raw_txt.len == 0) {
                appendRaw(out_buf, pos, "[]")?;
                return;
            }
            if (raw_txt.len >= 2 && raw_txt[0] == '/') {
                if (last_sl := std.mem.lastIndexOfScalar(u8, raw_txt, '/')) {
                    if (last_sl > 0) {
                        const fl = raw_txt[last_sl + 1 ..];
                        let fl_ok = true;
                        for (fc of fl) {
                            if (fc != 'i' && fc != 'g' && fc != 'm' && fc != 's' && fc != 'u' && fc != 'y' && fc != 'd' && fc != 'v') {
                                fl_ok = false;
                                break;
                            }
                        }
                        if (fl_ok) {
                            SelectorCompiler.emitTextRegexQueryJs(raw_txt[1..last_sl], fl, root_expr, out_buf, pos)?;
                            return;
                        }
                    }
                }
            }
            const is_quoted = SelectorCompiler.isAutoQuotedText(raw_txt);
            const needle: []const u8 = if (is_quoted) (extractQuotedText(raw_txt, &tmp_buf)?) else trimAscii(raw_txt);
            SelectorCompiler.emitTextQueryJs(needle, is_quoted, root_expr, out_buf, pos)?;
            return;
        }

        // 4. xpath=<expr>, //..., .., ../..., ./..., or (//...)
        if (std.mem.eql(u8, eng_name, "xpath") || SelectorCompiler.isAutoXPath(seg)) {
            const xp = if (std.mem.eql(u8, eng_name, "xpath")) eng_body else seg;
            if (xp.len == 0) return PlaywrightError.InvalidSelector;
            const esc = escapeJsSingleQuoted(xp, &esc_buf)?;
            appendRaw(out_buf, pos, "((r)=>{let xp='")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "';if(r&&r.nodeType===1&&xp.startsWith('/'))xp='.'+xp;const d=(r&&r.ownerDocument)||r||document;const s=d.evaluate(xp,r,null,XPathResult.ORDERED_NODE_SNAPSHOT_TYPE,null),a=[];for(let i=0;i<s.snapshotLength;i++){const it=s.snapshotItem(i);if(it&&it.nodeType===1)a.push(it);}return a;})(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ")")?;
            return;
        }

        // 4c. aria-ref=eN (AI snapshot element reference)
        if (std.mem.eql(u8, eng_name, "aria-ref")) {
            let ref_esc_buf: [256]u8 = undefined;
            const esc = escapeJsSingleQuoted(eng_body, &ref_esc_buf)?;
            const written = std.fmt.bufPrint(
                out_buf[pos.*..],
                "(() => {{ const r = window.__pwAriaRefs && window.__pwAriaRefs['{s}']; return (r && r.isConnected) ? [r] : []; }})()",
                .{esc},
            ) catch return PlaywrightError.BufferTooSmall;
            pos.* += written.len;
            return;
        }

        // 5. internal:testid=[<attr>="..."] (supports custom Selectors.testIdAttribute() and open Shadow DOM)
        if (std.mem.startsWith(u8, seg, "internal:testid=[") && seg[seg.len - 1] == ']') {
            const inner = seg[17 .. seg.len - 1];
            if (eq_pos := std.mem.indexOfScalar(u8, inner, '=')) {
                const attr_name = trimAscii(inner[0..eq_pos]);
                const val_raw = trimAscii(inner[eq_pos + 1 ..]);
                const needle = extractQuotedText(val_raw, &tmp_buf)?;
                let attr_esc_buf: [128]u8 = undefined;
                const esc_attr = escapeJsSingleQuoted(attr_name, &attr_esc_buf)?;
                const esc_val = escapeJsSingleQuoted(needle, &esc_buf)?;
                appendRaw(out_buf, pos, "((r,a,v)=>{const out=[];const add=e=>{if(e&&!out.includes(e))out.push(e);};const visit=root=>{if(!root||!root.querySelectorAll)return;for(const e of root.querySelectorAll('['+a+']')){if(e.getAttribute(a)===v)add(e);}for(const e of root.querySelectorAll('*')){if(e.shadowRoot)visit(e.shadowRoot);}if(root.shadowRoot)visit(root.shadowRoot);};visit(r);return out;})(")?;
                appendRaw(out_buf, pos, root_expr)?;
                appendRaw(out_buf, pos, ",'")?;
                appendRaw(out_buf, pos, esc_attr)?;
                appendRaw(out_buf, pos, "','")?;
                appendRaw(out_buf, pos, esc_val)?;
                appendRaw(out_buf, pos, "')")?;
                return;
            }
        }

        // 5b. internal:text="..."[s]
        if (std.mem.startsWith(u8, seg, "internal:text=")) {
            let rest = trimAscii(seg[14..]);
            let exact = false;
            if (rest.len > 0 && rest[rest.len - 1] == 's') {
                exact = true;
                rest = rest[0 .. rest.len - 1];
            }
            const needle = extractQuotedText(rest, &tmp_buf)?;
            SelectorCompiler.emitInternalTextQueryJs(needle, exact, root_expr, out_buf, pos)?;
            return;
        }

        // 5c. internal:label="..."[s] (resolves <label for=...>, wrapped <label><input>, [aria-label], and [aria-labelledby])
        if (std.mem.startsWith(u8, seg, "internal:label=")) {
            let rest = trimAscii(seg[15..]);
            let exact = false;
            if (rest.len > 0 && rest[rest.len - 1] == 's') {
                exact = true;
                rest = rest[0 .. rest.len - 1];
            }
            const needle = extractQuotedText(rest, &tmp_buf)?;
            const esc = escapeJsSingleQuoted(needle, &esc_buf)?;
            appendRaw(out_buf, pos, "((r)=>{const norm=s=>(s||'').replace(/\\s+/g,' ').trim();const q=norm('")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "');const m=s=>")?;
            if (exact) {
                appendRaw(out_buf, pos, "norm(s)===q")?;
            } else {
                appendRaw(out_buf, pos, "norm(s).toLowerCase().includes(q.toLowerCase())")?;
            }
            appendRaw(out_buf, pos, ";const out=[];const add=e=>{if(e&&!out.includes(e))out.push(e);};const doc=r.ownerDocument||r;for(const lb of r.querySelectorAll('label')){if(m(lb.textContent)){const fid=lb.getAttribute('for');if(fid){add(doc.getElementById(fid));}else{add(lb.querySelector('input,textarea,select,button'));}}}for(const el of r.querySelectorAll('[aria-label]')){if(m(el.getAttribute('aria-label')))add(el);}for(const el of r.querySelectorAll('[aria-labelledby]')){const ids=(el.getAttribute('aria-labelledby')||'').trim().split(/\\s+/);const txt=ids.map(id=>{const ref=doc.getElementById(id);return ref?(ref.textContent||''):'';}).join(' ');if(m(txt))add(el);}return out;})(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ")")?;
            return;
        }

        // 5d. internal:attr=[<attr>=|*="..."] (placeholder, alt, title, etc.)
        if (std.mem.startsWith(u8, seg, "internal:attr=[") && seg[seg.len - 1] == ']') {
            const inner = seg[15 .. seg.len - 1];
            let attr_name: []const u8 = "";
            let attr_val_raw: []const u8 = "";
            let exact = true;
            if (sub_pos := std.mem.indexOf(u8, inner, "*=")) {
                attr_name = trimAscii(inner[0..sub_pos]);
                attr_val_raw = trimAscii(inner[sub_pos + 2 ..]);
                exact = false;
            } else if (eq_pos := std.mem.indexOfScalar(u8, inner, '=')) {
                attr_name = trimAscii(inner[0..eq_pos]);
                attr_val_raw = trimAscii(inner[eq_pos + 1 ..]);
                exact = true;
            }
            if (attr_name.len > 0) {
                const needle = extractQuotedText(attr_val_raw, &tmp_buf)?;
                let attr_esc_buf: [128]u8 = undefined;
                const esc_attr = escapeJsSingleQuoted(attr_name, &attr_esc_buf)?;
                const esc_val = escapeJsSingleQuoted(needle, &esc_buf)?;
                appendRaw(out_buf, pos, "Array.from(")?;
                appendRaw(out_buf, pos, root_expr)?;
                appendRaw(out_buf, pos, ".querySelectorAll('[")?;
                appendRaw(out_buf, pos, esc_attr)?;
                appendRaw(out_buf, pos, "]')).filter(e=>{const v=e.getAttribute('")?;
                appendRaw(out_buf, pos, esc_attr)?;
                if (exact) {
                    appendRaw(out_buf, pos, "')||'';return v==='")?;
                    appendRaw(out_buf, pos, esc_val)?;
                    appendRaw(out_buf, pos, "';})")?;
                } else {
                    appendRaw(out_buf, pos, "')||'';return v.toLowerCase().includes('")?;
                    appendRaw(out_buf, pos, esc_val)?;
                    appendRaw(out_buf, pos, "'.toLowerCase());})")?;
                }
                return;
            }
        }

        // 5e. internal:role=<role>... or role=<role>...
        if (std.mem.startsWith(u8, seg, "internal:role=") || std.mem.startsWith(u8, seg, "role=")) {
            const spec = if (std.mem.startsWith(u8, seg, "internal:role=")) seg[14..] else seg[5..];
            const br_idx = std.mem.indexOfScalar(u8, spec, '[') orelse spec.len;
            const role_name = trimAscii(spec[0..br_idx]);
            const attrs = if (br_idx < spec.len) spec[br_idx..] else "";
            if (role_name.len == 0) return PlaywrightError.InvalidSelector;
            for (rc of role_name) {
                const ok = (rc >= 'a' && rc <= 'z') || (rc >= 'A' && rc <= 'Z') || rc == '-';
                if (!ok) return PlaywrightError.InvalidSelector;
            }
            const esc_role = escapeJsSingleQuoted(role_name, &esc_buf)?;

            let want_name: []const u8 = "";
            let has_want_name = false;
            let name_exact = false;
            let name_is_rx = false;
            let name_rx_pat: []const u8 = "";
            let name_rx_flags: []const u8 = "";

            let want_desc: []const u8 = "";
            let want_checked_true = false;
            let want_checked_false = false;
            let want_checked_mixed = false;
            let want_disabled_true = false;
            let want_disabled_false = false;
            let want_pressed_true = false;
            let want_pressed_false = false;
            let want_pressed_mixed = false;
            let want_selected_true = false;
            let want_selected_false = false;
            let want_expanded_true = false;
            let want_expanded_false = false;
            let include_hidden = false;
            let want_level: i32 = 0;

            // Strict attribute parser for role=[key] / [key=val] / [key="val"s] / [key=/rx/i]
            let ai: usize = 0;
            while (ai < attrs.len) {
                while (ai < attrs.len && (attrs[ai] == ' ' || attrs[ai] == '\t')) : (ai += 1) {}
                if (ai >= attrs.len) break;
                if (attrs[ai] != '[') return PlaywrightError.InvalidSelector;
                ai += 1;
                while (ai < attrs.len && (attrs[ai] == ' ' || attrs[ai] == '\t')) : (ai += 1) {}
                const k_start = ai;
                while (ai < attrs.len && attrs[ai] != '=' && attrs[ai] != '*' && attrs[ai] != '^' && attrs[ai] != '$' && attrs[ai] != '~' && attrs[ai] != '|' && attrs[ai] != ']' && attrs[ai] != ' ' && attrs[ai] != '\t') : (ai += 1) {}
                const key = attrs[k_start..ai];
                if (key.len == 0) return PlaywrightError.InvalidSelector;
                while (ai < attrs.len && (attrs[ai] == ' ' || attrs[ai] == '\t')) : (ai += 1) {}
                if (ai >= attrs.len) return PlaywrightError.InvalidSelector;

                const is_name = std.mem.eql(u8, key, "name");
                const is_desc = std.mem.eql(u8, key, "description");
                const is_checked = std.mem.eql(u8, key, "checked");
                const is_disabled = std.mem.eql(u8, key, "disabled");
                const is_pressed = std.mem.eql(u8, key, "pressed");
                const is_selected = std.mem.eql(u8, key, "selected");
                const is_expanded = std.mem.eql(u8, key, "expanded");
                const is_inc_hid = std.mem.eql(u8, key, "include-hidden");
                const is_level = std.mem.eql(u8, key, "level");
                if (!(is_name || is_desc || is_checked || is_disabled || is_pressed || is_selected || is_expanded || is_inc_hid || is_level)) {
                    return PlaywrightError.InvalidSelector;
                }

                if (attrs[ai] == ']') {
                    // Shorthand boolean attr (no '=value')
                    if (is_name || is_desc || is_level) return PlaywrightError.InvalidSelector;
                    if (is_checked) want_checked_true = true;
                    if (is_disabled) want_disabled_true = true;
                    if (is_pressed) want_pressed_true = true;
                    if (is_selected) want_selected_true = true;
                    if (is_expanded) want_expanded_true = true;
                    if (is_inc_hid) include_hidden = true;
                    ai += 1;
                    continue;
                }
                let attr_op: u8 = '=';
                if ((attrs[ai] == '*' || attrs[ai] == '^' || attrs[ai] == '$' || attrs[ai] == '~' || attrs[ai] == '|') && ai + 1 < attrs.len && attrs[ai + 1] == '=') {
                    attr_op = attrs[ai];
                    ai += 2;
                } else if (attrs[ai] == '=') {
                    ai += 1;
                } else {
                    return PlaywrightError.InvalidSelector;
                }
                * = attr_op;
                while (ai < attrs.len && (attrs[ai] == ' ' || attrs[ai] == '\t')) : (ai += 1) {}
                if (ai >= attrs.len) return PlaywrightError.InvalidSelector;

                let val_slice: []const u8 = "";
                let val_quoted = false;
                let val_is_regex = false;
                let val_rx_flags: []const u8 = "";
                let val_suffix_exact = false;

                if (attrs[ai] == '"' || attrs[ai] == '\'') {
                    const q = attrs[ai];
                    val_quoted = true;
                    ai += 1;
                    const v_start = ai;
                    while (ai < attrs.len && attrs[ai] != q) : (ai += 1) {
                        if (attrs[ai] == '\\' && ai + 1 < attrs.len) ai += 1;
                    }
                    if (ai >= attrs.len) return PlaywrightError.InvalidSelector;
                    val_slice = attrs[v_start..ai];
                    ai += 1;
                    if (ai < attrs.len && (attrs[ai] == 's' || attrs[ai] == 'i')) {
                        if (attrs[ai] == 's') val_suffix_exact = true;
                        ai += 1;
                    }
                } else if (attrs[ai] == '/') {
                    val_is_regex = true;
                    ai += 1;
                    const p_start = ai;
                    while (ai < attrs.len && attrs[ai] != '/') : (ai += 1) {
                        if (attrs[ai] == '\\' && ai + 1 < attrs.len) ai += 1;
                    }
                    if (ai >= attrs.len) return PlaywrightError.InvalidSelector;
                    val_slice = attrs[p_start..ai];
                    ai += 1;
                    const f_start = ai;
                    while (ai < attrs.len && attrs[ai] != ']' && attrs[ai] != ' ' && attrs[ai] != '\t') : (ai += 1) {
                        const fc = attrs[ai];
                        if (fc != 'i' && fc != 'g' && fc != 'm' && fc != 's' && fc != 'u' && fc != 'y' && fc != 'd' && fc != 'v') {
                            return PlaywrightError.InvalidSelector;
                        }
                    }
                    val_rx_flags = attrs[f_start..ai];
                } else {
                    const v_start = ai;
                    while (ai < attrs.len && attrs[ai] != ']' && attrs[ai] != ' ' && attrs[ai] != '\t') : (ai += 1) {}
                    val_slice = attrs[v_start..ai];
                    if (val_slice.len == 0) return PlaywrightError.InvalidSelector;
                }

                while (ai < attrs.len && (attrs[ai] == ' ' || attrs[ai] == '\t')) : (ai += 1) {}
                if (ai >= attrs.len || attrs[ai] != ']') return PlaywrightError.InvalidSelector;
                ai += 1;

                if (is_name) {
                    has_want_name = true;
                    if (val_is_regex) {
                        name_is_rx = true;
                        name_rx_pat = val_slice;
                        name_rx_flags = val_rx_flags;
                    } else if (val_quoted && val_slice.len >= 2 && val_slice[0] == '/') {
                        // Support legacy [name="/rx/i"]
                        if (last_sl := std.mem.lastIndexOfScalar(u8, val_slice, '/')) {
                            if (last_sl > 0) {
                                const fl = val_slice[last_sl + 1 ..];
                                let fl_ok = true;
                                for (fc of fl) {
                                    if (fc != 'i' && fc != 'g' && fc != 'm' && fc != 's' && fc != 'u' && fc != 'y' && fc != 'd' && fc != 'v') {
                                        fl_ok = false;
                                        break;
                                    }
                                }
                                if (fl_ok) {
                                    name_is_rx = true;
                                    name_rx_pat = val_slice[1..last_sl];
                                    name_rx_flags = fl;
                                } else {
                                    want_name = val_slice;
                                    name_exact = val_suffix_exact;
                                }
                            } else {
                                want_name = val_slice;
                                name_exact = val_suffix_exact;
                            }
                        } else {
                            want_name = val_slice;
                            name_exact = val_suffix_exact;
                        }
                    } else {
                        want_name = val_slice;
                        name_exact = val_suffix_exact;
                    }
                } else if (is_desc) {
                    want_desc = val_slice;
                } else if (is_checked) {
                    if (std.mem.eql(u8, val_slice, "true")) { want_checked_true = true; }
                    else if (std.mem.eql(u8, val_slice, "false")) { want_checked_false = true; }
                    else if (std.mem.eql(u8, val_slice, "mixed")) { want_checked_mixed = true; }
                    else return PlaywrightError.InvalidSelector;
                } else if (is_disabled) {
                    if (std.mem.eql(u8, val_slice, "true")) { want_disabled_true = true; }
                    else if (std.mem.eql(u8, val_slice, "false")) { want_disabled_false = true; }
                    else return PlaywrightError.InvalidSelector;
                } else if (is_pressed) {
                    if (std.mem.eql(u8, val_slice, "true")) { want_pressed_true = true; }
                    else if (std.mem.eql(u8, val_slice, "false")) { want_pressed_false = true; }
                    else if (std.mem.eql(u8, val_slice, "mixed")) { want_pressed_mixed = true; }
                    else return PlaywrightError.InvalidSelector;
                } else if (is_selected) {
                    if (std.mem.eql(u8, val_slice, "true")) { want_selected_true = true; }
                    else if (std.mem.eql(u8, val_slice, "false")) { want_selected_false = true; }
                    else return PlaywrightError.InvalidSelector;
                } else if (is_expanded) {
                    if (std.mem.eql(u8, val_slice, "true")) { want_expanded_true = true; }
                    else if (std.mem.eql(u8, val_slice, "false")) { want_expanded_false = true; }
                    else return PlaywrightError.InvalidSelector;
                } else if (is_inc_hid) {
                    if (std.mem.eql(u8, val_slice, "true")) { include_hidden = true; }
                    else if (std.mem.eql(u8, val_slice, "false")) { include_hidden = false; }
                    else return PlaywrightError.InvalidSelector;
                } else if (is_level) {
                    if (val_quoted || val_is_regex) return PlaywrightError.InvalidSelector;
                    const supports_level = std.ascii.eqlIgnoreCase(role_name, "heading") || std.ascii.eqlIgnoreCase(role_name, "listitem") || std.ascii.eqlIgnoreCase(role_name, "row") || std.ascii.eqlIgnoreCase(role_name, "treeitem");
                    if (!supports_level) return PlaywrightError.InvalidSelector;
                    want_level = std.fmt.parseInt(i32, val_slice, 10) catch return PlaywrightError.InvalidSelector;
                    if (want_level <= 0) return PlaywrightError.InvalidSelector;
                }
            }

            let esc_name_buf: [512]u8 = undefined;
            const esc_name = escapeJsSingleQuoted(want_name, &esc_name_buf)?;
            let esc_desc_buf: [512]u8 = undefined;
            const esc_desc = escapeJsSingleQuoted(want_desc, &esc_desc_buf)?;

            appendRaw(out_buf, pos, "((r)=>{const rn='")?;
            appendRaw(out_buf, pos, esc_role)?;
            appendRaw(out_buf, pos, "'.toLowerCase();const map={button:'button,input[type=button],input[type=submit],input[type=reset],[role=button]',link:'a[href],[role=link]',textbox:'input:not([type]),input[type=text],input[type=email],input[type=search],input[type=tel],input[type=url],textarea,[role=textbox]',checkbox:'input[type=checkbox],[role=checkbox]',radio:'input[type=radio],[role=radio]',heading:'h1,h2,h3,h4,h5,h6,[role=heading]',combobox:'select:not([multiple]):not([size]),select[size=\"1\"]:not([multiple]),select[size=\"0\"]:not([multiple]),input[list],[role=combobox]',listbox:'select[multiple],select[size]:not([size=\"0\"]):not([size=\"1\"]),[role=listbox]',option:'option,[role=option]',group:'fieldset,details,optgroup,address,[role=group]',status:'output,[role=status]',treeitem:'[role=treeitem]',tree:'[role=tree]',tab:'[role=tab]',tabpanel:'[role=tabpanel]',tablist:'[role=tablist]',menu:'menu,[role=menu]',menuitem:'[role=menuitem]',switch:'[role=switch]',listitem:'li,[role=listitem]',list:'ul,ol,[role=list]',img:'img,[role=img]',navigation:'nav,[role=navigation]',main:'main,[role=main]',dialog:'dialog,[role=dialog]',article:'article,[role=article]',banner:'header,[role=banner]',complementary:'aside,[role=complementary]',contentinfo:'footer,[role=contentinfo]',form:'form,[role=form]',region:'section[aria-label],section[aria-labelledby],[role=region]',table:'table,[role=table]',row:'tr,[role=row]',cell:'td,[role=cell]',columnheader:'th,[role=columnheader]'};const sel=map[rn]||('[role=\"'+rn+'\"]');let a=[];const add=e=>{if(!e||a.includes(e))return;const er=(e.getAttribute&&e.getAttribute('role'))||'';if(er&&er.toLowerCase()!==rn)return;a.push(e);};const visit=root=>{if(!root||!root.querySelectorAll)return;for(const e of root.querySelectorAll(sel))add(e);for(const e of root.querySelectorAll('*')){if(e.shadowRoot)visit(e.shadowRoot);}if(root.shadowRoot)visit(root.shadowRoot);};visit(r);")?;
            if (!include_hidden) {
                appendRaw(out_buf, pos, "const isSlotted=el=>{let p=el;while(p){if(p.parentElement&&p.parentElement.shadowRoot){if(!p.assignedSlot)return false;p=p.assignedSlot;continue;}p=p.parentElement||(p.getRootNode&&p.getRootNode().host)||null;}return true;};a=a.filter(e=>{if(!isSlotted(e))return false;const es=getComputedStyle(e);if(e.tagName!=='OPTION'&&es&&(es.visibility==='hidden'||es.visibility==='collapse'))return false;for(let p=e;p;p=p.parentElement||(p.getRootNode&&p.getRootNode().host)){if(p.getAttribute&&p.getAttribute('aria-hidden')==='true')return false;const ps=getComputedStyle(p);if(ps&&ps.display==='none')return false;if(p.hasAttribute&&p.hasAttribute('hidden')&&(!ps||ps.display==='none'||ps.display===''))return false;if(p.parentElement&&p.parentElement.tagName==='DETAILS'&&!p.parentElement.open){const fs=Array.from(p.parentElement.children).find(c=>c.tagName==='SUMMARY');if(!fs||(p!==fs&&!fs.contains(p)))return false;}}return true;});")?;
            }
            if (has_want_name) {
                const acc_js = "const getAcc=e=>{const rt=(e.getRootNode&&e.getRootNode())||r.ownerDocument||r;let lbl=e.getAttribute('aria-label')||'';if(!lbl&&e.hasAttribute('aria-labelledby')){lbl=(e.getAttribute('aria-labelledby')||'').trim().split(/\\s+/).map(id=>{const ref=(rt.getElementById?rt.getElementById(id):null)||((r.ownerDocument||r).getElementById?((r.ownerDocument||r).getElementById(id)):null);return ref?(ref.textContent||''):'';}).join(' ');}if(!lbl&&e.labels&&e.labels.length){lbl=Array.from(e.labels).map(l=>l.textContent||'').join(' ');}return (lbl||e.textContent||e.value||e.getAttribute('alt')||e.getAttribute('title')||'').replace(/\\s+/g,' ').trim();};";
                if (name_is_rx) {
                    let rx_esc_buf: [512]u8 = undefined;
                    const esc_pat = escapeJsSingleQuoted(name_rx_pat, &rx_esc_buf)?;
                    appendRaw(out_buf, pos, "const wrx=new RegExp('")?;
                    appendRaw(out_buf, pos, esc_pat)?;
                    appendRaw(out_buf, pos, "','")?;
                    appendRaw(out_buf, pos, name_rx_flags)?;
                    appendRaw(out_buf, pos, "');")?;
                    appendRaw(out_buf, pos, acc_js)?;
                    appendRaw(out_buf, pos, "a=a.filter(e=>wrx.test(getAcc(e)));")?;
                } else {
                    appendRaw(out_buf, pos, "const wn='")?;
                    appendRaw(out_buf, pos, esc_name)?;
                    appendRaw(out_buf, pos, "'.replace(/\\s+/g,' ').trim();")?;
                    appendRaw(out_buf, pos, acc_js)?;
                    if (name_exact) {
                        appendRaw(out_buf, pos, "a=a.filter(e=>getAcc(e)===wn);")?;
                    } else {
                        appendRaw(out_buf, pos, "a=a.filter(e=>getAcc(e).toLowerCase().includes(wn.toLowerCase()));")?;
                    }
                }
            }
            if (want_desc.len > 0) {
                appendRaw(out_buf, pos, "const wd='")?;
                appendRaw(out_buf, pos, esc_desc)?;
                appendRaw(out_buf, pos, "'.replace(/\\s+/g,' ').trim();const doc2=r.ownerDocument||r;a=a.filter(e=>{let d=e.getAttribute('aria-description')||'';if(!d&&e.hasAttribute('aria-describedby')){d=(e.getAttribute('aria-describedby')||'').trim().split(/\\s+/).map(id=>{const ref=doc2.getElementById(id);return ref?(ref.textContent||''):'';}).join(' ');}return d.replace(/\\s+/g,' ').trim().toLowerCase().includes(wd.toLowerCase());});")?;
            }
            if (want_checked_mixed) {
                appendRaw(out_buf, pos, "a=a.filter(e=>Boolean(e.indeterminate)||e.getAttribute('aria-checked')==='mixed');")?;
            } else if (want_checked_true) {
                appendRaw(out_buf, pos, "a=a.filter(e=>(!e.indeterminate&&Boolean(e.checked))||e.getAttribute('aria-checked')==='true');")?;
            } else if (want_checked_false) {
                appendRaw(out_buf, pos, "a=a.filter(e=>!e.checked&&!e.indeterminate&&e.getAttribute('aria-checked')!=='true'&&e.getAttribute('aria-checked')!=='mixed');")?;
            }
            if (want_disabled_true || want_disabled_false) {
                appendRaw(out_buf, pos, "const isDis=e=>{if(e.disabled)return true;if(e.tagName==='OPTION'&&e.parentElement&&e.parentElement.tagName==='OPTGROUP'&&e.parentElement.disabled)return true;for(let p=e.parentElement;p;p=p.parentElement){if(p.tagName==='FIELDSET'&&p.disabled){const fl=Array.from(p.children).find(c=>c.tagName==='LEGEND');if(!fl||(e!==fl&&!fl.contains(e)))return true;}}const er=((e.getAttribute&&e.getAttribute('role'))||'').toLowerCase();const et=(e.tagName||'').toUpperCase();const canAd=er?/^(application|button|composite|gridcell|group|input|link|menuitem|scrollbar|separator|tab|checkbox|columnheader|combobox|grid|listbox|menu|menubar|menuitemcheckbox|menuitemradio|option|radio|radiogroup|row|rowheader|searchbox|select|slider|spinbutton|switch|tablist|textbox|toolbar|tree|treegrid|treeitem)$/.test(er):(et==='BUTTON'||et==='INPUT'||et==='SELECT'||et==='TEXTAREA'||et==='OPTION'||et==='OPTGROUP'||et==='FIELDSET'||(et==='A'&&e.hasAttribute&&e.hasAttribute('href')));if(canAd){for(let p=e;p;p=p.parentElement||(p.getRootNode&&p.getRootNode().host)){if(p.getAttribute&&p.getAttribute('aria-disabled')==='true')return true;}}return false;};")?;
                if (want_disabled_true) {
                    appendRaw(out_buf, pos, "a=a.filter(e=>isDis(e));")?;
                } else {
                    appendRaw(out_buf, pos, "a=a.filter(e=>!isDis(e));")?;
                }
            }
            if (want_pressed_mixed) {
                appendRaw(out_buf, pos, "a=a.filter(e=>e.getAttribute('aria-pressed')==='mixed');")?;
            } else if (want_pressed_true) {
                appendRaw(out_buf, pos, "a=a.filter(e=>e.getAttribute('aria-pressed')==='true');")?;
            } else if (want_pressed_false) {
                appendRaw(out_buf, pos, "a=a.filter(e=>e.getAttribute('aria-pressed')!=='true'&&e.getAttribute('aria-pressed')!=='mixed');")?;
            }
            if (want_selected_true) {
                appendRaw(out_buf, pos, "a=a.filter(e=>Boolean(e.selected)||e.getAttribute('aria-selected')==='true');")?;
            } else if (want_selected_false) {
                appendRaw(out_buf, pos, "a=a.filter(e=>!e.selected&&e.getAttribute('aria-selected')!=='true');")?;
            }
            if (want_expanded_true) {
                appendRaw(out_buf, pos, "a=a.filter(e=>e.getAttribute('aria-expanded')==='true'||(e.tagName==='DETAILS'&&e.open));")?;
            } else if (want_expanded_false) {
                appendRaw(out_buf, pos, "a=a.filter(e=>e.getAttribute('aria-expanded')==='false'||(e.tagName==='DETAILS'&&!e.open));")?;
            }
            if (want_level > 0) {
                let lbuf: [32]u8 = undefined;
                const ls = std.fmt.bufPrint(&lbuf, "{d}", .{want_level}) catch "1";
                appendRaw(out_buf, pos, "a=a.filter(e=>e.tagName==='H")?;
                appendRaw(out_buf, pos, ls)?;
                appendRaw(out_buf, pos, "'||Number(e.getAttribute('aria-level'))===")?;
                appendRaw(out_buf, pos, ls)?;
                appendRaw(out_buf, pos, ");")?;
            }
            appendRaw(out_buf, pos, "return a;})(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ")")?;
            return;
        }

        // 6. Fallback for any other internal:* selector
        if (std.mem.startsWith(u8, seg, "internal:")) {
            const esc = escapeJsSingleQuoted(seg, &esc_buf)?;
            appendRaw(out_buf, pos, "((x)=>x?(Array.isArray(x)?x:[x]):[])(window.__pwResolve?window.__pwResolve('")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "',")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, "):null)")?;
            return;
        }

        // 7. Standard CSS selector (pierces open Shadow DOM, supports :has-text/:text/:text-is/:text-matches & leading combinators)
        SelectorCompiler.emitCssQueryJs(seg, root_expr, out_buf, pos)?;
    }

    static fn emitSubChainJs(sub_sel: []const u8, start_root_expr: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        let sub_segs: [16][]const u8 = undefined;
        const sub_count = splitChainSegments(sub_sel, &sub_segs);
        if (sub_count == 0) {
            appendRaw(out_buf, pos, "[]")?;
            return;
        }
        appendRaw(out_buf, pos, "((cur)=>{")?;
        let si: usize = 0;
        while (si < sub_count) : (si += 1) {
            SelectorCompiler.emitChainStepJs(sub_segs[si], out_buf, pos)?;
        }
        appendRaw(out_buf, pos, "return cur;})([")?;
        appendRaw(out_buf, pos, start_root_expr)?;
        appendRaw(out_buf, pos, "])")?;
    }

    static fn emitChainStepJs(seg_raw: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        const seg = trimAscii(seg_raw);
        if (seg.len == 0) return;

        // Enter iframe contentDocument step (`internal:control=enter-frame`)
        if (std.mem.eql(u8, seg, "internal:control=enter-frame")) {
            appendRaw(out_buf, pos, "if(cur.length>1)throw new Error('strict mode violation: frameLocator resolved to '+cur.length+' elements');cur=cur.map(f=>f&&f.contentDocument?f.contentDocument:null).filter(Boolean);")?;
            return;
        }

        // Index step: nth=<k> (supports 0-based and negative indices like nth=-1)
        if (std.mem.startsWith(u8, seg, "nth=")) {
            if (n_val := parseSignedInt(seg[4..])) {
                let idx_buf: [32]u8 = undefined;
                if (n_val >= 0) {
                    const idx_s = std.fmt.bufPrint(&idx_buf, "{d}", .{n_val}) catch return PlaywrightError.BufferTooSmall;
                    appendRaw(out_buf, pos, "cur=cur[")?;
                    appendRaw(out_buf, pos, idx_s)?;
                    appendRaw(out_buf, pos, "]?[cur[")?;
                    appendRaw(out_buf, pos, idx_s)?;
                    appendRaw(out_buf, pos, "]]:[];")?;
                } else {
                    const idx_s = std.fmt.bufPrint(&idx_buf, "{d}", .{n_val}) catch return PlaywrightError.BufferTooSmall;
                    appendRaw(out_buf, pos, "cur=cur[cur.length+(")?;
                    appendRaw(out_buf, pos, idx_s)?;
                    appendRaw(out_buf, pos, ")]?[cur[cur.length+(")?;
                    appendRaw(out_buf, pos, idx_s)?;
                    appendRaw(out_buf, pos, ")]]:[];")?;
                }
                return;
            }
        }

        // Filter steps produced by Locator.filter() / and_() / or_()
        if (std.mem.startsWith(u8, seg, "internal:has-text=") || std.mem.startsWith(u8, seg, "internal:has-not-text=")) {
            const is_not = std.mem.startsWith(u8, seg, "internal:has-not-text=");
            const raw_val = trimAscii(if (is_not) seg[22..] else seg[18..]);
            let tmp_buf: [512]u8 = undefined;
            let esc_buf: [1024]u8 = undefined;
            const unq = extractQuotedText(raw_val, &tmp_buf)?;
            const candidate = trimAscii(unq);
            let is_regex = false;
            let rx_pat: []const u8 = "";
            let rx_flags: []const u8 = "";
            if (candidate.len >= 2 && candidate[0] == '/') {
                if (last_slash := std.mem.lastIndexOfScalar(u8, candidate, '/')) {
                    if (last_slash > 0) {
                        const fl = candidate[last_slash + 1 ..];
                        let flags_ok = true;
                        for (fc of fl) {
                            if (fc != 'i' && fc != 'g' && fc != 'm' && fc != 's' && fc != 'u' && fc != 'y' && fc != 'd' && fc != 'v') {
                                flags_ok = false;
                                break;
                            }
                        }
                        if (flags_ok) {
                            is_regex = true;
                            rx_pat = candidate[1..last_slash];
                            rx_flags = fl;
                        }
                    }
                }
            }
            if (is_regex) {
                const esc_pat = escapeJsSingleQuoted(rx_pat, &esc_buf)?;
                appendRaw(out_buf, pos, if (is_not) "cur=cur.filter(e=>!new RegExp('" else "cur=cur.filter(e=>new RegExp('")?;
                appendRaw(out_buf, pos, esc_pat)?;
                appendRaw(out_buf, pos, "','")?;
                appendRaw(out_buf, pos, rx_flags)?;
                appendRaw(out_buf, pos, "').test((e.textContent||'').replace(/\\s+/g,' ')));")?;
            } else {
                const esc = escapeJsSingleQuoted(unq, &esc_buf)?;
                appendRaw(out_buf, pos, if (is_not) "cur=cur.filter(e=>!(e.textContent||'').replace(/\\s+/g,' ').toLowerCase().includes('" else "cur=cur.filter(e=>(e.textContent||'').replace(/\\s+/g,' ').toLowerCase().includes('")?;
                appendRaw(out_buf, pos, esc)?;
                appendRaw(out_buf, pos, "'.toLowerCase()));")?;
            }
            return;
        }
        if (std.mem.startsWith(u8, seg, "internal:has=")) {
            let tmp_buf: [1024]u8 = undefined;
            const sub_sel = extractQuotedText(seg[13..], &tmp_buf)?;
            appendRaw(out_buf, pos, "cur=cur.filter(__e=>")?;
            SelectorCompiler.emitSubChainJs(sub_sel, "__e", out_buf, pos)?;
            appendRaw(out_buf, pos, ".length>0);")?;
            return;
        }
        if (std.mem.startsWith(u8, seg, "internal:has-not=")) {
            let tmp_buf: [1024]u8 = undefined;
            const sub_sel = extractQuotedText(seg[17..], &tmp_buf)?;
            appendRaw(out_buf, pos, "cur=cur.filter(__e=>")?;
            SelectorCompiler.emitSubChainJs(sub_sel, "__e", out_buf, pos)?;
            appendRaw(out_buf, pos, ".length===0);")?;
            return;
        }
        if (std.mem.eql(u8, seg, "internal:visible=true") || std.mem.eql(u8, seg, "internal:visible=false") || std.mem.eql(u8, seg, "visible=true") || std.mem.eql(u8, seg, "visible=false")) {
            const want_vis = std.mem.endsWith(u8, seg, "=true");
            appendRaw(out_buf, pos, "cur=cur.filter(__e=>{const __v=(()=>{if(!__e||!__e.isConnected)return false;const st=getComputedStyle(__e);if(!st||st.visibility==='hidden'||st.visibility==='collapse'||st.display==='none')return false;for(let p=__e.parentElement;p;p=p.parentElement){if(p.tagName==='DETAILS'&&!p.open){const fs=Array.from(p.children).find(c=>c.tagName==='SUMMARY');if(!fs||(__e!==fs&&!fs.contains(__e)))return false;}}const rs=__e.getClientRects();for(let i=0;i<rs.length;i++){if(rs[i].width>0&&rs[i].height>0)return true;}const br=__e.getBoundingClientRect();return br.width>0&&br.height>0;})();return ")?;
            appendRaw(out_buf, pos, if (want_vis) "__v;});" else "!__v;});")?;
            return;
        }
        if (std.mem.startsWith(u8, seg, "internal:and=")) {
            let tmp_buf: [1024]u8 = undefined;
            const other_sel = extractQuotedText(seg[13..], &tmp_buf)?;
            appendRaw(out_buf, pos, "{const __other=")?;
            SelectorCompiler.emitSubChainJs(other_sel, "document", out_buf, pos)?;
            appendRaw(out_buf, pos, ";cur=cur.filter(__e=>__other.includes(__e));}")?;
            return;
        }
        if (std.mem.startsWith(u8, seg, "internal:or=")) {
            let tmp_buf: [1024]u8 = undefined;
            const other_sel = extractQuotedText(seg[12..], &tmp_buf)?;
            appendRaw(out_buf, pos, "{const __other=")?;
            SelectorCompiler.emitSubChainJs(other_sel, "document", out_buf, pos)?;
            appendRaw(out_buf, pos, ";for(const __x of __other){if(!cur.includes(__x))cur.push(__x);}}")?;
            return;
        }

        // General descendant query step from each current root
        appendRaw(out_buf, pos, "{const n=[];for(const r of cur){for(const x of ")?;
        SelectorCompiler.emitSegmentMatchesJs(seg, "r", out_buf, pos)?;
        appendRaw(out_buf, pos, "){if(!n.includes(x))n.push(x);}}cur=n;}")?;
    }

    static fn emitFullChainSteps(segs: []const []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        let cap_idx: usize? = null;
        let idx: usize = 0;
        while (idx < segs.len) : (idx += 1) {
            if (SelectorCompiler.stripCapturePrefix(segs[idx]) != null) {
                if (cap_idx != null) {
                    return PlaywrightError.InvalidSelector;
                }
                cap_idx = idx;
            }
        }
        if (ci := cap_idx) {
            if (ci + 1 < segs.len) {
                let k: usize = ci + 1;
                while (k < segs.len) : (k += 1) {
                    if (std.mem.eql(u8, trimAscii(segs[k]), "internal:control=enter-frame")) {
                        return PlaywrightError.InvalidSelector;
                    }
                }
                let i: usize = 0;
                while (i <= ci) : (i += 1) {
                    SelectorCompiler.emitChainStepJs(segs[i], out_buf, pos)?;
                }
                appendRaw(out_buf, pos, "cur=cur.filter(__cap=>((cur)=>{")?;
                i = ci + 1;
                while (i < segs.len) : (i += 1) {
                    SelectorCompiler.emitChainStepJs(segs[i], out_buf, pos)?;
                }
                appendRaw(out_buf, pos, "return cur.length>0;})([__cap]));")?;
                return;
            }
        }
        let i: usize = 0;
        while (i < segs.len) : (i += 1) {
            SelectorCompiler.emitChainStepJs(segs[i], out_buf, pos)?;
        }
    }

    /// Compile a Playwright selector into a DOM query-all expression (`els` array) for Runtime.evaluate.
    pub static fn toJsQueryAllExpression(selector: []const u8, action_js: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
        let segs: [16][]const u8 = undefined;
        const seg_count = splitChainSegments(selector, &segs);
        let pos: usize = 0;

        if (seg_count == 0) {
            return PlaywrightError.InvalidSelector;
        }

        if (seg_count == 1 && !std.mem.startsWith(u8, segs[0], "nth=") && !std.mem.startsWith(u8, segs[0], "internal:has") && !std.mem.startsWith(u8, segs[0], "internal:visible=") && !std.mem.startsWith(u8, segs[0], "internal:and=") && !std.mem.startsWith(u8, segs[0], "internal:or=")) {
            appendRaw(out_buf, &pos, "(() => { const els = ")?;
            SelectorCompiler.emitSegmentMatchesJs(segs[0], "document", out_buf, &pos)?;
            appendRaw(out_buf, &pos, "; ")?;
            appendRaw(out_buf, &pos, action_js)?;
            appendRaw(out_buf, &pos, " })()")?;
            return out_buf[0..pos];
        }

        appendRaw(out_buf, &pos, "(() => { let cur = [document]; ")?;
        SelectorCompiler.emitFullChainSteps(segs[0..seg_count], out_buf, &pos)?;
        appendRaw(out_buf, &pos, " const els = cur; ")?;
        appendRaw(out_buf, &pos, action_js)?;
        appendRaw(out_buf, &pos, " })()")?;
        return out_buf[0..pos];
    }

    /// Compile a Playwright selector into a DOM query expression (`el` first match) for Runtime.evaluate.
    pub static fn toJsQueryExpression(selector: []const u8, action_js: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
        let segs: [16][]const u8 = undefined;
        const seg_count = splitChainSegments(selector, &segs);
        let pos: usize = 0;

        if (seg_count == 0) {
            return PlaywrightError.InvalidSelector;
        }

        if (seg_count == 1 && !std.mem.startsWith(u8, segs[0], "nth=") && !std.mem.startsWith(u8, segs[0], "internal:has") && !std.mem.startsWith(u8, segs[0], "internal:visible=") && !std.mem.startsWith(u8, segs[0], "internal:and=") && !std.mem.startsWith(u8, segs[0], "internal:or=")) {
            appendRaw(out_buf, &pos, "(() => { const __els = (")?;
            SelectorCompiler.emitSegmentMatchesJs(segs[0], "document", out_buf, &pos)?;
            appendRaw(out_buf, &pos, "); let el = __els[0] || null; ")?;
            appendRaw(out_buf, &pos, action_js)?;
            appendRaw(out_buf, &pos, " })()")?;
            return out_buf[0..pos];
        }

        // Chained selector (`>>`) or filter/nth selector
        appendRaw(out_buf, &pos, "(() => { let cur = [document]; ")?;
        SelectorCompiler.emitFullChainSteps(segs[0..seg_count], out_buf, &pos)?;
        appendRaw(out_buf, &pos, " const __els = cur; let el = cur[0] || null; ")?;
        appendRaw(out_buf, &pos, action_js)?;
        appendRaw(out_buf, &pos, " })()")?;
        return out_buf[0..pos];
    }
}

pub struct Locator {
    endpoint: *CdpEndpoint = undefined,
    session_id: []const u8 = "",
    default_timeout_ms: u32 = 30000,
    selector_buf: [2048]u8 = undefined,
    selector_len: usize = 0,
    description_buf: [256]u8 = undefined,
    description_len: usize = 0,
    context_id: i64 = 0,
    frame_id_buf: [128]u8 = undefined,
    frame_id_len: usize = 0,

    pub static fn init(
        endpoint: *CdpEndpoint,
        session_id: []const u8,
        selector_str: []const u8,
        default_timeout_ms: u32,
    ): Locator {
        let loc = Locator{
            endpoint: endpoint,
            session_id: session_id,
            default_timeout_ms: default_timeout_ms,
            selector_len: 0,
        };
        const copy_len = if (selector_str.len <= 2048) selector_str.len else 2048;
        @memcpy(loc.selector_buf[0..copy_len], selector_str[0..copy_len]);
        loc.selector_len = copy_len;
        return loc;
    }

    pub fn withContext(ctx_id: i64, fid: []const u8): Locator {
        let next = _.*;
        next.context_id = ctx_id;
        const flen = if (fid.len <= next.frame_id_buf.len) fid.len else next.frame_id_buf.len;
        if (flen > 0) @memcpy(next.frame_id_buf[0..flen], fid[0..flen]);
        next.frame_id_len = flen;
        return next;
    }

    fn resolveContextId(): i64!PlaywrightError {
        if (_.context_id > 0) return _.context_id;
        if (_.frame_id_len == 0) return 0;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        let params_buf: [256]u8 = undefined;
        const params = std.fmt.bufPrint(
            &params_buf,
            "{{\"frameId\":\"{s}\",\"worldName\":\"__pw_frame_world\",\"grantUniveralAccess\":false}}",
            .{_.frame_id_buf[0.._.frame_id_len]},
        ) catch return PlaywrightError.BufferTooSmall;
        let frame_buf: [1024]u8 = undefined;
        const cmd_id = _.endpoint.sendCommand(_.session_id, "Page.createIsolatedWorld", params, &frame_buf) catch |e| {
            return switch (e) {
                error.NotConnected => PlaywrightError.NotConnected,
                error.ConnectionClosed => PlaywrightError.ConnectionClosed,
                error.SessionClosed => PlaywrightError.PageClosed,
                error.SessionNotFound => PlaywrightError.TargetNotFound,
                error.BufferTooSmall => PlaywrightError.BufferTooSmall,
                error.OutOfMemory => PlaywrightError.OutOfMemory,
                else => PlaywrightError.TargetNotFound,
            };
        };
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error) return PlaywrightError.TargetNotFound;
            if (cid_str := CdpFrameScanner.extractTopLevelField(resp.result_json, "executionContextId", false)) {
                if (cid := CdpFrameScanner.parseFastI64(cid_str)) {
                    if (cid > 0) return cid;
                }
            }
            if (std.mem.eql(u8, resp.result_json, "{}")) return 0;
            return PlaywrightError.TargetNotFound;
        }
        return 0;
    }

    pub fn selector(): []const u8 {
        return _.selector_buf[0.._.selector_len];
    }

    pub fn toString(): []const u8 {
        if (_.description_len > 0) {
            return _.description();
        }
        return std.fmt.bufPrint(&g_locator_to_string_buf, "locator('{s}')", .{_.selector()}) catch _.selector();
    }

    pub fn description(): []const u8 {
        return _.description_buf[0.._.description_len];
    }

    pub fn describe(desc: []const u8): Locator {
        let next = _.*;
        const n = if (desc.len <= next.description_buf.len) desc.len else next.description_buf.len;
        if (n > 0) @memcpy(next.description_buf[0..n], desc[0..n]);
        next.description_len = n;
        return next;
    }

    pub fn normalize(): Locator {
        const raw = std.mem.trim(u8, _.selector(), " \t\r\n");
        const stripped = if (std.mem.startsWith(u8, raw, "css=")) std.mem.trim(u8, raw[4..], " \t\r\n") else raw;
        let next = Locator.init(_.endpoint, _.session_id, stripped, _.default_timeout_ms).withContext(_.context_id, _.frame_id_buf[0.._.frame_id_len]);
        if (_.description_len > 0) {
            @memcpy(next.description_buf[0.._.description_len], _.description_buf[0.._.description_len]);
            next.description_len = _.description_len;
        }
        return next;
    }

    pub fn locator(sub_selector: []const u8): Locator {
        let next = _.*;
        next.selector_len = 0;
        const base = _.selector();
        const chained = SelectorCompiler.chainSelector(base, sub_selector, &next.selector_buf) catch "";
        if (chained.len > 0) {
            next.selector_len = chained.len;
        } else {
            next.selector_len = _.selector_len;
            @memcpy(next.selector_buf[0.._.selector_len], _.selector_buf[0.._.selector_len]);
        }
        return next;
    }

    pub fn locatorFrom(sub: Locator): Locator {
        return _.locator(sub.selector());
    }

    pub fn and_(other: Locator): Locator {
        let esc_buf: [1024]u8 = undefined;
        const esc = escapeJsonStr(other.selector(), &esc_buf);
        let tmp: [1152]u8 = undefined;
        const part = std.fmt.bufPrint(&tmp, "internal:and=\"{s}\"", .{esc}) catch return _.*;
        return _.locator(part);
    }

    pub fn or_(other: Locator): Locator {
        let esc_buf: [1024]u8 = undefined;
        const esc = escapeJsonStr(other.selector(), &esc_buf);
        let tmp: [1152]u8 = undefined;
        const part = std.fmt.bufPrint(&tmp, "internal:or=\"{s}\"", .{esc}) catch return _.*;
        return _.locator(part);
    }

    pub fn first(): Locator {
        return _.nth(0);
    }

    pub fn last(): Locator {
        return _.nth(-1);
    }

    pub fn nth(index: i32): Locator {
        let tmp: [32]u8 = undefined;
        const part = std.fmt.bufPrint(&tmp, "nth={d}", .{index}) catch "nth=0";
        const enter_suffix = " >> internal:control=enter-frame";
        const cur_sel = _.selector();
        if (std.mem.endsWith(u8, cur_sel, enter_suffix)) {
            const base = cur_sel[0 .. cur_sel.len - enter_suffix.len];
            let buf: [2048]u8 = undefined;
            const full = std.fmt.bufPrint(&buf, "{s} >> {s}{s}", .{ base, part, enter_suffix }) catch return _.locator(part);
            return Locator.init(_.endpoint, _.session_id, full, _.default_timeout_ms).withContext(_.context_id, _.frame_id_buf[0.._.frame_id_len]);
        }
        return _.locator(part);
    }

    pub fn all(alloc: std.mem.Allocator): ([]Locator)!PlaywrightError {
        const n = _.count()?;
        let out = unsafe { alloc.alloc(Locator, n) } catch return PlaywrightError.OutOfMemory;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out[i] = _.nth(i as i32);
        }
        return out;
    }

    pub fn filter(opts: LocatorOptions): Locator {
        let next = _.*;

        if (opts.has_text.len > 0) {
            let esc_buf: [512]u8 = undefined;
            const esc = escapeJsonStr(opts.has_text, &esc_buf);
            let tmp: [640]u8 = undefined;
            const part = std.fmt.bufPrint(&tmp, "internal:has-text=\"{s}\"", .{esc}) catch "";
            if (part.len > 0) {
                next = next.locator(part);
            }
        }
        if (opts.has_not_text.len > 0) {
            let esc_buf: [512]u8 = undefined;
            const esc = escapeJsonStr(opts.has_not_text, &esc_buf);
            let tmp: [640]u8 = undefined;
            const part = std.fmt.bufPrint(&tmp, "internal:has-not-text=\"{s}\"", .{esc}) catch "";
            if (part.len > 0) {
                next = next.locator(part);
            }
        }
        if (h := opts.has) {
            let esc_buf: [1024]u8 = undefined;
            const esc = escapeJsonStr(h.selector(), &esc_buf);
            let tmp: [1152]u8 = undefined;
            const part = std.fmt.bufPrint(&tmp, "internal:has=\"{s}\"", .{esc}) catch "";
            if (part.len > 0) {
                next = next.locator(part);
            }
        }
        if (hn := opts.has_not) {
            let esc_buf: [1024]u8 = undefined;
            const esc = escapeJsonStr(hn.selector(), &esc_buf);
            let tmp: [1152]u8 = undefined;
            const part = std.fmt.bufPrint(&tmp, "internal:has-not=\"{s}\"", .{esc}) catch "";
            if (part.len > 0) {
                next = next.locator(part);
            }
        }
        if (vis := opts.visible) {
            next = next.locator(if (vis) "internal:visible=true" else "internal:visible=false");
        }
        return next;
    }

    fn evalSelectorAction(action_js: []const u8): ([]const u8)!PlaywrightError {
        if (_.selector_len == 0) return PlaywrightError.InvalidSelector;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;

        let js_buf: [8192]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(_.selector(), action_js, &js_buf)?;

        let params_buf: [12288]u8 = undefined;
        let frame_buf: [16384]u8 = undefined;
        const next_id = _.endpoint.next_id;
        const req = RuntimeDomain.evaluate(
            next_id,
            _.session_id,
            RuntimeEvaluateParams{
                context_id: _.resolveContextId()?,
                expression: expr,
                return_by_value: true,
                await_promise: true,
                user_gesture: true,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;

        const cmd_id = _.endpoint.sendCommand(
            _.session_id,
            req.method,
            req.params_json,
            &frame_buf,
        ) catch |e| {
            return switch (e) {
                error.NotConnected => PlaywrightError.NotConnected,
                error.ConnectionClosed => PlaywrightError.ConnectionClosed,
                error.SessionClosed => PlaywrightError.PageClosed,
                error.SessionNotFound => PlaywrightError.TargetNotFound,
                error.BufferTooSmall => PlaywrightError.BufferTooSmall,
                error.OutOfMemory => PlaywrightError.OutOfMemory,
                else => PlaywrightError.ProtocolError,
            };
        };

        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            return resp.result_json;
        }
        return "{}";
    }

    fn enforceStrict(): void!PlaywrightError {
        const n = _.count()?;
        if (n > 1) {
            const alloc = std.heap.page_allocator;
            const summary = _.evaluateAll(
                alloc,
                "els => els.slice(0, 5).map((e, i) => (i + 1) + ') <' + (e.tagName || '').toLowerCase() + (e.id ? ' id=\"' + e.id + '\"' : '') + (e.className && typeof e.className === 'string' ? ' class=\"' + e.className + '\"' : '') + '>' + (e.textContent || '').replace(/\\s+/g, ' ').trim().slice(0, 40)).join('\\n    ')",
            ) catch null;
            defer if (s := summary) unsafe { alloc.free(s); }
            const sum_str: []const u8 = summary orelse "";
            const msg = std.fmt.bufPrint(
                &g_last_strict_error_buf,
                "strict mode violation: locator('{s}') resolved to {d} elements:\n    {s}",
                .{ _.selector(), n, sum_str },
            ) catch g_last_strict_error_buf[0..0];
            g_last_strict_error_len = msg.len;
            return PlaywrightError.ProtocolError;
        }
    }

    pub fn waitFor(opts: WaitForOptions): void!PlaywrightError {
        if ((opts.strict orelse true) && (opts.state == WaitForState.Attached || opts.state == WaitForState.Visible)) {
            _.enforceStrict()?;
        }
        const pred_js: []const u8 = switch (opts.state) {
            WaitForState.Attached => "return Boolean(el);",
            WaitForState.Detached => "return !el;",
            WaitForState.Visible => "if (!el || !el.isConnected) return false; const st = getComputedStyle(el); if (!st || st.visibility === 'hidden' || st.visibility === 'collapse' || st.display === 'none') return false; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'DETAILS' && !p.open) { const fs = Array.from(p.children).find(c => c.tagName === 'SUMMARY'); if (!fs || (el !== fs && !fs.contains(el))) return false; } } const rs = el.getClientRects(); for (let i = 0; i < rs.length; i++) { if (rs[i].width > 0 && rs[i].height > 0) return true; } const br = el.getBoundingClientRect(); return br.width > 0 && br.height > 0;",
            WaitForState.Hidden => "return !el || !el.isConnected || getComputedStyle(el).visibility === 'hidden' || getComputedStyle(el).display === 'none' || el.offsetWidth === 0 || el.offsetHeight === 0;",
        };

        let elapsed_ms: u32 = 0;
        while (true) {
            const res = _.evalSelectorAction(pred_js)?;
            if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
                if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                    if (std.mem.eql(u8, val, "true")) return;
                    if (elapsed_ms >= opts.timeout_ms) return PlaywrightError.Timeout;
                    const rem = opts.timeout_ms - elapsed_ms;
                    const step: u32 = if (rem < 25) rem else 25;
                    sleepMs(step);
                    elapsed_ms += step;
                    continue;
                }
            }
            return;
        }
    }

    fn dispatchMouse(event_type: []const u8, x: f64, y: f64, button: []const u8, click_count: i32): void!PlaywrightError {
        return _.dispatchMouseWithTimeout(event_type, x, y, button, click_count, _.default_timeout_ms);
    }

    fn dispatchMouseWithTimeout(event_type: []const u8, x: f64, y: f64, button: []const u8, click_count: i32, timeout_ms: u32): void!PlaywrightError {
        let params_buf: [256]u8 = undefined;
        let frame_buf: [512]u8 = undefined;
        const req = InputDomain.dispatchMouseEvent(
            _.endpoint.next_id,
            _.session_id,
            InputMouseEventParams{
                event_type: event_type,
                x: x,
                y: y,
                button: button,
                click_count: click_count,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const prev_timeout = _.endpoint.command_timeout_ms;
        _.endpoint.command_timeout_ms = timeout_ms;
        defer _.endpoint.command_timeout_ms = prev_timeout;
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        if (_.endpoint.last_timed_out) {
            return PlaywrightError.Timeout;
        }
        if (_.endpoint.transport_fn != null && _.endpoint.total_received > 0) {
            if (_.endpoint.takeResponse(cmd_id) == null) {
                return PlaywrightError.Timeout;
            }
        } else {
            const resp = _.endpoint.takeResponse(cmd_id);
            * = resp;
        }
    }

    fn resolveActionPoint(opts: ActionabilityOptions, require_enabled: bool): ActionabilityReport!PlaywrightError {
        if (opts.strict) {
            _.enforceStrict()?;
        }
        let report = ActionabilityReport{
            state: ActionabilityState.Pending,
            attempts: 0,
            box: ElementBox{},
            scrolled: false,
            hit_target_ok: false,
            trial_only: opts.trial,
            error_message: "",
        };

        let probe_buf: [4096]u8 = undefined;
        const scroll_js: []const u8 = if (opts.scroll_into_view && !opts.force)
            "if (typeof el.scrollIntoView === 'function') el.scrollIntoView({block:'center',inline:'center',behavior:'instant'});"
        else
            "";
        const hit_js: []const u8 = if (opts.check_hit_target && !opts.force)
            "let target = el; while (target && target.parentElement && getComputedStyle(target).pointerEvents === 'none') { target = target.parentElement; } let rt = target.getRootNode ? target.getRootNode() : document; let hit = (rt && rt.elementFromPoint) ? rt.elementFromPoint(cx, cy) : document.elementFromPoint(cx, cy); while (hit && hit.shadowRoot && hit !== target && !target.contains(hit)) { const inn = hit.shadowRoot.elementFromPoint(cx, cy); if (!inn || inn === hit) break; hit = inn; } if (!hit || (hit !== target && !target.contains(hit) && !el.contains(hit))) return 'OBSCURED';"
        else
            "";
        const dis_js: []const u8 = if (require_enabled && !opts.force)
            "if (el.disabled || el.getAttribute('aria-disabled') === 'true') return 'DISABLED'; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'BUTTON' && p.disabled) return 'DISABLED'; if (p.tagName === 'FIELDSET' && p.disabled) { const fl = Array.from(p.children).find(c => c.tagName === 'LEGEND'); if (!fl || (el !== fl && !fl.contains(el))) return 'DISABLED'; } }"
        else
            "";
        const vis_js: []const u8 = if (!opts.force)
            "const st = getComputedStyle(el); if (!st || st.visibility === 'hidden' || st.visibility === 'collapse' || st.display === 'none') return 'NOT_VISIBLE'; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'DETAILS' && !p.open) { const fs = Array.from(p.children).find(c => c.tagName === 'SUMMARY'); if (!fs || (el !== fs && !fs.contains(el))) return 'NOT_VISIBLE'; } } const r0 = el.getBoundingClientRect(); if (r0.width <= 0 || r0.height <= 0) return 'NOT_VISIBLE';"
        else
            "";

        const probe_js = std.fmt.bufPrint(
            &probe_buf,
            "if (!el || !el.isConnected) return 'DETACHED'; {s} {s} {s} const r = el.getBoundingClientRect(); const px = {d:.2}; const py = {d:.2}; const cx = px >= 0 ? (r.left + px) : (r.left + r.width / 2); const cy = py >= 0 ? (r.top + py) : (r.top + r.height / 2); {s} let ox = 0, oy = 0, fw = window; try {{ while (fw && fw !== fw.parent && fw.frameElement) {{ const fr = fw.frameElement.getBoundingClientRect(); const fs = fw.parent.getComputedStyle(fw.frameElement); ox += fr.left + (parseFloat(fs.borderLeftWidth) || 0) + (parseFloat(fs.paddingLeft) || 0); oy += fr.top + (parseFloat(fs.borderTopWidth) || 0) + (parseFloat(fs.paddingTop) || 0); fw = fw.parent; }} }} catch(_) {{}} return 'OK:' + (r.x + ox) + ',' + (r.y + oy) + ',' + r.width + ',' + r.height + ',' + (cx + ox) + ',' + (cy + oy);",
            .{ vis_js, dis_js, scroll_js, opts.position_x, opts.position_y, hit_js },
        ) catch return PlaywrightError.BufferTooSmall;
        let probe_noscroll_buf: [4096]u8 = undefined;
        const probe_noscroll_js = std.fmt.bufPrint(
            &probe_noscroll_buf,
            "if (!el || !el.isConnected) return 'DETACHED'; {s} {s} const r = el.getBoundingClientRect(); const px = {d:.2}; const py = {d:.2}; const cx = px >= 0 ? (r.left + px) : (r.left + r.width / 2); const cy = py >= 0 ? (r.top + py) : (r.top + r.height / 2); {s} let ox = 0, oy = 0, fw = window; try {{ while (fw && fw !== fw.parent && fw.frameElement) {{ const fr = fw.frameElement.getBoundingClientRect(); const fs = fw.parent.getComputedStyle(fw.frameElement); ox += fr.left + (parseFloat(fs.borderLeftWidth) || 0) + (parseFloat(fs.paddingLeft) || 0); oy += fr.top + (parseFloat(fs.borderTopWidth) || 0) + (parseFloat(fs.paddingTop) || 0); fw = fw.parent; }} }} catch(_) {{}} return 'OK:' + (r.x + ox) + ',' + (r.y + oy) + ',' + r.width + ',' + r.height + ',' + (cx + ox) + ',' + (cy + oy);",
            .{ vis_js, dis_js, opts.position_x, opts.position_y, hit_js },
        ) catch return PlaywrightError.BufferTooSmall;

        const need_stable: bool = !opts.force && opts.timeout_ms > 0 && _.endpoint.transport_fn != null && _.endpoint.total_received > 0;
        let has_prev_box: bool = false;
        let prev_box = ElementBox{};
        const start_ms: u64 = monotonicNowMs();
        const timeout_u64: u64 = opts.timeout_ms as u64;
        let attempts: u32 = 0;
        while (true) {
            attempts += 1;
            const active_probe = if (has_prev_box) probe_noscroll_js else probe_js;
            const res = _.evalSelectorAction(active_probe)?;
            report.attempts = attempts;
            const now_ms: u64 = monotonicNowMs();
            const elapsed_ms: u64 = if (now_ms >= start_ms) (now_ms - start_ms) else 0;
            if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
                if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                    if (std.mem.startsWith(u8, val, "OK:")) {
                        const nums = val[3..];
                        let parts: [6]f64 = .{ 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
                        let idx: usize = 0;
                        let start: usize = 0;
                        let i: usize = 0;
                        while (i <= nums.len && idx < 6) : (i += 1) {
                            if (i == nums.len || nums[i] == ',') {
                                parts[idx] = std.fmt.parseFloat(f64, nums[start..i]) catch 0.0;
                                idx += 1;
                                start = i + 1;
                            }
                        }
                        const cur_box = ElementBox{
                            x: parts[0],
                            y: parts[1],
                            width: parts[2],
                            height: parts[3],
                        };
                        if (need_stable && (!has_prev_box || !prev_box.equals(cur_box))) {
                            prev_box = cur_box;
                            has_prev_box = true;
                            report.box = cur_box;
                            if (elapsed_ms >= timeout_u64) {
                                report.state = ActionabilityState.Timeout;
                                report.error_message = "Element is not stable (animating)";
                                return report;
                            }
                            const rem_u64: u64 = timeout_u64 - elapsed_ms;
                            const step: u32 = if (rem_u64 < 20) (rem_u64 as u32) else 20;
                            sleepMs(step);
                            continue;
                        }
                        report.box = cur_box;
                        report.scrolled = opts.scroll_into_view && !opts.force;
                        report.hit_target_ok = true;
                        report.state = ActionabilityState.Done;
                        return report;
                    }
                    has_prev_box = false;
                    if (elapsed_ms >= timeout_u64 || _.endpoint.transport_fn == null) {
                        if (std.mem.eql(u8, val, "DETACHED")) {
                            report.state = ActionabilityState.NotConnected;
                            report.error_message = "Element is not attached to the DOM";
                        } else if (std.mem.eql(u8, val, "DISABLED")) {
                            report.state = ActionabilityState.Timeout;
                            report.error_message = "Element is disabled";
                        } else if (std.mem.eql(u8, val, "OBSCURED")) {
                            report.state = ActionabilityState.Timeout;
                            report.error_message = "Element is obscured by another element";
                        } else {
                            report.state = ActionabilityState.Timeout;
                            report.error_message = "Element is not visible";
                        }
                        return report;
                    }
                    const rem_u64: u64 = timeout_u64 - elapsed_ms;
                    const step: u32 = if (rem_u64 < 25) (rem_u64 as u32) else 25;
                    sleepMs(step);
                    continue;
                }
            }
            report.scrolled = opts.scroll_into_view && !opts.force;
            report.hit_target_ok = true;
            report.state = ActionabilityState.Done;
            return report;
        }
    }

    pub fn click(): void!PlaywrightError {
        const _rep = _.clickWithOptions(ActionabilityOptions{ timeout_ms: _.default_timeout_ms })?;
        * = _rep;
    }

    pub fn fill(value: []const u8): void!PlaywrightError {
        return _.fillWithOptions(value, StrictOptions{});
    }

    pub fn fillWithOptions(value: []const u8, opts: StrictOptions): void!PlaywrightError {
        if (opts.strict) {
            _.enforceStrict()?;
        }
        let escaped_buf: [2048]u8 = undefined;
        const escaped_val = escapeJsSingleQuoted(value, &escaped_buf)?;
        let action_buf: [3072]u8 = undefined;
        const action = std.fmt.bufPrint(
            &action_buf,
            "if (el && el.nodeType === 1 && el.tagName === 'LABEL') {{ el = el.control || (el.getAttribute('for') ? ((el.getRootNode && el.getRootNode().getElementById ? el.getRootNode().getElementById(el.getAttribute('for')) : null) || document.getElementById(el.getAttribute('for'))) : null) || el.querySelector('input,textarea,[contenteditable]') || el; }} if (!el) return 'ERR:NOT_FOUND'; const val = '{s}'; const tag = (el.tagName || '').toUpperCase(); if (el.isContentEditable) {{ el.textContent = val; el.dispatchEvent(new Event('input', {{bubbles:true}})); return 'OK'; }} if (tag !== 'INPUT' && tag !== 'TEXTAREA') return 'ERR:NOT_EDITABLE'; if (el.disabled || el.readOnly) return 'ERR:DISABLED_OR_READONLY'; if (tag === 'INPUT') {{ const t = (el.type || 'text').toLowerCase(); if (t === 'checkbox' || t === 'radio' || t === 'file' || t === 'button' || t === 'submit' || t === 'reset' || t === 'image' || t === 'hidden') return 'ERR:UNSUPPORTED_TYPE'; if (t === 'number') {{ if (val !== '' && isNaN(Number(val))) return 'ERR:INVALID_NUMBER'; }} else if (t === 'range') {{ const n = Number(val); if (val === '' || isNaN(n)) return 'ERR:INVALID_RANGE'; const mn = el.min !== '' ? Number(el.min) : 0; const mx = el.max !== '' ? Number(el.max) : 100; if ((!isNaN(mn) && n < mn) || (!isNaN(mx) && n > mx)) return 'ERR:INVALID_RANGE'; }} else if (t === 'color') {{ if (!/^#[0-9a-fA-F]{{6}}$/.test(val)) return 'ERR:INVALID_COLOR'; }} }} el.value = val; el.dispatchEvent(new Event('input', {{bubbles:true}})); el.dispatchEvent(new Event('change', {{bubbles:true}})); return 'OK';",
            .{escaped_val},
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.evalSelectorAction(action)?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                if (std.mem.eql(u8, val, "ERR:NOT_FOUND")) return PlaywrightError.TargetNotFound;
                if (std.mem.startsWith(u8, val, "ERR:")) return PlaywrightError.ProtocolError;
            }
        }
    }

    fn dispatchKey(event_type: []const u8, key: []const u8, code: []const u8, text: []const u8, modifiers: i32): void!PlaywrightError {
        let key_esc_buf: [64]u8 = undefined;
        let text_esc_buf: [64]u8 = undefined;
        const safe_key = escapeJsonStr(key, &key_esc_buf);
        const safe_text = escapeJsonStr(text, &text_esc_buf);
        let params_buf: [512]u8 = undefined;
        let frame_buf: [1024]u8 = undefined;
        const req = InputDomain.dispatchKeyEvent(
            _.endpoint.next_id,
            _.session_id,
            InputKeyEventParams{
                event_type: event_type,
                key: safe_key,
                code: code,
                text: safe_text,
                modifiers: modifiers,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        const resp = _.endpoint.takeResponse(cmd_id);
        * = resp;
    }

    pub fn press(key: []const u8): void!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        if (_.selector_len > 0) {
            * = _.evalSelectorAction("if (el && el.focus) el.focus(); return true;")?;
        }

        let mods: [4]ModifierSpec = undefined;
        let mod_count: usize = 0;
        let rest: []const u8 = key;
        while (rest.len > 1) {
            if (plus_idx := std.mem.indexOfScalar(u8, rest, '+')) {
                if (plus_idx == 0 || plus_idx + 1 >= rest.len) break;
                const tok = rest[0..plus_idx];
                if (spec := parseModifierToken(tok)) {
                    if (mod_count < 4) {
                        mods[mod_count] = spec;
                        mod_count += 1;
                    }
                    rest = rest[plus_idx + 1 ..];
                    continue;
                }
            }
            break;
        }

        let has_shift: bool = false;
        let mi: usize = 0;
        while (mi < mod_count) : (mi += 1) {
            if (mods[mi].bit == 8) has_shift = true;
        }

        if (USKeyboardLayout.get(rest) == null) {
            return PlaywrightError.ProtocolError;
        }

        let active_mods: i32 = 0;
        mi = 0;
        while (mi < mod_count) : (mi += 1) {
            active_mods = active_mods | mods[mi].bit;
            _.dispatchKey("keyDown", mods[mi].key, mods[mi].code, "", active_mods)?;
        }

        const resolved = USKeyboardLayout.resolve(rest, has_shift);
        _.dispatchKey("keyDown", resolved.key, resolved.code, resolved.text, active_mods)?;
        _.dispatchKey("keyUp", resolved.key, resolved.code, "", active_mods)?;

        while (mod_count > 0) {
            mod_count -= 1;
            active_mods = active_mods & (~mods[mod_count].bit);
            _.dispatchKey("keyUp", mods[mod_count].key, mods[mod_count].code, "", active_mods)?;
        }
    }

    pub fn pressSequentially(text: []const u8): void!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        if (_.selector_len > 0) {
            * = _.evalSelectorAction("if (el && el.focus) el.focus(); return true;")?;
        }
        let i: usize = 0;
        while (i < text.len) : (i += 1) {
            const ch_slice = text[i .. i + 1];
            const b = text[i];
            const is_upper = b >= 'A' && b <= 'Z';
            const resolved = USKeyboardLayout.resolve(ch_slice, is_upper);
            const send_text = if (resolved.text.len > 0) resolved.text else ch_slice;
            const mods: i32 = if (is_upper) 8 else 0;
            _.dispatchKey("keyDown", resolved.key, resolved.code, send_text, mods)?;
            _.dispatchKey("keyUp", resolved.key, resolved.code, "", mods)?;
        }
    }

    pub fn typeText(text: []const u8): void!PlaywrightError {
        return _.pressSequentially(text);
    }

    pub fn type_(text: []const u8): void!PlaywrightError {
        return _.pressSequentially(text);
    }

    pub fn check(): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        * = _.evalSelectorAction("if (el && el.nodeType === 1 && el.tagName === 'LABEL') { el = el.control || ((() => { const fid = el.getAttribute('for'); if (!fid) return null; const rt = el.getRootNode ? el.getRootNode() : document; return (rt && rt.getElementById ? rt.getElementById(fid) : null) || document.getElementById(fid); })()) || el.querySelector('input,select,textarea,button') || el; } if (!el) return false; if (!el.checked) el.click(); return true;")?;
    }

    pub fn uncheck(): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        * = _.evalSelectorAction("if (el && el.nodeType === 1 && el.tagName === 'LABEL') { el = el.control || ((() => { const fid = el.getAttribute('for'); if (!fid) return null; const rt = el.getRootNode ? el.getRootNode() : document; return (rt && rt.getElementById ? rt.getElementById(fid) : null) || document.getElementById(fid); })()) || el.querySelector('input,select,textarea,button') || el; } if (!el) return false; if (el.checked) el.click(); return true;")?;
    }

    pub fn setChecked(checked: bool): void!PlaywrightError {
        if (checked) {
            return _.check();
        }
        return _.uncheck();
    }

    pub fn selectText(): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        * = _.evalSelectorAction("if (!el) return false; if (typeof el.select === 'function') { el.select(); return true; } const r = document.createRange(); r.selectNodeContents(el); const s = window.getSelection(); s.removeAllRanges(); s.addRange(r); return true;")?;
    }

    pub fn dragTo(target: Locator): void!PlaywrightError {
        return _.dropWithOptions(target, DropOptions{});
    }

    pub fn drop(target: Locator): void!PlaywrightError {
        return _.dropWithOptions(target, DropOptions{});
    }

    pub fn dropWithOptions(target: Locator, opts: DropOptions): void!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const src_sel = _.selector();
        const tgt_sel = target.selector();
        if (tgt_sel.len == 0) return PlaywrightError.InvalidSelector;
        const has_payload = opts.files.len > 0 || opts.data.len > 0;
        if (!has_payload && (src_sel.len == 0 || std.mem.eql(u8, src_sel, tgt_sel))) {
            return PlaywrightError.ProtocolError;
        }

        const alloc = std.heap.page_allocator;
        let js = OwnedBytes.init(alloc);

        let src_expr_buf: [4096]u8 = undefined;
        let tgt_expr_buf: [4096]u8 = undefined;
        const tgt_expr = SelectorCompiler.toJsQueryExpression(tgt_sel, "return el;", &tgt_expr_buf)?;

        js.appendSlice("(() => { const t = ") catch return PlaywrightError.OutOfMemory;
        js.appendSlice(tgt_expr) catch return PlaywrightError.OutOfMemory;
        js.appendSlice("; if (!t) throw new Error('Target element not found'); ") catch return PlaywrightError.OutOfMemory;

        if (src_sel.len > 0) {
            const src_expr = SelectorCompiler.toJsQueryExpression(src_sel, "return el;", &src_expr_buf)?;
            js.appendSlice("const s = ") catch return PlaywrightError.OutOfMemory;
            js.appendSlice(src_expr) catch return PlaywrightError.OutOfMemory;
            js.appendSlice("; ") catch return PlaywrightError.OutOfMemory;
        } else {
            js.appendSlice("const s = null; ") catch return PlaywrightError.OutOfMemory;
        }

        js.appendSlice("const dt = new DataTransfer(); ") catch return PlaywrightError.OutOfMemory;
        if (opts.data.len > 0) {
            let dt_esc_buf: [256]u8 = undefined;
            let data_esc_buf: [2048]u8 = undefined;
            const dt_type = if (opts.data_type.len > 0) opts.data_type else "text/plain";
            const esc_type = escapeJsSingleQuoted(dt_type, &dt_esc_buf)?;
            const esc_data = escapeJsSingleQuoted(opts.data, &data_esc_buf)?;
            js.appendSlice("dt.setData('") catch return PlaywrightError.OutOfMemory;
            js.appendSlice(esc_type) catch return PlaywrightError.OutOfMemory;
            js.appendSlice("','") catch return PlaywrightError.OutOfMemory;
            js.appendSlice(esc_data) catch return PlaywrightError.OutOfMemory;
            js.appendSlice("'); ") catch return PlaywrightError.OutOfMemory;
        }
        for (fpath of opts.files) {
            const base_name = if (slash := std.mem.lastIndexOfScalar(u8, fpath, '/')) fpath[slash + 1 ..] else fpath;
            let name_esc_buf: [256]u8 = undefined;
            const esc_name = escapeJsSingleQuoted(base_name, &name_esc_buf)?;
            if (exists(fpath)) {
                const fb = readFileSync(fpath);
                const enc_len = std.base64.standard.Encoder.calcSize(fb.len);
                const b64_buf = unsafe { alloc.alloc(u8, enc_len) } catch return PlaywrightError.OutOfMemory;
                defer { unsafe { alloc.free(b64_buf); } }
                const b64 = std.base64.standard.Encoder.encode(b64_buf, fb);
                js.appendSlice("{ const bin = atob('") catch return PlaywrightError.OutOfMemory;
                js.appendSlice(b64) catch return PlaywrightError.OutOfMemory;
                js.appendSlice("'); const arr = new Uint8Array(bin.length); for (let i = 0; i < bin.length; i++) arr[i] = bin.charCodeAt(i); dt.items.add(new File([arr], '") catch return PlaywrightError.OutOfMemory;
                js.appendSlice(esc_name) catch return PlaywrightError.OutOfMemory;
                js.appendSlice("', { type: 'application/octet-stream' })); } ") catch return PlaywrightError.OutOfMemory;
            } else {
                js.appendSlice("dt.items.add(new File([''], '") catch return PlaywrightError.OutOfMemory;
                js.appendSlice(esc_name) catch return PlaywrightError.OutOfMemory;
                js.appendSlice("', { type: 'application/octet-stream' })); ") catch return PlaywrightError.OutOfMemory;
            }
        }
        if (has_payload) {
            js.appendSlice("if (s && s !== t) s.dispatchEvent(new DragEvent('dragstart', {bubbles:true,cancelable:true,dataTransfer:dt})); t.dispatchEvent(new DragEvent('dragenter', {bubbles:true,cancelable:true,dataTransfer:dt})); const overEv = new DragEvent('dragover', {bubbles:true,cancelable:true,dataTransfer:dt}); const overCanceled = !t.dispatchEvent(overEv) || overEv.defaultPrevented; const dropEv = new DragEvent('drop', {bubbles:true,cancelable:true,dataTransfer:dt}); const dropCanceled = overCanceled ? (!t.dispatchEvent(dropEv) || dropEv.defaultPrevented) : false; if (s && s !== t) s.dispatchEvent(new DragEvent('dragend', {bubbles:true,cancelable:true,dataTransfer:dt})); if (!overCanceled && !dropCanceled) throw new Error('Target element did not accept drop'); return true; })()") catch return PlaywrightError.OutOfMemory;
        } else {
            js.appendSlice("if (s) s.dispatchEvent(new DragEvent('dragstart', {bubbles:true,cancelable:true,dataTransfer:dt})); t.dispatchEvent(new DragEvent('dragenter', {bubbles:true,cancelable:true,dataTransfer:dt})); t.dispatchEvent(new DragEvent('dragover', {bubbles:true,cancelable:true,dataTransfer:dt})); t.dispatchEvent(new DragEvent('drop', {bubbles:true,cancelable:true,dataTransfer:dt})); if (s) s.dispatchEvent(new DragEvent('dragend', {bubbles:true,cancelable:true,dataTransfer:dt})); return true; })()") catch return PlaywrightError.OutOfMemory;
        }

        const dyn_params = unsafe { alloc.alloc(u8, js.items.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(dyn_params); } }
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                context_id: _.resolveContextId()?,
                expression: js.items,
                return_by_value: true,
                await_promise: true,
                user_gesture: true,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const fbuf = unsafe { alloc.alloc(u8, req.params_json.len + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(fbuf); } }
        const cid = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, fbuf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cid)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
        }
    }

    pub fn setInputFiles(files: []const []const u8): void!PlaywrightError {
        if (_.selector_len == 0) return PlaywrightError.InvalidSelector;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;

        const alloc = std.heap.page_allocator;
        let js_buf: [8192]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(
            _.selector(),
            "if (!el) return null; if (el.tagName === 'INPUT' && el.type === 'file') return el; if (el.tagName === 'LABEL') { if (el.control && el.control.tagName === 'INPUT' && el.control.type === 'file') return el.control; const inp = el.querySelector('input[type=file]'); if (inp) return inp; } return el;",
            &js_buf,
        )?;

        const dyn_params = unsafe { alloc.alloc(u8, expr.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(dyn_params); } }
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                context_id: _.resolveContextId()?,
                expression: expr,
                return_by_value: false,
                await_promise: true,
                user_gesture: true,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const fbuf = unsafe { alloc.alloc(u8, req.params_json.len + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(fbuf); } }

        const eval_cid = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, fbuf) catch return PlaywrightError.ProtocolError;
        let oid_buf: [256]u8 = undefined;
        let oid_len: usize = 0;
        if (resp := _.endpoint.takeResponse(eval_cid)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                if (oid := CdpFrameScanner.extractTopLevelField(result_obj, "objectId", true)) {
                    const n = if (oid.len <= oid_buf.len) oid.len else oid_buf.len;
                    @memcpy(oid_buf[0..n], oid[0..n]);
                    oid_len = n;
                }
            }
        }
        if (oid_len == 0) return PlaywrightError.TargetNotFound;
        const oid = oid_buf[0..oid_len];

        let desc_params_buf: [512]u8 = undefined;
        const desc_params = std.fmt.bufPrint(&desc_params_buf, "{{\"objectId\":\"{s}\",\"depth\":0}}", .{oid}) catch return PlaywrightError.BufferTooSmall;
        let desc_fbuf: [768]u8 = undefined;
        let backend_id: i64 = 0;
        if (desc_cid := _.endpoint.sendCommand(_.session_id, "DOM.describeNode", desc_params, &desc_fbuf) catch null) {
            if (desc_resp := _.endpoint.takeResponse(desc_cid)) {
                if (!desc_resp.is_error) {
                    if (node_obj := CdpFrameScanner.extractTopLevelField(desc_resp.result_json, "node", false)) {
                        if (bid_raw := CdpFrameScanner.extractTopLevelField(node_obj, "backendNodeId", false)) {
                            if (bid := CdpFrameScanner.parseFastI64(bid_raw)) {
                                backend_id = bid;
                            }
                        }
                    }
                }
            }
        }

        let set_params = OwnedBytes.init(alloc);
        let head_buf: [128]u8 = undefined;
        const head = if (backend_id != 0)
            (std.fmt.bufPrint(&head_buf, "{{\"backendNodeId\":{d},\"files\":[", .{backend_id}) catch return PlaywrightError.BufferTooSmall)
        else
            (std.fmt.bufPrint(&head_buf, "{{\"objectId\":\"{s}\",\"files\":[", .{oid}) catch return PlaywrightError.BufferTooSmall);
        set_params.appendSlice(head) catch return PlaywrightError.OutOfMemory;
        let fi: usize = 0;
        while (fi < files.len) : (fi += 1) {
            if (fi > 0) set_params.appendByte(',') catch return PlaywrightError.OutOfMemory;
            let esc_buf: [1024]u8 = undefined;
            const esc_f = escapeJsonStr(files[fi], &esc_buf);
            set_params.appendByte('"') catch return PlaywrightError.OutOfMemory;
            set_params.appendSlice(esc_f) catch return PlaywrightError.OutOfMemory;
            set_params.appendByte('"') catch return PlaywrightError.OutOfMemory;
        }
        set_params.appendSlice("]}") catch return PlaywrightError.OutOfMemory;

        const set_fbuf = unsafe { alloc.alloc(u8, set_params.items.len + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(set_fbuf); } }
        const set_cid = _.endpoint.sendCommand(_.session_id, "DOM.setFileInputFiles", set_params.items, set_fbuf) catch return PlaywrightError.ProtocolError;
        let set_err = false;
        if (set_resp := _.endpoint.takeResponse(set_cid)) {
            if (set_resp.is_error) set_err = true;
        }

        let rel_params_buf: [512]u8 = undefined;
        if (rel_params := std.fmt.bufPrint(&rel_params_buf, "{{\"objectId\":\"{s}\"}}", .{oid}) catch null) {
            let rel_fbuf: [768]u8 = undefined;
            if (rel_cid := _.endpoint.sendCommand(_.session_id, "Runtime.releaseObject", rel_params, &rel_fbuf) catch null) {
                const _rr = _.endpoint.takeResponse(rel_cid);
                * = _rr;
            }
        }
        if (set_err) return PlaywrightError.ProtocolError;
    }

    pub fn getByRole(role: []const u8, opts: ByRoleOptions): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileRole(role, opts, &buf) catch role;
        return _.locator(compiled);
    }

    pub fn getByText(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileText(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn getByLabel(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileLabel(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn getByPlaceholder(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compilePlaceholder(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn getByAltText(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileAltText(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn getByTitle(text: []const u8, exact: bool): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileTitle(text, exact, &buf) catch text;
        return _.locator(compiled);
    }

    pub fn getByTestId(test_id: []const u8): Locator {
        let buf: [512]u8 = undefined;
        const compiled = SelectorCompiler.compileTestId(test_id, &buf) catch test_id;
        return _.locator(compiled);
    }

    pub fn contentFrame(): Locator {
        return _.locator("internal:control=enter-frame");
    }

    pub fn frameLocator(frame_sel: []const u8): Locator {
        return _.locator(frame_sel).locator("internal:control=enter-frame");
    }

    pub fn selectOption(value: []const u8): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        let escaped_buf: [512]u8 = undefined;
        const escaped_val = escapeJsSingleQuoted(value, &escaped_buf)?;
        let action_buf: [1024]u8 = undefined;
        const action = std.fmt.bufPrint(
            &action_buf,
            "if (el && el.nodeType === 1 && el.tagName === 'LABEL') {{ el = el.control || (el.getAttribute('for') ? ((el.getRootNode && el.getRootNode().getElementById ? el.getRootNode().getElementById(el.getAttribute('for')) : null) || document.getElementById(el.getAttribute('for'))) : null) || el.querySelector('select,input,textarea') || el; }} if (!el) return false; el.value = '{s}'; el.dispatchEvent(new Event('input', {{bubbles:true}})); el.dispatchEvent(new Event('change', {{bubbles:true}})); return true;",
            .{escaped_val},
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.evalSelectorAction(action)?;
        * = res;
    }

    pub fn selectOptions(values: []const []const u8): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        const alloc = std.heap.page_allocator;
        let js_buf = OwnedBytes.init(alloc);
        js_buf.appendSlice("if (el && el.nodeType === 1 && el.tagName === 'LABEL') { el = el.control || ((() => { const fid = el.getAttribute('for'); if (!fid) return null; const rt = el.getRootNode ? el.getRootNode() : document; return (rt && rt.getElementById ? rt.getElementById(fid) : null) || document.getElementById(fid); })()) || el.querySelector('select,input,textarea') || el; } if (!el || !el.options) return false; const wanted = new Set([") catch return PlaywrightError.OutOfMemory;
        let i: usize = 0;
        while (i < values.len) : (i += 1) {
            if (i > 0) js_buf.appendByte(',') catch return PlaywrightError.OutOfMemory;
            let esc_buf: [512]u8 = undefined;
            const esc = escapeJsSingleQuoted(values[i], &esc_buf)?;
            js_buf.appendByte('\'') catch return PlaywrightError.OutOfMemory;
            js_buf.appendSlice(esc) catch return PlaywrightError.OutOfMemory;
            js_buf.appendByte('\'') catch return PlaywrightError.OutOfMemory;
        }
        js_buf.appendSlice("]); for (const opt of el.options) { opt.selected = wanted.has(opt.value) || wanted.has(opt.label) || wanted.has((opt.textContent || '').trim()); } el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); return true;") catch return PlaywrightError.OutOfMemory;
        const res = _.evalSelectorAction(js_buf.items)?;
        * = res;
    }

    pub fn focus(): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Attached, timeout_ms: _.default_timeout_ms })?;
        * = _.evalSelectorAction("if (!el) return false; if (typeof el.focus === 'function') el.focus(); return true;")?;
    }

    pub fn isFocused(): bool!PlaywrightError {
        const res = _.evalSelectorAction("return Boolean(el && document.activeElement === el);")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
            return false;
        }
        return true;
    }

    pub fn hover(): void!PlaywrightError {
        return _.hoverWithOptions(ActionabilityOptions{ timeout_ms: _.default_timeout_ms });
    }

    pub fn hoverWithOptions(opts: ActionabilityOptions): void!PlaywrightError {
        const report = _.resolveActionPoint(opts, false)?;
        if (report.state != ActionabilityState.Done) {
            if (report.state == ActionabilityState.NotConnected) {
                return PlaywrightError.TargetNotFound;
            }
            return PlaywrightError.Timeout;
        }
        if (!opts.trial) {
            const cx = if (opts.position_x >= 0.0) report.box.x + opts.position_x else report.box.centerX();
            const cy = if (opts.position_y >= 0.0) report.box.y + opts.position_y else report.box.centerY();
            _.dispatchMouse("mouseMoved", cx, cy, "none", 0)?;
        }
    }

    pub fn dispatchEvent(event_type: []const u8, event_init_json: []const u8): void!PlaywrightError {
        return _.dispatchEventWithOptions(event_type, event_init_json, StrictOptions{});
    }

    pub fn dispatchEventWithOptions(
        event_type: []const u8,
        event_init_json: []const u8,
        opts: StrictOptions,
    ): void!PlaywrightError {
        if (opts.strict) {
            _.enforceStrict()?;
        }
        let action_buf: [512]u8 = undefined;
        const init_arg = if (event_init_json.len > 0) event_init_json else "{}";
        const action = std.fmt.bufPrint(
            &action_buf,
            "if (!el) return false; el.dispatchEvent(new CustomEvent('{s}', {s})); return true;",
            .{ event_type, init_arg },
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.evalSelectorAction(action)?;
        * = res;
    }

    pub fn textContent(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.textContentWithOptions(alloc, StrictOptions{});
    }

    pub fn textContentWithOptions(alloc: std.mem.Allocator, opts: StrictOptions): ([]u8)!PlaywrightError {
        if (opts.strict) {
            _.enforceStrict()?;
        }
        const res = _.evalSelectorAction("return el ? (el.textContent || '') : '';")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return unescapeJsonString(alloc, val);
            }
        }
        return unsafe { alloc.dupe(u8, "") } catch return PlaywrightError.OutOfMemory;
    }

    pub fn innerText(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        return _.innerTextWithOptions(alloc, StrictOptions{});
    }

    pub fn innerTextWithOptions(alloc: std.mem.Allocator, opts: StrictOptions): ([]u8)!PlaywrightError {
        if (opts.strict) {
            _.enforceStrict()?;
        }
        const res = _.evalSelectorAction("if (!el) throw new Error('Element not found'); if (typeof el.innerText !== 'string') throw new Error('Node is not an HTMLElement'); return el.innerText;")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return unescapeJsonString(alloc, val);
            }
        }
        return unsafe { alloc.dupe(u8, "") } catch return PlaywrightError.OutOfMemory;
    }

    pub fn getAttribute(alloc: std.mem.Allocator, name: []const u8): (([]u8)?)!PlaywrightError {
        return _.getAttributeWithOptions(alloc, name, StrictOptions{});
    }

    pub fn getAttributeWithOptions(
        alloc: std.mem.Allocator,
        name: []const u8,
        opts: StrictOptions,
    ): (([]u8)?)!PlaywrightError {
        if (opts.strict) {
            _.enforceStrict()?;
        }
        let escaped_buf: [256]u8 = undefined;
        const escaped_name = escapeJsSingleQuoted(name, &escaped_buf)?;
        let action_buf: [384]u8 = undefined;
        const action = std.fmt.bufPrint(
            &action_buf,
            "return el ? el.getAttribute('{s}') : null;",
            .{escaped_name},
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.evalSelectorAction(action)?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                if (std.mem.eql(u8, val, "null")) return null;
                const unesc = unescapeJsonString(alloc, val)?;
                return unesc;
            }
        }
        return null;
    }

    pub fn isVisible(): bool!PlaywrightError {
        return _.isVisibleWithStrict(true);
    }

    pub fn isVisibleWithStrict(strict: bool): bool!PlaywrightError {
        const js = if (strict)
            "if (__els.length > 1) return '__STRICT__:' + __els.length + ':' + __els.slice(0, 5).map((e, i) => (i + 1) + ') <' + (e.tagName || '').toLowerCase() + (e.id ? ' id=\"' + e.id + '\"' : '') + (e.className && typeof e.className === 'string' ? ' class=\"' + e.className + '\"' : '') + '>' + (e.textContent || '').replace(/\\s+/g, ' ').trim().slice(0, 40)).join('\\n    '); if (!el || !el.isConnected) return 'false'; const st = getComputedStyle(el); if (!st || st.visibility === 'hidden' || st.visibility === 'collapse' || st.display === 'none') return 'false'; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'DETAILS' && !p.open) { const fs = Array.from(p.children).find(c => c.tagName === 'SUMMARY'); if (!fs || (el !== fs && !fs.contains(el))) return 'false'; } } const rs = el.getClientRects(); for (let i = 0; i < rs.length; i++) { if (rs[i].width > 0 && rs[i].height > 0) return 'true'; } const br = el.getBoundingClientRect(); return (br.width > 0 && br.height > 0) ? 'true' : 'false';"
        else
            "if (!el || !el.isConnected) return 'false'; const st = getComputedStyle(el); if (!st || st.visibility === 'hidden' || st.visibility === 'collapse' || st.display === 'none') return 'false'; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'DETAILS' && !p.open) { const fs = Array.from(p.children).find(c => c.tagName === 'SUMMARY'); if (!fs || (el !== fs && !fs.contains(el))) return 'false'; } } const rs = el.getClientRects(); for (let i = 0; i < rs.length; i++) { if (rs[i].width > 0 && rs[i].height > 0) return 'true'; } const br = el.getBoundingClientRect(); return (br.width > 0 && br.height > 0) ? 'true' : 'false';";
        const res = _.evalSelectorAction(js)?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                if (std.mem.startsWith(u8, val, "__STRICT__:")) {
                    const rest = val[11..];
                    const colon = std.mem.indexOfScalar(u8, rest, ':') orelse rest.len;
                    const n_str = rest[0..colon];
                    const sum_raw = if (colon < rest.len) rest[colon + 1 ..] else "";
                    const alloc = std.heap.page_allocator;
                    const sum_unesc = unescapeJsonString(alloc, sum_raw) catch null;
                    defer if (s := sum_unesc) unsafe { alloc.free(s); }
                    const sum_str: []const u8 = sum_unesc orelse sum_raw;
                    const msg = std.fmt.bufPrint(
                        &g_last_strict_error_buf,
                        "strict mode violation: locator('{s}') resolved to {s} elements:\n    {s}",
                        .{ _.selector(), n_str, sum_str },
                    ) catch g_last_strict_error_buf[0..0];
                    g_last_strict_error_len = msg.len;
                    return PlaywrightError.ProtocolError;
                }
                return std.mem.eql(u8, val, "true");
            }
            return false;
        }
        return true;
    }

    pub fn isEnabled(): bool!PlaywrightError {
        const res = _.evalSelectorAction("if (el && el.nodeType === 1 && el.tagName === 'LABEL') { el = el.control || ((() => { const fid = el.getAttribute('for'); if (!fid) return null; const rt = el.getRootNode ? el.getRootNode() : document; return (rt && rt.getElementById ? rt.getElementById(fid) : null) || document.getElementById(fid); })()) || el.querySelector('input,select,textarea,button') || el; } if (!el) return false; if (el.disabled) return false; if (el.tagName === 'OPTION' && el.parentElement && el.parentElement.tagName === 'OPTGROUP' && el.parentElement.disabled) return false; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'FIELDSET' && p.disabled) { const fl = Array.from(p.children).find(c => c.tagName === 'LEGEND'); if (!fl || (el !== fl && !fl.contains(el))) return false; } } const er = ((el.getAttribute && el.getAttribute('role')) || '').toLowerCase(); const et = (el.tagName || '').toUpperCase(); const canAd = er ? /^(application|button|composite|gridcell|group|input|link|menuitem|scrollbar|separator|tab|checkbox|columnheader|combobox|grid|listbox|menu|menubar|menuitemcheckbox|menuitemradio|option|radio|radiogroup|row|rowheader|searchbox|select|slider|spinbutton|switch|tablist|textbox|toolbar|tree|treegrid|treeitem)$/.test(er) : (et === 'BUTTON' || et === 'INPUT' || et === 'SELECT' || et === 'TEXTAREA' || et === 'OPTION' || et === 'OPTGROUP' || et === 'FIELDSET' || (et === 'A' && el.hasAttribute && el.hasAttribute('href'))); if (canAd) { for (let p = el; p; p = p.parentElement || (p.getRootNode && p.getRootNode().host)) { if (p.getAttribute && p.getAttribute('aria-disabled') === 'true') return false; } } return true;")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
        }
        return true;
    }

    pub fn isHidden(): bool!PlaywrightError {
        const v = _.isVisible()?;
        return !v;
    }

    pub fn isDisabled(): bool!PlaywrightError {
        const res = _.evalSelectorAction("if (el && el.nodeType === 1 && el.tagName === 'LABEL') { el = el.control || ((() => { const fid = el.getAttribute('for'); if (!fid) return null; const rt = el.getRootNode ? el.getRootNode() : document; return (rt && rt.getElementById ? rt.getElementById(fid) : null) || document.getElementById(fid); })()) || el.querySelector('input,select,textarea,button') || el; } if (!el) return false; if (el.disabled) return true; if (el.tagName === 'OPTION' && el.parentElement && el.parentElement.tagName === 'OPTGROUP' && el.parentElement.disabled) return true; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'FIELDSET' && p.disabled) { const fl = Array.from(p.children).find(c => c.tagName === 'LEGEND'); if (!fl || (el !== fl && !fl.contains(el))) return true; } } const er = ((el.getAttribute && el.getAttribute('role')) || '').toLowerCase(); const et = (el.tagName || '').toUpperCase(); const canAd = er ? /^(application|button|composite|gridcell|group|input|link|menuitem|scrollbar|separator|tab|checkbox|columnheader|combobox|grid|listbox|menu|menubar|menuitemcheckbox|menuitemradio|option|radio|radiogroup|row|rowheader|searchbox|select|slider|spinbutton|switch|tablist|textbox|toolbar|tree|treegrid|treeitem)$/.test(er) : (et === 'BUTTON' || et === 'INPUT' || et === 'SELECT' || et === 'TEXTAREA' || et === 'OPTION' || et === 'OPTGROUP' || et === 'FIELDSET' || (et === 'A' && el.hasAttribute && el.hasAttribute('href'))); if (canAd) { for (let p = el; p; p = p.parentElement || (p.getRootNode && p.getRootNode().host)) { if (p.getAttribute && p.getAttribute('aria-disabled') === 'true') return true; } } return false;")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
            return false;
        }
        return true;
    }

    pub fn isEditable(): bool!PlaywrightError {
        const res = _.evalSelectorAction("if (el && el.nodeType === 1 && el.tagName === 'LABEL') { el = el.control || ((() => { const fid = el.getAttribute('for'); if (!fid) return null; const rt = el.getRootNode ? el.getRootNode() : document; return (rt && rt.getElementById ? rt.getElementById(fid) : null) || document.getElementById(fid); })()) || el.querySelector('input,select,textarea') || el; } if (!el || el.disabled || el.readOnly) return false; for (let p = el.parentElement; p; p = p.parentElement) { if (p.tagName === 'FIELDSET' && p.disabled) { const fl = Array.from(p.children).find(c => c.tagName === 'LEGEND'); if (!fl || (el !== fl && !fl.contains(el))) return false; } } for (let p = el; p; p = p.parentElement || (p.getRootNode && p.getRootNode().host)) { if (p.getAttribute && p.getAttribute('aria-disabled') === 'true') return false; } return Boolean(el.isContentEditable || el.tagName === 'INPUT' || el.tagName === 'TEXTAREA' || el.tagName === 'SELECT');")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
            return false;
        }
        return true;
    }

    pub fn isChecked(): bool!PlaywrightError {
        const res = _.evalSelectorAction("if (el && el.nodeType === 1 && el.tagName === 'LABEL') { el = el.control || ((() => { const fid = el.getAttribute('for'); if (!fid) return null; const rt = el.getRootNode ? el.getRootNode() : document; return (rt && rt.getElementById ? rt.getElementById(fid) : null) || document.getElementById(fid); })()) || el.querySelector('input,select,textarea,button') || el; } if (!el) return false; const role = (el.getAttribute && el.getAttribute('role') || '').toLowerCase(); if (role === 'checkbox' || role === 'radio' || role === 'switch' || role === 'menuitemcheckbox' || role === 'menuitemradio' || el.hasAttribute('aria-checked')) return el.getAttribute('aria-checked') === 'true'; return Boolean(el.checked);")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
            return false;
        }
        return true;
    }

    pub fn boundingBox(): (ElementBox?)!PlaywrightError {
        const res = _.evalSelectorAction("if (!el || !el.isConnected) return ''; const st = getComputedStyle(el); if (st.display === 'none') return ''; const r = el.getBoundingClientRect(); if (r.width === 0 && r.height === 0 && el.getClientRects().length === 0) return ''; return r.x + ',' + r.y + ',' + r.width + ',' + r.height;")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                if (val.len == 0) return null;
                let parts: [4]f64 = .{ 0.0, 0.0, 0.0, 0.0 };
                let idx: usize = 0;
                let start: usize = 0;
                let i: usize = 0;
                while (i <= val.len && idx < 4) : (i += 1) {
                    if (i == val.len || val[i] == ',') {
                        parts[idx] = std.fmt.parseFloat(f64, val[start..i]) catch 0.0;
                        idx += 1;
                        start = i + 1;
                    }
                }
                if (idx < 4) return null;
                return ElementBox{
                    x: parts[0],
                    y: parts[1],
                    width: parts[2],
                    height: parts[3],
                };
            }
        }
        return null;
    }

    pub fn screenshot(opts: ScreenshotOptions): ([]const u8)!PlaywrightError {
        let eh = _.elementHandle()?;
        defer eh.dispose() catch {};
        return eh.screenshot(opts);
    }

    pub fn dblclick(): void!PlaywrightError {
        const opts = ActionabilityOptions{ timeout_ms: _.default_timeout_ms };
        const report = _.resolveActionPoint(opts, true)?;
        if (report.state != ActionabilityState.Done) {
            if (report.state == ActionabilityState.NotConnected) {
                return PlaywrightError.TargetNotFound;
            }
            return PlaywrightError.Timeout;
        }
        const cx = report.box.centerX();
        const cy = report.box.centerY();
        _.dispatchMouse("mouseMoved", cx, cy, "none", 0)?;
        _.dispatchMouse("mousePressed", cx, cy, "left", 1)?;
        _.dispatchMouse("mouseReleased", cx, cy, "left", 1)?;
        _.dispatchMouse("mousePressed", cx, cy, "left", 2)?;
        _.dispatchMouse("mouseReleased", cx, cy, "left", 2)?;
    }

    pub fn innerHTML(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        const res = _.evalSelectorAction("return el ? (el.innerHTML || '') : '';")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return unescapeJsonString(alloc, val);
            }
        }
        return unsafe { alloc.dupe(u8, "") } catch return PlaywrightError.OutOfMemory;
    }

    pub fn inputValue(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        const res = _.evalSelectorAction("if (el && el.nodeType === 1 && el.tagName === 'LABEL') { el = el.control || ((() => { const fid = el.getAttribute('for'); if (!fid) return null; const rt = el.getRootNode ? el.getRootNode() : document; return (rt && rt.getElementById ? rt.getElementById(fid) : null) || document.getElementById(fid); })()) || el.querySelector('input,select,textarea') || el; } return el ? (el.value || '') : '';")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return unescapeJsonString(alloc, val);
            }
        }
        return unsafe { alloc.dupe(u8, "") } catch return PlaywrightError.OutOfMemory;
    }

    pub fn evaluate(alloc: std.mem.Allocator, fn_expr: []const u8): ([]u8)!PlaywrightError {
        _.enforceStrict()?;
        let action_buf = OwnedBytes.init(alloc);
        action_buf.appendSlice("return (async () => { if (!el) throw new Error('Element not found'); const __fn = (") catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice(fn_expr) catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice("); const __v = await (typeof __fn === 'function' ? __fn(el) : __fn); return typeof __v === 'string' ? __v : JSON.stringify(__v); })();") catch return PlaywrightError.OutOfMemory;
        const res = _.evalSelectorAction(action_buf.items)?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return unescapeJsonString(alloc, val);
            }
            if (raw_val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return unsafe { alloc.dupe(u8, raw_val) } catch return PlaywrightError.OutOfMemory;
            }
        }
        return unsafe { alloc.dupe(u8, "") } catch return PlaywrightError.OutOfMemory;
    }

    pub fn evaluateHandle(expr: []const u8): JSHandle!PlaywrightError {
        if (_.selector_len == 0) return PlaywrightError.InvalidSelector;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        _.enforceStrict()?;
        const alloc = std.heap.page_allocator;
        let action_buf = OwnedBytes.init(alloc);
        action_buf.appendSlice("return (async () => { if (!el) throw new Error('Element not found'); const __fn = (") catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice(expr) catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice("); return await (typeof __fn === 'function' ? __fn(el) : __fn); })();") catch return PlaywrightError.OutOfMemory;

        let js_buf: [8192]u8 = undefined;
        const full_expr = SelectorCompiler.toJsQueryExpression(_.selector(), action_buf.items, &js_buf)?;
        const dyn_params = unsafe { alloc.alloc(u8, full_expr.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(dyn_params); } }
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                context_id: _.resolveContextId()?,
                expression: full_expr,
                return_by_value: false,
                await_promise: true,
                user_gesture: true,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const fbuf = unsafe { alloc.alloc(u8, req.params_json.len + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(fbuf); } }
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, fbuf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                return JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, result_obj);
            }
        }
        return PlaywrightError.TargetNotFound;
    }

    pub fn waitForFunction(expr: []const u8, timeout_ms: u32): ([]const u8)!PlaywrightError {
        return _.waitForFunctionWithOptions(expr, WaitForFunctionOptions{ timeout_ms: timeout_ms });
    }

    pub fn waitForFunctionWithOptions(expr: []const u8, opts: WaitForFunctionOptions): ([]const u8)!PlaywrightError {
        if (sig := opts.signal) {
            if (sig.isAborted()) return PlaywrightError.Aborted;
        }
        if (_.selector_len == 0) return PlaywrightError.InvalidSelector;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const alloc = std.heap.page_allocator;
        let action_buf = OwnedBytes.init(alloc);
        if (opts.strict) {
            action_buf.appendSlice("return (async () => { if (__els.length > 1) return '__PW_STRICT_VIOLATION__'; if (!el) return '__PW_WAIT_FALSE__'; const __fn = (") catch return PlaywrightError.OutOfMemory;
        } else {
            action_buf.appendSlice("return (async () => { if (!el) return '__PW_WAIT_FALSE__'; const __fn = (") catch return PlaywrightError.OutOfMemory;
        }
        action_buf.appendSlice(expr) catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice("); const __v = await (typeof __fn === 'function' ? __fn(el) : __fn); if (!__v) return '__PW_WAIT_FALSE__'; return typeof __v === 'string' ? __v : JSON.stringify(__v); })();") catch return PlaywrightError.OutOfMemory;

        const poll_step: u32 = if (opts.polling_ms > 0) opts.polling_ms else 25;
        let elapsed_ms: u32 = 0;
        while (true) {
            if (sig := opts.signal) {
                if (sig.isAborted()) return PlaywrightError.Aborted;
            }
            const res = _.evalSelectorAction(action_buf.items)?;
            if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
                if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                    if (std.mem.eql(u8, val, "__PW_STRICT_VIOLATION__")) {
                        _.enforceStrict()?;
                        return PlaywrightError.ProtocolError;
                    }
                    if (!std.mem.eql(u8, val, "__PW_WAIT_FALSE__")) return val;
                } else if (raw_val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                    if (!std.mem.eql(u8, raw_val, "false") && !std.mem.eql(u8, raw_val, "null") && !std.mem.eql(u8, raw_val, "0")) {
                        return raw_val;
                    }
                }
            }
            if (sig := opts.signal) {
                if (sig.isAborted()) return PlaywrightError.Aborted;
            }
            if (elapsed_ms >= opts.timeout_ms || _.endpoint.transport_fn == null) {
                return PlaywrightError.Timeout;
            }
            const rem = opts.timeout_ms - elapsed_ms;
            const step: u32 = if (rem < poll_step) rem else poll_step;
            sleepMs(step);
            elapsed_ms += step;
        }
    }

    pub fn evaluateAll(alloc: std.mem.Allocator, fn_expr: []const u8): ([]u8)!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const sel = _.selector();
        if (sel.len == 0) return PlaywrightError.InvalidSelector;
        let action_buf = OwnedBytes.init(alloc);
        action_buf.appendSlice("return (async () => { const __fn = (") catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice(fn_expr) catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice("); const __v = await (typeof __fn === 'function' ? __fn(els) : __fn); return typeof __v === 'string' ? __v : JSON.stringify(__v); })();") catch return PlaywrightError.OutOfMemory;

        let js_buf: [8192]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryAllExpression(sel, action_buf.items, &js_buf)?;
        const dyn_params = unsafe { alloc.alloc(u8, expr.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(dyn_params); } }
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                context_id: _.resolveContextId()?,
                expression: expr,
                return_by_value: true,
                await_promise: true,
                user_gesture: true,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const fbuf = unsafe { alloc.alloc(u8, req.params_json.len + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(fbuf); } }
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, fbuf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                    const unesc = unescapeJsonString(alloc, val)?;
                    return unesc;
                }
                if (raw_val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                    return unsafe { alloc.dupe(u8, raw_val) } catch return PlaywrightError.OutOfMemory;
                }
            }
        }
        return unsafe { alloc.dupe(u8, "") } catch return PlaywrightError.OutOfMemory;
    }

    static fn splitUnitSep(alloc: std.mem.Allocator, raw: []const u8): ([][]u8)!PlaywrightError {
        let out = ManagedVec<[]u8>.init(alloc);
        if (raw.len == 0) return out.toOwnedSlice() catch return PlaywrightError.OutOfMemory;
        const sep = "<<CP_SEP>>";
        let start: usize = 0;
        while (start <= raw.len) {
            if (pos := std.mem.indexOfPos(u8, raw, start, sep)) {
                const seg = unsafe { alloc.dupe(u8, raw[start..pos]) } catch return PlaywrightError.OutOfMemory;
                out.push(seg) catch {
                    unsafe { alloc.free(seg); }
                    return PlaywrightError.OutOfMemory;
                };
                start = pos + sep.len;
            } else {
                const seg = unsafe { alloc.dupe(u8, raw[start..]) } catch return PlaywrightError.OutOfMemory;
                out.push(seg) catch {
                    unsafe { alloc.free(seg); }
                    return PlaywrightError.OutOfMemory;
                };
                break;
            }
        }
        return out.toOwnedSlice() catch return PlaywrightError.OutOfMemory;
    }

    pub fn allTextContents(alloc: std.mem.Allocator): ([][]u8)!PlaywrightError {
        const raw = _.evaluateAll(alloc, "els => els.map(e => e.textContent || '').join('<<CP_SEP>>')")?;
        defer { unsafe { alloc.free(raw); } }
        return Locator.splitUnitSep(alloc, raw);
    }

    pub fn allInnerTexts(alloc: std.mem.Allocator): ([][]u8)!PlaywrightError {
        const raw = _.evaluateAll(alloc, "els => els.map(e => e.innerText || '').join('<<CP_SEP>>')")?;
        defer { unsafe { alloc.free(raw); } }
        return Locator.splitUnitSep(alloc, raw);
    }

    pub fn count(): usize!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const sel = _.selector();
        if (sel.len == 0) return PlaywrightError.InvalidSelector;

        let js_buf: [8192]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryAllExpression(sel, "return els.length;", &js_buf)?;

        let params_buf: [12288]u8 = undefined;
        let frame_buf: [16384]u8 = undefined;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                context_id: _.resolveContextId()?,
                expression: expr,
                return_by_value: true,
                await_promise: true,
                user_gesture: true,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                    if (n := CdpFrameScanner.parseFastI64(val)) {
                        if (n >= 0) return n as usize;
                    }
                }
            }
        }
        return 0;
    }

    /// 16-lane SIMD scan checking if selector contains combinator or pseudo markers (`>`, `:`, `[`).
    pub static fn hasComplexSelectorSimd(sel: []const u8): bool {
        let i: usize = 0;
        const v_gt: LocVec16 = @splat('>');
        const v_colon: LocVec16 = @splat(':');
        const v_lbr: LocVec16 = @splat('[');
        while (i + 16 <= sel.len) : (i += 16) {
            const chunk: LocVec16 = sel[i..][0..16].*;
            const mask = (chunk == v_gt) | (chunk == v_colon) | (chunk == v_lbr);
            if (@reduce(.Or, mask)) return true;
        }
        while (i < sel.len) : (i += 1) {
            const b = sel[i];
            if (b == '>' || b == ':' || b == '[') return true;
        }
        return false;
    }

    pub fn checkActionability(
        checks: []const ActionabilityCheckKind,
        opts: ActionabilityOptions,
    ): ActionabilityReport!PlaywrightError {
        return ActionabilityEngine.waitForActionable(_.endpoint, _.session_id, _.selector(), checks, opts);
    }

    pub fn scrollIntoViewIfNeeded(): void!PlaywrightError {
        return _.scrollIntoViewIfNeededWithTimeout(_.default_timeout_ms);
    }

    pub fn scrollIntoViewIfNeededWithTimeout(timeout_ms: u32): void!PlaywrightError {
        let elapsed_ms: u32 = 0;
        while (true) {
            const res = _.evalSelectorAction("if (!el || !el.isConnected) return 'DETACHED'; for (let p = el; p; p = p.parentElement || (p.getRootNode && p.getRootNode().host)) { if (getComputedStyle(p).display === 'none') return 'HIDDEN'; } el.scrollIntoView({block:'center',inline:'center',behavior:'instant'}); return 'OK';")?;
            if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
                if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                    if (std.mem.eql(u8, val, "OK")) return;
                    if (elapsed_ms >= timeout_ms || _.endpoint.transport_fn == null) {
                        if (std.mem.eql(u8, val, "DETACHED")) return PlaywrightError.TargetNotFound;
                        return PlaywrightError.Timeout;
                    }
                    const rem = timeout_ms - elapsed_ms;
                    const step: u32 = if (rem < 25) rem else 25;
                    sleepMs(step);
                    elapsed_ms += step;
                    continue;
                }
            }
            return;
        }
    }

    pub fn elementHandle(): ElementHandle!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Attached, timeout_ms: _.default_timeout_ms })?;
        if (_.selector_len == 0) return PlaywrightError.InvalidSelector;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        let js_buf: [8192]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(_.selector(), "return el;", &js_buf)?;
        let params_buf: [12288]u8 = undefined;
        let frame_buf: [16384]u8 = undefined;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                context_id: _.resolveContextId()?,
                expression: expr,
                return_by_value: false,
                await_promise: true,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                const h = JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, result_obj);
                if (eh := h.asElement()) return eh;
            }
        }
        return PlaywrightError.TargetNotFound;
    }

    pub fn elementHandles(alloc: std.mem.Allocator): ([]ElementHandle)!PlaywrightError {
        if (_.selector_len == 0) return PlaywrightError.InvalidSelector;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        let js_buf: [8192]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryAllExpression(_.selector(), "return els;", &js_buf)?;
        let params_buf: [12288]u8 = undefined;
        let frame_buf: [16384]u8 = undefined;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                context_id: _.resolveContextId()?,
                expression: expr,
                return_by_value: false,
                await_promise: true,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                const arr_h = JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, result_obj);
                const props = arr_h.getProperties(alloc)?;
                defer {
                    for (p of props) {
                        unsafe { alloc.free(p.name); }
                    }
                    unsafe { alloc.free(props); }
                }
                let out = ManagedVec<ElementHandle>.init(alloc);
                for (p of props) {
                    if (child := p.value.asElement()) {
                        out.push(child) catch return PlaywrightError.OutOfMemory;
                    }
                }
                return out.toOwnedSlice() catch return PlaywrightError.OutOfMemory;
            }
        }
        return unsafe { alloc.alloc(ElementHandle, 0) } catch return PlaywrightError.OutOfMemory;
    }

    pub fn clickWithOptions(opts: ActionabilityOptions): ActionabilityReport!PlaywrightError {
        resetCallLog();
        let wait_msg_buf: [256]u8 = undefined;
        const wait_msg = std.fmt.bufPrint(&wait_msg_buf, "waiting for locator('{s}')", .{_.selector()}) catch "waiting for locator";
        recordCallLogLine(wait_msg);
        let report = _.resolveActionPoint(opts, true)?;
        report.appendCallLog(wait_msg);
        if (report.state != ActionabilityState.Done) {
            if (report.error_message.len > 0) {
                recordCallLogLine(report.error_message);
                report.appendCallLog(report.error_message);
            }
            if (report.state == ActionabilityState.NotConnected) {
                return PlaywrightError.TargetNotFound;
            }
            return PlaywrightError.Timeout;
        }
        if (!opts.trial) {
            recordCallLogLine("performing click action");
            report.appendCallLog("performing click action");
            if (opts.force || report.box.width > 0.0 || report.box.height > 0.0) {
                const cx = if (report.box.width > 0.0 || report.box.height > 0.0)
                    (if (opts.position_x >= 0.0) report.box.x + opts.position_x else report.box.centerX())
                else
                    (if (opts.position_x >= 0.0) opts.position_x else 0.0);
                const cy = if (report.box.width > 0.0 || report.box.height > 0.0)
                    (if (opts.position_y >= 0.0) report.box.y + opts.position_y else report.box.centerY())
                else
                    (if (opts.position_y >= 0.0) opts.position_y else 0.0);
                _.dispatchMouseWithTimeout("mouseMoved", cx, cy, "none", 0, opts.timeout_ms)?;
                _.dispatchMouseWithTimeout("mousePressed", cx, cy, "left", 1, opts.timeout_ms)?;
                _.dispatchMouseWithTimeout("mouseReleased", cx, cy, "left", 1, opts.timeout_ms)?;
            } else {
                * = _.evalSelectorAction("if (!el) return false; el.click(); return true;")?;
            }
            recordCallLogLine("click action done");
            report.appendCallLog("click action done");
            if (after_hook := opts.after_pointer_action_hook) {
                after_hook(opts.hook_ctx);
            }
            if (!opts.force) {
                recordCallLogLine("waiting for scheduled navigations to finish");
                report.appendCallLog("waiting for scheduled navigations to finish");
            }
        }
        return report;
    }

    pub fn ariaSnapshot(alloc: std.mem.Allocator): AriaSnapshot!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const sel = _.selector();
        if (sel.len == 0) return PlaywrightError.InvalidSelector;

        let js_buf: [6144]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(sel, "return el;", &js_buf)?;

        const dyn_params = unsafe { alloc.alloc(u8, expr.len * 6 + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(dyn_params); } }
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                context_id: _.resolveContextId()?,
                expression: expr,
                return_by_value: false,
                await_promise: true,
                user_gesture: false,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const fbuf = unsafe { alloc.alloc(u8, req.params_json.len + 256) } catch return PlaywrightError.OutOfMemory;
        defer { unsafe { alloc.free(fbuf); } }

        const eval_cid = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, fbuf) catch return PlaywrightError.ProtocolError;
        let oid_buf: [256]u8 = undefined;
        let oid_len: usize = 0;
        if (resp := _.endpoint.takeResponse(eval_cid)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                if (oid := CdpFrameScanner.extractTopLevelField(result_obj, "objectId", true)) {
                    const n = if (oid.len <= oid_buf.len) oid.len else oid_buf.len;
                    @memcpy(oid_buf[0..n], oid[0..n]);
                    oid_len = n;
                }
            }
        }
        if (oid_len == 0) return PlaywrightError.TargetNotFound;
        const oid = oid_buf[0..oid_len];

        let snap = AriaSnapshot.init(alloc);
        errdefer snap.deinit();

        // Step 1: Resolve backendNodeId via DOM.describeNode and extract full subtree from Accessibility.getFullAXTree
        let desc_params_buf: [512]u8 = undefined;
        const desc_params = std.fmt.bufPrint(&desc_params_buf, "{{\"objectId\":\"{s}\",\"depth\":0}}", .{oid}) catch return PlaywrightError.BufferTooSmall;
        let desc_fbuf: [768]u8 = undefined;
        let backend_id: i64 = 0;
        if (desc_cid := _.endpoint.sendCommand(_.session_id, "DOM.describeNode", desc_params, &desc_fbuf) catch null) {
            if (desc_resp := _.endpoint.takeResponse(desc_cid)) {
                if (!desc_resp.is_error) {
                    if (node_obj := CdpFrameScanner.extractTopLevelField(desc_resp.result_json, "node", false)) {
                        if (bid_raw := CdpFrameScanner.extractTopLevelField(node_obj, "backendNodeId", false)) {
                            if (bid := CdpFrameScanner.parseFastI64(bid_raw)) {
                                backend_id = bid;
                            }
                        }
                    }
                }
            }
        }

        if (backend_id != 0) {
            let ax_params_buf: [256]u8 = undefined;
            const ax_params: []const u8 = if (_.frame_id_len > 0)
                (std.fmt.bufPrint(&ax_params_buf, "{{\"frameId\":\"{s}\"}}", .{_.frame_id_buf[0.._.frame_id_len]}) catch "{}")
            else
                "{}";
            let ax_fbuf: [512]u8 = undefined;
            if (ax_cid := _.endpoint.sendCommand(_.session_id, "Accessibility.getFullAXTree", ax_params, &ax_fbuf) catch null) {
                if (ax_resp := _.endpoint.takeResponse(ax_cid)) {
                    if (!ax_resp.is_error) {
                        if (nodes_arr := CdpFrameScanner.extractTopLevelField(ax_resp.result_json, "nodes", false)) {
                            parseCdpAxNodesIntoSnapshot(alloc, &snap, nodes_arr, backend_id)?;
                        }
                    }
                }
            }
            // If element resides in a child frame reached via FrameLocator (enter-frame), probe child frameIds
            if (snap.count() == 0 && _.frame_id_len == 0 && std.mem.indexOf(u8, sel, "enter-frame") != null) {
                let ft_fbuf: [256]u8 = undefined;
                if (ft_cid := _.endpoint.sendCommand(_.session_id, "Page.getFrameTree", "{}", &ft_fbuf) catch null) {
                    if (ft_resp := _.endpoint.takeResponse(ft_cid)) {
                        if (!ft_resp.is_error) {
                            const ft_json = ft_resp.result_json;
                            let scan: usize = 0;
                            while (scan < ft_json.len && snap.count() == 0) {
                                const id_key = std.mem.indexOfPos(u8, ft_json, scan, "\"id\":\"") orelse break;
                                const v_start = id_key + 6;
                                const v_end = std.mem.indexOfScalarPos(u8, ft_json, v_start, '"') orelse break;
                                scan = v_end + 1;
                                const cand_fid = ft_json[v_start..v_end];
                                if (cand_fid.len == 0) continue;
                                let c_pbuf: [256]u8 = undefined;
                                const c_params = std.fmt.bufPrint(&c_pbuf, "{{\"frameId\":\"{s}\"}}", .{cand_fid}) catch continue;
                                let c_fbuf: [512]u8 = undefined;
                                if (c_cid := _.endpoint.sendCommand(_.session_id, "Accessibility.getFullAXTree", c_params, &c_fbuf) catch null) {
                                    if (c_resp := _.endpoint.takeResponse(c_cid)) {
                                        if (!c_resp.is_error) {
                                            if (c_nodes := CdpFrameScanner.extractTopLevelField(c_resp.result_json, "nodes", false)) {
                                                parseCdpAxNodesIntoSnapshot(alloc, &snap, c_nodes, backend_id)?;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // Step 2: Fallback to Accessibility.getPartialAXTree if subtree lookup yielded no nodes
        if (snap.count() == 0) {
            let part_params_buf: [512]u8 = undefined;
            const part_params = std.fmt.bufPrint(&part_params_buf, "{{\"objectId\":\"{s}\",\"fetchRelatives\":false}}", .{oid}) catch return PlaywrightError.BufferTooSmall;
            let part_fbuf: [768]u8 = undefined;
            if (part_cid := _.endpoint.sendCommand(_.session_id, "Accessibility.getPartialAXTree", part_params, &part_fbuf) catch null) {
                if (part_resp := _.endpoint.takeResponse(part_cid)) {
                    if (!part_resp.is_error) {
                        if (nodes_arr := CdpFrameScanner.extractTopLevelField(part_resp.result_json, "nodes", false)) {
                            parseCdpAxNodesIntoSnapshot(alloc, &snap, nodes_arr, 0)?;
                        }
                    }
                }
            }
        }

        // Release temporary RemoteObject
        let rel_params_buf: [512]u8 = undefined;
        if (rel_params := std.fmt.bufPrint(&rel_params_buf, "{{\"objectId\":\"{s}\"}}", .{oid}) catch null) {
            let rel_fbuf: [768]u8 = undefined;
            if (rel_cid := _.endpoint.sendCommand(_.session_id, "Runtime.releaseObject", rel_params, &rel_fbuf) catch null) {
                const _rr = _.endpoint.takeResponse(rel_cid);
                * = _rr;
            }
        }

        return snap;
    }

    pub fn ariaSnapshotWithOptions(alloc: std.mem.Allocator, opts: AriaSnapshotOptions): ([]u8)!PlaywrightError {
        let snap = _.ariaSnapshot(alloc)?;
        defer snap.deinit();
        return formatAriaSnapshotWithOptions(alloc, &snap, opts, null);
    }
}

/// Web-First auto-retrying assertions for Playwright Locators (`expect(locator)`).
pub struct LocatorAssertions {
    pub locator: Locator = .{},
    pub negated: bool = false,
    pub timeout_ms: u32 = 5000,

    pub static fn init(loc: Locator): LocatorAssertions {
        return LocatorAssertions{
            locator: loc,
            negated: false,
            timeout_ms: if (loc.default_timeout_ms > 0 && loc.default_timeout_ms < 5000) loc.default_timeout_ms else 5000,
        };
    }

    pub fn not(): LocatorAssertions {
        return LocatorAssertions{
            locator: _.locator,
            negated: !_.negated,
            timeout_ms: _.timeout_ms,
        };
    }

    pub fn withTimeout(ms: u32): LocatorAssertions {
        return LocatorAssertions{
            locator: _.locator,
            negated: _.negated,
            timeout_ms: ms,
        };
    }

    fn matchesGoal(actual: bool): bool {
        return if (_.negated) !actual else actual;
    }

    pub fn toBeVisible(): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const v = _.locator.isVisible() catch false;
            if (_.matchesGoal(v)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toBeHidden(): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const h = _.locator.isHidden() catch true;
            if (_.matchesGoal(h)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toBeAttached(): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const cnt = _.locator.count() catch 0;
            if (_.matchesGoal(cnt > 0)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toBeEnabled(): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const en = _.locator.isEnabled() catch false;
            if (_.matchesGoal(en)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toBeDisabled(): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const dis = _.locator.isDisabled() catch false;
            if (_.matchesGoal(dis)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toBeEditable(): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const ed = _.locator.isEditable() catch false;
            if (_.matchesGoal(ed)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toBeChecked(): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const chk = _.locator.isChecked() catch false;
            if (_.matchesGoal(chk)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toBeFocused(): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const foc = _.locator.isFocused() catch false;
            if (_.matchesGoal(foc)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toHaveCount(expected: usize): void!PlaywrightError {
        let elapsed: u32 = 0;
        while (true) {
            const cnt = _.locator.count() catch 0;
            if (_.matchesGoal(cnt == expected)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toHaveText(expected: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let elapsed: u32 = 0;
        while (true) {
            let eq = false;
            if (txt := _.locator.textContent(alloc) catch null) {
                eq = std.mem.eql(u8, std.mem.trim(u8, txt, " \t\r\n"), std.mem.trim(u8, expected, " \t\r\n"));
                unsafe { alloc.free(txt); }
            }
            if (_.matchesGoal(eq)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toContainText(substr: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let elapsed: u32 = 0;
        while (true) {
            let has = false;
            if (txt := _.locator.textContent(alloc) catch null) {
                has = std.mem.indexOf(u8, txt, substr) != null;
                unsafe { alloc.free(txt); }
            }
            if (_.matchesGoal(has)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toHaveValue(expected: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let elapsed: u32 = 0;
        while (true) {
            let eq = false;
            if (val := _.locator.inputValue(alloc) catch null) {
                eq = std.mem.eql(u8, val, expected);
                unsafe { alloc.free(val); }
            }
            if (_.matchesGoal(eq)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toHaveAttribute(name: []const u8, expected: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let elapsed: u32 = 0;
        while (true) {
            let eq = false;
            if (attr := _.locator.getAttribute(alloc, name) catch null) {
                eq = std.mem.eql(u8, attr, expected);
                unsafe { alloc.free(attr); }
            }
            if (_.matchesGoal(eq)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toHaveClass(expected: []const u8): void!PlaywrightError {
        return _.toHaveAttribute("class", expected);
    }

    pub fn toHaveId(expected: []const u8): void!PlaywrightError {
        return _.toHaveAttribute("id", expected);
    }

    pub fn toHaveRole(expected: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let elapsed: u32 = 0;
        const role_js = "el => { if (!el) return ''; const exp = (el.getAttribute('role') || '').trim(); if (exp) return exp.split(/\\s+/)[0].toLowerCase(); const tag = (el.tagName || '').toLowerCase(); if (tag === 'button') return 'button'; if (tag === 'a' && el.hasAttribute('href')) return 'link'; if (tag === 'textarea') return 'textbox'; if (tag === 'select') return 'combobox'; if (tag === 'img') return 'img'; if (tag === 'li') return 'listitem'; if (tag === 'ul' || tag === 'ol') return 'list'; if (tag === 'nav') return 'navigation'; if (tag === 'main') return 'main'; if (tag === 'dialog') return 'dialog'; if (tag === 'table') return 'table'; if (tag === 'tr') return 'row'; if (tag === 'td') return 'cell'; if (tag === 'th') return 'columnheader'; if (tag === 'form') return 'form'; if (tag === 'article') return 'article'; if (tag === 'aside') return 'complementary'; if (tag === 'footer') return 'contentinfo'; if (tag === 'header') return 'banner'; if (tag === 'h1' || tag === 'h2' || tag === 'h3' || tag === 'h4' || tag === 'h5' || tag === 'h6') return 'heading'; if (tag === 'input') { const t = (el.type || 'text').toLowerCase(); if (t === 'checkbox') return 'checkbox'; if (t === 'radio') return 'radio'; if (t === 'button' || t === 'submit' || t === 'reset') return 'button'; if (t === 'range') return 'slider'; if (t === 'number') return 'spinbutton'; if (t === 'search') return 'searchbox'; return 'textbox'; } return ''; }";
        while (true) {
            let eq = false;
            if (actual := _.locator.evaluate(alloc, role_js) catch null) {
                eq = std.ascii.eqlIgnoreCase(std.mem.trim(u8, actual, " \t\r\n"), std.mem.trim(u8, expected, " \t\r\n"));
                unsafe { alloc.free(actual); }
            }
            if (_.matchesGoal(eq)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toHaveCSS(name: []const u8, expected: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let name_esc_buf: [256]u8 = undefined;
        const esc_name = escapeJsSingleQuoted(name, &name_esc_buf)?;
        let fn_buf: [512]u8 = undefined;
        const fn_js = std.fmt.bufPrint(
            &fn_buf,
            "el => {{ const st = getComputedStyle(el); const v = st.getPropertyValue('{s}'); return (v || st['{s}'] || '').trim(); }}",
            .{ esc_name, esc_name },
        ) catch return PlaywrightError.BufferTooSmall;
        let elapsed: u32 = 0;
        while (true) {
            let eq = false;
            if (actual := _.locator.evaluate(alloc, fn_js) catch null) {
                eq = std.mem.eql(u8, std.mem.trim(u8, actual, " \t\r\n"), std.mem.trim(u8, expected, " \t\r\n"));
                unsafe { alloc.free(actual); }
            }
            if (_.matchesGoal(eq)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toHaveTextList(expected: []const []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let elapsed: u32 = 0;
        while (true) {
            let eq = false;
            if (items := _.locator.allTextContents(alloc) catch null) {
                defer {
                    for (it of items) unsafe { alloc.free(it); }
                    unsafe { alloc.free(items); }
                }
                if (items.len == expected.len) {
                    eq = true;
                    let i: usize = 0;
                    while (i < items.len) : (i += 1) {
                        const a = std.mem.trim(u8, items[i], " \t\r\n");
                        const e = std.mem.trim(u8, expected[i], " \t\r\n");
                        if (!std.mem.eql(u8, a, e)) {
                            eq = false;
                            break;
                        }
                    }
                }
            }
            if (_.matchesGoal(eq)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    static fn matchesAriaLine(act_raw: []const u8, exp_raw: []const u8): bool {
        const act = std.mem.trim(u8, act_raw, " \t\r");
        const exp = std.mem.trim(u8, exp_raw, " \t\r");
        if (exp.len == 0) return true;
        if (std.mem.eql(u8, act, exp) || std.mem.indexOf(u8, act, exp) != null) return true;
        // Support regex token `/pattern/flags` inside expected line (e.g. `- heading /Hello \d+/i`, `- /url: /example\.com/`)
        let search_start: usize = 0;
        if (std.mem.startsWith(u8, exp, "- /")) {
            if (colon_sp := std.mem.indexOf(u8, exp, ": ")) {
                search_start = colon_sp + 2;
            } else {
                return false;
            }
        }
        if (slash1 := std.mem.indexOfScalarPos(u8, exp, search_start, '/')) {
            if (slash2 := std.mem.lastIndexOfScalar(u8, exp, '/')) {
                if (slash2 > slash1 && (slash1 == search_start || exp[slash1 - 1] == ' ')) {
                    const pat = exp[slash1 + 1 .. slash2];
                    let fl_end: usize = slash2 + 1;
                    while (fl_end < exp.len) : (fl_end += 1) {
                        const c = exp[fl_end];
                        if (c != 'i' && c != 'g' && c != 'm' && c != 's' && c != 'u' && c != 'y') break;
                    }
                    const flags = exp[slash2 + 1 .. fl_end];
                    const prefix = std.mem.trimEnd(u8, exp[0..slash1], " \t");
                    const suffix = std.mem.trim(u8, exp[fl_end..], " \t");
                    if (prefix.len > 0 && !std.mem.startsWith(u8, act, prefix)) return false;
                    if (suffix.len > 0 && std.mem.indexOf(u8, act, suffix) == null) return false;
                    let target_part = if (prefix.len < act.len) std.mem.trim(u8, act[prefix.len..], " \t") else act;
                    if (target_part.len >= 2 && target_part[0] == '"') {
                        if (q_end := std.mem.indexOfScalarPos(u8, target_part, 1, '"')) {
                            target_part = target_part[1..q_end];
                        }
                    }
                    const is_ci = std.mem.indexOfScalar(u8, flags, 'i') != null;
                    let pbuf: [1024]u8 = undefined;
                    let plen: usize = 0;
                    let pi: usize = 0;
                    while (pi < pat.len && plen + 16 < pbuf.len) : (pi += 1) {
                        if (pat[pi] == '\\' && pi + 1 < pat.len) {
                            const nxt = pat[pi + 1];
                            if (nxt == 'd') {
                                const rep = "[0-9]";
                                @memcpy(pbuf[plen .. plen + rep.len], rep);
                                plen += rep.len;
                                pi += 1;
                                continue;
                            } else if (nxt == 's') {
                                const rep = "[ \t\r\n]";
                                @memcpy(pbuf[plen .. plen + rep.len], rep);
                                plen += rep.len;
                                pi += 1;
                                continue;
                            } else if (nxt == 'w') {
                                const rep = "[a-zA-Z0-9_]";
                                @memcpy(pbuf[plen .. plen + rep.len], rep);
                                plen += rep.len;
                                pi += 1;
                                continue;
                            } else {
                                pbuf[plen] = pat[pi];
                                pbuf[plen + 1] = nxt;
                                plen += 2;
                                pi += 1;
                                continue;
                            }
                        }
                        pbuf[plen] = if (is_ci) std.ascii.toLower(pat[pi]) else pat[pi];
                        plen += 1;
                    }
                    if (is_ci) {
                        let tbuf: [1024]u8 = undefined;
                        const tlen = if (target_part.len <= tbuf.len) target_part.len else tbuf.len;
                        let ti: usize = 0;
                        while (ti < tlen) : (ti += 1) {
                            tbuf[ti] = std.ascii.toLower(target_part[ti]);
                        }
                        let re_ci = new RegExp(pbuf[0..plen], "");
                        if (re_ci.test(tbuf[0..tlen])) return true;
                    }
                    let re = new RegExp(pbuf[0..plen], flags);
                    return re.test(target_part) || re.test(act);
                }
            }
        }
        return false;
    }

    static fn matchesAriaSnapshotYaml(actual: []const u8, expected: []const u8): bool {
        const act_trim = std.mem.trim(u8, actual, " \t\r\n");
        const exp_trim = std.mem.trim(u8, expected, " \t\r\n");
        if (exp_trim.len == 0) return true;
        if (std.mem.eql(u8, act_trim, exp_trim) || std.mem.indexOf(u8, act_trim, exp_trim) != null) return true;
        let act_pos: usize = 0;
        let exp_it = std.mem.splitScalar(u8, exp_trim, '\n');
        while (exp_line := exp_it.next()) {
            const el = std.mem.trim(u8, exp_line, " \t\r");
            if (el.len == 0) continue;
            let matched = false;
            let scan_pos = act_pos;
            while (scan_pos <= act_trim.len) {
                const nl = std.mem.indexOfScalarPos(u8, act_trim, scan_pos, '\n') orelse act_trim.len;
                const al = act_trim[scan_pos..nl];
                if (LocatorAssertions.matchesAriaLine(al, el)) {
                    matched = true;
                    act_pos = if (nl < act_trim.len) nl + 1 else act_trim.len + 1;
                    break;
                }
                if (nl >= act_trim.len) break;
                scan_pos = nl + 1;
            }
            if (!matched) return false;
        }
        return true;
    }

    pub fn toMatchAriaSnapshot(expected: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let elapsed: u32 = 0;
        while (true) {
            let ok = false;
            if (snap_str := _.locator.ariaSnapshotWithOptions(alloc, AriaSnapshotOptions{}) catch null) {
                ok = LocatorAssertions.matchesAriaSnapshotYaml(snap_str, expected);
                unsafe { alloc.free(snap_str); }
            }
            if (_.matchesGoal(ok)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toBeEmpty(): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let elapsed: u32 = 0;
        const empty_js = "el => { if (!el) return 'false'; const tag = (el.tagName || '').toUpperCase(); if (tag === 'INPUT' || tag === 'TEXTAREA') return (el.value || '').length === 0 ? 'true' : 'false'; return (el.textContent || '').trim().length === 0 ? 'true' : 'false'; }";
        while (true) {
            let empty = false;
            if (actual := _.locator.evaluate(alloc, empty_js) catch null) {
                empty = std.mem.eql(u8, actual, "true");
                unsafe { alloc.free(actual); }
            }
            if (_.matchesGoal(empty)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }

    pub fn toHaveJSProperty(name: []const u8, expected: []const u8): void!PlaywrightError {
        const alloc = std.heap.page_allocator;
        let name_esc_buf: [256]u8 = undefined;
        const esc_name = escapeJsSingleQuoted(name, &name_esc_buf)?;
        let fn_buf: [512]u8 = undefined;
        const fn_js = std.fmt.bufPrint(
            &fn_buf,
            "el => {{ const v = el['{s}']; if (v === undefined) return 'undefined'; if (v === null) return 'null'; return typeof v === 'string' ? v : JSON.stringify(v); }}",
            .{esc_name},
        ) catch return PlaywrightError.BufferTooSmall;
        let elapsed: u32 = 0;
        while (true) {
            let eq = false;
            if (actual := _.locator.evaluate(alloc, fn_js) catch null) {
                eq = std.mem.eql(u8, actual, expected);
                unsafe { alloc.free(actual); }
            }
            if (_.matchesGoal(eq)) return;
            if (elapsed >= _.timeout_ms) return PlaywrightError.Timeout;
            const rem = _.timeout_ms - elapsed;
            const step: u32 = if (rem < 25) rem else 25;
            sleepMs(step);
            elapsed += step;
        }
    }
}

pub fn expect(locator: Locator): LocatorAssertions {
    return LocatorAssertions.init(locator);
}
