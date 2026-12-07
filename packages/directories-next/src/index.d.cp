// Type definitions for CP

import { isAbsolutePosix, isAbsoluteWindows } from "cap:path";
import {  } from "./lin.cp";
import {  } from "./mac.cp";
import {  } from "./win.cp";
export enum Platform {
    Linux,
    MacOS,
    Windows,
    Wasm
}

export class EnvSnapshot {
    home: (&[]u8)?,
    xdg_cache_home: (&[]u8)?,
    xdg_config_home: (&[]u8)?,
    xdg_data_home: (&[]u8)?,
    xdg_bin_home: (&[]u8)?,
    xdg_runtime_dir: (&[]u8)?,
    user_profile: (&[]u8)?,
    app_data: (&[]u8)?,
    local_app_data: (&[]u8)?,
    public_dir: (&[]u8)?,
    user_dirs_content: (&[]u8)?,
    fn fromProcess(): EnvSnapshot;
}

export fn isAbsolutePosixPath(p: (&[]u8)?): (&[]u8)?;
export fn isAbsoluteWindowsPath(p: (&[]u8)?): (&[]u8)?;
export fn getEnvVar(key: [*:0]&u8!): (&[]u8)?;
export fn joinWithSep(allocator: std.mem.Allocator, base: &[]u8, child: &[]u8, sep: u8): ![]u8;
export fn popPosixParent(path: &[]u8): &[]u8;
export fn freeOpt(allocator: std.mem.Allocator, p: ([]u8)?);
export class BaseDirs {
    allocator: std.mem.Allocator,
    _home_dir: []u8,
    _cache_dir: []u8,
    _config_dir: []u8,
    _data_dir: []u8,
    _data_local_dir: []u8,
    _executable_dir: ([]u8)?,
    _runtime_dir: ([]u8)?,
    fn init(allocator: std.mem.Allocator): !BaseDirs?;
    fn initWithEnv(allocator: std.mem.Allocator, env: EnvSnapshot, platform: Platform): !BaseDirs?;
    fn deinit(_: auto);
    fn homeDir(): &[]u8;
    fn cacheDir(): &[]u8;
    fn configDir(): &[]u8;
    fn dataDir(): &[]u8;
    fn dataLocalDir(): &[]u8;
    fn executableDir(): (&[]u8)?;
    fn runtimeDir(): (&[]u8)?;
}

export class UserDirs {
    allocator: std.mem.Allocator,
    _home_dir: []u8,
    _audio_dir: ([]u8)?,
    _desktop_dir: ([]u8)?,
    _document_dir: ([]u8)?,
    _download_dir: ([]u8)?,
    _font_dir: ([]u8)?,
    _picture_dir: ([]u8)?,
    _public_dir: ([]u8)?,
    _template_dir: ([]u8)?,
    _video_dir: ([]u8)?,
    fn init(allocator: std.mem.Allocator): !UserDirs?;
    fn initWithEnv(allocator: std.mem.Allocator, env: EnvSnapshot, platform: Platform): !UserDirs?;
    fn deinit(_: auto);
    fn homeDir(): &[]u8;
    fn audioDir(): (&[]u8)?;
    fn desktopDir(): (&[]u8)?;
    fn documentDir(): (&[]u8)?;
    fn downloadDir(): (&[]u8)?;
    fn fontDir(): (&[]u8)?;
    fn pictureDir(): (&[]u8)?;
    fn publicDir(): (&[]u8)?;
    fn templateDir(): (&[]u8)?;
    fn videoDir(): (&[]u8)?;
}

export class ProjectDirs {
    allocator: std.mem.Allocator,
    _project_path: []u8,
    _cache_dir: []u8,
    _config_dir: []u8,
    _data_dir: []u8,
    _data_local_dir: []u8,
    _runtime_dir: ([]u8)?,
    fn fromPath(allocator: std.mem.Allocator, project_path: &[]u8): !ProjectDirs?;
    fn fromPathWithEnv(allocator: std.mem.Allocator, project_path: &[]u8, env: EnvSnapshot, platform: Platform): !ProjectDirs?;
    fn from(allocator: std.mem.Allocator, qualifier: &[]u8, organization: &[]u8, application: &[]u8): !ProjectDirs?;
    fn fromWithEnv(allocator: std.mem.Allocator, qualifier: &[]u8, organization: &[]u8, application: &[]u8, env: EnvSnapshot, platform: Platform): !ProjectDirs?;
    fn deinit(_: auto);
    fn projectPath(): &[]u8;
    fn cacheDir(): &[]u8;
    fn configDir(): &[]u8;
    fn dataDir(): &[]u8;
    fn dataLocalDir(): &[]u8;
    fn runtimeDir(): (&[]u8)?;
}

