// Type definitions for CP

import { Report } from "./handler.cp";
import { HookBuilder, HooksPair } from "./config.cp";
export fn eyre(alloc: std.mem.Allocator, message: &[]u8): !Report;
export fn defaultHooks(alloc: std.mem.Allocator): !HooksPair;
