// Type definitions for CP

import { cp_less_version, cp_less_compile, cp_less_free } from "./_less.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error LessError { CompileFailed, OutOfMemory }

export class LessOutput {
    css: []u8,
    map: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn version(): &[]u8;
export fn compile(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !LessOutput;
export fn lessVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn lessPlugin(): TaskPlugin;
