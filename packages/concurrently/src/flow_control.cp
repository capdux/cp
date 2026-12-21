const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { strEq, trim } from "cap:ascii";
import { ConcurrentlyError, ConcurrentlyOptions, KillOthersOn } from "./defaults.cp";
import { DateTime } from "./date_format.cp";
import { PrefixColorSelector } from "./prefix_color.cp";
import { CommandInfo, expandArguments, expandShortcut, expandWildcard, stripOuterQuotes } from "./command_parser.cp";
import { CloseEvent, Command, CompletionListener, matchesCommandId, sortCloseEventsByEndTime } from "./command.cp";
import { Logger, LoggerOptions, OutputWriter } from "./logger.cp";

// Flow Controller 1: LoggerPadding
pub fn computeMaxPrefixLength(allocator: std.mem.Allocator, logger: Logger, commands: []const Command, dt: DateTime): !usize {
    let max_len: usize = 0;
    for (cmd of commands) {
        const p = try logger.getPrefix(allocator, cmd, dt);
        defer { unsafe { allocator.free(p); } }
        if (p.len > max_len) max_len = p.len;
    }
    return max_len;
}

// Flow Controller 2: KillOthers
pub fn shouldKillOthers(condition: KillOthersOn, exit_code: i32): bool {
    return switch (condition) {
        .none => false,
        .failure => exit_code != 0,
        .success => exit_code == 0,
        .both => true,
    };
}

pub fn killOtherCommands(commands: *std.ArrayList(Command), trigger_index: usize): usize {
    let killed_count: usize = 0;
    for (*cmd of commands.items) {
        if (cmd.index != trigger_index && cmd.canKill()) {
            cmd.kill();
            killed_count += 1;
        }
    }
    return killed_count;
}

// Flow Controller 3: KillOnSignal
pub fn killAllCommands(commands: *std.ArrayList(Command)): usize {
    let killed_count: usize = 0;
    for (*cmd of commands.items) {
        if (cmd.canKill()) {
            cmd.kill();
            killed_count += 1;
        }
    }
    return killed_count;
}

// Flow Controller 4: RestartProcess
pub struct RestartPolicy {
    pub tries: i32 = 0,
    pub delay_ms: u64 = 0,
    pub exponential_backoff: bool = false,

    pub fn shouldRestart(exit_code: i32, current_restarts: u32): bool {
        if (exit_code == 0) return false;
        if (_.tries < 0) return true; // negative tries = infinite restarts
        return @as(i64, current_restarts) < @as(i64, _.tries);
    }

    pub fn nextDelayMs(attempt: u32): u64 {
        if (!_.exponential_backoff) return _.delay_ms;
        const shift: u6 = @intCast(@min(attempt, 16));
        const base: u64 = if (_.delay_ms == 0) 1000 else _.delay_ms;
        return base * (@as(u64, 1) << shift);
    }
}

// Flow Controller 5: InputHandler
pub struct RoutedInput {
    pub target_index: usize,
    pub payload: []const u8,
}

pub fn routeInput(commands: []const Command, default_target: usize, raw_input: []const u8): !RoutedInput {
    if (colon := std.mem.indexOfScalar(u8, raw_input, ':')) {
        const target_token = trim(raw_input[0..colon]);
        const payload = raw_input[colon + 1 ..];
        for (cmd of commands) {
            if (matchesCommandId(cmd.index, cmd.info.name, target_token)) {
                return RoutedInput{ target_index: cmd.index, payload: payload };
            }
        }
        return error.UnknownInputTarget;
    }
    if (default_target < commands.len) {
        return RoutedInput{ target_index: default_target, payload: raw_input };
    }
    return error.UnknownInputTarget;
}

// Flow Controller 6: LogExit & LogError
pub fn formatExitMessage(allocator: std.mem.Allocator, cmd: Command, exit_code: i32): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{s} exited with code {d}", .{ cmd.info.command, exit_code });
}

pub fn formatErrorMessage(allocator: std.mem.Allocator, cmd: Command, err_msg: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "Error occurred when executing command: {s}\n{s}", .{ cmd.info.command, err_msg });
}

// Flow Controller 7: LogTimings
pub fn formatTimingsTable(allocator: std.mem.Allocator, events: []const CloseEvent): ![]u8 {
    let sorted = try unsafe { allocator.dupe(CloseEvent, events) };
    defer { unsafe { allocator.free(sorted); } }
    // Sort by duration descending
    let i: usize = 1;
    while (i < sorted.len) {
        const key = sorted[i];
        let j = i;
        while (j > 0 && sorted[j - 1].timings.duration_ms < key.timings.duration_ms) {
            sorted[j] = sorted[j - 1];
            j -= 1;
        }
        sorted[j] = key;
        i += 1;
    }

    let out = OwnedBytes.init(allocator);
    try out.appendSlice("name | duration (ms) | exit code | killed | command\n");
    for (ev of sorted) {
        const line = try std.fmt.allocPrint(
            allocator,
            "{s} | {d} | {d} | {s} | {s}\n",
            .{
                if (ev.command_name.len > 0) ev.command_name else "-",
                ev.timings.duration_ms,
                ev.exit_code,
                if (ev.killed) "true" else "false",
                ev.command_str,
            },
        );
        defer { unsafe { allocator.free(line); } }
        try out.appendSlice(line);
    }
    return try out.toOwnedSlice();
}

// Pluggable executor callback for running commands deterministically in CP
pub struct ExecOutcome {
    pub pid: i64 = 1000,
    pub exit_code: i32 = 0,
    pub stdout: []const u8 = "",
    pub start_ms: i64 = 1700000000000,
    pub end_ms: i64 = 1700000000100,
}

pub type CommandExecutor = fn (cmd_index: usize, command: []const u8, attempt: u32): ExecOutcome;

pub struct ConcurrentlyResult {
    pub success: bool,
    pub events: []CloseEvent,
    pub output: []u8,
    pub teardown_ran: usize,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.events); }
        unsafe { allocator.free(_.output); }
    }
}

pub struct CommandSpec {
    pub command: []const u8,
    pub name: []const u8 = "",
    pub prefix_color: []const u8 = "",
    pub raw: bool = false,
    pub hide: bool = false,
}

pub fn runConcurrently(
    allocator: std.mem.Allocator,
    specs: []const CommandSpec,
    opts: ConcurrentlyOptions,
    available_scripts: []const []const u8,
    executor: CommandExecutor,
): !ConcurrentlyResult {
    if (specs.len == 0) return error.NoCommandsProvided;

    const default_colors: [1][]const u8 = .{"auto"};
    const color_cfg: []const []const u8 = if (opts.prefix_colors.len > 0) opts.prefix_colors else &default_colors;
    let color_sel = try PrefixColorSelector.init(allocator, color_cfg);
    defer color_sel.deinit(allocator);

    // 1. Parse command pipeline (StripQuotes -> ExpandShortcut -> ExpandWildcard -> ExpandArguments)
    let commands = ManagedVec<Command>.init(allocator);
    defer {
        for (*c of commands.items) c.deinit(allocator);
        commands.deinit();
    }

    for (spec of specs) {
        const unquoted = try stripOuterQuotes(allocator, spec.command);
        defer { unsafe { allocator.free(unquoted); } }
        const col = if (spec.prefix_color.len > 0) spec.prefix_color else try color_sel.getNextColor(allocator);
        let base_info = try CommandInfo.init(allocator, unquoted, spec.name, col);
        base_info.raw = spec.raw;
        base_info.hide = spec.hide;
        defer base_info.deinit(allocator);

        let sc = try expandShortcut(allocator, base_info);
        defer sc.deinit(allocator);

        const expanded_list = try expandWildcard(allocator, sc, available_scripts);
        defer {
            for (*e of expanded_list) e.deinit(allocator);
            unsafe { allocator.free(expanded_list); }
        }

        for (item of expanded_list) {
            const final_info = try expandArguments(allocator, item, opts.additional_arguments);
            const idx = commands.items.len;
            try commands.push(Command.init(idx, final_info));
        }
    }

    let logger = Logger.init(LoggerOptions{
        hide: opts.hide,
        show: opts.show,
        prefix_format: opts.prefix,
        prefix_length: opts.prefix_length,
        raw: opts.raw,
        timestamp_format: opts.timestamp_format,
        handle_color: opts.handle_color,
    });
    if (opts.pad_prefix) {
        const pad = try computeMaxPrefixLength(allocator, logger, commands.items, DateTime.fromEpochMillis(1700000000000));
        logger.setPrefixLength(pad);
    }

    let writer = try OutputWriter.init(allocator, commands.items.len, opts.group);
    defer writer.deinit(allocator);

    const restart_policy = RestartPolicy{
        tries: opts.restart_tries,
        delay_ms: opts.restart_delay,
        exponential_backoff: opts.restart_backoff,
    };

    let events: std.ArrayList(CloseEvent) = .empty;
    errdefer events.deinit(allocator);

    // 2. Execute commands with restart policy and kill-others flow control
    let kill_triggered = false;
    for (*cmd of commands.items) {
        if (kill_triggered) {
            cmd.killed = true;
            try events.append(allocator, CloseEvent{
                command_index: cmd.index,
                command_name: cmd.info.name,
                command_str: cmd.info.command,
                exit_code: -1,
                killed: true,
            });
            continue;
        }

        let attempt: u32 = 0;
        let final_ev: CloseEvent = undefined;
        while (true) {
            const outcome = executor(cmd.index, cmd.info.command, attempt);
            cmd.start(outcome.pid, outcome.start_ms);
            const dt = DateTime.fromEpochMillis(outcome.start_ms);
            if (outcome.stdout.len > 0) {
                try cmd.recordOutput(allocator, outcome.stdout);
                try logger.logCommandText(allocator, *writer, cmd, outcome.stdout, dt);
            }
            final_ev = cmd.recordClose(outcome.exit_code, outcome.end_ms);
            const exit_msg = try formatExitMessage(allocator, cmd, outcome.exit_code);
            defer { unsafe { allocator.free(exit_msg); } }
            try logger.logCommandEvent(allocator, *writer, cmd, exit_msg, DateTime.fromEpochMillis(outcome.end_ms));

            if (restart_policy.shouldRestart(outcome.exit_code, cmd.restart_count)) {
                cmd.restart_count += 1;
                attempt += 1;
                continue;
            }
            break;
        }

        try writer.flushGroup(allocator, cmd.index);
        try events.append(allocator, final_ev);

        if (shouldKillOthers(opts.kill_others_on, final_ev.exit_code)) {
            kill_triggered = true;
            try logger.logGlobalEvent(allocator, *writer, "Sending kill signal to other processes..");
        }
    }

    try writer.flushAll(allocator);
    sortCloseEventsByEndTime(events.items);

    if (opts.timings) {
        const tbl = try formatTimingsTable(allocator, events.items);
        defer { unsafe { allocator.free(tbl); } }
        try writer.write(allocator, null, tbl);
    }

    // 3. Run teardown commands
    let teardown_ran: usize = 0;
    for (td of opts.teardown) {
        const msg = try std.fmt.allocPrint(allocator, "Running teardown command \"{s}\"", .{td});
        defer { unsafe { allocator.free(msg); } }
        try logger.logGlobalEvent(allocator, *writer, msg);
        * = executor(commands.items.len + teardown_ran, td, 0);
        teardown_ran += 1;
    }

    const listener = CompletionListener.init(opts.success_condition);
    const is_ok = listener.isSuccess(events.items);

    return ConcurrentlyResult{
        success: is_ok,
        events: try events.toOwnedSlice(allocator),
        output: try unsafe { allocator.dupe(u8, writer.output.items) },
        teardown_ran: teardown_ran,
    };
}
