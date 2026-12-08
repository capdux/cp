const std = @import("std");
import { startsWith, strEq } from "cap:ascii";
import { CommandInfo } from "./command_parser.cp";

pub enum CommandState {
    stopped,
    started,
    errored,
    exited,
}

pub struct TimingInfo {
    pub start_ms: i64 = 0,
    pub end_ms: i64 = 0,
    pub duration_ms: i64 = 0,
}

pub struct CloseEvent {
    pub command_index: usize,
    pub command_name: []const u8,
    pub command_str: []const u8,
    pub exit_code: i32,
    pub killed: bool = false,
    pub timings: TimingInfo = TimingInfo{},
}

pub struct Command {
    pub index: usize,
    pub info: CommandInfo,
    pub state: CommandState = .stopped,
    pub pid: i64 = 0,
    pub exit_code: i32? = null,
    pub killed: bool = false,
    pub timings: TimingInfo = TimingInfo{},
    pub restart_count: u32 = 0,
    pub output_log: std.ArrayList(u8) = .empty,

    pub static fn init(index: usize, info: CommandInfo): Command {
        return Command{
            index: index,
            info: info,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.info.deinit(allocator);
        _.output_log.deinit(allocator);
    }

    pub fn start(*_, pid: i64, start_ms: i64) {
        _.state = .started;
        _.pid = pid;
        _.killed = false;
        _.exit_code = null;
        _.timings = TimingInfo{ start_ms: start_ms, end_ms: 0, duration_ms: 0 };
    }

    pub fn recordOutput(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        try _.output_log.appendSlice(allocator, chunk);
    }

    pub fn recordClose(*_, exit_code: i32, end_ms: i64): CloseEvent {
        _.state = .exited;
        _.exit_code = exit_code;
        _.timings.end_ms = end_ms;
        _.timings.duration_ms = if (end_ms >= _.timings.start_ms) end_ms - _.timings.start_ms else 0;
        return CloseEvent{
            command_index: _.index,
            command_name: _.info.name,
            command_str: _.info.command,
            exit_code: exit_code,
            killed: _.killed,
            timings: _.timings,
        };
    }

    pub fn recordError(*_, end_ms: i64): CloseEvent {
        _.state = .errored;
        _.exit_code = -1;
        _.timings.end_ms = end_ms;
        _.timings.duration_ms = if (end_ms >= _.timings.start_ms) end_ms - _.timings.start_ms else 0;
        return CloseEvent{
            command_index: _.index,
            command_name: _.info.name,
            command_str: _.info.command,
            exit_code: -1,
            killed: _.killed,
            timings: _.timings,
        };
    }

    pub fn canKill(): bool {
        return _.state == .started && _.pid > 0;
    }

    pub fn kill(*_) {
        if (_.canKill()) {
            _.killed = true;
            _.state = .stopped;
        }
    }
}

pub fn matchesCommandId(cmd_index: usize, cmd_name: []const u8, id: []const u8): bool {
    if (cmd_name.len > 0 && strEq(cmd_name, id)) return true;
    const parsed_idx = std.fmt.parseInt(usize, id, 10) catch return false;
    return parsed_idx == cmd_index;
}

// Mirrors dist/lib/completion-listener.js
// Supports: "all", "first", "last", "command-<name|index>", "!command-<name|index>"
pub struct CompletionListener {
    pub success_condition: []const u8 = "all",

    pub static fn init(success_condition: []const u8): CompletionListener {
        return CompletionListener{ success_condition: success_condition };
    }

    pub fn isSuccess(events: []const CloseEvent): bool {
        if (events.len == 0) return true;
        if (strEq(_.success_condition, "first")) {
            return events[0].exit_code == 0;
        }
        if (strEq(_.success_condition, "last")) {
            return events[events.len - 1].exit_code == 0;
        }

        const is_negated = startsWith(_.success_condition, "!command-");
        const is_pos = startsWith(_.success_condition, "command-");
        if (!is_negated && !is_pos) {
            // Default: 'all'
            for (ev of events) {
                if (ev.exit_code != 0) return false;
            }
            return true;
        }

        const target = if (is_negated) _.success_condition[9..] else _.success_condition[8..];
        if (is_negated) {
            for (ev of events) {
                if (matchesCommandId(ev.command_index, ev.command_name, target)) continue;
                if (ev.exit_code != 0) return false;
            }
            return true;
        }

        let matched_count: usize = 0;
        for (ev of events) {
            if (matchesCommandId(ev.command_index, ev.command_name, target)) {
                matched_count += 1;
                if (ev.exit_code != 0) return false;
            }
        }
        return matched_count > 0;
    }
}

pub fn sortCloseEventsByEndTime(events: []CloseEvent) {
    let i: usize = 1;
    while (i < events.len) {
        const key = events[i];
        let j = i;
        while (j > 0 && events[j - 1].timings.end_ms > key.timings.end_ms) {
            events[j] = events[j - 1];
            j -= 1;
        }
        events[j] = key;
        i += 1;
    }
}
