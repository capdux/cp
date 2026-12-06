// Type definitions for CP

import { cp_tw_version, cp_tw_compile, cp_tw_scan_and_compile, cp_tw_free } from "./_tailwind.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error TailwindError { CompileFailed, OutOfMemory }

export fn version(): &[]u8;
export fn compile(alloc: std.mem.Allocator, css: &[]u8, candidates: &[]u8, opts_json: &[]u8): ![]u8;
export fn scanAndCompile(alloc: std.mem.Allocator, css: &[]u8, scan_dir: &[]u8, opts_json: &[]u8): ![]u8;
export fn tailwindVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn tailwindPlugin(): TaskPlugin;
