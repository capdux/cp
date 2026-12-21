// Source: npm/global-directory@5.0.0 (https://github.com/sindresorhus/global-directory, MIT) | Upstream LOC: 208 -> CP LOC: 242 (116.3%)
const std = @import("std");
import { Ini } from "cap:ini";
import { eqIgnoreCase, endsWith, startsWith } from "cap:ascii";
import { indexOfBytes } from "cap:bin";
import { readFile } from "cap:sys";

pub struct GlobalDirectoryEnv {
    pub npm_config_prefix: ([]const u8)? = null,
    pub npm_config_global_dir: ([]const u8)? = null,
    pub npm_config_global_bin_dir: ([]const u8)? = null,
    pub prefix: ([]const u8)? = null,
    pub home: ([]const u8)? = null,
    pub appdata: ([]const u8)? = null,
    pub localappdata: ([]const u8)? = null,
    pub xdg_data_home: ([]const u8)? = null,
    pub xdg_config_home: ([]const u8)? = null,
    pub pnpm_home: ([]const u8)? = null,
    pub destdir: ([]const u8)? = null,
    pub fakerootkey: ([]const u8)? = null,
    pub uid: u32? = null,
    pub platform: []const u8 = "linux",
    pub exec_path: []const u8 = "/usr/local/bin/node",

    pub static fn fromProcess(): GlobalDirectoryEnv {
        return GlobalDirectoryEnv {
            npm_config_prefix: getEnv("npm_config_prefix") ?? getEnv("NPM_CONFIG_PREFIX"),
            npm_config_global_dir: getEnv("npm_config_global_dir") ?? getEnv("NPM_CONFIG_GLOBAL_DIR"),
            npm_config_global_bin_dir: getEnv("npm_config_global_bin_dir") ?? getEnv("NPM_CONFIG_GLOBAL_BIN_DIR"),
            prefix: getEnv("PREFIX"),
            home: getEnv("HOME") ?? getEnv("USERPROFILE"),
            appdata: getEnv("APPDATA"),
            localappdata: getEnv("LOCALAPPDATA"),
            xdg_data_home: getEnv("XDG_DATA_HOME"),
            xdg_config_home: getEnv("XDG_CONFIG_HOME"),
            pnpm_home: getEnv("PNPM_HOME"),
            destdir: getEnv("DESTDIR"),
            fakerootkey: getEnv("FAKEROOTKEY"),
        };
    }
}

pub struct DirSet {
    pub prefix: []u8, pub packages: []u8, pub binaries: []u8,
    pub fn deinit(*_, alloc: std.mem.Allocator) { unsafe { alloc.free(_.prefix); } unsafe { alloc.free(_.packages); } unsafe { alloc.free(_.binaries); } }
}

pub struct GlobalDirectory {
    pub npm: DirSet, pub yarn: DirSet, pub pnpm: DirSet,
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.npm.deinit(alloc); _.yarn.deinit(alloc); _.pnpm.deinit(alloc); }
}

fn getEnv(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    return if (s.len > 0) s else null;
}

fn join2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    const parts: [2][]const u8 = [a, b];
    return try std.fs.path.join(alloc, &parts);
}

fn join3(alloc: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): ![]u8 {
    const parts: [3][]const u8 = [a, b, c];
    return try std.fs.path.join(alloc, &parts);
}

fn join4(alloc: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8, d: []const u8): ![]u8 {
    const parts: [4][]const u8 = [a, b, c, d];
    return try std.fs.path.join(alloc, &parts);
}

pub fn untildify(alloc: std.mem.Allocator, path_str: []const u8, home: ([]const u8)?): ![]u8 {
    if (startsWith(path_str, "~")) {
        const h = home ?? "/";
        const rest = if (path_str.len > 1 && (path_str[1] == '/' || path_str[1] == '\\')) path_str[2..] else path_str[1..];
        return if (rest.len == 0) try unsafe { alloc.dupe(u8, h) } else try join2(alloc, h, rest);
    }
    return try unsafe { alloc.dupe(u8, path_str) };
}

pub fn readConfigValue(alloc: std.mem.Allocator, file_path: []const u8, key: []const u8): ([]u8)? {
    if (file_path.len == 0) return null;
    const content = readFile(alloc, file_path) catch return null;
    defer { unsafe { alloc.free(content); } }
    const val = Ini.parse(content).getGlobal(key) ?? return null;
    const trimmed = std.mem.trim(u8, val, " \t\r\n\"'");
    return if (trimmed.len > 0) (unsafe { alloc.dupe(u8, trimmed) } catch null) else null;
}

pub fn getEnvironmentNpmConfigValue(env: GlobalDirectoryEnv, key: []const u8): ([]const u8)? {
    if (eqIgnoreCase(key, "prefix")) return env.npm_config_prefix;
    if (eqIgnoreCase(key, "global-dir") || eqIgnoreCase(key, "global_dir")) return env.npm_config_global_dir;
    if (eqIgnoreCase(key, "global-bin-dir") || eqIgnoreCase(key, "global_bin_dir")) return env.npm_config_global_bin_dir;
    return null;
}

pub fn getGlobalNpmrc(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): !([]u8)? {
    if (eqIgnoreCase(env.platform, "win32")) {
        if (appdata := env.appdata) { if (appdata.len > 0) return try join2(alloc, appdata, "npm/etc/npmrc"); }
    }
    if (idx := indexOfBytes(env.exec_path, "/Cellar/node", 0)) {
        return try join2(alloc, env.exec_path[0..idx], "lib/node_modules/npm/npmrc");
    }
    if (endsWith(env.exec_path, "/bin/node")) {
        const d1 = std.fs.path.dirname(env.exec_path) orelse "/";
        return try join2(alloc, std.fs.path.dirname(d1) orelse "/", "etc/npmrc");
    }
    return null;
}

pub fn getDefaultNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8 {
    if (eqIgnoreCase(env.platform, "win32")) {
        if (appdata := env.appdata) { if (appdata.len > 0) return try join2(alloc, appdata, "npm"); }
        return try unsafe { alloc.dupe(u8, std.fs.path.dirname(env.exec_path) orelse env.exec_path) };
    }
    if (idx := indexOfBytes(env.exec_path, "/Cellar/node", 0)) {
        return try unsafe { alloc.dupe(u8, env.exec_path[0..idx]) };
    }
    const d1 = std.fs.path.dirname(env.exec_path) orelse "/";
    return try unsafe { alloc.dupe(u8, std.fs.path.dirname(d1) orelse "/") };
}

pub fn getNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8 {
    if (ep := getEnvironmentNpmConfigValue(env, "prefix")) { if (ep.len > 0) return try unsafe { alloc.dupe(u8, ep) }; }
    if (home := env.home) {
        if (home.len > 0) {
            const rc = try join2(alloc, home, ".npmrc");
            defer { unsafe { alloc.free(rc); } }
            if (hp := readConfigValue(alloc, rc, "prefix")) return hp;
        }
    }
    if (p := env.prefix) { if (p.len > 0) return try unsafe { alloc.dupe(u8, p) }; }
    if (grc := try getGlobalNpmrc(alloc, env)) {
        defer { unsafe { alloc.free(grc); } }
        if (gp := readConfigValue(alloc, grc, "prefix")) return gp;
    }
    return try getDefaultNpmPrefix(alloc, env);
}

pub fn getYarnHomeDirectory(env: GlobalDirectoryEnv): []const u8 {
    if (uid := env.uid) { if (uid == 0 && env.fakerootkey == null) return "/usr/local/share"; }
    return env.home ?? "/";
}

pub fn getYarnDataDirectory(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8 {
    if (eqIgnoreCase(env.platform, "win32")) {
        if (local := env.localappdata) { if (local.len > 0) return try join2(alloc, local, "Yarn/Data"); }
        return try join2(alloc, env.home ?? "/", ".config/yarn");
    }
    if (xdg := env.xdg_data_home) { if (xdg.len > 0) return try join2(alloc, xdg, "yarn"); }
    return try join2(alloc, getYarnHomeDirectory(env), ".config/yarn");
}

pub fn getYarnBinPrefix(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8 {
    if (p := env.prefix) { if (p.len > 0) return try unsafe { alloc.dupe(u8, p) }; }
    if (eqIgnoreCase(env.platform, "win32")) {
        if (local := env.localappdata) { if (local.len > 0) return try join2(alloc, local, "Yarn"); }
        return try join2(alloc, env.home ?? "/", ".yarn");
    }
    return try std.fmt.allocPrint(alloc, "{s}/usr/local", .{env.destdir ?? ""});
}

pub fn getPnpmDataDirectory(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8 {
    if (ph := env.pnpm_home) { if (ph.len > 0) return try unsafe { alloc.dupe(u8, ph) }; }
    if (xdg := env.xdg_data_home) { if (xdg.len > 0) return try join2(alloc, xdg, "pnpm"); }
    if (eqIgnoreCase(env.platform, "darwin")) return try join2(alloc, env.home ?? "/", "Library/pnpm");
    if (!eqIgnoreCase(env.platform, "win32")) return try join2(alloc, env.home ?? "/", ".local/share/pnpm");
    if (local := env.localappdata) { if (local.len > 0) return try join2(alloc, local, "pnpm"); }
    return try join2(alloc, env.home ?? "/", ".pnpm");
}

pub fn getPnpmConfigFilePath(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): ![]u8 {
    if (xdg := env.xdg_config_home) { if (xdg.len > 0) return try join3(alloc, xdg, "pnpm", "rc"); }
    if (eqIgnoreCase(env.platform, "win32")) {
        if (l := env.localappdata) { return try join4(alloc, l, "pnpm", "config", "rc"); }
        const local = try join3(alloc, env.home ?? "/", "AppData", "Local");
        defer { unsafe { alloc.free(local); } }
        return try join4(alloc, local, "pnpm", "config", "rc");
    }
    if (eqIgnoreCase(env.platform, "darwin")) return try join4(alloc, env.home ?? "/", "Library", "Preferences", "pnpm/rc");
    return try join3(alloc, env.home ?? "/", ".config", "pnpm/rc");
}

pub fn getPnpmConfigValue(alloc: std.mem.Allocator, env: GlobalDirectoryEnv, key: []const u8): !([]u8)? {
    if (ev := getEnvironmentNpmConfigValue(env, key)) { if (ev.len > 0) return try unsafe { alloc.dupe(u8, ev) }; }
    const pnpm_rc = try getPnpmConfigFilePath(alloc, env);
    defer { unsafe { alloc.free(pnpm_rc); } }
    if (pv := readConfigValue(alloc, pnpm_rc, key)) return pv;
    if (home := env.home) {
        if (home.len > 0) {
            const rc = try join2(alloc, home, ".npmrc");
            defer { unsafe { alloc.free(rc); } }
            if (hv := readConfigValue(alloc, rc, key)) return hv;
        }
    }
    if (grc := try getGlobalNpmrc(alloc, env)) {
        defer { unsafe { alloc.free(grc); } }
        if (gv := readConfigValue(alloc, grc, key)) return gv;
    }
    return null;
}

pub fn resolveGlobalDirectory(alloc: std.mem.Allocator, env: GlobalDirectoryEnv): !GlobalDirectory {
    const is_win = eqIgnoreCase(env.platform, "win32");
    const raw_npm = try getNpmPrefix(alloc, env);
    defer { unsafe { alloc.free(raw_npm); } }
    const npm_prefix = try untildify(alloc, raw_npm, env.home);
    errdefer { unsafe { alloc.free(npm_prefix); } }
    const npm_packages = try join2(alloc, npm_prefix, if (is_win) "node_modules" else "lib/node_modules");
    errdefer { unsafe { alloc.free(npm_packages); } }
    const npm_binaries = if (is_win) try unsafe { alloc.dupe(u8, npm_prefix) } else try join2(alloc, npm_prefix, "bin");
    errdefer { unsafe { alloc.free(npm_binaries); } }

    const yarn_prefix = try getYarnDataDirectory(alloc, env);
    errdefer { unsafe { alloc.free(yarn_prefix); } }
    const yarn_packages = try join2(alloc, yarn_prefix, "global/node_modules");
    errdefer { unsafe { alloc.free(yarn_packages); } }
    const yarn_bin_base = try getYarnBinPrefix(alloc, env);
    defer { unsafe { alloc.free(yarn_bin_base); } }
    const yarn_binaries = try join2(alloc, yarn_bin_base, "bin");
    errdefer { unsafe { alloc.free(yarn_binaries); } }

    const pnpm_prefix = try getPnpmDataDirectory(alloc, env);
    errdefer { unsafe { alloc.free(pnpm_prefix); } }
    const raw_pnpm_global = (try getPnpmConfigValue(alloc, env, "global-dir")) ?? try join2(alloc, pnpm_prefix, "global");
    defer { unsafe { alloc.free(raw_pnpm_global); } }
    const resolved_pnpm_global = try untildify(alloc, raw_pnpm_global, env.home);
    defer { unsafe { alloc.free(resolved_pnpm_global); } }
    const pnpm_packages = try join2(alloc, resolved_pnpm_global, "5/node_modules");
    errdefer { unsafe { alloc.free(pnpm_packages); } }
    const raw_pnpm_bin = (try getPnpmConfigValue(alloc, env, "global-bin-dir")) ?? try unsafe { alloc.dupe(u8, pnpm_prefix) };
    defer { unsafe { alloc.free(raw_pnpm_bin); } }
    const pnpm_binaries = try untildify(alloc, raw_pnpm_bin, env.home);

    return GlobalDirectory {
        npm: DirSet { prefix: npm_prefix, packages: npm_packages, binaries: npm_binaries },
        yarn: DirSet { prefix: yarn_prefix, packages: yarn_packages, binaries: yarn_binaries },
        pnpm: DirSet { prefix: pnpm_prefix, packages: pnpm_packages, binaries: pnpm_binaries },
    };
}
