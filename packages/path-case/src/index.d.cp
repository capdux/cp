// Type definitions for CP

import { Options as NoCaseOptions, noCaseWithDelimiter } from "../../no-case/src/index.cp";
export fn pathCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn pathCaseWithOptions(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;
