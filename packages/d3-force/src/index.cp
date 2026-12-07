// Source: npm/d3-force@3.0.1 (https://github.com/d3/d3-force, ISC) | Upstream LOC: 680 -> CP LOC: 726 (106.8%)
// Force-directed graph layout using velocity Verlet integration.

const std = @import("std");
import { Quadtree, NO_QUAD } from "./quadtree";

pub const ForceError = error{ NodeNotFound, OutOfMemory };
pub type NodeAccessor = fn(*const SimNode, usize): f64;
pub type TickCallback = fn(*ForceSimulation): void;

pub struct Lcg {
    state: u64 = 1,
    pub static fn init(): Lcg { return Lcg{ state: 1 }; }
    pub fn next(*_): f64 {
        _.state = (1664525 * _.state + 1013904223) % 4294967296;
        return @as(f64, @floatFromInt(_.state)) / 4294967296.0;
    }
}

pub fn jiggle(rng: *Lcg): f64 { return (rng.next() - 0.5) * 1e-6; }

pub struct SimNode {
    index: usize = 0,
    x: f64 = std.math.nan(f64),
    y: f64 = std.math.nan(f64),
    vx: f64 = std.math.nan(f64),
    vy: f64 = std.math.nan(f64),
    fx: f64? = null,
    fy: f64? = null,

    pub static fn init(): SimNode { return SimNode{}; }
    pub static fn initAt(x: f64, y: f64): SimNode { return SimNode{ x: x, y: y, vx: 0.0, vy: 0.0 }; }
    pub static fn initFixed(fx: f64, fy: f64): SimNode { return SimNode{ x: fx, y: fy, vx: 0.0, vy: 0.0, fx: fx, fy: fy }; }
}

pub struct ForceCenter {
    cx: f64 = 0.0,
    cy: f64 = 0.0,
    str: f64 = 1.0,

    pub static fn init(x: f64, y: f64): ForceCenter { return ForceCenter{ cx: x, cy: y, str: 1.0 }; }
    pub fn setX(*_, val: f64): *ForceCenter { _.cx = val; return _; }
    pub fn setY(*_, val: f64): *ForceCenter { _.cy = val; return _; }
    pub fn setStrength(*_, val: f64): *ForceCenter { _.str = val; return _; }

    pub fn apply(*_, nodes: *[]SimNode) {
        const n = nodes.*.len;
        if (n == 0) return;
        let sx: f64 = 0.0;
        let sy: f64 = 0.0;
        for (i of 0..n) { sx += nodes.*[i].x; sy += nodes.*[i].y; }
        const nf: f64 = @floatFromInt(n);
        sx = (sx / nf - _.cx) * _.str;
        sy = (sy / nf - _.cy) * _.str;
        for (i of 0..n) { nodes.*[i].x -= sx; nodes.*[i].y -= sy; }
    }
}

pub struct ForceCollide {
    radius_val: f64 = 1.0,
    radius_fn: NodeAccessor? = null,
    str: f64 = 1.0,
    iters: usize = 1,
    radii: std.ArrayListUnmanaged(f64) = .empty,

    pub static fn init(radius: f64): ForceCollide { return ForceCollide{ radius_val: radius }; }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.radii.deinit(allocator); }
    pub fn setStrength(*_, val: f64): *ForceCollide { _.str = val; return _; }
    pub fn setIterations(*_, val: usize): *ForceCollide { _.iters = val; return _; }

    pub fn initialize(*_, allocator: std.mem.Allocator, nodes: []const SimNode): void ! {
        _.radii.clearRetainingCapacity();
        try _.radii.ensureTotalCapacity(allocator, nodes.len);
        for (i of 0..nodes.len) {
            const r = if (_.radius_fn != null) _.radius_fn.?(&nodes[i], i) else _.radius_val;
            _.radii.appendAssumeCapacity(r);
        }
    }

    pub fn apply(*_, allocator: std.mem.Allocator, nodes: *[]SimNode, rng: *Lcg): void ! {
        const n = nodes.*.len;
        if (n == 0) return;
        if (_.radii.items.len != n) try _.initialize(allocator, nodes.*);
        let xs = try allocator.alloc(f64, n);
        defer allocator.free(xs);
        let ys = try allocator.alloc(f64, n);
        defer allocator.free(ys);

        for (k of 0.._.iters) {
            * = k;
            for (i of 0..n) { xs[i] = nodes.*[i].x + nodes.*[i].vx; ys[i] = nodes.*[i].y + nodes.*[i].vy; }
            let tree = Quadtree.init();
            defer tree.deinit(allocator);
            try tree.build(allocator, xs, ys);
            tree.prepareCollide(_.radii.items);
            if (tree.root == NO_QUAD) continue;
            for (i of 0..n) {
                const ri = _.radii.items[i];
                const xi = nodes.*[i].x + nodes.*[i].vx;
                const yi = nodes.*[i].y + nodes.*[i].vy;
                _.visitCollide(&tree, tree.root, tree.x0, tree.y0, tree.x1, tree.y1, nodes, i, xi, yi, ri, ri * ri, rng);
            }
        }
    }

    fn visitCollide(
        *_, tree: *const Quadtree, qid: u32, x0: f64, y0: f64, x1: f64, y1: f64,
        nodes: *[]SimNode, i: usize, xi: f64, yi: f64, ri: f64, ri2: f64, rng: *Lcg,
    ) {
        const q = tree.quads.items[qid];
        const r_sum = ri + q.r;
        if (q.is_leaf) {
            let cur = qid;
            while (cur != NO_QUAD) {
                const leaf = tree.quads.items[cur];
                const j: usize = leaf.data_idx;
                if (j > i) {
                    const rj = _.radii.items[j];
                    const r = ri + rj;
                    let dx = xi - nodes.*[j].x - nodes.*[j].vx;
                    let dy = yi - nodes.*[j].y - nodes.*[j].vy;
                    let l = dx * dx + dy * dy;
                    if (l < r * r) {
                        if (dx == 0.0) { dx = jiggle(rng); l += dx * dx; }
                        if (dy == 0.0) { dy = jiggle(rng); l += dy * dy; }
                        const dist = @sqrt(l);
                        const factor = (r - dist) / dist * _.str;
                        dx *= factor;
                        dy *= factor;
                        const rj2 = rj * rj;
                        const frac = rj2 / (ri2 + rj2);
                        nodes.*[i].vx += dx * frac;
                        nodes.*[i].vy += dy * frac;
                        nodes.*[j].vx -= dx * (1.0 - frac);
                        nodes.*[j].vy -= dy * (1.0 - frac);
                    }
                }
                cur = leaf.next_leaf;
            }
            return;
        }
        if (x0 > xi + r_sum || x1 < xi - r_sum || y0 > yi + r_sum || y1 < yi - r_sum) return;
        const xm = (x0 + x1) * 0.5;
        const ym = (y0 + y1) * 0.5;
        if (q.children[0] != NO_QUAD) _.visitCollide(tree, q.children[0], x0, y0, xm, ym, nodes, i, xi, yi, ri, ri2, rng);
        if (q.children[1] != NO_QUAD) _.visitCollide(tree, q.children[1], xm, y0, x1, ym, nodes, i, xi, yi, ri, ri2, rng);
        if (q.children[2] != NO_QUAD) _.visitCollide(tree, q.children[2], x0, ym, xm, y1, nodes, i, xi, yi, ri, ri2, rng);
        if (q.children[3] != NO_QUAD) _.visitCollide(tree, q.children[3], xm, ym, x1, y1, nodes, i, xi, yi, ri, ri2, rng);
    }
}

pub struct SimLink {
    source: usize,
    target: usize,
    index: usize = 0,
    distance: f64? = null,
    strength: f64? = null,
}

pub struct ForceLink {
    links: std.ArrayListUnmanaged(SimLink) = .empty,
    default_distance: f64 = 30.0,
    fixed_strength: f64? = null,
    iters: usize = 1,
    bias: std.ArrayListUnmanaged(f64) = .empty,
    strengths: std.ArrayListUnmanaged(f64) = .empty,
    distances: std.ArrayListUnmanaged(f64) = .empty,

    pub static fn init(): ForceLink { return ForceLink{}; }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.links.deinit(allocator);
        _.bias.deinit(allocator);
        _.strengths.deinit(allocator);
        _.distances.deinit(allocator);
    }
    pub fn addLink(*_, allocator: std.mem.Allocator, source: usize, target: usize): void ! {
        try _.links.append(allocator, SimLink{ source: source, target: target, index: _.links.items.len });
    }
    pub fn setDistance(*_, val: f64): *ForceLink { _.default_distance = val; return _; }
    pub fn setStrength(*_, val: f64): *ForceLink { _.fixed_strength = val; return _; }
    pub fn setIterations(*_, val: usize): *ForceLink { _.iters = val; return _; }

    pub fn initialize(*_, allocator: std.mem.Allocator, nodes: []const SimNode): void ! {
        const n = nodes.len;
        const m = _.links.items.len;
        let count = try allocator.alloc(usize, n);
        defer allocator.free(count);
        @memset(count, 0);
        for (i of 0..m) {
            _.links.items[i].index = i;
            const s = _.links.items[i].source;
            const t = _.links.items[i].target;
            if (s >= n || t >= n) return ForceError.NodeNotFound;
            count[s] += 1;
            count[t] += 1;
        }
        _.bias.clearRetainingCapacity();
        _.strengths.clearRetainingCapacity();
        _.distances.clearRetainingCapacity();
        try _.bias.ensureTotalCapacity(allocator, m);
        try _.strengths.ensureTotalCapacity(allocator, m);
        try _.distances.ensureTotalCapacity(allocator, m);
        for (lnk of _.links.items) {
            const cs: f64 = @floatFromInt(count[lnk.source]);
            const ct: f64 = @floatFromInt(count[lnk.target]);
            _.bias.appendAssumeCapacity(cs / (cs + ct));
            _.strengths.appendAssumeCapacity(lnk.strength ?? _.fixed_strength ?? (1.0 / @min(cs, ct)));
            _.distances.appendAssumeCapacity(lnk.distance ?? _.default_distance);
        }
    }

    pub fn apply(*_, allocator: std.mem.Allocator, nodes: *[]SimNode, alpha: f64, rng: *Lcg): void ! {
        const m = _.links.items.len;
        if (m == 0) return;
        if (_.bias.items.len != m) try _.initialize(allocator, nodes.*);
        for (k of 0.._.iters) {
            * = k;
            for (i of 0..m) {
                const lnk = _.links.items[i];
                let dx = nodes.*[lnk.target].x + nodes.*[lnk.target].vx - nodes.*[lnk.source].x - nodes.*[lnk.source].vx;
                if (dx == 0.0) dx = jiggle(rng);
                let dy = nodes.*[lnk.target].y + nodes.*[lnk.target].vy - nodes.*[lnk.source].y - nodes.*[lnk.source].vy;
                if (dy == 0.0) dy = jiggle(rng);
                let l = @sqrt(dx * dx + dy * dy);
                l = (l - _.distances.items[i]) / l * alpha * _.strengths.items[i];
                dx *= l;
                dy *= l;
                const b = _.bias.items[i];
                nodes.*[lnk.target].vx -= dx * b;
                nodes.*[lnk.target].vy -= dy * b;
                nodes.*[lnk.source].vx += dx * (1.0 - b);
                nodes.*[lnk.source].vy += dy * (1.0 - b);
            }
        }
    }
}

pub struct ForceManyBody {
    str_val: f64 = -30.0,
    str_fn: NodeAccessor? = null,
    distance_min2: f64 = 1.0,
    distance_max2: f64 = std.math.inf(f64),
    theta2: f64 = 0.81,
    strengths: std.ArrayListUnmanaged(f64) = .empty,

    pub static fn init(): ForceManyBody { return ForceManyBody{}; }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.strengths.deinit(allocator); }
    pub fn setStrength(*_, val: f64): *ForceManyBody { _.str_val = val; return _; }
    pub fn setDistanceMin(*_, val: f64): *ForceManyBody { _.distance_min2 = val * val; return _; }
    pub fn setDistanceMax(*_, val: f64): *ForceManyBody { _.distance_max2 = val * val; return _; }
    pub fn setTheta(*_, val: f64): *ForceManyBody { _.theta2 = val * val; return _; }

    pub fn initialize(*_, allocator: std.mem.Allocator, nodes: []const SimNode): void ! {
        _.strengths.clearRetainingCapacity();
        try _.strengths.ensureTotalCapacity(allocator, nodes.len);
        for (i of 0..nodes.len) {
            const s = if (_.str_fn != null) _.str_fn.?(&nodes[i], i) else _.str_val;
            _.strengths.appendAssumeCapacity(s);
        }
    }

    pub fn apply(*_, allocator: std.mem.Allocator, nodes: *[]SimNode, alpha: f64, rng: *Lcg): void ! {
        const n = nodes.*.len;
        if (n == 0) return;
        if (_.strengths.items.len != n) try _.initialize(allocator, nodes.*);
        let xs = try allocator.alloc(f64, n);
        defer allocator.free(xs);
        let ys = try allocator.alloc(f64, n);
        defer allocator.free(ys);
        for (i of 0..n) { xs[i] = nodes.*[i].x; ys[i] = nodes.*[i].y; }
        let tree = Quadtree.init();
        defer tree.deinit(allocator);
        try tree.build(allocator, xs, ys);
        tree.accumulateManyBody(_.strengths.items);
        if (tree.root == NO_QUAD) return;
        for (i of 0..n) _.visitManyBody(&tree, tree.root, tree.x0, tree.x1, nodes, i, alpha, rng);
    }

    fn visitManyBody(
        *_, tree: *const Quadtree, qid: u32, x1: f64, x2: f64,
        nodes: *[]SimNode, i: usize, alpha: f64, rng: *Lcg,
    ) {
        const q = tree.quads.items[qid];
        if (q.value == 0.0) return;
        let dx = q.x - nodes.*[i].x;
        let dy = q.y - nodes.*[i].y;
        const w = x2 - x1;
        let l = dx * dx + dy * dy;

        if (w * w / _.theta2 < l) {
            if (l < _.distance_max2) {
                if (dx == 0.0) { dx = jiggle(rng); l += dx * dx; }
                if (dy == 0.0) { dy = jiggle(rng); l += dy * dy; }
                if (l < _.distance_min2) l = @sqrt(_.distance_min2 * l);
                nodes.*[i].vx += dx * q.value * alpha / l;
                nodes.*[i].vy += dy * q.value * alpha / l;
            }
            return;
        }
        if (!q.is_leaf) {
            const xm = (x1 + x2) * 0.5;
            if (q.children[0] != NO_QUAD) _.visitManyBody(tree, q.children[0], x1, xm, nodes, i, alpha, rng);
            if (q.children[1] != NO_QUAD) _.visitManyBody(tree, q.children[1], xm, x2, nodes, i, alpha, rng);
            if (q.children[2] != NO_QUAD) _.visitManyBody(tree, q.children[2], x1, xm, nodes, i, alpha, rng);
            if (q.children[3] != NO_QUAD) _.visitManyBody(tree, q.children[3], xm, x2, nodes, i, alpha, rng);
            return;
        }
        if (l >= _.distance_max2) return;
        if (q.data_idx != @as(u32, @intCast(i)) || q.next_leaf != NO_QUAD) {
            if (dx == 0.0) { dx = jiggle(rng); l += dx * dx; }
            if (dy == 0.0) { dy = jiggle(rng); l += dy * dy; }
            if (l < _.distance_min2) l = @sqrt(_.distance_min2 * l);
        }
        let cur = qid;
        while (cur != NO_QUAD) {
            const leaf = tree.quads.items[cur];
            const j: usize = leaf.data_idx;
            if (j != i) {
                const k = _.strengths.items[j] * alpha / l;
                nodes.*[i].vx += dx * k;
                nodes.*[i].vy += dy * k;
            }
            cur = leaf.next_leaf;
        }
    }
}

pub struct ForceRadial {
    radius_val: f64 = 0.0,
    cx: f64 = 0.0,
    cy: f64 = 0.0,
    str_val: f64 = 0.1,
    radius_fn: NodeAccessor? = null,
    str_fn: NodeAccessor? = null,

    pub static fn init(radius: f64, x: f64, y: f64): ForceRadial { return ForceRadial{ radius_val: radius, cx: x, cy: y, str_val: 0.1 }; }
    pub fn setStrength(*_, val: f64): *ForceRadial { _.str_val = val; return _; }

    pub fn apply(*_, nodes: *[]SimNode, alpha: f64) {
        for (i of 0..nodes.*.len) {
            const rad = if (_.radius_fn != null) _.radius_fn.?(&nodes.*[i], i) else _.radius_val;
            if (std.math.isNan(rad)) continue;
            const st = if (_.str_fn != null) _.str_fn.?(&nodes.*[i], i) else _.str_val;
            let dx = nodes.*[i].x - _.cx;
            let dy = nodes.*[i].y - _.cy;
            if (dx == 0.0) dx = 1e-6;
            if (dy == 0.0) dy = 1e-6;
            const r = @sqrt(dx * dx + dy * dy);
            const k = (rad - r) * st * alpha / r;
            nodes.*[i].vx += dx * k;
            nodes.*[i].vy += dy * k;
        }
    }
}

pub struct ForceX {
    target_x: f64 = 0.0,
    str_val: f64 = 0.1,
    x_fn: NodeAccessor? = null,
    str_fn: NodeAccessor? = null,

    pub static fn init(x: f64): ForceX { return ForceX{ target_x: x, str_val: 0.1 }; }
    pub fn setStrength(*_, val: f64): *ForceX { _.str_val = val; return _; }

    pub fn apply(*_, nodes: *[]SimNode, alpha: f64) {
        for (i of 0..nodes.*.len) {
            const tx = if (_.x_fn != null) _.x_fn.?(&nodes.*[i], i) else _.target_x;
            if (std.math.isNan(tx)) continue;
            const st = if (_.str_fn != null) _.str_fn.?(&nodes.*[i], i) else _.str_val;
            nodes.*[i].vx += (tx - nodes.*[i].x) * st * alpha;
        }
    }
}

pub struct ForceY {
    target_y: f64 = 0.0,
    str_val: f64 = 0.1,
    y_fn: NodeAccessor? = null,
    str_fn: NodeAccessor? = null,

    pub static fn init(y: f64): ForceY { return ForceY{ target_y: y, str_val: 0.1 }; }
    pub fn setStrength(*_, val: f64): *ForceY { _.str_val = val; return _; }

    pub fn apply(*_, nodes: *[]SimNode, alpha: f64) {
        for (i of 0..nodes.*.len) {
            const ty = if (_.y_fn != null) _.y_fn.?(&nodes.*[i], i) else _.target_y;
            if (std.math.isNan(ty)) continue;
            const st = if (_.str_fn != null) _.str_fn.?(&nodes.*[i], i) else _.str_val;
            nodes.*[i].vy += (ty - nodes.*[i].y) * st * alpha;
        }
    }
}

pub const Force = union(enum) {
    center: ForceCenter,
    collide: ForceCollide,
    link: ForceLink,
    many_body: ForceManyBody,
    radial: ForceRadial,
    x: ForceX,
    y: ForceY,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .collide => |*f| f.deinit(allocator),
            .link => |*f| f.deinit(allocator),
            .many_body => |*f| f.deinit(allocator),
            else => {},
        }
    }
};

pub struct NamedForce { name: []const u8, force: Force }

pub struct ForceSimulation {
    nodes: []SimNode,
    alpha_val: f64 = 1.0,
    alpha_min: f64 = 0.001,
    alpha_decay: f64 = 0.022762779044252546,
    alpha_target: f64 = 0.0,
    vel_decay: f64 = 0.6,
    rng: Lcg = Lcg.init(),
    forces: std.ArrayListUnmanaged(NamedForce) = .empty,
    running: bool = true,
    on_tick: TickCallback? = null,
    on_end: TickCallback? = null,

    pub static fn init(nodes: []SimNode): ForceSimulation {
        let sim = ForceSimulation{ nodes: nodes, alpha_decay: 1.0 - std.math.pow(f64, 0.001, 1.0 / 300.0) };
        sim.initializeNodes();
        return sim;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*nf of _.forces.items) nf.force.deinit(allocator);
        _.forces.deinit(allocator);
    }

    pub fn initializeNodes(*_) {
        const initial_angle = std.math.pi * (3.0 - @sqrt(5.0));
        for (i of 0.._.nodes.len) {
            _.nodes[i].index = i;
            if (fx := _.nodes[i].fx) _.nodes[i].x = fx;
            if (fy := _.nodes[i].fy) _.nodes[i].y = fy;
            if (std.math.isNan(_.nodes[i].x) || std.math.isNan(_.nodes[i].y)) {
                const fi: f64 = @floatFromInt(i);
                const radius = 10.0 * @sqrt(0.5 + fi);
                const angle = fi * initial_angle;
                _.nodes[i].x = radius * @cos(angle);
                _.nodes[i].y = radius * @sin(angle);
            }
            if (std.math.isNan(_.nodes[i].vx) || std.math.isNan(_.nodes[i].vy)) {
                _.nodes[i].vx = 0.0;
                _.nodes[i].vy = 0.0;
            }
        }
    }

    pub fn setVelocityDecay(*_, decay: f64) { _.vel_decay = 1.0 - decay; }
    pub fn getVelocityDecay(*_): f64 { return 1.0 - _.vel_decay; }
    pub fn stop(*_) { _.running = false; }
    pub fn restart(*_) { _.running = true; }

    pub fn addForce(*_, allocator: std.mem.Allocator, name: []const u8, force: Force): void ! {
        for (i of 0.._.forces.items.len) {
            if (std.mem.eql(u8, _.forces.items[i].name, name)) {
                _.forces.items[i].force.deinit(allocator);
                _.forces.items[i].force = force;
                try _.initSingleForce(allocator, &_.forces.items[i].force);
                return;
            }
        }
        try _.forces.append(allocator, NamedForce{ name: name, force: force });
        try _.initSingleForce(allocator, &_.forces.items[_.forces.items.len - 1].force);
    }

    fn initSingleForce(*_, allocator: std.mem.Allocator, f: *Force): void ! {
        switch (f.*) {
            .collide => |*fc| try fc.initialize(allocator, _.nodes),
            .link => |*fl| try fl.initialize(allocator, _.nodes),
            .many_body => |*fm| try fm.initialize(allocator, _.nodes),
            else => {},
        }
    }

    pub fn removeForce(*_, allocator: std.mem.Allocator, name: []const u8): bool {
        for (i of 0.._.forces.items.len) {
            if (std.mem.eql(u8, _.forces.items[i].name, name)) {
                _.forces.items[i].force.deinit(allocator);
                * = _.forces.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn tick(*_, allocator: std.mem.Allocator, iterations: usize): void ! {
        for (k of 0..iterations) {
            * = k;
            _.alpha_val += (_.alpha_target - _.alpha_val) * _.alpha_decay;
            for (*nf of _.forces.items) {
                switch (nf.force) {
                    .center => |*fc| fc.apply(&_.nodes),
                    .collide => |*fc| try fc.apply(allocator, &_.nodes, &_.rng),
                    .link => |*fl| try fl.apply(allocator, &_.nodes, _.alpha_val, &_.rng),
                    .many_body => |*fm| try fm.apply(allocator, &_.nodes, _.alpha_val, &_.rng),
                    .radial => |*fr| fr.apply(&_.nodes, _.alpha_val),
                    .x => |*fx| fx.apply(&_.nodes, _.alpha_val),
                    .y => |*fy| fy.apply(&_.nodes, _.alpha_val),
                }
            }
            for (*node of _.nodes) {
                if (fx := node.fx) { node.x = fx; node.vx = 0.0; } else { node.vx *= _.vel_decay; node.x += node.vx; }
                if (fy := node.fy) { node.y = fy; node.vy = 0.0; } else { node.vy *= _.vel_decay; node.y += node.vy; }
            }
            if (cb := _.on_tick) cb(_);
        }
        if (_.alpha_val < _.alpha_min && _.running) {
            _.running = false;
            if (cb := _.on_end) cb(_);
        }
    }

    pub fn find(*_, x: f64, y: f64, radius: f64?): usize? {
        let best_r2 = if (radius != null) radius.? * radius.? else std.math.inf(f64);
        let closest: usize? = null;
        for (i of 0.._.nodes.len) {
            const dx = x - _.nodes[i].x;
            const dy = y - _.nodes[i].y;
            const d2 = dx * dx + dy * dy;
            if (d2 < best_r2) { best_r2 = d2; closest = i; }
        }
        return closest;
    }
}

pub fn forceCenter(x: f64, y: f64): Force { return Force{ .center = ForceCenter.init(x, y) }; }
pub fn forceCollide(radius: f64): Force { return Force{ .collide = ForceCollide.init(radius) }; }
pub fn forceLink(): Force { return Force{ .link = ForceLink.init() }; }
pub fn forceManyBody(): Force { return Force{ .many_body = ForceManyBody.init() }; }
pub fn forceRadial(radius: f64, x: f64, y: f64): Force { return Force{ .radial = ForceRadial.init(radius, x, y) }; }
pub fn forceX(x: f64): Force { return Force{ .x = ForceX.init(x) }; }
pub fn forceY(y: f64): Force { return Force{ .y = ForceY.init(y) }; }
pub fn forceSimulation(nodes: []SimNode): ForceSimulation { return ForceSimulation.init(nodes); }
