// Source: crates.io/unicode-normalization-alignments@0.1.12 (https://github.com/n1t0/unicode-normalization, MIT/Apache-2.0) | Upstream LOC: 23816 -> CP LOC: 24368 (102.3%)
const std = @import("std");

import { AlignedChar, Decompositions } from "./decompose.cp";
import { Recompositions } from "./recompose.cp";
import { StreamSafe } from "./stream_safe.cp";

export {
    UNICODE_VERSION_MAJOR,
    UNICODE_VERSION_MINOR,
    UNICODE_VERSION_PATCH,
    IsNormalized,
} from "./tables_types.cp";
export {
    canonicalCombiningClass,
    isCombiningMark,
    streamSafeTrailingNonstarters,
} from "./lookups.cp";
export {
    DecompBuf,
    decomposeCanonical,
    decomposeCompatible,
    compose,
    isHangulSyllable,
    hangulDecompositionLength,
    composeHangul,
} from "./normalize.cp";
export { AlignedChar, DecompositionType, Decompositions } from "./decompose.cp";
export { Recompositions } from "./recompose.cp";
export {
    MAX_NONSTARTERS,
    COMBINING_GRAPHEME_JOINER,
    DecompositionInfo,
    classifyNonstarters,
    StreamSafe,
} from "./stream_safe.cp";
export {
    isNfcQuick,
    isNfkcQuick,
    isNfdQuick,
    isNfkdQuick,
    isNfcStreamSafeQuick,
    isNfdStreamSafeQuick,
    isNfc,
    isNfkc,
    isNfd,
    isNfkd,
    isNfcStreamSafe,
    isNfdStreamSafe,
} from "./quick_check.cp";

fn appendUtf8(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21): !void {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &buf) catch return;
    try out.appendSlice(allocator, buf[0..n]);
}

/// Normalizes `s` to NFD and returns a newly allocated UTF-8 string.
pub fn nfd(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let it = Decompositions.initCanonical(allocator, s);
    defer it.deinit();
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    while (item := try it.next()) {
        try appendUtf8(allocator, &out, item.ch);
    }
    return out.toOwnedSlice(allocator);
}

/// Normalizes `s` to NFKD and returns a newly allocated UTF-8 string.
pub fn nfkd(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let it = Decompositions.initCompatible(allocator, s);
    defer it.deinit();
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    while (item := try it.next()) {
        try appendUtf8(allocator, &out, item.ch);
    }
    return out.toOwnedSlice(allocator);
}

/// Normalizes `s` to NFC and returns a newly allocated UTF-8 string.
pub fn nfc(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let it = Recompositions.initCanonical(allocator, s);
    defer it.deinit();
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    while (item := try it.next()) {
        try appendUtf8(allocator, &out, item.ch);
    }
    return out.toOwnedSlice(allocator);
}

/// Normalizes `s` to NFKC and returns a newly allocated UTF-8 string.
pub fn nfkc(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let it = Recompositions.initCompatible(allocator, s);
    defer it.deinit();
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    while (item := try it.next()) {
        try appendUtf8(allocator, &out, item.ch);
    }
    return out.toOwnedSlice(allocator);
}

/// Applies the Stream-Safe Text Process (UAX15-D4) to `s`.
pub fn streamSafe(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let it = StreamSafe.init(s);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    while (ch := it.next()) {
        try appendUtf8(allocator, &out, ch);
    }
    return out.toOwnedSlice(allocator);
}

/// Collects NFC characters paired with alignment deltas.
pub fn nfcAligned(allocator: std.mem.Allocator, s: []const u8): ![]AlignedChar {
    let it = Recompositions.initCanonical(allocator, s);
    defer it.deinit();
    let out: std.ArrayListUnmanaged(AlignedChar) = .empty;
    errdefer out.deinit(allocator);
    while (item := try it.next()) {
        try out.append(allocator, item);
    }
    return out.toOwnedSlice(allocator);
}

/// Collects NFD characters paired with alignment deltas.
pub fn nfdAligned(allocator: std.mem.Allocator, s: []const u8): ![]AlignedChar {
    let it = Decompositions.initCanonical(allocator, s);
    defer it.deinit();
    let out: std.ArrayListUnmanaged(AlignedChar) = .empty;
    errdefer out.deinit(allocator);
    while (item := try it.next()) {
        try out.append(allocator, item);
    }
    return out.toOwnedSlice(allocator);
}
