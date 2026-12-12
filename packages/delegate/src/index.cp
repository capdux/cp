// Source: crates.io/delegate@0.13.5 (https://github.com/kobzol/rust-delegate, MIT OR Apache-2.0) | Upstream LOC: 1740 -> CP LOC: 1415 (81.3%)
// `delegate!` procedural macro engine for Rust method/field/trait/const delegation.

const std = @import("std");
export * from "./attributes.cp";
export * from "./inputs.cp";
export * from "./codegen.cp";
export * from "./parser.cp";

import { DelegateError } from "./attributes.cp";
import { DelegatedSegment } from "./inputs.cp";
import { expandDelegationBlock } from "./codegen.cp";

/// Validate a raw `delegate!` segment header keyword (`to` vs deprecated `target`).
pub fn validateSegmentKeyword(raw_header: []const u8): ![]const u8 {
    const t = std.mem.trim(u8, raw_header, " \t\r\n");
    if (std.mem.startsWith(u8, t, "target") and (t.len == 6 or t[6] == ' ' or t[6] == '\t')) {
        return DelegateError.DeprecatedTargetKeyword;
    }
    if (!std.mem.startsWith(u8, t, "to") or (t.len > 2 and t[2] != ' ' and t[2] != '\t')) {
        return DelegateError.ExpectedToKeyword;
    }
    return std.mem.trim(u8, t[2..], " \t\r\n");
}

/// Top-level `delegate!` expander entry point.
pub fn delegate(allocator: std.mem.Allocator, segments: []const DelegatedSegment): ![]u8 {
    return expandDelegationBlock(allocator, segments);
}

/// Count total delegated methods across all segments in a `delegate!` block.
pub fn totalDelegatedMethods(segments: []const DelegatedSegment): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < segments.len) {
        total += segments[i].methods.len;
        i += 1;
    }
    return total;
}

/// Parse tolerant outer attributes (`#[attr]` / `#[await(true)]` / `#[expr(...)]`) from the prefix of `src`.
pub fn extractOuterAttributes(allocator: std.mem.Allocator, src: []const u8): !struct { attrs: [][]const u8, rest: []const u8 } {
    let attrs: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer attrs.deinit(allocator);

    let i: usize = 0;
    while (i < src.len) {
        while (i < src.len and (src[i] == ' ' or src[i] == '\t' or src[i] == '\r' or src[i] == '\n')) : (i += 1) {}
        if (i + 1 >= src.len or src[i] != '#' or src[i + 1] != '[') break;
        const inner_start = i + 2;
        let depth: usize = 1;
        let p = inner_start;
        while (p < src.len and depth > 0) {
            if (src[p] == '[') depth += 1;
            if (src[p] == ']') depth -= 1;
            p += 1;
        }
        if (depth != 0) return DelegateError.ParseError;
        try attrs.append(allocator, std.mem.trim(u8, src[inner_start .. p - 1], " \t\r\n"));
        i = p;
    }
    return .{ .attrs = try attrs.toOwnedSlice(allocator), .rest = std.mem.trimStart(u8, src[i..], " \t\r\n") };
}
