// Type definitions for CP

import { readFileSync } from "cap:fs";
import { md5 } from "cap:crypto";
export fn getCacheKey(allocator: std.mem.Allocator, files: &[]&[]u8): ![]u8;
