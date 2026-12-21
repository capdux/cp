const std = @import("std");
import { ManagedVec } from "cap:col";

import { Hierarchy } from "./node.cp";

pub struct Lcg {
    pub s: u64 = 1,

    pub fn next(*_): f64 {
        _.s = (1664525 *% _.s +% 1013904223) % 4294967296;
        return (@as(f64, @floatFromInt(_.s))) / 4294967296.0;
    }
}

pub struct Circle {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub r: f64 = 0.0,
}

pub fn shuffleCircles(circles: *[]Circle, rng: *Lcg) {
    let m: usize = circles.len;
    while (m > 0) {
        const i: usize = @intFromFloat(rng.next() * @as(f64, @floatFromInt(m)));
        m -= 1;
        const tmp = circles[m];
        circles[m] = circles[i];
        circles[i] = tmp;
    }
}

fn enclosesNot(a: Circle, b: Circle): bool {
    const dr = a.r - b.r;
    const dx = b.x - a.x;
    const dy = b.y - a.y;
    return dr < 0.0 || dr * dr < dx * dx + dy * dy;
}

fn enclosesWeak(a: Circle, b: Circle): bool {
    const dr = a.r - b.r + @max(a.r, @max(b.r, 1.0)) * 1e-9;
    const dx = b.x - a.x;
    const dy = b.y - a.y;
    return dr > 0.0 && dr * dr > dx * dx + dy * dy;
}

fn enclosesWeakAll(a: Circle, basis: []const Circle): bool {
    for (i of 0..basis.len) {
        if (!enclosesWeak(a, basis[i])) return false;
    }
    return true;
}

fn encloseBasis1(a: Circle): Circle {
    return Circle { x: a.x, y: a.y, r: a.r };
}

fn encloseBasis2(a: Circle, b: Circle): Circle {
    const x1 = a.x;
    const y1 = a.y;
    const r1 = a.r;
    const x2 = b.x;
    const y2 = b.y;
    const r2 = b.r;
    const x21 = x2 - x1;
    const y21 = y2 - y1;
    const r21 = r2 - r1;
    const l = @sqrt(x21 * x21 + y21 * y21);
    return Circle {
        x: (x1 + x2 + x21 / l * r21) / 2.0,
        y: (y1 + y2 + y21 / l * r21) / 2.0,
        r: (l + r1 + r2) / 2.0,
    };
}

fn encloseBasis3(a: Circle, b: Circle, c: Circle): Circle {
    const x1 = a.x;
    const y1 = a.y;
    const r1 = a.r;
    const x2 = b.x;
    const y2 = b.y;
    const r2 = b.r;
    const x3 = c.x;
    const y3 = c.y;
    const r3 = c.r;
    const a2 = x1 - x2;
    const a3 = x1 - x3;
    const b2 = y1 - y2;
    const b3 = y1 - y3;
    const c2 = r2 - r1;
    const c3 = r3 - r1;
    const d1 = x1 * x1 + y1 * y1 - r1 * r1;
    const d2 = d1 - x2 * x2 - y2 * y2 + r2 * r2;
    const d3 = d1 - x3 * x3 - y3 * y3 + r3 * r3;
    const ab = a3 * b2 - a2 * b3;
    const xa = (b2 * d3 - b3 * d2) / (ab * 2.0) - x1;
    const xb = (b3 * c2 - b2 * c3) / ab;
    const ya = (a3 * d2 - a2 * d3) / (ab * 2.0) - y1;
    const yb = (a2 * c3 - a3 * c2) / ab;
    const A = xb * xb + yb * yb - 1.0;
    const B = 2.0 * (r1 + xa * xb + ya * yb);
    const C = xa * xa + ya * ya - r1 * r1;
    const r = -(if (@abs(A) > 1e-6) (B + @sqrt(B * B - 4.0 * A * C)) / (2.0 * A) else C / B);
    return Circle {
        x: x1 + xa + xb * r,
        y: y1 + ya + yb * r,
        r: r,
    };
}

fn encloseBasis(basis: []const Circle): Circle? {
    if (basis.len == 1) return encloseBasis1(basis[0]);
    if (basis.len == 2) return encloseBasis2(basis[0], basis[1]);
    if (basis.len == 3) return encloseBasis3(basis[0], basis[1], basis[2]);
    return null;
}

struct BasisBuf {
    items: [4]Circle = undefined,
    len: usize = 0,

    fn slice(): []const Circle {
        return _.items[0.._.len];
    }
}

fn extendBasis(basis: BasisBuf, p: Circle): BasisBuf {
    let out = BasisBuf {};
    if (enclosesWeakAll(p, basis.slice())) {
        out.items[0] = p;
        out.len = 1;
        return out;
    }
    for (i of 0..basis.len) {
        if (enclosesNot(p, basis.items[i]) && enclosesWeakAll(encloseBasis2(basis.items[i], p), basis.slice())) {
            out.items[0] = basis.items[i];
            out.items[1] = p;
            out.len = 2;
            return out;
        }
    }
    if (basis.len >= 2) {
        for (i of 0..(basis.len - 1)) {
            for (j of (i + 1)..basis.len) {
                if (enclosesNot(encloseBasis2(basis.items[i], basis.items[j]), p) &&
                    enclosesNot(encloseBasis2(basis.items[i], p), basis.items[j]) &&
                    enclosesNot(encloseBasis2(basis.items[j], p), basis.items[i]) &&
                    enclosesWeakAll(encloseBasis3(basis.items[i], basis.items[j], p), basis.slice()))
                {
                    out.items[0] = basis.items[i];
                    out.items[1] = basis.items[j];
                    out.items[2] = p;
                    out.len = 3;
                    return out;
                }
            }
        }
    }
    return basis;
}

pub fn packEncloseRandom(alloc: std.mem.Allocator, circles_in: []const Circle, rng: *Lcg): !Circle? {
    if (circles_in.len == 0) return null;
    let circles = try unsafe { alloc.dupe(Circle, circles_in) };
    defer { unsafe { alloc.free(circles); } }
    shuffleCircles(circles, rng);

    let basis = BasisBuf {};
    let e: Circle? = null;
    let i: usize = 0;
    while (i < circles.len) {
        const p = circles[i];
        if (e != null && enclosesWeak(e.?, p)) {
            i += 1;
        } else {
            basis = extendBasis(basis, p);
            e = encloseBasis(basis.slice());
            i = 0;
        }
    }
    return e;
}

pub fn packEnclose(alloc: std.mem.Allocator, circles: []const Circle): !Circle? {
    let rng = Lcg {};
    return try packEncloseRandom(alloc, circles, &rng);
}

fn placeCircle(b: Circle, a: Circle, c: *Circle) {
    const dx = b.x - a.x;
    const dy = b.y - a.y;
    const d2 = dx * dx + dy * dy;
    if (d2 != 0.0) {
        let a2 = a.r + c.r;
        a2 *= a2;
        let b2 = b.r + c.r;
        b2 *= b2;
        if (a2 > b2) {
            const x = (d2 + b2 - a2) / (2.0 * d2);
            const y = @sqrt(@max(0.0, b2 / d2 - x * x));
            c.x = b.x - x * dx - y * dy;
            c.y = b.y - x * dy + y * dx;
        } else {
            const x = (d2 + a2 - b2) / (2.0 * d2);
            const y = @sqrt(@max(0.0, a2 / d2 - x * x));
            c.x = a.x + x * dx - y * dy;
            c.y = a.y + x * dy + y * dx;
        }
    } else {
        c.x = a.x + c.r;
        c.y = a.y;
    }
}

fn circlesIntersect(a: Circle, b: Circle): bool {
    const dr = a.r + b.r - 1e-6;
    const dx = b.x - a.x;
    const dy = b.y - a.y;
    return dr > 0.0 && dr * dr > dx * dx + dy * dy;
}

struct ChainNode {
    circle_idx: usize,
    next: usize,
    prev: usize,
}

fn chainScore(circles: []const Circle, chain: []const ChainNode, node_idx: usize): f64 {
    const a = circles[chain[node_idx].circle_idx];
    const b = circles[chain[chain[node_idx].next].circle_idx];
    const ab = a.r + b.r;
    const dx = (a.x * b.r + b.x * a.r) / ab;
    const dy = (a.y * b.r + b.y * a.r) / ab;
    return dx * dx + dy * dy;
}

pub fn packSiblingsRandom(alloc: std.mem.Allocator, circles: *[]Circle, rng: *Lcg): !f64 {
    const n = circles.len;
    if (n == 0) return 0.0;

    circles[0].x = 0.0;
    circles[0].y = 0.0;
    if (n == 1) return circles[0].r;

    circles[1].x = -circles[0].r;
    circles[1].y = 0.0;
    circles[0].x = circles[1].r;
    let aa = circles[0].r + circles[1].r;
    if (n == 2) return aa;

    placeCircle(circles[1], circles[0], &circles[2]);

    let chain = try unsafe { alloc.alloc(ChainNode, n) };
    defer { unsafe { alloc.free(chain); } }
    chain[0] = ChainNode { circle_idx: 0, next: 1, prev: 2 };
    chain[1] = ChainNode { circle_idx: 1, next: 2, prev: 0 };
    chain[2] = ChainNode { circle_idx: 2, next: 0, prev: 1 };

    let a_node: usize = 0;
    let b_node: usize = 1;

    let i: usize = 3;
    while (i < n) {
        placeCircle(circles[chain[a_node].circle_idx], circles[chain[b_node].circle_idx], &circles[i]);
        chain[i] = ChainNode { circle_idx: i, next: b_node, prev: a_node };

        let j = chain[b_node].next;
        let k = chain[a_node].prev;
        let sj = circles[chain[b_node].circle_idx].r;
        let sk = circles[chain[a_node].circle_idx].r;
        let collided = false;
        while (true) {
            if (sj <= sk) {
                if (circlesIntersect(circles[chain[j].circle_idx], circles[i])) {
                    b_node = j;
                    chain[a_node].next = b_node;
                    chain[b_node].prev = a_node;
                    collided = true;
                    break;
                }
                sj += circles[chain[j].circle_idx].r;
                j = chain[j].next;
            } else {
                if (circlesIntersect(circles[chain[k].circle_idx], circles[i])) {
                    a_node = k;
                    chain[a_node].next = b_node;
                    chain[b_node].prev = a_node;
                    collided = true;
                    break;
                }
                sk += circles[chain[k].circle_idx].r;
                k = chain[k].prev;
            }
            if (j == chain[k].next) break;
        }
        if (collided) continue;

        chain[a_node].next = i;
        chain[b_node].prev = i;
        b_node = i;

        let aa_score = chainScore(circles, chain, a_node);
        let cur = chain[i].next;
        while (cur != b_node) {
            const ca = chainScore(circles, chain, cur);
            if (ca < aa_score) {
                a_node = cur;
                aa_score = ca;
            }
            cur = chain[cur].next;
        }
        b_node = chain[a_node].next;
        i += 1;
    }

    let front = ManagedVec<Circle>.init(alloc);
    try front.push(circles[chain[b_node].circle_idx]);
    let cur_f = chain[b_node].next;
    while (cur_f != b_node) {
        try front.push(circles[chain[cur_f].circle_idx]);
        cur_f = chain[cur_f].next;
    }

    const enc = (try packEncloseRandom(alloc, front.items, rng)).?;
    for (idx of 0..n) {
        circles[idx].x -= enc.x;
        circles[idx].y -= enc.y;
    }
    return enc.r;
}

pub fn packSiblings(alloc: std.mem.Allocator, circles: *[]Circle): !f64 {
    let rng = Lcg {};
    return try packSiblingsRandom(alloc, circles, &rng);
}

pub struct PackLayout {
    pub dx: f64 = 1.0,
    pub dy: f64 = 1.0,
    pub padding: f64 = 0.0,

    pub fn layout(alloc: std.mem.Allocator, h: *Hierarchy): !void {
        let rng = Lcg {};
        const post = try h.postOrder(alloc, h.root);
        defer { unsafe { alloc.free(post); } }

        for (i of 0..post.len) {
            const idx = post[i];
            const ch = h.nodes.items[idx].children.items;
            if (ch.len == 0) {
                const v = h.nodes.items[idx].value;
                h.nodes.items[idx].r = if (v > 0.0) @sqrt(v) else 0.0;
            } else {
                let circles = try unsafe { alloc.alloc(Circle, ch.len) };
                defer { unsafe { alloc.free(circles); } }
                for (j of 0..ch.len) {
                    circles[j] = Circle { r: h.nodes.items[ch[j]].r + _.padding };
                }
                const rr = try packSiblingsRandom(alloc, circles, &rng);
                h.nodes.items[idx].r = rr;
                for (j of 0..ch.len) {
                    h.nodes.items[ch[j]].x = circles[j].x;
                    h.nodes.items[ch[j]].y = circles[j].y;
                }
            }
        }

        const root_r = h.nodes.items[h.root].r;
        const k = if (root_r > 0.0) @min(_.dx, _.dy) / (2.0 * root_r) else 1.0;
        h.nodes.items[h.root].x = _.dx / 2.0;
        h.nodes.items[h.root].y = _.dy / 2.0;
        h.nodes.items[h.root].r = root_r * k;

        const pre = try h.preOrder(alloc, h.root);
        defer { unsafe { alloc.free(pre); } }
        for (i of 1..pre.len) {
            const idx = pre[i];
            const p = h.nodes.items[idx].parent.?;
            h.nodes.items[idx].x = h.nodes.items[p].x + k * h.nodes.items[idx].x;
            h.nodes.items[idx].y = h.nodes.items[p].y + k * h.nodes.items[idx].y;
            h.nodes.items[idx].r *= k;
        }
    }
}
