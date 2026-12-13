// Type definitions for CP

export enum Platform {
    posix,
    windows
}

export class EnvEntry {
    key: &[]u8,
    value: &[]u8,
}

export class OsPaths {
    platform: Platform,
    env_overrides: &[]EnvEntry,
    homedir_override: (&[]u8)?,
    tmpdir_override: (&[]u8)?,
    fn default(): OsPaths;
    fn withAdapter(platform: Platform, env_overrides: &[]EnvEntry, homedir_override: (&[]u8)?, tmpdir_override: (&[]u8)?): OsPaths;
    fn getEnv(name: [:0:const]u8): (&[]u8)?;
    fn sep(): u8;
    fn normalizePath(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
    fn joinSegments(alloc: std.mem.Allocator, base: &[]u8, segs: &[]&[]u8): ![]u8;
    fn home(alloc: std.mem.Allocator): !([]u8)?;
    fn temp(alloc: std.mem.Allocator): ![]u8;
}

export fn home(alloc: std.mem.Allocator): !([]u8)?;
export fn temp(alloc: std.mem.Allocator): ![]u8;
