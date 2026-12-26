// Origin: _ref/orca/src/main/daemon/{terminal-host,sessions}/ (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/machine-link/vtSnapshot — Pure-CP Strict-RAII Headless VT100/ANSI Screen Model
// & Compact First-Screen Replay Snapshotter.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero var, zero manual heap allocs).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

// ============================================================================
// Constants & Errors
// ============================================================================

pub const VT_DEFAULT_COLS: u16 = 80;
pub const VT_DEFAULT_ROWS: u16 = 24;
pub const VT_MAX_COLS: u16 = 512;
pub const VT_MAX_ROWS: u16 = 256;
pub const VT_DEFAULT_SCROLLBACK: usize = 1000;

pub const VT_FLAG_BOLD: u8 = 0x01;
pub const VT_FLAG_ITALIC: u8 = 0x02;
pub const VT_FLAG_UNDERLINE: u8 = 0x04;
pub const VT_FLAG_INVERSE: u8 = 0x08;

pub const VT_COLOR_DEFAULT: u8 = 0;

const VT_CSI_BUF_MAX: usize = 64;
const VT_OSC_BUF_MAX: usize = 1024;
const VT_CSI_MAX_PARAMS: usize = 16;
const VT_REPLACEMENT_CP: u21 = 0xFFFD;

pub err VtError {
    OutOfMemory,
    InvalidDimensions,
}

// ============================================================================
// Compact Cell & Incremental Parser State
// ============================================================================

pub struct VtCell {
    pub cp: u21 = ' ',
    pub fg: u8 = 0,
    pub bg: u8 = 0,
    pub flags: u8 = 0,

    pub static fn blank(): VtCell {
        return VtCell{
            cp: ' ',
            fg: 0,
            bg: 0,
            flags: 0,
        };
    }

    pub fn isBlank(): bool {
        return _.cp == ' ' && _.fg == 0 && _.bg == 0 && _.flags == 0;
    }

    pub fn sameStyle(other: VtCell): bool {
        return _.fg == other.fg && _.bg == other.bg && _.flags == other.flags;
    }

    pub fn eql(other: VtCell): bool {
        return _.cp == other.cp && _.fg == other.fg && _.bg == other.bg && _.flags == other.flags;
    }
}

pub enum VtParserState {
    Ground,
    Escape,
    CsiParam,
    OscString,
    Utf8Collect,
}

// ============================================================================
// Pure Safe Helpers (UTF-8, Decimal Formatting, SGR Delta Emission)
// ============================================================================

fn appendUtf8(out: *OwnedBytes, cp: u21): void ! VtError {
    if (cp <= 0x7f) {
        out.appendByte(cp as u8) catch return VtError.OutOfMemory;
    } else if (cp <= 0x7ff) {
        let tmp: [2]u8 = [
            (0xc0 | ((cp >> 6) & 0x1f)) as u8,
            (0x80 | (cp & 0x3f)) as u8,
        ];
        out.appendSlice(tmp[0..2]) catch return VtError.OutOfMemory;
    } else if (cp <= 0xffff) {
        let tmp: [3]u8 = [
            (0xe0 | ((cp >> 12) & 0x0f)) as u8,
            (0x80 | ((cp >> 6) & 0x3f)) as u8,
            (0x80 | (cp & 0x3f)) as u8,
        ];
        out.appendSlice(tmp[0..3]) catch return VtError.OutOfMemory;
    } else {
        let tmp: [4]u8 = [
            (0xf0 | ((cp >> 18) & 0x07)) as u8,
            (0x80 | ((cp >> 12) & 0x3f)) as u8,
            (0x80 | ((cp >> 6) & 0x3f)) as u8,
            (0x80 | (cp & 0x3f)) as u8,
        ];
        out.appendSlice(tmp[0..4]) catch return VtError.OutOfMemory;
    }
}

fn appendDecimal(out: *OwnedBytes, num: u32): void ! VtError {
    let digits: [16]u8 = [0; 16];
    let count: usize = 0;
    let rem = num;
    if (rem == 0) {
        out.appendByte('0') catch return VtError.OutOfMemory;
        return;
    }
    while (rem > 0) {
        digits[count] = ('0' as u32 + (rem % 10)) as u8;
        rem /= 10;
        count += 1;
    }
    while (count > 0) {
        count -= 1;
        out.appendByte(digits[count]) catch return VtError.OutOfMemory;
    }
}

fn appendSgrCode(out: *OwnedBytes, first: *bool, code: u32): void ! VtError {
    if (!first.*) {
        out.appendByte(';') catch return VtError.OutOfMemory;
    }
    first.* = false;
    appendDecimal(out, code)?;
}

fn emitSgrDelta(
    out: *OwnedBytes,
    cur_fg: *u8,
    cur_bg: *u8,
    cur_flags: *u8,
    dst_fg: u8,
    dst_bg: u8,
    dst_flags: u8,
): void ! VtError {
    if (cur_fg.* == dst_fg && cur_bg.* == dst_bg && cur_flags.* == dst_flags) {
        return;
    }

    if (dst_fg == 0 && dst_bg == 0 && dst_flags == 0) {
        out.appendSlice("\x1b[0m") catch return VtError.OutOfMemory;
        cur_fg.* = 0;
        cur_bg.* = 0;
        cur_flags.* = 0;
        return;
    }

    out.appendSlice("\x1b[") catch return VtError.OutOfMemory;
    let first = true;

    const turned_off = cur_flags.* & (~dst_flags);
    const turned_on = dst_flags & (~cur_flags.*);

    if ((turned_off & VT_FLAG_BOLD) != 0) appendSgrCode(out, *first, 22)?;
    if ((turned_off & VT_FLAG_ITALIC) != 0) appendSgrCode(out, *first, 23)?;
    if ((turned_off & VT_FLAG_UNDERLINE) != 0) appendSgrCode(out, *first, 24)?;
    if ((turned_off & VT_FLAG_INVERSE) != 0) appendSgrCode(out, *first, 27)?;

    if ((turned_on & VT_FLAG_BOLD) != 0) appendSgrCode(out, *first, 1)?;
    if ((turned_on & VT_FLAG_ITALIC) != 0) appendSgrCode(out, *first, 3)?;
    if ((turned_on & VT_FLAG_UNDERLINE) != 0) appendSgrCode(out, *first, 4)?;
    if ((turned_on & VT_FLAG_INVERSE) != 0) appendSgrCode(out, *first, 7)?;

    if (cur_fg.* != dst_fg) {
        if (dst_fg == 0) {
            appendSgrCode(out, *first, 39)?;
        } else if (dst_fg <= 8) {
            appendSgrCode(out, *first, 29 + (dst_fg as u32))?;
        } else if (dst_fg <= 16) {
            appendSgrCode(out, *first, 81 + (dst_fg as u32))?;
        } else {
            appendSgrCode(out, *first, 38)?;
            appendSgrCode(out, *first, 5)?;
            appendSgrCode(out, *first, (dst_fg - 1) as u32)?;
        }
    }

    if (cur_bg.* != dst_bg) {
        if (dst_bg == 0) {
            appendSgrCode(out, *first, 49)?;
        } else if (dst_bg <= 8) {
            appendSgrCode(out, *first, 39 + (dst_bg as u32))?;
        } else if (dst_bg <= 16) {
            appendSgrCode(out, *first, 91 + (dst_bg as u32))?;
        } else {
            appendSgrCode(out, *first, 48)?;
            appendSgrCode(out, *first, 5)?;
            appendSgrCode(out, *first, (dst_bg - 1) as u32)?;
        }
    }

    out.appendByte('m') catch return VtError.OutOfMemory;
    cur_fg.* = dst_fg;
    cur_bg.* = dst_bg;
    cur_flags.* = dst_flags;
}

/// Appends at most `max_cols` UTF-8 codepoints from `line` so scrollback lines
/// never wrap into extra rows after a terminal shrink resize.
fn appendUtf8ClampedCols(out: *OwnedBytes, line: []const u8, max_cols: u16): void ! VtError {
    let i: usize = 0;
    let cols_written: u16 = 0;
    while (i < line.len && cols_written < max_cols) {
        const lead = line[i];
        let step: usize = 1;
        if (lead < 0x80) {
            step = 1;
        } else if ((lead & 0xe0) == 0xc0) {
            step = 2;
        } else if ((lead & 0xf0) == 0xe0) {
            step = 3;
        } else if ((lead & 0xf8) == 0xf0) {
            step = 4;
        } else {
            step = 1;
        }
        if (i + step > line.len) {
            step = line.len - i;
        }
        out.appendSlice(line[i .. i + step]) catch return VtError.OutOfMemory;
        i += step;
        cols_written += 1;
    }
}

fn quantizeRgbTo256Tag(r: u16, g: u16, b: u16): u8 {
    const cr: u16 = if (r > 255) 5 else (r * 5) / 255;
    const cg: u16 = if (g > 255) 5 else (g * 5) / 255;
    const cb: u16 = if (b > 255) 5 else (b * 5) / 255;
    const idx: u16 = 16 + 36 * cr + 6 * cg + cb;
    return (idx + 1) as u8;
}

fn fillBlankGrid(grid: *ManagedVec<VtCell>, total: usize): void ! VtError {
    grid.reserve(total) catch return VtError.OutOfMemory;
    let i: usize = 0;
    while (i < total) : (i += 1) {
        grid.appendAssumeCapacity(VtCell.blank());
    }
}

// ============================================================================
// Headless VT100 / ANSI Terminal Model (`VtScreenModel`)
// ============================================================================

pub struct VtScreenModel {
    alloc: std.mem.Allocator,
    primary_cells: ManagedVec<VtCell>,
    alt_cells: ManagedVec<VtCell>,
    scrollback: ManagedVec<OwnedStr>,
    max_scrollback_lines: usize = VT_DEFAULT_SCROLLBACK,
    scrollback_head: usize = 0,
    pub evicted_scrollback_lines: u64 = 0,

    pub cols: u16 = VT_DEFAULT_COLS,
    pub rows: u16 = VT_DEFAULT_ROWS,
    pub cursor_x: u16 = 0,
    pub cursor_y: u16 = 0,
    pub saved_x: u16 = 0,
    pub saved_y: u16 = 0,
    pub cursor_visible: bool = true,
    pub in_alt_screen: bool = false,
    pub title: OwnedStr,
    pub total_bytes_fed: u64 = 0,

    // Active pen style
    cur_fg: u8 = 0,
    cur_bg: u8 = 0,
    cur_flags: u8 = 0,
    wrap_pending: bool = false,

    // Primary screen cursor & style snapshot saved on `?1049h`
    primary_saved_x: u16 = 0,
    primary_saved_y: u16 = 0,
    primary_saved_fg: u8 = 0,
    primary_saved_bg: u8 = 0,
    primary_saved_flags: u8 = 0,

    // Incremental parser state
    pub parser_state: VtParserState = .Ground,
    csi_buf: [VT_CSI_BUF_MAX]u8 = [0; VT_CSI_BUF_MAX],
    csi_len: usize = 0,
    osc_buf: [VT_OSC_BUF_MAX]u8 = [0; VT_OSC_BUF_MAX],
    osc_len: usize = 0,
    osc_esc_seen: bool = false,
    esc_skip_charset: bool = false,

    // Multi-byte UTF-8 decoder state
    utf8_codepoint: u32 = 0,
    utf8_remaining: u8 = 0,
    utf8_min_cp: u32 = 0,

    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        cols: u16,
        rows: u16,
        max_scrollback: usize,
    ): VtScreenModel ! VtError {
        if (cols == 0 || rows == 0 || cols > VT_MAX_COLS || rows > VT_MAX_ROWS) {
            return VtError.InvalidDimensions;
        }
        const total = (cols as usize) * (rows as usize);

        let primary = ManagedVec<VtCell>.init(alloc);
        errdefer primary.deinit();
        fillBlankGrid(*primary, total)?;

        let alt = ManagedVec<VtCell>.init(alloc);
        errdefer alt.deinit();
        fillBlankGrid(*alt, total)?;

        return VtScreenModel{
            alloc: alloc,
            primary_cells: move primary,
            alt_cells: move alt,
            scrollback: ManagedVec<OwnedStr>.init(alloc),
            max_scrollback_lines: max_scrollback,
            scrollback_head: 0,
            evicted_scrollback_lines: 0,
            cols: cols,
            rows: rows,
            cursor_x: 0,
            cursor_y: 0,
            saved_x: 0,
            saved_y: 0,
            cursor_visible: true,
            in_alt_screen: false,
            title: OwnedStr.init(alloc),
            total_bytes_fed: 0,
            cur_fg: 0,
            cur_bg: 0,
            cur_flags: 0,
            wrap_pending: false,
            primary_saved_x: 0,
            primary_saved_y: 0,
            primary_saved_fg: 0,
            primary_saved_bg: 0,
            primary_saved_flags: 0,
            parser_state: .Ground,
            csi_buf: [0; VT_CSI_BUF_MAX],
            csi_len: 0,
            osc_buf: [0; VT_OSC_BUF_MAX],
            osc_len: 0,
            osc_esc_seen: false,
            esc_skip_charset: false,
            utf8_codepoint: 0,
            utf8_remaining: 0,
            utf8_min_cp: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.scrollback.length()) : (i += 1) {
                if (line := _.scrollback.atMut(i)) line.deinit();
            }
            _.scrollback.deinit();
            _.primary_cells.deinit();
            _.alt_cells.deinit();
            _.title.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    // ------------------------------------------------------------------------
    // Public Query Accessors
    // ------------------------------------------------------------------------

    pub fn scrollbackCount(): usize {
        return _.scrollback.length();
    }

    pub fn scrollbackLine(idx: usize): ([]const u8)? {
        const count = _.scrollback.length();
        if (idx >= count) return null;
        const phys = (_.scrollback_head + idx) % count;
        return _.scrollback.asSlice()[phys].asSlice();
    }

    pub fn windowTitle(): []const u8 {
        return _.title.asSlice();
    }

    pub fn isAltScreen(): bool {
        return _.in_alt_screen;
    }

    pub fn isCursorVisible(): bool {
        return _.cursor_visible;
    }

    pub fn cursorPos(): [2]u16 {
        return [_.cursor_x, _.cursor_y];
    }

    pub fn cellAt(col: u16, row: u16): VtCell? {
        if (col >= _.cols || row >= _.rows) return null;
        const idx = (row as usize) * (_.cols as usize) + (col as usize);
        const cells = if (_.in_alt_screen) _.alt_cells.asSlice() else _.primary_cells.asSlice();
        if (idx >= cells.len) return null;
        return cells[idx];
    }

    /// Exact active screen + metadata equality check (useful for round-trip verification).
    pub fn screenEquals(other: VtScreenModel): bool {
        if (_.cols != other.cols || _.rows != other.rows) return false;
        if (_.cursor_x != other.cursor_x || _.cursor_y != other.cursor_y) return false;
        if (_.cursor_visible != other.cursor_visible) return false;
        if (_.in_alt_screen != other.in_alt_screen) return false;
        if (!std.mem.eql(u8, _.title.asSlice(), other.title.asSlice())) return false;

        const a = if (_.in_alt_screen) _.alt_cells.asSlice() else _.primary_cells.asSlice();
        const b = if (other.in_alt_screen) other.alt_cells.asSlice() else other.primary_cells.asSlice();
        if (a.len != b.len) return false;

        let i: usize = 0;
        while (i < a.len) : (i += 1) {
            if (!a[i].eql(b[i])) return false;
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // Internal Grid Helpers
    // ------------------------------------------------------------------------

    fn activeGridMut(*_): []VtCell {
        return if (_.in_alt_screen) _.alt_cells.asMutSlice() else _.primary_cells.asMutSlice();
    }

    fn activeGridConst(): []const VtCell {
        return if (_.in_alt_screen) _.alt_cells.asSlice() else _.primary_cells.asSlice();
    }

    fn clearGridRange(*_, start_idx: usize, end_idx: usize) {
        let grid = _.activeGridMut();
        const capped_end = if (end_idx > grid.len) grid.len else end_idx;
        let i = start_idx;
        while (i < capped_end) : (i += 1) {
            grid[i] = VtCell.blank();
        }
    }

    fn clearAltGrid(*_) {
        let grid = _.alt_cells.asMutSlice();
        let i: usize = 0;
        while (i < grid.len) : (i += 1) {
            grid[i] = VtCell.blank();
        }
    }

    fn clearScrollback(*_) {
        let i: usize = 0;
        while (i < _.scrollback.length()) : (i += 1) {
            if (line := _.scrollback.atMut(i)) line.deinit();
        }
        _.scrollback.clear();
        _.scrollback_head = 0;
    }

    fn encodePrimaryRowTrimmed(out: *OwnedBytes, row: u16): void ! VtError {
        const grid = _.primary_cells.asSlice();
        const w = _.cols as usize;
        const base = (row as usize) * w;
        let end_col = w;
        while (end_col > 0 && grid[base + end_col - 1].cp == ' ') {
            end_col -= 1;
        }
        let c: usize = 0;
        while (c < end_col) : (c += 1) {
            appendUtf8(out, grid[base + c].cp)?;
        }
    }

    fn pushTopPrimaryRowToScrollback(*_): void ! VtError {
        if (_.max_scrollback_lines == 0) return;

        if (_.scrollback.length() < _.max_scrollback_lines) {
            _.scrollback.reserve(1) catch return VtError.OutOfMemory;
            let line = OwnedStr.init(_.alloc);
            errdefer line.deinit();
            _.encodePrimaryRowTrimmed(*line, 0)?;
            _.scrollback.appendAssumeCapacity(move line);
        } else {
            if (slot := _.scrollback.atMut(_.scrollback_head)) {
                slot.clearRetainingCapacity();
                _.encodePrimaryRowTrimmed(slot, 0)?;
                _.scrollback_head = (_.scrollback_head + 1) % _.max_scrollback_lines;
                _.evicted_scrollback_lines += 1;
            }
        }
    }

    fn scrollUpOne(*_): void ! VtError {
        if (!_.in_alt_screen) {
            _.pushTopPrimaryRowToScrollback()?;
        }

        const w = _.cols as usize;
        const h = _.rows as usize;
        let grid = _.activeGridMut();

        if (h > 1) {
            let r: usize = 0;
            while (r + 1 < h) : (r += 1) {
                const dst_base = r * w;
                const src_base = (r + 1) * w;
                let c: usize = 0;
                while (c < w) : (c += 1) {
                    grid[dst_base + c] = grid[src_base + c];
                }
            }
        }

        const last_base = (h - 1) * w;
        let c: usize = 0;
        while (c < w) : (c += 1) {
            grid[last_base + c] = VtCell.blank();
        }
    }

    fn lineFeed(*_): void ! VtError {
        if (_.cursor_y + 1 < _.rows) {
            _.cursor_y += 1;
        } else {
            _.scrollUpOne()?;
        }
    }

    fn putCodepoint(*_, cp: u21): void ! VtError {
        if (_.wrap_pending) {
            _.wrap_pending = false;
            _.cursor_x = 0;
            _.lineFeed()?;
        }

        const idx = (_.cursor_y as usize) * (_.cols as usize) + (_.cursor_x as usize);
        let grid = _.activeGridMut();
        if (idx < grid.len) {
            grid[idx] = VtCell{
                cp: cp,
                fg: _.cur_fg,
                bg: _.cur_bg,
                flags: _.cur_flags,
            };
        }

        if (_.cursor_x + 1 >= _.cols) {
            _.wrap_pending = true;
        } else {
            _.cursor_x += 1;
        }
    }

    // ------------------------------------------------------------------------
    // CSI / OSC / Mode Dispatch
    // ------------------------------------------------------------------------

    fn enterAltScreen(*_) {
        if (_.in_alt_screen) return;
        _.primary_saved_x = _.cursor_x;
        _.primary_saved_y = _.cursor_y;
        _.primary_saved_fg = _.cur_fg;
        _.primary_saved_bg = _.cur_bg;
        _.primary_saved_flags = _.cur_flags;
        _.clearAltGrid();
        _.in_alt_screen = true;
        _.cursor_x = 0;
        _.cursor_y = 0;
        _.wrap_pending = false;
    }

    fn leaveAltScreen(*_) {
        if (!_.in_alt_screen) return;
        _.in_alt_screen = false;
        _.cursor_x = if (_.primary_saved_x >= _.cols) _.cols - 1 else _.primary_saved_x;
        _.cursor_y = if (_.primary_saved_y >= _.rows) _.rows - 1 else _.primary_saved_y;
        _.cur_fg = _.primary_saved_fg;
        _.cur_bg = _.primary_saved_bg;
        _.cur_flags = _.primary_saved_flags;
        _.wrap_pending = false;
    }

    fn applySgr(*_, params: []const u16) {
        if (params.len == 0) {
            _.cur_fg = 0;
            _.cur_bg = 0;
            _.cur_flags = 0;
            return;
        }

        let i: usize = 0;
        while (i < params.len) : (i += 1) {
            const p = params[i];
            if (p == 0) {
                _.cur_fg = 0;
                _.cur_bg = 0;
                _.cur_flags = 0;
            } else if (p == 1) {
                _.cur_flags |= VT_FLAG_BOLD;
            } else if (p == 3) {
                _.cur_flags |= VT_FLAG_ITALIC;
            } else if (p == 4) {
                _.cur_flags |= VT_FLAG_UNDERLINE;
            } else if (p == 7) {
                _.cur_flags |= VT_FLAG_INVERSE;
            } else if (p == 22) {
                _.cur_flags &= ~VT_FLAG_BOLD;
            } else if (p == 23) {
                _.cur_flags &= ~VT_FLAG_ITALIC;
            } else if (p == 24) {
                _.cur_flags &= ~VT_FLAG_UNDERLINE;
            } else if (p == 27) {
                _.cur_flags &= ~VT_FLAG_INVERSE;
            } else if (p >= 30 && p <= 37) {
                _.cur_fg = (p - 30 + 1) as u8;
            } else if (p == 38) {
                if (i + 2 < params.len && params[i + 1] == 5) {
                    const c = params[i + 2];
                    _.cur_fg = if (c <= 254) (c + 1) as u8 else 255;
                    i += 2;
                } else if (i + 4 < params.len && params[i + 1] == 2) {
                    _.cur_fg = quantizeRgbTo256Tag(params[i + 2], params[i + 3], params[i + 4]);
                    i += 4;
                }
            } else if (p == 39) {
                _.cur_fg = 0;
            } else if (p >= 40 && p <= 47) {
                _.cur_bg = (p - 40 + 1) as u8;
            } else if (p == 48) {
                if (i + 2 < params.len && params[i + 1] == 5) {
                    const c = params[i + 2];
                    _.cur_bg = if (c <= 254) (c + 1) as u8 else 255;
                    i += 2;
                } else if (i + 4 < params.len && params[i + 1] == 2) {
                    _.cur_bg = quantizeRgbTo256Tag(params[i + 2], params[i + 3], params[i + 4]);
                    i += 4;
                }
            } else if (p == 49) {
                _.cur_bg = 0;
            } else if (p >= 90 && p <= 97) {
                _.cur_fg = (p - 90 + 9) as u8;
            } else if (p >= 100 && p <= 107) {
                _.cur_bg = (p - 100 + 9) as u8;
            }
        }
    }

    fn dispatchCsi(*_, final_byte: u8) {
        const raw = _.csi_buf[0.._.csi_len];
        let is_private = false;
        let start_pos: usize = 0;
        if (raw.len > 0 && (raw[0] == '?' || raw[0] == '>' || raw[0] == '=')) {
            is_private = raw[0] == '?';
            start_pos = 1;
            if (raw[0] != '?') {
                // Ignore secondary/private DA extensions such as `>0c`
                return;
            }
        }

        let params: [VT_CSI_MAX_PARAMS]u16 = [0; VT_CSI_MAX_PARAMS];
        let param_count: usize = 0;
        if (start_pos < raw.len) {
            let cur_num: u32 = 0;
            let has_digit = false;
            let i = start_pos;
            while (i < raw.len) : (i += 1) {
                const ch = raw[i];
                if (ch >= '0' && ch <= '9') {
                    cur_num = cur_num * 10 + ((ch - '0') as u32);
                    if (cur_num > 65535) cur_num = 65535;
                    has_digit = true;
                } else if (ch == ';') {
                    if (param_count < VT_CSI_MAX_PARAMS) {
                        params[param_count] = cur_num as u16;
                        param_count += 1;
                    }
                    cur_num = 0;
                    has_digit = false;
                }
            }
            if (param_count < VT_CSI_MAX_PARAMS) {
                params[param_count] = if (has_digit) cur_num as u16 else 0;
                param_count += 1;
            }
        }

        if (is_private) {
            if (final_byte == 'h' || final_byte == 'l') {
                const enable = final_byte == 'h';
                let k: usize = 0;
                while (k < param_count) : (k += 1) {
                    const mode = params[k];
                    if (mode == 1049 || mode == 1047 || mode == 47) {
                        if (enable) _.enterAltScreen() else _.leaveAltScreen();
                    } else if (mode == 25) {
                        _.cursor_visible = enable;
                    }
                }
            }
            return;
        }

        const p0: u16 = if (param_count > 0) params[0] else 0;
        const p1: u16 = if (param_count > 1) params[1] else 0;

        switch (final_byte) {
            'H', 'f' => {
                const row_1 = if (p0 == 0) 1 else p0;
                const col_1 = if (p1 == 0) 1 else p1;
                _.cursor_y = if (row_1 > _.rows) _.rows - 1 else row_1 - 1;
                _.cursor_x = if (col_1 > _.cols) _.cols - 1 else col_1 - 1;
                _.wrap_pending = false;
            },
            'A' => {
                const n = if (p0 == 0) 1 else p0;
                _.cursor_y = if (n >= _.cursor_y) 0 else _.cursor_y - n;
                _.wrap_pending = false;
            },
            'B' => {
                const n = if (p0 == 0) 1 else p0;
                const target = (_.cursor_y as u32) + (n as u32);
                _.cursor_y = if (target >= (_.rows as u32)) _.rows - 1 else target as u16;
                _.wrap_pending = false;
            },
            'C' => {
                const n = if (p0 == 0) 1 else p0;
                const target = (_.cursor_x as u32) + (n as u32);
                _.cursor_x = if (target >= (_.cols as u32)) _.cols - 1 else target as u16;
                _.wrap_pending = false;
            },
            'D' => {
                const n = if (p0 == 0) 1 else p0;
                _.cursor_x = if (n >= _.cursor_x) 0 else _.cursor_x - n;
                _.wrap_pending = false;
            },
            'G' => {
                const col_1 = if (p0 == 0) 1 else p0;
                _.cursor_x = if (col_1 > _.cols) _.cols - 1 else col_1 - 1;
                _.wrap_pending = false;
            },
            'd' => {
                const row_1 = if (p0 == 0) 1 else p0;
                _.cursor_y = if (row_1 > _.rows) _.rows - 1 else row_1 - 1;
                _.wrap_pending = false;
            },
            'J' => {
                const w = _.cols as usize;
                const total = w * (_.rows as usize);
                const cur_idx = (_.cursor_y as usize) * w + (_.cursor_x as usize);
                if (p0 == 0) {
                    _.clearGridRange(cur_idx, total);
                } else if (p0 == 1) {
                    _.clearGridRange(0, cur_idx + 1);
                } else if (p0 == 2) {
                    _.clearGridRange(0, total);
                } else if (p0 == 3) {
                    _.clearScrollback();
                }
            },
            'K' => {
                const w = _.cols as usize;
                const line_start = (_.cursor_y as usize) * w;
                const cur_idx = line_start + (_.cursor_x as usize);
                if (p0 == 0) {
                    _.clearGridRange(cur_idx, line_start + w);
                } else if (p0 == 1) {
                    _.clearGridRange(line_start, cur_idx + 1);
                } else if (p0 == 2) {
                    _.clearGridRange(line_start, line_start + w);
                }
            },
            'm' => {
                _.applySgr(params[0..param_count]);
            },
            's' => {
                _.saved_x = _.cursor_x;
                _.saved_y = _.cursor_y;
            },
            'u' => {
                _.cursor_x = if (_.saved_x >= _.cols) _.cols - 1 else _.saved_x;
                _.cursor_y = if (_.saved_y >= _.rows) _.rows - 1 else _.saved_y;
                _.wrap_pending = false;
            },
            else => {},
        }
    }

    fn dispatchOsc(*_): void ! VtError {
        const raw = _.osc_buf[0.._.osc_len];
        let sep_idx: usize = raw.len;
        let i: usize = 0;
        while (i < raw.len) : (i += 1) {
            if (raw[i] == ';') {
                sep_idx = i;
                break;
            }
        }
        if (sep_idx >= raw.len) return;

        const code = raw[0..sep_idx];
        if (std.mem.eql(u8, code, "0") || std.mem.eql(u8, code, "2")) {
            const payload = raw[sep_idx + 1 .. raw.len];
            _.title.clearRetainingCapacity();
            if (payload.len > 0) {
                _.title.appendSlice(payload) catch return VtError.OutOfMemory;
            }
        }
    }

    fn resetFull(*_) {
        _.in_alt_screen = false;
        const total = (_.cols as usize) * (_.rows as usize);
        _.clearGridRange(0, total);
        _.clearAltGrid();
        _.cursor_x = 0;
        _.cursor_y = 0;
        _.saved_x = 0;
        _.saved_y = 0;
        _.primary_saved_x = 0;
        _.primary_saved_y = 0;
        _.cursor_visible = true;
        _.cur_fg = 0;
        _.cur_bg = 0;
        _.cur_flags = 0;
        _.primary_saved_fg = 0;
        _.primary_saved_bg = 0;
        _.primary_saved_flags = 0;
        _.wrap_pending = false;
    }

    // ------------------------------------------------------------------------
    // Byte-by-Byte Incremental State Machine
    // ------------------------------------------------------------------------

    fn processGroundByte(*_, b: u8): void ! VtError {
        if (b == 0x1b) {
            _.parser_state = .Escape;
            _.esc_skip_charset = false;
            return;
        }
        if (b == '\r') {
            _.cursor_x = 0;
            _.wrap_pending = false;
            return;
        }
        if (b == '\n' || b == 0x0b || b == 0x0c) {
            _.wrap_pending = false;
            _.lineFeed()?;
            return;
        }
        if (b == '\t') {
            _.wrap_pending = false;
            const next_tab = ((_.cursor_x / 8) + 1) * 8;
            _.cursor_x = if (next_tab >= _.cols) _.cols - 1 else next_tab;
            return;
        }
        if (b == 0x08) {
            _.wrap_pending = false;
            if (_.cursor_x > 0) _.cursor_x -= 1;
            return;
        }
        if (b < 0x20 || b == 0x7f) {
            // Ignore non-printable C0 controls (NUL, BEL, etc.) & DEL
            return;
        }
        if (b < 0x80) {
            _.putCodepoint(b as u21)?;
            return;
        }

        // Start multi-byte UTF-8 sequence
        if (b >= 0xc2 && b <= 0xdf) {
            _.utf8_codepoint = (b & 0x1f) as u32;
            _.utf8_remaining = 1;
            _.utf8_min_cp = 0x80;
            _.parser_state = .Utf8Collect;
        } else if (b >= 0xe0 && b <= 0xef) {
            _.utf8_codepoint = (b & 0x0f) as u32;
            _.utf8_remaining = 2;
            _.utf8_min_cp = 0x800;
            _.parser_state = .Utf8Collect;
        } else if (b >= 0xf0 && b <= 0xf4) {
            _.utf8_codepoint = (b & 0x07) as u32;
            _.utf8_remaining = 3;
            _.utf8_min_cp = 0x10000;
            _.parser_state = .Utf8Collect;
        } else {
            _.putCodepoint(VT_REPLACEMENT_CP)?;
        }
    }

    fn processByte(*_, b: u8): void ! VtError {
        switch (_.parser_state) {
            .Ground => {
                _.processGroundByte(b)?;
            },
            .Escape => {
                if (_.esc_skip_charset) {
                    _.esc_skip_charset = false;
                    _.parser_state = .Ground;
                    return;
                }
                if (b == '[') {
                    _.csi_len = 0;
                    _.parser_state = .CsiParam;
                } else if (b == ']') {
                    _.osc_len = 0;
                    _.osc_esc_seen = false;
                    _.parser_state = .OscString;
                } else if (b == '(' || b == ')' || b == '*' || b == '+') {
                    _.esc_skip_charset = true;
                } else if (b == '7') {
                    _.saved_x = _.cursor_x;
                    _.saved_y = _.cursor_y;
                    _.parser_state = .Ground;
                } else if (b == '8') {
                    _.cursor_x = if (_.saved_x >= _.cols) _.cols - 1 else _.saved_x;
                    _.cursor_y = if (_.saved_y >= _.rows) _.rows - 1 else _.saved_y;
                    _.wrap_pending = false;
                    _.parser_state = .Ground;
                } else if (b == 'c') {
                    _.resetFull();
                    _.parser_state = .Ground;
                } else if (b == 0x1b) {
                    // Stay in Escape on repeated ESC
                } else {
                    _.parser_state = .Ground;
                }
            },
            .CsiParam => {
                if (b == 0x1b) {
                    _.csi_len = 0;
                    _.esc_skip_charset = false;
                    _.parser_state = .Escape;
                } else if (b == 0x18 || b == 0x1a) {
                    _.csi_len = 0;
                    _.parser_state = .Ground;
                } else if (b >= 0x40 && b <= 0x7e) {
                    _.dispatchCsi(b);
                    _.csi_len = 0;
                    _.parser_state = .Ground;
                } else if (b >= 0x20 && b <= 0x3f) {
                    if (_.csi_len < VT_CSI_BUF_MAX) {
                        _.csi_buf[_.csi_len] = b;
                        _.csi_len += 1;
                    }
                } else if (b == '\r') {
                    _.cursor_x = 0;
                    _.wrap_pending = false;
                } else if (b == '\n') {
                    _.wrap_pending = false;
                    _.lineFeed()?;
                } else if (b == 0x08) {
                    _.wrap_pending = false;
                    if (_.cursor_x > 0) _.cursor_x -= 1;
                }
            },
            .OscString => {
                if (_.osc_esc_seen) {
                    _.osc_esc_seen = false;
                    if (b == '\\') {
                        _.dispatchOsc()?;
                        _.osc_len = 0;
                        _.parser_state = .Ground;
                    } else {
                        _.osc_len = 0;
                        _.parser_state = .Escape;
                        _.processByte(b)?;
                    }
                } else if (b == 0x07) {
                    _.dispatchOsc()?;
                    _.osc_len = 0;
                    _.parser_state = .Ground;
                } else if (b == 0x1b) {
                    _.osc_esc_seen = true;
                } else if (b == 0x18 || b == 0x1a) {
                    _.osc_len = 0;
                    _.parser_state = .Ground;
                } else {
                    if (_.osc_len < VT_OSC_BUF_MAX) {
                        _.osc_buf[_.osc_len] = b;
                        _.osc_len += 1;
                    }
                }
            },
            .Utf8Collect => {
                if ((b & 0xc0) == 0x80) {
                    _.utf8_codepoint = (_.utf8_codepoint << 6) | ((b & 0x3f) as u32);
                    _.utf8_remaining -= 1;
                    if (_.utf8_remaining == 0) {
                        const cp = _.utf8_codepoint;
                        const valid = cp >= _.utf8_min_cp &&
                            cp <= 0x10FFFF &&
                            !(cp >= 0xD800 && cp <= 0xDFFF);
                        _.parser_state = .Ground;
                        _.putCodepoint(if (valid) cp as u21 else VT_REPLACEMENT_CP)?;
                    }
                } else {
                    // Truncated UTF-8 sequence: emit replacement and re-process byte in Ground
                    _.utf8_remaining = 0;
                    _.parser_state = .Ground;
                    _.putCodepoint(VT_REPLACEMENT_CP)?;
                    _.processGroundByte(b)?;
                }
            },
        }
    }

    /// Feeds arbitrary chunk-split VT100/ANSI/UTF-8 bytes into the headless model.
    pub fn feed(*_, data: []const u8): void ! VtError {
        let i: usize = 0;
        while (i < data.len) : (i += 1) {
            _.processByte(data[i])?;
        }
        _.total_bytes_fed += data.len as u64;
    }

    // ------------------------------------------------------------------------
    // Resize (Preserves Primary & Alt Grids Atomically)
    // ------------------------------------------------------------------------

    pub fn resize(*_, new_cols: u16, new_rows: u16): void ! VtError {
        if (new_cols == 0 || new_rows == 0 || new_cols > VT_MAX_COLS || new_rows > VT_MAX_ROWS) {
            return VtError.InvalidDimensions;
        }
        if (new_cols == _.cols && new_rows == _.rows) return;

        const new_total = (new_cols as usize) * (new_rows as usize);
        let new_primary = ManagedVec<VtCell>.init(_.alloc);
        errdefer new_primary.deinit();
        fillBlankGrid(*new_primary, new_total)?;

        let new_alt = ManagedVec<VtCell>.init(_.alloc);
        errdefer new_alt.deinit();
        fillBlankGrid(*new_alt, new_total)?;

        const copy_rows = if (_.rows < new_rows) _.rows as usize else new_rows as usize;
        const copy_cols = if (_.cols < new_cols) _.cols as usize else new_cols as usize;
        const old_w = _.cols as usize;
        const new_w = new_cols as usize;

        const old_p = _.primary_cells.asSlice();
        const old_a = _.alt_cells.asSlice();
        let dst_p = new_primary.asMutSlice();
        let dst_a = new_alt.asMutSlice();

        let r: usize = 0;
        while (r < copy_rows) : (r += 1) {
            let c: usize = 0;
            while (c < copy_cols) : (c += 1) {
                dst_p[r * new_w + c] = old_p[r * old_w + c];
                dst_a[r * new_w + c] = old_a[r * old_w + c];
            }
        }

        _.primary_cells.deinit();
        _.primary_cells = move new_primary;
        _.alt_cells.deinit();
        _.alt_cells = move new_alt;

        _.cols = new_cols;
        _.rows = new_rows;
        if (_.cursor_x >= new_cols) _.cursor_x = new_cols - 1;
        if (_.cursor_y >= new_rows) _.cursor_y = new_rows - 1;
        if (_.saved_x >= new_cols) _.saved_x = new_cols - 1;
        if (_.saved_y >= new_rows) _.saved_y = new_rows - 1;
        if (_.primary_saved_x >= new_cols) _.primary_saved_x = new_cols - 1;
        if (_.primary_saved_y >= new_rows) _.primary_saved_y = new_rows - 1;
        _.wrap_pending = false;
    }

    // ------------------------------------------------------------------------
    // Plain Text & Compact First-Screen Replay Snapshotters
    // ------------------------------------------------------------------------

    /// Extracts clean UTF-8 plain text of the active screen: trims trailing spaces
    /// per row and trailing completely-blank bottom rows for AI inspection & prompt detection.
    pub fn snapshotPlainText(alloc: std.mem.Allocator): OwnedBytes ! VtError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        const grid = _.activeGridConst();
        const w = _.cols as usize;
        const h = _.rows as usize;

        let last_non_empty_row: usize = 0;
        let has_any_text = false;
        let r: usize = 0;
        while (r < h) : (r += 1) {
            const base = r * w;
            let c: usize = 0;
            while (c < w) : (c += 1) {
                if (grid[base + c].cp != ' ') {
                    last_non_empty_row = r;
                    has_any_text = true;
                    break;
                }
            }
        }

        if (!has_any_text) return out;

        let row: usize = 0;
        while (row <= last_non_empty_row) : (row += 1) {
            const base = row * w;
            let end_col = w;
            while (end_col > 0 && grid[base + end_col - 1].cp == ' ') {
                end_col -= 1;
            }
            let c: usize = 0;
            while (c < end_col) : (c += 1) {
                appendUtf8(*out, grid[base + c].cp)?;
            }
            if (row < last_non_empty_row) {
                out.appendByte('\n') catch return VtError.OutOfMemory;
            }
        }
        return out;
    }

    /// Emits a minimal compact ANSI replay payload that deterministically restores:
    /// 1) clean terminal state & OSC title,
    /// 2) alternate-screen mode if active, OR up to `max_scrollback_tail` scrollback lines on primary screen,
    /// 3) active screen grid with minimal SGR delta transitions (omitting trailing default blank cells),
    /// 4) active pen SGR style, exact 1-based cursor position, and cursor visibility.
    pub fn serializeReplaySnapshot(
        alloc: std.mem.Allocator,
        max_scrollback_tail: usize,
    ): OwnedBytes ! VtError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        // 1. Reset style, hide cursor during paint, ensure primary screen, clear screen & scrollback, home cursor
        out.appendSlice("\x1b[0m\x1b[?25l\x1b[?1049l\x1b[2J\x1b[3J\x1b[H") catch return VtError.OutOfMemory;

        // 2. Restore window title if present
        if (_.title.length() > 0) {
            out.appendSlice("\x1b]2;") catch return VtError.OutOfMemory;
            out.appendSlice(_.title.asSlice()) catch return VtError.OutOfMemory;
            out.appendByte(0x07) catch return VtError.OutOfMemory;
        }

        // 3. Enter alt screen OR replay bounded scrollback tail on primary screen
        if (_.in_alt_screen) {
            out.appendSlice("\x1b[?1049h") catch return VtError.OutOfMemory;
        } else if (max_scrollback_tail > 0 && _.scrollback.length() > 0) {
            const sb_count = _.scrollback.length();
            const tail = if (max_scrollback_tail < sb_count) max_scrollback_tail else sb_count;
            const start_idx = sb_count - tail;
            let k: usize = 0;
            while (k < tail) : (k += 1) {
                if (line := _.scrollbackLine(start_idx + k)) {
                    appendUtf8ClampedCols(*out, line, _.cols)?;
                }
                out.appendSlice("\r\n") catch return VtError.OutOfMemory;
            }
        }

        // 4. Paint active screen rows with minimal SGR delta transitions
        const grid = _.activeGridConst();
        const w = _.cols as usize;
        const h = _.rows as usize;
        let emitted_fg: u8 = 0;
        let emitted_bg: u8 = 0;
        let emitted_flags: u8 = 0;

        let r: usize = 0;
        while (r < h) : (r += 1) {
            const base = r * w;
            let end_col = w;
            while (end_col > 0 && grid[base + end_col - 1].isBlank()) {
                end_col -= 1;
            }

            let c: usize = 0;
            while (c < end_col) : (c += 1) {
                const cell = grid[base + c];
                emitSgrDelta(
                    *out,
                    *emitted_fg,
                    *emitted_bg,
                    *emitted_flags,
                    cell.fg,
                    cell.bg,
                    cell.flags,
                )?;
                appendUtf8(*out, cell.cp)?;
            }

            if (r + 1 < h) {
                // Reset non-default background/inverse before CRLF for terminal portability
                if (emitted_bg != 0 || (emitted_flags & VT_FLAG_INVERSE) != 0) {
                    emitSgrDelta(*out, *emitted_fg, *emitted_bg, *emitted_flags, 0, 0, 0)?;
                }
                out.appendSlice("\r\n") catch return VtError.OutOfMemory;
            }
        }

        // 5. Restore active pen style for subsequent live output
        emitSgrDelta(
            *out,
            *emitted_fg,
            *emitted_bg,
            *emitted_flags,
            _.cur_fg,
            _.cur_bg,
            _.cur_flags,
        )?;

        // 6. Restore exact 1-based absolute cursor position
        out.appendSlice("\x1b[") catch return VtError.OutOfMemory;
        appendDecimal(*out, (_.cursor_y as u32) + 1)?;
        out.appendByte(';') catch return VtError.OutOfMemory;
        appendDecimal(*out, (_.cursor_x as u32) + 1)?;
        out.appendByte('H') catch return VtError.OutOfMemory;

        // 7. Restore cursor visibility (hidden during paint by step 1)
        if (_.cursor_visible) {
            out.appendSlice("\x1b[?25h") catch return VtError.OutOfMemory;
        }

        return out;
    }
}
