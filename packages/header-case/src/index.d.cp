// Type definitions for CP

import { Options as NoCaseOptions, split, freeWords, toLower } from "../../no-case/src/index.cp";
export fn headerCaseWithOptions(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;
export fn headerCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
