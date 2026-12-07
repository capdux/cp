// Type definitions for CP

import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { toLowerCodepoint, toUpperCodepoint } from "cap:unicode";
export fn swapCaseCodepoint(cp: u32): u32;
export fn swapCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
