// Type definitions for CP

import { exists } from "cap:fs";
export fn defaultCheck(dir: &[]u8): bool;
export fn findRoot(alloc: std.mem.Allocator, start: &[]u8): []u8 ! FindRootError;
export fn findRootWithCheck(alloc: std.mem.Allocator, start: &[]u8, check: CheckFn): []u8 ! FindRootError;
