const std = @import("std");
import { startsWith, strEq } from "cap:ascii";
import { exists, mkdir, readFileSync, remove, rmdir, writeFileSync } from "cap:fs";
import { DEFAULT_FLAGS, defaultFlagsSlice } from "./flags.cp";
import {
    ChromeLauncherError,
    Platform,
    getEnv,
    getPlatform,
    isSupportedPlatform,
    makeTmpDir,
    toWin32Path,
} from "./utils.cp";
import { darwinFast, findInstallationsForPlatform } from "./chrome_finder.cp";

pub const STDERR_LOG_TAIL_BYTES: usize = 1024 * 1024;
pub const SIGINT_EXIT_CODE: u8 = 130;
pub const SIGTERM_EXIT_CODE: u8 = 143;

pub enum UserDataDirOption {
    auto_temp,
    default_profile,
    custom_path,
}

pub struct LaunchOptions {
    pub starting_url: []const u8 = "about:blank",
    pub chrome_flags: []const []const u8 = &.{},
    pub prefs_json: ([]const u8)? = null,
    pub port: u16 = 0,
    pub port_strict_mode: bool = false,
    pub handle_sigint: bool = true,
    pub chrome_path: ([]const u8)? = null,
    pub user_data_dir_mode: UserDataDirOption = .auto_temp,
    pub user_data_dir: ([]const u8)? = null,
    pub ignore_default_flags: bool = false,
    pub connection_poll_interval_ms: u32 = 500,
    pub max_connection_retries: u32 = 50,
    pub platform_override: Platform? = null,
}

pub struct LaunchedChrome {
    pub pid: i64,
    pub port: u16,
    pub user_data_dir: ([]const u8)?,
}

pub struct Launcher {
    pub opts: LaunchOptions = LaunchOptions{},
    pub port: u16 = 0,
    pub pid: i64 = 0,
    pub chrome_path: ([]const u8)? = null,
    pub user_data_dir: ([]const u8)? = null,
    pub owns_tmp_dir: bool = false,
    pub use_default_profile: bool = false,
    pub use_remote_debugging_pipe: bool = false,
    pub tmp_dir_and_pid_file_ready: bool = false,
    pub pid_file: ([]u8)? = null,
    pub err_log_path: ([]u8)? = null,
    pub out_log_path: ([]u8)? = null,

    pub static fn init(opts: LaunchOptions): !Launcher {
        let use_default = false;
        let user_dir: ([]const u8)? = null;
        switch (opts.user_data_dir_mode) {
            .default_profile => {
                use_default = true;
                user_dir = null;
            },
            .custom_path => {
                const p = opts.user_data_dir orelse return error.InvalidUserDataDirectory;
                if (p.len == 0) return error.InvalidUserDataDirectory;
                user_dir = p;
            },
            .auto_temp => {
                user_dir = opts.user_data_dir;
            },
        }
        let use_pipe = false;
        for (f of opts.chrome_flags) {
            if (startsWith(f, "--remote-debugging-pipe")) {
                use_pipe = true;
                break;
            }
        }
        return Launcher{
            opts: opts,
            port: opts.port,
            chrome_path: opts.chrome_path,
            user_data_dir: user_dir,
            use_default_profile: use_default,
            use_remote_debugging_pipe: use_pipe,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (p := _.pid_file) unsafe { allocator.free(p); }
        if (p := _.err_log_path) unsafe { allocator.free(p); }
        if (p := _.out_log_path) unsafe { allocator.free(p); }
        if (_.owns_tmp_dir) {
            if (d := _.user_data_dir) unsafe { allocator.free(d); }
        }
        _.pid_file = null;
        _.err_log_path = null;
        _.out_log_path = null;
        _.user_data_dir = null;
        _.owns_tmp_dir = false;
    }

    pub static fn defaultFlags(): []const []const u8 {
        return defaultFlagsSlice();
    }

    pub static fn getFirstInstallation(allocator: std.mem.Allocator): !([]const u8)? {
        const plat = getPlatform();
        if (plat == .darwin) {
            if (fast := darwinFast()) return fast;
        }
        const list = findInstallationsForPlatform(allocator, plat) catch return null;
        defer { unsafe { allocator.free(list); } }
        if (list.len == 0) return null;
        return list[0];
    }

    pub static fn getInstallations(allocator: std.mem.Allocator): ![][]const u8 {
        return try findInstallationsForPlatform(allocator, getPlatform());
    }

    pub fn effectivePlatform(): Platform {
        return _.opts.platform_override orelse getPlatform();
    }

    pub fn buildFlags(allocator: std.mem.Allocator): ![][]u8 {
        const plat = _.effectivePlatform();
        let flags: std.ArrayList([]u8) = .empty;
        errdefer {
            for (item of flags.items) unsafe { allocator.free(item); }
            flags.deinit(allocator);
        }

        if (!_.opts.ignore_default_flags) {
            for (f of DEFAULT_FLAGS) {
                try flags.append(allocator, try unsafe { allocator.dupe(u8, f) });
            }
        }
        if (!_.use_remote_debugging_pipe) {
            try flags.append(allocator, try std.fmt.allocPrint(allocator, "--remote-debugging-port={d}", .{_.port}));
        }
        if (!_.opts.ignore_default_flags && plat == .linux) {
            try flags.append(allocator, try unsafe { allocator.dupe(u8, "--disable-setuid-sandbox") });
        }
        if (!_.use_default_profile) {
            if (dir := _.user_data_dir) {
                if (plat == .wsl) {
                    const win_dir = try toWin32Path(allocator, dir);
                    defer { unsafe { allocator.free(win_dir); } }
                    try flags.append(allocator, try std.fmt.allocPrint(allocator, "--user-data-dir={s}", .{win_dir}));
                } else {
                    try flags.append(allocator, try std.fmt.allocPrint(allocator, "--user-data-dir={s}", .{dir}));
                }
            }
        }
        if (getEnv("HEADLESS") != null) {
            try flags.append(allocator, try unsafe { allocator.dupe(u8, "--headless") });
        }
        for (f of _.opts.chrome_flags) {
            try flags.append(allocator, try unsafe { allocator.dupe(u8, f) });
        }
        try flags.append(allocator, try unsafe { allocator.dupe(u8, _.opts.starting_url) });
        return try flags.toOwnedSlice(allocator);
    }

    pub fn prepare(*_, allocator: std.mem.Allocator): !void {
        const plat = _.effectivePlatform();
        if (!isSupportedPlatform(plat)) {
            return error.UnsupportedPlatform;
        }
        if (_.user_data_dir == null && !_.use_default_profile) {
            const tmp = try makeTmpDir(allocator);
            _.user_data_dir = tmp;
            _.owns_tmp_dir = true;
        }
        if (dir := _.user_data_dir) {
            if (!exists(dir)) {
                mkdir(dir);
            }
            _.out_log_path = try std.fmt.allocPrint(allocator, "{s}/chrome-out.log", .{dir});
            _.err_log_path = try std.fmt.allocPrint(allocator, "{s}/chrome-err.log", .{dir});
            _.pid_file = try std.fmt.allocPrint(allocator, "{s}/chrome.pid", .{dir});
            try _.setBrowserPrefs(allocator);
        }
        _.tmp_dir_and_pid_file_ready = true;
    }

    pub fn setBrowserPrefs(*_, allocator: std.mem.Allocator): !void {
        const prefs = _.opts.prefs_json orelse return;
        if (prefs.len == 0) return;
        const dir = _.user_data_dir orelse return;
        const profile_dir = try std.fmt.allocPrint(allocator, "{s}/Default", .{dir});
        defer { unsafe { allocator.free(profile_dir); } }
        if (!exists(profile_dir)) {
            mkdir(profile_dir);
        }
        const pref_file = try std.fmt.allocPrint(allocator, "{s}/Preferences", .{profile_dir});
        defer { unsafe { allocator.free(pref_file); } }
        writeFileSync(pref_file, prefs);
    }

    pub static fn debuggingPortFromStderr(stderr: []const u8): u16? {
        const prefix = "DevTools listening on ws://";
        let pos: usize = 0;
        let last_port: u16? = null;
        while (pos < stderr.len) {
            const rel = std.mem.indexOf(u8, stderr[pos..], prefix) orelse break;
            const ws_start = pos + rel + prefix.len;
            // Find ':' separating host and port before '/'
            let scan = ws_start;
            let colon_pos: usize? = null;
            while (scan < stderr.len && stderr[scan] != '/' && stderr[scan] != '\n' && stderr[scan] != '\r') {
                if (stderr[scan] == ':') colon_pos = scan;
                scan += 1;
            }
            if (cpos := colon_pos) {
                if (scan < stderr.len && stderr[scan] == '/') {
                    const port_str = stderr[cpos + 1 .. scan];
                    if (port_str.len > 0) {
                        const parsed = std.fmt.parseInt(u16, port_str, 10) catch null;
                        if (parsed != null) last_port = parsed;
                    }
                }
            }
            pos = ws_start;
        }
        return last_port;
    }

    pub fn readChromeStderr(allocator: std.mem.Allocator): ![]u8 {
        const path = _.err_log_path orelse return try unsafe { allocator.dupe(u8, "") };
        if (!exists(path)) return try unsafe { allocator.dupe(u8, "") };
        const full = readFileSync(path);
        const start = if (full.len > STDERR_LOG_TAIL_BYTES) full.len - STDERR_LOG_TAIL_BYTES else 0;
        return try unsafe { allocator.dupe(u8, full[start..]) };
    }

    pub fn isDebuggerReady(): bool {
        if (_.port == 0) return false;
        const addr = std.net.Address.parseIp4("127.0.0.1", _.port) catch return false;
        const stream = std.net.tcpConnectToAddress(addr) catch return false;
        stream.close();
        return true;
    }

    pub fn destroyTmp(*_, allocator: std.mem.Allocator) {
        if (!_.owns_tmp_dir) return;
        const dir = _.user_data_dir orelse return;
        if (p := _.err_log_path) { if (exists(p)) remove(p); }
        if (p := _.out_log_path) { if (exists(p)) remove(p); }
        if (p := _.pid_file) { if (exists(p)) remove(p); }
        const pref_file = std.fmt.allocPrint(allocator, "{s}/Default/Preferences", .{dir}) catch null;
        if (pf := pref_file) {
            if (exists(pf)) remove(pf);
            unsafe { allocator.free(pf); }
        }
        const def_dir = std.fmt.allocPrint(allocator, "{s}/Default", .{dir}) catch null;
        if (dd := def_dir) {
            if (exists(dd)) rmdir(dd);
            unsafe { allocator.free(dd); }
        }
        if (exists(dir)) rmdir(dir);
    }
}

pub fn getChromePath(allocator: std.mem.Allocator): ![]const u8 {
    const inst = (try Launcher.getFirstInstallation(allocator)) orelse return error.ChromeNotInstalled;
    return inst;
}
