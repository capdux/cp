// portable_pty::cmdbuilder — Cross-platform CommandBuilder, env management & Win32/POSIX argv quoting (src/cmdbuilder.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { PtyError } from "./types.cp";

/// Environment variable delta recorded on a `CommandBuilder`.
pub struct EnvEntry {
    pub key: []u8,
    pub value: ([]u8)?, // null means explicitly removed (`env_remove`)

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        if (v := _.value) unsafe { allocator.free(v); }
    }
}

/// Cross-platform child command builder (`portable_pty::CommandBuilder`).
pub struct CommandBuilder {
    pub args: std.ArrayList([]u8),
    pub envs: std.ArrayList(EnvEntry),
    pub clear_env: bool = false,
    pub cwd_path: ([]u8)? = null,
    pub umask_val: u32? = null,
    pub is_default_prog: bool = false,
    pub controlling_tty: bool = true,

    /// Create a `CommandBuilder` for the specified executable program.
    pub static fn new(allocator: std.mem.Allocator, program: []const u8): !CommandBuilder {
        let cmd = CommandBuilder{
            .args = .empty,
            .envs = .empty,
            .clear_env = false,
            .cwd_path = null,
            .umask_val = null,
            .is_default_prog = false,
            .controlling_tty = true,
        };
        errdefer cmd.deinit(allocator);
        try cmd.arg(allocator, program);
        return cmd;
    }

    /// Create a `CommandBuilder` targeting the host user's default login shell (`CommandBuilder::new_default_prog`).
    pub static fn newDefaultProg(): CommandBuilder {
        return .{
            .args = .empty,
            .envs = .empty,
            .clear_env = false,
            .cwd_path = null,
            .umask_val = null,
            .is_default_prog = true,
            .controlling_tty = true,
        };
    }

    /// Construct a `CommandBuilder` from a full `argv` slice.
    pub static fn fromArgv(allocator: std.mem.Allocator, argv: []const []const u8): !CommandBuilder {
        if (argv.len == 0) return PtyError.InvalidCommand;
        let cmd = try CommandBuilder.new(allocator, argv[0]);
        errdefer cmd.deinit(allocator);
        if (argv.len > 1) {
            try cmd.addArgs(allocator, argv[1..]);
        }
        return cmd;
    }

    /// Append a single command-line argument.
    pub fn arg(*_, allocator: std.mem.Allocator, a: []const u8): !void {
        try _.args.append(allocator, try unsafe { allocator.dupe(u8, a) });
    }

    /// Append multiple command-line arguments.
    pub fn addArgs(*_, allocator: std.mem.Allocator, more: []const []const u8): !void {
        for (a of more) {
            try _.arg(allocator, a);
        }
    }

    /// Set an environment variable for the spawned child process.
    pub fn env(*_, allocator: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        let i: usize = 0;
        while (i < _.envs.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.envs.items[i].key, key)) {
                if (old := _.envs.items[i].value) unsafe { allocator.free(old); }
                _.envs.items[i].value = try unsafe { allocator.dupe(u8, val) };
                return;
            }
        }
        const k = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(k); } }
        const v = try unsafe { allocator.dupe(u8, val) };
        try _.envs.append(allocator, .{ .key = k, .value = v });
    }

    /// Remove an environment variable from the child process environment.
    pub fn envRemove(*_, allocator: std.mem.Allocator, key: []const u8): !void {
        let i: usize = 0;
        while (i < _.envs.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.envs.items[i].key, key)) {
                if (old := _.envs.items[i].value) unsafe { allocator.free(old); }
                _.envs.items[i].value = null;
                return;
            }
        }
        try _.envs.append(allocator, .{
            .key = try unsafe { allocator.dupe(u8, key) },
            .value = null,
        });
    }

    /// Clear all inherited environment variables (`env_clear`).
    pub fn envClear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.envs.items.len) : (i += 1) _.envs.items[i].deinit(allocator);
        _.envs.clearRetainingCapacity();
        _.clear_env = true;
    }

    /// Query the configured value of an environment variable (returns `null` if unset or removed).
    pub fn getEnv(key: []const u8): ([]const u8)? {
        for (e of _.envs.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    /// Check if an environment variable was explicitly removed via `envRemove`.
    pub fn isEnvRemoved(key: []const u8): bool {
        for (e of _.envs.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value == null;
        }
        return false;
    }

    /// Set the working directory for the child process (`cwd`).
    pub fn cwd(*_, allocator: std.mem.Allocator, dir: []const u8): !void {
        if (old := _.cwd_path) unsafe { allocator.free(old); }
        _.cwd_path = try unsafe { allocator.dupe(u8, dir) };
    }

    pub fn getCwd(): ([]const u8)? {
        return _.cwd_path;
    }

    /// Set the POSIX file creation mask (`umask`).
    pub fn umask(*_, mask: u32) {
        _.umask_val = mask;
    }

    /// Configure whether the PTY should be attached as the child's controlling terminal (`TIOCSCTTY`).
    pub fn setControllingTty(*_, enabled: bool) {
        _.controlling_tty = enabled;
    }

    pub fn getArgv(): []const []u8 {
        return _.args.items;
    }

    pub fn programName(): ([]const u8)? {
        if (_.args.items.len == 0) return null;
        return _.args.items[0];
    }

    pub fn argCount(): usize {
        return _.args.items.len;
    }

    /// Build a Windows `CreateProcessW` command line string obeying Win32 `CommandLineToArgvW` quoting rules.
    pub fn buildWindowsCommandLine(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);

        let i: usize = 0;
        while (i < _.args.items.len) : (i += 1) {
            if (i > 0) try out.append(allocator, ' ');
            try appendWindowsQuotedArg(allocator, &out, _.args.items[i]);
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Build a POSIX shell-quoted command preview string.
    pub fn buildPosixShellLine(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);

        let i: usize = 0;
        while (i < _.args.items.len) : (i += 1) {
            if (i > 0) try out.append(allocator, ' ');
            try appendPosixQuotedArg(allocator, &out, _.args.items[i]);
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Build a NUL-separated `KEY=VALUE\0...\0\0` environment block for Windows `CreateProcessW`.
    pub fn buildEnvBlock(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        for (e of _.envs.items) {
            if (v := e.value) {
                try out.appendSlice(e.key);
                try out.appendByte('=');
                try out.appendSlice(v);
                try out.appendByte(0);
            }
        }
        try out.appendByte(0);
        return try out.toOwnedSlice();
    }

    pub fn clone(allocator: std.mem.Allocator): !CommandBuilder {
        let copy = CommandBuilder{
            .args = .empty,
            .envs = .empty,
            .clear_env = _.clear_env,
            .cwd_path = if (c := _.cwd_path) try unsafe { allocator.dupe(u8, c) } else null,
            .umask_val = _.umask_val,
            .is_default_prog = _.is_default_prog,
            .controlling_tty = _.controlling_tty,
        };
        errdefer copy.deinit(allocator);
        for (a of _.args.items) {
            try copy.arg(allocator, a);
        }
        for (e of _.envs.items) {
            if (v := e.value) {
                try copy.env(allocator, e.key, v);
            } else {
                try copy.envRemove(allocator, e.key);
            }
        }
        return copy;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (a of _.args.items) unsafe { allocator.free(a); }
        _.args.deinit(allocator);
        let i: usize = 0;
        while (i < _.envs.items.len) : (i += 1) _.envs.items[i].deinit(allocator);
        _.envs.deinit(allocator);
        if (c := _.cwd_path) unsafe { allocator.free(c); }
    }
}

/// Quote a single argument according to Windows `CommandLineToArgvW` backslash/quote rules.
pub fn appendWindowsQuotedArg(allocator: std.mem.Allocator, out: *std.ArrayList(u8), arg: []const u8): !void {
    const needs_quotes = arg.len == 0 or std.mem.indexOfAny(u8, arg, " \t\n\x0b\"") != null;
    if (!needs_quotes) {
        try out.appendSlice(allocator, arg);
        return;
    }
    try out.append(allocator, '"');
    let backslashes: usize = 0;
    for (c of arg) {
        if (c == '\\') {
            backslashes += 1;
        } else if (c == '"') {
            let b: usize = 0;
            while (b < backslashes * 2 + 1) : (b += 1) try out.append(allocator, '\\');
            try out.append(allocator, '"');
            backslashes = 0;
        } else {
            let b: usize = 0;
            while (b < backslashes) : (b += 1) try out.append(allocator, '\\');
            try out.append(allocator, c);
            backslashes = 0;
        }
    }
    let b: usize = 0;
    while (b < backslashes * 2) : (b += 1) try out.append(allocator, '\\');
    try out.append(allocator, '"');
}

/// Quote a single argument for POSIX shells using single-quote escaping.
pub fn appendPosixQuotedArg(allocator: std.mem.Allocator, out: *std.ArrayList(u8), arg: []const u8): !void {
    if (arg.len == 0) {
        try out.appendSlice(allocator, "''");
        return;
    }
    let safe = true;
    for (c of arg) {
        const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or
            c == '_' or c == '-' or c == '.' or c == '/' or c == ':' or c == '=' or c == '+' or c == '@';
        if (!ok) {
            safe = false;
            break;
        }
    }
    if (safe) {
        try out.appendSlice(allocator, arg);
        return;
    }
    try out.append(allocator, '\'');
    for (c of arg) {
        if (c == '\'') {
            try out.appendSlice(allocator, "'\\''");
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '\'');
}
