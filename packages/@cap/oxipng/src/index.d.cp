// Type definitions for CP

import { cp_oxipng_version, cp_oxipng_optimize, cp_oxipng_free } from "./_oxipng.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error OxipngError { OptimizeFailed, OutOfMemory }

export fn version(): &[]u8;
export fn optimize(alloc: std.mem.Allocator, png_bytes: &[]u8, level: u8): ![]u8;
export fn oxipngVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn oxipngPlugin(): TaskPlugin;
