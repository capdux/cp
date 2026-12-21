// Command builder and execution engine for CLI integration testing.
// Mirrors crates.io/assert_cmd/src/cmd.rs.

const std = @import("std");
import { readFileSync, exists } from "cap:fs";
import { ExitStatus, Output, OutputError, OutputCauseKind, OutputResult, checkOutputOk } from "./output.cp";
import { Palette } from "./color.cp";

fn getIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

/// Environment variable mutation recorded on a Command.
pub enum EnvActionKind: u8 {
    set_var,
    remove_var,
    clear_all,
}

pub struct EnvEntry {
    kind: EnvActionKind,
    key: []u8,
    val: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) {
            unsafe { alloc.free(_.key); }
            _.key = &.{};
        }
        if (_.val.len > 0) {
            unsafe { alloc.free(_.val); }
            _.val = &.{};
        }
    }
}

/// Optional stdin source attached to a Command.
pub enum StdinKind: u8 {
    none,
    bytes,
    file_path,
}

/// Function pointer type for custom/mock command execution in unit tests.
pub type MockRunnerFn = *const fn (alloc: std.mem.Allocator, cmd: *const Command) anyerror!Output;

/// Builder for running external CLI commands with stdin, env, cwd, timeout, and assertions.
pub struct Command {
    program: []u8,
    args_list: std.ArrayListUnmanaged([]u8),
    env_entries: std.ArrayListUnmanaged(EnvEntry),
    env_cleared: bool,
    current_dir_path: ([]u8)?,
    stdin_kind: StdinKind,
    stdin_buf: ([]u8)?,
    stdin_file: ([]u8)?,
    timeout_ms: u64?,
    palette: Palette,
    mock_runner: MockRunnerFn?,

    /// Create a new Command for the given executable path or name.
    pub static fn init(alloc: std.mem.Allocator, program: []const u8): !Command {
        const prog_copy = try unsafe { alloc.dupe(u8, program) };
        return Command {
            program: prog_copy,
            args_list: std.ArrayListUnmanaged([]u8).empty,
            env_entries: std.ArrayListUnmanaged(EnvEntry).empty,
            env_cleared: false,
            current_dir_path: null,
            stdin_kind: StdinKind.none,
            stdin_buf: null,
            stdin_file: null,
            timeout_ms: null,
            palette: Palette.autoDetect(),
            mock_runner: null,
        };
    }

    /// Release all heap-allocated memory owned by this Command.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.program.len > 0) {
            unsafe { alloc.free(_.program); }
            _.program = &.{};
        }
        for (a of _.args_list.items) {
            unsafe { alloc.free(a); }
        }
        _.args_list.deinit(alloc);

        for (*e of _.env_entries.items) {
            e.deinit(alloc);
        }
        _.env_entries.deinit(alloc);

        if (d := _.current_dir_path) {
            unsafe { alloc.free(d); }
            _.current_dir_path = null;
        }
        if (b := _.stdin_buf) {
            unsafe { alloc.free(b); }
            _.stdin_buf = null;
        }
        if (f := _.stdin_file) {
            unsafe { alloc.free(f); }
            _.stdin_file = null;
        }
    }

    /// Add a single command-line argument.
    pub fn arg(*_, alloc: std.mem.Allocator, value: []const u8): !*Command {
        const copy = try unsafe { alloc.dupe(u8, value) };
        errdefer { unsafe { alloc.free(copy); } }
        try _.args_list.append(alloc, copy);
        return _;
    }

    /// Add multiple command-line arguments.
    pub fn args(*_, alloc: std.mem.Allocator, values: []const []const u8): !*Command {
        let i: usize = 0;
        while (i < values.len) {
            * = try _.arg(alloc, values[i]);
            i += 1;
        }
        return _;
    }

    /// Set an environment variable for the child process.
    pub fn env(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !*Command {
        const k_copy = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(k_copy); } }
        const v_copy = try unsafe { alloc.dupe(u8, val) };
        errdefer { unsafe { alloc.free(v_copy); } }
        try _.env_entries.append(alloc, EnvEntry {
            kind: EnvActionKind.set_var,
            key: k_copy,
            val: v_copy,
        });
        return _;
    }

    /// Set multiple environment variables from parallel key/value slices.
    pub fn envs(*_, alloc: std.mem.Allocator, keys: []const []const u8, vals: []const []const u8): !*Command {
        const count = if (keys.len < vals.len) keys.len else vals.len;
        let i: usize = 0;
        while (i < count) {
            * = try _.env(alloc, keys[i], vals[i]);
            i += 1;
        }
        return _;
    }

    /// Remove an environment variable for the child process.
    pub fn envRemove(*_, alloc: std.mem.Allocator, key: []const u8): !*Command {
        const k_copy = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(k_copy); } }
        try _.env_entries.append(alloc, EnvEntry {
            kind: EnvActionKind.remove_var,
            key: k_copy,
            val: &.{},
        });
        return _;
    }

    /// Clear the entire environment for the child process.
    pub fn envClear(*_, alloc: std.mem.Allocator): !*Command {
        _.env_cleared = true;
        for (*e of _.env_entries.items) {
            e.deinit(alloc);
        }
        _.env_entries.clearRetainingCapacity();
        try _.env_entries.append(alloc, EnvEntry {
            kind: EnvActionKind.clear_all,
            key: &.{},
            val: &.{},
        });
        return _;
    }

    /// Set the working directory for the child process.
    pub fn currentDir(*_, alloc: std.mem.Allocator, dir: []const u8): !*Command {
        if (prev := _.current_dir_path) {
            unsafe { alloc.free(prev); }
        }
        _.current_dir_path = try unsafe { alloc.dupe(u8, dir) };
        return _;
    }

    /// Write raw bytes to the child process's stdin.
    pub fn writeStdin(*_, alloc: std.mem.Allocator, data: []const u8): !*Command {
        if (prev := _.stdin_buf) {
            unsafe { alloc.free(prev); }
            _.stdin_buf = null;
        }
        if (prev_f := _.stdin_file) {
            unsafe { alloc.free(prev_f); }
            _.stdin_file = null;
        }
        _.stdin_buf = try unsafe { alloc.dupe(u8, data) };
        _.stdin_kind = StdinKind.bytes;
        return _;
    }

    /// Pipe the contents of a file into the child process's stdin.
    pub fn pipeStdin(*_, alloc: std.mem.Allocator, file_path: []const u8): !*Command {
        if (prev := _.stdin_buf) {
            unsafe { alloc.free(prev); }
            _.stdin_buf = null;
        }
        if (prev_f := _.stdin_file) {
            unsafe { alloc.free(prev_f); }
            _.stdin_file = null;
        }
        if (!exists(file_path)) {
            return error.FileNotFound;
        }
        _.stdin_file = try unsafe { alloc.dupe(u8, file_path) };
        const contents = readFileSync(file_path);
        _.stdin_buf = try unsafe { alloc.dupe(u8, contents) };
        _.stdin_kind = StdinKind.file_path;
        return _;
    }

    /// Set a timeout in milliseconds for command execution.
    pub fn timeout(*_, duration_ms: u64): *Command {
        _.timeout_ms = duration_ms;
        return _;
    }

    /// Configure ANSI color palette for error formatting.
    pub fn setPalette(*_, palette: Palette): *Command {
        _.palette = palette;
        return _;
    }

    /// Attach a custom mock runner callback for deterministic in-process testing.
    pub fn setMockRunner(*_, runner: MockRunnerFn): *Command {
        _.mock_runner = runner;
        return _;
    }

    /// Clear any attached mock runner.
    pub fn clearMockRunner(*_): *Command {
        _.mock_runner = null;
        return _;
    }

    /// Get the configured program path/name.
    pub fn getProgram(): []const u8 {
        return _.program;
    }

    /// Get the number of arguments added to this command.
    pub fn argCount(): usize {
        return _.args_list.items.len;
    }

    /// Get the i-th argument, or null if out of bounds.
    pub fn getArg(index: usize): ([]const u8)? {
        if (index >= _.args_list.items.len) {
            return null;
        }
        return _.args_list.items[index];
    }

    /// Get the configured working directory, if any.
    pub fn getCurrentDir(): ([]const u8)? {
        if (d := _.current_dir_path) {
            return d;
        }
        return null;
    }

    /// Get the configured stdin bytes, if any.
    pub fn getStdinBytes(): ([]const u8)? {
        if (b := _.stdin_buf) {
            return b;
        }
        return null;
    }

    /// Get the configured timeout in milliseconds, if any.
    pub fn getTimeoutMs(): u64? {
        return _.timeout_ms;
    }

    /// Check whether `envClear()` was called.
    pub fn isEnvCleared(): bool {
        return _.env_cleared;
    }

    /// Look up the effective value of an environment override set on this Command.
    /// Returns null if removed or never set.
    pub fn getEnvOverride(key: []const u8): ([]const u8)? {
        let i = _.env_entries.items.len;
        while (i > 0) {
            i -= 1;
            const entry = _.env_entries.items[i];
            if (entry.kind == EnvActionKind.clear_all) {
                return null;
            }
            if (std.mem.eql(u8, entry.key, key)) {
                if (entry.kind == EnvActionKind.set_var) {
                    return entry.val;
                }
                return null;
            }
        }
        return null;
    }

    /// Format a shell-like display string for diagnostics (e.g. `my-bin "arg 1" --flag`).
    pub fn formatCommandAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        try writeShellArg(alloc, &out, _.program);
        for (a of _.args_list.items) {
            try out.append(alloc, ' ');
            try writeShellArg(alloc, &out, a);
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Build the argv slice `[program, arg0, arg1, ...]`. Caller owns the returned outer slice.
    pub fn buildArgv(alloc: std.mem.Allocator): ![][]const u8 {
        let argv = try unsafe { alloc.alloc([]const u8, 1 + _.args_list.items.len) };
        argv[0] = _.program;
        let i: usize = 0;
        while (i < _.args_list.items.len) {
            argv[i + 1] = _.args_list.items[i];
            i += 1;
        }
        return argv;
    }

    /// Execute the command and capture its Output (status, stdout, stderr).
    /// Uses mock_runner if attached, otherwise spawns a real OS process.
    pub fn output(alloc: std.mem.Allocator): !Output {
        if (runner := _.mock_runner) {
            return try runner(alloc, _);
        }

        const argv = try _.buildArgv(alloc);
        defer { unsafe { alloc.free(argv); } }

        // If stdin bytes or env/cwd overrides are configured, wrap via /bin/sh when needed,
        // otherwise invoke std.process.run directly.
        if (_.stdin_buf != null or _.env_entries.items.len > 0 or _.current_dir_path != null) {
            return try _.runWithShellWrapper(alloc);
        }

        let threaded = std.Io.Threaded.init(alloc, .{});
        defer threaded.deinit();
        const io = threaded.io();
        const res = try std.process.run(alloc, io, .{
            .argv = argv,
        });
        const st = termToExitStatus(res.term);
        return Output.fromOwnedBuffers(st, res.stdout, res.stderr);
    }

    /// Execute with working directory / env overrides / stdin via POSIX shell wrapper.
    fn runWithShellWrapper(alloc: std.mem.Allocator): !Output {
        let script = std.ArrayListUnmanaged(u8).empty;
        defer script.deinit(alloc);

        if (dir := _.current_dir_path) {
            try script.appendSlice(alloc, "cd ");
            try writePosixSingleQuoted(alloc, &script, dir);
            try script.appendSlice(alloc, " && ");
        }

        if (_.env_cleared) {
            try script.appendSlice(alloc, "env -i ");
        }

        for (entry of _.env_entries.items) {
            switch (entry.kind) {
                EnvActionKind.set_var => {
                    try script.appendSlice(alloc, entry.key);
                    try script.append(alloc, '=');
                    try writePosixSingleQuoted(alloc, &script, entry.val);
                    try script.append(alloc, ' ');
                },
                EnvActionKind.remove_var => {
                    if (!_.env_cleared) {
                        try script.appendSlice(alloc, "env -u ");
                        try writePosixSingleQuoted(alloc, &script, entry.key);
                        try script.append(alloc, ' ');
                    }
                },
                EnvActionKind.clear_all => {},
            }
        }

        if (stdin_data := _.stdin_buf) {
            try script.appendSlice(alloc, "printf '%s' ");
            try writePosixSingleQuoted(alloc, &script, stdin_data);
            try script.appendSlice(alloc, " | ");
        }

        try writePosixSingleQuoted(alloc, &script, _.program);
        for (a of _.args_list.items) {
            try script.append(alloc, ' ');
            try writePosixSingleQuoted(alloc, &script, a);
        }

        const sh_argv: [3][]const u8 = [ "/bin/sh", "-c", script.items ];
        let threaded = std.Io.Threaded.init(alloc, .{});
        defer threaded.deinit();
        const io = threaded.io();
        const res = try std.process.run(alloc, io, .{
            .argv = &sh_argv,
        });
        const st = termToExitStatus(res.term);
        return Output.fromOwnedBuffers(st, res.stdout, res.stderr);
    }

    /// Execute the command and return OutputResult (Ok if exit code 0, Err(OutputError) otherwise).
    pub fn ok(alloc: std.mem.Allocator): !OutputResult {
        const cmd_repr = try _.formatCommandAlloc(alloc);
        defer { unsafe { alloc.free(cmd_repr); } }

        const out = _.output(alloc) catch |e| {
            const msg = @errorName(e);
            let oe = try OutputError.withCause(alloc, cmd_repr, OutputCauseKind.spawn_failed, msg);
            oe.setPalette(_.palette);
            if (stdin_b := _.stdin_buf) {
                try oe.setStdin(alloc, stdin_b);
            }
            return OutputResult.err(oe);
        };

        if (out.status.success()) {
            return OutputResult.ok(out);
        }

        let oe = try OutputError.withOutput(alloc, cmd_repr, out);
        oe.setPalette(_.palette);
        if (stdin_b := _.stdin_buf) {
            try oe.setStdin(alloc, stdin_b);
        }
        return OutputResult.err(oe);
    }

    /// Execute the command and return its Output, returning error.CommandFailed on non-zero exit.
    pub fn unwrap(alloc: std.mem.Allocator): !Output {
        let res = try _.ok(alloc);
        if (res.isOk()) {
            const out = res.ok_output.?;
            res.ok_output = null;
            res.deinit(alloc);
            return out;
        }
        res.deinit(alloc);
        return error.CommandFailed;
    }

    /// Execute the command expecting failure, returning its OutputError or error.UnexpectedSuccess.
    pub fn unwrapErr(alloc: std.mem.Allocator): !OutputError {
        let res = try _.ok(alloc);
        if (res.isErr()) {
            const e = res.err_output.?;
            res.err_output = null;
            res.deinit(alloc);
            return e;
        }
        res.deinit(alloc);
        return error.UnexpectedSuccess;
    }

    /// Execute the command and return just its ExitStatus.
    pub fn status(alloc: std.mem.Allocator): !ExitStatus {
        let out = try _.output(alloc);
        const st = out.status;
        out.deinit(alloc);
        return st;
    }
}

/// Convert Zig std.process.Child.Term into assert-cmd ExitStatus.
fn termToExitStatus(term: std.process.Child.Term): ExitStatus {
    switch (term) {
        .exited => |code| return ExitStatus.fromCode(@as(i32, code)),
        .signal => |sig| return ExitStatus.fromSignal(@as(i32, @intCast(@intFromEnum(sig)))),
        .stopped => |sig| return ExitStatus.fromStopped(@as(i32, @intCast(@intFromEnum(sig)))),
        .unknown => |_| return ExitStatus.unknownStatus(),
    }
}

/// Quote an argument for readable diagnostic display if it contains whitespace or quotes.
fn writeShellArg(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), arg: []const u8): !void {
    let needs_quote = arg.len == 0;
    for (b of arg) {
        if (b == ' ' or b == '\t' or b == '\n' or b == '"' or b == '\'') {
            needs_quote = true;
            break;
        }
    }
    if (!needs_quote) {
        try out.appendSlice(alloc, arg);
        return;
    }
    try out.append(alloc, '"');
    for (b of arg) {
        if (b == '"' or b == '\\') {
            try out.append(alloc, '\\');
        }
        try out.append(alloc, b);
    }
    try out.append(alloc, '"');
}

/// Write a POSIX single-quoted literal safe for `/bin/sh -c`.
fn writePosixSingleQuoted(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(alloc, '\'');
    for (b of s) {
        if (b == '\'') {
            try out.appendSlice(alloc, "'\\''");
        } else {
            try out.append(alloc, b);
        }
    }
    try out.append(alloc, '\'');
}
