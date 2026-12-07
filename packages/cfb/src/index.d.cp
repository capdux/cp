// Type definitions for CP

import { Version } from "./consts.cp";
import { CompoundFile, OpenOptions } from "./compound.cp";
export fn create(alloc: std.mem.Allocator): !CompoundFile;
export fn createWithVersion(alloc: std.mem.Allocator, ver: Version): !CompoundFile;
export fn open(alloc: std.mem.Allocator, data: &[]u8): !CompoundFile;
export fn openStrict(alloc: std.mem.Allocator, data: &[]u8): !CompoundFile;
