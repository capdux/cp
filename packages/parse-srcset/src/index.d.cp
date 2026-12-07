// Type definitions for CP

import { isDigit } from "cap:ascii";
export class SrcsetCandidate {
    url: &[]u8,
    w: u64?,
    d: f64?,
    h: u64?,
}

export fn isSpace(c: u8): bool;
export fn isValidNonNegativeInteger(s: &[]u8): bool;
export fn isValidFloatingPoint(s: &[]u8): bool;
export fn stripTrailingCommas(s: &[]u8): &[]u8;
export class SrcsetParser {
    input: &[]u8,
    pos: usize,
    candidates: std.ArrayListUnmanaged(SrcsetCandidate),
    descriptors: std.ArrayListUnmanaged([]const u8),
    fn skipCommasOrSpaces(_: auto);
    fn skipSpaces(_: auto);
    fn collectNotSpaces(_: auto): &[]u8;
    fn tokenize(_: auto, alloc: std.mem.Allocator, url: &[]u8): !void;
    fn parseDescriptors(_: auto, alloc: std.mem.Allocator, url: &[]u8): !void;
}

export fn parseSrcset(alloc: std.mem.Allocator, input: &[]u8): ![]SrcsetCandidate;
