// Type definitions for CP

import { cp_lcss_version, cp_lcss_transform, cp_lcss_bundle, cp_lcss_free } from "./_lightningcss.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error LightningCssError { TransformFailed, BundleFailed, OutOfMemory }

export class CssOutput {
    code: []u8,
    map: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn version(): &[]u8;
export fn transform(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !CssOutput;
export fn bundle(alloc: std.mem.Allocator, entry_path: &[]u8, opts_json: &[]u8): !CssOutput;
export fn lightningCssVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn lightningCssPlugin(): TaskPlugin;
