// cap/test/testPkgDirectoriesNext.cp — Tests for directories-next package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Platform,
    EnvSnapshot,
    BaseDirs,
    UserDirs,
    ProjectDirs,
    trimAndLowercaseThenReplaceSpaces,
} from "directories-next";

test("directories-next: Linux XDG BaseDirs, UserDirs, and ProjectDirs", () => {
    const alloc = std.heap.page_allocator;
    const env = EnvSnapshot{
        .home = "/home/alice",
        .xdg_runtime_dir = "/run/user/1001",
        .user_dirs_content = "XDG_MUSIC_DIR=\"$HOME/Music\"\nXDG_DESKTOP_DIR=\"$HOME/Desktop\"\nXDG_DOWNLOAD_DIR=\"/mnt/downloads\"\n",
    };

    let base_opt = try BaseDirs.initWithEnv(alloc, env, .Linux);
    expect(base_opt != null).toBe(true);
    let base = base_opt.?;
    defer base.deinit();
    expect(std.mem.eql(u8, base.homeDir(), "/home/alice")).toBe(true);
    expect(std.mem.eql(u8, base.cacheDir(), "/home/alice/.cache")).toBe(true);
    expect(std.mem.eql(u8, base.configDir(), "/home/alice/.config")).toBe(true);
    expect(std.mem.eql(u8, base.dataDir(), "/home/alice/.local/share")).toBe(true);
    expect(std.mem.eql(u8, base.executableDir().?, "/home/alice/.local/bin")).toBe(true);
    expect(std.mem.eql(u8, base.runtimeDir().?, "/run/user/1001")).toBe(true);

    let user_opt = try UserDirs.initWithEnv(alloc, env, .Linux);
    expect(user_opt != null).toBe(true);
    let user = user_opt.?;
    defer user.deinit();
    expect(std.mem.eql(u8, user.audioDir().?, "/home/alice/Music")).toBe(true);
    expect(std.mem.eql(u8, user.desktopDir().?, "/home/alice/Desktop")).toBe(true);
    expect(std.mem.eql(u8, user.downloadDir().?, "/mnt/downloads")).toBe(true);
    expect(std.mem.eql(u8, user.fontDir().?, "/home/alice/.local/share/fonts")).toBe(true);

    let proj_opt = try ProjectDirs.fromWithEnv(alloc, "com", "Foo Corp", "Bar App", env, .Linux);
    expect(proj_opt != null).toBe(true);
    let proj = proj_opt.?;
    defer proj.deinit();
    expect(std.mem.eql(u8, proj.projectPath(), "barapp")).toBe(true);
    expect(std.mem.eql(u8, proj.configDir(), "/home/alice/.config/barapp")).toBe(true);
    expect(std.mem.eql(u8, proj.runtimeDir().?, "/run/user/1001/barapp")).toBe(true);
});

test("directories-next: macOS, Windows, WASM, and helper", () => {
    const alloc = std.heap.page_allocator;

    const mac_env = EnvSnapshot{ .home = "/Users/Alice" };
    let mp = (try ProjectDirs.fromWithEnv(alloc, "com", "Foo Corp", "Bar App", mac_env, .MacOS)).?;
    defer mp.deinit();
    expect(std.mem.eql(u8, mp.projectPath(), "com.Foo-Corp.Bar-App")).toBe(true);
    expect(std.mem.eql(u8, mp.configDir(), "/Users/Alice/Library/Application Support/com.Foo-Corp.Bar-App")).toBe(true);
    expect(std.mem.eql(u8, mp.cacheDir(), "/Users/Alice/Library/Caches/com.Foo-Corp.Bar-App")).toBe(true);

    const win_env = EnvSnapshot{
        .user_profile = "C:\\Users\\Alice",
        .app_data = "C:\\Users\\Alice\\AppData\\Roaming",
        .local_app_data = "C:\\Users\\Alice\\AppData\\Local",
    };
    let wp = (try ProjectDirs.fromWithEnv(alloc, "com", "Foo Corp", "Bar App", win_env, .Windows)).?;
    defer wp.deinit();
    expect(std.mem.eql(u8, wp.projectPath(), "Foo Corp\\Bar App")).toBe(true);
    expect(std.mem.eql(u8, wp.configDir(), "C:\\Users\\Alice\\AppData\\Roaming\\Foo Corp\\Bar App\\config")).toBe(true);
    expect(std.mem.eql(u8, wp.cacheDir(), "C:\\Users\\Alice\\AppData\\Local\\Foo Corp\\Bar App\\cache")).toBe(true);

    const wasm_base = try BaseDirs.initWithEnv(alloc, mac_env, .Wasm);
    expect(wasm_base == null).toBe(true);

    const slug = try trimAndLowercaseThenReplaceSpaces(alloc, "  Bar   App  ", "-");
    defer alloc.free(slug);
    expect(std.mem.eql(u8, slug, "bar-app")).toBe(true);
});
