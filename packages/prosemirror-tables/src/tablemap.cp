import { Node } from "../../prosemirror-model/src/index.cp";
import { TableError, cellColspan, cellRowspan } from "./schema.cp";
const std = @import("std");

pub struct Rect {
    pub left: usize = 0,
    pub top: usize = 0,
    pub right: usize = 0,
    pub bottom: usize = 0,

    pub fn eq(other: Rect): bool {
        return _.left == other.left && _.top == other.top && _.right == other.right && _.bottom == other.bottom;
    }

    pub fn width(): usize {
        return if (_.right > _.left) _.right - _.left else 0;
    }

    pub fn height(): usize {
        return if (_.bottom > _.top) _.bottom - _.top else 0;
    }
}

pub enum ProblemKind {
    Collision,
    Missing,
    OverlongRowspan,
    ColWidthMismatch,
    ZeroSized,
}

pub struct Problem {
    pub kind: ProblemKind = ProblemKind.Missing,
    pub row: usize = 0,
    pub n: usize = 0,
    pub pos: usize = 0,
}

pub enum Direction {
    Horiz,
    Vert,
}

pub struct TableMap {
    pub width: usize = 0,
    pub height: usize = 0,
    pub map: []usize = [],
    pub problems: std.ArrayList(Problem) = std.ArrayList(Problem).empty,

    pub static fn compute(allocator: std.mem.Allocator, table: *const Node): !TableMap {
        if (!std.mem.eql(u8, table.type_name, "table")) {
            return TableError.NotATable;
        }
        const height = table.childCount();
        let problems = std.ArrayList(Problem).empty;
        errdefer problems.deinit(allocator);

        if (height == 0) {
            try problems.append(allocator, Problem{ kind: ProblemKind.ZeroSized });
            return TableMap{ width: 0, height: 0, map: [], problems: problems };
        }

        // Compute width as max across rows (accounting for colspans and rowspans)
        let row_widths = try allocator.alloc(usize, height);
        defer allocator.free(row_widths);
        for (i of 0..height) row_widths[@as(usize, @intCast(i))] = 0;

        let r: usize = 0;
        while (r < height) {
            const row = table.maybeChild(r).?;
            let c: usize = 0;
            while (c < row.childCount()) {
                const cell = row.maybeChild(c).?;
                const cs = cellColspan(cell);
                const rs = cellRowspan(cell);
                let dr: usize = 0;
                while (dr < rs && r + dr < height) {
                    row_widths[r + dr] += cs;
                    dr += 1;
                }
                c += 1;
            }
            r += 1;
        }

        let width: usize = 0;
        for (rw of row_widths) {
            if (rw > width) width = rw;
        }

        if (width == 0) {
            try problems.append(allocator, Problem{ kind: ProblemKind.ZeroSized });
            return TableMap{ width: 0, height: height, map: [], problems: problems };
        }

        const sentinel: usize = std.math.maxInt(usize);
        let grid = try allocator.alloc(usize, width * height);
        errdefer allocator.free(grid);
        for (i of 0..grid.len) grid[@as(usize, @intCast(i))] = sentinel;

        let map_pos: usize = 0;
        let row_pos: usize = 0;
        r = 0;
        while (r < height) {
            const row = table.maybeChild(r).?;
            map_pos = r * width;
            let cell_pos = row_pos + 1;
            let c: usize = 0;
            while (c < row.childCount()) {
                const cell = row.maybeChild(c).?;
                const cs = cellColspan(cell);
                const rs = cellRowspan(cell);

                while (map_pos < (r + 1) * width && grid[map_pos] != sentinel) {
                    map_pos += 1;
                }

                if (r + rs > height) {
                    try problems.append(allocator, Problem{
                        kind: ProblemKind.OverlongRowspan,
                        pos: cell_pos,
                        n: (r + rs) - height,
                        row: r,
                    });
                }

                let dr: usize = 0;
                while (dr < rs && r + dr < height) {
                    let dc: usize = 0;
                    while (dc < cs) {
                        const col_idx = (map_pos - r * width) + dc;
                        if (col_idx < width) {
                            const g_idx = (r + dr) * width + col_idx;
                            if (grid[g_idx] != sentinel) {
                                try problems.append(allocator, Problem{
                                    kind: ProblemKind.Collision,
                                    row: r + dr,
                                    pos: cell_pos,
                                    n: cs - dc,
                                });
                            } else {
                                grid[g_idx] = cell_pos;
                            }
                        }
                        dc += 1;
                    }
                    dr += 1;
                }

                map_pos += cs;
                cell_pos += cell.nodeSize();
                c += 1;
            }
            // Check for missing cells in row r
            let missing_count: usize = 0;
            let col_check: usize = 0;
            while (col_check < width) {
                if (grid[r * width + col_check] == sentinel) {
                    missing_count += 1;
                    grid[r * width + col_check] = 0;
                }
                col_check += 1;
            }
            if (missing_count > 0) {
                try problems.append(allocator, Problem{
                    kind: ProblemKind.Missing,
                    row: r,
                    n: missing_count,
                });
            }
            row_pos += row.nodeSize();
            r += 1;
        }

        return TableMap{
            width: width,
            height: height,
            map: grid,
            problems: problems,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.map.len > 0) allocator.free(_.map);
        _.problems.deinit(allocator);
        _.map = [];
        _.width = 0;
        _.height = 0;
    }

    pub fn hasProblems(): bool {
        return _.problems.items.len > 0;
    }

    pub fn findCell(pos: usize): !Rect {
        let i: usize = 0;
        while (i < _.map.len) {
            if (_.map[i] == pos) {
                const left = i % _.width;
                const top = i / _.width;
                let right = left + 1;
                let bottom = top + 1;
                while (right < _.width && _.map[top * _.width + right] == pos) {
                    right += 1;
                }
                while (bottom < _.height && _.map[bottom * _.width + left] == pos) {
                    bottom += 1;
                }
                return Rect{ left: left, top: top, right: right, bottom: bottom };
            }
            i += 1;
        }
        return TableError.InvalidCell;
    }

    pub fn colCount(pos: usize): !usize {
        let i: usize = 0;
        while (i < _.map.len) {
            if (_.map[i] == pos) return i % _.width;
            i += 1;
        }
        return TableError.InvalidCell;
    }

    pub fn nextCell(pos: usize, axis: Direction, dir: i32): usize? {
        const rect = _.findCell(pos) catch return null;
        if (axis == Direction.Horiz) {
            if (dir < 0) {
                if (rect.left == 0) return null;
                return _.map[rect.top * _.width + (rect.left - 1)];
            } else {
                if (rect.right >= _.width) return null;
                return _.map[rect.top * _.width + rect.right];
            }
        } else {
            if (dir < 0) {
                if (rect.top == 0) return null;
                return _.map[(rect.top - 1) * _.width + rect.left];
            } else {
                if (rect.bottom >= _.height) return null;
                return _.map[rect.bottom * _.width + rect.left];
            }
        }
    }

    pub fn rectBetween(a: usize, b: usize): !Rect {
        const ra = try _.findCell(a);
        const rb = try _.findCell(b);
        return Rect{
            left: if (ra.left < rb.left) ra.left else rb.left,
            right: if (ra.right > rb.right) ra.right else rb.right,
            top: if (ra.top < rb.top) ra.top else rb.top,
            bottom: if (ra.bottom > rb.bottom) ra.bottom else rb.bottom,
        };
    }

    pub fn cellsInRect(allocator: std.mem.Allocator, rect: Rect): ![]usize {
        let result = std.ArrayList(usize).empty;
        errdefer result.deinit(allocator);
        let r = rect.top;
        while (r < rect.bottom && r < _.height) {
            let c = rect.left;
            while (c < rect.right && c < _.width) {
                const pos = _.map[r * _.width + c];
                let seen = false;
                for (existing of result.items) {
                    if (existing == pos) {
                        seen = true;
                        break;
                    }
                }
                if (!seen) try result.append(allocator, pos);
                c += 1;
            }
            r += 1;
        }
        return try result.toOwnedSlice(allocator);
    }

    pub fn positionAt(row: usize, col: usize, table: *const Node): usize {
        let pos: usize = 0;
        let r: usize = 0;
        while (r < table.childCount()) {
            const row_node = table.maybeChild(r).?;
            if (r == row) {
                let index = pos + 1;
                const row_start = row * _.width;
                let c: usize = 0;
                while (c < col && c < _.width) {
                    const cell_pos = _.map[row_start + c];
                    if (cell_pos >= index) {
                        const rel = cell_pos - pos - 1;
                        let scan: usize = 0;
                        let ci: usize = 0;
                        while (ci < row_node.childCount()) {
                            const ch = row_node.maybeChild(ci).?;
                            if (scan == rel) {
                                index = cell_pos + ch.nodeSize();
                                break;
                            }
                            scan += ch.nodeSize();
                            ci += 1;
                        }
                    }
                    c += 1;
                }
                return index;
            }
            pos += row_node.nodeSize();
            r += 1;
        }
        return pos;
    }

    pub fn cellAt(row: usize, col: usize): usize? {
        if (row >= _.height || col >= _.width) return null;
        return _.map[row * _.width + col];
    }
}
