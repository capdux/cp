// Type definitions for CP

import { decodeCodepoint, floorCharBoundary, isCharBoundary, isValidUtf8 } from "cap:utf8";
export fn truncate(input: &[]u8, byteLength: usize): &[]u8;
export fn truncateFast(input: &[]u8, byteLength: usize): &[]u8;
export fn truncateAlloc(alloc: std.mem.Allocator, input: &[]u8, byteLength: usize): ![]u8;
export fn truncatedByteLen(input: &[]u8, byteLength: usize): usize;
export fn isTruncated(input: &[]u8, byteLength: usize): bool;
