// Windows browser command quoting, UNC path rewriting & launching mirroring `crates.io/webbrowser@1.2.8/src/windows.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Browser, BrowserOptions, TargetType, WebbrowserError } from "./types.cp";
import { CommandSpec, tokenizeWindowsCommand, freeTokenList, runCommand, fileExists } from "./common.cp";

pub const ASSOCF_IS_PROTOCOL: u32 = 0x0000_1000;
pub const ASSOCSTR_COMMAND: i32 = 1;

/// Ensure unquoted Windows browser executable paths containing spaces are properly quoted.
/// Uses `pathExistsFn` predicate (or filesystem check) to detect valid executable prefixes.
pub fn ensureCmdQuotes(alloc: std.mem.Allocator, cmdline: []const u8): ![]u8 {
    if (cmdline.len == 0 or cmdline[0] == '"') {
        return try unsafe { alloc.dupe(u8, cmdline) };
    }
    let end: usize = 0;
    let i: usize = 0;
    while (i < cmdline.len) {
        const ch = cmdline[i];
        if (ch == '"') break;
        if (ch == ' ') {
            const candidate = cmdline[0..i];
            if (fileExists(candidate)) {
                end = i;
                break;
            }
        }
        i += 1;
    }
    if (end > 0) {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '"');
        try out.appendSlice(alloc, cmdline[0..end]);
        try out.append(alloc, '"');
        try out.appendSlice(alloc, cmdline[end..]);
        return try out.toOwnedSlice(alloc);
    }
    return try unsafe { alloc.dupe(u8, cmdline) };
}

/// Return the URL string to pass to a Windows browser for `target`.
/// Rewrites UNC file URLs (`file://server/share/...`) into the 5-slash form
/// `file://///server/share/...` so Chrome/Edge/Firefox resolve `\\server\share\...` properly.
pub fn uncAwareUrlArg(alloc: std.mem.Allocator, target: *const TargetType): ![]u8 {
    if (std.mem.eql(u8, target.scheme(), "file")) {
        if (host := target.hostStr()) {
            if (host.len > 0) {
                let out = OwnedBytes.init(alloc);
                try out.appendSlice("file://///");
                try out.appendSlice(host);
                try out.appendSlice(target.pathStr());
                return try out.toOwnedSlice();
            }
        }
    }
    return try unsafe { alloc.dupe(u8, target.asStr()) };
}

/// Given a registry browser command line (`cmdline`) and a `TargetType`,
/// expand `%0` / `%1` placeholders into the UNC-aware URL and produce a `CommandSpec`.
pub fn getBrowserCmd(alloc: std.mem.Allocator, cmdline: []const u8, target: *const TargetType): !(CommandSpec?) {
    const url_arg = try uncAwareUrlArg(alloc, target);
    defer { unsafe { alloc.free(url_arg); } }

    let tokens = try tokenizeWindowsCommand(alloc, cmdline);
    defer freeTokenList(alloc, &tokens);

    if (tokens.items.len == 0) return null;

    const first = if (std.mem.eql(u8, tokens.items[0], "%0") or std.mem.eql(u8, tokens.items[0], "%1")) url_arg else tokens.items[0];
    let spec = try CommandSpec.init(alloc, first);
    errdefer spec.deinit();

    let i: usize = 1;
    while (i < tokens.items.len) {
        const t = tokens.items[i];
        if (std.mem.eql(u8, t, "%0") or std.mem.eql(u8, t, "%1")) {
            try spec.pushArg(url_arg);
        } else {
            try spec.pushArg(t);
        }
        i += 1;
    }
    return spec;
}

/// Open a URL on Windows (default browser only; honors `dry_run`).
pub fn openBrowserWindows(
    alloc: std.mem.Allocator,
    browser: Browser,
    target: *const TargetType,
    options: BrowserOptions,
): WebbrowserError {
    if (browser != Browser.Default) {
        return WebbrowserError.notFound("Only the default browser is supported on this platform right now");
    }
    if (options.dry_run) {
        return WebbrowserError.ok();
    }
    const url_arg = uncAwareUrlArg(alloc, target) catch return WebbrowserError.other("oom");
    defer { unsafe { alloc.free(url_arg); } }
    let spec = CommandSpec.init(alloc, "cmd") catch return WebbrowserError.other("oom");
    defer spec.deinit();
    spec.pushArg("/C") catch return WebbrowserError.other("oom");
    spec.pushArg("start") catch return WebbrowserError.other("oom");
    spec.pushArg("") catch return WebbrowserError.other("oom");
    spec.pushArg(url_arg) catch return WebbrowserError.other("oom");
    return runCommand(alloc, &spec, true, options);
}
