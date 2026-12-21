const std = @import("std");

import { OwnedBytes } from "cap:col";

pub err FormatlyError {
    UnknownFormatter,
    DuplicateFormatterInOrder,
    DirectoryReadFailed,
    RootReachedWithoutStopDirectory,
    NoPatternsProvided,
    NoFilePathProvided,
    NoFormatterDetected,
    CommandFailed,
    InvalidCliArgument,
    OutOfMemory,
}

pub enum FormatterId: u8 {
    Biome,
    Deno,
    Dprint,
    Oxfmt,
    Prettier,
}

pub enum RunnerKind: u8 {
    DryRun,
    ChildProcess,
    Virtual,
}

pub enum PackageAgent: u8 {
    Npm,
    Pnpm,
    Yarn,
    Bun,
}

pub struct CommandSpec {
    pub command: []const u8 = "",
    pub args: std.ArrayList([]const u8) = .empty,
    pub owns_command: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_command && _.command.len > 0) unsafe { allocator.free(_.command); }
        for (a of _.args.items) {
            if (a.len > 0) unsafe { allocator.free(a); }
        }
        _.args.deinit(allocator);
    }

    pub fn formatCommandLine(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(_.command);
        for (a of _.args.items) {
            try out.appendByte(' ');
            try out.appendSlice(a);
        }
        return out.toOwnedSlice();
    }
}

pub struct ProcessOutput {
    pub code: i32 = 0,
    pub signal: ([]const u8)? = null,
    pub stdout: []const u8 = "",
    pub stderr: []const u8 = "",
    pub owns_stdout: bool = false,
    pub owns_stderr: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_stdout && _.stdout.len > 0) unsafe { allocator.free(_.stdout); }
        if (_.owns_stderr && _.stderr.len > 0) unsafe { allocator.free(_.stderr); }
    }
}

pub type CommandExecutorFn = *const fn (
    allocator: std.mem.Allocator,
    spec: CommandSpec,
    cwd: []const u8,
    stdin_text: []const u8,
): FormatlyError!ProcessOutput;

pub struct ScriptEntry {
    pub name: []const u8 = "",
    pub command: []const u8 = "",
}

pub struct DirectorySnapshot {
    pub path: []const u8 = "",
    pub entries: []const []const u8 = [],
}

pub struct ProjectSnapshot {
    pub directories: []const DirectorySnapshot = [],
    pub scripts: []const ScriptEntry = [],
    pub top_level_keys: []const []const u8 = [],
    pub local_bins: []const []const u8 = [],
    pub agent: PackageAgent = PackageAgent.Npm,
}

pub struct ResolveOptions {
    pub order: []const []const u8 = [],
    pub stop_directory: ([]const u8)? = null,
    pub snapshot: ProjectSnapshot? = null,
}

pub struct FormatlyOptions {
    pub cwd: []const u8 = ".",
    pub dry_run: bool = false,
    pub check: bool = false,
    pub formatter: ([]const u8)? = null,
    pub order: []const []const u8 = [],
    pub stop_directory: ([]const u8)? = null,
    pub file_path: []const u8 = "",
    pub snapshot: ProjectSnapshot? = null,
    pub executor: CommandExecutorFn? = null,
}

pub struct FormatRunResult {
    pub ran: bool = false,
    pub formatter_name: []const u8 = "",
    pub runner: RunnerKind = RunnerKind.DryRun,
    pub exit_code: i32 = 0,
    pub signal: ([]const u8)? = null,
    pub command_line: []const u8 = "",
    pub owns_command_line: bool = false,
    pub message: []const u8 = "",
    pub owns_message: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_command_line && _.command_line.len > 0) unsafe { allocator.free(_.command_line); }
        if (_.owns_message && _.message.len > 0) unsafe { allocator.free(_.message); }
    }
}

pub struct FormatTextResult {
    pub ran: bool = false,
    pub formatter_name: []const u8 = "",
    pub formatted: []const u8 = "",
    pub owns_formatted: bool = false,
    pub message: []const u8 = "",
    pub owns_message: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_formatted && _.formatted.len > 0) unsafe { allocator.free(_.formatted); }
        if (_.owns_message && _.message.len > 0) unsafe { allocator.free(_.message); }
    }
}

pub struct FormatFilesResult {
    pub ran: bool = false,
    pub formatter_name: []const u8 = "",
    pub changed: std.ArrayList([]const u8) = .empty,
    pub error_message: []const u8 = "",
    pub owns_error_message: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.changed.items) {
            if (p.len > 0) unsafe { allocator.free(p); }
        }
        _.changed.deinit(allocator);
        if (_.owns_error_message && _.error_message.len > 0) unsafe { allocator.free(_.error_message); }
    }
}

pub struct CliResult {
    pub exit_code: i32 = 0,
    pub stdout: []const u8 = "",
    pub stderr: []const u8 = "",
    pub owns_stdout: bool = false,
    pub owns_stderr: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_stdout && _.stdout.len > 0) unsafe { allocator.free(_.stdout); }
        if (_.owns_stderr && _.stderr.len > 0) unsafe { allocator.free(_.stderr); }
    }
}
