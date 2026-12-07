// Type definitions for CP

export class CPasswd {
    pw_name: [*:0]u8!?,
    pw_passwd: [*:0]u8!?,
    pw_uid: u32,
    pw_gid: u32,
    pw_gecos: [*:0]u8!?,
    pw_dir: [*:0]u8!?,
    pw_shell: [*:0]u8!?,
}

export fn geteuid(): u32;
export fn getpwuid_r(uid: u32, pwd: &mut CPasswd, buf: [*]u8!, buflen: usize, result: &mut (&mut CPasswd)?): c_int;
export class HomeEnv {
    home: (&[]u8)?,
    userprofile: (&[]u8)?,
    fn fromProcess(): HomeEnv;
}

export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;
export fn homeDir(allocator: std.mem.Allocator): !([]u8)?;
export fn homeDirWithEnv(allocator: std.mem.Allocator, env: HomeEnv, allow_os_fallback: bool): !([]u8)?;
export fn unixHomeDir(allocator: std.mem.Allocator): !([]u8)?;
export fn win32HomeDir(allocator: std.mem.Allocator): !([]u8)?;
export fn freeHomeDir(allocator: std.mem.Allocator, path: ([]u8)?);
