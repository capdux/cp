// Type definitions for CP

export class TmpdirEnv {
    is_windows: bool,
    tmpdir: (&[]u8)?,
    tmp: (&[]u8)?,
    temp: (&[]u8)?,
    system_root: (&[]u8)?,
    windir: (&[]u8)?,
    fn fromProcess(): TmpdirEnv;
}

export fn getEnvNonEmpty(key: [*:0]&u8!): (&[]u8)?;
export fn stripTrailingSlash(path: &[]u8, is_windows: bool): &[]u8;
export fn osTmpdirWithEnv(allocator: std.mem.Allocator, env: TmpdirEnv): ![]u8;
export fn osTmpdir(allocator: std.mem.Allocator): ![]u8;
