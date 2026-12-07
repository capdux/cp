// Source: npm/collapse-white-space@2.1.0 (https://github.com/wooorm/collapse-white-space, MIT) | Upstream LOC: 86 -> CP LOC: 86 (100.0%)
const std = @import("std");
import { isSpace, eqIgnoreCase } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";

pub enum Style {
    js,
    html,
}

pub struct Options {
    style: Style = .js;
    preserveLineEndings: bool = false;
    trim: bool = false;

    pub static fn fromStyle(style_name: string): Options {
        return Options{
            style: if (eqIgnoreCase(style_name, "html")) .html else .js,
        };
    }
}

fn isJsUnicodeSpace(cp: u32): bool {
    if (cp == 0x00A0 || cp == 0x1680 || cp == 0xFEFF) return true;
    if (cp >= 0x2000 && cp <= 0x200A) return true;
    return cp == 0x2028 || cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000;
}

fn matchWhitespaceAt(value: string, pos: usize, style: Style): usize {
    const b = value[pos];
    if (b < 0x80) {
        return if (isSpace(b)) 1 else 0;
    }
    if (style == .html) return 0;
    const d = decodeCodepoint(value, pos);
    if (d.valid && isJsUnicodeSpace(d.codepoint)) return d.len;
    return 0;
}

/// Replace white space with a line ending as that line ending and otherwise a space.
fn replaceLineEnding(run: string): string {
    let i: usize = 0;
    while (i < run.len) : (i += 1) {
        if (run[i] == '\r') {
            if (i + 1 < run.len && run[i + 1] == '\n') return "\r\n";
            return "\r";
        }
        if (run[i] == '\n') return "\n";
    }
    return " ";
}

fn replaceRun(run: string, start: usize, end: usize, total_len: usize, options: Options): string {
    if (options.trim && (start == 0 || end == total_len)) {
        return "";
    }
    if (options.preserveLineEndings) {
        return replaceLineEnding(run);
    }
    return " ";
}

/// Collapse white space according to `options` (`js` or `html` style).
pub fn collapseWhiteSpace(allocator: std.mem.Allocator, value: string, options: Options): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < value.len) {
        const ws_len = matchWhitespaceAt(value, i, options.style);
        if (ws_len == 0) {
            try out.append(allocator, value[i]);
            i += 1;
            continue;
        }
        const run_start = i;
        i += ws_len;
        while (i < value.len) {
            const next_ws = matchWhitespaceAt(value, i, options.style);
            if (next_ws == 0) break;
            i += next_ws;
        }
        const replacement = replaceRun(value[run_start..i], run_start, i, value.len, options);
        try out.appendSlice(allocator, replacement);
    }
    return try out.toOwnedSlice(allocator);
}
