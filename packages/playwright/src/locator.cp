// Source: Absorbed from _ref/playwright/packages/playwright-core/src/client/locator.ts | Synced: 2026-11-28
// ============================================================================
// packages/playwright/src/locator.cp — Playwright Locator & Selector Engine
// Supports role/text/label/placeholder/testId compilation, chaining,
// filtering, auto-waiting semantics, and CDP Runtime/Input dispatch.
// ============================================================================

const std = @import("std");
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
import { USKeyboardLayout } from "cap:web/keyboard";
import { PlaywrightError } from "./network";
import { Selectors } from "./selectors";
import { JSHandle, ElementHandle } from "./js_handle";
import { AriaSnapshot, AriaSnapshotOptions, AriaRefMapping, formatAriaSnapshotWithOptions, parseCdpAxNodesIntoSnapshot } from "./aria";
import {
    ActionabilityState,
    ActionabilityCheckKind,
    ActionabilityOptions,
    ActionabilityReport,
    ActionabilityEngine,
} from "./actionability";

type LocVec16 = @Vector(16, u8);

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
    pub strict: bool = false,
}

pub struct StrictOptions {
    pub strict: bool = false,
    pub timeout_ms: u32 = 30000,
}

pub struct ByRoleOptions {
    name: []const u8 = "",
    exact: bool = false,
    checked: bool? = null,
    disabled: bool? = null,
    pressed: bool? = null,
    selected: bool? = null,
    level: i32 = 0,
}

pub struct LocatorOptions {
    has_text: []const u8 = "",
    has_not_text: []const u8 = "",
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
        if (opts.level > 0) {
            const part = std.fmt.bufPrint(out_buf[pos..], "[level={d}]", .{opts.level}) catch return PlaywrightError.BufferTooSmall;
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
        return std.fmt.bufPrint(out_buf, "internal:testid=[data-testid=\"{s}\"]", .{test_id}) catch return PlaywrightError.BufferTooSmall;
    }

    pub static fn chainSelector(base: []const u8, sub: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
        if (base.len == 0) {
            return std.fmt.bufPrint(out_buf, "{s}", .{sub}) catch return PlaywrightError.BufferTooSmall;
        }
        return std.fmt.bufPrint(out_buf, "{s} >> {s}", .{ base, sub }) catch return PlaywrightError.BufferTooSmall;
    }

    static fn splitCustomEnginePrefix(seg: []const u8): usize? {
        const eq = std.mem.indexOfScalar(u8, seg, '=') orelse return null;
        if (eq == 0) return null;
        const prefix = seg[0..eq];
        for (c of prefix) {
            const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
            if (!ok) return null;
        }
        if (Selectors.hasEngine(prefix)) return eq;
        return null;
    }

    static fn isSimpleCssSegment(seg: []const u8): bool {
        if (seg.len == 0) return false;
        if (std.mem.startsWith(u8, seg, "internal:")) return false;
        if (std.mem.startsWith(u8, seg, "text=")) return false;
        if (std.mem.startsWith(u8, seg, "xpath=")) return false;
        if (std.mem.startsWith(u8, seg, "//")) return false;
        if (std.mem.startsWith(u8, seg, "nth=")) return false;
        if (std.mem.startsWith(u8, seg, ":nth-match(")) return false;
        if (std.mem.startsWith(u8, seg, "css=")) return true;
        if (SelectorCompiler.splitCustomEnginePrefix(seg) != null) return false;
        if (findTopLevelSubstr(seg, ":has-text(") != null) return false;
        return true;
    }

    static fn emitSegmentMatchesJs(seg_raw: []const u8, root_expr: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        const seg = trimAscii(seg_raw);
        if (seg.len == 0) {
            appendRaw(out_buf, pos, "[]")?;
            return;
        }

        let tmp_buf: [1024]u8 = undefined;
        let esc_buf: [1024]u8 = undefined;

        // 0. Custom registered selector engine (<name>=<body>)
        if (eq := SelectorCompiler.splitCustomEnginePrefix(seg)) {
            const eng_name = seg[0..eq];
            const eng_body = trimAscii(seg[eq + 1 ..]);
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

        // 2. css=<selector>
        if (std.mem.startsWith(u8, seg, "css=")) {
            const css_sel = trimAscii(seg[4..]);
            const esc = escapeJsSingleQuoted(css_sel, &esc_buf)?;
            appendRaw(out_buf, pos, "Array.from(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ".querySelectorAll('")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "'))")?;
            return;
        }

        // 3. text=<txt> (quoted exact match vs unquoted case-insensitive substring match)
        if (std.mem.startsWith(u8, seg, "text=")) {
            const raw_txt = trimAscii(seg[5..]);
            if (raw_txt.len == 0) {
                appendRaw(out_buf, pos, "[]")?;
                return;
            }
            const is_quoted = raw_txt.len >= 2 && ((raw_txt[0] == '"' && raw_txt[raw_txt.len - 1] == '"') || (raw_txt[0] == '\'' && raw_txt[raw_txt.len - 1] == '\''));
            const needle = extractQuotedText(raw_txt, &tmp_buf)?;
            const esc = escapeJsSingleQuoted(needle, &esc_buf)?;
            appendRaw(out_buf, pos, "((r)=>{const m=e=>")?;
            if (is_quoted) {
                appendRaw(out_buf, pos, "(e.textContent||'').trim()==='")?;
                appendRaw(out_buf, pos, esc)?;
                appendRaw(out_buf, pos, "'")?;
            } else {
                appendRaw(out_buf, pos, "(e.textContent||'').toLowerCase().includes('")?;
                appendRaw(out_buf, pos, esc)?;
                appendRaw(out_buf, pos, "'.toLowerCase())")?;
            }
            appendRaw(out_buf, pos, ";return Array.from(r.querySelectorAll('*')).filter(e=>e.tagName!=='SCRIPT'&&e.tagName!=='STYLE'&&m(e)&&!Array.from(e.children).some(m));})(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ")")?;
            return;
        }

        // 4. xpath=<expr> or //...
        if (std.mem.startsWith(u8, seg, "xpath=") || std.mem.startsWith(u8, seg, "//")) {
            const xp = if (std.mem.startsWith(u8, seg, "xpath=")) trimAscii(seg[6..]) else seg;
            const esc = escapeJsSingleQuoted(xp, &esc_buf)?;
            appendRaw(out_buf, pos, "((r)=>{const s=document.evaluate('")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "',r,null,XPathResult.ORDERED_NODE_SNAPSHOT_TYPE,null),a=[];for(let i=0;i<s.snapshotLength;i++)a.push(s.snapshotItem(i));return a;})(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ")")?;
            return;
        }

        // 4c. aria-ref=eN (AI snapshot element reference)
        if (std.mem.startsWith(u8, seg, "aria-ref=")) {
            const ref_id = seg[9..];
            let ref_esc_buf: [256]u8 = undefined;
            const esc = escapeJsSingleQuoted(ref_id, &ref_esc_buf)?;
            const written = std.fmt.bufPrint(
                out_buf[pos.*..],
                "(() => {{ const r = window.__pwAriaRefs && window.__pwAriaRefs['{s}']; return (r && r.isConnected) ? [r] : []; }})()",
                .{esc},
            ) catch return PlaywrightError.BufferTooSmall;
            pos.* += written.len;
            return;
        }

        // 5. internal:testid=[data-testid="..."] (quote-safe via getAttribute comparison)
        if (std.mem.startsWith(u8, seg, "internal:testid=[data-testid=\"") && seg.len >= 32) {
            const inner = seg[30 .. seg.len - 2];
            const esc = escapeJsSingleQuoted(inner, &esc_buf)?;
            appendRaw(out_buf, pos, "Array.from(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ".querySelectorAll('[data-testid]')).filter(e=>e.getAttribute('data-testid')==='")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "')")?;
            return;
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
            const esc = escapeJsSingleQuoted(needle, &esc_buf)?;
            appendRaw(out_buf, pos, "((r)=>{const m=e=>")?;
            if (exact) {
                appendRaw(out_buf, pos, "(e.textContent||'').trim()==='")?;
                appendRaw(out_buf, pos, esc)?;
                appendRaw(out_buf, pos, "'")?;
            } else {
                appendRaw(out_buf, pos, "(e.textContent||'').toLowerCase().includes('")?;
                appendRaw(out_buf, pos, esc)?;
                appendRaw(out_buf, pos, "'.toLowerCase())")?;
            }
            appendRaw(out_buf, pos, ";return Array.from(r.querySelectorAll('*')).filter(e=>e.tagName!=='SCRIPT'&&e.tagName!=='STYLE'&&m(e)&&!Array.from(e.children).some(m));})(")?;
            appendRaw(out_buf, pos, root_expr)?;
            appendRaw(out_buf, pos, ")")?;
            return;
        }

        // 5c. internal:label="..."[s] (resolves <label for=...>, wrapped <label><input>, and [aria-label])
        if (std.mem.startsWith(u8, seg, "internal:label=")) {
            let rest = trimAscii(seg[15..]);
            let exact = false;
            if (rest.len > 0 && rest[rest.len - 1] == 's') {
                exact = true;
                rest = rest[0 .. rest.len - 1];
            }
            const needle = extractQuotedText(rest, &tmp_buf)?;
            const esc = escapeJsSingleQuoted(needle, &esc_buf)?;
            appendRaw(out_buf, pos, "((r)=>{const q='")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "';const m=s=>")?;
            if (exact) {
                appendRaw(out_buf, pos, "(s||'').trim()===q")?;
            } else {
                appendRaw(out_buf, pos, "(s||'').toLowerCase().includes(q.toLowerCase())")?;
            }
            appendRaw(out_buf, pos, ";const out=[];const add=e=>{if(e&&!out.includes(e))out.push(e);};for(const lb of r.querySelectorAll('label')){if(m(lb.textContent)){const fid=lb.getAttribute('for');if(fid){const doc=r.ownerDocument||r;add(doc.getElementById(fid));}else{add(lb.querySelector('input,textarea,select,button'));}}}for(const el of r.querySelectorAll('[aria-label]')){if(m(el.getAttribute('aria-label')))add(el);}return out;})(")?;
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
            const esc_role = escapeJsSingleQuoted(role_name, &esc_buf)?;

            // Parse optional [name="..."s|i], [checked=true|false], [disabled=true|false], [level=N]
            let want_name: []const u8 = "";
            let name_exact = false;
            if (npos := std.mem.indexOf(u8, attrs, "[name=\"")) {
                const after_n = attrs[npos + 7 ..];
                if (end_q := std.mem.indexOfScalar(u8, after_n, '"')) {
                    want_name = after_n[0..end_q];
                    if (end_q + 1 < after_n.len && after_n[end_q + 1] == 's') {
                        name_exact = true;
                    }
                }
            }
            let esc_name_buf: [512]u8 = undefined;
            const esc_name = escapeJsSingleQuoted(want_name, &esc_name_buf)?;

            const want_checked_true = std.mem.indexOf(u8, attrs, "[checked=true]") != null;
            const want_checked_false = std.mem.indexOf(u8, attrs, "[checked=false]") != null;
            const want_disabled_true = std.mem.indexOf(u8, attrs, "[disabled=true]") != null;
            const want_disabled_false = std.mem.indexOf(u8, attrs, "[disabled=false]") != null;

            appendRaw(out_buf, pos, "((r)=>{const rn='")?;
            appendRaw(out_buf, pos, esc_role)?;
            appendRaw(out_buf, pos, "'.toLowerCase();const map={button:'button,input[type=button],input[type=submit],input[type=reset],[role=button]',link:'a[href],[role=link]',textbox:'input:not([type]),input[type=text],input[type=email],input[type=search],input[type=tel],input[type=url],textarea,[role=textbox]',checkbox:'input[type=checkbox],[role=checkbox]',radio:'input[type=radio],[role=radio]',heading:'h1,h2,h3,h4,h5,h6,[role=heading]',combobox:'select,[role=combobox]',listitem:'li,[role=listitem]',list:'ul,ol,[role=list]',img:'img,[role=img]',navigation:'nav,[role=navigation]',main:'main,[role=main]',dialog:'dialog,[role=dialog]'};const sel=map[rn]||('[role=\"'+rn+'\"]');let a=Array.from(r.querySelectorAll(sel));")?;
            if (want_name.len > 0) {
                appendRaw(out_buf, pos, "const wn='")?;
                appendRaw(out_buf, pos, esc_name)?;
                appendRaw(out_buf, pos, "';a=a.filter(e=>{const acc=(e.getAttribute('aria-label')||e.textContent||e.value||e.getAttribute('alt')||e.getAttribute('title')||'').trim();return ")?;
                if (name_exact) {
                    appendRaw(out_buf, pos, "acc===wn;});")?;
                } else {
                    appendRaw(out_buf, pos, "acc.toLowerCase().includes(wn.toLowerCase());});")?;
                }
            }
            if (want_checked_true) {
                appendRaw(out_buf, pos, "a=a.filter(e=>Boolean(e.checked)||e.getAttribute('aria-checked')==='true');")?;
            } else if (want_checked_false) {
                appendRaw(out_buf, pos, "a=a.filter(e=>!e.checked&&e.getAttribute('aria-checked')!=='true');")?;
            }
            if (want_disabled_true) {
                appendRaw(out_buf, pos, "a=a.filter(e=>Boolean(e.disabled)||e.getAttribute('aria-disabled')==='true');")?;
            } else if (want_disabled_false) {
                appendRaw(out_buf, pos, "a=a.filter(e=>!e.disabled&&e.getAttribute('aria-disabled')!=='true');")?;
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

        // 7. <base>:has-text("...") / <base>:has-text('...')
        if (ht_idx := findTopLevelSubstr(seg, ":has-text(")) {
            const open_idx = ht_idx + 9;
            if (close_idx := findMatchingParen(seg, open_idx)) {
                const base_raw = trimAscii(seg[0..ht_idx]);
                const base_sel: []const u8 = if (base_raw.len > 0) base_raw else "*";
                const arg_raw = seg[open_idx + 1 .. close_idx];
                const needle = extractQuotedText(arg_raw, &tmp_buf)?;
                let base_esc_buf: [512]u8 = undefined;
                const esc_base = escapeJsSingleQuoted(base_sel, &base_esc_buf)?;
                const esc_needle = escapeJsSingleQuoted(needle, &esc_buf)?;
                appendRaw(out_buf, pos, "Array.from(")?;
                appendRaw(out_buf, pos, root_expr)?;
                appendRaw(out_buf, pos, ".querySelectorAll('")?;
                appendRaw(out_buf, pos, esc_base)?;
                appendRaw(out_buf, pos, "')).filter(e=>(e.textContent||'').toLowerCase().includes('")?;
                appendRaw(out_buf, pos, esc_needle)?;
                appendRaw(out_buf, pos, "'.toLowerCase()))")?;
                return;
            }
        }

        // 8. Standard CSS selector
        const esc = escapeJsSingleQuoted(seg, &esc_buf)?;
        appendRaw(out_buf, pos, "Array.from(")?;
        appendRaw(out_buf, pos, root_expr)?;
        appendRaw(out_buf, pos, ".querySelectorAll('")?;
        appendRaw(out_buf, pos, esc)?;
        appendRaw(out_buf, pos, "'))")?;
    }

    static fn emitChainStepJs(seg_raw: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        const seg = trimAscii(seg_raw);
        if (seg.len == 0) return;

        // Enter iframe contentDocument step (`internal:control=enter-frame`)
        if (std.mem.eql(u8, seg, "internal:control=enter-frame")) {
            appendRaw(out_buf, pos, "cur=cur.map(f=>f&&f.contentDocument?f.contentDocument:null).filter(Boolean);")?;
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

        // Filter steps produced by Locator.filter()
        if (std.mem.startsWith(u8, seg, "internal:has-text=")) {
            let tmp_buf: [512]u8 = undefined;
            let esc_buf: [1024]u8 = undefined;
            const needle = extractQuotedText(seg[18..], &tmp_buf)?;
            const esc = escapeJsSingleQuoted(needle, &esc_buf)?;
            appendRaw(out_buf, pos, "cur=cur.filter(e=>(e.textContent||'').toLowerCase().includes('")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "'.toLowerCase()));")?;
            return;
        }
        if (std.mem.startsWith(u8, seg, "internal:has-not-text=")) {
            let tmp_buf: [512]u8 = undefined;
            let esc_buf: [1024]u8 = undefined;
            const needle = extractQuotedText(seg[22..], &tmp_buf)?;
            const esc = escapeJsSingleQuoted(needle, &esc_buf)?;
            appendRaw(out_buf, pos, "cur=cur.filter(e=>!(e.textContent||'').toLowerCase().includes('")?;
            appendRaw(out_buf, pos, esc)?;
            appendRaw(out_buf, pos, "'.toLowerCase()));")?;
            return;
        }

        // General descendant query step from each current root
        appendRaw(out_buf, pos, "{const n=[];for(const r of cur){for(const x of ")?;
        SelectorCompiler.emitSegmentMatchesJs(seg, "r", out_buf, pos)?;
        appendRaw(out_buf, pos, "){if(!n.includes(x))n.push(x);}}cur=n;}")?;
    }

    /// Compile a Playwright selector into a DOM query-all expression (`els` array) for Runtime.evaluate.
    pub static fn toJsQueryAllExpression(selector: []const u8, action_js: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
        let segs: [16][]const u8 = undefined;
        const seg_count = splitChainSegments(selector, &segs);
        let pos: usize = 0;

        if (seg_count == 0) {
            appendRaw(out_buf, &pos, "(() => { const els = []; ")?;
            appendRaw(out_buf, &pos, action_js)?;
            appendRaw(out_buf, &pos, " })()")?;
            return out_buf[0..pos];
        }

        if (seg_count == 1 && !std.mem.startsWith(u8, segs[0], "nth=")) {
            appendRaw(out_buf, &pos, "(() => { const els = ")?;
            SelectorCompiler.emitSegmentMatchesJs(segs[0], "document", out_buf, &pos)?;
            appendRaw(out_buf, &pos, "; ")?;
            appendRaw(out_buf, &pos, action_js)?;
            appendRaw(out_buf, &pos, " })()")?;
            return out_buf[0..pos];
        }

        appendRaw(out_buf, &pos, "(() => { let cur = [document]; ")?;
        let i: usize = 0;
        while (i < seg_count) : (i += 1) {
            SelectorCompiler.emitChainStepJs(segs[i], out_buf, &pos)?;
        }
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
            appendRaw(out_buf, &pos, "(() => { const el = null; ")?;
            appendRaw(out_buf, &pos, action_js)?;
            appendRaw(out_buf, &pos, " })()")?;
            return out_buf[0..pos];
        }

        if (seg_count == 1) {
            const seg = segs[0];
            let esc_buf: [1024]u8 = undefined;

            // Unified native engine for all internal:*, role=* and aria-ref=* selectors
            if (std.mem.startsWith(u8, seg, "internal:") || std.mem.startsWith(u8, seg, "role=") || std.mem.startsWith(u8, seg, "aria-ref=")) {
                appendRaw(out_buf, &pos, "(() => { const el = (")?;
                SelectorCompiler.emitSegmentMatchesJs(seg, "document", out_buf, &pos)?;
                appendRaw(out_buf, &pos, ")[0] || null; ")?;
                appendRaw(out_buf, &pos, action_js)?;
                appendRaw(out_buf, &pos, " })()")?;
                return out_buf[0..pos];
            }

            // Fast path: pure CSS or css=<sel>
            if (SelectorCompiler.isSimpleCssSegment(seg)) {
                const css_sel = if (std.mem.startsWith(u8, seg, "css=")) trimAscii(seg[4..]) else seg;
                const esc = escapeJsSingleQuoted(css_sel, &esc_buf)?;
                appendRaw(out_buf, &pos, "(() => { const el = document.querySelector('")?;
                appendRaw(out_buf, &pos, esc)?;
                appendRaw(out_buf, &pos, "'); ")?;
                appendRaw(out_buf, &pos, action_js)?;
                appendRaw(out_buf, &pos, " })()")?;
                return out_buf[0..pos];
            }

            // Single extended segment (text=, xpath=, //, :has-text, :nth-match)
            if (!std.mem.startsWith(u8, seg, "nth=")) {
                appendRaw(out_buf, &pos, "(() => { const el = (")?;
                SelectorCompiler.emitSegmentMatchesJs(seg, "document", out_buf, &pos)?;
                appendRaw(out_buf, &pos, ")[0] || null; ")?;
                appendRaw(out_buf, &pos, action_js)?;
                appendRaw(out_buf, &pos, " })()")?;
                return out_buf[0..pos];
            }
        }

        // Chained selector (`>>`) or filter/nth selector
        appendRaw(out_buf, &pos, "(() => { let cur = [document]; ")?;
        let i: usize = 0;
        while (i < seg_count) : (i += 1) {
            SelectorCompiler.emitChainStepJs(segs[i], out_buf, &pos)?;
        }
        appendRaw(out_buf, &pos, " const el = cur[0] || null; ")?;
        appendRaw(out_buf, &pos, action_js)?;
        appendRaw(out_buf, &pos, " })()")?;
        return out_buf[0..pos];
    }
}

pub struct Locator {
    endpoint: *CdpEndpoint = undefined,
    session_id: []const u8 = "",
    default_timeout_ms: u32 = 30000,
    selector_buf: [512]u8 = undefined,
    selector_len: usize = 0,
    description_buf: [256]u8 = undefined,
    description_len: usize = 0,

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
        const copy_len = if (selector_str.len <= 512) selector_str.len else 512;
        @memcpy(loc.selector_buf[0..copy_len], selector_str[0..copy_len]);
        loc.selector_len = copy_len;
        return loc;
    }

    pub fn selector(): []const u8 {
        return _.selector_buf[0.._.selector_len];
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
        let next = Locator.init(_.endpoint, _.session_id, stripped, _.default_timeout_ms);
        if (_.description_len > 0) {
            @memcpy(next.description_buf[0.._.description_len], _.description_buf[0.._.description_len]);
            next.description_len = _.description_len;
        }
        return next;
    }

    pub fn locator(sub_selector: []const u8): Locator {
        let next = Locator{
            endpoint: _.endpoint,
            session_id: _.session_id,
            default_timeout_ms: _.default_timeout_ms,
            selector_len: 0,
        };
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

    pub fn first(): Locator {
        return _.locator("nth=0");
    }

    pub fn last(): Locator {
        return _.locator("nth=-1");
    }

    pub fn nth(index: i32): Locator {
        let tmp: [32]u8 = undefined;
        const part = std.fmt.bufPrint(&tmp, "nth={d}", .{index}) catch "nth=0";
        return _.locator(part);
    }

    pub fn filter(opts: LocatorOptions): Locator {
        let next = Locator{
            endpoint: _.endpoint,
            session_id: _.session_id,
            default_timeout_ms: _.default_timeout_ms,
            selector_len: _.selector_len,
        };
        @memcpy(next.selector_buf[0.._.selector_len], _.selector_buf[0.._.selector_len]);

        if (opts.has_text.len > 0) {
            let tmp: [256]u8 = undefined;
            const part = std.fmt.bufPrint(&tmp, "internal:has-text=\"{s}\"", .{opts.has_text}) catch "";
            if (part.len > 0) {
                next = next.locator(part);
            }
        }
        if (opts.has_not_text.len > 0) {
            let tmp: [256]u8 = undefined;
            const part = std.fmt.bufPrint(&tmp, "internal:has-not-text=\"{s}\"", .{opts.has_not_text}) catch "";
            if (part.len > 0) {
                next = next.locator(part);
            }
        }
        return next;
    }

    fn evalSelectorAction(action_js: []const u8): ([]const u8)!PlaywrightError {
        if (_.selector_len == 0) return PlaywrightError.InvalidSelector;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;

        let js_buf: [4096]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(_.selector(), action_js, &js_buf)?;

        let params_buf: [6144]u8 = undefined;
        let frame_buf: [8192]u8 = undefined;
        const next_id = _.endpoint.next_id;
        const req = RuntimeDomain.evaluate(
            next_id,
            _.session_id,
            RuntimeEvaluateParams{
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
            if (resp.is_error) return PlaywrightError.ProtocolError;
            return resp.result_json;
        }
        return "{}";
    }

    fn enforceStrict(): void!PlaywrightError {
        const n = _.count()?;
        if (n > 1) return PlaywrightError.ProtocolError;
    }

    pub fn waitFor(opts: WaitForOptions): void!PlaywrightError {
        if (opts.strict && (opts.state == WaitForState.Attached || opts.state == WaitForState.Visible)) {
            _.enforceStrict()?;
        }
        const pred_js: []const u8 = switch (opts.state) {
            WaitForState.Attached => "return Boolean(el);",
            WaitForState.Detached => "return !el;",
            WaitForState.Visible => "return Boolean(el && el.isConnected && getComputedStyle(el).visibility !== 'hidden' && getComputedStyle(el).display !== 'none' && (el.offsetWidth > 0 || el.offsetHeight > 0 || el.getClientRects().length > 0));",
            WaitForState.Hidden => "return !el || !el.isConnected || getComputedStyle(el).visibility === 'hidden' || getComputedStyle(el).display === 'none' || (el.offsetWidth === 0 && el.offsetHeight === 0 && el.getClientRects().length === 0);",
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

    pub fn click(): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        * = _.evalSelectorAction("if (!el) return false; el.click(); return true;")?;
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
            "if (!el) return 'ERR:NOT_FOUND'; const val = '{s}'; const tag = (el.tagName || '').toUpperCase(); if (el.isContentEditable) {{ el.textContent = val; el.dispatchEvent(new Event('input', {{bubbles:true}})); return 'OK'; }} if (tag !== 'INPUT' && tag !== 'TEXTAREA') return 'ERR:NOT_EDITABLE'; if (el.disabled || el.readOnly) return 'ERR:DISABLED_OR_READONLY'; if (tag === 'INPUT') {{ const t = (el.type || 'text').toLowerCase(); if (t === 'checkbox' || t === 'radio' || t === 'file' || t === 'button' || t === 'submit' || t === 'reset' || t === 'image' || t === 'hidden') return 'ERR:UNSUPPORTED_TYPE'; if (t === 'number') {{ if (val !== '' && isNaN(Number(val))) return 'ERR:INVALID_NUMBER'; }} else if (t === 'range') {{ const n = Number(val); if (val === '' || isNaN(n)) return 'ERR:INVALID_RANGE'; const mn = el.min !== '' ? Number(el.min) : 0; const mx = el.max !== '' ? Number(el.max) : 100; if ((!isNaN(mn) && n < mn) || (!isNaN(mx) && n > mx)) return 'ERR:INVALID_RANGE'; }} else if (t === 'color') {{ if (!/^#[0-9a-fA-F]{{6}}$/.test(val)) return 'ERR:INVALID_COLOR'; }} }} el.value = val; el.dispatchEvent(new Event('input', {{bubbles:true}})); el.dispatchEvent(new Event('change', {{bubbles:true}})); return 'OK';",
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

    pub fn check(): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        * = _.evalSelectorAction("if (!el) return false; if (!el.checked) el.click(); return true;")?;
    }

    pub fn uncheck(): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        * = _.evalSelectorAction("if (!el) return false; if (el.checked) el.click(); return true;")?;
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
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const src_sel = _.selector();
        const tgt_sel = target.selector();
        if (src_sel.len == 0 || tgt_sel.len == 0) return PlaywrightError.InvalidSelector;
        let src_esc_buf: [512]u8 = undefined;
        let tgt_esc_buf: [512]u8 = undefined;
        const src_esc = escapeJsSingleQuoted(src_sel, &src_esc_buf)?;
        const tgt_esc = escapeJsSingleQuoted(tgt_sel, &tgt_esc_buf)?;
        let expr_buf: [2048]u8 = undefined;
        const expr = std.fmt.bufPrint(
            &expr_buf,
            "(() => {{ const s = document.querySelector('{s}'); const t = document.querySelector('{s}'); if (!s || !t) return false; const dt = new DataTransfer(); s.dispatchEvent(new DragEvent('dragstart', {{bubbles:true,cancelable:true,dataTransfer:dt}})); t.dispatchEvent(new DragEvent('dragenter', {{bubbles:true,cancelable:true,dataTransfer:dt}})); t.dispatchEvent(new DragEvent('dragover', {{bubbles:true,cancelable:true,dataTransfer:dt}})); t.dispatchEvent(new DragEvent('drop', {{bubbles:true,cancelable:true,dataTransfer:dt}})); s.dispatchEvent(new DragEvent('dragend', {{bubbles:true,cancelable:true,dataTransfer:dt}})); return true; }})()",
            .{ src_esc, tgt_esc },
        ) catch return PlaywrightError.BufferTooSmall;
        let params_buf: [3072]u8 = undefined;
        let frame_buf: [4096]u8 = undefined;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expr,
                return_by_value: true,
                await_promise: true,
                user_gesture: true,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const cid = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        const _r = _.endpoint.takeResponse(cid);
        * = _r;
    }

    pub fn drop(target: Locator): void!PlaywrightError {
        return _.dragTo(target);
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
        let action_buf: [768]u8 = undefined;
        const action = std.fmt.bufPrint(
            &action_buf,
            "if (!el) return false; el.value = '{s}'; el.dispatchEvent(new Event('input', {{bubbles:true}})); el.dispatchEvent(new Event('change', {{bubbles:true}})); return true;",
            .{escaped_val},
        ) catch return PlaywrightError.BufferTooSmall;
        const res = _.evalSelectorAction(action)?;
        * = res;
    }

    pub fn selectOptions(values: []const []const u8): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        const alloc = std.heap.page_allocator;
        let js_buf: std.ArrayList(u8) = .empty;
        defer js_buf.deinit(alloc);
        js_buf.appendSlice(alloc, "if (!el || !el.options) return false; const wanted = new Set([") catch return PlaywrightError.OutOfMemory;
        let i: usize = 0;
        while (i < values.len) : (i += 1) {
            if (i > 0) js_buf.append(alloc, ',') catch return PlaywrightError.OutOfMemory;
            let esc_buf: [512]u8 = undefined;
            const esc = escapeJsSingleQuoted(values[i], &esc_buf)?;
            js_buf.append(alloc, '\'') catch return PlaywrightError.OutOfMemory;
            js_buf.appendSlice(alloc, esc) catch return PlaywrightError.OutOfMemory;
            js_buf.append(alloc, '\'') catch return PlaywrightError.OutOfMemory;
        }
        js_buf.appendSlice(alloc, "]); for (const opt of el.options) { opt.selected = wanted.has(opt.value) || wanted.has(opt.label) || wanted.has((opt.textContent || '').trim()); } el.dispatchEvent(new Event('input', {bubbles:true})); el.dispatchEvent(new Event('change', {bubbles:true})); return true;") catch return PlaywrightError.OutOfMemory;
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
        }
        return false;
    }

    pub fn hover(): void!PlaywrightError {
        return _.hoverWithOptions(StrictOptions{});
    }

    pub fn hoverWithOptions(opts: StrictOptions): void!PlaywrightError {
        if (opts.strict) {
            _.enforceStrict()?;
        }
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: opts.timeout_ms, strict: opts.strict })?;
        * = _.evalSelectorAction("if (!el) return false; el.dispatchEvent(new MouseEvent('mouseover', {bubbles:true})); el.dispatchEvent(new MouseEvent('mousemove', {bubbles:true})); return true;")?;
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
                return alloc.dupe(u8, val) catch return PlaywrightError.OutOfMemory;
            }
        }
        return alloc.dupe(u8, "") catch return PlaywrightError.OutOfMemory;
    }

    pub fn innerText(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        const res = _.evalSelectorAction("return el ? (el.innerText || '') : '';")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return alloc.dupe(u8, val) catch return PlaywrightError.OutOfMemory;
            }
        }
        return alloc.dupe(u8, "") catch return PlaywrightError.OutOfMemory;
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
                return alloc.dupe(u8, val) catch return PlaywrightError.OutOfMemory;
            }
        }
        return null;
    }

    pub fn isVisible(): bool!PlaywrightError {
        const res = _.evalSelectorAction("return Boolean(el && el.offsetParent !== null);")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
        }
        return true;
    }

    pub fn isEnabled(): bool!PlaywrightError {
        const res = _.evalSelectorAction("return Boolean(el && !el.disabled);")?;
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
        const res = _.evalSelectorAction("return Boolean(el && el.disabled);")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
        }
        return false;
    }

    pub fn isEditable(): bool!PlaywrightError {
        const res = _.evalSelectorAction("return Boolean(el && !el.disabled && !el.readOnly && (el.isContentEditable || el.tagName === 'INPUT' || el.tagName === 'TEXTAREA' || el.tagName === 'SELECT'));")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
        }
        return false;
    }

    pub fn isChecked(): bool!PlaywrightError {
        const res = _.evalSelectorAction("if (!el) return false; const role = (el.getAttribute && el.getAttribute('role') || '').toLowerCase(); if (role === 'checkbox' || role === 'radio' || role === 'switch' || role === 'menuitemcheckbox' || role === 'menuitemradio' || el.hasAttribute('aria-checked')) return el.getAttribute('aria-checked') === 'true'; return Boolean(el.checked);")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return std.mem.eql(u8, val, "true");
            }
        }
        return false;
    }

    pub fn dblclick(): void!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: _.default_timeout_ms })?;
        * = _.evalSelectorAction("if (!el) return false; el.dispatchEvent(new MouseEvent('dblclick', {bubbles:true})); return true;")?;
    }

    pub fn innerHTML(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        const res = _.evalSelectorAction("return el ? (el.innerHTML || '') : '';")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return alloc.dupe(u8, val) catch return PlaywrightError.OutOfMemory;
            }
        }
        return alloc.dupe(u8, "") catch return PlaywrightError.OutOfMemory;
    }

    pub fn inputValue(alloc: std.mem.Allocator): ([]u8)!PlaywrightError {
        const res = _.evalSelectorAction("return el ? (el.value || '') : '';")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return alloc.dupe(u8, val) catch return PlaywrightError.OutOfMemory;
            }
        }
        return alloc.dupe(u8, "") catch return PlaywrightError.OutOfMemory;
    }

    pub fn evaluate(alloc: std.mem.Allocator, fn_expr: []const u8): ([]u8)!PlaywrightError {
        let action_buf: std.ArrayList(u8) = .empty;
        defer action_buf.deinit(alloc);
        action_buf.appendSlice(alloc, "if (!el) throw new Error('Element not found'); const __fn = (") catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice(alloc, fn_expr) catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice(alloc, "); const __v = typeof __fn === 'function' ? __fn(el) : __fn; return typeof __v === 'string' ? __v : JSON.stringify(__v);") catch return PlaywrightError.OutOfMemory;
        const res = _.evalSelectorAction(action_buf.items)?;
        if (CdpFrameScanner.extractTopLevelField(res, "exceptionDetails", false) != null) {
            return PlaywrightError.ProtocolError;
        }
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                return alloc.dupe(u8, val) catch return PlaywrightError.OutOfMemory;
            }
            if (raw_val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                return alloc.dupe(u8, raw_val) catch return PlaywrightError.OutOfMemory;
            }
        }
        return alloc.dupe(u8, "") catch return PlaywrightError.OutOfMemory;
    }

    pub fn evaluateAll(alloc: std.mem.Allocator, fn_expr: []const u8): ([]u8)!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const sel = _.selector();
        if (sel.len == 0) return PlaywrightError.InvalidSelector;
        let action_buf: std.ArrayList(u8) = .empty;
        defer action_buf.deinit(alloc);
        action_buf.appendSlice(alloc, "const __fn = (") catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice(alloc, fn_expr) catch return PlaywrightError.OutOfMemory;
        action_buf.appendSlice(alloc, "); const __v = typeof __fn === 'function' ? __fn(els) : __fn; return typeof __v === 'string' ? __v : JSON.stringify(__v);") catch return PlaywrightError.OutOfMemory;

        let js_buf: [6144]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryAllExpression(sel, action_buf.items, &js_buf)?;
        const dyn_params = alloc.alloc(u8, expr.len * 6 + 256) catch return PlaywrightError.OutOfMemory;
        defer alloc.free(dyn_params);
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expr,
                return_by_value: true,
                await_promise: true,
                user_gesture: true,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const fbuf = alloc.alloc(u8, req.params_json.len + 256) catch return PlaywrightError.OutOfMemory;
        defer alloc.free(fbuf);
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, fbuf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error || CdpFrameScanner.extractTopLevelField(resp.result_json, "exceptionDetails", false) != null) {
                return PlaywrightError.ProtocolError;
            }
            if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                    return alloc.dupe(u8, val) catch return PlaywrightError.OutOfMemory;
                }
                if (raw_val := CdpFrameScanner.extractTopLevelField(result_obj, "value", false)) {
                    return alloc.dupe(u8, raw_val) catch return PlaywrightError.OutOfMemory;
                }
            }
        }
        return alloc.dupe(u8, "") catch return PlaywrightError.OutOfMemory;
    }

    static fn splitUnitSep(alloc: std.mem.Allocator, raw: []const u8): ([][]u8)!PlaywrightError {
        let out: std.ArrayList([]u8) = .empty;
        errdefer out.deinit(alloc);
        if (raw.len == 0) return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
        const sep = "<<CP_SEP>>";
        let start: usize = 0;
        while (start <= raw.len) {
            if (pos := std.mem.indexOfPos(u8, raw, start, sep)) {
                const seg = alloc.dupe(u8, raw[start..pos]) catch return PlaywrightError.OutOfMemory;
                out.append(alloc, seg) catch return PlaywrightError.OutOfMemory;
                start = pos + sep.len;
            } else {
                const seg = alloc.dupe(u8, raw[start..]) catch return PlaywrightError.OutOfMemory;
                out.append(alloc, seg) catch return PlaywrightError.OutOfMemory;
                break;
            }
        }
        return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
    }

    pub fn allTextContents(alloc: std.mem.Allocator): ([][]u8)!PlaywrightError {
        const raw = _.evaluateAll(alloc, "els => els.map(e => e.textContent || '').join('<<CP_SEP>>')")?;
        defer alloc.free(raw);
        return Locator.splitUnitSep(alloc, raw);
    }

    pub fn allInnerTexts(alloc: std.mem.Allocator): ([][]u8)!PlaywrightError {
        const raw = _.evaluateAll(alloc, "els => els.map(e => e.innerText || '').join('<<CP_SEP>>')")?;
        defer alloc.free(raw);
        return Locator.splitUnitSep(alloc, raw);
    }

    pub fn count(): usize!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const sel = _.selector();
        if (sel.len == 0) return 0;

        let js_buf: [4096]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryAllExpression(sel, "return els.length;", &js_buf)?;

        let params_buf: [6144]u8 = undefined;
        let frame_buf: [8192]u8 = undefined;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expr,
                return_by_value: true,
                await_promise: true,
                user_gesture: true,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error) return PlaywrightError.ProtocolError;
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
        _.waitFor(.{ state: WaitForState.Visible, timeout_ms: timeout_ms })?;
        const res = _.evalSelectorAction("if (!el || !el.isConnected) return 'DETACHED'; if (getComputedStyle(el).display === 'none') return 'HIDDEN'; el.scrollIntoView({block:'center',inline:'center',behavior:'instant'}); return 'OK';")?;
        if (result_obj := CdpFrameScanner.extractTopLevelField(res, "result", false)) {
            if (val := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                if (std.mem.eql(u8, val, "DETACHED")) return PlaywrightError.TargetNotFound;
                if (std.mem.eql(u8, val, "HIDDEN")) return PlaywrightError.Timeout;
            }
        }
    }

    pub fn elementHandle(): ElementHandle!PlaywrightError {
        _.waitFor(.{ state: WaitForState.Attached, timeout_ms: _.default_timeout_ms })?;
        if (_.selector_len == 0) return PlaywrightError.InvalidSelector;
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        let js_buf: [4096]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(_.selector(), "return el;", &js_buf)?;
        let params_buf: [6144]u8 = undefined;
        let frame_buf: [8192]u8 = undefined;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expr,
                return_by_value: false,
                await_promise: true,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error) return PlaywrightError.ProtocolError;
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
        let js_buf: [4096]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryAllExpression(_.selector(), "return els;", &js_buf)?;
        let params_buf: [6144]u8 = undefined;
        let frame_buf: [8192]u8 = undefined;
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expr,
                return_by_value: false,
                await_promise: true,
            },
            &params_buf,
        ) catch return PlaywrightError.BufferTooSmall;
        const cmd_id = _.endpoint.sendCommand(_.session_id, req.method, req.params_json, &frame_buf) catch return PlaywrightError.ProtocolError;
        if (resp := _.endpoint.takeResponse(cmd_id)) {
            if (resp.is_error) return PlaywrightError.ProtocolError;
            if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                const arr_h = JSHandle.fromRemoteObjectJson(_.endpoint, _.session_id, result_obj);
                const props = arr_h.getProperties(alloc)?;
                defer {
                    for (p of props) {
                        alloc.free(p.name);
                    }
                    alloc.free(props);
                }
                let out: std.ArrayList(ElementHandle) = .empty;
                errdefer out.deinit(alloc);
                for (p of props) {
                    if (child := p.value.asElement()) {
                        out.append(alloc, child) catch return PlaywrightError.OutOfMemory;
                    }
                }
                return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
            }
        }
        return alloc.alloc(ElementHandle, 0) catch return PlaywrightError.OutOfMemory;
    }

    pub fn clickWithOptions(opts: ActionabilityOptions): ActionabilityReport!PlaywrightError {
        if (opts.strict) {
            _.enforceStrict()?;
        }
        const checks: [3]ActionabilityCheckKind = .{
            ActionabilityCheckKind.Visible,
            ActionabilityCheckKind.Stable,
            ActionabilityCheckKind.Enabled,
        };
        const report = ActionabilityEngine.waitForActionable(_.endpoint, _.session_id, _.selector(), &checks, opts)?;
        if (report.state != ActionabilityState.Done) {
            if (report.state == ActionabilityState.NotConnected) {
                return PlaywrightError.TargetNotFound;
            }
            return PlaywrightError.Timeout;
        }
        if (!opts.trial) {
            * = _.evalSelectorAction("if (!el) return false; el.click(); return true;")?;
        }
        return report;
    }

    pub fn ariaSnapshot(alloc: std.mem.Allocator): AriaSnapshot!PlaywrightError {
        if (_.endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;
        const sel = _.selector();
        if (sel.len == 0) return PlaywrightError.InvalidSelector;

        let js_buf: [6144]u8 = undefined;
        const expr = SelectorCompiler.toJsQueryExpression(sel, "return el;", &js_buf)?;

        const dyn_params = alloc.alloc(u8, expr.len * 6 + 256) catch return PlaywrightError.OutOfMemory;
        defer alloc.free(dyn_params);
        const req = RuntimeDomain.evaluate(
            _.endpoint.next_id,
            _.session_id,
            RuntimeEvaluateParams{
                expression: expr,
                return_by_value: false,
                await_promise: true,
                user_gesture: false,
            },
            dyn_params,
        ) catch return PlaywrightError.BufferTooSmall;
        const fbuf = alloc.alloc(u8, req.params_json.len + 256) catch return PlaywrightError.OutOfMemory;
        defer alloc.free(fbuf);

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
            let ax_fbuf: [256]u8 = undefined;
            if (ax_cid := _.endpoint.sendCommand(_.session_id, "Accessibility.getFullAXTree", "{}", &ax_fbuf) catch null) {
                if (ax_resp := _.endpoint.takeResponse(ax_cid)) {
                    if (!ax_resp.is_error) {
                        if (nodes_arr := CdpFrameScanner.extractTopLevelField(ax_resp.result_json, "nodes", false)) {
                            parseCdpAxNodesIntoSnapshot(alloc, &snap, nodes_arr, backend_id)?;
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
                alloc.free(txt);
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
                alloc.free(txt);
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
                alloc.free(val);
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
                alloc.free(attr);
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
}

pub fn expect(locator: Locator): LocatorAssertions {
    return LocatorAssertions.init(locator);
}
