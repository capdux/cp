// Type definitions for CP

import { fillRandom } from "cap:crypto";
export fn randomBytesInto(buf: []u8): !void;
export fn randomBytes(allocator: std.mem.Allocator, size: u64): ![]u8;
export fn freeBytes(allocator: std.mem.Allocator, bytes: []u8);
