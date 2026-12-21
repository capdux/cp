// Cytoscape Classic Graph & Network Generators (Complete, Cycle, Path, Star, Wheel, Grid, Hypercube,
// Bipartite, Erdos-Renyi, Barabasi-Albert, Watts-Strogatz, Balanced Tree, Compound Hierarchy, Geometric)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore } from "./element.cp";
import { Point, PI, TWO_PI, dist } from "./math.cp";
import { Rng } from "./util.cp";

pub struct GeneratorStats {
    pub nodesCreated: usize = 0,
    pub edgesCreated: usize = 0,
}

/// Generate a complete graph K_n with nodes arranged on a circle.
pub fn generateCompleteGraph(allocator: std.mem.Allocator, store: *GraphStore, n: usize, radius: f64): !GeneratorStats {
    let stats = GeneratorStats{};
    if (n == 0) return stats;

    let ids = try unsafe { allocator.alloc([]u8, n) };
    defer {
        { let _fi: usize = 0; while (_fi < ids.len) { unsafe { allocator.free(ids[_fi]); } _fi += 1; } }
        unsafe { allocator.free(ids); }
    }

    let i: usize = 0;
    while (i < n) {
        ids[i] = try std.fmt.allocPrint(allocator, "k{d}", .{i});
        const theta = TWO_PI * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n));
        * = try store.addNode(allocator, ids[i], Point{ x: radius * @cos(theta), y: radius * @sin(theta) }, "", "complete");
        stats.nodesCreated += 1;
        i += 1;
    }

    i = 0;
    while (i < n) {
        let j = i + 1;
        while (j < n) {
            const eid = try std.fmt.allocPrint(allocator, "ke_{d}_{d}", .{ i, j });
            defer { unsafe { allocator.free(eid); } }
            * = try store.addEdge(allocator, eid, ids[i], ids[j], "");
            stats.edgesCreated += 1;
            j += 1;
        }
        i += 1;
    }
    return stats;
}

/// Generate a cycle graph C_n.
pub fn generateCycleGraph(allocator: std.mem.Allocator, store: *GraphStore, n: usize, radius: f64): !GeneratorStats {
    let stats = GeneratorStats{};
    if (n == 0) return stats;

    let ids = try unsafe { allocator.alloc([]u8, n) };
    defer {
        { let _fi: usize = 0; while (_fi < ids.len) { unsafe { allocator.free(ids[_fi]); } _fi += 1; } }
        unsafe { allocator.free(ids); }
    }

    let i: usize = 0;
    while (i < n) {
        ids[i] = try std.fmt.allocPrint(allocator, "c{d}", .{i});
        const theta = TWO_PI * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n));
        * = try store.addNode(allocator, ids[i], Point{ x: radius * @cos(theta), y: radius * @sin(theta) }, "", "cycle");
        stats.nodesCreated += 1;
        i += 1;
    }

    if (n >= 2) {
        i = 0;
        while (i < n) {
            const nxt = (i + 1) % n;
            const eid = try std.fmt.allocPrint(allocator, "ce_{d}_{d}", .{ i, nxt });
            defer { unsafe { allocator.free(eid); } }
            * = try store.addEdge(allocator, eid, ids[i], ids[nxt], "");
            stats.edgesCreated += 1;
            i += 1;
        }
    }
    return stats;
}

/// Generate a path graph P_n (chain of n nodes).
pub fn generatePathGraph(allocator: std.mem.Allocator, store: *GraphStore, n: usize, spacing: f64): !GeneratorStats {
    let stats = GeneratorStats{};
    if (n == 0) return stats;

    let prevId: []u8 = "";
    defer if (prevId.len > 0) unsafe { allocator.free(prevId); }

    let i: usize = 0;
    while (i < n) {
        const curId = try std.fmt.allocPrint(allocator, "p{d}", .{i});
        * = try store.addNode(allocator, curId, Point{ x: @as(f64, @floatFromInt(i)) * spacing, y: 0.0 }, "", "path");
        stats.nodesCreated += 1;
        if (i > 0) {
            const eid = try std.fmt.allocPrint(allocator, "pe_{d}_{d}", .{ i - 1, i });
            defer { unsafe { allocator.free(eid); } }
            * = try store.addEdge(allocator, eid, prevId, curId, "");
            stats.edgesCreated += 1;
            unsafe { allocator.free(prevId); }
        }
        prevId = curId;
        i += 1;
    }
    return stats;
}

/// Generate a star graph S_n (1 hub + (n - 1) leaves).
pub fn generateStarGraph(allocator: std.mem.Allocator, store: *GraphStore, totalNodes: usize, radius: f64): !GeneratorStats {
    let stats = GeneratorStats{};
    if (totalNodes == 0) return stats;

    * = try store.addNode(allocator, "hub", Point.zero(), "", "hub");
    stats.nodesCreated += 1;

    const leaves = totalNodes - 1;
    let i: usize = 0;
    while (i < leaves) {
        const lid = try std.fmt.allocPrint(allocator, "leaf{d}", .{i});
        defer { unsafe { allocator.free(lid); } }
        const theta = TWO_PI * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(@max(leaves, @as(usize, 1))));
        * = try store.addNode(allocator, lid, Point{ x: radius * @cos(theta), y: radius * @sin(theta) }, "", "leaf");
        stats.nodesCreated += 1;

        const eid = try std.fmt.allocPrint(allocator, "se_{d}", .{i});
        defer { unsafe { allocator.free(eid); } }
        * = try store.addEdge(allocator, eid, "hub", lid, "");
        stats.edgesCreated += 1;
        i += 1;
    }
    return stats;
}

/// Generate a wheel graph W_n (1 hub connected to a cycle of (n - 1) rim nodes).
pub fn generateWheelGraph(allocator: std.mem.Allocator, store: *GraphStore, totalNodes: usize, radius: f64): !GeneratorStats {
    let stats = GeneratorStats{};
    if (totalNodes < 4) return try generateStarGraph(allocator, store, totalNodes, radius);

    * = try store.addNode(allocator, "w_hub", Point.zero(), "", "hub");
    stats.nodesCreated += 1;

    const rim = totalNodes - 1;
    let ids = try unsafe { allocator.alloc([]u8, rim) };
    defer {
        { let _fi: usize = 0; while (_fi < ids.len) { unsafe { allocator.free(ids[_fi]); } _fi += 1; } }
        unsafe { allocator.free(ids); }
    }

    let i: usize = 0;
    while (i < rim) {
        ids[i] = try std.fmt.allocPrint(allocator, "w{d}", .{i});
        const theta = TWO_PI * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(rim));
        * = try store.addNode(allocator, ids[i], Point{ x: radius * @cos(theta), y: radius * @sin(theta) }, "", "rim");
        stats.nodesCreated += 1;
        const spokeId = try std.fmt.allocPrint(allocator, "ws_{d}", .{i});
        defer { unsafe { allocator.free(spokeId); } }
        * = try store.addEdge(allocator, spokeId, "w_hub", ids[i], "");
        stats.edgesCreated += 1;
        i += 1;
    }

    i = 0;
    while (i < rim) {
        const nxt = (i + 1) % rim;
        const rimId = try std.fmt.allocPrint(allocator, "wr_{d}_{d}", .{ i, nxt });
        defer { unsafe { allocator.free(rimId); } }
        * = try store.addEdge(allocator, rimId, ids[i], ids[nxt], "");
        stats.edgesCreated += 1;
        i += 1;
    }
    return stats;
}

/// Generate a 2D rectangular grid graph of `rows x cols` nodes.
pub fn generateGridGraph(allocator: std.mem.Allocator, store: *GraphStore, rows: usize, cols: usize, spacing: f64): !GeneratorStats {
    let stats = GeneratorStats{};
    if (rows == 0 || cols == 0) return stats;

    let ids = try unsafe { allocator.alloc([]u8, rows * cols) };
    defer {
        { let _fi: usize = 0; while (_fi < ids.len) { unsafe { allocator.free(ids[_fi]); } _fi += 1; } }
        unsafe { allocator.free(ids); }
    }

    let r: usize = 0;
    while (r < rows) {
        let c: usize = 0;
        while (c < cols) {
            const idx = r * cols + c;
            ids[idx] = try std.fmt.allocPrint(allocator, "g_{d}_{d}", .{ r, c });
            * = try store.addNode(
                allocator,
                ids[idx],
                Point{ x: @as(f64, @floatFromInt(c)) * spacing, y: @as(f64, @floatFromInt(r)) * spacing },
                "",
                "grid",
            );
            stats.nodesCreated += 1;
            c += 1;
        }
        r += 1;
    }

    r = 0;
    while (r < rows) {
        let c: usize = 0;
        while (c < cols) {
            const idx = r * cols + c;
            if (c + 1 < cols) {
                const eid = try std.fmt.allocPrint(allocator, "gh_{d}_{d}", .{ r, c });
                defer { unsafe { allocator.free(eid); } }
                * = try store.addEdge(allocator, eid, ids[idx], ids[idx + 1], "");
                stats.edgesCreated += 1;
            }
            if (r + 1 < rows) {
                const eid = try std.fmt.allocPrint(allocator, "gv_{d}_{d}", .{ r, c });
                defer { unsafe { allocator.free(eid); } }
                * = try store.addEdge(allocator, eid, ids[idx], ids[idx + cols], "");
                stats.edgesCreated += 1;
            }
            c += 1;
        }
        r += 1;
    }
    return stats;
}

/// Generate a complete bipartite graph K_{m, n}.
pub fn generateCompleteBipartite(allocator: std.mem.Allocator, store: *GraphStore, m: usize, n: usize, spacing: f64): !GeneratorStats {
    let stats = GeneratorStats{};
    let leftIds = try unsafe { allocator.alloc([]u8, m) };
    defer {
        { let _fi: usize = 0; while (_fi < leftIds.len) { unsafe { allocator.free(leftIds[_fi]); } _fi += 1; } }
        unsafe { allocator.free(leftIds); }
    }
    let rightIds = try unsafe { allocator.alloc([]u8, n) };
    defer {
        { let _fi: usize = 0; while (_fi < rightIds.len) { unsafe { allocator.free(rightIds[_fi]); } _fi += 1; } }
        unsafe { allocator.free(rightIds); }
    }

    let i: usize = 0;
    while (i < m) {
        leftIds[i] = try std.fmt.allocPrint(allocator, "L{d}", .{i});
        * = try store.addNode(allocator, leftIds[i], Point{ x: 0.0, y: @as(f64, @floatFromInt(i)) * spacing }, "", "left");
        stats.nodesCreated += 1;
        i += 1;
    }
    let j: usize = 0;
    while (j < n) {
        rightIds[j] = try std.fmt.allocPrint(allocator, "R{d}", .{j});
        * = try store.addNode(allocator, rightIds[j], Point{ x: spacing * 3.0, y: @as(f64, @floatFromInt(j)) * spacing }, "", "right");
        stats.nodesCreated += 1;
        j += 1;
    }

    i = 0;
    while (i < m) {
        j = 0;
        while (j < n) {
            const eid = try std.fmt.allocPrint(allocator, "be_{d}_{d}", .{ i, j });
            defer { unsafe { allocator.free(eid); } }
            * = try store.addEdge(allocator, eid, leftIds[i], rightIds[j], "");
            stats.edgesCreated += 1;
            j += 1;
        }
        i += 1;
    }
    return stats;
}

/// Generate a balanced k-ary tree of `depth` levels (depth 0 = single root).
pub fn generateBalancedTree(allocator: std.mem.Allocator, store: *GraphStore, branching: usize, depth: usize): !GeneratorStats {
    let stats = GeneratorStats{};
    const b = @max(branching, @as(usize, 1));

    let curLevel = std.ArrayListUnmanaged([]u8).empty;
    defer {
        for (s of curLevel.items) unsafe { allocator.free(s); }
        curLevel.deinit(allocator);
    }

    const rootId = try unsafe { allocator.dupe(u8, "t0") };
    * = try store.addNode(allocator, rootId, Point.zero(), "", "root");
    try curLevel.append(allocator, rootId);
    stats.nodesCreated += 1;

    let nextNum: usize = 1;
    let d: usize = 0;
    while (d < depth) {
        let nextLevel = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (s of nextLevel.items) unsafe { allocator.free(s); }
            nextLevel.deinit();
        }

        for (pId of curLevel.items) {
            let k: usize = 0;
            while (k < b) {
                const cId = try std.fmt.allocPrint(allocator, "t{d}", .{nextNum});
                nextNum += 1;
                * = try store.addNode(allocator, cId, Point{ x: @as(f64, @floatFromInt(nextNum)) * 40.0, y: @as(f64, @floatFromInt(d + 1)) * 80.0 }, "", "tree");
                stats.nodesCreated += 1;

                const eid = try std.fmt.allocPrint(allocator, "te_{s}_{s}", .{ pId, cId });
                defer { unsafe { allocator.free(eid); } }
                * = try store.addEdge(allocator, eid, pId, cId, "");
                stats.edgesCreated += 1;

                try nextLevel.push(cId);
                k += 1;
            }
        }

        for (s of curLevel.items) unsafe { allocator.free(s); }
        curLevel.clearRetainingCapacity();
        try curLevel.appendSlice(allocator, nextLevel.items);
        nextLevel.deinit();
        d += 1;
    }
    return stats;
}

/// Generate an Erdos-Renyi random graph G(n, p) with deterministic seed.
pub fn generateErdosRenyi(allocator: std.mem.Allocator, store: *GraphStore, n: usize, prob: f64, seed: u64): !GeneratorStats {
    let stats = GeneratorStats{};
    if (n == 0) return stats;

    let rng = Rng.init(seed);
    let ids = try unsafe { allocator.alloc([]u8, n) };
    defer {
        { let _fi: usize = 0; while (_fi < ids.len) { unsafe { allocator.free(ids[_fi]); } _fi += 1; } }
        unsafe { allocator.free(ids); }
    }

    let i: usize = 0;
    while (i < n) {
        ids[i] = try std.fmt.allocPrint(allocator, "er{d}", .{i});
        * = try store.addNode(allocator, ids[i], Point{ x: rng.nextRangeF64(0.0, 500.0), y: rng.nextRangeF64(0.0, 500.0) }, "", "er");
        stats.nodesCreated += 1;
        i += 1;
    }

    i = 0;
    while (i < n) {
        let j = i + 1;
        while (j < n) {
            if (rng.nextF64() < prob) {
                const eid = try std.fmt.allocPrint(allocator, "ere_{d}_{d}", .{ i, j });
                defer { unsafe { allocator.free(eid); } }
                * = try store.addEdge(allocator, eid, ids[i], ids[j], "");
                stats.edgesCreated += 1;
            }
            j += 1;
        }
        i += 1;
    }
    return stats;
}

/// Generate a Barabasi-Albert preferential attachment scale-free network.
pub fn generateBarabasiAlbert(allocator: std.mem.Allocator, store: *GraphStore, n: usize, mIn: usize, seed: u64): !GeneratorStats {
    let stats = GeneratorStats{};
    const m = @max(mIn, @as(usize, 1));
    if (n <= m) return try generateCompleteGraph(allocator, store, n, 150.0);

    let rng = Rng.init(seed);
    let ids = try unsafe { allocator.alloc([]u8, n) };
    defer {
        { let _fi: usize = 0; while (_fi < ids.len) { unsafe { allocator.free(ids[_fi]); } _fi += 1; } }
        unsafe { allocator.free(ids); }
    }
    let degrees = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(degrees); } }
    @memset(degrees, 0);

    let i: usize = 0;
    while (i < n) {
        ids[i] = try std.fmt.allocPrint(allocator, "ba{d}", .{i});
        * = try store.addNode(allocator, ids[i], Point{ x: rng.nextRangeF64(0.0, 500.0), y: rng.nextRangeF64(0.0, 500.0) }, "", "ba");
        stats.nodesCreated += 1;
        i += 1;
    }

    // Initial clique of size m + 1
    const initK = @min(m + 1, n);
    let totalDeg: usize = 0;
    i = 0;
    while (i < initK) {
        let j = i + 1;
        while (j < initK) {
            const eid = try std.fmt.allocPrint(allocator, "bae_{d}_{d}", .{ i, j });
            defer { unsafe { allocator.free(eid); } }
            * = try store.addEdge(allocator, eid, ids[i], ids[j], "");
            degrees[i] += 1;
            degrees[j] += 1;
            totalDeg += 2;
            stats.edgesCreated += 1;
            j += 1;
        }
        i += 1;
    }

    // Attach remaining nodes proportionally to existing degree
    let cur = initK;
    while (cur < n) {
        let attached = ManagedVec<usize>.init(allocator);
        let attempts: usize = 0;
        while (attached.items.len < m && attempts < m * 20) {
            attempts += 1;
            let pick = rng.nextUsize(@max(totalDeg, @as(usize, 1)));
            let target: usize = 0;
            let t: usize = 0;
            while (t < cur) {
                if (pick < degrees[t]) {
                    target = t;
                    break;
                }
                pick -= degrees[t];
                t += 1;
            }
            let dup = false;
            for (ex of attached.items) {
                if (ex == target) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                try attached.push(target);
                const eid = try std.fmt.allocPrint(allocator, "bae_{d}_{d}", .{ cur, target });
                defer { unsafe { allocator.free(eid); } }
                * = try store.addEdge(allocator, eid, ids[cur], ids[target], "");
                degrees[cur] += 1;
                degrees[target] += 1;
                totalDeg += 2;
                stats.edgesCreated += 1;
            }
        }
        cur += 1;
    }
    return stats;
}

/// Generate a Watts-Strogatz small-world network (ring lattice of degree `k` rewired with probability `beta`).
pub fn generateWattsStrogatz(allocator: std.mem.Allocator, store: *GraphStore, n: usize, kIn: usize, beta: f64, seed: u64): !GeneratorStats {
    let stats = GeneratorStats{};
    if (n < 3) return try generateCycleGraph(allocator, store, n, 150.0);

    let rng = Rng.init(seed);
    let ids = try unsafe { allocator.alloc([]u8, n) };
    defer {
        { let _fi: usize = 0; while (_fi < ids.len) { unsafe { allocator.free(ids[_fi]); } _fi += 1; } }
        unsafe { allocator.free(ids); }
    }

    let i: usize = 0;
    while (i < n) {
        ids[i] = try std.fmt.allocPrint(allocator, "ws{d}", .{i});
        const theta = TWO_PI * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n));
        * = try store.addNode(allocator, ids[i], Point{ x: 200.0 * @cos(theta), y: 200.0 * @sin(theta) }, "", "ws");
        stats.nodesCreated += 1;
        i += 1;
    }

    const halfK = @max(@min(kIn / 2, (n - 1) / 2), @as(usize, 1));
    i = 0;
    while (i < n) {
        let step: usize = 1;
        while (step <= halfK) {
            let tgt = (i + step) % n;
            if (rng.nextF64() < beta) {
                const cand = rng.nextUsize(n);
                if (cand != i) tgt = cand;
            }
            const eid = try std.fmt.allocPrint(allocator, "wse_{d}_{d}_{d}", .{ i, tgt, step });
            defer { unsafe { allocator.free(eid); } }
            * = try store.addEdge(allocator, eid, ids[i], ids[tgt], "");
            stats.edgesCreated += 1;
            step += 1;
        }
        i += 1;
    }
    return stats;
}

/// Generate a random geometric graph (nodes within `radius` in [0, side]^2 are connected).
pub fn generateRandomGeometric(allocator: std.mem.Allocator, store: *GraphStore, n: usize, side: f64, radius: f64, seed: u64): !GeneratorStats {
    let stats = GeneratorStats{};
    if (n == 0) return stats;

    let rng = Rng.init(seed);
    let ids = try unsafe { allocator.alloc([]u8, n) };
    defer {
        { let _fi: usize = 0; while (_fi < ids.len) { unsafe { allocator.free(ids[_fi]); } _fi += 1; } }
        unsafe { allocator.free(ids); }
    }
    let pts = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(pts); } }

    let i: usize = 0;
    while (i < n) {
        ids[i] = try std.fmt.allocPrint(allocator, "rg{d}", .{i});
        pts[i] = Point{ x: rng.nextRangeF64(0.0, side), y: rng.nextRangeF64(0.0, side) };
        * = try store.addNode(allocator, ids[i], pts[i], "", "geom");
        stats.nodesCreated += 1;
        i += 1;
    }

    i = 0;
    while (i < n) {
        let j = i + 1;
        while (j < n) {
            if (dist(pts[i].x, pts[i].y, pts[j].x, pts[j].y) <= radius) {
                const eid = try std.fmt.allocPrint(allocator, "rge_{d}_{d}", .{ i, j });
                defer { unsafe { allocator.free(eid); } }
                * = try store.addEdge(allocator, eid, ids[i], ids[j], "");
                stats.edgesCreated += 1;
            }
            j += 1;
        }
        i += 1;
    }
    return stats;
}
