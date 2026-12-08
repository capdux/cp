const std = @import("std");
import { DomTree, DomRect, DOM_NONE } from "./dom";
import { Coords, ScrollMargin, ScrollDelta } from "./domcoords";

pub const LineBox = struct {
    pub lineIndex: usize,
    pub startPos: usize,
    pub endPos: usize,
    pub rect: DomRect,

    pub fn containsPos(pos: usize): bool {
        return pos >= _.startPos && pos <= _.endPos;
    }

    pub fn width(): f64 {
        return _.rect.width();
    }
};

pub const MultiLineLayout = struct {
    pub alloc: std.mem.Allocator,
    pub lines: std.ArrayListUnmanaged(LineBox),
    pub charWidthPx: f64,
    pub lineHeightPx: f64,
    pub maxLineWidthPx: f64,

    pub static fn init(alloc: std.mem.Allocator, charWidthPx: f64, lineHeightPx: f64, maxLineWidthPx: f64): MultiLineLayout {
        return MultiLineLayout{
            alloc: alloc,
            lines: std.ArrayListUnmanaged(LineBox).empty,
            charWidthPx: charWidthPx,
            lineHeightPx: lineHeightPx,
            maxLineWidthPx: maxLineWidthPx,
        };
    }

    pub fn deinit(*_) {
        _.lines.deinit(_.alloc);
    }

    /// Computes wrapped visual line boxes for `text` using soft-wrap at `maxLineWidthPx`
    /// and hard line breaks at `'\n'`.
    pub fn layoutText(*_, text: []const u8, originX: f64, originY: f64): !void {
        _.lines.clearRetainingCapacity();
        const maxChars = @max(@as(usize, 1), @as(usize, @intFromFloat(@floor(_.maxLineWidthPx / _.charWidthPx))));

        let lineIdx: usize = 0;
        let lineStart: usize = 0;
        let i: usize = 0;

        while (i <= text.len) {
            const atEnd = i == text.len;
            const atNewline = !atEnd && text[i] == '\n';
            const lineLen = i - lineStart;

            if (atEnd || atNewline || lineLen >= maxChars) {
                const y = originY + @as(f64, @floatFromInt(lineIdx)) * _.lineHeightPx;
                const w = @as(f64, @floatFromInt(lineLen)) * _.charWidthPx;
                try _.lines.append(_.alloc, LineBox{
                    lineIndex: lineIdx,
                    startPos: lineStart,
                    endPos: i,
                    rect: DomRect.init(originX, y, w, _.lineHeightPx),
                });
                lineIdx += 1;
                if (atEnd) break;
                if (atNewline) {
                    i += 1;
                    lineStart = i;
                } else {
                    lineStart = i;
                }
            } else {
                i += 1;
            }
        }
    }

    pub fn lineCount(): usize {
        return _.lines.items.len;
    }

    pub fn lineForPos(pos: usize): LineBox? {
        for (lb of _.lines.items) {
            if (lb.containsPos(pos)) return lb;
        }
        if (_.lines.items.len > 0) {
            return _.lines.items[_.lines.items.len - 1];
        }
        return null;
    }

    pub fn coordsForPos(pos: usize): Coords {
        if (lb := _.lineForPos(pos)) {
            const col = if (pos >= lb.startPos) pos - lb.startPos else 0;
            const x = lb.rect.left + @as(f64, @floatFromInt(col)) * _.charWidthPx;
            return Coords{
                left: x,
                right: x,
                top: lb.rect.top,
                bottom: lb.rect.bottom,
            };
        }
        return Coords{ left: 0.0, right: 0.0, top: 0.0, bottom: _.lineHeightPx };
    }

    pub fn posForCoords(x: f64, y: f64): usize {
        if (_.lines.items.len == 0) return 0;
        let bestIdx: usize = 0;
        let bestDy: f64 = 1e18;
        let i: usize = 0;
        while (i < _.lines.items.len) : (i += 1) {
            const lb = _.lines.items[i];
            const dy = if (y < lb.rect.top) (lb.rect.top - y) else if (y > lb.rect.bottom) (y - lb.rect.bottom) else 0.0;
            if (dy < bestDy) {
                bestDy = dy;
                bestIdx = i;
            }
        }
        const target = _.lines.items[bestIdx];
        const relX = @max(0.0, x - target.rect.left);
        const col = @as(usize, @intFromFloat(@round(relX / _.charWidthPx)));
        const maxCol = target.endPos - target.startPos;
        return target.startPos + @min(col, maxCol);
    }

    /// Moves vertically by `dir` (-1 = up, +1 = down) preserving `goalX` column.
    pub fn verticalMotionPos(currentPos: usize, dir: i32, goalXOpt: f64?): usize? {
        const curLineOpt = _.lineForPos(currentPos);
        if (curLineOpt == null) return null;
        const curLine = curLineOpt.?;

        if (dir < 0 && curLine.lineIndex == 0) return null;
        if (dir > 0 && curLine.lineIndex + 1 >= _.lines.items.len) return null;

        const nextIdx: usize = if (dir < 0) curLine.lineIndex - 1 else curLine.lineIndex + 1;
        const nextLine = _.lines.items[nextIdx];
        const goalX = goalXOpt ?? _.coordsForPos(currentPos).left;
        const relX = @max(0.0, goalX - nextLine.rect.left);
        const col = @as(usize, @intFromFloat(@round(relX / _.charWidthPx)));
        const maxCol = nextLine.endPos - nextLine.startPos;
        return nextLine.startPos + @min(col, maxCol);
    }
};

pub const ScrollContainer = struct {
    pub domId: u32,
    pub viewportRect: DomRect,
    pub scrollTop: f64,
    pub scrollLeft: f64,
    pub scrollWidth: f64,
    pub scrollHeight: f64,
};

/// Scrolls a chain of nested scroll containers so `targetRect` becomes visible.
pub fn scrollChainIntoView(
    containers: []ScrollContainer,
    targetRect: Coords,
    threshold: ScrollMargin,
    margin: ScrollMargin,
): ScrollDelta {
    let total = ScrollDelta{};
    let rect = Coords{
        left: targetRect.left,
        right: targetRect.right,
        top: targetRect.top,
        bottom: targetRect.bottom,
    };

    let ci: usize = 0;
    while (ci < containers.len) : (ci += 1) {
        let c = &containers[ci];
        const vTop = c.viewportRect.top + threshold.top;
        const vBottom = c.viewportRect.bottom - threshold.bottom;
        const vLeft = c.viewportRect.left + threshold.left;
        const vRight = c.viewportRect.right - threshold.right;

        let dy: f64 = 0.0;
        let dx: f64 = 0.0;

        if (rect.top < vTop) {
            dy = rect.top - (c.viewportRect.top + margin.top);
        } else if (rect.bottom > vBottom) {
            dy = rect.bottom - (c.viewportRect.bottom - margin.bottom);
        }

        if (rect.left < vLeft) {
            dx = rect.left - (c.viewportRect.left + margin.left);
        } else if (rect.right > vRight) {
            dx = rect.right - (c.viewportRect.right - margin.right);
        }

        const maxScrollY = @max(0.0, c.scrollHeight - c.viewportRect.height());
        const maxScrollX = @max(0.0, c.scrollWidth - c.viewportRect.width());

        if (@abs(dy) > 0.001) {
            const nextY = std.math.clamp(c.scrollTop + dy, 0.0, maxScrollY);
            const appliedY = nextY - c.scrollTop;
            c.scrollTop = nextY;
            rect.top -= appliedY;
            rect.bottom -= appliedY;
            total.deltaY += appliedY;
            total.scrolled = true;
        }
        if (@abs(dx) > 0.001) {
            const nextX = std.math.clamp(c.scrollLeft + dx, 0.0, maxScrollX);
            const appliedX = nextX - c.scrollLeft;
            c.scrollLeft = nextX;
            rect.left -= appliedX;
            rect.right -= appliedX;
            total.deltaX += appliedX;
            total.scrolled = true;
        }
    }

    return total;
}

pub fn rectOverlaps(a: DomRect, b: DomRect): bool {
    return a.left < b.right && a.right > b.left && a.top < b.bottom && a.bottom > b.top;
}

pub fn clampCoordsToRect(c: Coords, bounds: DomRect): Coords {
    return Coords{
        left: std.math.clamp(c.left, bounds.left, bounds.right),
        right: std.math.clamp(c.right, bounds.left, bounds.right),
        top: std.math.clamp(c.top, bounds.top, bounds.bottom),
        bottom: std.math.clamp(c.bottom, bounds.top, bounds.bottom),
    };
}

/// Detects whether a UTF-8 slice contains Arabic or Hebrew RTL codepoints.
pub fn containsRtlCodepoints(text: []const u8): bool {
    let i: usize = 0;
    while (i + 1 < text.len) : (i += 1) {
        const b0 = text[i];
        // Hebrew: U+0590..U+05FF (UTF-8 0xD6..0xD7), Arabic: U+0600..U+06FF (0xD8..0xDB)
        if (b0 >= 0xD6 && b0 <= 0xDB) {
            return true;
        }
    }
    return false;
}
