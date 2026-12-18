// Source: npm/no-case@4.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 53 -> CP LOC: 61 (115.1%)
const std = @import("std");
import { lowerCase, localeLowerCase } from "../../lower-case/src/index.cp";
pub struct Options { pub separateNumbers: bool = false, pub delimiter: []const u8 = " ", pub locale: []const u8 = "", pub prefixCharacters: []const u8 = "", pub suffixCharacters: []const u8 = "" }
fn isUpper(c: u21): bool { return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xD6) || (c >= 0xD8 && c <= 0xDE); }
fn isLower(c: u21): bool { return (c >= 'a' && c <= 'z') || (c >= 0xDF && c <= 0xF6) || (c >= 0xF8 && c <= 0xFF); }
fn isDigit(c: u21): bool { return c >= '0' && c <= '9'; }
fn isWord(c: u21): bool { return isUpper(c) || isLower(c) || isDigit(c); }
pub fn split(alloc: std.mem.Allocator, input: []const u8, options: Options): ![][]u8 {
    let words: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer { for (w of words.items) alloc.free(w); words.deinit(alloc); }
    let cps: std.ArrayListUnmanaged(u21) = .empty;
    defer cps.deinit(alloc);
    let it = std.unicode.Utf8View.initUnchecked(input).iterator();
    while (cp := it.nextCodepoint()) try cps.append(alloc, cp);
    let cur: std.ArrayListUnmanaged(u8) = .empty;
    defer cur.deinit(alloc);
    let i: usize = 0;
    while (i < cps.items.len) : (i += 1) {
        const c = cps.items[i];
        if (!isWord(c)) {
            if (cur.items.len > 0) try words.append(alloc, try cur.toOwnedSlice(alloc));
            continue;
        }
        if (cur.items.len > 0) {
            const p = cps.items[i - 1];
            const n: u21 = if (i + 1 < cps.items.len) cps.items[i + 1] else 0;
            const sep = (isLower(p) && isUpper(c)) || (isUpper(p) && isUpper(c) && isLower(n)) || (isDigit(p) && isUpper(c)) ||
                (options.separateNumbers && ((isDigit(p) && !isDigit(c)) || (!isDigit(p) && isDigit(c))));
            if (sep) try words.append(alloc, try cur.toOwnedSlice(alloc));
        }
        let buf: [4]u8 = undefined;
        const k = std.unicode.utf8Encode(c, &buf) catch continue;
        try cur.appendSlice(alloc, buf[0..k]);
    }
    if (cur.items.len > 0) try words.append(alloc, try cur.toOwnedSlice(alloc));
    return words.toOwnedSlice(alloc);
}
pub fn freeWords(alloc: std.mem.Allocator, words: [][]u8) { for (w of words) alloc.free(w); alloc.free(words); }
pub fn toLower(alloc: std.mem.Allocator, s: []const u8): ![]u8 { return lowerCase(alloc, s); }
pub fn toUpper(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try alloc.dupe(u8, s);
    for (i of 0..out.len) { out[i] = std.ascii.toUpper(out[i]); }
    return out;
}
pub fn noCaseWithDelimiter(alloc: std.mem.Allocator, input: []const u8, delimiter: []const u8, options: Options): ![]u8 {
    let prefixLen: usize = 0;
    if (options.prefixCharacters.len > 0) {
        while (prefixLen < input.len && std.mem.indexOfScalar(u8, options.prefixCharacters, input[prefixLen]) != null) : (prefixLen += 1) {}
    }
    let suffixStart: usize = input.len;
    if (options.suffixCharacters.len > 0) {
        while (suffixStart > prefixLen && std.mem.indexOfScalar(u8, options.suffixCharacters, input[suffixStart - 1]) != null) : (suffixStart -= 1) {}
    }
    const core = input[prefixLen..suffixStart];
    const words = try split(alloc, core, options);
    defer freeWords(alloc, words);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    if (prefixLen > 0) try out.appendSlice(alloc, input[0..prefixLen]);
    for (i of 0..words.len) {
        if (i > 0) try out.appendSlice(alloc, delimiter);
        const lo = if (options.locale.len > 0) try localeLowerCase(alloc, words[i], options.locale) else try lowerCase(alloc, words[i]);
        defer alloc.free(lo);
        try out.appendSlice(alloc, lo);
    }
    if (suffixStart < input.len) try out.appendSlice(alloc, input[suffixStart..]);
    return out.toOwnedSlice(alloc);
}
pub fn noCase(alloc: std.mem.Allocator, input: []const u8, options: Options): ![]u8 {
    return noCaseWithDelimiter(alloc, input, options.delimiter, options);
}