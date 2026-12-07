// Type definitions for CP

import { AlignedChar, Decompositions } from "./decompose.cp";
import { Recompositions } from "./recompose.cp";
import { StreamSafe } from "./stream_safe.cp";
export fn appendUtf8(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;
export fn nfd(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn nfkd(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn nfc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn nfkc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn streamSafe(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn nfcAligned(allocator: std.mem.Allocator, s: &[]u8): ![]AlignedChar;
export fn nfdAligned(allocator: std.mem.Allocator, s: &[]u8): ![]AlignedChar;
