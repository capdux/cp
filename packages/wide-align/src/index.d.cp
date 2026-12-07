// Type definitions for CP

import { stringWidth } from "../../string-width/src/index.cp";
export fn isSpace(ch: u8): bool;
export fn trimLeft(s: &[]u8): &[]u8;
export fn trimRight(s: &[]u8): &[]u8;
export fn trimBoth(s: &[]u8): &[]u8;
export fn createPadding(alloc: std.mem.Allocator, width: usize): ![]u8;
export fn buildAligned(alloc: std.mem.Allocator, pad_left: usize, body: &[]u8, pad_right: usize): ![]u8;
export fn left(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;
export fn right(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;
export fn center(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;
