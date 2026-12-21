const std = @import("std");
import { Hierarchy } from "./node.cp";

pub const PHI: f64 = 1.618033988749895;

fn roundNode(h: *Hierarchy, idx: usize) {
    h.nodes.items[idx].x0 = @round(h.nodes.items[idx].x0);
    h.nodes.items[idx].y0 = @round(h.nodes.items[idx].y0);
    h.nodes.items[idx].x1 = @round(h.nodes.items[idx].x1);
    h.nodes.items[idx].y1 = @round(h.nodes.items[idx].y1);
}

pub fn treemapDice(h: *Hierarchy, parent_idx: usize, x0_in: f64, y0: f64, x1: f64, y1: f64) {
    const ch = h.nodes.items[parent_idx].children.items;
    const pval = h.nodes.items[parent_idx].value;
    const k = if (pval != 0.0) (x1 - x0_in) / pval else 0.0;
    let x0 = x0_in;
    for (i of 0..ch.len) {
        const c = ch[i];
        h.nodes.items[c].y0 = y0;
        h.nodes.items[c].y1 = y1;
        h.nodes.items[c].x0 = x0;
        x0 += h.nodes.items[c].value * k;
        h.nodes.items[c].x1 = x0;
    }
}

pub fn treemapSlice(h: *Hierarchy, parent_idx: usize, x0: f64, y0_in: f64, x1: f64, y1: f64) {
    const ch = h.nodes.items[parent_idx].children.items;
    const pval = h.nodes.items[parent_idx].value;
    const k = if (pval != 0.0) (y1 - y0_in) / pval else 0.0;
    let y0 = y0_in;
    for (i of 0..ch.len) {
        const c = ch[i];
        h.nodes.items[c].x0 = x0;
        h.nodes.items[c].x1 = x1;
        h.nodes.items[c].y0 = y0;
        y0 += h.nodes.items[c].value * k;
        h.nodes.items[c].y1 = y0;
    }
}

pub fn treemapSliceDice(h: *Hierarchy, parent_idx: usize, x0: f64, y0: f64, x1: f64, y1: f64) {
    if ((h.nodes.items[parent_idx].depth & 1) != 0) {
        treemapSlice(h, parent_idx, x0, y0, x1, y1);
    } else {
        treemapDice(h, parent_idx, x0, y0, x1, y1);
    }
}

fn partitionBinary(h: *Hierarchy, ch: []const usize, sums: []const f64, i: usize, j: usize, value: f64, x0: f64, y0: f64, x1: f64, y1: f64) {
    if (i >= j - 1) {
        const node = ch[i];
        h.nodes.items[node].x0 = x0;
        h.nodes.items[node].y0 = y0;
        h.nodes.items[node].x1 = x1;
        h.nodes.items[node].y1 = y1;
        return;
    }
    const value_offset = sums[i];
    const value_target = (value / 2.0) + value_offset;
    let k = i + 1;
    let hi = j - 1;
    while (k < hi) {
        const mid = (k + hi) >> 1;
        if (sums[mid] < value_target) {
            k = mid + 1;
        } else {
            hi = mid;
        }
    }
    if ((value_target - sums[k - 1]) < (sums[k] - value_target) && i + 1 < k) {
        k -= 1;
    }
    const value_left = sums[k] - value_offset;
    const value_right = value - value_left;

    if ((x1 - x0) > (y1 - y0)) {
        const xk = if (value != 0.0) (x0 * value_right + x1 * value_left) / value else x1;
        partitionBinary(h, ch, sums, i, k, value_left, x0, y0, xk, y1);
        partitionBinary(h, ch, sums, k, j, value_right, xk, y0, x1, y1);
    } else {
        const yk = if (value != 0.0) (y0 * value_right + y1 * value_left) / value else y1;
        partitionBinary(h, ch, sums, i, k, value_left, x0, y0, x1, yk);
        partitionBinary(h, ch, sums, k, j, value_right, x0, yk, x1, y1);
    }
}

pub fn treemapBinary(alloc: std.mem.Allocator, h: *Hierarchy, parent_idx: usize, x0: f64, y0: f64, x1: f64, y1: f64): !void {
    const ch = h.nodes.items[parent_idx].children.items;
    if (ch.len == 0) return;
    let sums = try unsafe { alloc.alloc(f64, ch.len + 1) };
    defer { unsafe { alloc.free(sums); } }
    sums[0] = 0.0;
    let sum: f64 = 0.0;
    for (i of 0..ch.len) {
        sum += h.nodes.items[ch[i]].value;
        sums[i + 1] = sum;
    }
    partitionBinary(h, ch, sums, 0, ch.len, h.nodes.items[parent_idx].value, x0, y0, x1, y1);
}

fn layoutRowSlice(h: *Hierarchy, ch: []const usize, start: usize, end: usize, row_val: f64, horizontal: bool, x0: f64, y0: f64, x1: f64, y1: f64) {
    if (horizontal) {
        const k = if (row_val != 0.0) (x1 - x0) / row_val else 0.0;
        let cur = x0;
        for (i of start..end) {
            const c = ch[i];
            h.nodes.items[c].y0 = y0;
            h.nodes.items[c].y1 = y1;
            h.nodes.items[c].x0 = cur;
            cur += h.nodes.items[c].value * k;
            h.nodes.items[c].x1 = cur;
        }
    } else {
        const k = if (row_val != 0.0) (y1 - y0) / row_val else 0.0;
        let cur = y0;
        for (i of start..end) {
            const c = ch[i];
            h.nodes.items[c].x0 = x0;
            h.nodes.items[c].x1 = x1;
            h.nodes.items[c].y0 = cur;
            cur += h.nodes.items[c].value * k;
            h.nodes.items[c].y1 = cur;
        }
    }
}

pub fn treemapSquarifyRatio(ratio: f64, h: *Hierarchy, parent_idx: usize, x0_in: f64, y0_in: f64, x1: f64, y1: f64) {
    const ch = h.nodes.items[parent_idx].children.items;
    const n = ch.len;
    let x0 = x0_in;
    let y0 = y0_in;
    let value = h.nodes.items[parent_idx].value;
    let idx0: usize = 0;

    while (idx0 < n) {
        const dx = x1 - x0;
        const dy = y1 - y0;
        let sum_value: f64 = 0.0;
        let idx1 = idx0;
        while (idx1 < n && sum_value == 0.0) {
            sum_value = h.nodes.items[ch[idx1]].value;
            idx1 += 1;
        }
        let min_value = sum_value;
        let max_value = sum_value;
        const alpha = if (value > 0.0) @max(dy / dx, dx / dy) / (value * ratio) else 0.0;
        let beta = sum_value * sum_value * alpha;
        let min_ratio = if (beta > 0.0) @max(max_value / beta, beta / min_value) else 0.0;

        while (idx1 < n) {
            const node_val = h.nodes.items[ch[idx1]].value;
            sum_value += node_val;
            if (node_val < min_value) min_value = node_val;
            if (node_val > max_value) max_value = node_val;
            beta = sum_value * sum_value * alpha;
            const new_ratio = if (beta > 0.0) @max(max_value / beta, beta / min_value) else 0.0;
            if (new_ratio > min_ratio) {
                sum_value -= node_val;
                break;
            }
            min_ratio = new_ratio;
            idx1 += 1;
        }

        if (dx < dy) {
            const ny = if (value != 0.0) y0 + dy * sum_value / value else y1;
            layoutRowSlice(h, ch, idx0, idx1, sum_value, true, x0, y0, x1, ny);
            y0 = ny;
        } else {
            const nx = if (value != 0.0) x0 + dx * sum_value / value else x1;
            layoutRowSlice(h, ch, idx0, idx1, sum_value, false, x0, y0, nx, y1);
            x0 = nx;
        }
        value -= sum_value;
        idx0 = idx1;
    }
}

pub fn treemapSquarify(h: *Hierarchy, parent_idx: usize, x0: f64, y0: f64, x1: f64, y1: f64) {
    treemapSquarifyRatio(PHI, h, parent_idx, x0, y0, x1, y1);
}

pub enum TreemapTile {
    squarify,
    binary,
    dice,
    slice,
    slice_dice,
}

pub struct TreemapLayout {
    pub dx: f64 = 1.0,
    pub dy: f64 = 1.0,
    pub tile: TreemapTile = TreemapTile.squarify,
    pub ratio: f64 = PHI,
    pub round: bool = false,
    pub padding_inner: f64 = 0.0,
    pub padding_top: f64 = 0.0,
    pub padding_right: f64 = 0.0,
    pub padding_bottom: f64 = 0.0,
    pub padding_left: f64 = 0.0,

    pub fn setPadding(*_, p: f64) {
        _.padding_inner = p;
        _.padding_top = p;
        _.padding_right = p;
        _.padding_bottom = p;
        _.padding_left = p;
    }

    pub fn setPaddingOuter(*_, p: f64) {
        _.padding_top = p;
        _.padding_right = p;
        _.padding_bottom = p;
        _.padding_left = p;
    }

    pub fn layout(alloc: std.mem.Allocator, h: *Hierarchy): !void {
        h.nodes.items[h.root].x0 = 0.0;
        h.nodes.items[h.root].y0 = 0.0;
        h.nodes.items[h.root].x1 = _.dx;
        h.nodes.items[h.root].y1 = _.dy;

        const pre = try h.preOrder(alloc, h.root);
        defer { unsafe { alloc.free(pre); } }

        let pad_stack = try unsafe { alloc.alloc(f64, h.nodes.items[h.root].height + 2) };
        defer { unsafe { alloc.free(pad_stack); } }
        pad_stack[0] = 0.0;

        for (i of 0..pre.len) {
            const idx = pre[i];
            const d = h.nodes.items[idx].depth;
            let p = pad_stack[d] / 2.0;
            let x0 = h.nodes.items[idx].x0 + p;
            let y0 = h.nodes.items[idx].y0 + p;
            let x1 = h.nodes.items[idx].x1 - p;
            let y1 = h.nodes.items[idx].y1 - p;
            if (x1 < x0) { x0 = (x0 + x1) / 2.0; x1 = x0; }
            if (y1 < y0) { y0 = (y0 + y1) / 2.0; y1 = y0; }
            h.nodes.items[idx].x0 = x0;
            h.nodes.items[idx].y0 = y0;
            h.nodes.items[idx].x1 = x1;
            h.nodes.items[idx].y1 = y1;

            if (h.nodes.items[idx].children.items.len > 0) {
                p = _.padding_inner / 2.0;
                pad_stack[d + 1] = _.padding_inner;
                x0 += _.padding_left - p;
                y0 += _.padding_top - p;
                x1 -= _.padding_right - p;
                y1 -= _.padding_bottom - p;
                if (x1 < x0) { x0 = (x0 + x1) / 2.0; x1 = x0; }
                if (y1 < y0) { y0 = (y0 + y1) / 2.0; y1 = y0; }
                switch (_.tile) {
                    TreemapTile.squarify => treemapSquarifyRatio(_.ratio, h, idx, x0, y0, x1, y1),
                    TreemapTile.binary => try treemapBinary(alloc, h, idx, x0, y0, x1, y1),
                    TreemapTile.dice => treemapDice(h, idx, x0, y0, x1, y1),
                    TreemapTile.slice => treemapSlice(h, idx, x0, y0, x1, y1),
                    TreemapTile.slice_dice => treemapSliceDice(h, idx, x0, y0, x1, y1),
                }
            }
        }

        if (_.round) {
            for (i of 0..pre.len) roundNode(h, pre[i]);
        }
    }
}

pub struct PartitionLayout {
    pub dx: f64 = 1.0,
    pub dy: f64 = 1.0,
    pub round: bool = false,
    pub padding: f64 = 0.0,

    pub fn layout(alloc: std.mem.Allocator, h: *Hierarchy): !void {
        const n = @as(f64, @floatFromInt(h.nodes.items[h.root].height + 1));
        h.nodes.items[h.root].x0 = _.padding;
        h.nodes.items[h.root].y0 = _.padding;
        h.nodes.items[h.root].x1 = _.dx;
        h.nodes.items[h.root].y1 = _.dy / n;

        const pre = try h.preOrder(alloc, h.root);
        defer { unsafe { alloc.free(pre); } }

        for (i of 0..pre.len) {
            const idx = pre[i];
            if (h.nodes.items[idx].children.items.len > 0) {
                treemapDice(h, idx, h.nodes.items[idx].x0, _.dy * @as(f64, @floatFromInt(h.nodes.items[idx].depth + 1)) / n, h.nodes.items[idx].x1, _.dy * @as(f64, @floatFromInt(h.nodes.items[idx].depth + 2)) / n);
            }
            let x0 = h.nodes.items[idx].x0;
            let y0 = h.nodes.items[idx].y0;
            let x1 = h.nodes.items[idx].x1 - _.padding;
            let y1 = h.nodes.items[idx].y1 - _.padding;
            if (x1 < x0) { x0 = (x0 + x1) / 2.0; x1 = x0; }
            if (y1 < y0) { y0 = (y0 + y1) / 2.0; y1 = y0; }
            h.nodes.items[idx].x0 = x0;
            h.nodes.items[idx].y0 = y0;
            h.nodes.items[idx].x1 = x1;
            h.nodes.items[idx].y1 = y1;
        }

        if (_.round) {
            for (i of 0..pre.len) roundNode(h, pre[i]);
        }
    }
}
