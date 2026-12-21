// Source: npm/earcut@3.2.4 (https://github.com/mapbox/earcut, ISC) | Upstream LOC: 1025 -> CP LOC: 1188 (115.9%)
const std = @import("std");

import { ManagedVec } from "cap:col";

const NONE: u32 = 0xFFFFFFFF;
const K: usize = 16; // edges per block in hole-bridge bbox index

/// A vertex in a circular doubly linked list representing a polygon ring.
struct Node {
    /// Vertex index in the flat coordinates array.
    i: usize,
    /// Vertex x coordinate.
    x: f64,
    /// Vertex y coordinate.
    y: f64,
    /// Previous vertex node index in the polygon ring.
    prev: u32,
    /// Next vertex node index in the polygon ring.
    next: u32,
    /// Z-order curve value; doubles as owning block index during eliminateHoles.
    z: u32,
    /// Previous node index in z-order list (NONE at start).
    prev_z: u32,
    /// Next node index in z-order list (NONE at end).
    next_z: u32,
    /// Whether this vertex is a single-vertex hole (Steiner point).
    steiner: bool,
}

/// Result of `flatten()`, turning nested rings into flat vertex coordinates + hole offsets.
pub struct FlattenResult {
    vertices: []f64,
    holes: []usize,
    dimensions: usize,

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.vertices); }
        unsafe { alloc.free(_.holes); }
    }
}

/// Internal triangulation context holding the node pool, hole-bridge block index,
/// and radix-sort scratch buffers. All allocations are released on `deinit()`.
struct EarcutCtx {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(Node),
    triangles: std.ArrayListUnmanaged(usize),
    filtered_out: bool,
    index_active: bool,

    // Block-bbox index for findHoleBridge: [minX, minY, maxX, maxY] per block
    block_bbox: std.ArrayListUnmanaged(f64),
    block_head: std.ArrayListUnmanaged(u32),
    block_stop: std.ArrayListUnmanaged(u32),
    num_blocks: usize,

    // Scratch buffers for z-order LSD radix sort
    sort_arr: std.ArrayListUnmanaged(u32),
    sort_buf: std.ArrayListUnmanaged(u32),
    z_arr: std.ArrayListUnmanaged(u32),
    z_buf: std.ArrayListUnmanaged(u32),

    pub static fn init(alloc: std.mem.Allocator): EarcutCtx {
        return EarcutCtx {
            alloc: alloc,
            nodes: .empty,
            triangles: .empty,
            filtered_out: false,
            index_active: false,
            block_bbox: .empty,
            block_head: .empty,
            block_stop: .empty,
            num_blocks: 0,
            sort_arr: .empty,
            sort_buf: .empty,
            z_arr: .empty,
            z_buf: .empty,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.alloc);
        _.triangles.deinit(_.alloc);
        _.block_bbox.deinit(_.alloc);
        _.block_head.deinit(_.alloc);
        _.block_stop.deinit(_.alloc);
        _.sort_arr.deinit(_.alloc);
        _.sort_buf.deinit(_.alloc);
        _.z_arr.deinit(_.alloc);
        _.z_buf.deinit(_.alloc);
    }

    fn createNode(*_, idx: usize, x: f64, y: f64): !u32 {
        const id: u32 = @intCast(_.nodes.items.len);
        try _.nodes.append(_.alloc, Node {
            i: idx,
            x: x,
            y: y,
            prev: id,
            next: id,
            z: 0,
            prev_z: NONE,
            next_z: NONE,
            steiner: false,
        });
        return id;
    }

    fn insertNode(*_, idx: usize, x: f64, y: f64, last: u32): !u32 {
        const p = try _.createNode(idx, x, y);
        if (last == NONE) {
            _.nodes.items[p].prev = p;
            _.nodes.items[p].next = p;
        } else {
            const last_next = _.nodes.items[last].next;
            _.nodes.items[p].next = last_next;
            _.nodes.items[p].prev = last;
            _.nodes.items[last_next].prev = p;
            _.nodes.items[last].next = p;
        }
        return p;
    }

    fn removeNode(*_, p: u32) {
        const prev = _.nodes.items[p].prev;
        const next = _.nodes.items[p].next;
        _.nodes.items[next].prev = prev;
        _.nodes.items[prev].next = next;

        const prev_z = _.nodes.items[p].prev_z;
        const next_z = _.nodes.items[p].next_z;
        if (prev_z != NONE) _.nodes.items[prev_z].next_z = next_z;
        if (next_z != NONE) _.nodes.items[next_z].prev_z = prev_z;

        // Keep the hole-bridge index's block bboxes covering the healed prev->next edge
        if (_.index_active) _.growBlock(prev, next);
    }

    fn area(p: u32, q: u32, r: u32): f64 {
        const pn = _.nodes.items[p];
        const qn = _.nodes.items[q];
        const rn = _.nodes.items[r];
        return (qn.y - pn.y) * (rn.x - qn.x) - (qn.x - pn.x) * (rn.y - qn.y);
    }

    fn equals(p1: u32, p2: u32): bool {
        const n1 = _.nodes.items[p1];
        const n2 = _.nodes.items[p2];
        return n1.x == n2.x && n1.y == n2.y;
    }

    fn onSegment(p: u32, q: u32, r: u32): bool {
        const pn = _.nodes.items[p];
        const qn = _.nodes.items[q];
        const rn = _.nodes.items[r];
        return qn.x <= @max(pn.x, rn.x) && qn.x >= @min(pn.x, rn.x) &&
            qn.y <= @max(pn.y, rn.y) && qn.y >= @min(pn.y, rn.y);
    }

    fn intersects(p1: u32, q1: u32, p2: u32, q2: u32, include_boundary: bool): bool {
        const o1 = _.area(p1, q1, p2);
        const o2 = _.area(p1, q1, q2);
        const o3 = _.area(p2, q2, p1);
        const o4 = _.area(p2, q2, q1);

        if (((o1 > 0.0 && o2 < 0.0) || (o1 < 0.0 && o2 > 0.0)) &&
            ((o3 > 0.0 && o4 < 0.0) || (o3 < 0.0 && o4 > 0.0)))
        {
            return true;
        }
        if (!include_boundary) return false;

        if (o1 == 0.0 && _.onSegment(p1, p2, q1)) return true;
        if (o2 == 0.0 && _.onSegment(p1, q2, q1)) return true;
        if (o3 == 0.0 && _.onSegment(p2, p1, q2)) return true;
        if (o4 == 0.0 && _.onSegment(p2, q1, q2)) return true;

        return false;
    }

    fn intersectsPolygon(a: u32, b: u32): bool {
        const an = _.nodes.items[a];
        const bn = _.nodes.items[b];
        const min_x = @min(an.x, bn.x);
        const max_x = @max(an.x, bn.x);
        const min_y = @min(an.y, bn.y);
        const max_y = @max(an.y, bn.y);

        let p = a;
        while (true) {
            const n = _.nodes.items[p].next;
            const pn = _.nodes.items[p];
            const nn = _.nodes.items[n];
            if ((pn.x > max_x && nn.x > max_x) || (pn.x < min_x && nn.x < min_x) ||
                (pn.y > max_y && nn.y > max_y) || (pn.y < min_y && nn.y < min_y))
            {
                p = n;
                if (p == a) break;
                continue;
            }
            if (pn.i != an.i && nn.i != an.i && pn.i != bn.i && nn.i != bn.i &&
                _.intersects(p, n, a, b, true))
            {
                return true;
            }
            p = n;
            if (p == a) break;
        }
        return false;
    }

    fn locallyInside(a: u32, b: u32): bool {
        const ap = _.nodes.items[a].prev;
        const an = _.nodes.items[a].next;
        if (_.area(ap, a, an) < 0.0) {
            return _.area(a, b, an) >= 0.0 && _.area(a, ap, b) >= 0.0;
        }
        return _.area(a, b, ap) < 0.0 || _.area(a, an, b) < 0.0;
    }

    fn middleInside(a: u32, b: u32): bool {
        let p = a;
        let inside = false;
        const px = (_.nodes.items[a].x + _.nodes.items[b].x) / 2.0;
        const py = (_.nodes.items[a].y + _.nodes.items[b].y) / 2.0;
        while (true) {
            const n = _.nodes.items[p].next;
            const pn = _.nodes.items[p];
            const nn = _.nodes.items[n];
            if (((pn.y > py) != (nn.y > py)) &&
                (px < (nn.x - pn.x) * (py - pn.y) / (nn.y - pn.y) + pn.x))
            {
                inside = !inside;
            }
            p = n;
            if (p == a) break;
        }
        return inside;
    }

    fn isValidDiagonal(a: u32, b: u32): bool {
        const ap = _.nodes.items[a].prev;
        const an = _.nodes.items[a].next;
        const bp = _.nodes.items[b].prev;
        const bn = _.nodes.items[b].next;
        const zero_length = _.equals(a, b) && _.area(ap, a, an) > 0.0 && _.area(bp, b, bn) > 0.0;
        return _.nodes.items[an].i != _.nodes.items[b].i &&
            (zero_length || (_.locallyInside(a, b) && _.locallyInside(b, a) &&
                (_.area(ap, a, bp) != 0.0 || _.area(a, bp, b) != 0.0))) &&
            !_.intersectsPolygon(a, b) &&
            (zero_length || _.middleInside(a, b));
    }

    fn sectorContainsSector(m: u32, p: u32): bool {
        return _.area(_.nodes.items[m].prev, m, _.nodes.items[p].prev) < 0.0 &&
            _.area(_.nodes.items[p].next, m, _.nodes.items[m].next) < 0.0;
    }

    fn splitPolygon(*_, a: u32, b: u32): !u32 {
        const an_orig = _.nodes.items[a];
        const bn_orig = _.nodes.items[b];
        const a2 = try _.createNode(an_orig.i, an_orig.x, an_orig.y);
        const b2 = try _.createNode(bn_orig.i, bn_orig.x, bn_orig.y);
        const an = _.nodes.items[a].next;
        const bp = _.nodes.items[b].prev;

        _.nodes.items[a].next = b;
        _.nodes.items[b].prev = a;

        _.nodes.items[a2].next = an;
        _.nodes.items[an].prev = a2;

        _.nodes.items[b2].next = a2;
        _.nodes.items[a2].prev = b2;

        _.nodes.items[bp].next = b2;
        _.nodes.items[b2].prev = bp;

        return b2;
    }

    /// Create a circular doubly linked list from polygon points in the specified winding order.
    fn linkedList(*_, data: []const f64, start: usize, end: usize, dim: usize, clockwise: bool): !u32 {
        let last: u32 = NONE;
        if (clockwise == (signedArea(data, start, end, dim) > 0.0)) {
            let i = start;
            while (i < end) : (i += dim) {
                last = try _.insertNode(i / dim, data[i], data[i + 1], last);
            }
        } else {
            let i = end;
            while (i > start) {
                i -= dim;
                last = try _.insertNode(i / dim, data[i], data[i + 1], last);
            }
        }

        if (last != NONE && _.equals(last, _.nodes.items[last].next)) {
            _.removeNode(last);
            last = _.nodes.items[last].next;
        }
        return last;
    }

    /// Remove collinear or coincident points across either the whole ring (`end_in == start`)
    /// or a local window `start..end_in`.
    fn filterPoints(*_, start: u32, end_in: u32): u32 {
        let end = end_in;
        const full = end == start;
        let p = start;
        while (true) {
            let again = false;
            const pn = _.nodes.items[p];
            if (p != pn.next && !pn.steiner &&
                (_.equals(p, pn.next) || _.area(pn.prev, p, pn.next) == 0.0))
            {
                if (full || p == end) end = pn.prev;
                _.filtered_out = true;
                _.removeNode(p);
                p = pn.prev;
                again = true;
            } else if (full || p != end) {
                p = pn.next;
                again = !full;
            }
            if (!again && p == end) break;
        }
        return end;
    }

    fn isEar(ear: u32): bool {
        const a = _.nodes.items[ear].prev;
        const b = ear;
        const c = _.nodes.items[ear].next;
        const ax = _.nodes.items[a].x;
        const ay = _.nodes.items[a].y;
        const bx = _.nodes.items[b].x;
        const by = _.nodes.items[b].y;
        const cx = _.nodes.items[c].x;
        const cy = _.nodes.items[c].y;
        const x0 = @min(ax, @min(bx, cx));
        const y0 = @min(ay, @min(by, cy));
        const x1 = @max(ax, @max(bx, cx));
        const y1 = @max(ay, @max(by, cy));

        let p = _.nodes.items[c].next;
        while (p != a) {
            const pn = _.nodes.items[p];
            if (pn.x >= x0 && pn.x <= x1 && pn.y >= y0 && pn.y <= y1 &&
                !(ax == pn.x && ay == pn.y) &&
                pointInTriangle(ax, ay, bx, by, cx, cy, pn.x, pn.y) &&
                _.area(pn.prev, p, pn.next) >= 0.0)
            {
                return false;
            }
            p = pn.next;
        }
        return true;
    }

    fn isEarHashed(ear: u32, min_x: f64, min_y: f64, inv_size: f64): bool {
        const a = _.nodes.items[ear].prev;
        const b = ear;
        const c = _.nodes.items[ear].next;
        const ax = _.nodes.items[a].x;
        const ay = _.nodes.items[a].y;
        const bx = _.nodes.items[b].x;
        const by = _.nodes.items[b].y;
        const cx = _.nodes.items[c].x;
        const cy = _.nodes.items[c].y;
        const x0 = @min(ax, @min(bx, cx));
        const y0 = @min(ay, @min(by, cy));
        const x1 = @max(ax, @max(bx, cx));
        const y1 = @max(ay, @max(by, cy));
        const min_z = zOrder(x0, y0, min_x, min_y, inv_size);
        const max_z = zOrder(x1, y1, min_x, min_y, inv_size);

        let p = _.nodes.items[ear].prev_z;
        while (p != NONE && _.nodes.items[p].z >= min_z) {
            const pn = _.nodes.items[p];
            if (pn.x >= x0 && pn.x <= x1 && pn.y >= y0 && pn.y <= y1 && p != c &&
                !(ax == pn.x && ay == pn.y) &&
                pointInTriangle(ax, ay, bx, by, cx, cy, pn.x, pn.y) &&
                _.area(pn.prev, p, pn.next) >= 0.0)
            {
                return false;
            }
            p = pn.prev_z;
        }

        let n = _.nodes.items[ear].next_z;
        while (n != NONE && _.nodes.items[n].z <= max_z) {
            const nn = _.nodes.items[n];
            if (nn.x >= x0 && nn.x <= x1 && nn.y >= y0 && nn.y <= y1 && n != c &&
                !(ax == nn.x && ay == nn.y) &&
                pointInTriangle(ax, ay, bx, by, cx, cy, nn.x, nn.y) &&
                _.area(nn.prev, n, nn.next) >= 0.0)
            {
                return false;
            }
            n = nn.next_z;
        }
        return true;
    }

    fn cureLocalIntersections(*_, start_in: u32): !u32 {
        let start = start_in;
        let p = start;
        let cured = false;
        while (true) {
            const a = _.nodes.items[p].prev;
            const pnext = _.nodes.items[p].next;
            const b = _.nodes.items[pnext].next;

            if (_.intersects(a, p, pnext, b, false) && _.locallyInside(a, b) && _.locallyInside(b, a)) {
                try _.triangles.append(_.alloc, _.nodes.items[a].i);
                try _.triangles.append(_.alloc, _.nodes.items[p].i);
                try _.triangles.append(_.alloc, _.nodes.items[b].i);

                _.removeNode(p);
                _.removeNode(pnext);

                p = b;
                start = b;
                cured = true;
            }
            p = _.nodes.items[p].next;
            if (p == start) break;
        }
        return if (cured) _.filterPoints(p, p) else p;
    }

    fn splitEarcut(*_, start: u32, min_x: f64, min_y: f64, inv_size: f64): !void {
        let a = start;
        while (true) {
            let b = _.nodes.items[_.nodes.items[a].next].next;
            while (b != _.nodes.items[a].prev) {
                if (_.nodes.items[a].i != _.nodes.items[b].i && _.isValidDiagonal(a, b)) {
                    let c = try _.splitPolygon(a, b);
                    a = _.filterPoints(a, _.nodes.items[a].next);
                    c = _.filterPoints(c, _.nodes.items[c].next);
                    try _.earcutLinked(a, min_x, min_y, inv_size);
                    try _.earcutLinked(c, min_x, min_y, inv_size);
                    return;
                }
                b = _.nodes.items[b].next;
            }
            a = _.nodes.items[a].next;
            if (a == start) break;
        }
    }

    fn earcutLinked(*_, ear_in: u32, min_x: f64, min_y: f64, inv_size: f64): !void {
        let ear = ear_in;
        if (inv_size != 0.0) try _.indexCurve(ear, min_x, min_y, inv_size);

        let stop = ear;
        let cured = false;

        while (_.nodes.items[ear].prev != _.nodes.items[ear].next) {
            const prev = _.nodes.items[ear].prev;
            const next = _.nodes.items[ear].next;

            if (_.area(prev, ear, next) < 0.0 &&
                (if (inv_size != 0.0) _.isEarHashed(ear, min_x, min_y, inv_size) else _.isEar(ear)))
            {
                try _.triangles.append(_.alloc, _.nodes.items[prev].i);
                try _.triangles.append(_.alloc, _.nodes.items[ear].i);
                try _.triangles.append(_.alloc, _.nodes.items[next].i);

                _.removeNode(ear);
                ear = next;
                stop = next;
                continue;
            }

            ear = next;

            if (ear == stop) {
                _.filtered_out = false;
                ear = _.filterPoints(ear, ear);
                if (_.filtered_out) {
                    stop = ear;
                    continue;
                }

                if (!cured) {
                    ear = try _.cureLocalIntersections(ear);
                    stop = ear;
                    cured = true;
                    continue;
                }

                try _.splitEarcut(ear, min_x, min_y, inv_size);
                break;
            }
        }
    }

    fn buildBlockIndex(*_, max_nodes: usize, num_holes: usize): !void {
        const max_blocks = (max_nodes + 2 * num_holes + K - 1) / K + num_holes + 2;
        if (_.block_bbox.items.len < max_blocks * 4) {
            try _.block_bbox.resize(_.alloc, max_blocks * 4);
        }
        if (_.block_head.items.len < max_blocks) {
            try _.block_head.resize(_.alloc, max_blocks);
            try _.block_stop.resize(_.alloc, max_blocks);
        }
        _.num_blocks = 0;
    }

    fn indexSegment(*_, head: u32, stop: u32): !void {
        let p = head;
        while (true) {
            const b = _.num_blocks;
            _.num_blocks += 1;
            if (b >= _.block_head.items.len) {
                try _.block_head.append(_.alloc, p);
                try _.block_stop.append(_.alloc, p);
                try _.block_bbox.appendNTimes(_.alloc, 0.0, 4);
            }
            _.block_head.items[b] = p;
            let min_x = _.nodes.items[p].x;
            let min_y = _.nodes.items[p].y;
            let max_x = min_x;
            let max_y = min_y;
            let k: usize = 0;
            while (true) {
                const c = _.nodes.items[p].next;
                _.nodes.items[p].z = @intCast(b);
                const cn = _.nodes.items[c];
                if (cn.x < min_x) min_x = cn.x;
                if (cn.x > max_x) max_x = cn.x;
                if (cn.y < min_y) min_y = cn.y;
                if (cn.y > max_y) max_y = cn.y;
                p = c;
                k += 1;
                if (k >= K || p == stop) break;
            }
            _.block_stop.items[b] = p;
            const g = b * 4;
            _.block_bbox.items[g] = min_x;
            _.block_bbox.items[g + 1] = min_y;
            _.block_bbox.items[g + 2] = max_x;
            _.block_bbox.items[g + 3] = max_y;
            if (p == stop) break;
        }
    }

    fn growBlock(*_, head: u32, tail: u32) {
        const g: usize = (@as(usize, _.nodes.items[head].z)) * 4;
        const tn = _.nodes.items[tail];
        if (tn.x < _.block_bbox.items[g]) _.block_bbox.items[g] = tn.x;
        if (tn.y < _.block_bbox.items[g + 1]) _.block_bbox.items[g + 1] = tn.y;
        if (tn.x > _.block_bbox.items[g + 2]) _.block_bbox.items[g + 2] = tn.x;
        if (tn.y > _.block_bbox.items[g + 3]) _.block_bbox.items[g + 3] = tn.y;
    }

    fn liveBlockStop(*_, b: usize): u32 {
        let stop = _.block_stop.items[b];
        while (_.nodes.items[_.nodes.items[stop].prev].next != stop) {
            stop = _.nodes.items[stop].next;
        }
        _.block_stop.items[b] = stop;
        return stop;
    }

    fn liveBlockHead(*_, b: usize): u32 {
        let head = _.block_head.items[b];
        while (_.nodes.items[_.nodes.items[head].prev].next != head) {
            head = _.nodes.items[head].next;
        }
        _.block_head.items[b] = head;
        return head;
    }

    fn findHoleBridge(*_, hole: u32, outer_node: u32): u32 {
        let p = outer_node;
        const hx = _.nodes.items[hole].x;
        const hy = _.nodes.items[hole].y;
        let qx: f64 = -std.math.inf(f64);
        let m: u32 = NONE;

        if (_.equals(hole, p)) return p;

        let b: usize = 0;
        let g: usize = 0;
        while (b < _.num_blocks) : (b += 1) {
            if (!(hy < _.block_bbox.items[g + 1] || hy > _.block_bbox.items[g + 3] ||
                _.block_bbox.items[g] > hx || _.block_bbox.items[g + 2] <= qx))
            {
                const stop = _.liveBlockStop(b);
                p = _.liveBlockHead(b);
                while (true) {
                    const pn = _.nodes.items[p];
                    if (_.nodes.items[pn.prev].next == p) {
                        const pnext = pn.next;
                        const nn = _.nodes.items[pnext];
                        if (_.equals(hole, pnext)) {
                            return pnext;
                        } else if (hy <= pn.y && hy >= nn.y && nn.y != pn.y) {
                            const x = pn.x + (hy - pn.y) * (nn.x - pn.x) / (nn.y - pn.y);
                            if (x <= hx && x > qx) {
                                qx = x;
                                m = if (pn.x < nn.x) p else pnext;
                                if (x == hx) return m;
                            }
                        }
                    }
                    p = pn.next;
                    if (p == stop) break;
                }
            }
            g += 4;
        }

        if (m == NONE) return NONE;

        const mx = _.nodes.items[m].x;
        const my = _.nodes.items[m].y;
        const tmin_y = @min(hy, my);
        const tmax_y = @max(hy, my);
        let tan_min: f64 = std.math.inf(f64);

        b = 0;
        g = 0;
        while (b < _.num_blocks) : (b += 1) {
            if (!(_.block_bbox.items[g + 2] < mx || _.block_bbox.items[g] > hx ||
                _.block_bbox.items[g + 3] < tmin_y || _.block_bbox.items[g + 1] > tmax_y))
            {
                const stop = _.liveBlockStop(b);
                p = _.liveBlockHead(b);
                while (true) {
                    const pn = _.nodes.items[p];
                    if (_.nodes.items[pn.prev].next == p && hx >= pn.x && pn.x >= mx && hx != pn.x &&
                        pointInTriangle(
                            if (hy < my) hx else qx, hy,
                            mx, my,
                            if (hy < my) qx else hx, hy,
                            pn.x, pn.y,
                        ))
                    {
                        const tan = @abs(hy - pn.y) / (hx - pn.x);
                        const pnext_node = _.nodes.items[pn.next];
                        const is_t_junction = pn.y == hy && pnext_node.y == hy && pnext_node.x > hx;
                        if ((_.locallyInside(p, hole) || is_t_junction) &&
                            (tan < tan_min || (tan == tan_min &&
                                (pn.x > _.nodes.items[m].x ||
                                    (pn.x == _.nodes.items[m].x && _.sectorContainsSector(m, p))))))
                        {
                            m = p;
                            tan_min = tan;
                        }
                    }
                    p = pn.next;
                    if (p == stop) break;
                }
            }
            g += 4;
        }

        return m;
    }

    fn eliminateHole(*_, hole: u32, outer_node: u32): !u32 {
        const bridge = _.findHoleBridge(hole, outer_node);
        if (bridge == NONE) return outer_node;

        const bridge_reverse = try _.splitPolygon(bridge, hole);
        const bridge2 = _.nodes.items[bridge_reverse].next;
        try _.indexSegment(bridge, _.nodes.items[bridge2].next);

        * = _.filterPoints(bridge_reverse, _.nodes.items[bridge_reverse].next);
        return _.filterPoints(bridge, _.nodes.items[bridge].next);
    }

    fn getLeftmost(start: u32): u32 {
        let p = start;
        let leftmost = start;
        while (true) {
            const pn = _.nodes.items[p];
            const ln = _.nodes.items[leftmost];
            if (pn.x < ln.x || (pn.x == ln.x && pn.y < ln.y)) leftmost = p;
            p = pn.next;
            if (p == start) break;
        }
        return leftmost;
    }

    fn compareXYSlope(a: u32, b: u32): bool {
        const an = _.nodes.items[a];
        const bn = _.nodes.items[b];
        if (an.x != bn.x) return an.x < bn.x;
        if (an.y != bn.y) return an.y < bn.y;
        const anext = _.nodes.items[an.next];
        const bnext = _.nodes.items[bn.next];
        const sa = calcSlope(anext.x - an.x, anext.y - an.y);
        const sb = calcSlope(bnext.x - bn.x, bnext.y - bn.y);
        return sa < sb;
    }

    fn eliminateHoles(*_, data: []const f64, hole_indices: []const usize, outer_in: u32, dim: usize): !u32 {
        let queue = ManagedVec<u32>.init(_.alloc);

        for (i of 0..hole_indices.len) {
            const start = hole_indices[i] * dim;
            const end = if (i + 1 < hole_indices.len) hole_indices[i + 1] * dim else data.len;
            const list = try _.linkedList(data, start, end, dim, false);
            if (list != NONE) {
                if (list == _.nodes.items[list].next) _.nodes.items[list].steiner = true;
                try queue.push(_.getLeftmost(list));
            }
        }

        // Insertion sort by compareXYSlope (stable and avoids generic comparator closure boilerplate)
        for (i of 1..queue.items.len) {
            const key = queue.items[i];
            let j: usize = i;
            while (j > 0 && _.compareXYSlope(key, queue.items[j - 1])) {
                queue.items[j] = queue.items[j - 1];
                j -= 1;
            }
            queue.items[j] = key;
        }

        try _.buildBlockIndex(data.len / dim, hole_indices.len);
        try _.indexSegment(outer_in, outer_in);

        let outer_node = outer_in;
        _.index_active = true;
        for (i of 0..queue.items.len) {
            outer_node = try _.eliminateHole(queue.items[i], outer_node);
        }
        _.index_active = false;

        return _.filterPoints(outer_node, outer_node);
    }

    fn indexCurve(*_, start: u32, min_x: f64, min_y: f64, inv_size: f64): !void {
        _.sort_arr.clearRetainingCapacity();
        let p = start;
        while (true) {
            const z = zOrder(_.nodes.items[p].x, _.nodes.items[p].y, min_x, min_y, inv_size);
            _.nodes.items[p].z = z;
            try _.sort_arr.append(_.alloc, p);
            p = _.nodes.items[p].next;
            if (p == start) break;
        }

        const n = _.sort_arr.items.len;
        try _.sortNodes(n);

        let prev: u32 = NONE;
        for (i of 0..n) {
            const node = _.sort_arr.items[i];
            _.nodes.items[node].prev_z = prev;
            if (prev != NONE) _.nodes.items[prev].next_z = node;
            prev = node;
        }
        if (prev != NONE) _.nodes.items[prev].next_z = NONE;
    }

    fn sortNodes(*_, n: usize): !void {
        if (n <= 32) {
            for (i of 1..n) {
                const node = _.sort_arr.items[i];
                const z = _.nodes.items[node].z;
                let j: usize = i;
                while (j > 0 && _.nodes.items[_.sort_arr.items[j - 1]].z > z) {
                    _.sort_arr.items[j] = _.sort_arr.items[j - 1];
                    j -= 1;
                }
                _.sort_arr.items[j] = node;
            }
            return;
        }

        if (_.z_arr.items.len < n) {
            try _.z_arr.resize(_.alloc, n);
            try _.z_buf.resize(_.alloc, n);
            try _.sort_buf.resize(_.alloc, n);
        }
        for (i of 0..n) {
            _.z_arr.items[i] = _.nodes.items[_.sort_arr.items[i]].z;
        }

        radixPass(n, _.sort_arr.items, _.z_arr.items, _.sort_buf.items, _.z_buf.items, 0);
        radixPass(n, _.sort_buf.items, _.z_buf.items, _.sort_arr.items, _.z_arr.items, 8);
        radixPass(n, _.sort_arr.items, _.z_arr.items, _.sort_buf.items, _.z_buf.items, 16);
        radixPass(n, _.sort_buf.items, _.z_buf.items, _.sort_arr.items, _.z_arr.items, 24);
    }
}

fn calcSlope(dx: f64, dy: f64): f64 {
    if (dx == 0.0) {
        if (dy > 0.0) return std.math.inf(f64);
        if (dy < 0.0) return -std.math.inf(f64);
        return 0.0;
    }
    return dy / dx;
}

fn radixPass(n: usize, src: []const u32, src_z: []const u32, dst: []u32, dst_z: []u32, shift: u5) {
    let counts: [256]u32 = undefined;
    for (b of 0..256) counts[b] = 0;

    for (i of 0..n) {
        const bucket: usize = @intCast((src_z[i] >> shift) & 0xFF);
        counts[bucket] += 1;
    }

    let sum: u32 = 0;
    for (b of 0..256) {
        const c = counts[b];
        counts[b] = sum;
        sum += c;
    }

    for (i of 0..n) {
        const z = src_z[i];
        const bucket: usize = @intCast((z >> shift) & 0xFF);
        const pos: usize = @intCast(counts[bucket]);
        counts[bucket] += 1;
        dst[pos] = src[i];
        dst_z[pos] = z;
    }
}

fn zOrder(x_in: f64, y_in: f64, min_x: f64, min_y: f64, inv_size: f64): u32 {
    const xf = @max(0.0, @min(32767.0, (x_in - min_x) * inv_size));
    const yf = @max(0.0, @min(32767.0, (y_in - min_y) * inv_size));
    let x: u32 = @intFromFloat(xf);
    let y: u32 = @intFromFloat(yf);

    x = (x | (x << 8)) & 0x00FF00FF;
    x = (x | (x << 4)) & 0x0F0F0F0F;
    x = (x | (x << 2)) & 0x33333333;
    x = (x | (x << 1)) & 0x55555555;

    y = (y | (y << 8)) & 0x00FF00FF;
    y = (y | (y << 4)) & 0x0F0F0F0F;
    y = (y | (y << 2)) & 0x33333333;
    y = (y | (y << 1)) & 0x55555555;

    return x | (y << 1);
}

fn pointInTriangle(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, px: f64, py: f64): bool {
    return (cx - px) * (ay - py) >= (ax - px) * (cy - py) &&
        (ax - px) * (by - py) >= (bx - px) * (ay - py) &&
        (bx - px) * (cy - py) >= (cx - px) * (by - py);
}

fn signedArea(data: []const f64, start: usize, end: usize, dim: usize): f64 {
    let sum: f64 = 0.0;
    let i = start;
    let j = end - dim;
    while (i < end) : (i += dim) {
        sum += (data[j] - data[i]) * (data[i + 1] + data[j + 1]);
        j = i;
    }
    return sum;
}

/// Triangulate a polygon given as a flat slice of vertex coordinates.
/// `hole_indices` specifies vertex indices (not coordinate indices) where each hole starts.
/// `dim` is the number of coordinates per vertex (usually 2).
pub fn earcut(
    alloc: std.mem.Allocator,
    data: []const f64,
    hole_indices: ([]const usize)?,
    dim_in: usize,
): ![]usize {
    const dim = if (dim_in == 0) 2 else dim_in;
    let has_holes = false;
    let outer_len = data.len;
    if (h := hole_indices) {
        if (h.len > 0) {
            has_holes = true;
            outer_len = h[0] * dim;
        }
    }

    if (data.len < 3 * dim) {
        return try unsafe { alloc.alloc(usize, 0) };
    }

    let ctx = EarcutCtx.init(alloc);
    defer ctx.deinit();

    let outer_node = try ctx.linkedList(data, 0, outer_len, dim, true);
    if (outer_node == NONE || ctx.nodes.items[outer_node].next == ctx.nodes.items[outer_node].prev) {
        return try unsafe { alloc.alloc(usize, 0) };
    }

    let min_x: f64 = 0.0;
    let min_y: f64 = 0.0;
    let inv_size: f64 = 0.0;

    if (has_holes) {
        if (h := hole_indices) {
            outer_node = try ctx.eliminateHoles(data, h, outer_node, dim);
        }
    }

    // If the shape is not too simple, use z-order curve hash; calculate polygon bbox
    if (data.len > 80 * dim) {
        min_x = data[0];
        min_y = data[1];
        let max_x = min_x;
        let max_y = min_y;

        let i = dim;
        while (i < outer_len) : (i += dim) {
            const x = data[i];
            const y = data[i + 1];
            if (x < min_x) min_x = x;
            if (y < min_y) min_y = y;
            if (x > max_x) max_x = x;
            if (y > max_y) max_y = y;
        }

        inv_size = @max(max_x - min_x, max_y - min_y);
        inv_size = if (inv_size != 0.0) 32767.0 / inv_size else 0.0;
    }

    try ctx.earcutLinked(outer_node, min_x, min_y, inv_size);
    return try ctx.triangles.toOwnedSlice(alloc);
}

/// Return the relative difference between the polygon area and the area of its triangulation.
/// A value near 0 means a correct triangulation.
pub fn deviation(
    data: []const f64,
    hole_indices: ([]const usize)?,
    dim_in: usize,
    triangles: []const usize,
): f64 {
    const dim = if (dim_in == 0) 2 else dim_in;
    let has_holes = false;
    let outer_len = data.len;
    if (h := hole_indices) {
        if (h.len > 0) {
            has_holes = true;
            outer_len = h[0] * dim;
        }
    }

    let polygon_area = @abs(signedArea(data, 0, outer_len, dim));
    if (has_holes) {
        if (h := hole_indices) {
            for (i of 0..h.len) {
                const start = h[i] * dim;
                const end = if (i + 1 < h.len) h[i + 1] * dim else data.len;
                polygon_area -= @abs(signedArea(data, start, end, dim));
            }
        }
    }

    let triangles_area: f64 = 0.0;
    let i: usize = 0;
    while (i < triangles.len) : (i += 3) {
        const a = triangles[i] * dim;
        const b = triangles[i + 1] * dim;
        const c = triangles[i + 2] * dim;
        triangles_area += @abs(
            (data[a] - data[c]) * (data[b + 1] - data[a + 1]) -
                (data[a] - data[b]) * (data[c + 1] - data[a + 1]),
        );
    }

    if (triangles_area == 0.0) {
        let max_coord: f64 = 0.0;
        let k: usize = 0;
        while (k < data.len) : (k += dim) {
            max_coord = @max(max_coord, @max(@abs(data[k]), @abs(data[k + 1])));
        }
        const data_len_f: f64 = @floatFromInt(data.len);
        const bound = data_len_f * max_coord * max_coord * std.math.floatEps(f64);
        return if (@abs(polygon_area) <= bound) 0.0 else 1.0;
    }
    return @abs((triangles_area - polygon_area) / polygon_area);
}

/// Turn a polygon in multi-dimensional slice form (outer contour + hole rings) into
/// the flat coordinate array and hole indices that `earcut()` accepts.
pub fn flatten(alloc: std.mem.Allocator, data: []const []const []const f64): !FlattenResult {
    let vertices: std.ArrayListUnmanaged(f64) = .empty;
    errdefer vertices.deinit(alloc);
    let holes: std.ArrayListUnmanaged(usize) = .empty;
    errdefer holes.deinit(alloc);

    if (data.len == 0 || data[0].len == 0) {
        return FlattenResult {
            vertices: try vertices.toOwnedSlice(alloc),
            holes: try holes.toOwnedSlice(alloc),
            dimensions: 2,
        };
    }

    const dimensions = data[0][0].len;
    let hole_index: usize = 0;
    let prev_len: usize = 0;

    for (r of 0..data.len) {
        const ring = data[r];
        for (p of 0..ring.len) {
            for (d of 0..dimensions) {
                try vertices.append(alloc, ring[p][d]);
            }
        }
        if (prev_len > 0) {
            hole_index += prev_len;
            try holes.append(alloc, hole_index);
        }
        prev_len = ring.len;
    }

    return FlattenResult {
        vertices: try vertices.toOwnedSlice(alloc),
        holes: try holes.toOwnedSlice(alloc),
        dimensions: dimensions,
    };
}

fn orient(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): f64 {
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

fn inCircle(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, px: f64, py: f64): bool {
    const dx = ax - px;
    const dy = ay - py;
    const ex = bx - px;
    const ey = by - py;
    const fx = cx - px;
    const fy = cy - py;
    const ap = dx * dx + dy * dy;
    const bp = ex * ex + ey * ey;
    const cp = fx * fx + fy * fy;
    const s = ap + bp + cp;
    return dx * (ey * cp - bp * fy) - dy * (ex * cp - bp * fx) + ap * (ex * fy - ey * fx) <=
        1e-13 * s * s;
}

fn nextHE(e: usize): usize {
    return e - (e % 3) + ((e + 1) % 3);
}

/// Refine a triangulation toward the constrained Delaunay triangulation by legalizing every
/// interior edge in place with Lawson flips — maximizing the minimum angle and removing slivers.
pub fn refine(
    alloc: std.mem.Allocator,
    triangles: []usize,
    coords: []const f64,
    dim_in: usize,
): !void {
    const dim = if (dim_in == 0) 2 else dim_in;
    const n = triangles.len;
    if (n < 6) return;

    let edge_stack = try unsafe { alloc.alloc(usize, n) };
    defer { unsafe { alloc.free(edge_stack); } }
    let he = try unsafe { alloc.alloc(isize, n) };
    defer { unsafe { alloc.free(he); } }
    let edge_stamp = try unsafe { alloc.alloc(u8, n) };
    defer { unsafe { alloc.free(edge_stamp); } }

    for (k of 0..n) {
        he[k] = -1;
        edge_stamp[k] = 0;
    }

    let size: usize = 1;
    while (size < n * 4) size <<= 1;
    const h_mask = size - 1;

    let h_table = try unsafe { alloc.alloc(isize, size) };
    defer { unsafe { alloc.free(h_table); } }
    let h_stamp = try unsafe { alloc.alloc(u32, size) };
    defer { unsafe { alloc.free(h_stamp); } }
    for (k of 0..size) {
        h_table[k] = -1;
        h_stamp[k] = 0;
    }

    const gen: u32 = 1;
    let stack_len: usize = 0;

    for (e of 0..n) {
        const a = triangles[e];
        const b = triangles[nextHE(e)];
        const lo: u32 = @truncate(if (a < b) a else b);
        const hi: u32 = @truncate(if (a < b) b else a);
        const lo_u: usize = if (a < b) a else b;
        const hi_u: usize = if (a < b) b else a;
        let h: usize = @as(usize, (lo *% 0x9e3779b1) ^ (hi *% 0x85ebca6b)) & h_mask;

        while (h_stamp[h] == gen) {
            const s_signed = h_table[h];
            if (s_signed != -1) {
                const s: usize = @intCast(s_signed);
                const sa = triangles[s];
                const sb = triangles[nextHE(s)];
                if ((sa == lo_u && sb == hi_u) || (sa == hi_u && sb == lo_u)) {
                    he[e] = @intCast(s);
                    he[s] = @intCast(e);
                    h_table[h] = -1;
                    edge_stamp[s] = 1;
                    edge_stack[stack_len] = s;
                    stack_len += 1;
                    break;
                }
            }
            h = (h + 1) & h_mask;
        }
        if (h_stamp[h] != gen) {
            h_table[h] = @intCast(e);
            h_stamp[h] = gen;
        }
    }

    while (stack_len > 0) {
        stack_len -= 1;
        const a = edge_stack[stack_len];
        edge_stamp[a] = 0;
        const b_signed = he[a];
        if (b_signed == -1) continue;
        const b: usize = @intCast(b_signed);

        const a0 = a - (a % 3);
        const b0 = b - (b % 3);
        const ar = a0 + ((a + 2) % 3);
        const al = a0 + ((a + 1) % 3);
        const bl = b0 + ((b + 2) % 3);
        const br = b0 + ((b + 1) % 3);

        const p0 = triangles[ar];
        const pr = triangles[a];
        const pl = triangles[al];
        const p1 = triangles[bl];

        const x0 = coords[p0 * dim];
        const y0 = coords[p0 * dim + 1];
        const xr = coords[pr * dim];
        const yr = coords[pr * dim + 1];
        const xl = coords[pl * dim];
        const yl = coords[pl * dim + 1];
        const x1 = coords[p1 * dim];
        const y1 = coords[p1 * dim + 1];

        if (!inCircle(x0, y0, xr, yr, xl, yl, x1, y1) &&
            orient(x0, y0, xr, yr, x1, y1) > 0.0 &&
            orient(x0, y0, x1, y1, xl, yl) > 0.0)
        {
            triangles[a] = p1;
            triangles[b] = p0;
            const hbl = he[bl];
            const har = he[ar];
            he[a] = hbl;
            if (hbl != -1) he[@as(usize, @intCast(hbl))] = @intCast(a);
            he[b] = har;
            if (har != -1) he[@as(usize, @intCast(har))] = @intCast(b);
            he[ar] = @intCast(bl);
            he[bl] = @intCast(ar);

            if (hbl != -1 && edge_stamp[a] == 0) {
                edge_stamp[a] = 1;
                edge_stack[stack_len] = a;
                stack_len += 1;
            }
            if (har != -1 && edge_stamp[b] == 0) {
                edge_stamp[b] = 1;
                edge_stack[stack_len] = b;
                stack_len += 1;
            }
            if (he[al] != -1 && edge_stamp[al] == 0) {
                edge_stamp[al] = 1;
                edge_stack[stack_len] = al;
                stack_len += 1;
            }
            if (he[br] != -1 && edge_stamp[br] == 0) {
                edge_stamp[br] = 1;
                edge_stack[stack_len] = br;
                stack_len += 1;
            }
        }
    }
}
