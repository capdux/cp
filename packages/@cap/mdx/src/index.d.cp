// Type definitions for CP

import { cp_mdx_version, cp_mdx_compile, cp_mdx_free } from "./_mdx.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error MdxError { CompileFailed, OutOfMemory }

export class MdxOutput {
    code: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn version(): &[]u8;
export fn compile(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !MdxOutput;
export fn mdxVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn mdxPlugin(): TaskPlugin;
