// Type definitions for CP

import {  } from "./cache.cp";
import {  } from "./x86.cp";
import {  } from "./arch_other.cp";
export fn detectedFeatureNames(allocator: std.mem.Allocator): ![]&[]u8;
export fn hostArchName(): &[]u8;
export fn isHostX86(): bool;
