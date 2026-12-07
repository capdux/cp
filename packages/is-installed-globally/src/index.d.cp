// Type definitions for CP

import { isPathInside } from "../../is-path-inside/src/index.cp";
import { GlobalDirsEnv, resolveGlobalDirs } from "../../global-dirs/src/index.cp";
export fn realpathOrSelf(alloc: std.mem.Allocator, dir: &[]u8): ![]u8;
export fn isInsideDir(alloc: std.mem.Allocator, real_dir: &[]u8, parent: &[]u8): bool;
export fn matchSemverPrefix(s: &[]u8): usize?;
export fn isNvmGlobalPath(alloc: std.mem.Allocator, real_dir: &[]u8, nvm_dir: (&[]u8)?, nvm_home: (&[]u8)?): bool;
export fn isInstalledGloballyForDir(alloc: std.mem.Allocator, dir: &[]u8, env: GlobalDirsEnv, nvm_dir: (&[]u8)?, nvm_home: (&[]u8)?): bool;
