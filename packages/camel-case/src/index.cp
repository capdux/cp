// Source: npm/camel-case@5.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 15 -> CP LOC: 17 (113.3%)
const std = @import("std");
import { Options as NoCaseOptions, split, freeWords, toLower } from "../../no-case/src/index.cp";
import { pascalCaseTransform, pascalCaseTransformMerge } from "../../pascal-case/src/index.cp";
pub struct Options { pub separateNumbers: bool = false, pub mergeAmbiguousCharacters: bool = false }
pub fn camelCaseTransform(alloc: std.mem.Allocator, input: []const u8, index: usize): ![]u8 {
    return if (index == 0) toLower(alloc, input) else pascalCaseTransform(alloc, input, index);
}
pub fn camelCaseTransformMerge(alloc: std.mem.Allocator, input: []const u8, index: usize): ![]u8 {
    return if (index == 0) toLower(alloc, input) else pascalCaseTransformMerge(alloc, input);
}
pub fn camelCase(alloc: std.mem.Allocator, input: []const u8, options: Options): ![]u8 {
    const words = try split(alloc, input, NoCaseOptions{ .separateNumbers = options.separateNumbers }); defer freeWords(alloc, words);
    let out: std.ArrayListUnmanaged(u8) = .empty; errdefer out.deinit(alloc);
    for (i of 0..words.len) { const p = if (options.mergeAmbiguousCharacters) try camelCaseTransformMerge(alloc, words[i], i) else try camelCaseTransform(alloc, words[i], i); defer alloc.free(p); try out.appendSlice(alloc, p); }
    return out.toOwnedSlice(alloc);
}
