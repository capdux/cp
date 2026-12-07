// jju/src/utils.cp — Utility helpers for JSON5 file loading and JSON error diagnostics
const std = @import("std");
import { parse, diagnoseError, ParseOptions, ErrorDetail } from "./parse.cp";

/// Parse a JSON5 string with strict JSON mode to produce a detailed syntax error position
/// (CP equivalent of `jju.utils.patch_JSON_parse`).
pub fn diagnoseJsonError(allocator: std.mem.Allocator, text: string): !ErrorDetail? {
    return try diagnoseError(allocator, text, ParseOptions{
        mode: .json,
        legacy: true,
        reserved_keys: .replace,
    });
}

/// Parse a JSON5 source buffer (CP equivalent of `jju.utils.register` loader).
pub fn parseJson5Buffer(allocator: std.mem.Allocator, content: string): !std.json.Value {
    return try parse(allocator, content, ParseOptions{ mode: .json5 });
}

/// Read and parse a `.json5` file from disk using the provided allocator.
pub fn parseJson5File(allocator: std.mem.Allocator, io: std.Io, path: string): !std.json.Value {
    const content = try std.Io.Dir.cwd().readFileAlloc(io, path, allocator, .unlimited);
    return try parse(allocator, content, ParseOptions{ mode: .json5 });
}
