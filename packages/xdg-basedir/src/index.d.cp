// Type definitions for CP

export class XdgEnv {
    home: (&[]u8)?,
    xdg_data_home: (&[]u8)?,
    xdg_config_home: (&[]u8)?,
    xdg_state_home: (&[]u8)?,
    xdg_cache_home: (&[]u8)?,
    xdg_runtime_dir: (&[]u8)?,
    xdg_data_dirs: (&[]u8)?,
    xdg_config_dirs: (&[]u8)?,
    fn fromProcess(): XdgEnv;
}

export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;
export fn xdgData(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;
export fn xdgConfig(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;
export fn xdgState(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;
export fn xdgCache(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;
export fn xdgRuntime(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;
export fn xdgDataDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8;
export fn xdgConfigDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8;
export fn freeDirectories(allocator: std.mem.Allocator, dirs: [][]u8);
