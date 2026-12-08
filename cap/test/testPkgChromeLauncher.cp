import {
    DEFAULT_FLAGS,
    defaultFlagsSlice,
    LaunchErrorCodes,
    errorInfo,
    Platform,
    getPlatform,
    platformName,
    isSupportedPlatform,
    toWinDirFormat,
    toWin32Path,
    toWSLPath,
    getLocalAppDataPath,
    PriorityRule,
    MatchKind,
    uniqPaths,
    sortInstallations,
    parseDesktopExecLine,
    UserDataDirOption,
    LaunchOptions,
    Launcher,
} from "../../packages/chrome-launcher/src/index.cp";
import { exists, readFileSync, writeFileSync } from "cap:fs";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. DEFAULT_FLAGS & error codes
    {
        const flags = defaultFlagsSlice();
        try std.testing.expectEqual(@as(usize, 23), flags.len);
        try std.testing.expect(std.mem.startsWith(u8, flags[0], "--disable-features="));
        try std.testing.expectEqualStrings("ERR_LAUNCHER_NOT_INSTALLED", LaunchErrorCodes.ERR_LAUNCHER_NOT_INSTALLED);
        const info = errorInfo(error.ChromeNotInstalled);
        try std.testing.expectEqualStrings("No Chrome installations found.", info.message);
    }

    // 2. Platform & WSL/Win32 path conversion
    {
        try std.testing.expect(isSupportedPlatform(.linux));
        try std.testing.expect(isSupportedPlatform(.darwin));
        try std.testing.expect(isSupportedPlatform(.win32));
        try std.testing.expect(isSupportedPlatform(.wsl));
        try std.testing.expect(!isSupportedPlatform(.other));
        try std.testing.expectEqualStrings("linux", platformName(.linux));

        const win = try toWinDirFormat(alloc, "/mnt/c/Users/alice/temp");
        defer alloc.free(win);
        try std.testing.expectEqualStrings("C:\\Users\\alice\\temp", win);

        const passthrough = try toWin32Path(alloc, "D:\\chrome\\profile");
        defer alloc.free(passthrough);
        try std.testing.expectEqualStrings("D:\\chrome\\profile", passthrough);

        const wsl_p = try toWSLPath(alloc, "C:\\Program Files\\Google", "/fallback");
        defer alloc.free(wsl_p);
        try std.testing.expectEqualStrings("/mnt/c/Program Files/Google", wsl_p);

        const app_data = try getLocalAppDataPath(alloc, "/usr/bin:/mnt/c/Users/bob/AppData/Local/Microsoft/WindowsApps");
        defer alloc.free(app_data);
        try std.testing.expectEqualStrings("/mnt/c/Users/bob/AppData/Local", app_data);
    }

    // 3. chrome-finder sorting, dedup, and .desktop Exec= parsing
    {
        const raw: [4][]const u8 = .{
            "/usr/bin/chromium",
            "/usr/bin/google-chrome-stable",
            "/usr/bin/chromium",
            "/opt/google/chrome/chrome-wrapper",
        };
        const dedup = try uniqPaths(alloc, &raw);
        defer alloc.free(dedup);
        try std.testing.expectEqual(@as(usize, 3), dedup.len);

        const rules: [3]PriorityRule = .{
            PriorityRule{ pattern: "chrome-wrapper", kind: .suffix, weight: 51 },
            PriorityRule{ pattern: "google-chrome-stable", kind: .suffix, weight: 50 },
            PriorityRule{ pattern: "chromium", kind: .suffix, weight: 47 },
        };
        const sorted = try sortInstallations(alloc, dedup, &rules);
        defer alloc.free(sorted);
        try std.testing.expectEqualStrings("/opt/google/chrome/chrome-wrapper", sorted[0]);
        try std.testing.expectEqualStrings("/usr/bin/google-chrome-stable", sorted[1]);
        try std.testing.expectEqualStrings("/usr/bin/chromium", sorted[2]);

        const parsed_exec = parseDesktopExecLine("Exec=/opt/google/chrome/google-chrome --profile-directory %U");
        try std.testing.expectEqualStrings("/opt/google/chrome/google-chrome", parsed_exec.?);
        try std.testing.expect(parseDesktopExecLine("Name=Google Chrome") == null);
    }

    // 4. Launcher flags, prepare(), prefs, stderr port parsing, destroyTmp()
    {
        const extra: [1][]const u8 = .{ "--headless=new" };
        let launcher = try Launcher.init(LaunchOptions{
            starting_url: "https://example.com",
            chrome_flags: &extra,
            prefs_json: "{\"profile\":{\"default_content_setting_values\":{\"notifications\":2}}}",
            port: 9222,
            platform_override: .linux,
        });
        defer launcher.deinit(alloc);

        try launcher.prepare(alloc);
        try std.testing.expect(launcher.tmp_dir_and_pid_file_ready);
        try std.testing.expect(launcher.user_data_dir != null);
        const dir = launcher.user_data_dir.?;
        try std.testing.expect(exists(dir));

        const pref_path = try std.fmt.allocPrint(alloc, "{s}/Default/Preferences", .{dir});
        defer alloc.free(pref_path);
        const pref_content = readFileSync(pref_path);
        try std.testing.expect(std.mem.indexOf(u8, pref_content, "notifications") != null);

        const flags = try launcher.buildFlags(alloc);
        defer {
            for (f of flags) alloc.free(f);
            alloc.free(flags);
        }
        try std.testing.expectEqualStrings("https://example.com", flags[flags.len - 1]);
        let found_port = false;
        let found_sandbox = false;
        for (f of flags) {
            if (std.mem.eql(u8, f, "--remote-debugging-port=9222")) found_port = true;
            if (std.mem.eql(u8, f, "--disable-setuid-sandbox")) found_sandbox = true;
        }
        try std.testing.expect(found_port);
        try std.testing.expect(found_sandbox);

        // Stderr tail parsing: must return the LAST DevTools port
        const sample_err =
            "DevTools listening on ws://127.0.0.1:41234/devtools/browser/abc\n" ++
            "some warning line\n" ++
            "DevTools listening on ws://127.0.0.1:59876/devtools/browser/xyz\n";
        writeFileSync(launcher.err_log_path.?, sample_err);
        const read_back = try launcher.readChromeStderr(alloc);
        defer alloc.free(read_back);
        const port_opt = Launcher.debuggingPortFromStderr(read_back);
        try std.testing.expectEqual(@as(u16, 59876), port_opt.?);

        launcher.destroyTmp(alloc);
        try std.testing.expect(!exists(dir));
    }

    // 5. Remote debugging pipe flag skips --remote-debugging-port
    {
        const pipe_flags: [1][]const u8 = .{ "--remote-debugging-pipe=cbor" };
        let l2 = try Launcher.init(LaunchOptions{
            chrome_flags: &pipe_flags,
            ignore_default_flags: true,
            user_data_dir_mode: .default_profile,
        });
        defer l2.deinit(alloc);
        try std.testing.expect(l2.use_remote_debugging_pipe);
        const f2 = try l2.buildFlags(alloc);
        defer {
            for (f of f2) alloc.free(f);
            alloc.free(f2);
        }
        for (f of f2) {
            try std.testing.expect(!std.mem.startsWith(u8, f, "--remote-debugging-port="));
        }
    }

    std.debug.print("testPkgChromeLauncher: PASS\n", .{});
}
