// Type definitions for CP

import { Ini } from "cap:ini";
import { eqIgnoreCase, endsWith } from "cap:ascii";
import { indexOfBytes } from "cap:bin";
export class GlobalDirsEnv {
    npm_config_prefix: (&[]u8)?,
    prefix: (&[]u8)?,
    home: (&[]u8)?,
    appdata: (&[]u8)?,
    localappdata: (&[]u8)?,
    platform: &[]u8,
    exec_path: &[]u8,
    fn fromProcess(): GlobalDirsEnv;
}

export class DirSet {
    prefix: []u8,
    packages: []u8,
    binaries: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class GlobalDirs {
    npm: DirSet,
    yarn: DirSet,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn getEnv(key: [*:0]&u8!): (&[]u8)?;
export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn pathExists(p: &[]u8): bool;
export fn readRc(alloc: std.mem.Allocator, file_path: &[]u8): ([]u8)?;
export fn getGlobalNpmrc(alloc: std.mem.Allocator, env: GlobalDirsEnv): !([]u8)?;
export fn getDefaultNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv): ![]u8;
export fn getNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv): ![]u8;
export fn getYarnWindowsDirectory(alloc: std.mem.Allocator, env: GlobalDirsEnv): !([]u8)?;
export fn getYarnPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv, npm_prefix: &[]u8): ![]u8;
export fn resolveGlobalDirs(alloc: std.mem.Allocator, env: GlobalDirsEnv): !GlobalDirs;
