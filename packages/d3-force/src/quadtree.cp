// Compact spatial quadtree for d3-force Barnes-Hut (manyBody) and collision detection.
const std = @import("std");

pub const NO_QUAD: u32 = 0xFFFFFFFF;

pub struct QuadNode {
    is_leaf: bool = true,
    children: [4]u32 = [NO_QUAD, NO_QUAD, NO_QUAD, NO_QUAD],
    data_idx: u32 = NO_QUAD,
    next_leaf: u32 = NO_QUAD,
    x: f64 = 0.0,
    y: f64 = 0.0,
    value: f64 = 0.0,
    r: f64 = 0.0,
}

pub struct Quadtree {
    quads: std.ArrayListUnmanaged(QuadNode) = .empty,
    root: u32 = NO_QUAD,
    x0: f64 = 0.0,
    y0: f64 = 0.0,
    x1: f64 = 0.0,
    y1: f64 = 0.0,

    pub static fn init(): Quadtree { return Quadtree{}; }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.quads.deinit(allocator); }

    fn allocQuad(*_, allocator: std.mem.Allocator, q: QuadNode): u32 ! {
        const idx: u32 = @intCast(_.quads.items.len);
        try _.quads.append(allocator, q);
        return idx;
    }

    pub fn build(*_, allocator: std.mem.Allocator, xs: []const f64, ys: []const f64): void ! {
        const n = xs.len;
        if (n == 0) return;
        let min_x = std.math.inf(f64);
        let min_y = std.math.inf(f64);
        let max_x = -std.math.inf(f64);
        let max_y = -std.math.inf(f64);
        for (i of 0..n) {
            const x = xs[i];
            const y = ys[i];
            if (std.math.isNan(x) || std.math.isNan(y)) continue;
            if (x < min_x) min_x = x;
            if (y < min_y) min_y = y;
            if (x > max_x) max_x = x;
            if (y > max_y) max_y = y;
        }
        if (min_x > max_x || min_y > max_y) return;
        let span = @max(max_x - min_x, max_y - min_y);
        if (span < 1.0) span = 1.0;
        let side: f64 = 1.0;
        while (side <= span) side *= 2.0;
        _.x0 = @floor(min_x);
        _.y0 = @floor(min_y);
        _.x1 = _.x0 + side;
        _.y1 = _.y0 + side;
        for (i of 0..n) {
            if (!std.math.isNan(xs[i]) && !std.math.isNan(ys[i])) {
                try _.insert(allocator, @intCast(i), xs[i], ys[i]);
            }
        }
    }

    fn insert(*_, allocator: std.mem.Allocator, data_idx: u32, x: f64, y: f64): void ! {
        const leaf_id = try _.allocQuad(allocator, QuadNode{ is_leaf: true, data_idx: data_idx, x: x, y: y });
        if (_.root == NO_QUAD) { _.root = leaf_id; return; }
        let cur = _.root;
        let parent: u32 = NO_QUAD;
        let parent_quad: usize = 0;
        let x0 = _.x0;
        let y0 = _.y0;
        let x1 = _.x1;
        let y1 = _.y1;

        while (!_.quads.items[cur].is_leaf) {
            const xm = (x0 + x1) * 0.5;
            const ym = (y0 + y1) * 0.5;
            const right: usize = if (x >= xm) 1 else 0;
            const bottom: usize = if (y >= ym) 1 else 0;
            if (right == 1) x0 = xm else x1 = xm;
            if (bottom == 1) y0 = ym else y1 = ym;
            const qidx = (bottom << 1) | right;
            const child = _.quads.items[cur].children[qidx];
            if (child == NO_QUAD) { _.quads.items[cur].children[qidx] = leaf_id; return; }
            parent = cur;
            parent_quad = qidx;
            cur = child;
        }

        const ox = _.quads.items[cur].x;
        const oy = _.quads.items[cur].y;
        if (x == ox && y == oy) {
            _.quads.items[leaf_id].next_leaf = cur;
            if (parent == NO_QUAD) _.root = leaf_id else _.quads.items[parent].children[parent_quad] = leaf_id;
            return;
        }

        let depth: usize = 0;
        while (depth < 40) {
            depth += 1;
            const internal = try _.allocQuad(allocator, QuadNode{ is_leaf: false });
            if (parent == NO_QUAD) _.root = internal else _.quads.items[parent].children[parent_quad] = internal;
            const xm = (x0 + x1) * 0.5;
            const ym = (y0 + y1) * 0.5;
            const r_new: usize = if (x >= xm) 1 else 0;
            const b_new: usize = if (y >= ym) 1 else 0;
            const r_old: usize = if (ox >= xm) 1 else 0;
            const b_old: usize = if (oy >= ym) 1 else 0;
            const q_new = (b_new << 1) | r_new;
            const q_old = (b_old << 1) | r_old;
            if (q_new != q_old) {
                _.quads.items[internal].children[q_old] = cur;
                _.quads.items[internal].children[q_new] = leaf_id;
                return;
            }
            parent = internal;
            parent_quad = q_new;
            if (r_new == 1) x0 = xm else x1 = xm;
            if (b_new == 1) y0 = ym else y1 = ym;
        }
        _.quads.items[leaf_id].next_leaf = cur;
        if (parent == NO_QUAD) _.root = leaf_id else _.quads.items[parent].children[parent_quad] = leaf_id;
    }

    pub fn prepareCollide(*_, radii: []const f64) {
        if (_.root != NO_QUAD) * = _.prepareCollideRec(_.root, radii);
    }

    fn prepareCollideRec(*_, qid: u32, radii: []const f64): f64 {
        let max_r: f64 = 0.0;
        if (_.quads.items[qid].is_leaf) {
            let cur = qid;
            while (cur != NO_QUAD) {
                const rr = radii[_.quads.items[cur].data_idx];
                _.quads.items[cur].r = rr;
                if (rr > max_r) max_r = rr;
                cur = _.quads.items[cur].next_leaf;
            }
        } else {
            for (i of 0..4) {
                const c = _.quads.items[qid].children[i];
                if (c != NO_QUAD) {
                    const cr = _.prepareCollideRec(c, radii);
                    if (cr > max_r) max_r = cr;
                }
            }
        }
        _.quads.items[qid].r = max_r;
        return max_r;
    }

    pub fn accumulateManyBody(*_, strengths: []const f64) {
        if (_.root != NO_QUAD) _.accumulateRec(_.root, strengths);
    }

    fn accumulateRec(*_, qid: u32, strengths: []const f64) {
        if (_.quads.items[qid].is_leaf) {
            let s: f64 = 0.0;
            let cur = qid;
            while (cur != NO_QUAD) { s += strengths[_.quads.items[cur].data_idx]; cur = _.quads.items[cur].next_leaf; }
            _.quads.items[qid].value = s;
            return;
        }
        let s: f64 = 0.0;
        let weight: f64 = 0.0;
        let cx: f64 = 0.0;
        let cy: f64 = 0.0;
        for (i of 0..4) {
            const c = _.quads.items[qid].children[i];
            if (c != NO_QUAD) {
                _.accumulateRec(c, strengths);
                const q = _.quads.items[c];
                const abs_v = @abs(q.value);
                if (abs_v > 0.0) { s += q.value; weight += abs_v; cx += abs_v * q.x; cy += abs_v * q.y; }
            }
        }
        if (weight > 0.0) { _.quads.items[qid].x = cx / weight; _.quads.items[qid].y = cy / weight; }
        _.quads.items[qid].value = s;
    }
}
