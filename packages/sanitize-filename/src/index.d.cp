// Type definitions for CP

import { eqIgnoreCase, isDigit } from "cap:ascii";
import { decodeCodepoint, floorCharBoundary } from "cap:utf8";
export class Options {
    replacement: &[]u8,
}

export fn isIllegalChar(ch: u8): bool;
export fn isOnlyDots(s: &[]u8): bool;
export fn isWindowsReserved(s: &[]u8): bool;
export fn replaceTrailingDotsAndSpaces(allocator: std.mem.Allocator, str: &[]u8, replacement: &[]u8): ![]u8;
export fn sanitizeOnce(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;
export fn sanitize(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;
