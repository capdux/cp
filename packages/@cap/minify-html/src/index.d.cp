// Type definitions for CP

import { cp_mhtml_version, cp_mhtml_minify, cp_mhtml_free } from "./_minify_html.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error MinifyHtmlError { MinifyFailed, OutOfMemory }

export fn version(): &[]u8;
export fn minify(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): ![]u8;
export fn minifyHtmlVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn minifyHtmlPlugin(): TaskPlugin;
