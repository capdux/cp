const std = @import("std");
import {
    FormatlyError,
    RunnerKind,
    FormatlyOptions,
    ResolveOptions,
    FormatRunResult,
    FormatTextResult,
    FormatFilesResult,
    CliResult,
    ProcessOutput,
} from "./types.cp";
import {
    buildRunArgs,
    buildCheckArgs,
    buildFormatTextArgs,
    parseCheckChangedFiles,
} from "./formatters.cp";
import { selectFormatter, resolvePackageCommand } from "./resolve.cp";

pub const FORMATLY_VERSION: []const u8 = "0.12.3";

pub fn createOutputError(allocator: std.mem.Allocator, command: []const u8, output: ProcessOutput): ![]u8 {
    const base = std.fs.path.basename(command);
    const trimmed_err = std.mem.trim(u8, output.stderr, " \t\r\n");
    if (sig := output.signal) {
        if (trimmed_err.len > 0) {
            return std.fmt.allocPrint(allocator, "{s} was terminated by signal {s}.\n{s}", .{ base, sig, trimmed_err });
        }
        return std.fmt.allocPrint(allocator, "{s} was terminated by signal {s}.", .{ base, sig });
    }
    if (trimmed_err.len > 0) {
        return std.fmt.allocPrint(allocator, "{s} exited with code {d}.\n{s}", .{ base, output.code, trimmed_err });
    }
    return std.fmt.allocPrint(allocator, "{s} exited with code {d}.", .{ base, output.code });
}

pub fn withOptionTerminator(
    allocator: std.mem.Allocator,
    positionals: []const []const u8,
    terminator_index: usize?,
): !std.ArrayList([]const u8) {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    if (idx := terminator_index) {
        const clamped = @min(idx, positionals.len);
        for (p of positionals[0..clamped]) try out.append(allocator, p);
        try out.append(allocator, "--");
        for (p of positionals[clamped..]) try out.append(allocator, p);
    } else {
        for (p of positionals) try out.append(allocator, p);
    }
    return out;
}

pub fn formatly(
    allocator: std.mem.Allocator,
    patterns: []const []const u8,
    options: FormatlyOptions,
): !FormatRunResult {
    if (patterns.len == 0) {
        return FormatRunResult{ ran: false, message: "No patterns were provided to format." };
    }
    const resolve_opts = ResolveOptions{
        order: options.order,
        stop_directory: options.stop_directory,
        snapshot: options.snapshot,
    };
    const found = try selectFormatter(allocator, options.cwd, options.formatter, resolve_opts);
    const fmt = found ?? return FormatRunResult{ ran: false, message: "Could not detect a formatter." };

    let base_args = try buildRunArgs(allocator, fmt.id, patterns);
    defer {
        for (a of base_args.items) allocator.free(a);
        base_args.deinit(allocator);
    }
    let spec = try resolvePackageCommand(allocator, fmt, base_args.items, options.snapshot);
    defer spec.deinit(allocator);
    const cmd_line = try spec.formatCommandLine(allocator);

    if (options.dry_run) {
        return FormatRunResult{
            ran: true,
            formatter_name: fmt.name,
            runner: RunnerKind.DryRun,
            exit_code: 0,
            command_line: cmd_line,
            owns_command_line: true,
        };
    }

    const exec_fn = options.executor ?? {
        return FormatRunResult{
            ran: true,
            formatter_name: fmt.name,
            runner: RunnerKind.Virtual,
            exit_code: 0,
            command_line: cmd_line,
            owns_command_line: true,
        };
    };

    let output = try exec_fn(allocator, spec, options.cwd, "");
    defer output.deinit(allocator);
    return FormatRunResult{
        ran: true,
        formatter_name: fmt.name,
        runner: RunnerKind.ChildProcess,
        exit_code: output.code,
        signal: output.signal,
        command_line: cmd_line,
        owns_command_line: true,
    };
}

pub fn format(
    allocator: std.mem.Allocator,
    text: []const u8,
    options: FormatlyOptions,
): !FormatTextResult {
    if (std.mem.trim(u8, options.file_path, " \t\r\n").len == 0) {
        return FormatTextResult{ ran: false, message: "No file path was provided to format." };
    }
    const resolve_opts = ResolveOptions{
        order: options.order,
        stop_directory: options.stop_directory,
        snapshot: options.snapshot,
    };
    const found = try selectFormatter(allocator, options.cwd, options.formatter, resolve_opts);
    const fmt = found ?? return FormatTextResult{ ran: false, message: "Could not detect a formatter." };

    let base_args = try buildFormatTextArgs(allocator, fmt.id, options.file_path);
    defer {
        for (a of base_args.items) allocator.free(a);
        base_args.deinit(allocator);
    }
    let spec = try resolvePackageCommand(allocator, fmt, base_args.items, options.snapshot);
    defer spec.deinit(allocator);

    const exec_fn = options.executor ?? {
        return FormatTextResult{
            ran: true,
            formatter_name: fmt.name,
            formatted: try allocator.dupe(u8, text),
            owns_formatted: true,
        };
    };

    let output = try exec_fn(allocator, spec, options.cwd, text);
    defer output.deinit(allocator);
    if (output.code != 0 || output.signal != null) {
        return FormatTextResult{
            ran: true,
            formatter_name: fmt.name,
            message: try createOutputError(allocator, spec.command, output),
            owns_message: true,
        };
    }
    return FormatTextResult{
        ran: true,
        formatter_name: fmt.name,
        formatted: try allocator.dupe(u8, output.stdout),
        owns_formatted: true,
    };
}

pub fn formatFiles(
    allocator: std.mem.Allocator,
    file_paths: []const []const u8,
    options: FormatlyOptions,
): !FormatFilesResult {
    if (file_paths.len == 0) {
        return FormatFilesResult{ ran: false, error_message: "No file paths were provided to format." };
    }
    const resolve_opts = ResolveOptions{
        order: options.order,
        stop_directory: options.stop_directory,
        snapshot: options.snapshot,
    };
    const found = try selectFormatter(allocator, options.cwd, options.formatter, resolve_opts);
    const fmt = found ?? return FormatFilesResult{ ran: false, error_message: "Could not detect a formatter." };

    let base_args = if (options.check)
        try buildCheckArgs(allocator, fmt.id, file_paths)
    else
        try buildRunArgs(allocator, fmt.id, file_paths);
    defer {
        for (a of base_args.items) allocator.free(a);
        base_args.deinit(allocator);
    }
    let spec = try resolvePackageCommand(allocator, fmt, base_args.items, options.snapshot);
    defer spec.deinit(allocator);

    const exec_fn = options.executor ?? return FormatFilesResult{ ran: true, formatter_name: fmt.name };
    let output = try exec_fn(allocator, spec, options.cwd, "");
    defer output.deinit(allocator);

    if (options.check) {
        if (output.code == 0 || output.code == fmt.differences_code) {
            const changed = try parseCheckChangedFiles(allocator, fmt.id, output);
            return FormatFilesResult{ ran: true, formatter_name: fmt.name, changed: changed };
        }
        return FormatFilesResult{
            ran: true,
            formatter_name: fmt.name,
            error_message: try createOutputError(allocator, spec.command, output),
            owns_error_message: true,
        };
    }

    if (output.code != 0 || output.signal != null) {
        return FormatFilesResult{
            ran: true,
            formatter_name: fmt.name,
            error_message: try createOutputError(allocator, spec.command, output),
            owns_error_message: true,
        };
    }
    return FormatFilesResult{ ran: true, formatter_name: fmt.name };
}

pub fn cli(allocator: std.mem.Allocator, args: []const []const u8, base_options: FormatlyOptions): !CliResult {
    let dry_run = base_options.dry_run;
    let positionals: std.ArrayList([]const u8) = .empty;
    defer positionals.deinit(allocator);
    let terminator_index: usize? = null;
    let after_terminator = false;

    for (arg of args) {
        if (!after_terminator && std.mem.eql(u8, arg, "--")) {
            after_terminator = true;
            terminator_index = positionals.items.len;
            continue;
        }
        if (!after_terminator) {
            if (std.mem.eql(u8, arg, "--help") || std.mem.eql(u8, arg, "-h")) {
                return CliResult{
                    exit_code: 0,
                    stdout: "Usage: formatly [--dry-run] <patterns...>\n",
                };
            }
            if (std.mem.eql(u8, arg, "--version") || std.mem.eql(u8, arg, "-v")) {
                return CliResult{
                    exit_code: 0,
                    stdout: try std.fmt.allocPrint(allocator, "{s}\n", .{FORMATLY_VERSION}),
                    owns_stdout: true,
                };
            }
            if (std.mem.eql(u8, arg, "--dry-run")) {
                dry_run = true;
                continue;
            }
            if (std.mem.startsWith(u8, arg, "-")) {
                return CliResult{
                    exit_code: 1,
                    stderr: try std.fmt.allocPrint(allocator, "Unknown option: {s}\n", .{arg}),
                    owns_stderr: true,
                };
            }
        }
        try positionals.append(allocator, arg);
    }

    let patterns = try withOptionTerminator(allocator, positionals.items, terminator_index);
    defer patterns.deinit(allocator);

    const opts = FormatlyOptions{
        cwd: base_options.cwd,
        dry_run: dry_run,
        check: base_options.check,
        formatter: base_options.formatter,
        order: base_options.order,
        stop_directory: base_options.stop_directory,
        file_path: base_options.file_path,
        snapshot: base_options.snapshot,
        executor: base_options.executor,
    };
    let res = try formatly(allocator, patterns.items, opts);
    defer res.deinit(allocator);

    if (!res.ran) {
        return CliResult{
            exit_code: 1,
            stderr: try allocator.dupe(u8, res.message),
            owns_stderr: true,
        };
    }
    if (res.runner == RunnerKind.DryRun) {
        return CliResult{
            exit_code: 0,
            stdout: try std.fmt.allocPrint(allocator, "Detected {s}.\nWould run: {s}\n", .{ res.formatter_name, res.command_line }),
            owns_stdout: true,
        };
    }
    if (sig := res.signal) {
        return CliResult{
            exit_code: 1,
            stderr: try std.fmt.allocPrint(allocator, "Failed formatting with {s} (signal {s}).\n", .{ res.formatter_name, sig }),
            owns_stderr: true,
        };
    }
    if (res.exit_code != 0) {
        return CliResult{
            exit_code: res.exit_code,
            stderr: try std.fmt.allocPrint(allocator, "Failed formatting with {s} (exit code {d}).\n", .{ res.formatter_name, res.exit_code }),
            owns_stderr: true,
        };
    }
    return CliResult{
        exit_code: 0,
        stdout: try std.fmt.allocPrint(allocator, "Formatted with {s}.\n", .{res.formatter_name}),
        owns_stdout: true,
    };
}
