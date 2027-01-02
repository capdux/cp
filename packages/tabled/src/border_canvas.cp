// 2D Unicode & ANSI-aware `BorderCanvas` for composing boxes, lines, auto-merged
// box-drawing junctions, clipped text regions, and overlaid table widgets.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import {
    ANSI_RESET,
    AlignmentHorizontal,
    getCharWidth,
    getLineWidth,
    scanAnsiSequence,
} from "../../papergrid/src/index.cp";
import { Color } from "./color.cp";
import { BoxFamily } from "./style_extended.cp";
import { decodeUtf8At } from "./util.cp";

/// A single cell in a `BorderCanvas`.
pub struct CanvasCell {
    pub ch: u21 = ' ',
    pub color: Color? = null,
    pub is_continuation: bool = false,

    pub static fn blank(): CanvasCell {
        return CanvasCell {};
    }
}

/// 2D character + ANSI color canvas with automatic box-drawing line merging and blitting.
pub struct BorderCanvas {
    pub width: usize,
    pub height: usize,
    pub cells: ManagedVec<CanvasCell>,

    /// Allocates a `width x height` blank canvas.
    pub static fn init(alloc: std.mem.Allocator, width: usize, height: usize): !BorderCanvas {
        let cv = BorderCanvas {
            .width = width,
            .height = height,
            .cells = ManagedVec<CanvasCell>.init(alloc),
        };
        errdefer cv.deinit(alloc);
        const total = width * height;
        try cv.cells.reserve(total);
        let i: usize = 0;
        while (i < total) {
            defer i += 1;
            try cv.cells.push(CanvasCell.blank());
        }
        return cv;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.cells.deinit();
    }

    pub fn inBounds(x: usize, y: usize): bool {
        return x < _.width && y < _.height;
    }

    pub fn get(x: usize, y: usize): CanvasCell {
        if (!_.inBounds(x, y)) return CanvasCell.blank();
        return _.cells.items[y * _.width + x];
    }

    /// Sets a single codepoint and optional color at `(x, y)`.
    pub fn put(*_, x: usize, y: usize, ch: u21, clr: Color?) {
        if (!_.inBounds(x, y)) return;
        const cw = getCharWidth(ch);
        _.cells.items[y * _.width + x] = CanvasCell {
            .ch = ch,
            .color = clr,
            .is_continuation = false,
        };
        if (cw == 2 && x + 1 < _.width) {
            _.cells.items[y * _.width + x + 1] = CanvasCell {
                .ch = ' ',
                .color = clr,
                .is_continuation = true,
            };
        }
    }

    /// Fills a rectangular region `[x..x+w) x [y..y+h)` with `ch` and `clr`.
    pub fn fillRect(*_, x: usize, y: usize, w: usize, h: usize, ch: u21, clr: Color?) {
        let dy: usize = 0;
        while (dy < h) {
            defer dy += 1;
            let dx: usize = 0;
            while (dx < w) {
                defer dx += 1;
                _.put(x + dx, y + dy, ch, clr);
            }
        }
    }

    /// Draws a horizontal line of length `len` starting at `(x, y)` using `family`,
    /// automatically merging with existing box-drawing glyphs.
    pub fn drawHLine(*_, x: usize, y: usize, len: usize, family: BoxFamily, clr: Color?) {
        let i: usize = 0;
        while (i < len) {
            defer i += 1;
            const px = x + i;
            if (!_.inBounds(px, y)) break;
            const cur = _.get(px, y).ch;
            const merged = mergeBoxGlyph(cur, family, false, i + 1 < len, false, i > 0);
            _.put(px, y, merged, clr);
        }
    }

    /// Draws a vertical line of length `len` starting at `(x, y)` using `family`,
    /// automatically merging with existing box-drawing glyphs.
    pub fn drawVLine(*_, x: usize, y: usize, len: usize, family: BoxFamily, clr: Color?) {
        let i: usize = 0;
        while (i < len) {
            defer i += 1;
            const py = y + i;
            if (!_.inBounds(x, py)) break;
            const cur = _.get(x, py).ch;
            const merged = mergeBoxGlyph(cur, family, i > 0, false, i + 1 < len, false);
            _.put(x, py, merged, clr);
        }
    }

    /// Draws a bordered box `[x..x+w) x [y..y+h)` using `family` and optional `clr`.
    pub fn drawBox(*_, x: usize, y: usize, w: usize, h: usize, family: BoxFamily, clr: Color?) {
        if (w < 2 || h < 2) return;
        _.drawHLine(x, y, w, family, clr);
        _.drawHLine(x, y + h - 1, w, family, clr);
        _.drawVLine(x, y, h, family, clr);
        _.drawVLine(x + w - 1, y, h, family, clr);
    }

    /// Writes a single-line UTF-8 string starting at `(x, y)`, clipped to `max_w` columns.
    pub fn drawText(*_, x: usize, y: usize, text: []const u8, max_w: usize, clr: Color?) {
        if (y >= _.height || x >= _.width) return;
        let i: usize = 0;
        let cx: usize = 0;
        while (i < text.len && cx < max_w && x + cx < _.width) {
            if (text[i] == 0x1b) {
                const seq = scanAnsiSequence(text, i);
                if (seq > 0) {
                    i += seq;
                    continue;
                }
            }
            const decoded = decodeUtf8At(text, i);
            if (decoded.len == 0) break;
            i += decoded.len;
            const cw = getCharWidth(decoded.cp);
            if (cx + cw > max_w || x + cx + cw > _.width) break;
            _.put(x + cx, y, decoded.cp, clr);
            cx += if (cw == 0) 1 else cw;
        }
    }

    /// Writes aligned text inside the horizontal span `[x..x+span_w)` on row `y`.
    pub fn drawAlignedText(
        *_,
        x: usize,
        y: usize,
        span_w: usize,
        text: []const u8,
        align_h: AlignmentHorizontal,
        clr: Color?,
    ) {
        const tw = getLineWidth(text);
        const rem = if (span_w > tw) span_w - tw else 0;
        const offset: usize = switch (align_h) {
            .Left => 0,
            .Right => rem,
            .Center => rem / 2,
        };
        _.drawText(x + offset, y, text, span_w - offset, clr);
    }

    /// Blits a multi-line rendered text block onto this canvas at `(dst_x, dst_y)`.
    pub fn blitBlock(*_, dst_x: usize, dst_y: usize, block: []const u8, clr: Color?) {
        let it = std.mem.splitScalar(u8, block, '\n');
        let dy: usize = 0;
        while (ln := it.next()) {
            if (dst_y + dy >= _.height) break;
            const avail = if (_.width > dst_x) _.width - dst_x else 0;
            _.drawText(dst_x, dst_y + dy, ln, avail, clr);
            dy += 1;
        }
    }

    /// Overlays another `BorderCanvas` onto this canvas at `(dst_x, dst_y)`.
    /// If `transparent_spaces` is true, blank space cells in `src` do not overwrite existing cells.
    pub fn blitCanvas(*_, dst_x: usize, dst_y: usize, src: *const BorderCanvas, transparent_spaces: bool) {
        let sy: usize = 0;
        while (sy < src.height) {
            defer sy += 1;
            let sx: usize = 0;
            while (sx < src.width) {
                defer sx += 1;
                const cell = src.get(sx, sy);
                if (cell.is_continuation) continue;
                if (transparent_spaces && cell.ch == ' ' && cell.color == null) continue;
                _.put(dst_x + sx, dst_y + sy, cell.ch, cell.color);
            }
        }
    }

    /// Renders this canvas into an owned UTF-8 string with minimal ANSI escape transitions.
    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);

        let y: usize = 0;
        while (y < _.height) {
            defer y += 1;
            if (y > 0) try out.appendByte('\n');

            let active_prefix: []const u8 = "";
            let x: usize = 0;
            while (x < _.width) {
                defer x += 1;
                const cell = _.get(x, y);
                if (cell.is_continuation) continue;

                const want_prefix: []const u8 = if (c := cell.color) c.getPrefix() else "";
                if (!std.mem.eql(u8, active_prefix, want_prefix)) {
                    if (active_prefix.len > 0) {
                        try out.appendSlice(ANSI_RESET);
                    }
                    if (want_prefix.len > 0) {
                        try out.appendSlice(want_prefix);
                    }
                    active_prefix = want_prefix;
                }
                try writeCharBuf(&out, cell.ch);
            }
            if (active_prefix.len > 0) {
                try out.appendSlice(ANSI_RESET);
            }
        }

        return try out.toOwnedSlice();
    }
}

fn writeCharBuf(out: *OwnedBytes, c: u21): !void {
    if (c < 0x80) {
        try out.appendByte(@intCast(c));
        return;
    }
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(c, &buf) catch {
        try out.appendSlice("\xef\xbf\xbd");
        return;
    };
    try out.appendSlice(buf[0..len]);
}

/// Decodes a box-drawing glyph into its 4-bit connectivity mask `(up=1, right=2, down=4, left=8)`.
pub fn glyphConnectivityMask(ch: u21): u4 {
    switch (ch) {
        '│', '┃', '║', '|' => return 5,
        '─', '━', '═', '-' => return 10,
        '┌', '┏', '╔', '╭' => return 6,
        '┐', '┓', '╗', '╮' => return 12,
        '└', '┗', '╚', '╰' => return 3,
        '┘', '┛', '╝', '╯' => return 9,
        '├', '┣', '╠' => return 7,
        '┤', '┫', '╣' => return 13,
        '┬', '┳', '╦' => return 14,
        '┴', '┻', '╩' => return 11,
        '┼', '╋', '╬', '+' => return 15,
        else => return 0,
    }
}

/// Merges an existing box-drawing glyph `existing` with new directional connections.
pub fn mergeBoxGlyph(existing: u21, family: BoxFamily, up: bool, right: bool, down: bool, left: bool): u21 {
    const cur = glyphConnectivityMask(existing);
    const u = ((cur & 1) != 0) || up;
    const r = ((cur & 2) != 0) || right;
    const d = ((cur & 4) != 0) || down;
    const l = ((cur & 8) != 0) || left;
    return family.glyphForMask(u, r, d, l);
}
