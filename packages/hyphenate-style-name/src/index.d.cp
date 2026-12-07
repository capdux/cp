// Type definitions for CP

import { toLowerByte } from "cap:ascii";
export fn hyphenateStyleName(alloc: std.mem.Allocator, name: string): ![]u8;
