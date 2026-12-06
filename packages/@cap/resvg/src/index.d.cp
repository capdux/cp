// Type definitions for CP

import { cp_resvg_version, cp_resvg_render_png, cp_resvg_free } from "./_resvg.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error ResvgError { RenderFailed, OutOfMemory }

export fn version(): &[]u8;
export fn renderPng(alloc: std.mem.Allocator, svg: &[]u8, width: u32, height: u32): ![]u8;
export fn svgToPngVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn svgToPngPlugin(): TaskPlugin;
