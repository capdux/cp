// TUI input parser, ANSI diff encoder, help overlay, and frame engine (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration } from "./time.cp";
import { TreeRoot } from "./tree.cp";
import { appendSlice, appendUint } from "./unit.cp";
import {
    TuiColor,
    CellStyle,
    Cell,
    Rect,
    CellBuffer,
    TuiOptions,
    TuiEvent,
    TuiEventKind,
    TuiState,
} from "./render_tui.cp";
import { TuiRenderer } from "./render_tui_draw.cp";

/// Map a `TuiColor` to its ANSI SGR foreground code string.
pub fn ansiFgCode(color: TuiColor): []const u8 {
    if (color == TuiColor.Black) return "30";
    if (color == TuiColor.Red) return "31";
    if (color == TuiColor.Green) return "32";
    if (color == TuiColor.Yellow) return "33";
    if (color == TuiColor.Blue) return "34";
    if (color == TuiColor.Magenta) return "35";
    if (color == TuiColor.Cyan) return "36";
    if (color == TuiColor.White) return "37";
    if (color == TuiColor.BrightBlack) return "90";
    if (color == TuiColor.BrightRed) return "91";
    if (color == TuiColor.BrightGreen) return "92";
    if (color == TuiColor.BrightYellow) return "93";
    if (color == TuiColor.BrightBlue) return "94";
    if (color == TuiColor.BrightMagenta) return "95";
    if (color == TuiColor.BrightCyan) return "96";
    if (color == TuiColor.BrightWhite) return "97";
    return "39";
}

/// Map a `TuiColor` to its ANSI SGR background code string.
pub fn ansiBgCode(color: TuiColor): []const u8 {
    if (color == TuiColor.Black) return "40";
    if (color == TuiColor.Red) return "41";
    if (color == TuiColor.Green) return "42";
    if (color == TuiColor.Yellow) return "43";
    if (color == TuiColor.Blue) return "44";
    if (color == TuiColor.Magenta) return "45";
    if (color == TuiColor.Cyan) return "46";
    if (color == TuiColor.White) return "47";
    if (color == TuiColor.BrightBlack) return "100";
    if (color == TuiColor.BrightRed) return "101";
    if (color == TuiColor.BrightGreen) return "102";
    if (color == TuiColor.BrightYellow) return "103";
    if (color == TuiColor.BrightBlue) return "104";
    if (color == TuiColor.BrightMagenta) return "105";
    if (color == TuiColor.BrightCyan) return "106";
    if (color == TuiColor.BrightWhite) return "107";
    return "49";
}

pub fn styleEql(a: CellStyle, b: CellStyle): bool {
    return a.fg == b.fg && a.bg == b.bg && a.bold == b.bold && a.dim == b.dim && a.reversed == b.reversed;
}

pub fn cellEql(a: Cell, b: Cell): bool {
    return a.ch == b.ch && styleEql(a.style, b.style);
}

/// Emit ANSI SGR escape sequence transitioning to `style`.
pub fn emitCellStyle(out: *List<u8>, style: CellStyle) {
    appendSlice(out, "\x1b[0;");
    if (style.bold) appendSlice(out, "1;");
    if (style.dim) appendSlice(out, "2;");
    if (style.reversed) appendSlice(out, "7;");
    appendSlice(out, ansiFgCode(style.fg));
    appendSlice(out, ";");
    appendSlice(out, ansiBgCode(style.bg));
    out.push('m');
}

/// Emit ANSI cursor positioning (`ESC [ row ; col H`, 1-based).
pub fn emitMoveCursor(out: *List<u8>, x: u16, y: u16) {
    appendSlice(out, "\x1b[");
    appendUint(out, @as(usize, y) + 1);
    out.push(';');
    appendUint(out, @as(usize, x) + 1);
    out.push('H');
}

/// Encodes differential updates between two `CellBuffer` frames into minimal ANSI output.
pub struct AnsiDiffEncoder {
    pub prev: CellBuffer,
    pub has_prev: bool,

    pub static fn new(width: u16, height: u16): AnsiDiffEncoder {
        return AnsiDiffEncoder{
            prev: CellBuffer.new(width, height),
            has_prev: false,
        };
    }

    pub fn deinit(*_) {
        _.prev.deinit();
    }

    /// Encode differences from `_.prev` to `current` into `out`, then snapshot `current`.
    pub fn encodeDiff(*_, current: *const CellBuffer, out: *List<u8>): usize {
        out.clear();
        const size_changed = !_.has_prev || _.prev.width != current.width || _.prev.height != current.height;
        if (size_changed) {
            _.prev.resize(current.width, current.height);
            appendSlice(out, "\x1b[2J");
        }

        let changed_cells: usize = 0;
        let last_style = CellStyle.default();
        let style_set = false;

        let y: u16 = 0;
        while (y < current.height) {
            let cursor_x: u16 = 0xffff;
            let x: u16 = 0;
            while (x < current.width) {
                const idx: usize = @as(usize, y) * @as(usize, current.width) + @as(usize, x);
                const cur_cell = current.cells.ptr[idx];
                const prev_cell = _.prev.cells.ptr[idx];
                if (!size_changed && cellEql(cur_cell, prev_cell)) {
                    x += 1;
                    continue;
                }
                if (cursor_x != x) {
                    emitMoveCursor(out, x, y);
                }
                if (!style_set || !styleEql(last_style, cur_cell.style)) {
                    emitCellStyle(out, cur_cell.style);
                    last_style = cur_cell.style;
                    style_set = true;
                }
                out.push(cur_cell.ch);
                _.prev.cells.ptr[idx] = cur_cell;
                cursor_x = x + 1;
                changed_cells += 1;
                x += 1;
            }
            y += 1;
        }
        if (style_set) {
            appendSlice(out, "\x1b[0m");
        }
        _.has_prev = true;
        return changed_cells;
    }
}

/// Parses raw keyboard / terminal escape byte sequences into `TuiEvent` values.
pub struct TuiInputParser {
    pub bytes_parsed: usize,

    pub static fn new(): TuiInputParser {
        return TuiInputParser{ bytes_parsed: 0 };
    }

    /// Parse a single key or ANSI escape sequence from `input`.
    pub fn parse(*_, input: []const u8): TuiEvent? {
        if (input.len == 0) return null;
        _.bytes_parsed += input.len;

        // Single-byte keys
        if (input.len == 1) {
            const b = input[0];
            if (b == 'q' || b == 'Q' || b == 0x03) return TuiEvent.simple(TuiEventKind.Quit);
            if (b == 'm' || b == 'M') return TuiEvent.simple(TuiEventKind.ToggleMessages);
            if (b == 'h' || b == 'H' || b == '?') return TuiEvent.simple(TuiEventKind.ToggleHelp);
            if (b == 'p' || b == 'P' || b == ' ') return TuiEvent.simple(TuiEventKind.TogglePause);
            if (b == 'i' || b == 'I') return TuiEvent.simple(TuiEventKind.ToggleHideInfo);
            if (b == 'k' || b == 'K') return TuiEvent.simple(TuiEventKind.ScrollUp);
            if (b == 'j' || b == 'J') return TuiEvent.simple(TuiEventKind.ScrollDown);
            return null;
        }

        // ANSI CSI sequences: ESC [ ...
        if (input.len >= 3 && input[0] == 0x1b && input[1] == '[') {
            if (input[2] == 'A') return TuiEvent.simple(TuiEventKind.ScrollUp);
            if (input[2] == 'B') return TuiEvent.simple(TuiEventKind.ScrollDown);
            if (input.len >= 4 && input[2] == '5' && input[3] == '~') return TuiEvent.simple(TuiEventKind.PageUp);
            if (input.len >= 4 && input[2] == '6' && input[3] == '~') return TuiEvent.simple(TuiEventKind.PageDown);
        }
        return null;
    }
}

/// Render a centered keyboard-shortcuts help overlay box onto `buffer`.
pub fn drawHelpOverlay(buffer: *CellBuffer) {
    if (buffer.width < 36 || buffer.height < 11) return;
    const box_w: u16 = 34;
    const box_h: u16 = 9;
    const x: u16 = (buffer.width - box_w) / 2;
    const y: u16 = (buffer.height - box_h) / 2;
    const area = Rect.create(x, y, box_w, box_h);
    const bg_style = CellStyle.fgColor(TuiColor.White).withBg(TuiColor.Blue);
    buffer.fillRect(area, ' ', bg_style);
    buffer.drawBox(area, "Help", CellStyle.boldFg(TuiColor.Yellow).withBg(TuiColor.Blue), CellStyle.boldFg(TuiColor.White).withBg(TuiColor.Blue));
    const inner = area.inner(1);
    * = buffer.drawText(inner.x, inner.y + 0, "q / Ctrl-C : Quit dashboard", bg_style, inner.width);
    * = buffer.drawText(inner.x, inner.y + 1, "Up / Down  : Scroll tasks", bg_style, inner.width);
    * = buffer.drawText(inner.x, inner.y + 2, "PgUp/PgDn  : Page scroll", bg_style, inner.width);
    * = buffer.drawText(inner.x, inner.y + 3, "m          : Toggle messages", bg_style, inner.width);
    * = buffer.drawText(inner.x, inner.y + 4, "i          : Hide/show INFO", bg_style, inner.width);
    * = buffer.drawText(inner.x, inner.y + 5, "p / Space  : Pause rendering", bg_style, inner.width);
    * = buffer.drawText(inner.x, inner.y + 6, "h / ?      : Toggle this help", bg_style, inner.width);
}

/// Complete interactive TUI engine combining `TuiRenderer`, `AnsiDiffEncoder`, and `TuiInputParser`.
pub struct TuiEngine {
    pub renderer: TuiRenderer,
    pub encoder: AnsiDiffEncoder,
    pub input_parser: TuiInputParser,

    pub static fn start(options: TuiOptions): TuiEngine {
        return TuiEngine{
            renderer: TuiRenderer.new(options),
            encoder: AnsiDiffEncoder.new(options.initial_window_width, options.initial_window_height),
            input_parser: TuiInputParser.new(),
        };
    }

    pub fn deinit(*_) {
        _.renderer.deinit();
        _.encoder.deinit();
    }

    pub fn feedInput(*_, raw_bytes: []const u8): bool {
        if (ev := _.input_parser.parse(raw_bytes)) {
            _.renderer.dispatch(ev);
            return true;
        }
        return false;
    }

    pub fn shouldQuit(): bool {
        return _.renderer.state.should_quit;
    }

    /// Render the next frame and emit minimal ANSI diff bytes into `ansi_out`.
    pub fn renderTick(*_, root: *TreeRoot, elapsed: Duration, ansi_out: *List<u8>): usize {
        _.renderer.drawAll(root, elapsed);
        if (_.renderer.state.show_help) {
            drawHelpOverlay(&_.renderer.buffer);
        }
        return _.encoder.encodeDiff(&_.renderer.buffer, ansi_out);
    }
}
