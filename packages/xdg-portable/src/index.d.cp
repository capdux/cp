// Type definitions for CP

export enum Platform {
    linux,
    macos,
    windows
}

export class EnvEntry {
    key: &[]u8,
    value: &[]u8,
}

export class Xdg {
    platform: Platform,
    env_overrides: &[]EnvEntry,
    home_override: (&[]u8)?,
    temp_override: (&[]u8)?,
    fn default(): Xdg;
    fn withAdapter(platform: Platform, env_overrides: &[]EnvEntry, home_override: (&[]u8)?, temp_override: (&[]u8)?): Xdg;
    fn getEnv(name: [:0:const]u8): (&[]u8)?;
    fn sep(): u8;
    fn delimiter(): u8;
    fn baseDir(): &[]u8;
    fn joinPath(alloc: std.mem.Allocator, base: &[]u8, segs: &[]&[]u8): ![]u8;
    fn valOrPath(alloc: std.mem.Allocator, env_name: [:0:const]u8, base: &[]u8, segs: &[]&[]u8): ![]u8;
    fn winAppData(alloc: std.mem.Allocator): ![]u8;
    fn winLocalAppData(alloc: std.mem.Allocator): ![]u8;
    fn cache(alloc: std.mem.Allocator): ![]u8;
    fn config(alloc: std.mem.Allocator): ![]u8;
    fn data(alloc: std.mem.Allocator): ![]u8;
    fn state(alloc: std.mem.Allocator): ![]u8;
    fn runtime(alloc: std.mem.Allocator): !([]u8)?;
    fn dirList(alloc: std.mem.Allocator, first: []u8, env_name: [:0:const]u8): ![][]u8;
    fn configDirs(alloc: std.mem.Allocator): ![][]u8;
    fn dataDirs(alloc: std.mem.Allocator): ![][]u8;
}

