// Type definitions for CP

import { parse, normalize, PathStyle } from "cap:paths";
export fn commonAncestorPairWithStyle(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, style: PathStyle): !([]u8)?;
export fn commonAncestorPathWithStyle(alloc: std.mem.Allocator, paths: &[]&[]u8, style: PathStyle): !([]u8)?;
export fn commonAncestorPath(alloc: std.mem.Allocator, paths: &[]&[]u8): !([]u8)?;
