// Type definitions for CP

import { PercentEncoding } from "cap:url";
export fn strictUriEncodeToBuf(str: &[]u8, out: []u8): usize;
export fn strictUriEncode(alloc: std.mem.Allocator, str: &[]u8): ![]u8;
