// Type definitions for CP

import { getValue, getValueSegments, GetOptions } from "../../get-value/src/index.cp";
import { has } from "../../has-values/src/index.cp";
export fn isObject(val: std.json.Value): bool;
export fn hasValue(alloc: std.mem.Allocator, obj: std.json.Value, path: &[]u8, options: HasValueOptions): !bool;
export fn hasValueSegments(alloc: std.mem.Allocator, obj: std.json.Value, segs: &[]&[]u8, options: HasValueOptions): !bool;
