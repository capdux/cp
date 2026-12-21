// Source: crates.io/spm_precompiled@0.1.4 (https://github.com/huggingface/spm_precompiled, Apache-2.0) | Upstream LOC: 227 -> CP LOC: 256 (112.8%)
// SentencePiece precompiled double-array trie (Darts::DoubleArray) and Unicode normalizer.

const std = @import("std");
import { readU32LE } from "cap:bin";
import { isValidUtf8, decodeCodepoint } from "cap:utf8";
import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";

pub type ArrayUnit = usize;

pub enum PrecompiledError {
    ParseError,
    NormalizedInvalidUtf8,
    InvalidBase64,
    OutOfMemory,
}

pub fn unitHasLeaf(unit: ArrayUnit): bool {
    return ((unit >> 8) & 1) == 1;
}

pub fn unitValue(unit: ArrayUnit): isize {
    return @intCast(unit & ((usize(1) << 31) - 1));
}

pub fn unitLabel(unit: ArrayUnit): usize {
    return unit & ((usize(1) << 31) | 0xFF);
}

pub fn unitOffset(unit: ArrayUnit): usize {
    const shift: u6 = @intCast((unit & (usize(1) << 9)) >> 6);
    return (unit >> 10) << shift;
}

/// SentencePiece Darts::DoubleArray trie over UTF-8 byte sequences.
pub struct DoubleArray {
    array: []ArrayUnit,

    pub static fn init(array: []ArrayUnit): DoubleArray {
        return DoubleArray { array: array };
    }

    pub static fn empty(): DoubleArray {
        return DoubleArray { array: &.{} };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.array.len > 0) {
            unsafe { alloc.free(_.array); }
            _.array = &.{};
        }
    }

    pub fn len(): usize {
        return _.array.len;
    }

    pub fn isEmpty(): bool {
        return _.array.len == 0;
    }

    /// Common prefix search returning all matched leaf values in prefix order.
    pub fn commonPrefixSearch(alloc: std.mem.Allocator, key: []const u8): std.mem.Allocator.Error![]isize {
        let results: std.ArrayList(isize) = .empty;
        errdefer results.deinit(alloc);
        if (_.array.len == 0) return results.toOwnedSlice(alloc);

        let node_pos: usize = 0;
        let unit: ArrayUnit = _.array[node_pos];
        node_pos ^= unitOffset(unit);

        for (c of key) {
            if (c == 0) break;
            node_pos ^= usize(c);
            if (node_pos >= _.array.len) return results.toOwnedSlice(alloc);
            unit = _.array[node_pos];
            if (unitLabel(unit) != usize(c)) return results.toOwnedSlice(alloc);
            node_pos ^= unitOffset(unit);
            if (unitHasLeaf(unit) && node_pos < _.array.len) {
                try results.append(alloc, unitValue(_.array[node_pos]));
            }
        }
        return results.toOwnedSlice(alloc);
    }

    /// Zero-allocation helper returning the first common-prefix match value.
    pub fn firstPrefixMatch(key: []const u8): isize? {
        if (_.array.len == 0) return null;
        let node_pos: usize = 0;
        let unit: ArrayUnit = _.array[node_pos];
        node_pos ^= unitOffset(unit);

        for (c of key) {
            if (c == 0) break;
            node_pos ^= usize(c);
            if (node_pos >= _.array.len) return null;
            unit = _.array[node_pos];
            if (unitLabel(unit) != usize(c)) return null;
            node_pos ^= unitOffset(unit);
            if (unitHasLeaf(unit) && node_pos < _.array.len) {
                return unitValue(_.array[node_pos]);
            }
        }
        return null;
    }
}

struct ParsedCharsmap {
    normalized_blob: []const u8,
    trie_blob: []ArrayUnit,
}

fn parseCharsmap(alloc: std.mem.Allocator, raw: []const u8): !ParsedCharsmap {
    const trie_size = readU32LE(raw, 0) orelse return error.ParseError;
    if ((trie_size % 4) != 0) return error.ParseError;
    const trie_byte_len: usize = usize(trie_size);
    if (4 + trie_byte_len > raw.len) return error.ParseError;

    const trie_char_size: usize = trie_byte_len / 4;
    let trie_blob = try unsafe { alloc.alloc(ArrayUnit, trie_char_size) };
    errdefer { unsafe { alloc.free(trie_blob); } }

    for (i of 0..trie_char_size) {
        const n = readU32LE(raw, 4 + i * 4) orelse return error.ParseError;
        trie_blob[i] = usize(n);
    }
    return ParsedCharsmap {
        normalized_blob: raw[4 + trie_byte_len..],
        trie_blob: trie_blob,
    };
}

fn isCombiningMark(cp: u32): bool {
    return (cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x1AB0 && cp <= 0x1AFF) ||
        (cp >= 0x1DC0 && cp <= 0x1DFF) || (cp >= 0x20D0 && cp <= 0x20FF) ||
        (cp >= 0xFE00 && cp <= 0xFE0F) || (cp >= 0xFE20 && cp <= 0xFE2F) || cp == 0x200D;
}

fn nextGraphemeLen(s: []const u8, offset: usize): usize {
    if (offset >= s.len) return 0;
    const first = decodeCodepoint(s, offset);
    let end: usize = offset + (if (first.len > 0) first.len else 1);
    if (first.codepoint == 0x0D && end < s.len && s[end] == 0x0A) return end + 1 - offset;
    while (end < s.len) {
        const next = decodeCodepoint(s, end);
        if (next.len == 0) break;
        if (next.codepoint == 0x200D) {
            end += next.len;
            if (end < s.len) {
                const after = decodeCodepoint(s, end);
                if (after.len > 0) end += after.len;
            }
            continue;
        }
        if (isCombiningMark(next.codepoint)) {
            end += next.len;
            continue;
        }
        break;
    }
    return end - offset;
}

/// SentencePiece precompiled normalizer embedding a DoubleArray trie and rewrite table.
pub struct Precompiled {
    precompiled_charsmap: []u8,
    normalized: []u8,
    trie: DoubleArray,

    pub static fn fromBytes(alloc: std.mem.Allocator, precompiled_charsmap: []const u8): !Precompiled {
        const parsed = try parseCharsmap(alloc, precompiled_charsmap);
        errdefer { unsafe { alloc.free(parsed.trie_blob); } }
        if (!isValidUtf8(parsed.normalized_blob)) return error.NormalizedInvalidUtf8;

        const raw_copy = try unsafe { alloc.dupe(u8, precompiled_charsmap) };
        errdefer { unsafe { alloc.free(raw_copy); } }
        const norm_copy = try unsafe { alloc.dupe(u8, parsed.normalized_blob) };
        errdefer { unsafe { alloc.free(norm_copy); } }

        return Precompiled {
            precompiled_charsmap: raw_copy,
            normalized: norm_copy,
            trie: DoubleArray.init(parsed.trie_blob),
        };
    }

    pub static fn from(alloc: std.mem.Allocator, precompiled_charsmap: []const u8): !Precompiled {
        return Precompiled.fromBytes(alloc, precompiled_charsmap);
    }

    pub static fn fromBase64(alloc: std.mem.Allocator, encoded: []const u8): !Precompiled {
        const decoded = decodeAlloc(alloc, encoded, Base64Variant.Standard) catch return error.InvalidBase64;
        defer { unsafe { alloc.free(decoded); } }
        return Precompiled.fromBytes(alloc, decoded);
    }

    pub fn toBase64(alloc: std.mem.Allocator): ![]u8 {
        return encodeAlloc(alloc, _.precompiled_charsmap, Base64Variant.Standard);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.precompiled_charsmap.len > 0) unsafe { alloc.free(_.precompiled_charsmap); }
        if (_.normalized.len > 0) unsafe { alloc.free(_.normalized); }
        _.trie.deinit(alloc);
        _.precompiled_charsmap = &.{};
        _.normalized = &.{};
    }

    /// Transforms a single chunk via the trie, returning the NUL-terminated rewrite slice.
    pub fn transform(chunk: []const u8): ([]const u8)? {
        const first_val = _.trie.firstPrefixMatch(chunk) orelse return null;
        if (first_val < 0) return null;
        const index: usize = @intCast(first_val);
        if (index >= _.normalized.len) return null;
        let index2: usize = index;
        while (index2 < _.normalized.len && _.normalized[index2] != 0) {
            index2 += 1;
        }
        return _.normalized[index..index2];
    }

    /// Normalizes `original` using SentencePiece grapheme-level + char-level fallback lookup.
    pub fn normalizeString(alloc: std.mem.Allocator, original: []const u8): std.mem.Allocator.Error![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.ensureTotalCapacity(alloc, original.len);

        let pos: usize = 0;
        while (pos < original.len) {
            const glen = nextGraphemeLen(original, pos);
            const grapheme = original[pos..pos + glen];
            pos += glen;

            if (grapheme.len < 6) {
                if (norm := _.transform(grapheme)) {
                    try out.appendSlice(alloc, norm);
                    continue;
                }
            }

            let cpos: usize = 0;
            while (cpos < grapheme.len) {
                const decoded = decodeCodepoint(grapheme, cpos);
                const clen: usize = if (decoded.len > 0) decoded.len else 1;
                const part = grapheme[cpos..cpos + clen];
                cpos += clen;
                if (norm := _.transform(part)) {
                    try out.appendSlice(alloc, norm);
                } else {
                    try out.appendSlice(alloc, part);
                }
            }
        }
        return out.toOwnedSlice(alloc);
    }
}
