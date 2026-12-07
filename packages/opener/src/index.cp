// Source: npm/opener@1.5.2 (https://github.com/domenic/opener, WTFPL OR MIT) | Upstream LOC: 76 -> CP LOC: 81 (106.6%)
// Cross-platform OS opener command builder (xdg-open / open / cmd.exe /c start "" with WSL & Windows escaping).

const std = @import("std");
const builtin = @import("builtin");

pub struct OpenerOptions {
    pub command: ([]const u8)? = null;
    pub platform_override: ([]const u8)? = null;
    pub os_release_override: ([]const u8)? = null;
}

pub struct OpenerCommand {
    pub program: []u8;
    pub args: std.ArrayList([]u8);

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.program);
        for (a of _.args.items) allocator.free(a);
        _.args.deinit(allocator);
    }
}

/// Detect effective platform ("win32", "darwin", "linux"), treating WSL Linux as "win32".
pub fn detectPlatform(options: OpenerOptions): []const u8 {
    let plat: []const u8 = options.platform_override orelse switch (builtin.os.tag) {
        .windows => "win32",
        .macos => "darwin",
        else => "linux",
    };
    if (std.mem.eql(u8, plat, "linux")) {
        if (rel := options.os_release_override) {
            if (std.mem.indexOf(u8, rel, "Microsoft") != null || std.mem.indexOf(u8, rel, "WSL") != null) {
                plat = "win32";
            }
        }
    }
    return plat;
}

/// Escape `&` and `^` with `^` for Windows `cmd.exe /c start`.
pub fn escapeWindowsArg(allocator: std.mem.Allocator, value: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (ch of value) {
        if (ch == '&' || ch == '^') try out.append(allocator, '^');
        try out.append(allocator, ch);
    }
    return out.toOwnedSlice(allocator);
}

/// Build the exact OS-specific opener executable and argument vector.
pub fn buildCommand(
    allocator: std.mem.Allocator,
    raw_args: []const []const u8,
    options: OpenerOptions,
): !OpenerCommand {
    const plat = detectPlatform(options);
    const is_win = std.mem.eql(u8, plat, "win32");
    let prog: []const u8 = if (is_win) "cmd.exe" else if (std.mem.eql(u8, plat, "darwin")) "open" else "xdg-open";

    let out_args = std.ArrayList([]u8).empty;
    errdefer {
        for (a of out_args.items) allocator.free(a);
        out_args.deinit(allocator);
    }

    if (is_win) {
        try out_args.append(allocator, try allocator.dupe(u8, "/c"));
        try out_args.append(allocator, try allocator.dupe(u8, "start"));
        try out_args.append(allocator, try allocator.dupe(u8, "\"\""));
        if (cmd := options.command) try out_args.append(allocator, try escapeWindowsArg(allocator, cmd));
        for (a of raw_args) try out_args.append(allocator, try escapeWindowsArg(allocator, a));
    } else {
        if (cmd := options.command) prog = cmd;
        for (a of raw_args) try out_args.append(allocator, try allocator.dupe(u8, a));
    }

    const owned_prog = try allocator.dupe(u8, prog);
    return OpenerCommand{ program: owned_prog, args: out_args };
}
