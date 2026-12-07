// Source: npm/xdg-basedir@5.1.0 (https://github.com/sindresorhus/xdg-basedir, MIT) | Upstream LOC: 120 -> CP LOC: 160 (133.3%)

const std = @import("std");

/// Snapshot of environment variables used to compute XDG Base Directory paths.
/// Mirrors `xdg-basedir@5.1.0` (`process.env` + `os.homedir()`).
pub struct XdgEnv {
    pub home: ([]const u8)? = null,
    pub xdg_data_home: ([]const u8)? = null,
    pub xdg_config_home: ([]const u8)? = null,
    pub xdg_state_home: ([]const u8)? = null,
    pub xdg_cache_home: ([]const u8)? = null,
    pub xdg_runtime_dir: ([]const u8)? = null,
    pub xdg_data_dirs: ([]const u8)? = null,
    pub xdg_config_dirs: ([]const u8)? = null,

    /// Read XDG variables from the current process environment (Linux/POSIX).
    pub static fn fromProcess(): XdgEnv {
        return XdgEnv {
            home: getEnvSlice("HOME"),
            xdg_data_home: getEnvSlice("XDG_DATA_HOME"),
            xdg_config_home: getEnvSlice("XDG_CONFIG_HOME"),
            xdg_state_home: getEnvSlice("XDG_STATE_HOME"),
            xdg_cache_home: getEnvSlice("XDG_CACHE_HOME"),
            xdg_runtime_dir: getEnvSlice("XDG_RUNTIME_DIR"),
            xdg_data_dirs: getEnvSlice("XDG_DATA_DIRS"),
            xdg_config_dirs: getEnvSlice("XDG_CONFIG_DIRS"),
        };
    }
}

fn getEnvSlice(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    if (s.len == 0) return null;
    return s;
}

/// Directory for user-specific data files (`$XDG_DATA_HOME` or `$HOME/.local/share`).
pub fn xdgData(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    if (env.xdg_data_home != null && env.xdg_data_home.?.len > 0) {
        return try allocator.dupe(u8, env.xdg_data_home.?);
    }
    if (env.home != null && env.home.?.len > 0) {
        const parts: [3][]const u8 = [env.home.?, ".local", "share"];
        return try std.fs.path.join(allocator, &parts);
    }
    return null;
}

/// Directory for user-specific configuration files (`$XDG_CONFIG_HOME` or `$HOME/.config`).
pub fn xdgConfig(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    if (env.xdg_config_home != null && env.xdg_config_home.?.len > 0) {
        return try allocator.dupe(u8, env.xdg_config_home.?);
    }
    if (env.home != null && env.home.?.len > 0) {
        const parts: [2][]const u8 = [env.home.?, ".config"];
        return try std.fs.path.join(allocator, &parts);
    }
    return null;
}

/// Directory for user-specific state data (`$XDG_STATE_HOME` or `$HOME/.local/state`).
pub fn xdgState(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    if (env.xdg_state_home != null && env.xdg_state_home.?.len > 0) {
        return try allocator.dupe(u8, env.xdg_state_home.?);
    }
    if (env.home != null && env.home.?.len > 0) {
        const parts: [3][]const u8 = [env.home.?, ".local", "state"];
        return try std.fs.path.join(allocator, &parts);
    }
    return null;
}

/// Directory for user-specific non-essential cache data (`$XDG_CACHE_HOME` or `$HOME/.cache`).
pub fn xdgCache(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    if (env.xdg_cache_home != null && env.xdg_cache_home.?.len > 0) {
        return try allocator.dupe(u8, env.xdg_cache_home.?);
    }
    if (env.home != null && env.home.?.len > 0) {
        const parts: [2][]const u8 = [env.home.?, ".cache"];
        return try std.fs.path.join(allocator, &parts);
    }
    return null;
}

/// Directory for user-specific runtime files (`$XDG_RUNTIME_DIR`).
pub fn xdgRuntime(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    if (env.xdg_runtime_dir != null && env.xdg_runtime_dir.?.len > 0) {
        return try allocator.dupe(u8, env.xdg_runtime_dir.?);
    }
    return null;
}

/// Preference-ordered base directories to search for data files (`[xdgData, ...XDG_DATA_DIRS]`).
pub fn xdgDataDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8 {
    let list: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < list.items.len) {
            allocator.free(list.items[i]);
            i += 1;
        }
        list.deinit(allocator);
    }
    const primary = try xdgData(allocator, env);
    if (primary != null) {
        try list.append(allocator, primary.?);
    }
    const raw = if (env.xdg_data_dirs != null && env.xdg_data_dirs.?.len > 0)
        env.xdg_data_dirs.?
    else
        "/usr/local/share/:/usr/share/";
    let it = std.mem.splitScalar(u8, raw, ':');
    while (seg := it.next()) {
        try list.append(allocator, try allocator.dupe(u8, seg));
    }
    return list.toOwnedSlice(allocator);
}

/// Preference-ordered base directories to search for config files (`[xdgConfig, ...XDG_CONFIG_DIRS]`).
pub fn xdgConfigDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8 {
    let list: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < list.items.len) {
            allocator.free(list.items[i]);
            i += 1;
        }
        list.deinit(allocator);
    }
    const primary = try xdgConfig(allocator, env);
    if (primary != null) {
        try list.append(allocator, primary.?);
    }
    const raw = if (env.xdg_config_dirs != null && env.xdg_config_dirs.?.len > 0)
        env.xdg_config_dirs.?
    else
        "/etc/xdg";
    let it = std.mem.splitScalar(u8, raw, ':');
    while (seg := it.next()) {
        try list.append(allocator, try allocator.dupe(u8, seg));
    }
    return list.toOwnedSlice(allocator);
}

/// Free a slice of allocated directory strings returned by `xdgDataDirectories` / `xdgConfigDirectories`.
pub fn freeDirectories(allocator: std.mem.Allocator, dirs: [][]u8) {
    let i: usize = 0;
    while (i < dirs.len) {
        allocator.free(dirs[i]);
        i += 1;
    }
    allocator.free(dirs);
}
