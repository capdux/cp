// Type definitions for CP

import { cp_swc_version, cp_swc_transform, cp_swc_minify, cp_swc_free } from "./_swc.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error SwcError { TransformFailed, MinifyFailed, OutOfMemory }

export class SwcOutput {
    code: []u8,
    map: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn version(): &[]u8;
export fn transform(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !SwcOutput;
export fn minify(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !SwcOutput;
export fn swcTransformVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn swcMinifyVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn swcTransformPlugin(): TaskPlugin;
export fn swcMinifyPlugin(): TaskPlugin;
