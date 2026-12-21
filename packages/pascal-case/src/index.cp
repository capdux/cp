// Source: npm/pascal-case@4.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 12 -> CP LOC: 14 (116.7%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Options as NoCaseOptions, split, freeWords, toLower } from "../../no-case/src/index.cp";
pub struct Options { pub separateNumbers: bool = false, pub mergeAmbiguousCharacters: bool = false }
pub fn pascalCaseTransform(alloc: std.mem.Allocator, input: []const u8, index: usize): ![]u8 {
    if (input.len == 0) return unsafe { alloc.alloc(u8, 0) };
    let lo = try toLower(alloc, input);
    if (index > 0 && lo[0] >= '0' && lo[0] <= '9') { defer unsafe { alloc.free(lo); } return std.fmt.allocPrint(alloc, "_{s}", .{lo}); }
    lo[0] = std.ascii.toUpper(lo[0]); return lo; }
pub fn pascalCaseTransformMerge(alloc: std.mem.Allocator, input: []const u8): ![]u8 { return pascalCaseTransform(alloc, input, 0); }
pub fn pascalCaseWithOptions(alloc: std.mem.Allocator, input: []const u8, options: Options): ![]u8 {
    const words = try split(alloc, input, NoCaseOptions{ .separateNumbers = options.separateNumbers }); defer freeWords(alloc, words);
    let out = OwnedBytes.init(alloc); errdefer out.deinit(); for (i of 0..words.len) { const p = try pascalCaseTransform(alloc, words[i], if (options.mergeAmbiguousCharacters) 0 else i); defer unsafe { alloc.free(p); } try out.appendSlice(p); } return out.toOwnedSlice(); }
pub fn pascalCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 { return pascalCaseWithOptions(alloc, input, Options{}); }
