const std = @import("std");
import { Hierarchy } from "./node.cp";

pub const SeparationFn = *const fn (*const Hierarchy, usize, usize) f64;

pub fn defaultClusterSeparation(h: *const Hierarchy, a: usize, b: usize): f64 {
    return if (h.nodes.items[a].parent == h.nodes.items[b].parent) 1.0 else 2.0;
}

pub fn defaultTreeSeparation(h: *const Hierarchy, a: usize, b: usize): f64 {
    const same = h.nodes.items[a].parent == h.nodes.items[b].parent;
    const d = h.nodes.items[a].depth;
    if (d == 0) return if (same) 1.0 else 2.0;
    return (if (same) 1.0 else 2.0) / @as(f64, @floatFromInt(d));
}

fn leafLeft(h: *const Hierarchy, start: usize): usize {
    let cur = start;
    while (h.nodes.items[cur].children.items.len > 0) {
        cur = h.nodes.items[cur].children.items[0];
    }
    return cur;
}

fn leafRight(h: *const Hierarchy, start: usize): usize {
    let cur = start;
    while (h.nodes.items[cur].children.items.len > 0) {
        const ch = h.nodes.items[cur].children.items;
        cur = ch[ch.len - 1];
    }
    return cur;
}

pub struct ClusterLayout {
    pub dx: f64 = 1.0,
    pub dy: f64 = 1.0,
    pub use_node_size: bool = false,
    pub separation: (*const fn (*const Hierarchy, usize, usize) f64)? = null,

    fn sep(h: *const Hierarchy, a: usize, b: usize): f64 {
        if (_.separation != null) return _.separation.?(h, a, b);
        return defaultClusterSeparation(h, a, b);
    }

    pub fn layout(alloc: std.mem.Allocator, h: *Hierarchy): !void {
        const post = try h.postOrder(alloc, h.root);
        defer { unsafe { alloc.free(post); } }

        let prev_leaf: usize? = null;
        let x: f64 = 0.0;
        for (i of 0..post.len) {
            const idx = post[i];
            const ch = h.nodes.items[idx].children.items;
            if (ch.len > 0) {
                let sum_x: f64 = 0.0;
                let max_y: f64 = 0.0;
                for (j of 0..ch.len) {
                    sum_x += h.nodes.items[ch[j]].x;
                    if (h.nodes.items[ch[j]].y > max_y) max_y = h.nodes.items[ch[j]].y;
                }
                h.nodes.items[idx].x = sum_x / @as(f64, @floatFromInt(ch.len));
                h.nodes.items[idx].y = 1.0 + max_y;
            } else {
                if (prev_leaf != null) {
                    x += _.sep(h, idx, prev_leaf.?);
                } else {
                    x = 0.0;
                }
                h.nodes.items[idx].x = x;
                h.nodes.items[idx].y = 0.0;
                prev_leaf = idx;
            }
        }

        const left = leafLeft(h, h.root);
        const right = leafRight(h, h.root);
        const x0 = h.nodes.items[left].x - _.sep(h, left, right) / 2.0;
        const x1 = h.nodes.items[right].x + _.sep(h, right, left) / 2.0;
        const root_x = h.nodes.items[h.root].x;
        const root_y = h.nodes.items[h.root].y;

        for (i of 0..post.len) {
            const idx = post[i];
            if (_.use_node_size) {
                h.nodes.items[idx].x = (h.nodes.items[idx].x - root_x) * _.dx;
                h.nodes.items[idx].y = (root_y - h.nodes.items[idx].y) * _.dy;
            } else {
                const denom = x1 - x0;
                h.nodes.items[idx].x = if (denom != 0.0) (h.nodes.items[idx].x - x0) / denom * _.dx else 0.5 * _.dx;
                h.nodes.items[idx].y = if (root_y != 0.0) (1.0 - h.nodes.items[idx].y / root_y) * _.dy else _.dy;
            }
        }
    }
}

struct TreeAux {
    node_idx: usize,
    parent: usize? = null,
    sibling_idx: usize = 0,
    z: f64 = 0.0,
    m: f64 = 0.0,
    c: f64 = 0.0,
    s: f64 = 0.0,
    t: usize? = null,
    a: usize = 0,
    first_child: usize? = null,
    child_count: usize = 0,
}

fn nextLeft(aux: []const TreeAux, v: usize): usize? {
    if (aux[v].child_count > 0) return aux[v].first_child;
    return aux[v].t;
}

fn nextRight(aux: []const TreeAux, v: usize): usize? {
    if (aux[v].child_count > 0) return aux[v].first_child.? + aux[v].child_count - 1;
    return aux[v].t;
}

fn moveSubtree(aux: *[]TreeAux, wm: usize, wp: usize, shift: f64) {
    const subtrees = @as(f64, @floatFromInt(aux[wp].sibling_idx - aux[wm].sibling_idx));
    if (subtrees == 0.0) return;
    aux[wp].c -= shift / subtrees;
    aux[wp].s += shift;
    aux[wm].c += shift / subtrees;
    aux[wp].z += shift;
    aux[wp].m += shift;
}

fn executeShifts(aux: *[]TreeAux, v: usize) {
    if (aux[v].child_count == 0) return;
    let shift: f64 = 0.0;
    let change: f64 = 0.0;
    const fc = aux[v].first_child.?;
    let k: usize = aux[v].child_count;
    while (k > 0) {
        k -= 1;
        const w = fc + k;
        aux[w].z += shift;
        aux[w].m += shift;
        change += aux[w].c;
        shift += aux[w].s + change;
    }
}

fn nextAncestor(aux: []const TreeAux, vim: usize, v: usize, ancestor: usize): usize {
    const a_cand = aux[vim].a;
    if (aux[a_cand].parent == aux[v].parent) return a_cand;
    return ancestor;
}

pub struct TreeLayout {
    pub dx: f64 = 1.0,
    pub dy: f64 = 1.0,
    pub use_node_size: bool = false,
    pub separation: (*const fn (*const Hierarchy, usize, usize) f64)? = null,

    fn sep(h: *const Hierarchy, a: usize, b: usize): f64 {
        if (_.separation != null) return _.separation.?(h, a, b);
        return defaultTreeSeparation(h, a, b);
    }

    fn apportion(h: *const Hierarchy, aux: *[]TreeAux, v: usize, default_ancestor: usize): usize {
        if (aux[v].sibling_idx == 0) return default_ancestor;
        const w = v - 1;
        let vip = v;
        let vop = v;
        let vim = w;
        let vom = aux[aux[vip].parent.?].first_child.?;
        let sip = aux[vip].m;
        let sop = aux[vop].m;
        let sim = aux[vim].m;
        let som = aux[vom].m;
        let anc = default_ancestor;

        while (true) {
            const nr = nextRight(aux, vim);
            const nl = nextLeft(aux, vip);
            if (nr == null || nl == null) break;
            vim = nr.?;
            vip = nl.?;
            vom = nextLeft(aux, vom).?;
            vop = nextRight(aux, vop).?;
            aux[vop].a = v;
            const shift = aux[vim].z + sim - aux[vip].z - sip + _.sep(h, aux[vim].node_idx, aux[vip].node_idx);
            if (shift > 0.0) {
                moveSubtree(aux, nextAncestor(aux, vim, v, anc), v, shift);
                sip += shift;
                sop += shift;
            }
            sim += aux[vim].m;
            sip += aux[vip].m;
            som += aux[vom].m;
            sop += aux[vop].m;
        }
        if (nextRight(aux, vim) != null && nextRight(aux, vop) == null) {
            aux[vop].t = nextRight(aux, vim);
            aux[vop].m += sim - sop;
        }
        if (nextLeft(aux, vip) != null && nextLeft(aux, vom) == null) {
            aux[vom].t = nextLeft(aux, vip);
            aux[vom].m += sip - som;
            anc = v;
        }
        return anc;
    }

    pub fn layout(alloc: std.mem.Allocator, h: *Hierarchy): !void {
        const n = h.nodes.items.len;
        if (n == 0) return;

        // Build BFS-ordered auxiliary tree so siblings are contiguous
        let aux = try unsafe { alloc.alloc(TreeAux, n) };
        defer { unsafe { alloc.free(aux); } }
        aux[0] = TreeAux { node_idx: h.root, a: 0 };
        let count: usize = 1;
        let head: usize = 0;
        while (head < count) {
            const cur_node = aux[head].node_idx;
            const ch = h.nodes.items[cur_node].children.items;
            if (ch.len > 0) {
                aux[head].first_child = count;
                aux[head].child_count = ch.len;
                for (j of 0..ch.len) {
                    aux[count] = TreeAux {
                        node_idx: ch[j],
                        parent: head,
                        sibling_idx: j,
                        a: count,
                    };
                    count += 1;
                }
            }
            head += 1;
        }

        // First walk (post-order: reverse BFS order is valid post-order!)
        let idx: usize = count;
        while (idx > 0) {
            idx -= 1;
            const v = idx;
            if (aux[v].child_count > 0) {
                const fc = aux[v].first_child.?;
                const cc = aux[v].child_count;
                let default_anc = fc;
                for (j of 0..cc) {
                    default_anc = _.apportion(h, aux, fc + @as(usize, @intCast(j)), default_anc);
                }
                executeShifts(aux, v);
                const midpoint = 0.5 * (aux[fc].z + aux[fc + cc - 1].z);
                if (aux[v].sibling_idx > 0) {
                    const w = v - 1;
                    aux[v].z = aux[w].z + _.sep(h, aux[v].node_idx, aux[w].node_idx);
                    aux[v].m = aux[v].z - midpoint;
                } else {
                    aux[v].z = midpoint;
                }
            } else if (aux[v].sibling_idx > 0) {
                const w = v - 1;
                aux[v].z = aux[w].z + _.sep(h, aux[v].node_idx, aux[w].node_idx);
            }
        }

        // Second walk (pre-order: forward BFS order)
        for (v of 0..count) {
            const pm = if (aux[v].parent != null) aux[aux[v].parent.?].m else 0.0;
            const node_i = aux[v].node_idx;
            h.nodes.items[node_i].x = aux[v].z + pm;
            aux[v].m += pm;
            h.nodes.items[node_i].y = @as(f64, @floatFromInt(h.nodes.items[node_i].depth));
        }

        let left_i = aux[0].node_idx;
        let right_i = aux[0].node_idx;
        let bottom_i = aux[0].node_idx;
        for (v of 0..count) {
            const ni = aux[v].node_idx;
            if (h.nodes.items[ni].x < h.nodes.items[left_i].x) left_i = ni;
            if (h.nodes.items[ni].x > h.nodes.items[right_i].x) right_i = ni;
            if (h.nodes.items[ni].depth > h.nodes.items[bottom_i].depth) bottom_i = ni;
        }

        const s = if (left_i == right_i) 1.0 else _.sep(h, left_i, right_i) / 2.0;
        const tx = s - h.nodes.items[left_i].x;
        const kx = _.dx / (h.nodes.items[right_i].x + s + tx);
        const max_depth = h.nodes.items[bottom_i].depth;
        const ky = _.dy / @as(f64, @floatFromInt(if (max_depth > 0) max_depth else 1));
        const root_x = h.nodes.items[h.root].x;

        for (v of 0..count) {
            const ni = aux[v].node_idx;
            if (_.use_node_size) {
                h.nodes.items[ni].x = (h.nodes.items[ni].x - root_x) * _.dx;
                h.nodes.items[ni].y = @as(f64, @floatFromInt(h.nodes.items[ni].depth)) * _.dy;
            } else {
                h.nodes.items[ni].x = (h.nodes.items[ni].x + tx) * kx;
                h.nodes.items[ni].y = @as(f64, @floatFromInt(h.nodes.items[ni].depth)) * ky;
            }
        }
    }
}
