// Source: crates.io/directories-next@2.0.0 (https://github.com/xdg-rs/dirs/tree/master/directories, MIT OR Apache-2.0) | Upstream LOC: 724 -> CP LOC: 758 (104.7%)
// Platform-specific standard user-invisible, user-facing, and project directory paths.

const std = @import("std");
import { isAbsolutePosix, isAbsoluteWindows } from "cap:path";
import * as lin from "./lin.cp";
import * as mac from "./mac.cp";
import * as win from "./win.cp";

/// Target operating system convention for directory resolution.
pub enum Platform {
    Linux,
    MacOS,
    Windows,
    Wasm,

    pub static fn current(): Platform {
        const builtin = @import("builtin");
        return switch (builtin.os.tag) {
            .windows => .Windows,
            .macos, .ios => .MacOS,
            .freestanding, .wasi => .Wasm,
            else => .Linux,
        };
    }
}

/// Snapshot of environment variables used for deterministic directory resolution and testing.
pub struct EnvSnapshot {
    home: ([]const u8)? = null;
    xdg_cache_home: ([]const u8)? = null;
    xdg_config_home: ([]const u8)? = null;
    xdg_data_home: ([]const u8)? = null;
    xdg_bin_home: ([]const u8)? = null;
    xdg_runtime_dir: ([]const u8)? = null;
    user_profile: ([]const u8)? = null;
    app_data: ([]const u8)? = null;
    local_app_data: ([]const u8)? = null;
    public_dir: ([]const u8)? = null;
    user_dirs_content: ([]const u8)? = null;

    pub static fn fromProcess(): EnvSnapshot {
        return .{
            .home = getEnvVar("HOME"),
            .xdg_cache_home = getEnvVar("XDG_CACHE_HOME"),
            .xdg_config_home = getEnvVar("XDG_CONFIG_HOME"),
            .xdg_data_home = getEnvVar("XDG_DATA_HOME"),
            .xdg_bin_home = getEnvVar("XDG_BIN_HOME"),
            .xdg_runtime_dir = getEnvVar("XDG_RUNTIME_DIR"),
            .user_profile = getEnvVar("USERPROFILE"),
            .app_data = getEnvVar("APPDATA"),
            .local_app_data = getEnvVar("LOCALAPPDATA"),
            .public_dir = getEnvVar("PUBLIC"),
            .user_dirs_content = null,
        };
    }
}

/// Checks whether a candidate path is non-empty and absolute for POSIX.
pub fn isAbsolutePosixPath(p: ([]const u8)?): ([]const u8)? {
    if (s := p) {
        if (s.len > 0 and isAbsolutePosix(s)) return s;
    }
    return null;
}

/// Checks whether a candidate path is non-empty and absolute for Windows.
pub fn isAbsoluteWindowsPath(p: ([]const u8)?): ([]const u8)? {
    if (s := p) {
        if (s.len > 0 and isAbsoluteWindows(s)) return s;
    }
    return null;
}

fn getEnvVar(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    return if (s.len == 0) null else s;
}

/// Joins two path segments using the given separator (`/` or `\`).
pub fn joinWithSep(allocator: std.mem.Allocator, base: []const u8, child: []const u8, sep: u8): ([]u8)! {
    if (base.len == 0) return try unsafe { allocator.dupe(u8, child) };
    if (child.len == 0) return try unsafe { allocator.dupe(u8, base) };
    const has_sep = base[base.len - 1] == '/' or base[base.len - 1] == '\\';
    let out = try unsafe { allocator.alloc(u8, base.len + child.len + (if (has_sep) @as(usize, 0) else @as(usize, 1))) };
    @memcpy(out[0..base.len], base);
    if (has_sep) {
        @memcpy(out[base.len..], child);
    } else {
        out[base.len] = sep;
        @memcpy(out[base.len + 1 ..], child);
    }
    return out;
}

/// Pops the last path component from a POSIX path (used for `$XDG_DATA_HOME/../bin`).
pub fn popPosixParent(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 and path[end - 1] == '/') {
        end -= 1;
    }
    let idx = end;
    while (idx > 0) {
        idx -= 1;
        if (path[idx] == '/') {
            if (idx == 0) return "/";
            return path[0..idx];
        }
    }
    return "";
}

fn freeOpt(allocator: std.mem.Allocator, p: ([]u8)?) {
    if (s := p) unsafe { allocator.free(s); }
}

/// `BaseDirs` provides paths of user-invisible standard directories following OS conventions.
pub struct BaseDirs {
    allocator: std.mem.Allocator;
    _home_dir: []u8;
    _cache_dir: []u8;
    _config_dir: []u8;
    _data_dir: []u8;
    _data_local_dir: []u8;
    _executable_dir: ([]u8)? = null;
    _runtime_dir: ([]u8)? = null;

    pub static fn init(allocator: std.mem.Allocator): (BaseDirs?)! {
        const env = EnvSnapshot.fromProcess();
        return initWithEnv(allocator, env, Platform.current());
    }

    pub static fn initWithEnv(allocator: std.mem.Allocator, env: EnvSnapshot, platform: Platform): (BaseDirs?)! {
        return switch (platform) {
            .Linux => lin.baseDirs(allocator, env),
            .MacOS => mac.baseDirs(allocator, env),
            .Windows => win.baseDirs(allocator, env),
            .Wasm => null,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_._home_dir); }
        unsafe { _.allocator.free(_._cache_dir); }
        unsafe { _.allocator.free(_._config_dir); }
        unsafe { _.allocator.free(_._data_dir); }
        unsafe { _.allocator.free(_._data_local_dir); }
        freeOpt(_.allocator, _._executable_dir);
        freeOpt(_.allocator, _._runtime_dir);
    }

    pub fn homeDir(): []const u8 { return _._home_dir; }
    pub fn cacheDir(): []const u8 { return _._cache_dir; }
    pub fn configDir(): []const u8 { return _._config_dir; }
    pub fn dataDir(): []const u8 { return _._data_dir; }
    pub fn dataLocalDir(): []const u8 { return _._data_local_dir; }
    pub fn executableDir(): ([]const u8)? { return _._executable_dir; }
    pub fn runtimeDir(): ([]const u8)? { return _._runtime_dir; }
}

/// `UserDirs` provides paths of user-facing standard directories (Music, Desktop, Documents, etc.).
pub struct UserDirs {
    allocator: std.mem.Allocator;
    _home_dir: []u8;
    _audio_dir: ([]u8)? = null;
    _desktop_dir: ([]u8)? = null;
    _document_dir: ([]u8)? = null;
    _download_dir: ([]u8)? = null;
    _font_dir: ([]u8)? = null;
    _picture_dir: ([]u8)? = null;
    _public_dir: ([]u8)? = null;
    _template_dir: ([]u8)? = null;
    _video_dir: ([]u8)? = null;

    pub static fn init(allocator: std.mem.Allocator): (UserDirs?)! {
        const env = EnvSnapshot.fromProcess();
        return initWithEnv(allocator, env, Platform.current());
    }

    pub static fn initWithEnv(allocator: std.mem.Allocator, env: EnvSnapshot, platform: Platform): (UserDirs?)! {
        return switch (platform) {
            .Linux => lin.userDirs(allocator, env),
            .MacOS => mac.userDirs(allocator, env),
            .Windows => win.userDirs(allocator, env),
            .Wasm => null,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_._home_dir); }
        freeOpt(_.allocator, _._audio_dir);
        freeOpt(_.allocator, _._desktop_dir);
        freeOpt(_.allocator, _._document_dir);
        freeOpt(_.allocator, _._download_dir);
        freeOpt(_.allocator, _._font_dir);
        freeOpt(_.allocator, _._picture_dir);
        freeOpt(_.allocator, _._public_dir);
        freeOpt(_.allocator, _._template_dir);
        freeOpt(_.allocator, _._video_dir);
    }

    pub fn homeDir(): []const u8 { return _._home_dir; }
    pub fn audioDir(): ([]const u8)? { return _._audio_dir; }
    pub fn desktopDir(): ([]const u8)? { return _._desktop_dir; }
    pub fn documentDir(): ([]const u8)? { return _._document_dir; }
    pub fn downloadDir(): ([]const u8)? { return _._download_dir; }
    pub fn fontDir(): ([]const u8)? { return _._font_dir; }
    pub fn pictureDir(): ([]const u8)? { return _._picture_dir; }
    pub fn publicDir(): ([]const u8)? { return _._public_dir; }
    pub fn templateDir(): ([]const u8)? { return _._template_dir; }
    pub fn videoDir(): ([]const u8)? { return _._video_dir; }
}

/// `ProjectDirs` computes standard cache/config/data/runtime paths for a specific application.
pub struct ProjectDirs {
    allocator: std.mem.Allocator;
    _project_path: []u8;
    _cache_dir: []u8;
    _config_dir: []u8;
    _data_dir: []u8;
    _data_local_dir: []u8;
    _runtime_dir: ([]u8)? = null;

    pub static fn fromPath(allocator: std.mem.Allocator, project_path: []const u8): (ProjectDirs?)! {
        const env = EnvSnapshot.fromProcess();
        return fromPathWithEnv(allocator, project_path, env, Platform.current());
    }

    pub static fn fromPathWithEnv(allocator: std.mem.Allocator, project_path: []const u8, env: EnvSnapshot, platform: Platform): (ProjectDirs?)! {
        return switch (platform) {
            .Linux => lin.projectDirsFromPath(allocator, project_path, env),
            .MacOS => mac.projectDirsFromPath(allocator, project_path, env),
            .Windows => win.projectDirsFromPath(allocator, project_path, env),
            .Wasm => null,
        };
    }

    pub static fn from(allocator: std.mem.Allocator, qualifier: []const u8, organization: []const u8, application: []const u8): (ProjectDirs?)! {
        const env = EnvSnapshot.fromProcess();
        return fromWithEnv(allocator, qualifier, organization, application, env, Platform.current());
    }

    pub static fn fromWithEnv(allocator: std.mem.Allocator, qualifier: []const u8, organization: []const u8, application: []const u8, env: EnvSnapshot, platform: Platform): (ProjectDirs?)! {
        return switch (platform) {
            .Linux => lin.projectDirsFrom(allocator, qualifier, organization, application, env),
            .MacOS => mac.projectDirsFrom(allocator, qualifier, organization, application, env),
            .Windows => win.projectDirsFrom(allocator, qualifier, organization, application, env),
            .Wasm => null,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_._project_path); }
        unsafe { _.allocator.free(_._cache_dir); }
        unsafe { _.allocator.free(_._config_dir); }
        unsafe { _.allocator.free(_._data_dir); }
        unsafe { _.allocator.free(_._data_local_dir); }
        freeOpt(_.allocator, _._runtime_dir);
    }

    pub fn projectPath(): []const u8 { return _._project_path; }
    pub fn cacheDir(): []const u8 { return _._cache_dir; }
    pub fn configDir(): []const u8 { return _._config_dir; }
    pub fn dataDir(): []const u8 { return _._data_dir; }
    pub fn dataLocalDir(): []const u8 { return _._data_local_dir; }
    pub fn runtimeDir(): ([]const u8)? { return _._runtime_dir; }
}

export { trimAndLowercaseThenReplaceSpaces } from "./lin.cp";
