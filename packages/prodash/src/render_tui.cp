// TUI cell buffer, geometry, color/style, options, and event engine (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration } from "./time.cp";
import { MessageLevel, LogMessage } from "./messages.cp";
import { Throughput } from "./throughput.cp";
import { TreeRoot, SnapshotItem } from "./tree.cp";

/// Terminal foreground/background color palette for TUI cells.
pub enum TuiColor {
    Reset,
    Black,
    Red,
    Green,
    Yellow,
    Blue,
    Magenta,
    Cyan,
    White,
    BrightBlack,
    BrightRed,
    BrightGreen,
    BrightYellow,
    BrightBlue,
    BrightMagenta,
    BrightCyan,
    BrightWhite,
}

/// Visual attributes for a single TUI terminal cell.
pub struct CellStyle {
    pub fg: TuiColor,
    pub bg: TuiColor,
    pub bold: bool,
    pub dim: bool,
    pub reversed: bool,

    pub static fn default(): CellStyle {
        return CellStyle{
            fg: TuiColor.Reset,
            bg: TuiColor.Reset,
            bold: false,
            dim: false,
            reversed: false,
        };
    }

    pub static fn fgColor(fg: TuiColor): CellStyle {
        return CellStyle{
            fg: fg,
            bg: TuiColor.Reset,
            bold: false,
            dim: false,
            reversed: false,
        };
    }

    pub static fn boldFg(fg: TuiColor): CellStyle {
        return CellStyle{
            fg: fg,
            bg: TuiColor.Reset,
            bold: true,
            dim: false,
            reversed: false,
        };
    }

    pub fn withBg(bg: TuiColor): CellStyle {
        return CellStyle{ fg: _.fg, bg: bg, bold: _.bold, dim: _.dim, reversed: _.reversed };
    }

    pub fn withBold(enabled: bool): CellStyle {
        return CellStyle{ fg: _.fg, bg: _.bg, bold: enabled, dim: _.dim, reversed: _.reversed };
    }

    pub fn withDim(enabled: bool): CellStyle {
        return CellStyle{ fg: _.fg, bg: _.bg, bold: _.bold, dim: enabled, reversed: _.reversed };
    }

    pub fn withReversed(enabled: bool): CellStyle {
        return CellStyle{ fg: _.fg, bg: _.bg, bold: _.bold, dim: _.dim, reversed: enabled };
    }
}

/// Single character cell inside a `CellBuffer`.
pub struct Cell {
    pub ch: u8,
    pub style: CellStyle,

    pub static fn blank(): Cell {
        return Cell{ ch: ' ', style: CellStyle.default() };
    }

    pub static fn of(ch: u8, style: CellStyle): Cell {
        return Cell{ ch: ch, style: style };
    }
}

/// Rectangular viewport region inside a TUI screen.
pub struct Rect {
    pub x: u16,
    pub y: u16,
    pub width: u16,
    pub height: u16,

    pub static fn create(x: u16, y: u16, width: u16, height: u16): Rect {
        return Rect{ x: x, y: y, width: width, height: height };
    }

    pub fn right(): u16 {
        return _.x +| _.width;
    }

    pub fn bottom(): u16 {
        return _.y +| _.height;
    }

    pub fn area(): usize {
        return @as(usize, _.width) * @as(usize, _.height);
    }

    pub fn isEmpty(): bool {
        return _.width == 0 || _.height == 0;
    }

    pub fn inner(margin: u16): Rect {
        const dbl = margin *| 2;
        if (_.width <= dbl || _.height <= dbl) {
            return Rect.create(_.x, _.y, 0, 0);
        }
        return Rect.create(_.x + margin, _.y + margin, _.width - dbl, _.height - dbl);
    }

    pub fn splitVertical(top_height: u16): RectPair {
        const clamped = if (top_height > _.height) _.height else top_height;
        const top = Rect.create(_.x, _.y, _.width, clamped);
        const bot = Rect.create(_.x, _.y + clamped, _.width, _.height - clamped);
        return RectPair{ first: top, second: bot };
    }

    pub fn splitHorizontal(left_width: u16): RectPair {
        const clamped = if (left_width > _.width) _.width else left_width;
        const left_rect = Rect.create(_.x, _.y, clamped, _.height);
        const right_rect = Rect.create(_.x + clamped, _.y, _.width - clamped, _.height);
        return RectPair{ first: left_rect, second: right_rect };
    }
}

/// Pair of rectangles returned by `Rect.splitVertical` / `Rect.splitHorizontal`.
pub struct RectPair {
    pub first: Rect,
    pub second: Rect,
}

/// 2D character cell grid backing headless and terminal TUI rendering.
pub struct CellBuffer {
    pub width: u16,
    pub height: u16,
    pub cells: List<Cell>,

    pub static fn new(width: u16, height: u16): CellBuffer {
        let cells = List<Cell>.new();
        const total: usize = @as(usize, width) * @as(usize, height);
        for (i of 0..total) {
            * = i;
            cells.push(Cell.blank());
        }
        return CellBuffer{ width: width, height: height, cells: cells };
    }

    pub fn deinit(*_) {
        _.cells.deinit();
    }

    pub fn bounds(): Rect {
        return Rect.create(0, 0, _.width, _.height);
    }

    pub fn clear(*_) {
        for (i of 0.._.cells.len) {
            _.cells.ptr[i] = Cell.blank();
        }
    }

    pub fn resize(*_, new_width: u16, new_height: u16) {
        _.width = new_width;
        _.height = new_height;
        _.cells.clear();
        const total: usize = @as(usize, new_width) * @as(usize, new_height);
        for (i of 0..total) {
            * = i;
            _.cells.push(Cell.blank());
        }
    }

    pub fn setCell(*_, x: u16, y: u16, ch: u8, style: CellStyle) {
        if (x >= _.width || y >= _.height) return;
        const idx: usize = @as(usize, y) * @as(usize, _.width) + @as(usize, x);
        if (idx < _.cells.len) {
            _.cells.ptr[idx] = Cell.of(ch, style);
        }
    }

    pub fn getCell(x: u16, y: u16): Cell? {
        if (x >= _.width || y >= _.height) return null;
        const idx: usize = @as(usize, y) * @as(usize, _.width) + @as(usize, x);
        if (idx < _.cells.len) return _.cells.ptr[idx];
        return null;
    }

    /// Write ASCII text clipped to `max_width` starting at `(x, y)`.
    pub fn drawText(*_, x: u16, y: u16, text: []const u8, style: CellStyle, max_width: u16): u16 {
        if (y >= _.height || x >= _.width || max_width == 0) return 0;
        const avail: u16 = _.width - x;
        const limit: usize = @intCast(if (avail < max_width) avail else max_width);
        const n: usize = if (text.len < limit) text.len else limit;
        for (i of 0..n) {
            _.setCell(x + @as(u16, @intCast(i)), y, text[i], style);
        }
        return @intCast(n);
    }

    /// Fill a rectangle with `ch` and `style`.
    pub fn fillRect(*_, area: Rect, ch: u8, style: CellStyle) {
        const y_end = area.bottom();
        const x_end = area.right();
        let y = area.y;
        while (y < y_end && y < _.height) {
            let x = area.x;
            while (x < x_end && x < _.width) {
                _.setCell(x, y, ch, style);
                x += 1;
            }
            y += 1;
        }
    }

    /// Draw an ASCII box border around `area` with an optional title.
    pub fn drawBox(*_, area: Rect, title: []const u8, border_style: CellStyle, title_style: CellStyle) {
        if (area.width < 2 || area.height < 2) return;
        const x0 = area.x;
        const y0 = area.y;
        const x1 = area.x + area.width - 1;
        const y1 = area.y + area.height - 1;

        _.setCell(x0, y0, '+', border_style);
        _.setCell(x1, y0, '+', border_style);
        _.setCell(x0, y1, '+', border_style);
        _.setCell(x1, y1, '+', border_style);

        let x = x0 + 1;
        while (x < x1) {
            _.setCell(x, y0, '-', border_style);
            _.setCell(x, y1, '-', border_style);
            x += 1;
        }
        let y = y0 + 1;
        while (y < y1) {
            _.setCell(x0, y, '|', border_style);
            _.setCell(x1, y, '|', border_style);
            y += 1;
        }
        if (title.len > 0 && area.width > 4) {
            _.setCell(x0 + 1, y0, ' ', border_style);
            const drawn = _.drawText(x0 + 2, y0, title, title_style, area.width - 4);
            if (x0 + 2 + drawn < x1) {
                _.setCell(x0 + 2 + drawn, y0, ' ', border_style);
            }
        }
    }

    /// Render the cell buffer as plain newline-delimited lines into `out`.
    pub fn toPlainText(out: *List<u8>) {
        out.clear();
        for (y of 0.._.height) {
            for (x of 0.._.width) {
                const idx: usize = @as(usize, y) * @as(usize, _.width) + @as(usize, x);
                out.push(_.cells.ptr[idx].ch);
            }
            out.push('\n');
        }
    }

    /// Extract a single row `y` into `out`.
    pub fn copyRow(y: u16, out: *List<u8>) {
        out.clear();
        if (y >= _.height) return;
        for (x of 0.._.width) {
            const idx: usize = @as(usize, y) * @as(usize, _.width) + @as(usize, x);
            out.push(_.cells.ptr[idx].ch);
        }
    }
}

/// Configuration options for the interactive TUI dashboard (mirrors `render::tui::Options`).
pub struct TuiOptions {
    pub title: []const u8,
    pub frames_per_second: f32,
    pub stop_if_progress_missing: bool,
    pub throughput: bool,
    pub recompute_column_width_every_nth_frame: usize,
    pub hide_info_messages: bool,
    pub initial_window_width: u16,
    pub initial_window_height: u16,

    pub static fn default(): TuiOptions {
        return TuiOptions{
            title: "Prodash",
            frames_per_second: 10.0,
            stop_if_progress_missing: false,
            throughput: true,
            recompute_column_width_every_nth_frame: 10,
            hide_info_messages: false,
            initial_window_width: 100,
            initial_window_height: 30,
        };
    }

    pub fn withTitle(title: []const u8): TuiOptions {
        return TuiOptions{
            title: title,
            frames_per_second: _.frames_per_second,
            stop_if_progress_missing: _.stop_if_progress_missing,
            throughput: _.throughput,
            recompute_column_width_every_nth_frame: _.recompute_column_width_every_nth_frame,
            hide_info_messages: _.hide_info_messages,
            initial_window_width: _.initial_window_width,
            initial_window_height: _.initial_window_height,
        };
    }

    pub fn withSize(width: u16, height: u16): TuiOptions {
        return TuiOptions{
            title: _.title,
            frames_per_second: _.frames_per_second,
            stop_if_progress_missing: _.stop_if_progress_missing,
            throughput: _.throughput,
            recompute_column_width_every_nth_frame: _.recompute_column_width_every_nth_frame,
            hide_info_messages: _.hide_info_messages,
            initial_window_width: width,
            initial_window_height: height,
        };
    }
}

/// Interactive input/lifecycle events accepted by the TUI engine (mirrors `render::tui::Event`).
pub enum TuiEventKind {
    Tick,
    Resize,
    ScrollUp,
    ScrollDown,
    PageUp,
    PageDown,
    ToggleMessages,
    ToggleHelp,
    TogglePause,
    ToggleHideInfo,
    SetTitle,
    Quit,
}

/// Event payload dispatched to `TuiState.handleEvent`.
pub struct TuiEvent {
    pub kind: TuiEventKind,
    pub width: u16,
    pub height: u16,
    pub title: []const u8,

    pub static fn simple(kind: TuiEventKind): TuiEvent {
        return TuiEvent{ kind: kind, width: 0, height: 0, title: "" };
    }

    pub static fn resize(width: u16, height: u16): TuiEvent {
        return TuiEvent{ kind: TuiEventKind.Resize, width: width, height: height, title: "" };
    }

    pub static fn setTitle(title: []const u8): TuiEvent {
        return TuiEvent{ kind: TuiEventKind.SetTitle, width: 0, height: 0, title: title };
    }
}

/// Interactive state maintained across TUI frames.
pub struct TuiState {
    pub title: []const u8,
    pub frame_count: usize,
    pub progress_scroll: usize,
    pub message_scroll: usize,
    pub show_messages: bool,
    pub show_help: bool,
    pub paused: bool,
    pub hide_info_messages: bool,
    pub should_quit: bool,
    pub throughput: Throughput,

    pub static fn fromOptions(opts: TuiOptions): TuiState {
        return TuiState{
            title: opts.title,
            frame_count: 0,
            progress_scroll: 0,
            message_scroll: 0,
            show_messages: true,
            show_help: false,
            paused: false,
            hide_info_messages: opts.hide_info_messages,
            should_quit: false,
            throughput: Throughput.new(),
        };
    }

    pub fn deinit(*_) {
        _.throughput.deinit();
    }

    /// Process a TUI event and update viewport/scroll/toggle flags.
    pub fn handleEvent(*_, ev: TuiEvent, buffer: *CellBuffer) {
        if (ev.kind == TuiEventKind.Quit) {
            _.should_quit = true;
        } else if (ev.kind == TuiEventKind.Resize) {
            buffer.resize(ev.width, ev.height);
        } else if (ev.kind == TuiEventKind.ScrollUp) {
            if (_.progress_scroll > 0) _.progress_scroll -= 1;
        } else if (ev.kind == TuiEventKind.ScrollDown) {
            _.progress_scroll += 1;
        } else if (ev.kind == TuiEventKind.PageUp) {
            _.progress_scroll = if (_.progress_scroll >= 10) _.progress_scroll - 10 else 0;
        } else if (ev.kind == TuiEventKind.PageDown) {
            _.progress_scroll += 10;
        } else if (ev.kind == TuiEventKind.ToggleMessages) {
            _.show_messages = !_.show_messages;
        } else if (ev.kind == TuiEventKind.ToggleHelp) {
            _.show_help = !_.show_help;
        } else if (ev.kind == TuiEventKind.TogglePause) {
            _.paused = !_.paused;
        } else if (ev.kind == TuiEventKind.ToggleHideInfo) {
            _.hide_info_messages = !_.hide_info_messages;
        } else if (ev.kind == TuiEventKind.SetTitle) {
            _.title = ev.title;
        }
    }
}
