// Type definitions for CP

import { cp_oxfmt_version, cp_oxfmt_format, cp_oxfmt_free } from "./_oxfmt.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error OxfmtError { FormatFailed, OutOfMemory }

export fn version(): &[]u8;
export fn format(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): ![]u8;
export fn check(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !bool;
export fn oxfmtVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn oxfmtPlugin(): TaskPlugin;
