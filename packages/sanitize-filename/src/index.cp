// Source: npm/sanitize-filename@1.6.5 (https://github.com/parshap/node-sanitize-filename, WTFPL OR ISC) | Upstream LOC: 76 -> CP LOC: 87 (114.5%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, isDigit } from "cap:ascii";
import { decodeCodepoint, floorCharBoundary } from "cap:utf8";

pub struct Options {
    pub replacement: []const u8 = "",
}

fn isIllegalChar(ch: u8): bool {
    return ch == '/' || ch == '?' || ch == '<' || ch == '>' || ch == '\\' || ch == ':' || ch == '*' || ch == '|' || ch == '"';
}

fn isOnlyDots(s: []const u8): bool {
    if (s.len == 0) return false;
    for (i of 0..s.len) { if (s[i] != '.') return false; }
    return true;
}

fn isWindowsReserved(s: []const u8): bool {
    let base = s;
    for (i of 0..s.len) {
        if (s[i] == '.') {
            base = s[0..i];
            break;
        }
    }
    if (base.len == 3) {
        return eqIgnoreCase(base, "con") || eqIgnoreCase(base, "prn") || eqIgnoreCase(base, "aux") || eqIgnoreCase(base, "nul");
    }
    if (base.len >= 4 && (eqIgnoreCase(base[0..3], "com") || eqIgnoreCase(base[0..3], "lpt"))) {
        if (base.len == 4 && isDigit(base[3])) return true;
        if (base.len == 5 && base[3] == 0xc2 && (base[4] == 0xb9 || base[4] == 0xb2 || base[4] == 0xb3)) return true;
    }
    return false;
}

fn replaceTrailingDotsAndSpaces(allocator: std.mem.Allocator, str: []const u8, replacement: []const u8): ![]u8 {
    let end = str.len;
    while (end > 0 && (str[end - 1] == '.' || str[end - 1] == ' ')) end -= 1;
    if (end == str.len) return try unsafe { allocator.dupe(u8, str) };
    let out = try unsafe { allocator.alloc(u8, end + replacement.len) };
    @memcpy(out[0..end], str[0..end]);
    @memcpy(out[end .. end + replacement.len], replacement);
    return out;
}

fn sanitizeOnce(allocator: std.mem.Allocator, input: []const u8, replacement: []const u8): ![]u8 {
    let buf = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const decoded = decodeCodepoint(input, i);
        const step = if (decoded.len > 0) decoded.len else 1;
        const is_ctrl = decoded.codepoint <= 0x1f || (decoded.codepoint >= 0x80 && decoded.codepoint <= 0x9f);
        if ((step == 1 && isIllegalChar(input[i])) || is_ctrl) {
            try buf.appendSlice(replacement);
        } else {
            try buf.appendSlice(input[i .. i + step]);
        }
        i += step;
    }
    let stage1 = buf.items;
    let stage2: []u8 = undefined;
    if (isOnlyDots(stage1) || isWindowsReserved(stage1)) {
        stage2 = try unsafe { allocator.dupe(u8, replacement) };
    } else {
        stage2 = try replaceTrailingDotsAndSpaces(allocator, stage1, replacement);
    }
    defer { unsafe { allocator.free(stage2); } }

    const trunc_len = if (stage2.len > 255) floorCharBoundary(stage2, 255) else stage2.len;
    const trimmed = try replaceTrailingDotsAndSpaces(allocator, stage2[0..trunc_len], "");
    if (isWindowsReserved(trimmed)) {
        unsafe { allocator.free(trimmed); }
        return try unsafe { allocator.alloc(u8, 0) };
    }
    return trimmed;
}

/// Sanitize a string to be safe for use as a filename.
pub fn sanitize(allocator: std.mem.Allocator, input: []const u8, options: Options): ![]u8 {
    const output = try sanitizeOnce(allocator, input, options.replacement);
    if (options.replacement.len == 0) return output;
    defer { unsafe { allocator.free(output); } }
    return try sanitizeOnce(allocator, output, "");
}
