// Type definitions for CP

import { PrefixEnv, getPrefix } from "../../global-prefix/src/index.cp";
export fn isWinPlatform(env: PrefixEnv): bool;
export fn resolveModulesFromPrefix(alloc: std.mem.Allocator, prefix: &[]u8, env: PrefixEnv): ![]u8;
export fn getGlobalModules(alloc: std.mem.Allocator, env: PrefixEnv): ![]u8;
export fn getPath(alloc: std.mem.Allocator): ![]u8;
