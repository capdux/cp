// Type definitions for CP

import { cp_sass_version, cp_sass_compile, cp_sass_compile_file, cp_sass_free } from "./_sass.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error SassError { CompileFailed, OutOfMemory }

export class SassOutput {
    css: []u8,
    map: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn version(): &[]u8;
export fn compile(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !SassOutput;
export fn compileFile(alloc: std.mem.Allocator, path: &[]u8, opts_json: &[]u8): !SassOutput;
export fn sassVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn sassPlugin(): TaskPlugin;
