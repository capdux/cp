// Type definitions for CP

import { toUpperByte, eqIgnoreCase } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
export fn startsWithAt(s: string, pos: usize, prefix: string): bool;
export fn upperCodepoint(cp: u32): u32;
export fn upperCase(allocator: std.mem.Allocator, str: string): ![]u8;
export fn localeUpperCase(allocator: std.mem.Allocator, str: string, locale: string): ![]u8;
