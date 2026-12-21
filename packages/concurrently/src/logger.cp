const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import { DateFormatter, DateTime } from "./date_format.cp";
import { applyAnsiColor } from "./prefix_color.cp";
import { Command, matchesCommandId } from "./command.cp";

pub struct OutputWriter {
    pub group: bool = false,
    pub active_index: usize = 0,
    pub buffers: std.ArrayList(std.ArrayList(u8)) = .empty,
    pub output: std.ArrayList(u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator, command_count: usize, group: bool): !OutputWriter {
        let w = OutputWriter{ group: group };
        errdefer w.deinit(allocator);
        let i: usize = 0;
        while (i < command_count) {
            try w.buffers.append(allocator, .empty);
            i += 1;
        }
        return w;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*b of _.buffers.items) b.deinit(allocator);
        _.buffers.deinit(allocator);
        _.output.deinit(allocator);
    }

    pub fn write(*_, allocator: std.mem.Allocator, cmd_index: usize?, text: []const u8): !void {
        if (!_.group || cmd_index == null) {
            try _.output.appendSlice(allocator, text);
            return;
        }
        const idx = cmd_index.?;
        if (idx == _.active_index) {
            try _.output.appendSlice(allocator, text);
        } else if (idx < _.buffers.items.len) {
            try _.buffers.items[idx].appendSlice(allocator, text);
        }
    }

    pub fn flushGroup(*_, allocator: std.mem.Allocator, finished_index: usize): !void {
        if (!_.group) return;
        if (finished_index == _.active_index) {
            _.active_index += 1;
            while (_.active_index < _.buffers.items.len) {
                const buf = _.buffers.items[_.active_index].items;
                if (buf.len > 0) {
                    try _.output.appendSlice(allocator, buf);
                    _.buffers.items[_.active_index].clearRetainingCapacity();
                }
                break;
            }
        }
    }

    pub fn flushAll(*_, allocator: std.mem.Allocator): !void {
        if (!_.group) return;
        let i: usize = 0;
        while (i < _.buffers.items.len) {
            const buf = _.buffers.items[i].items;
            if (buf.len > 0) {
                try _.output.appendSlice(allocator, buf);
                _.buffers.items[i].clearRetainingCapacity();
            }
            i += 1;
        }
    }
}

pub struct LoggerOptions {
    pub hide: []const []const u8 = &.{},
    pub show: []const []const u8 = &.{},
    pub prefix_format: []const u8 = "",
    pub prefix_length: usize = 10,
    pub raw: bool = false,
    pub timestamp_format: []const u8 = "yyyy-MM-dd HH:mm:ss.SSS",
    pub handle_color: bool = true,
}

pub fn shortenText(allocator: std.mem.Allocator, text: []const u8, max_len: usize): ![]u8 {
    if (text.len <= max_len) return try unsafe { allocator.dupe(u8, text) };
    if (max_len <= 2) return try unsafe { allocator.dupe(u8, text[0..max_len]) };
    const ellipsis = "..";
    const keep = max_len - ellipsis.len;
    const end_len = keep / 2;
    const start_len = keep - end_len;
    return try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{
        text[0..start_len],
        ellipsis,
        text[text.len - end_len ..],
    });
}

pub struct Logger {
    pub opts: LoggerOptions = LoggerOptions{},
    pub prefix_padding: usize = 0,
    pub date_formatter: DateFormatter = DateFormatter{ format_str: "yyyy-MM-dd HH:mm:ss.SSS" },

    pub static fn init(opts: LoggerOptions): Logger {
        return Logger{
            opts: opts,
            date_formatter: DateFormatter.init(opts.timestamp_format),
        };
    }

    pub fn setPrefixLength(*_, pad_len: usize) {
        _.prefix_padding = pad_len;
    }

    pub fn shouldLog(cmd: Command): bool {
        if (cmd.info.hide) return false;
        if (_.opts.show.len > 0) {
            let matched = false;
            for (s of _.opts.show) {
                if (matchesCommandId(cmd.index, cmd.info.name, s)) {
                    matched = true;
                    break;
                }
            }
            if (!matched) return false;
        }
        for (h of _.opts.hide) {
            if (matchesCommandId(cmd.index, cmd.info.name, h)) return false;
        }
        return true;
    }

    pub fn getPrefix(allocator: std.mem.Allocator, cmd: Command, dt: DateTime): ![]u8 {
        const fmt_raw = _.opts.prefix_format;
        if (strEq(fmt_raw, "none")) return try unsafe { allocator.dupe(u8, "") };

        let tmpl: []const u8 = fmt_raw;
        if (tmpl.len == 0) {
            tmpl = if (cmd.info.name.len > 0) "[{name}]" else "[{index}]";
        } else if (strEq(tmpl, "index")) {
            tmpl = "[{index}]";
        } else if (strEq(tmpl, "pid")) {
            tmpl = "[{pid}]";
        } else if (strEq(tmpl, "time")) {
            tmpl = "[{time}]";
        } else if (strEq(tmpl, "command")) {
            tmpl = "[{command}]";
        } else if (strEq(tmpl, "name")) {
            tmpl = "[{name}]";
        }

        let out = OwnedBytes.init(allocator);

        let i: usize = 0;
        while (i < tmpl.len) {
            if (tmpl[i] == '{') {
                if (close := std.mem.indexOfScalarPos(u8, tmpl, i + 1, '}')) {
                    const tok = tmpl[i + 1 .. close];
                    if (strEq(tok, "index")) {
                        const s = try std.fmt.allocPrint(allocator, "{d}", .{cmd.index});
                        defer { unsafe { allocator.free(s); } }
                        try out.appendSlice(s);
                        i = close + 1;
                        continue;
                    }
                    if (strEq(tok, "pid")) {
                        const s = try std.fmt.allocPrint(allocator, "{d}", .{cmd.pid});
                        defer { unsafe { allocator.free(s); } }
                        try out.appendSlice(s);
                        i = close + 1;
                        continue;
                    }
                    if (strEq(tok, "time")) {
                        const s = try _.date_formatter.format(allocator, dt);
                        defer { unsafe { allocator.free(s); } }
                        try out.appendSlice(s);
                        i = close + 1;
                        continue;
                    }
                    if (strEq(tok, "command")) {
                        const s = try shortenText(allocator, cmd.info.command, _.opts.prefix_length);
                        defer { unsafe { allocator.free(s); } }
                        try out.appendSlice(s);
                        i = close + 1;
                        continue;
                    }
                    if (strEq(tok, "name")) {
                        try out.appendSlice(cmd.info.name);
                        i = close + 1;
                        continue;
                    }
                }
            }
            try out.appendByte(tmpl[i]);
            i += 1;
        }

        // Pad prefix if prefix_padding is configured
        while (out.items.len < _.prefix_padding) {
            try out.appendByte(' ');
        }
        return try out.toOwnedSlice();
    }

    pub fn colorText(allocator: std.mem.Allocator, text: []const u8, color_spec: []const u8): ![]u8 {
        if (!_.opts.handle_color || color_spec.len == 0) {
            return try unsafe { allocator.dupe(u8, text) };
        }
        return try applyAnsiColor(allocator, text, color_spec);
    }

    pub fn logCommandText(
        allocator: std.mem.Allocator,
        writer: *OutputWriter,
        cmd: Command,
        text: []const u8,
        dt: DateTime,
    ): !void {
        if (!_.shouldLog(cmd)) return;
        if (_.opts.raw || cmd.info.raw) {
            try writer.write(allocator, cmd.index, text);
            return;
        }
        const raw_prefix = try _.getPrefix(allocator, cmd, dt);
        defer { unsafe { allocator.free(raw_prefix); } }
        const colored_prefix = try _.colorText(allocator, raw_prefix, cmd.info.prefix_color);
        defer { unsafe { allocator.free(colored_prefix); } }

        let pos: usize = 0;
        while (pos < text.len) {
            let end = pos;
            while (end < text.len && text[end] != '\n') end += 1;
            const has_nl = end < text.len && text[end] == '\n';
            const line = text[pos..end];
            if (colored_prefix.len > 0) {
                try writer.write(allocator, cmd.index, colored_prefix);
                try writer.write(allocator, cmd.index, " ");
            }
            try writer.write(allocator, cmd.index, line);
            if (has_nl) try writer.write(allocator, cmd.index, "\n");
            if (!has_nl) break;
            pos = end + 1;
        }
    }

    pub fn logCommandEvent(
        allocator: std.mem.Allocator,
        writer: *OutputWriter,
        cmd: Command,
        text: []const u8,
        dt: DateTime,
    ): !void {
        if (_.opts.raw || cmd.info.raw) return;
        const msg = try std.fmt.allocPrint(allocator, "{s}\n", .{text});
        defer { unsafe { allocator.free(msg); } }
        try _.logCommandText(allocator, writer, cmd, msg, dt);
    }

    pub fn logGlobalEvent(allocator: std.mem.Allocator, writer: *OutputWriter, text: []const u8): !void {
        if (_.opts.raw) return;
        const line = try std.fmt.allocPrint(allocator, "--> {s}\n", .{text});
        defer { unsafe { allocator.free(line); } }
        try writer.write(allocator, null, line);
    }
}
