// Type definitions for CP

import { cp_biome_version, cp_biome_format_js, cp_biome_format_json, cp_biome_free } from "./_biome.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error BiomeError { FormatFailed, OutOfMemory }

export fn version(): &[]u8;
export fn formatJs(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8): ![]u8;
export fn formatJson(alloc: std.mem.Allocator, code: &[]u8): ![]u8;
export fn isJsLikeExt(ext: &[]u8): bool;
export fn biomeFormatVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn biomeFormatPlugin(): TaskPlugin;
