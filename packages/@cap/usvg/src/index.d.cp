// Type definitions for CP

import { cp_usvg_version, cp_usvg_simplify, cp_usvg_size, cp_usvg_free } from "./_usvg.cp";
export error UsvgError { ParseFailed, OutOfMemory }

export class SvgSize {
    width: f32,
    height: f32,
}

export fn version(): &[]u8;
export fn simplify(alloc: std.mem.Allocator, svg: &[]u8): ![]u8;
export fn getSize(svg: &[]u8): !SvgSize;
