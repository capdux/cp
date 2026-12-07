// Type definitions for CP

import { SystemInfo, readProcString } from "./error.cp";
import { KernelStats } from "./misc.cp";
export fn bootTimeSecs(alloc: std.mem.Allocator): !u64;
export fn currentSystemInfo(alloc: std.mem.Allocator): !SystemInfo;
export fn version(alloc: std.mem.Allocator): ![]u8;
