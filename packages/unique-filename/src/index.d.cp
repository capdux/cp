// Type definitions for CP

import { uniqueSlugBuf } from "unique-slug";
export fn uniqueFilename(allocator: std.mem.Allocator, filepath: &[]u8, prefix: (&[]u8)?, uniq: (&[]u8)?): ![]u8;
export fn uniqueTempFile(allocator: std.mem.Allocator, filepath: &[]u8): ![]u8;
