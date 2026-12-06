// Type definitions for CP

import { cp_rolldown_version, cp_rolldown_bundle, cp_rolldown_free } from "./_rolldown.cp";
export error RolldownError { BundleFailed, OutOfMemory }

export fn version(): &[]u8;
export fn bundle(alloc: std.mem.Allocator, config_json: &[]u8): ![]u8;
export fn bundleEntry(alloc: std.mem.Allocator, cwd: &[]u8, input: &[]u8, out_dir: &[]u8, minify: bool): ![]u8;
