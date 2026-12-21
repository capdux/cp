// Source: npm/header-case@3.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 8 -> CP LOC: 9 (112.5%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Options as NoCaseOptions, split, freeWords, toLower } from "../../no-case/src/index.cp";
pub const Options = NoCaseOptions;
pub fn headerCaseWithOptions(alloc: std.mem.Allocator, input: []const u8, options: Options): ![]u8 {
    const words = try split(alloc, input, options); defer freeWords(alloc, words);
    let out = OwnedBytes.init(alloc); errdefer out.deinit();
    for (i of 0..words.len) { if (i > 0) try out.appendByte('-'); let lo = try toLower(alloc, words[i]); defer unsafe { alloc.free(lo); } if (lo.len > 0) lo[0] = std.ascii.toUpper(lo[0]); try out.appendSlice(lo); } return out.toOwnedSlice(); }
pub fn headerCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 { return headerCaseWithOptions(alloc, input, Options{}); }
