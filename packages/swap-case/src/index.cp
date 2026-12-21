// Source: npm/swap-case@3.0.3 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 8 -> CP LOC: 9 (112.5%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { toLowerCodepoint, toUpperCodepoint } from "cap:unicode";
pub fn swapCaseCodepoint(cp: u32): u32 { const lo = toLowerCodepoint(cp); return if (cp == lo) toUpperCodepoint(cp) else lo; }
pub fn swapCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc); errdefer out.deinit();
    let i: usize = 0; while (i < input.len) { const d = decodeCodepoint(input, i); if (!d.valid) { try out.appendByte(input[i]); i += 1; continue; } let buf: [4]u8 = undefined; const n = encodeCodepoint(swapCaseCodepoint(d.codepoint), buf[0..4]); try out.appendSlice(buf[0..n]); i += d.len; }
    return out.toOwnedSlice(); }
