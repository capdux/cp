// Source: npm/xdg-basedir@5.1.0 (https://github.com/sindresorhus/xdg-basedir, MIT) | Upstream LOC: 120 -> CP LOC: 106 (88.3%)
const std = @import("std");

pub struct XdgEnv {
    pub home: ([]const u8)? = null,
    pub xdg_data_home: ([]const u8)? = null,
    pub xdg_config_home: ([]const u8)? = null,
    pub xdg_state_home: ([]const u8)? = null,
    pub xdg_cache_home: ([]const u8)? = null,
    pub xdg_runtime_dir: ([]const u8)? = null,
    pub xdg_data_dirs: ([]const u8)? = null,
    pub xdg_config_dirs: ([]const u8)? = null,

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
    return if (s.len == 0) null else s;
}

fn resolveHome(allocator: std.mem.Allocator, override: ([]const u8)?, home: ([]const u8)?, sub: []const []const u8): !([]u8)? {
    if (override != null && override.?.len > 0) return try unsafe { allocator.dupe(u8, override.?) };
    if (home != null && home.?.len > 0) {
        let parts: [4][]const u8 = undefined;
        parts[0] = home.?;
        let i: usize = 0;
        while (i < sub.len) {
            parts[i + 1] = sub[i];
            i += 1;
        }
        return try std.fs.path.join(allocator, parts[0 .. sub.len + 1]);
    }
    return null;
}

pub fn xdgData(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    const sub: [2][]const u8 = [".local", "share"];
    return resolveHome(allocator, env.xdg_data_home, env.home, &sub);
}

pub fn xdgConfig(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    const sub: [1][]const u8 = [".config"];
    return resolveHome(allocator, env.xdg_config_home, env.home, &sub);
}

pub fn xdgState(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    const sub: [2][]const u8 = [".local", "state"];
    return resolveHome(allocator, env.xdg_state_home, env.home, &sub);
}

pub fn xdgCache(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    const sub: [1][]const u8 = [".cache"];
    return resolveHome(allocator, env.xdg_cache_home, env.home, &sub);
}

pub fn xdgRuntime(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)? {
    if (env.xdg_runtime_dir != null && env.xdg_runtime_dir.?.len > 0) {
        return try unsafe { allocator.dupe(u8, env.xdg_runtime_dir.?) };
    }
    return null;
}

fn collectDirs(allocator: std.mem.Allocator, primary: ([]u8)?, env_dirs: ([]const u8)?, fallback: []const u8): ![][]u8 {
    let list: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (item of list.items) { unsafe { allocator.free(item); } }
        list.deinit(allocator);
    }
    if (primary != null) try list.append(allocator, primary.?);
    const raw = if (env_dirs != null && env_dirs.?.len > 0) env_dirs.? else fallback;
    let it = std.mem.splitScalar(u8, raw, ':');
    while (seg := it.next()) {
        try list.append(allocator, try unsafe { allocator.dupe(u8, seg) });
    }
    return list.toOwnedSlice(allocator);
}

pub fn xdgDataDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8 {
    const primary = try xdgData(allocator, env);
    errdefer if (primary != null) unsafe { allocator.free(primary.?); }
    return collectDirs(allocator, primary, env.xdg_data_dirs, "/usr/local/share/:/usr/share/");
}

pub fn xdgConfigDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8 {
    const primary = try xdgConfig(allocator, env);
    errdefer if (primary != null) unsafe { allocator.free(primary.?); }
    return collectDirs(allocator, primary, env.xdg_config_dirs, "/etc/xdg");
}

pub fn freeDirectories(allocator: std.mem.Allocator, dirs: [][]u8) {
    for (d of dirs) { unsafe { allocator.free(d); } }
    unsafe { allocator.free(dirs); }
}
