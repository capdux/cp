const std = @import("std");
import { startsWith, strEq, trim } from "cap:ascii";
import { exists, readFileSync } from "cap:fs";
import {
    ConcurrentlyError,
    ConcurrentlyOptions,
    KillOthersOn,
    normalizeCliCommand,
    stripJsonc,
} from "./defaults.cp";
import { CommandSpec } from "./flow_control.cp";

pub struct SpawnOptions {
    pub shell: []const u8,
    pub shell_flag: []const u8,
    pub command: []const u8,
    pub cwd: ([]const u8)? = null,
    pub raw: bool = false,
    pub ipc: bool = false,
}

pub fn getDefaultShell(is_windows: bool): []const u8 {
    if (is_windows) {
        if (p := std.c.getenv("ComSpec")) return std.mem.span(p);
        return "cmd.exe";
    }
    if (p := std.c.getenv("SHELL")) return std.mem.span(p);
    return "/bin/sh";
}

pub fn getSpawnOptions(command: []const u8, cwd: ([]const u8)?, raw: bool, is_windows: bool): SpawnOptions {
    return SpawnOptions{
        shell: getDefaultShell(is_windows),
        shell_flag: if (is_windows) "/c" else "-c",
        command: command,
        cwd: cwd,
        raw: raw,
        ipc: false,
    };
}

// Parse top-level keys of a JSON/JSONC object section (e.g. "scripts" in package.json or "tasks" in deno.json)
pub fn extractScriptNamesFromJsonc(allocator: std.mem.Allocator, raw_jsonc: []const u8, section_name: []const u8): ![][]u8 {
    const clean = try stripJsonc(allocator, raw_jsonc);
    defer { unsafe { allocator.free(clean); } }

    const needle = try std.fmt.allocPrint(allocator, "\"{s}\"", .{section_name});
    defer { unsafe { allocator.free(needle); } }

    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }

    const pos_found = std.mem.indexOf(u8, clean, needle) orelse return try out.toOwnedSlice(allocator);
    let i = pos_found + needle.len;
    while (i < clean.len && clean[i] != '{') i += 1;
    if (i >= clean.len) return try out.toOwnedSlice(allocator);
    i += 1; // inside section '{'

    let depth: usize = 1;
    while (i < clean.len && depth > 0) {
        const c = clean[i];
        if (c == '{') {
            depth += 1;
            i += 1;
            continue;
        }
        if (c == '}') {
            depth -= 1;
            i += 1;
            continue;
        }
        if (depth == 1 && c == '"') {
            i += 1;
            const k_start = i;
            while (i < clean.len && clean[i] != '"') {
                if (clean[i] == '\\' && i + 1 < clean.len) i += 2 else i += 1;
            }
            const key = clean[k_start..i];
            if (i < clean.len) i += 1;
            // Check if followed by ':'
            while (i < clean.len && (clean[i] == ' ' || clean[i] == '\t' || clean[i] == '\r' || clean[i] == '\n')) i += 1;
            if (i < clean.len && clean[i] == ':') {
                try out.append(allocator, try unsafe { allocator.dupe(u8, key) });
                i += 1;
                // Skip string value if present so we don't mistake value strings for keys
                while (i < clean.len && (clean[i] == ' ' || clean[i] == '\t' || clean[i] == '\r' || clean[i] == '\n')) i += 1;
                if (i < clean.len && clean[i] == '"') {
                    i += 1;
                    while (i < clean.len && clean[i] != '"') {
                        if (clean[i] == '\\' && i + 1 < clean.len) i += 2 else i += 1;
                    }
                    if (i < clean.len) i += 1;
                }
            }
            continue;
        }
        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}

pub fn readPackageJsonScripts(allocator: std.mem.Allocator, pkg_path: []const u8): ![][]u8 {
    if (!exists(pkg_path)) return try unsafe { allocator.alloc([]u8, 0) };
    const content = readFileSync(pkg_path);
    return try extractScriptNamesFromJsonc(allocator, content, "scripts");
}

pub fn splitCsv(allocator: std.mem.Allocator, raw: []const u8, sep: u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    if (raw.len == 0) return try out.toOwnedSlice(allocator);
    let pos: usize = 0;
    while (pos <= raw.len) {
        let end = pos;
        while (end < raw.len && raw[end] != sep) end += 1;
        try out.append(allocator, trim(raw[pos..end]));
        if (end >= raw.len) break;
        pos = end + 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub struct ParsedCliArgs {
    pub commands: std.ArrayList([]u8) = .empty,
    pub names: std.ArrayList([]const u8) = .empty,
    pub name_separator: u8 = ',',
    pub prefix_colors: std.ArrayList([]const u8) = .empty,
    pub hide: std.ArrayList([]const u8) = .empty,
    pub show: std.ArrayList([]const u8) = .empty,
    pub teardown: std.ArrayList([]const u8) = .empty,
    pub additional_args: std.ArrayList([]const u8) = .empty,
    pub prefix: []const u8 = "",
    pub prefix_length: usize = 10,
    pub pad_prefix: bool = false,
    pub raw: bool = false,
    pub group: bool = false,
    pub timings: bool = false,
    pub handle_input: bool = false,
    pub default_input_target: usize = 0,
    pub passthrough_arguments: bool = false,
    pub max_processes: usize = 0,
    pub success_condition: []const u8 = "all",
    pub kill_others_on: KillOthersOn = .none,
    pub kill_signal: []const u8 = "SIGTERM",
    pub restart_tries: i32 = 0,
    pub restart_delay: u64 = 0,
    pub restart_backoff: bool = false,
    pub timestamp_format: []const u8 = "yyyy-MM-dd HH:mm:ss.SSS",
    pub no_color: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (c of _.commands.items) unsafe { allocator.free(c); }
        _.commands.deinit(allocator);
        _.names.deinit(allocator);
        _.prefix_colors.deinit(allocator);
        _.hide.deinit(allocator);
        _.show.deinit(allocator);
        _.teardown.deinit(allocator);
        _.additional_args.deinit(allocator);
    }

    pub fn toOptions(): ConcurrentlyOptions {
        return ConcurrentlyOptions{
            prefix: _.prefix,
            prefix_colors: _.prefix_colors.items,
            prefix_length: _.prefix_length,
            pad_prefix: _.pad_prefix,
            raw: _.raw,
            timestamp_format: _.timestamp_format,
            hide: _.hide.items,
            show: _.show.items,
            group: _.group,
            max_processes: _.max_processes,
            success_condition: _.success_condition,
            kill_others_on: _.kill_others_on,
            kill_signal: _.kill_signal,
            restart_tries: _.restart_tries,
            restart_delay: _.restart_delay,
            restart_backoff: _.restart_backoff,
            timings: _.timings,
            passthrough_arguments: _.passthrough_arguments,
            additional_arguments: _.additional_args.items,
            default_input_target: _.default_input_target,
            handle_input: _.handle_input,
            teardown: _.teardown.items,
            handle_color: !_.no_color,
        };
    }

    pub fn buildCommandSpecs(allocator: std.mem.Allocator): ![]CommandSpec {
        let specs = try unsafe { allocator.alloc(CommandSpec, _.commands.items.len) };
        let i: usize = 0;
        while (i < _.commands.items.len) {
            const name: []const u8 = if (i < _.names.items.len) _.names.items[i] else "";
            specs[i] = CommandSpec{
                command: _.commands.items[i],
                name: name,
            };
            i += 1;
        }
        return specs;
    }
}

fn parseMaxProcesses(raw: []const u8, cpu_count: usize): usize {
    if (raw.len > 1 && raw[raw.len - 1] == '%') {
        const pct = std.fmt.parseInt(usize, raw[0 .. raw.len - 1], 10) catch return 0;
        const calc = (cpu_count * pct) / 100;
        return if (calc == 0) 1 else calc;
    }
    return std.fmt.parseInt(usize, raw, 10) catch 0;
}

// Parse full concurrently CLI argv (mirrors dist/bin/index.js)
pub fn parseCliArgs(allocator: std.mem.Allocator, argv: []const []const u8): !ParsedCliArgs {
    let parsed = ParsedCliArgs{};
    errdefer parsed.deinit(allocator);

    let names_raw: ([]const u8)? = null;
    let after_double_dash = false;
    let i: usize = 0;
    while (i < argv.len) {
        const arg = argv[i];
        if (after_double_dash) {
            if (parsed.passthrough_arguments) {
                try parsed.additional_args.append(allocator, arg);
            } else {
                try parsed.commands.append(allocator, try normalizeCliCommand(allocator, arg));
            }
            i += 1;
            continue;
        }
        if (strEq(arg, "--")) {
            after_double_dash = true;
            i += 1;
            continue;
        }
        if (strEq(arg, "-n") || strEq(arg, "--names")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            names_raw = argv[i];
        } else if (strEq(arg, "--name-separator")) {
            if (i + 1 >= argv.len || argv[i + 1].len == 0) return error.InvalidOption;
            i += 1;
            parsed.name_separator = argv[i][0];
        } else if (strEq(arg, "-c") || strEq(arg, "--prefix-colors")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            const cols = try splitCsv(allocator, argv[i], ',');
            defer { unsafe { allocator.free(cols); } }
            for (c of cols) try parsed.prefix_colors.append(allocator, c);
        } else if (strEq(arg, "-p") || strEq(arg, "--prefix")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            parsed.prefix = argv[i];
        } else if (strEq(arg, "-l") || strEq(arg, "--prefix-length")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            parsed.prefix_length = std.fmt.parseInt(usize, argv[i], 10) catch 10;
        } else if (strEq(arg, "--pad-prefix")) {
            parsed.pad_prefix = true;
        } else if (strEq(arg, "-r") || strEq(arg, "--raw")) {
            parsed.raw = true;
        } else if (strEq(arg, "-g") || strEq(arg, "--group")) {
            parsed.group = true;
        } else if (strEq(arg, "--timings")) {
            parsed.timings = true;
        } else if (strEq(arg, "-i") || strEq(arg, "--handle-input")) {
            parsed.handle_input = true;
        } else if (strEq(arg, "--default-input-target")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            parsed.default_input_target = std.fmt.parseInt(usize, argv[i], 10) catch 0;
        } else if (strEq(arg, "-P") || strEq(arg, "--passthrough-arguments")) {
            parsed.passthrough_arguments = true;
        } else if (strEq(arg, "-k") || strEq(arg, "--kill-others")) {
            parsed.kill_others_on = .both;
        } else if (strEq(arg, "--kill-others-on-fail")) {
            parsed.kill_others_on = .failure;
        } else if (strEq(arg, "--kill-signal")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            parsed.kill_signal = argv[i];
        } else if (strEq(arg, "-s") || strEq(arg, "--success")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            parsed.success_condition = argv[i];
        } else if (strEq(arg, "-m") || strEq(arg, "--max-processes")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            parsed.max_processes = parseMaxProcesses(argv[i], 4);
        } else if (strEq(arg, "-t") || strEq(arg, "--timestamp-format")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            parsed.timestamp_format = argv[i];
        } else if (strEq(arg, "--restart-tries")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            parsed.restart_tries = std.fmt.parseInt(i32, argv[i], 10) catch 0;
        } else if (strEq(arg, "--restart-after")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            if (strEq(argv[i], "exponential")) {
                parsed.restart_backoff = true;
                parsed.restart_delay = 1000;
            } else {
                parsed.restart_delay = std.fmt.parseInt(u64, argv[i], 10) catch 0;
            }
        } else if (strEq(arg, "--hide")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            const items = try splitCsv(allocator, argv[i], ',');
            defer { unsafe { allocator.free(items); } }
            for (h of items) try parsed.hide.append(allocator, h);
        } else if (strEq(arg, "--show")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            const items = try splitCsv(allocator, argv[i], ',');
            defer { unsafe { allocator.free(items); } }
            for (s of items) try parsed.show.append(allocator, s);
        } else if (strEq(arg, "--teardown")) {
            if (i + 1 >= argv.len) return error.InvalidOption;
            i += 1;
            try parsed.teardown.append(allocator, argv[i]);
        } else if (strEq(arg, "--no-color")) {
            parsed.no_color = true;
        } else if (!startsWith(arg, "-")) {
            try parsed.commands.append(allocator, try normalizeCliCommand(allocator, arg));
        }
        i += 1;
    }

    if (nr := names_raw) {
        const ns = try splitCsv(allocator, nr, parsed.name_separator);
        defer { unsafe { allocator.free(ns); } }
        for (n of ns) try parsed.names.append(allocator, n);
    }

    return parsed;
}
