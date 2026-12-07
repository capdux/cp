// Type definitions for CP

import { isAlnum, hexVal, strEq } from "cap:ascii";
import { Hex } from "cap:encoding";
export fn toArrayBytes(alloc: std.mem.Allocator, msg: &[]u8): ![]u8;
export fn toArray(alloc: std.mem.Allocator, msg: &[]u8, enc: (&[]u8)?): ![]u8;
export fn zero2(alloc: std.mem.Allocator, word: &[]u8): ![]u8;
export fn toHex(alloc: std.mem.Allocator, msg: &[]u8): ![]u8;
export fn encode(alloc: std.mem.Allocator, arr: &[]u8, enc: (&[]u8)?): ![]u8;
