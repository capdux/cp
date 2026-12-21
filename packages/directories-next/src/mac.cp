// macOS / iOS Standard Directories implementation.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    BaseDirs,
    UserDirs,
    ProjectDirs,
    EnvSnapshot,
    joinWithSep,
} from "./index.cp";

pub fn baseDirs(allocator: std.mem.Allocator, env: EnvSnapshot): (BaseDirs?)! {
    const home = env.home orelse return null;
    if (home.len == 0) return null;

    const home_dir = try unsafe { allocator.dupe(u8, home) };
    errdefer { unsafe { allocator.free(home_dir); } }

    const cache_dir = try joinWithSep(allocator, home, "Library/Caches", '/');
    errdefer { unsafe { allocator.free(cache_dir); } }

    const config_dir = try joinWithSep(allocator, home, "Library/Application Support", '/');
    errdefer { unsafe { allocator.free(config_dir); } }

    const data_dir = try unsafe { allocator.dupe(u8, config_dir) };
    errdefer { unsafe { allocator.free(data_dir); } }

    const data_local_dir = try unsafe { allocator.dupe(u8, data_dir) };

    return BaseDirs{
        .allocator = allocator,
        ._home_dir = home_dir,
        ._cache_dir = cache_dir,
        ._config_dir = config_dir,
        ._data_dir = data_dir,
        ._data_local_dir = data_local_dir,
        ._executable_dir = null,
        ._runtime_dir = null,
    };
}

pub fn userDirs(allocator: std.mem.Allocator, env: EnvSnapshot): (UserDirs?)! {
    const home = env.home orelse return null;
    if (home.len == 0) return null;

    let ud = UserDirs{
        .allocator = allocator,
        ._home_dir = try unsafe { allocator.dupe(u8, home) },
    };
    errdefer ud.deinit();

    ud._audio_dir = try joinWithSep(allocator, home, "Music", '/');
    ud._desktop_dir = try joinWithSep(allocator, home, "Desktop", '/');
    ud._document_dir = try joinWithSep(allocator, home, "Documents", '/');
    ud._download_dir = try joinWithSep(allocator, home, "Downloads", '/');
    ud._font_dir = try joinWithSep(allocator, home, "Library/Fonts", '/');
    ud._picture_dir = try joinWithSep(allocator, home, "Pictures", '/');
    ud._public_dir = try joinWithSep(allocator, home, "Public", '/');
    ud._template_dir = null;
    ud._video_dir = try joinWithSep(allocator, home, "Movies", '/');

    return ud;
}

pub fn projectDirsFromPath(allocator: std.mem.Allocator, project_path: []const u8, env: EnvSnapshot): (ProjectDirs?)! {
    const home = env.home orelse return null;
    if (home.len == 0) return null;

    const ppath = try unsafe { allocator.dupe(u8, project_path) };
    errdefer { unsafe { allocator.free(ppath); } }

    const cache_base = try joinWithSep(allocator, home, "Library/Caches", '/');
    defer { unsafe { allocator.free(cache_base); } }
    const cache_dir = try joinWithSep(allocator, cache_base, project_path, '/');
    errdefer { unsafe { allocator.free(cache_dir); } }

    const cfg_base = try joinWithSep(allocator, home, "Library/Application Support", '/');
    defer { unsafe { allocator.free(cfg_base); } }
    const config_dir = try joinWithSep(allocator, cfg_base, project_path, '/');
    errdefer { unsafe { allocator.free(config_dir); } }

    const data_dir = try unsafe { allocator.dupe(u8, config_dir) };
    errdefer { unsafe { allocator.free(data_dir); } }

    const data_local_dir = try unsafe { allocator.dupe(u8, data_dir) };

    return ProjectDirs{
        .allocator = allocator,
        ._project_path = ppath,
        ._cache_dir = cache_dir,
        ._config_dir = config_dir,
        ._data_dir = data_dir,
        ._data_local_dir = data_local_dir,
        ._runtime_dir = null,
    };
}

pub fn projectDirsFrom(allocator: std.mem.Allocator, qualifier: []const u8, organization: []const u8, application: []const u8, env: EnvSnapshot): (ProjectDirs?)! {
    let bundle = OwnedBytes.init(allocator);

    let first = true;
    const raw_parts: [3][]const u8 = [qualifier, organization, application];
    for (part of raw_parts) {
        if (part.len == 0) continue;
        if (!first) try bundle.appendByte('.');
        first = false;
        for (c of part) {
            try bundle.appendByte(if (c == ' ') '-' else c);
        }
    }

    return projectDirsFromPath(allocator, bundle.items, env);
}
