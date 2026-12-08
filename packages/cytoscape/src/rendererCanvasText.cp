// Cytoscape Headless Bitmap Text & Grid Background Rasterizer for RgbaCanvas
// Renders crisp 5x7 bitmap ASCII labels, background coordinate grids, and color legends onto RgbaCanvas
const std = @import("std");
import { RgbaCanvas } from "./rendererCanvasExtra.cp";
import { RgbaColor, lerpColor } from "./colors.cp";
import { Point } from "./math.cp";

/// Return 5x7 bitmap glyph rows (each row uses low 5 bits, MSB = left pixel) for basic ASCII characters.
fn glyph5x7(ch: u8): [7]u8 {
    const c = if (ch >= 'a' && ch <= 'z') ch - 32 else ch;
    switch (c) {
        '0' => return .{ 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E },
        '1' => return .{ 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E },
        '2' => return .{ 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F },
        '3' => return .{ 0x1F, 0x02, 0x04, 0x06, 0x01, 0x11, 0x0E },
        '4' => return .{ 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 },
        '5' => return .{ 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E },
        '6' => return .{ 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E },
        '7' => return .{ 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 },
        '8' => return .{ 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E },
        '9' => return .{ 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C },
        'A' => return .{ 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 },
        'B' => return .{ 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E },
        'C' => return .{ 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E },
        'D' => return .{ 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C },
        'E' => return .{ 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F },
        'F' => return .{ 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 },
        'G' => return .{ 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F },
        'H' => return .{ 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 },
        'I' => return .{ 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E },
        'J' => return .{ 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C },
        'K' => return .{ 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 },
        'L' => return .{ 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F },
        'M' => return .{ 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 },
        'N' => return .{ 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 },
        'O' => return .{ 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
        'P' => return .{ 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 },
        'Q' => return .{ 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D },
        'R' => return .{ 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 },
        'S' => return .{ 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E },
        'T' => return .{ 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 },
        'U' => return .{ 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
        'V' => return .{ 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 },
        'W' => return .{ 0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11 },
        'X' => return .{ 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 },
        'Y' => return .{ 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 },
        'Z' => return .{ 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F },
        '-' => return .{ 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 },
        '_' => return .{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F },
        '.' => return .{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C },
        ':' => return .{ 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 },
        else => return .{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },
    }
}

/// Draw crisp bitmap ASCII text onto an `RgbaCanvas` at top-left `(x, y)` with integer pixel `scale`.
pub fn drawBitmapText(canvas: *RgbaCanvas, x: i32, y: i32, text: []const u8, scale: u32, color: RgbaColor) {
    const s: i32 = @as(i32, @intCast(@max(scale, @as(u32, 1))));
    let cursorX = x;
    for (ch of text) {
        const rows = glyph5x7(ch);
        let r: usize = 0;
        while (r < 7) {
            let col: usize = 0;
            while (col < 5) {
                const bit: u8 = @as(u8, 1) << @as(u3, @intCast(4 - col));
                if ((rows[r] & bit) != 0) {
                    let sy: i32 = 0;
                    while (sy < s) {
                        let sx: i32 = 0;
                        while (sx < s) {
                            canvas.blendPixel(cursorX + @as(i32, @intCast(col)) * s + sx, y + @as(i32, @intCast(r)) * s + sy, color);
                            sx += 1;
                        }
                        sy += 1;
                    }
                }
                col += 1;
            }
            r += 1;
        }
        cursorX += 6 * s;
    }
}

/// Draw a subtle background coordinate grid onto an `RgbaCanvas`.
pub fn drawBackgroundGrid(canvas: *RgbaCanvas, spacingPx: i32, color: RgbaColor) {
    if (spacingPx <= 1) return;
    const w: i32 = @as(i32, @intCast(canvas.width));
    const h: i32 = @as(i32, @intCast(canvas.height));
    let x: i32 = 0;
    while (x < w) {
        let y: i32 = 0;
        while (y < h) {
            canvas.blendPixel(x, y, color);
            y += 1;
        }
        x += spacingPx;
    }
    let y: i32 = 0;
    while (y < h) {
        let x2: i32 = 0;
        while (x2 < w) {
            canvas.blendPixel(x2, y, color);
            x2 += 1;
        }
        y += spacingPx;
    }
}

/// Draw a horizontal linear gradient color-bar legend onto `canvas`.
pub fn drawColorBarLegend(canvas: *RgbaCanvas, x: i32, y: i32, w: i32, h: i32, cStart: RgbaColor, cEnd: RgbaColor) {
    if (w <= 0 || h <= 0) return;
    let dx: i32 = 0;
    while (dx < w) {
        const t = @as(f64, @floatFromInt(dx)) / @as(f64, @floatFromInt(@max(w - 1, @as(i32, 1))));
        const col = lerpColor(cStart, cEnd, t);
        let dy: i32 = 0;
        while (dy < h) {
            canvas.blendPixel(x + dx, y + dy, col);
            dy += 1;
        }
        dx += 1;
    }
}
