// Source: npm/sentence-case@4.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 12 -> CP LOC: 12 (100.0%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { decodeCodepoint } from "cap:utf8";
import { Options as NoCaseOptions, split, freeWords } from "../../no-case/src/index.cp";
import { upperCase, localeUpperCase } from "../../upper-case/src/index.cp";
import { lowerCase, localeLowerCase } from "../../lower-case/src/index.cp";
pub const Options = NoCaseOptions;
pub fn sentenceCase(alloc: std.mem.Allocator, input: []const u8, options: Options): ![]u8 {
    const ws = try split(alloc, input, options); defer freeWords(alloc, ws);
    let out = OwnedBytes.init(alloc); errdefer out.deinit();
    for (i of 0..ws.len) { if (i > 0) try out.appendByte(' '); if (i == 0 && ws[i].len > 0) { const d = decodeCodepoint(ws[i], 0); const n: usize = if (d.valid && d.len > 0) d.len else 1; const h = if (options.locale.len > 0) try localeUpperCase(alloc, ws[i][0..n], options.locale) else try upperCase(alloc, ws[i][0..n]); defer unsafe { alloc.free(h); } const t = if (options.locale.len > 0) try localeLowerCase(alloc, ws[i][n..], options.locale) else try lowerCase(alloc, ws[i][n..]); defer unsafe { alloc.free(t); } try out.appendSlice(h); try out.appendSlice(t); } else { const lo = if (options.locale.len > 0) try localeLowerCase(alloc, ws[i], options.locale) else try lowerCase(alloc, ws[i]); defer unsafe { alloc.free(lo); } try out.appendSlice(lo); } }
    return out.toOwnedSlice(); }
