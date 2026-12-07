// Type definitions for CP

import { Quadtree, NO_QUAD } from "./quadtree";
export class Lcg {
    state: u64,
    fn init(): Lcg;
    fn next(_: auto): f64;
}

export fn jiggle(rng: &mut Lcg): f64;
export class SimNode {
    index: usize,
    x: f64,
    y: f64,
    vx: f64,
    vy: f64,
    fx: f64?,
    fy: f64?,
    fn init(): SimNode;
    fn initAt(x: f64, y: f64): SimNode;
    fn initFixed(fx: f64, fy: f64): SimNode;
}

export class ForceCenter {
    cx: f64,
    cy: f64,
    str: f64,
    fn init(x: f64, y: f64): ForceCenter;
    fn setX(_: auto, val: f64): &mut ForceCenter;
    fn setY(_: auto, val: f64): &mut ForceCenter;
    fn setStrength(_: auto, val: f64): &mut ForceCenter;
    fn apply(_: auto, nodes: &mut []SimNode);
}

export class ForceCollide {
    radius_val: f64,
    radius_fn: NodeAccessor?,
    str: f64,
    iters: usize,
    radii: std.ArrayListUnmanaged(f64),
    fn init(radius: f64): ForceCollide;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setStrength(_: auto, val: f64): &mut ForceCollide;
    fn setIterations(_: auto, val: usize): &mut ForceCollide;
    fn initialize(_: auto, allocator: std.mem.Allocator, nodes: &[]SimNode): !void;
    fn apply(_: auto, allocator: std.mem.Allocator, nodes: &mut []SimNode, rng: &mut Lcg): !void;
    fn visitCollide(_: auto, tree: &Quadtree, qid: u32, x0: f64, y0: f64, x1: f64, y1: f64, nodes: &mut []SimNode, i: usize, xi: f64, yi: f64, ri: f64, ri2: f64, rng: &mut Lcg);
}

export class SimLink {
    source: usize,
    target: usize,
    index: usize,
    distance: f64?,
    strength: f64?,
}

export class ForceLink {
    links: std.ArrayListUnmanaged(SimLink),
    default_distance: f64,
    fixed_strength: f64?,
    iters: usize,
    bias: std.ArrayListUnmanaged(f64),
    strengths: std.ArrayListUnmanaged(f64),
    distances: std.ArrayListUnmanaged(f64),
    fn init(): ForceLink;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addLink(_: auto, allocator: std.mem.Allocator, source: usize, target: usize): !void;
    fn setDistance(_: auto, val: f64): &mut ForceLink;
    fn setStrength(_: auto, val: f64): &mut ForceLink;
    fn setIterations(_: auto, val: usize): &mut ForceLink;
    fn initialize(_: auto, allocator: std.mem.Allocator, nodes: &[]SimNode): !void;
    fn apply(_: auto, allocator: std.mem.Allocator, nodes: &mut []SimNode, alpha: f64, rng: &mut Lcg): !void;
}

export class ForceManyBody {
    str_val: f64,
    str_fn: NodeAccessor?,
    distance_min2: f64,
    distance_max2: f64,
    theta2: f64,
    strengths: std.ArrayListUnmanaged(f64),
    fn init(): ForceManyBody;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setStrength(_: auto, val: f64): &mut ForceManyBody;
    fn setDistanceMin(_: auto, val: f64): &mut ForceManyBody;
    fn setDistanceMax(_: auto, val: f64): &mut ForceManyBody;
    fn setTheta(_: auto, val: f64): &mut ForceManyBody;
    fn initialize(_: auto, allocator: std.mem.Allocator, nodes: &[]SimNode): !void;
    fn apply(_: auto, allocator: std.mem.Allocator, nodes: &mut []SimNode, alpha: f64, rng: &mut Lcg): !void;
    fn visitManyBody(_: auto, tree: &Quadtree, qid: u32, x1: f64, x2: f64, nodes: &mut []SimNode, i: usize, alpha: f64, rng: &mut Lcg);
}

export class ForceRadial {
    radius_val: f64,
    cx: f64,
    cy: f64,
    str_val: f64,
    radius_fn: NodeAccessor?,
    str_fn: NodeAccessor?,
    fn init(radius: f64, x: f64, y: f64): ForceRadial;
    fn setStrength(_: auto, val: f64): &mut ForceRadial;
    fn apply(_: auto, nodes: &mut []SimNode, alpha: f64);
}

export class ForceX {
    target_x: f64,
    str_val: f64,
    x_fn: NodeAccessor?,
    str_fn: NodeAccessor?,
    fn init(x: f64): ForceX;
    fn setStrength(_: auto, val: f64): &mut ForceX;
    fn apply(_: auto, nodes: &mut []SimNode, alpha: f64);
}

export class ForceY {
    target_y: f64,
    str_val: f64,
    y_fn: NodeAccessor?,
    str_fn: NodeAccessor?,
    fn init(y: f64): ForceY;
    fn setStrength(_: auto, val: f64): &mut ForceY;
    fn apply(_: auto, nodes: &mut []SimNode, alpha: f64);
}

export class NamedForce {
    name: &[]u8,
    force: Force,
}

export class ForceSimulation {
    nodes: []SimNode,
    alpha_val: f64,
    alpha_min: f64,
    alpha_decay: f64,
    alpha_target: f64,
    vel_decay: f64,
    rng: Lcg,
    forces: std.ArrayListUnmanaged(NamedForce),
    running: bool,
    on_tick: TickCallback?,
    on_end: TickCallback?,
    fn init(nodes: []SimNode): ForceSimulation;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn initializeNodes(_: auto);
    fn setVelocityDecay(_: auto, decay: f64);
    fn getVelocityDecay(_: auto): f64;
    fn stop(_: auto);
    fn restart(_: auto);
    fn addForce(_: auto, allocator: std.mem.Allocator, name: &[]u8, force: Force): !void;
    fn initSingleForce(_: auto, allocator: std.mem.Allocator, f: &mut Force): !void;
    fn removeForce(_: auto, allocator: std.mem.Allocator, name: &[]u8): bool;
    fn tick(_: auto, allocator: std.mem.Allocator, iterations: usize): !void;
    fn find(_: auto, x: f64, y: f64, radius: f64?): usize?;
}

export fn forceCenter(x: f64, y: f64): Force;
export fn forceCollide(radius: f64): Force;
export fn forceLink(): Force;
export fn forceManyBody(): Force;
export fn forceRadial(radius: f64, x: f64, y: f64): Force;
export fn forceX(x: f64): Force;
export fn forceY(y: f64): Force;
export fn forceSimulation(nodes: []SimNode): ForceSimulation;
