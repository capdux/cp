// Windows Known Folders convention implementation.

const std = @import("std");
import {
    BaseDirs,
    UserDirs,
    ProjectDirs,
    EnvSnapshot,
    joinWithSep,
} from "./index.cp";

pub fn baseDirs(allocator: std.mem.Allocator, env: EnvSnapshot): (BaseDirs?)! {
    const profile = env.user_profile orelse env.home orelse return null;
    if (profile.len == 0) return null;

    const roaming = env.app_data orelse return null;
    const local = env.local_app_data orelse return null;
    if (roaming.len == 0 or local.len == 0) return null;

    const home_dir = try unsafe { allocator.dupe(u8, profile) };
    errdefer { unsafe { allocator.free(home_dir); } }

    const data_dir = try unsafe { allocator.dupe(u8, roaming) };
    errdefer { unsafe { allocator.free(data_dir); } }

    const data_local_dir = try unsafe { allocator.dupe(u8, local) };
    errdefer { unsafe { allocator.free(data_local_dir); } }

    const cache_dir = try unsafe { allocator.dupe(u8, local) };
    errdefer { unsafe { allocator.free(cache_dir); } }

    const config_dir = try unsafe { allocator.dupe(u8, roaming) };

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
    const profile = env.user_profile orelse env.home orelse return null;
    if (profile.len == 0) return null;

    let ud = UserDirs{
        .allocator = allocator,
        ._home_dir = try unsafe { allocator.dupe(u8, profile) },
    };
    errdefer ud.deinit();

    ud._audio_dir = try joinWithSep(allocator, profile, "Music", '\\');
    ud._desktop_dir = try joinWithSep(allocator, profile, "Desktop", '\\');
    ud._document_dir = try joinWithSep(allocator, profile, "Documents", '\\');
    ud._download_dir = try joinWithSep(allocator, profile, "Downloads", '\\');
    ud._font_dir = null;
    ud._picture_dir = try joinWithSep(allocator, profile, "Pictures", '\\');
    ud._public_dir = if (pub_dir := env.public_dir)
        try unsafe { allocator.dupe(u8, pub_dir) }
    else
        try joinWithSep(allocator, profile, "Public", '\\');
    ud._template_dir = if (roaming := env.app_data)
        try joinWithSep(allocator, roaming, "Microsoft\\Windows\\Templates", '\\')
    else
        null;
    ud._video_dir = try joinWithSep(allocator, profile, "Videos", '\\');

    return ud;
}

pub fn projectDirsFromPath(allocator: std.mem.Allocator, project_path: []const u8, env: EnvSnapshot): (ProjectDirs?)! {
    const local_root = env.local_app_data orelse return null;
    const roaming_root = env.app_data orelse return null;
    if (local_root.len == 0 or roaming_root.len == 0) return null;

    const ppath = try unsafe { allocator.dupe(u8, project_path) };
    errdefer { unsafe { allocator.free(ppath); } }

    const local_proj = try joinWithSep(allocator, local_root, project_path, '\\');
    defer { unsafe { allocator.free(local_proj); } }
    const roaming_proj = try joinWithSep(allocator, roaming_root, project_path, '\\');
    defer { unsafe { allocator.free(roaming_proj); } }

    const cache_dir = try joinWithSep(allocator, local_proj, "cache", '\\');
    errdefer { unsafe { allocator.free(cache_dir); } }
    const data_local_dir = try joinWithSep(allocator, local_proj, "data", '\\');
    errdefer { unsafe { allocator.free(data_local_dir); } }
    const config_dir = try joinWithSep(allocator, roaming_proj, "config", '\\');
    errdefer { unsafe { allocator.free(config_dir); } }
    const data_dir = try joinWithSep(allocator, roaming_proj, "data", '\\');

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

pub fn projectDirsFrom(allocator: std.mem.Allocator, _qualifier: []const u8, organization: []const u8, application: []const u8, env: EnvSnapshot): (ProjectDirs?)! {
    let ppath: []u8 = undefined;
    if (organization.len > 0 and application.len > 0) {
        ppath = try joinWithSep(allocator, organization, application, '\\');
    } else if (organization.len > 0) {
        ppath = try unsafe { allocator.dupe(u8, organization) };
    } else {
        ppath = try unsafe { allocator.dupe(u8, application) };
    }
    defer { unsafe { allocator.free(ppath); } }
    return projectDirsFromPath(allocator, ppath, env);
}
