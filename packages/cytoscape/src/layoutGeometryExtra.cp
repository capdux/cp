// Cytoscape 2D Layout Computational Geometry Utilities:
// Gabriel Graph & Relative Neighborhood Graph (RNG) Construction, Procrustes Layout Alignment
// (optimal translation + rotation + scaling for mental-map stability), and Mental-Map Drift Metrics
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Point, sqdist, dist, EPSILON } from "./math.cp";
import { absF64 } from "./util.cp";

/// Build a Gabriel Graph over existing node positions in `store` (connects (u, v) iff no third node lies inside diameter circle of uv).
pub fn buildGabrielEdges(allocator: std.mem.Allocator, store: *GraphStore): !usize {
    let nodes = std.ArrayListUnmanaged(usize).empty;
    defer nodes.deinit(allocator);
    let i: usize = 0;
    while (i < store.elements.items.len) {
        if (!store.elements.items[i].removed && store.elements.items[i].isNode()) {
            try nodes.append(allocator, i);
        }
        i += 1;
    }

    let added: usize = 0;
    i = 0;
    while (i < nodes.items.len) {
        const u = nodes.items[i];
        const pu = store.elements.items[u].position;
        let j = i + 1;
        while (j < nodes.items.len) {
            const v = nodes.items[j];
            const pv = store.elements.items[v].position;
            const mx = 0.5 * (pu.x + pv.x);
            const my = 0.5 * (pu.y + pv.y);
            const rSq = 0.25 * sqdist(pu.x, pu.y, pv.x, pv.y);

            let emptyCircle = true;
            let k: usize = 0;
            while (k < nodes.items.len) {
                if (k != i && k != j) {
                    const pw = store.elements.items[nodes.items[k]].position;
                    if (sqdist(mx, my, pw.x, pw.y) < rSq - EPSILON) {
                        emptyCircle = false;
                        break;
                    }
                }
                k += 1;
            }

            if (emptyCircle) {
                const eid = try std.fmt.allocPrint(allocator, "gab_{d}_{d}", .{ i, j });
                defer allocator.free(eid);
                * = try store.addEdge(allocator, eid, store.elements.items[u].id, store.elements.items[v].id, "gabriel");
                added += 1;
            }
            j += 1;
        }
        i += 1;
    }
    return added;
}

/// Build a Relative Neighborhood Graph (RNG) over existing node positions (connects (u, v) iff no w has max(d(u,w), d(v,w)) < d(u,v)).
pub fn buildRelativeNeighborhoodEdges(allocator: std.mem.Allocator, store: *GraphStore): !usize {
    let nodes = std.ArrayListUnmanaged(usize).empty;
    defer nodes.deinit(allocator);
    let i: usize = 0;
    while (i < store.elements.items.len) {
        if (!store.elements.items[i].removed && store.elements.items[i].isNode()) {
            try nodes.append(allocator, i);
        }
        i += 1;
    }

    let added: usize = 0;
    i = 0;
    while (i < nodes.items.len) {
        const u = nodes.items[i];
        const pu = store.elements.items[u].position;
        let j = i + 1;
        while (j < nodes.items.len) {
            const v = nodes.items[j];
            const pv = store.elements.items[v].position;
            const dUV = sqdist(pu.x, pu.y, pv.x, pv.y);

            let emptyLune = true;
            let k: usize = 0;
            while (k < nodes.items.len) {
                if (k != i && k != j) {
                    const pw = store.elements.items[nodes.items[k]].position;
                    const dUW = sqdist(pu.x, pu.y, pw.x, pw.y);
                    const dVW = sqdist(pv.x, pv.y, pw.x, pw.y);
                    if (@max(dUW, dVW) < dUV - EPSILON) {
                        emptyLune = false;
                        break;
                    }
                }
                k += 1;
            }

            if (emptyLune) {
                const eid = try std.fmt.allocPrint(allocator, "rng_{d}_{d}", .{ i, j });
                defer allocator.free(eid);
                * = try store.addEdge(allocator, eid, store.elements.items[u].id, store.elements.items[v].id, "rng");
                added += 1;
            }
            j += 1;
        }
        i += 1;
    }
    return added;
}

// ---------------------------------------------------------------------------
// 2D Procrustes Alignment (Optimal Rigid Rotation + Scale + Translation)
// ---------------------------------------------------------------------------

pub struct ProcrustesTransform {
    pub rotationRad: f64 = 0.0,
    pub scale: f64 = 1.0,
    pub translateX: f64 = 0.0,
    pub translateY: f64 = 0.0,
    pub rmsError: f64 = 0.0,

    pub fn apply(p: Point): Point {
        const c = @cos(_.rotationRad);
        const s = @sin(_.rotationRad);
        return Point{
            x: _.scale * (p.x * c - p.y * s) + _.translateX,
            y: _.scale * (p.x * s + p.y * c) + _.translateY,
        };
    }
}

/// Compute optimal 2D similarity transform aligning `source` points to `target` points (minimizes sum of squared distances).
pub fn procrustesAlign2D(source: []const Point, target: []const Point, allowScaling: bool): ProcrustesTransform {
    const n = @min(source.len, target.len);
    if (n == 0) return ProcrustesTransform{};

    let meanSX: f64 = 0.0;
    let meanSY: f64 = 0.0;
    let meanTX: f64 = 0.0;
    let meanTY: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        meanSX += source[i].x;
        meanSY += source[i].y;
        meanTX += target[i].x;
        meanTY += target[i].y;
        i += 1;
    }
    const invN = 1.0 / @as(f64, @floatFromInt(n));
    meanSX *= invN;
    meanSY *= invN;
    meanTX *= invN;
    meanTY *= invN;

    let numCos: f64 = 0.0;
    let numSin: f64 = 0.0;
    let srcNormSq: f64 = 0.0;
    i = 0;
    while (i < n) {
        const sx = source[i].x - meanSX;
        const sy = source[i].y - meanSY;
        const tx = target[i].x - meanTX;
        const ty = target[i].y - meanTY;
        numCos += sx * tx + sy * ty;
        numSin += sx * ty - sy * tx;
        srcNormSq += sx * sx + sy * sy;
        i += 1;
    }

    const theta = std.math.atan2(numSin, numCos);
    const scale: f64 = if (allowScaling && srcNormSq > EPSILON)
        @sqrt(numCos * numCos + numSin * numSin) / srcNormSq
    else
        1.0;

    const c = @cos(theta);
    const s = @sin(theta);
    const tx = meanTX - scale * (meanSX * c - meanSY * s);
    const ty = meanTY - scale * (meanSX * s + meanSY * c);

    let xf = ProcrustesTransform{
        rotationRad: theta,
        scale: scale,
        translateX: tx,
        translateY: ty,
        rmsError: 0.0,
    };

    let errSq: f64 = 0.0;
    i = 0;
    while (i < n) {
        const mapped = xf.apply(source[i]);
        errSq += mapped.sqDistTo(target[i]);
        i += 1;
    }
    xf.rmsError = @sqrt(errSq * invN);
    return xf;
}

/// Compute average Euclidean node displacement (mental-map drift) between two layouts of equal node count.
pub fn mentalMapDrift(before: []const Point, after: []const Point): f64 {
    const n = @min(before.len, after.len);
    if (n == 0) return 0.0;
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        sum += before[i].distTo(after[i]);
        i += 1;
    }
    return sum / @as(f64, @floatFromInt(n));
}
