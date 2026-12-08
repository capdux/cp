// Type definitions for CP

import { CompressionLevel, compressToVec } from "./encoder.cp";
import { decompressToVec } from "./decoder.cp";
export fn compress(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn decompress(alloc: std.mem.Allocator, compressed: &[]u8): ![]u8;
