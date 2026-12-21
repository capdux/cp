// Linux / XDG Base Directory & XDG User Directories implementation.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { exists, readFileSync } from "cap:fs";
import {
    BaseDirs,
    UserDirs,
    ProjectDirs,
    EnvSnapshot,
    isAbsolutePosixPath,
    joinWithSep,
    popPosixParent,
} from "./index.cp";

pub fn baseDirs(allocator: std.mem.Allocator, env: EnvSnapshot): (BaseDirs?)! {
    const home = env.home orelse return null;
    if (home.len == 0) return null;

    const home_dir = try unsafe { allocator.dupe(u8, home) };
    errdefer { unsafe { allocator.free(home_dir); } }

    const cache_dir = if (p := isAbsolutePosixPath(env.xdg_cache_home))
        try unsafe { allocator.dupe(u8, p) }
    else
        try joinWithSep(allocator, home, ".cache", '/');
    errdefer { unsafe { allocator.free(cache_dir); } }

    const config_dir = if (p := isAbsolutePosixPath(env.xdg_config_home))
        try unsafe { allocator.dupe(u8, p) }
    else
        try joinWithSep(allocator, home, ".config", '/');
    errdefer { unsafe { allocator.free(config_dir); } }

    const data_dir = if (p := isAbsolutePosixPath(env.xdg_data_home))
        try unsafe { allocator.dupe(u8, p) }
    else
        try joinWithSep(allocator, home, ".local/share", '/');
    errdefer { unsafe { allocator.free(data_dir); } }

    const data_local_dir = try unsafe { allocator.dupe(u8, data_dir) };
    errdefer { unsafe { allocator.free(data_local_dir); } }

    const runtime_dir: ([]u8)? = if (p := isAbsolutePosixPath(env.xdg_runtime_dir))
        try unsafe { allocator.dupe(u8, p) }
    else
        null;
    errdefer if (r := runtime_dir) unsafe { allocator.free(r); }

    const executable_dir = if (p := isAbsolutePosixPath(env.xdg_bin_home))
        try unsafe { allocator.dupe(u8, p) }
    else blk: {
        const parent = popPosixParent(data_dir);
        break :blk try joinWithSep(allocator, parent, "bin", '/');
    };

    return BaseDirs{
        .allocator = allocator,
        ._home_dir = home_dir,
        ._cache_dir = cache_dir,
        ._config_dir = config_dir,
        ._data_dir = data_dir,
        ._data_local_dir = data_local_dir,
        ._executable_dir = executable_dir,
        ._runtime_dir = runtime_dir,
    };
}

pub fn userDirs(allocator: std.mem.Allocator, env: EnvSnapshot): (UserDirs?)! {
    const home = env.home orelse return null;
    if (home.len == 0) return null;

    const home_dir = try unsafe { allocator.dupe(u8, home) };
    errdefer { unsafe { allocator.free(home_dir); } }

    const data_dir = if (p := isAbsolutePosixPath(env.xdg_data_home))
        try unsafe { allocator.dupe(u8, p) }
    else
        try joinWithSep(allocator, home, ".local/share", '/');
    defer { unsafe { allocator.free(data_dir); } }

    const font_dir = try joinWithSep(allocator, data_dir, "fonts", '/');

    let ud = UserDirs{
        .allocator = allocator,
        ._home_dir = home_dir,
        ._font_dir = font_dir,
    };
    errdefer ud.deinit();

    // Parse XDG user-dirs.dirs either from injected snapshot or ~/.config/user-dirs.dirs
    if (content := env.user_dirs_content) {
        try parseXdgUserDirs(allocator, home, content, &ud);
    } else {
        const cfg_base = if (p := isAbsolutePosixPath(env.xdg_config_home))
            try unsafe { allocator.dupe(u8, p) }
        else
            try joinWithSep(allocator, home, ".config", '/');
        defer { unsafe { allocator.free(cfg_base); } }

        const cfg_file = try joinWithSep(allocator, cfg_base, "user-dirs.dirs", '/');
        defer { unsafe { allocator.free(cfg_file); } }

        if (file_bytes := readSmallFile(allocator, cfg_file)) {
            defer { unsafe { allocator.free(file_bytes); } }
            try parseXdgUserDirs(allocator, home, file_bytes, &ud);
        }
    }

    return ud;
}

fn readSmallFile(allocator: std.mem.Allocator, path: []const u8): ([]u8)? {
    if (!exists(path)) return null;
    const content = readFileSync(path);
    return unsafe { allocator.dupe(u8, content) } catch null;
}

/// Parses freedesktop `user-dirs.dirs` lines like `XDG_MUSIC_DIR="$HOME/Music"`.
fn parseXdgUserDirs(allocator: std.mem.Allocator, home: []const u8, content: []const u8, out: *UserDirs): (void)! {
    let it = std.mem.splitScalar(u8, content, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0 or line[0] == '#') continue;
        if (!std.mem.startsWith(u8, line, "XDG_")) continue;
        const eq = std.mem.indexOfScalar(u8, line, '=') orelse continue;
        const key_part = line[4..eq];
        if (!std.mem.endsWith(u8, key_part, "_DIR")) continue;
        const name = key_part[0 .. key_part.len - 4];

        let val = std.mem.trim(u8, line[eq + 1 ..], " \t");
        if (val.len >= 2 and val[0] == '"' and val[val.len - 1] == '"') {
            val = val[1 .. val.len - 1];
        }
        if (val.len == 0) continue;

        let resolved: ([]u8)? = null;
        if (std.mem.startsWith(u8, val, "$HOME/")) {
            resolved = try joinWithSep(allocator, home, val[6..], '/');
        } else if (std.mem.eql(u8, val, "$HOME")) {
            continue;
        } else if (val[0] == '/') {
            resolved = try unsafe { allocator.dupe(u8, val) };
        } else {
            continue;
        }

        if (r := resolved) {
            if (std.mem.eql(u8, name, "MUSIC")) {
                if (old := out._audio_dir) unsafe { allocator.free(old); }
                out._audio_dir = r;
            } else if (std.mem.eql(u8, name, "DESKTOP")) {
                if (old := out._desktop_dir) unsafe { allocator.free(old); }
                out._desktop_dir = r;
            } else if (std.mem.eql(u8, name, "DOCUMENTS")) {
                if (old := out._document_dir) unsafe { allocator.free(old); }
                out._document_dir = r;
            } else if (std.mem.eql(u8, name, "DOWNLOAD")) {
                if (old := out._download_dir) unsafe { allocator.free(old); }
                out._download_dir = r;
            } else if (std.mem.eql(u8, name, "PICTURES")) {
                if (old := out._picture_dir) unsafe { allocator.free(old); }
                out._picture_dir = r;
            } else if (std.mem.eql(u8, name, "PUBLICSHARE")) {
                if (old := out._public_dir) unsafe { allocator.free(old); }
                out._public_dir = r;
            } else if (std.mem.eql(u8, name, "TEMPLATES")) {
                if (old := out._template_dir) unsafe { allocator.free(old); }
                out._template_dir = r;
            } else if (std.mem.eql(u8, name, "VIDEOS")) {
                if (old := out._video_dir) unsafe { allocator.free(old); }
                out._video_dir = r;
            } else {
                unsafe { allocator.free(r); }
            }
        }
    }
}

pub fn projectDirsFromPath(allocator: std.mem.Allocator, project_path: []const u8, env: EnvSnapshot): (ProjectDirs?)! {
    const home = env.home orelse return null;
    if (home.len == 0) return null;

    const ppath = try unsafe { allocator.dupe(u8, project_path) };
    errdefer { unsafe { allocator.free(ppath); } }

    const cache_base = if (p := isAbsolutePosixPath(env.xdg_cache_home))
        try unsafe { allocator.dupe(u8, p) }
    else
        try joinWithSep(allocator, home, ".cache", '/');
    defer { unsafe { allocator.free(cache_base); } }
    const cache_dir = try joinWithSep(allocator, cache_base, project_path, '/');
    errdefer { unsafe { allocator.free(cache_dir); } }

    const config_base = if (p := isAbsolutePosixPath(env.xdg_config_home))
        try unsafe { allocator.dupe(u8, p) }
    else
        try joinWithSep(allocator, home, ".config", '/');
    defer { unsafe { allocator.free(config_base); } }
    const config_dir = try joinWithSep(allocator, config_base, project_path, '/');
    errdefer { unsafe { allocator.free(config_dir); } }

    const data_base = if (p := isAbsolutePosixPath(env.xdg_data_home))
        try unsafe { allocator.dupe(u8, p) }
    else
        try joinWithSep(allocator, home, ".local/share", '/');
    defer { unsafe { allocator.free(data_base); } }
    const data_dir = try joinWithSep(allocator, data_base, project_path, '/');
    errdefer { unsafe { allocator.free(data_dir); } }

    const data_local_dir = try unsafe { allocator.dupe(u8, data_dir) };
    errdefer { unsafe { allocator.free(data_local_dir); } }

    const runtime_dir: ([]u8)? = if (p := isAbsolutePosixPath(env.xdg_runtime_dir))
        try joinWithSep(allocator, p, project_path, '/')
    else
        null;

    return ProjectDirs{
        .allocator = allocator,
        ._project_path = ppath,
        ._cache_dir = cache_dir,
        ._config_dir = config_dir,
        ._data_dir = data_dir,
        ._data_local_dir = data_local_dir,
        ._runtime_dir = runtime_dir,
    };
}

pub fn projectDirsFrom(allocator: std.mem.Allocator, _qualifier: []const u8, _organization: []const u8, application: []const u8, env: EnvSnapshot): (ProjectDirs?)! {
    const slug = try trimAndLowercaseThenReplaceSpaces(allocator, application, "");
    defer { unsafe { allocator.free(slug); } }
    return projectDirsFromPath(allocator, slug, env);
}

/// Trims whitespace, lowercases ASCII letters, and joins tokens with `replacement`.
pub fn trimAndLowercaseThenReplaceSpaces(allocator: std.mem.Allocator, name: []const u8, replacement: []const u8): ([]u8)! {
    let buf = OwnedBytes.init(allocator);
    let first = true;
    let i: usize = 0;
    while (i < name.len) {
        while (i < name.len and isAsciiSpace(name[i])) : (i += 1) {}
        if (i >= name.len) break;
        if (!first and replacement.len > 0) {
            try buf.appendSlice(replacement);
        }
        first = false;
        while (i < name.len and !isAsciiSpace(name[i])) : (i += 1) {
            try buf.appendByte(std.ascii.toLower(name[i]));
        }
    }
    return buf.toOwnedSlice();
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\n' or c == '\r';
}
