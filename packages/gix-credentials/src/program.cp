// Credential helper program representation, command-line construction, and helper main dispatch.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Context, ContextOptions } from "./protocol.cp";

/// The kind of credential helper program to invoke.
pub union(enum) ProgramKind {
    /// Built-in `git credential` command.
    builtin: void,
    /// Custom helper referenced by short name (e.g. `cache --timeout=300` -> `git credential-cache`).
    external_name: []u8,
    /// Custom helper referenced by an absolute executable path with optional arguments.
    external_path: []u8,
    /// Shell script snippet prefixed with `!` in git config.
    external_shell_script: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .builtin => {},
            .external_name => |s| unsafe { allocator.free(s) },
            .external_path => |s| unsafe { allocator.free(s) },
            .external_shell_script => |s| unsafe { allocator.free(s) },
        }
    }

    pub fn clone(allocator: std.mem.Allocator): ProgramKind! {
        return switch (_) {
            .builtin => ProgramKind { .builtin = {} },
            .external_name => |s| ProgramKind { .external_name = try unsafe { allocator.dupe(u8, s) } },
            .external_path => |s| ProgramKind { .external_path = try unsafe { allocator.dupe(u8, s) } },
            .external_shell_script => |s| ProgramKind { .external_shell_script = try unsafe { allocator.dupe(u8, s) } },
        };
    }

    pub fn isExternal(): bool {
        return switch (_) {
            .builtin => false,
            .external_name, .external_path, .external_shell_script => true,
        };
    }
}

/// Shell-safe POSIX single-quoting helper (equivalent to `gix_quote::single`).
pub fn quoteSingle(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    try out.appendByte('\'');
    for (i of 0..input.len) {
        if (input[i] == '\'') {
            try out.appendSlice("'\\''");
        } else {
            try out.appendByte(input[i]);
        }
    }
    try out.appendByte('\'');
    return out.toOwnedSlice();
}

/// Returns true if `path` is an absolute path on POSIX or Windows.
pub fn isAbsolutePath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (path.len >= 3 and std.ascii.isAlphabetic(path[0]) and path[1] == ':' and (path[2] == '\\' or path[2] == '/')) {
        return true;
    }
    return false;
}

/// A configured credential helper program ready to be converted into an OS command.
pub struct Program {
    pub kind: ProgramKind,
    pub stderr: bool,

    pub static fn fromKind(kind: ProgramKind): Program {
        return Program {
            kind: kind,
            stderr: true,
        };
    }

    /// Parse a git `credential.helper` value:
    /// - `!<script>` -> `external_shell_script`
    /// - `/abs/path [args]` -> `external_path`
    /// - `name [args]` -> `external_name`
    pub static fn fromCustomDefinition(allocator: std.mem.Allocator, input: []const u8): Program! {
        if (input.len > 0 and input[0] == '!') {
            return Program.fromKind(ProgramKind {
                .external_shell_script = try unsafe { allocator.dupe(u8, input[1..]) },
            });
        }
        const first_space = std.mem.indexOfScalar(u8, input, ' ');
        const exe_part = if (pos := first_space) input[0..pos] else input;
        if (isAbsolutePath(exe_part)) {
            return Program.fromKind(ProgramKind {
                .external_path = try unsafe { allocator.dupe(u8, input) },
            });
        }
        return Program.fromKind(ProgramKind {
            .external_name = try unsafe { allocator.dupe(u8, input) },
        });
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.kind.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): Program! {
        return Program {
            kind: try _.kind.clone(allocator),
            stderr: _.stderr,
        };
    }

    pub fn suppressStderr(*_) {
        _.stderr = false;
    }

    /// Formats the shell/command line invocation string for the given action argument
    /// (`fill`/`approve`/`reject` for builtin, `get`/`store`/`erase` for external).
    pub fn formatCommandLine(allocator: std.mem.Allocator, git_program: []const u8, action_arg: []const u8): ([]u8)! {
        return switch (_.kind) {
            .builtin => std.fmt.allocPrint(allocator, "{s} credential {s}", .{ git_program, action_arg }),
            .external_name => |name_and_args| {
                const quoted_git = try quoteSingle(allocator, git_program);
                defer { unsafe { allocator.free(quoted_git); } }
                return std.fmt.allocPrint(allocator, "{s} credential-{s} {s}", .{ quoted_git, name_and_args, action_arg });
            },
            .external_path => |path_and_args| std.fmt.allocPrint(allocator, "{s} {s}", .{ path_and_args, action_arg }),
            .external_shell_script => |script| std.fmt.allocPrint(allocator, "sh -c '{s}' -- {s}", .{ script, action_arg }),
        };
    }

    /// Builds an argv list suitable for process execution.
    pub fn buildArgv(allocator: std.mem.Allocator, git_program: []const u8, action_arg: []const u8): ([][]u8)! {
        let argv = std.ArrayList([]u8).empty;
        errdefer {
            for (i of 0..argv.items.len) unsafe { allocator.free(argv.items[i]); }
            argv.deinit(allocator);
        }
        switch (_.kind) {
            .builtin => {
                try argv.append(allocator, try unsafe { allocator.dupe(u8, git_program) });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "credential") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, action_arg) });
            },
            .external_name => |name_and_args| {
                const quoted_git = try quoteSingle(allocator, git_program);
                defer { unsafe { allocator.free(quoted_git); } }
                const full = try std.fmt.allocPrint(allocator, "{s} credential-{s} {s}", .{ quoted_git, name_and_args, action_arg });
                errdefer { unsafe { allocator.free(full); } }
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "sh") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "-c") });
                try argv.append(allocator, full);
            },
            .external_path => |path_and_args| {
                const full = try std.fmt.allocPrint(allocator, "{s} {s}", .{ path_and_args, action_arg });
                errdefer { unsafe { allocator.free(full); } }
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "sh") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "-c") });
                try argv.append(allocator, full);
            },
            .external_shell_script => |script| {
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "sh") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "-c") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, script) });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "--") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, action_arg) });
            },
        }
        return argv.toOwnedSlice(allocator);
    }
}

/// Action dispatched by a custom credential helper's `main` entry point.
pub enum MainAction {
    get,
    store,
    erase,
    unknown,

    pub static fn parse(arg: []const u8): MainAction {
        if (std.mem.eql(u8, arg, "get")) return .get;
        if (std.mem.eql(u8, arg, "store")) return .store;
        if (std.mem.eql(u8, arg, "erase")) return .erase;
        return .unknown;
    }
}

/// Result of running a custom credential helper main dispatch over wire bytes.
pub struct MainResult {
    pub action: MainAction,
    pub output: ([]u8)?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (buf := _.output) {
            unsafe { allocator.free(buf); }
            _.output = null;
        }
    }
}

/// Helper-side `main` protocol driver: parses `arg` (`get`/`store`/`erase`), decodes `stdin_bytes`
/// into a `Context`, invokes the user callback, and serializes any returned `Context` for `get`.
pub fn runHelperMain(
    allocator: std.mem.Allocator,
    arg: []const u8,
    stdin_bytes: []const u8,
    options: ContextOptions,
    handler: *const fn (std.mem.Allocator, MainAction, *Context) anyerror!bool,
): MainResult! {
    const action = MainAction.parse(arg);
    if (action == .unknown) {
        return MainResult { action: .unknown, output: null };
    }
    let ctx = try Context.fromBytes(allocator, stdin_bytes, options);
    defer ctx.deinit(allocator);

    const should_emit = try handler(allocator, action, &ctx);
    if (action == .get and should_emit) {
        const bytes = try ctx.toBytes(allocator);
        return MainResult { action: action, output: bytes };
    }
    return MainResult { action: action, output: null };
}
