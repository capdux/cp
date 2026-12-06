// Type definitions for CP

import { cp_resolver_version, cp_resolver_resolve, cp_resolver_free } from "./_resolver.cp";
export error ResolverError { ResolveFailed, OutOfMemory }

export fn version(): &[]u8;
export fn resolve(alloc: std.mem.Allocator, dir: &[]u8, specifier: &[]u8): ![]u8;
