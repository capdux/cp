// portable_pty::vt_parser — Lightweight VT100/ANSI screen buffer & PTY transcript recorder
const std = @import("std");
import { PtySize } from "./types.cp";

/// Parser state for ANSI/VT100 escape sequences emitted over a PTY stream.
pub const VtParserState = enum {
    Ground,
    Escape,
    CsiParam,
    OscString,
};

/// Single terminal event emitted by `VtStreamParser`.
pub const VtEvent = union(enum) {
    print_char: u8,
    newline: void,
    carriage_return: void,
    backspace: void,
    tab: void,
    bell: void,
    csi_command: CsiCommand,
    osc_title: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .osc_title => |t| unsafe { allocator.free(t) },
            else => {},
        }
    }
};

/// Decoded CSI sequence (`ESC [ p1 ; p2 <final>`).
pub struct CsiCommand {
    pub final_byte: u8,
    pub param_count: u8,
    pub params: [4]u16,

    pub fn paramOr(index: usize, fallback: u16): u16 {
        if (index >= @as(usize, _.param_count) or index >= 4) return fallback;
        return if (_.params[index] == 0) fallback else _.params[index];
    }
}

/// Stateful incremental VT100/ANSI stream parser for PTY master output.
pub struct VtStreamParser {
    pub state: VtParserState = .Ground,
    pub csi_params: [4]u16 = std.mem.zeroes([4]u16),
    pub csi_param_idx: u8 = 0,
    pub csi_has_digit: bool = false,
    pub osc_buf: std.ArrayList(u8),
    pub bell_count: u32 = 0,
    pub csi_count: u32 = 0,

    pub static fn init(): VtStreamParser {
        return .{
            .state = .Ground,
            .csi_params = std.mem.zeroes([4]u16),
            .csi_param_idx = 0,
            .csi_has_digit = false,
            .osc_buf = .empty,
            .bell_count = 0,
            .csi_count = 0,
        };
    }

    fn resetCsi(*_) {
        _.csi_params = std.mem.zeroes([4]u16);
        _.csi_param_idx = 0;
        _.csi_has_digit = false;
    }

    /// Feed a chunk of PTY output bytes and collect decoded `VtEvent` items.
    pub fn feed(*_, allocator: std.mem.Allocator, data: []const u8, out: *std.ArrayList(VtEvent)): !void {
        for (b of data) {
            switch (_.state) {
                .Ground => {
                    if (b == 0x1B) {
                        _.state = .Escape;
                    } else if (b == '\n') {
                        try out.append(allocator, .newline);
                    } else if (b == '\r') {
                        try out.append(allocator, .carriage_return);
                    } else if (b == 0x08) {
                        try out.append(allocator, .backspace);
                    } else if (b == '\t') {
                        try out.append(allocator, .tab);
                    } else if (b == 0x07) {
                        _.bell_count += 1;
                        try out.append(allocator, .bell);
                    } else if (b >= 0x20 and b <= 0x7E) {
                        try out.append(allocator, .{ .print_char = b });
                    }
                },
                .Escape => {
                    if (b == '[') {
                        _.resetCsi();
                        _.state = .CsiParam;
                    } else if (b == ']') {
                        _.osc_buf.clearRetainingCapacity();
                        _.state = .OscString;
                    } else {
                        _.state = .Ground;
                    }
                },
                .CsiParam => {
                    if (b >= '0' and b <= '9') {
                        _.csi_has_digit = true;
                        const idx = @as(usize, _.csi_param_idx);
                        if (idx < 4) {
                            _.csi_params[idx] = _.csi_params[idx] *| 10 +| @as(u16, b - '0');
                        }
                    } else if (b == ';') {
                        if (_.csi_param_idx < 3) _.csi_param_idx += 1;
                        _.csi_has_digit = false;
                    } else if (b >= 0x40 and b <= 0x7E) {
                        const count: u8 = if (_.csi_has_digit or _.csi_param_idx > 0) _.csi_param_idx + 1 else 0;
                        _.csi_count += 1;
                        try out.append(allocator, .{
                            .csi_command = .{
                                .final_byte = b,
                                .param_count = count,
                                .params = _.csi_params,
                            },
                        });
                        _.state = .Ground;
                    }
                },
                .OscString => {
                    if (b == 0x07) {
                        const title = try unsafe { allocator.dupe(u8, _.osc_buf.items) };
                        try out.append(allocator, .{ .osc_title = title });
                        _.osc_buf.clearRetainingCapacity();
                        _.state = .Ground;
                    } else {
                        try _.osc_buf.append(allocator, b);
                    }
                },
            }
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.osc_buf.deinit(allocator);
    }
}

/// Simple character-grid screen buffer driven by `VtStreamParser` for PTY integration testing.
pub struct PtyScreenBuffer {
    pub rows: u16,
    pub cols: u16,
    pub cursor_row: u16,
    pub cursor_col: u16,
    pub cells: []u8,
    pub window_title: ([]u8)?,

    pub static fn init(allocator: std.mem.Allocator, size: PtySize): !PtyScreenBuffer {
        const total = @as(usize, size.rows) * @as(usize, size.cols);
        const cells = try unsafe { allocator.alloc(u8, total) };
        @memset(cells, ' ');
        return .{
            .rows = size.rows,
            .cols = size.cols,
            .cursor_row = 0,
            .cursor_col = 0,
            .cells = cells,
            .window_title = null,
        };
    }

    pub fn clear(*_) {
        @memset(_.cells, ' ');
        _.cursor_row = 0;
        _.cursor_col = 0;
    }

    pub fn scrollUp(*_) {
        if (_.rows <= 1) {
            _.clear();
            return;
        }
        const row_len = @as(usize, _.cols);
        const total = _.cells.len;
        @memmove(_.cells[0 .. total - row_len], _.cells[row_len..total]);
        @memset(_.cells[total - row_len .. total], ' ');
    }

    pub fn putChar(*_, ch: u8) {
        if (_.cursor_col >= _.cols) {
            _.cursor_col = 0;
            _.lineFeed();
        }
        const pos = @as(usize, _.cursor_row) * @as(usize, _.cols) + @as(usize, _.cursor_col);
        if (pos < _.cells.len) {
            _.cells[pos] = ch;
        }
        _.cursor_col += 1;
    }

    pub fn lineFeed(*_) {
        if (_.cursor_row + 1 >= _.rows) {
            _.scrollUp();
        } else {
            _.cursor_row += 1;
        }
    }

    pub fn applyEvent(*_, allocator: std.mem.Allocator, ev: VtEvent): !void {
        switch (ev) {
            .print_char => |c| _.putChar(c),
            .newline => _.lineFeed(),
            .carriage_return => {
                _.cursor_col = 0;
            },
            .backspace => {
                if (_.cursor_col > 0) _.cursor_col -= 1;
            },
            .tab => {
                const next_tab = ((_.cursor_col / 8) + 1) * 8;
                _.cursor_col = if (next_tab < _.cols) next_tab else _.cols - 1;
            },
            .bell => {},
            .osc_title => |t| {
                if (old := _.window_title) unsafe { allocator.free(old); }
                _.window_title = try unsafe { allocator.dupe(u8, t) };
            },
            .csi_command => |cmd| {
                if (cmd.final_byte == 'H' or cmd.final_byte == 'f') {
                    const r = cmd.paramOr(0, 1);
                    const c = cmd.paramOr(1, 1);
                    _.cursor_row = if (r > 0 and r <= _.rows) r - 1 else 0;
                    _.cursor_col = if (c > 0 and c <= _.cols) c - 1 else 0;
                } else if (cmd.final_byte == 'J' and cmd.paramOr(0, 0) == 2) {
                    _.clear();
                }
            },
        }
    }

    pub fn rowSlice(row: u16): []const u8 {
        if (row >= _.rows) return "";
        const start = @as(usize, row) * @as(usize, _.cols);
        return std.mem.trimEnd(u8, _.cells[start .. start + @as(usize, _.cols)], " ");
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.cells); }
        if (t := _.window_title) unsafe { allocator.free(t); }
    }
}

/// Line-oriented PTY output transcript recorder (strips ANSI escapes and stores lines).
pub struct PtyTranscript {
    pub lines: std.ArrayList([]u8),
    pub current_line: std.ArrayList(u8),
    pub total_bytes: usize,

    pub static fn init(): PtyTranscript {
        return .{
            .lines = .empty,
            .current_line = .empty,
            .total_bytes = 0,
        };
    }

    pub fn pushBytes(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        _.total_bytes += data.len;
        for (b of data) {
            if (b == '\r') continue;
            if (b == '\n') {
                const finished = try _.current_line.toOwnedSlice(allocator);
                try _.lines.append(allocator, finished);
            } else {
                try _.current_line.append(allocator, b);
            }
        }
    }

    pub fn flush(*_, allocator: std.mem.Allocator): !void {
        if (_.current_line.items.len > 0) {
            const finished = try _.current_line.toOwnedSlice(allocator);
            try _.lines.append(allocator, finished);
        }
    }

    pub fn lineCount(): usize {
        return _.lines.items.len;
    }

    pub fn lineAt(index: usize): ([]const u8)? {
        if (index >= _.lines.items.len) return null;
        return _.lines.items[index];
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (l of _.lines.items) unsafe { allocator.free(l); }
        _.lines.deinit(allocator);
        _.current_line.deinit(allocator);
    }
}
