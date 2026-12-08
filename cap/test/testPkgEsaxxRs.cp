// Comprehensive tests for packages/esaxx-rs (crates.io/esaxx-rs@0.1.10)
const std = @import("std");
import {
    Suffix,
    SuffixItem,
    SuffixNode,
    suffix,
    suffixRs,
    suffixFromCodepoints,
    decodeUtf8Codepoints,
    encodeUtf8Codepoints,
    esaxxRs,
    saisxx,
    saisxxBwt,
    computeLcpArray,
    induceSa,
    hasHighBit,
    minimalAlphabetSize,
    validateAlphabet,
} from "../../packages/esaxx-rs/src/index.cp";

fn expectEqUsize(actual: usize, expected: usize): !void {
    if (actual != expected) {
        std.debug.print("FAIL: expected {d}, got {d}\n", .{ expected, actual });
        return error.TestExpectedEqual;
    }
}

fn expectEqU32(actual: u32, expected: u32): !void {
    if (actual != expected) {
        std.debug.print("FAIL: expected {d}, got {d}\n", .{ expected, actual });
        return error.TestExpectedEqual;
    }
}

fn expectEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("FAIL: expected '{s}', got '{s}'\n", .{ expected, actual });
        return error.TestExpectedEqual;
    }
}

fn testAbracadabra(alloc: std.mem.Allocator): !void {
    let s = try suffixRs(alloc, "abracadabra");
    defer s.deinit();
    try expectEqUsize(s.len(), 5);

    const expected_sa: [11]usize = [10, 7, 0, 3, 5, 8, 1, 4, 6, 9, 2];
    for (i of 0..expected_sa.len) {
        try expectEqUsize(s.sa[i], expected_sa[i]);
    }

    let it = s.iter();
    try expectEqUsize(it.remaining(), 5);

    const item0 = it.next().?;
    const str0 = try encodeUtf8Codepoints(alloc, item0.chars);
    defer alloc.free(str0);
    try expectEqStr(str0, "abra");
    try expectEqU32(item0.freq, 2);

    const item1 = it.next().?;
    const str1 = try encodeUtf8Codepoints(alloc, item1.chars);
    defer alloc.free(str1);
    try expectEqStr(str1, "a");
    try expectEqU32(item1.freq, 5);

    const item2 = it.next().?;
    const str2 = try encodeUtf8Codepoints(alloc, item2.chars);
    defer alloc.free(str2);
    try expectEqStr(str2, "bra");
    try expectEqU32(item2.freq, 2);

    const item3 = it.next().?;
    const str3 = try encodeUtf8Codepoints(alloc, item3.chars);
    defer alloc.free(str3);
    try expectEqStr(str3, "ra");
    try expectEqU32(item3.freq, 2);

    const item4 = it.next().?;
    const str4 = try encodeUtf8Codepoints(alloc, item4.chars);
    defer alloc.free(str4);
    try expectEqStr(str4, "");
    try expectEqU32(item4.freq, 11);

    if (it.next() != null) return error.TestUnexpectedResult;
    try expectEqUsize(it.remaining(), 0);
}

fn testLoremIpsum(alloc: std.mem.Allocator): !void {
    const text = "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the industry's standard dummy text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to make a type specimen book. It has survived not only five centuries, but also the leap into electronic typesetting, remaining essentially unchanged. It was popularised in the 1960s with the release of Letraset sheets containing Lorem Ipsum passages, and more recently with desktop publishing software like Aldus PageMaker including versions of Lorem Ipsum.";
    let s = try suffix(alloc, text);
    defer s.deinit();

    try expectEqUsize(s.chars.len, 574);
    try expectEqUsize(s.len(), 260);
    const node0 = s.getNode(0).?;
    if (node0.freq() < 2) return error.TestUnexpectedResult;
}

fn testUtf8AndEdges(alloc: std.mem.Allocator): !void {
    let empty_s = try suffixRs(alloc, "");
    defer empty_s.deinit();
    try expectEqUsize(empty_s.len(), 0);
    if (!empty_s.isEmpty()) return error.TestUnexpectedResult;

    let single_s = try suffixRs(alloc, "x");
    defer single_s.deinit();
    try expectEqUsize(single_s.chars.len, 1);
    try expectEqUsize(single_s.sa[0], 0);

    let utf8_s = try suffixRs(alloc, "你好世界你好");
    defer utf8_s.deinit();
    try expectEqUsize(utf8_s.chars.len, 6);
    let found_nihao: bool = false;
    let it = utf8_s.iter();
    while (item := it.next()) {
        const sub = try encodeUtf8Codepoints(alloc, item.chars);
        defer alloc.free(sub);
        if (std.mem.eql(u8, sub, "你好") && item.freq == 2) {
            found_nihao = true;
        }
    }
    if (!found_nihao) return error.TestUnexpectedResult;
}

fn testLowLevelSaisLcpBwt(alloc: std.mem.Allocator): !void {
    const chars = try decodeUtf8Codepoints(alloc, "abracadabra");
    defer alloc.free(chars);

    let c: [256]usize = std.mem.zeroes([256]usize);
    let b: [256]usize = std.mem.zeroes([256]usize);
    let sa: [11]usize = [0, 0, 3, 5, 7, 0, 0, 0, 0, 0, 0];
    induceSa(chars, sa[0..], b[0..], c[0..], chars.len, 256);
    const expected_sa: [11]usize = [10, 7, 0, 3, 5, 8, 1, 4, 6, 9, 2];
    for (i of 0..expected_sa.len) {
        try expectEqUsize(sa[i], expected_sa[i]);
    }

    let lcp: [11]usize = std.mem.zeroes([11]usize);
    try computeLcpArray(alloc, chars, sa[0..], lcp[0..]);
    try expectEqUsize(lcp[1], 1);
    try expectEqUsize(lcp[2], 4);

    let bwt_out: [11]u32 = std.mem.zeroes([11]u32);
    let bwt_sa: [11]usize = std.mem.zeroes([11]usize);
    const pidx = try saisxxBwt(alloc, chars, bwt_out[0..], bwt_sa[0..], chars.len, 256);
    if (pidx == 0 || pidx > chars.len) return error.TestUnexpectedResult;

    try expectEqUsize(minimalAlphabetSize(chars), usize('r') + 1);
    try validateAlphabet(chars, 256);
    if (hasHighBit(42)) return error.TestUnexpectedResult;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testAbracadabra(alloc);
    try testLoremIpsum(alloc);
    try testUtf8AndEdges(alloc);
    try testLowLevelSaisLcpBwt(alloc);
    std.debug.print("testPkgEsaxxRs: ALL TESTS PASSED\n", .{});
}
