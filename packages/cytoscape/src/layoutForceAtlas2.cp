// Cytoscape ForceAtlas2 Physics Layout (Jacomy et al. 2014):
// LinLog mode, Hub Dissuasion, Gravity & Strong Gravity, Prevent Overlap, Adaptive Swing/Traction Speed
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { defaultEdgeWeight } from "./algorithmsShortestPath.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";
import { Rng } from "./util.cp";

pub struct ForceAtlas2Options {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub iterations: usize = 200,
    pub linLogMode: bool = false,
    pub outboundAttractionDistribution: bool = false,
    pub adjustSizes: bool = false,
    pub edgeWeightInfluence: f64 = 1.0,
    pub scalingRatio: f64 = 2.0,
    pub strongGravityMode: bool = false,
    pub gravity: f64 = 1.0,
    pub jitterTolerance: f64 = 1.0,
    pub seed: u64 = 2024,
}

pub fn runForceAtlas2Layout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: ForceAtlas2Options,
): !LayoutRunStats {
    const total = store.elements.items.len;
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    let elemToLocal = try unsafe { allocator.alloc(usize, total) };
    defer { unsafe { allocator.free(elemToLocal); } }
    @memset(elemToLocal, NO_ELEM);

    let pos = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(pos); } }
    let force = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(force); } }
    let oldForce = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(oldForce); } }
    let mass = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(mass); } }
    let radii = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(radii); } }

    let rng = Rng.init(opts.seed);
    let totalMass: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        const elemIdx = nodes.items[i];
        elemToLocal[elemIdx] = i;
        const e = &store.elements.items[elemIdx];
        if (e.position.x == 0.0 && e.position.y == 0.0) {
            pos[i] = Point{
                x: rng.nextRangeF64(opts.bounds.x1, opts.bounds.x2()),
                y: rng.nextRangeF64(opts.bounds.y1, opts.bounds.y2()),
            };
        } else {
            pos[i] = e.position;
        }
        oldForce[i] = Point.zero();
        mass[i] = @as(f64, @floatFromInt(store.nodeDegree(elemIdx, false))) + 1.0;
        totalMass += mass[i];
        radii[i] = @max(e.width, e.height) * 0.5;
        i += 1;
    }

    const outboundAttComp: f64 = if (opts.outboundAttractionDistribution && n > 0)
        totalMass / @as(f64, @floatFromInt(n))
    else
        1.0;

    const center = opts.bounds.center();
    let speed: f64 = 1.0;
    const speedEfficiency: f64 = 1.0;

    let iter: usize = 0;
    while (iter < opts.iterations) {
        @memset(force, Point.zero());

        // 1. Repulsion (degree-weighted mass_i * mass_j * scalingRatio / dist)
        i = 0;
        while (i < n) {
            let j = i + 1;
            while (j < n) {
                let dx = pos[i].x - pos[j].x;
                let dy = pos[i].y - pos[j].y;
                let d = @sqrt(dx * dx + dy * dy);
                if (d < 1e-4) {
                    dx = 0.01;
                    dy = 0.01;
                    d = 0.01414;
                }
                let factor: f64 = 0.0;
                if (opts.adjustSizes) {
                    const effD = d - radii[i] - radii[j];
                    if (effD > 0.0) {
                        factor = opts.scalingRatio * mass[i] * mass[j] / (effD * d);
                    } else {
                        factor = 100.0 * opts.scalingRatio * mass[i] * mass[j] / d;
                    }
                } else {
                    factor = opts.scalingRatio * mass[i] * mass[j] / (d * d);
                }
                const fx = dx * factor;
                const fy = dy * factor;
                force[i].x += fx;
                force[i].y += fy;
                force[j].x -= fx;
                force[j].y -= fy;
                j += 1;
            }
            i += 1;
        }

        // 2. Gravity
        i = 0;
        while (i < n) {
            const dx = center.x - pos[i].x;
            const dy = center.y - pos[i].y;
            const d = @sqrt(dx * dx + dy * dy);
            if (d > 1e-6) {
                const factor = if (opts.strongGravityMode)
                    opts.scalingRatio * mass[i] * opts.gravity
                else
                    (opts.scalingRatio * mass[i] * opts.gravity) / d;
                force[i].x += dx * factor;
                force[i].y += dy * factor;
            }
            i += 1;
        }

        // 3. Edge attraction (standard or LinLog)
        for (idx of scope.ids.items) {
            if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
            const e = &store.elements.items[idx];
            if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
            const u = elemToLocal[e.sourceIdx];
            const v = elemToLocal[e.targetIdx];
            if (u == NO_ELEM || v == NO_ELEM) continue;

            const dx = pos[v].x - pos[u].x;
            const dy = pos[v].y - pos[u].y;
            const d = @sqrt(dx * dx + dy * dy);
            if (d < 1e-6) continue;

            const rawW = @max(defaultEdgeWeight(store, idx), 1e-6);
            const eWeight = if (opts.edgeWeightInfluence == 0.0)
                1.0
            else if (opts.edgeWeightInfluence == 1.0)
                rawW
            else
                std.math.pow(f64, rawW, opts.edgeWeightInfluence);

            let factor: f64 = 0.0;
            if (opts.linLogMode) {
                factor = eWeight * @log(1.0 + d) / d;
            } else {
                factor = eWeight;
            }
            if (opts.outboundAttractionDistribution) {
                factor *= outboundAttComp / mass[u];
            }

            const fx = dx * factor;
            const fy = dy * factor;
            force[u].x += fx;
            force[u].y += fy;
            force[v].x -= fx;
            force[v].y -= fy;
        }

        // 4. Adaptive global speed from swinging & traction
        let totalSwinging: f64 = 0.0;
        let totalTraction: f64 = 0.0;
        i = 0;
        while (i < n) {
            const sx = oldForce[i].x - force[i].x;
            const sy = oldForce[i].y - force[i].y;
            const swinging = @sqrt(sx * sx + sy * sy);
            const tx = oldForce[i].x + force[i].x;
            const ty = oldForce[i].y + force[i].y;
            const traction = 0.5 * @sqrt(tx * tx + ty * ty);
            totalSwinging += mass[i] * swinging;
            totalTraction += mass[i] * traction;
            i += 1;
        }

        const targetSpeed = if (totalSwinging > 1e-6)
            opts.jitterTolerance * opts.jitterTolerance * totalTraction / totalSwinging
        else
            speed * 1.5;
        speed = speed + @min(targetSpeed - speed, 0.5 * speed) * speedEfficiency;
        if (speed > 10.0) speed = 10.0;
        if (speed < 0.05) speed = 0.05;

        // 5. Apply per-node adaptive displacement
        i = 0;
        while (i < n) {
            const sx = oldForce[i].x - force[i].x;
            const sy = oldForce[i].y - force[i].y;
            const nodeSwing = @sqrt(sx * sx + sy * sy);
            const localFactor = speed / (1.0 + @sqrt(speed * nodeSwing));
            pos[i].x += force[i].x * localFactor;
            pos[i].y += force[i].y * localFactor;
            oldForce[i] = force[i];
            i += 1;
        }
        iter += 1;
    }

    let stats = applyPositions(store, nodes.items, pos);
    stats.iterations = iter;
    updateCompoundParentCenters(store, scope);
    return stats;
}
