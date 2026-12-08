const std = @import("std");
import { strEq, trim } from "cap:ascii";

pub const DEFAULT_INPUT_TARGET: usize = 0;
pub const HANDLE_INPUT: bool = false;
pub const MAX_PROCESSES: usize = 0;
pub const HIDE: []const u8 = "";
pub const SHOW: []const u8 = "";
pub const PREFIX: []const u8 = "";
pub const PREFIX_COLORS: []const u8 = "auto";
pub const PREFIX_LENGTH: usize = 10;
pub const RAW: bool = false;
pub const RESTART_TRIES: i32 = 0;
pub const RESTART_DELAY: u64 = 0;
pub const SUCCESS: []const u8 = "all";
pub const TIMESTAMP_FORMAT: []const u8 = "yyyy-MM-dd HH:mm:ss.SSS";
pub const TIMINGS: bool = false;
pub const PASSTHROUGH_ARGUMENTS: bool = false;

pub err ConcurrentlyError {
    NoCommandsProvided,
    InvalidOption,
    CommandFailed,
    UnknownInputTarget,
    OutOfMemory,
}

pub enum KillOthersOn {
    none,
    failure,
    success,
    both,
}

pub struct ConcurrentlyOptions {
    pub prefix: []const u8 = PREFIX,
    pub prefix_colors: []const []const u8 = &.{},
    pub prefix_length: usize = PREFIX_LENGTH,
    pub pad_prefix: bool = false,
    pub raw: bool = RAW,
    pub timestamp_format: []const u8 = TIMESTAMP_FORMAT,
    pub hide: []const []const u8 = &.{},
    pub show: []const []const u8 = &.{},
    pub group: bool = false,
    pub max_processes: usize = MAX_PROCESSES,
    pub success_condition: []const u8 = SUCCESS,
    pub kill_others_on: KillOthersOn = .none,
    pub kill_signal: []const u8 = "SIGTERM",
    pub restart_tries: i32 = RESTART_TRIES,
    pub restart_delay: u64 = RESTART_DELAY,
    pub restart_backoff: bool = false,
    pub timings: bool = TIMINGS,
    pub passthrough_arguments: bool = PASSTHROUGH_ARGUMENTS,
    pub additional_arguments: []const []const u8 = &.{},
    pub default_input_target: usize = DEFAULT_INPUT_TARGET,
    pub handle_input: bool = HANDLE_INPUT,
    pub teardown: []const []const u8 = &.{},
    pub handle_color: bool = true,
}

pub fn escapeRegExp(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        switch (c) {
            '.', '*', '+', '?', '^', '$', '{', '}', '(', ')', '|', '[', ']', '\\' => {
                try out.append(allocator, '\\');
                try out.append(allocator, c);
            },
            else => try out.append(allocator, c),
        }
    }
    return try out.toOwnedSlice(allocator);
}

// Strip // line comments, /* */ block comments, and trailing commas from JSONC/JSON5 text.
pub fn stripJsonc(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let stripped: std.ArrayList(u8) = .empty;
    defer stripped.deinit(allocator);

    let i: usize = 0;
    let in_str = false;
    let str_quote: u8 = '"';
    while (i < input.len) {
        const c = input[i];
        if (in_str) {
            try stripped.append(allocator, c);
            if (c == '\\' && i + 1 < input.len) {
                i += 1;
                try stripped.append(allocator, input[i]);
            } else if (c == str_quote) {
                in_str = false;
            }
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            in_str = true;
            str_quote = c;
            try stripped.append(allocator, c);
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < input.len && input[i + 1] == '/') {
            i += 2;
            while (i < input.len && input[i] != '\n') i += 1;
            continue;
        }
        if (c == '/' && i + 1 < input.len && input[i + 1] == '*') {
            i += 2;
            while (i + 1 < input.len && !(input[i] == '*' && input[i + 1] == '/')) i += 1;
            if (i + 1 < input.len) i += 2;
            continue;
        }
        try stripped.append(allocator, c);
        i += 1;
    }

    // Remove trailing commas before '}' or ']'
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let j: usize = 0;
    in_str = false;
    while (j < stripped.items.len) {
        const c = stripped.items[j];
        if (in_str) {
            try out.append(allocator, c);
            if (c == '\\' && j + 1 < stripped.items.len) {
                j += 1;
                try out.append(allocator, stripped.items[j]);
            } else if (c == str_quote) {
                in_str = false;
            }
            j += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            in_str = true;
            str_quote = c;
            try out.append(allocator, c);
            j += 1;
            continue;
        }
        if (c == ',') {
            let k = j + 1;
            while (k < stripped.items.len && (stripped.items[k] == ' ' || stripped.items[k] == '\t' || stripped.items[k] == '\r' || stripped.items[k] == '\n')) {
                k += 1;
            }
            if (k < stripped.items.len && (stripped.items[k] == '}' || stripped.items[k] == ']')) {
                j += 1;
                continue;
            }
        }
        try out.append(allocator, c);
        j += 1;
    }
    return try out.toOwnedSlice(allocator);
}

// Mirrors dist/bin/normalize-cli-command.js: collapse multi-line CLI command strings.
pub fn normalizeCliCommand(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    const trimmed = trim(raw);
    let i: usize = 0;
    while (i < trimmed.len) {
        const c = trimmed[i];
        if (c == '\r' || c == '\n') {
            if (out.items.len > 0 && out.items[out.items.len - 1] != ' ') {
                try out.append(allocator, ' ');
            }
            while (i < trimmed.len && (trimmed[i] == '\r' || trimmed[i] == '\n' || trimmed[i] == ' ' || trimmed[i] == '\t')) {
                i += 1;
            }
            continue;
        }
        try out.append(allocator, c);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}
