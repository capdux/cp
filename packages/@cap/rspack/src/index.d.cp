// Type definitions for CP

import { cp_rspack_version, cp_rspack_build, cp_rspack_free } from "./_rspack.cp";
export error RspackError { BuildFailed, OutOfMemory }

export fn version(): &[]u8;
export fn build(alloc: std.mem.Allocator, config_json: &[]u8): ![]u8;
export fn bundleEntry(alloc: std.mem.Allocator, context_dir: &[]u8, entry: &[]u8, out_dir: &[]u8, out_filename: &[]u8, sourcemap: bool): ![]u8;
