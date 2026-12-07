// Type definitions for CP

import { Ini } from "cap:ini";
import { eqIgnoreCase, endsWith, startsWith } from "cap:ascii";
import { indexOfBytes } from "cap:bin";
export class GlobalDirectoryEnv {
    npm_config_prefix: (&[]u8)?,
    npm_config_global_dir: (&[]u8)?,
    npm_config_global_bin_dir: (&[]u8)?,
    prefix: (&[]u8)?,
    home: (&[]u8)?,
    appdata: (&[]u8)?,
    localappdata: (&[]u8)?,
    xdg_data_home: (&[]u8)?,
    xdg_config_home: (&[]u8)?,
    pnpm_home: (&[]u8)?,
    destdir: (&[]u8)?,
    fakerootkey: (&[]u8)?,
    uid: u32?,
    platform: &[]u8,
    exec_path: &[]u8,
    fn fromProcess(): GlobalDirectoryEnv;
}

export class DirSet {
    prefix: []u8,
    packages: []u8,
    binaries: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class GlobalDirectory {
    npm: DirSet,
    yarn: DirSet,
    pnpm: DirSet,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn getEnv(key: [*:0]&u8!): (&[]u8)?;
export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn join3(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;
export fn join4(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8, d: &[]u8): ![]u8;
export fn untildify(alloc: std.mem.Allocator, path_str: &[]u8, home: (&[]u8)?): ![]u8;
export fn readConfigValue(alloc: std.mem.Allocator, file_path: &[]u8, key: &[]u8): ([]u8)?;
export fn getEnvironmentNpmConfigValue(env: GlobalDirectoryEnv, key: &[]u8): (&[]u8)?;
export fn getGlobalNpmrc(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): !([]u8)?;
export fn getDefaultNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;
export fn getNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;
export fn getYarnHomeDirectory(env: GlobalDirectoryEnv): &[]u8;
export fn getYarnDataDirectory(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;
export fn getYarnBinPrefix(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;
export fn getPnpmDataDirectory(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;
export fn getPnpmConfigFilePath(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8;
export fn getPnpmConfigValue(alloc: std.mem.Allocator, env: GlobalDirectoryEnv, key: &[]u8): !([]u8)?;
export fn resolveGlobalDirectory(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): !GlobalDirectory;
