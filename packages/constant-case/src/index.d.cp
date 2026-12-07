// Type definitions for CP

import { Options as NoCaseOptions, split, freeWords } from "../../no-case/src/index.cp";
import { upperCase, localeUpperCase } from "../../upper-case/src/index.cp";
export fn constantCase(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;
