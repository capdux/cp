// Source: npm/delaunator@5.1.0 (https://github.com/mapbox/delaunator, ISC) | Upstream LOC: 607 -> CP LOC: 799 (131.6%)

const std = @import("std");
import { orient2d } from "../../robust-predicates/src/index.cp";

/// Machine epsilon `2^-52` used to skip near-duplicate points.
pub const EPSILON: f64 = 2.220446049250313e-16;

/// Fixed capacity of the legalization edge stack (matches `EDGE_STACK = new Uint32Array(512)`).
pub const EDGE_STACK_SIZE: usize = 512;

/// 2D point coordinate pair returned by `circumcenter` and accepted by `Delaunator.fromPoints`.
pub struct Point2D {
    pub x: f64,
    pub y: f64,
}

fn fabs(x: f64): f64 {
    return if (x < 0.0) -x else x;
}

/// Fast 2D Delaunay triangulation of planar point sets (Mapbox Delaunator 5.1.0).
pub struct Delaunator {
    /// Flat array of input coordinates `[x0, y0, x1, y1, ...]`.
    pub coords: []f64,
    /// Array of indices that reference points on the convex hull of the input data, counter-clockwise.
    pub hull: []u32,
    /// Array of triangle vertex indices (each group of three numbers forms a triangle).
    /// All triangles are directed counter-clockwise.
    pub triangles: []u32,
    /// Array of triangle half-edge indices that allows you to traverse the triangulation.
    /// `i`-th half-edge in the array corresponds to vertex `triangles[i]` the half-edge is coming from.
    /// `halfedges[i]` is the index of a twin half-edge in an adjacent triangle (or `-1` for outer half-edges on the convex hull).
    pub halfedges: []i32,

    // Private backing buffers and working state
    _triangles: []u32,
    _halfedges: []i32,
    _hashSize: usize,
    _hullPrev: []u32,
    _hullNext: []u32,
    _hullTri: []u32,
    _hullHash: []i32,
    _ids: []u32,
    _dists: []f64,
    _hullBuf: []u32,
    trianglesLen: usize,
    _cx: f64,
    _cy: f64,
    _hullStart: usize,
    _ownsCoords: bool,
    _allocator: std.mem.Allocator,

    /// Constructs a Delaunay triangulation object given an array of `[x, y]` points.
    /// Mirrors `Delaunator.from(points)`.
    pub static fn from(allocator: std.mem.Allocator, points: []const [2]f64): !Delaunator {
        const n = points.len;
        let coords = try allocator.alloc(f64, n * 2);
        errdefer allocator.free(coords);

        let i: usize = 0;
        while (i < n) : (i += 1) {
            const p = points[i];
            coords[2 * i] = defaultGetX(p);
            coords[2 * i + 1] = defaultGetY(p);
        }

        let d = try Delaunator.initInternal(allocator, coords, true);
        return d;
    }

    /// Constructs a Delaunay triangulation object given an array of `Point2D` structs.
    pub static fn fromPoints(allocator: std.mem.Allocator, points: []const Point2D): !Delaunator {
        const n = points.len;
        let coords = try allocator.alloc(f64, n * 2);
        errdefer allocator.free(coords);

        let i: usize = 0;
        while (i < n) : (i += 1) {
            coords[2 * i] = points[i].x;
            coords[2 * i + 1] = points[i].y;
        }

        let d = try Delaunator.initInternal(allocator, coords, true);
        return d;
    }

    /// Constructs a Delaunay triangulation object given a flat slice of point coordinates of the form:
    /// `[x0, y0, x1, y1, ...]`. Duplicate points are skipped.
    /// Caller retains ownership of `coords` and may modify it in place followed by `update()`.
    pub static fn init(allocator: std.mem.Allocator, coords: []f64): !Delaunator {
        return try Delaunator.initInternal(allocator, coords, false);
    }

    static fn initInternal(allocator: std.mem.Allocator, coords: []f64, owns_coords: bool): !Delaunator {
        const n = coords.len >> 1;

        // arrays that will store the triangulation graph
        const maxTriangles: usize = if (n >= 3) 2 * n - 5 else 0;
        let triangles_buf = try allocator.alloc(u32, maxTriangles * 3);
        errdefer allocator.free(triangles_buf);

        let halfedges_buf = try allocator.alloc(i32, maxTriangles * 3);
        errdefer allocator.free(halfedges_buf);

        // temporary arrays for tracking the edges of the advancing convex hull
        const hash_size: usize = if (n == 0) 1 else @intFromFloat(@ceil(@sqrt(@as(f64, @floatFromInt(n)))));
        let hull_prev = try allocator.alloc(u32, n);
        errdefer allocator.free(hull_prev);

        let hull_next = try allocator.alloc(u32, n);
        errdefer allocator.free(hull_next);

        let hull_tri = try allocator.alloc(u32, n);
        errdefer allocator.free(hull_tri);

        let hull_hash = try allocator.alloc(i32, hash_size);
        errdefer allocator.free(hull_hash);

        // temporary arrays for sorting points
        let ids_buf = try allocator.alloc(u32, n);
        errdefer allocator.free(ids_buf);

        let dists_buf = try allocator.alloc(f64, n);
        errdefer allocator.free(dists_buf);

        let hull_buf = try allocator.alloc(u32, n);
        errdefer allocator.free(hull_buf);

        let d = Delaunator {
            coords: coords,
            hull: hull_buf[0..0],
            triangles: triangles_buf[0..0],
            halfedges: halfedges_buf[0..0],
            _triangles: triangles_buf,
            _halfedges: halfedges_buf,
            _hashSize: hash_size,
            _hullPrev: hull_prev,
            _hullNext: hull_next,
            _hullTri: hull_tri,
            _hullHash: hull_hash,
            _ids: ids_buf,
            _dists: dists_buf,
            _hullBuf: hull_buf,
            trianglesLen: 0,
            _cx: 0.0,
            _cy: 0.0,
            _hullStart: 0,
            _ownsCoords: owns_coords,
            _allocator: allocator,
        };

        d.update();
        return d;
    }

    /// Release all internal buffers allocated by this `Delaunator` instance.
    pub fn deinit() {
        const a = _._allocator;
        a.free(_._triangles);
        a.free(_._halfedges);
        a.free(_._hullPrev);
        a.free(_._hullNext);
        a.free(_._hullTri);
        a.free(_._hullHash);
        a.free(_._ids);
        a.free(_._dists);
        a.free(_._hullBuf);
        if (_._ownsCoords) {
            a.free(_.coords);
        }
    }

    /// Updates the triangulation if you modified `delaunay.coords` values in place,
    /// avoiding expensive memory allocations. Useful for iterative relaxation algorithms such as Lloyd's.
    pub fn update(*_) {
        const coords = _.coords;
        let hullPrev = _._hullPrev;
        let hullNext = _._hullNext;
        let hullTri = _._hullTri;
        let hullHash = _._hullHash;
        const n = coords.len >> 1;

        if (n == 0) {
            _.hull = _._hullBuf[0..0];
            _.triangles = _._triangles[0..0];
            _.halfedges = _._halfedges[0..0];
            _.trianglesLen = 0;
            return;
        }

        const pos_inf = std.math.inf(f64);
        const neg_inf = -std.math.inf(f64);

        // populate an array of point indices; calculate input data bbox
        let minX: f64 = pos_inf;
        let minY: f64 = pos_inf;
        let maxX: f64 = neg_inf;
        let maxY: f64 = neg_inf;

        let i: usize = 0;
        while (i < n) : (i += 1) {
            const x = coords[2 * i];
            const y = coords[2 * i + 1];
            if (x < minX) {
                minX = x;
            }
            if (y < minY) {
                minY = y;
            }
            if (x > maxX) {
                maxX = x;
            }
            if (y > maxY) {
                maxY = y;
            }
            _._ids[i] = @intCast(i);
        }
        const cx = (minX + maxX) / 2.0;
        const cy = (minY + maxY) / 2.0;

        let idx0: usize = 0;
        let idx1: usize = 0;
        let idx2: usize = 0;

        // pick a seed point close to the center
        let minDist: f64 = pos_inf;
        i = 0;
        while (i < n) : (i += 1) {
            const d = dist(cx, cy, coords[2 * i], coords[2 * i + 1]);
            if (d < minDist) {
                idx0 = i;
                minDist = d;
            }
        }
        const i0x = coords[2 * idx0];
        const i0y = coords[2 * idx0 + 1];

        // find the point closest to the seed
        minDist = pos_inf;
        i = 0;
        while (i < n) : (i += 1) {
            if (i == idx0) {
                continue;
            }
            const d = dist(i0x, i0y, coords[2 * i], coords[2 * i + 1]);
            if (d < minDist && d > 0.0) {
                idx1 = i;
                minDist = d;
            }
        }
        let i1x = coords[2 * idx1];
        let i1y = coords[2 * idx1 + 1];

        let minRadius: f64 = pos_inf;

        // find the third point which forms the smallest circumcircle with the first two
        i = 0;
        while (i < n) : (i += 1) {
            if (i == idx0 || i == idx1) {
                continue;
            }
            const r = circumradius(i0x, i0y, i1x, i1y, coords[2 * i], coords[2 * i + 1]);
            if (r < minRadius) {
                idx2 = i;
                minRadius = r;
            }
        }
        let i2x = coords[2 * idx2];
        let i2y = coords[2 * idx2 + 1];

        if (minRadius == pos_inf) {
            // order collinear points by dx (or dy if all x are identical)
            // and return the list as a hull
            i = 0;
            while (i < n) : (i += 1) {
                const dx = coords[2 * i] - coords[0];
                _._dists[i] = if (dx != 0.0) dx else (coords[2 * i + 1] - coords[1]);
            }
            if (n > 1) {
                quicksort(_._ids, _._dists, 0, @as(i64, @intCast(n - 1)));
            }
            let j: usize = 0;
            let d0: f64 = neg_inf;
            i = 0;
            while (i < n) : (i += 1) {
                const id = _._ids[i];
                const d = _._dists[id];
                if (d > d0) {
                    _._hullBuf[j] = id;
                    j += 1;
                    d0 = d;
                }
            }
            _.hull = _._hullBuf[0..j];
            _.triangles = _._triangles[0..0];
            _.halfedges = _._halfedges[0..0];
            _.trianglesLen = 0;
            return;
        }

        // swap the order of the seed points for counter-clockwise orientation
        if (orient2d(i0x, i0y, i1x, i1y, i2x, i2y) < 0.0) {
            const tmp_i = idx1;
            const tmp_x = i1x;
            const tmp_y = i1y;
            idx1 = idx2;
            i1x = i2x;
            i1y = i2y;
            idx2 = tmp_i;
            i2x = tmp_x;
            i2y = tmp_y;
        }

        const center = circumcenter(i0x, i0y, i1x, i1y, i2x, i2y);
        _._cx = center.x;
        _._cy = center.y;

        i = 0;
        while (i < n) : (i += 1) {
            _._dists[i] = dist(coords[2 * i], coords[2 * i + 1], center.x, center.y);
        }

        // sort the points by distance from the seed triangle circumcenter
        if (n > 1) {
            quicksort(_._ids, _._dists, 0, @as(i64, @intCast(n - 1)));
        }

        // set up the seed triangle as the starting hull
        _._hullStart = idx0;
        let hullSize: usize = 3;

        hullNext[idx0] = @intCast(idx1);
        hullPrev[idx2] = @intCast(idx1);
        hullNext[idx1] = @intCast(idx2);
        hullPrev[idx0] = @intCast(idx2);
        hullNext[idx2] = @intCast(idx0);
        hullPrev[idx1] = @intCast(idx0);

        hullTri[idx0] = 0;
        hullTri[idx1] = 1;
        hullTri[idx2] = 2;

        let hi: usize = 0;
        while (hi < hullHash.len) : (hi += 1) {
            hullHash[hi] = -1;
        }
        hullHash[_._hashKey(i0x, i0y)] = @intCast(idx0);
        hullHash[_._hashKey(i1x, i1y)] = @intCast(idx1);
        hullHash[_._hashKey(i2x, i2y)] = @intCast(idx2);

        _.trianglesLen = 0;
        * = _._addTriangle(@intCast(idx0), @intCast(idx1), @intCast(idx2), -1, -1, -1);

        let xp: f64 = 0.0;
        let yp: f64 = 0.0;
        let k: usize = 0;
        while (k < _._ids.len) : (k += 1) {
            const pt_i: usize = @intCast(_._ids[k]);
            const x = coords[2 * pt_i];
            const y = coords[2 * pt_i + 1];

            // skip near-duplicate points
            if (k > 0 && fabs(x - xp) <= EPSILON && fabs(y - yp) <= EPSILON) {
                continue;
            }
            xp = x;
            yp = y;

            // skip seed triangle points
            if (pt_i == idx0 || pt_i == idx1 || pt_i == idx2) {
                continue;
            }

            // find a visible edge on the convex hull using edge hash
            let start_i32: i32 = 0;
            const key = _._hashKey(x, y);
            let j: usize = 0;
            while (j < _._hashSize) : (j += 1) {
                start_i32 = hullHash[(key + j) % _._hashSize];
                if (start_i32 != -1) {
                    const start_u: usize = @intCast(start_i32);
                    if (start_u != @as(usize, hullNext[start_u])) {
                        break;
                    }
                }
            }

            const start_idx: usize = @intCast(start_i32);
            const start: usize = @intCast(hullPrev[start_idx]);
            let e: usize = start;
            let q: usize = 0;
            let found_visible: bool = true;
            while (true) {
                q = @intCast(hullNext[e]);
                if (!(orient2d(x, y, coords[2 * e], coords[2 * e + 1], coords[2 * q], coords[2 * q + 1]) >= 0.0)) {
                    break;
                }
                e = q;
                if (e == start) {
                    found_visible = false;
                    break;
                }
            }
            if (!found_visible) {
                continue; // likely a near-duplicate point; skip it
            }

            // add the first triangle from the point
            let t = _._addTriangle(
                @intCast(e),
                @intCast(pt_i),
                hullNext[e],
                -1,
                -1,
                @intCast(hullTri[e]),
            );

            // recursively flip triangles from the point until they satisfy the Delaunay condition
            hullTri[pt_i] = @intCast(_._legalize(t + 2));
            hullTri[e] = @intCast(t); // keep track of boundary triangles on the hull
            hullSize += 1;

            // walk forward through the hull, adding more triangles and flipping recursively
            let next_e: usize = @intCast(hullNext[e]);
            while (true) {
                q = @intCast(hullNext[next_e]);
                if (!(orient2d(x, y, coords[2 * next_e], coords[2 * next_e + 1], coords[2 * q], coords[2 * q + 1]) < 0.0)) {
                    break;
                }
                t = _._addTriangle(
                    @intCast(next_e),
                    @intCast(pt_i),
                    @intCast(q),
                    @intCast(hullTri[pt_i]),
                    -1,
                    @intCast(hullTri[next_e]),
                );
                hullTri[pt_i] = @intCast(_._legalize(t + 2));
                hullNext[next_e] = @intCast(next_e); // mark as removed
                hullSize -= 1;
                next_e = q;
            }

            // walk backward from the other side, adding more triangles and flipping
            if (e == start) {
                while (true) {
                    q = @intCast(hullPrev[e]);
                    if (!(orient2d(x, y, coords[2 * q], coords[2 * q + 1], coords[2 * e], coords[2 * e + 1]) < 0.0)) {
                        break;
                    }
                    t = _._addTriangle(
                        @intCast(q),
                        @intCast(pt_i),
                        @intCast(e),
                        -1,
                        @intCast(hullTri[e]),
                        @intCast(hullTri[q]),
                    );
                    * = _._legalize(t + 2);
                    hullTri[q] = @intCast(t);
                    hullNext[e] = @intCast(e); // mark as removed
                    hullSize -= 1;
                    e = q;
                }
            }

            // update the hull indices
            _._hullStart = e;
            hullPrev[pt_i] = @intCast(e);
            hullNext[e] = @intCast(pt_i);
            hullPrev[next_e] = @intCast(pt_i);
            hullNext[pt_i] = @intCast(next_e);

            // save the two new edges in the hash table
            hullHash[_._hashKey(x, y)] = @intCast(pt_i);
            hullHash[_._hashKey(coords[2 * e], coords[2 * e + 1])] = @intCast(e);
        }

        let hull_e: usize = _._hullStart;
        i = 0;
        while (i < hullSize) : (i += 1) {
            _._hullBuf[i] = @intCast(hull_e);
            hull_e = @intCast(hullNext[hull_e]);
        }
        _.hull = _._hullBuf[0..hullSize];

        // trim typed triangle mesh arrays
        _.triangles = _._triangles[0.._.trianglesLen];
        _.halfedges = _._halfedges[0.._.trianglesLen];
    }

    /// Calculate an angle-based key for the edge hash used for advancing convex hull.
    fn _hashKey(x: f64, y: f64): usize {
        const p = pseudoAngle(x - _._cx, y - _._cy);
        const scaled = @floor(p * @as(f64, @floatFromInt(_._hashSize)));
        const idx: usize = if (scaled <= 0.0) 0 else @intFromFloat(scaled);
        return idx % _._hashSize;
    }

    /// Flip an edge in a pair of triangles if it doesn't satisfy the Delaunay condition.
    fn _legalize(*_, start_a: usize): usize {
        let triangles = _._triangles;
        const halfedges = _._halfedges;
        const coords = _.coords;

        let edge_stack: [EDGE_STACK_SIZE]u32 = undefined;
        let a: usize = start_a;
        let i: usize = 0;
        let ar: usize = 0;

        // recursion eliminated with a fixed-size stack
        while (true) {
            const b_i32 = halfedges[a];

            // if the pair of triangles doesn't satisfy the Delaunay condition
            // (p1 is inside the circumcircle of [p0, pl, pr]), flip them,
            // then do the same check/flip recursively for the new pair of triangles
            //
            //           pl                    pl
            //          /||\                  /  \
            //       al/ || \bl            al/    \a
            //        /  ||  \              /      \
            //       /  a||b  \    flip    /___ar___\
            //     p0\   ||   /p1   =>   p0\---bl---/p1
            //        \  ||  /              \      /
            //       ar\ || /br             b\    /br
            //          \||/                  \  /
            //           pr                    pr
            const a0 = a - (a % 3);
            ar = a0 + ((a + 2) % 3);

            if (b_i32 == -1) { // convex hull edge
                if (i == 0) {
                    break;
                }
                i -= 1;
                a = @intCast(edge_stack[i]);
                continue;
            }

            const b: usize = @intCast(b_i32);
            const b0 = b - (b % 3);
            const al = a0 + ((a + 1) % 3);
            const bl = b0 + ((b + 2) % 3);

            const p0: usize = @intCast(triangles[ar]);
            const pr: usize = @intCast(triangles[a]);
            const pl: usize = @intCast(triangles[al]);
            const p1: usize = @intCast(triangles[bl]);

            const illegal = inCircle(
                coords[2 * p0], coords[2 * p0 + 1],
                coords[2 * pr], coords[2 * pr + 1],
                coords[2 * pl], coords[2 * pl + 1],
                coords[2 * p1], coords[2 * p1 + 1],
            );

            if (illegal) {
                triangles[a] = @intCast(p1);
                triangles[b] = @intCast(p0);

                const hbl = halfedges[bl];

                // edge swapped on the other side of the hull (rare); fix the half-edge reference
                if (hbl == -1) {
                    let e = _._hullStart;
                    while (true) {
                        if (@as(usize, _._hullTri[e]) == bl) {
                            _._hullTri[e] = @intCast(a);
                            break;
                        }
                        e = @intCast(_._hullPrev[e]);
                        if (e == _._hullStart) {
                            break;
                        }
                    }
                }
                _._link(a, hbl);
                _._link(b, halfedges[ar]);
                _._link(ar, @intCast(bl));

                const br = b0 + ((b + 1) % 3);

                // don't worry about hitting the cap: it can only happen on extremely degenerate input
                if (i < EDGE_STACK_SIZE) {
                    edge_stack[i] = @intCast(br);
                    i += 1;
                }
            } else {
                if (i == 0) {
                    break;
                }
                i -= 1;
                a = @intCast(edge_stack[i]);
            }
        }

        return ar;
    }

    /// Link two half-edges to each other.
    fn _link(*_, a: usize, b: i32) {
        _._halfedges[a] = b;
        if (b != -1) {
            const bu: usize = @intCast(b);
            _._halfedges[bu] = @intCast(a);
        }
    }

    /// Add a new triangle given vertex indices and adjacent half-edge ids.
    fn _addTriangle(*_, v0: u32, v1: u32, v2: u32, a: i32, b: i32, c: i32): usize {
        const t = _.trianglesLen;

        _._triangles[t] = v0;
        _._triangles[t + 1] = v1;
        _._triangles[t + 2] = v2;

        _._link(t, a);
        _._link(t + 1, b);
        _._link(t + 2, c);

        _.trianglesLen += 3;

        return t;
    }
}

/// Monotonically increases with real angle in `[0..1]`, without expensive trigonometry.
pub fn pseudoAngle(dx: f64, dy: f64): f64 {
    const abs_sum = fabs(dx) + fabs(dy);
    if (abs_sum == 0.0) {
        return 0.0;
    }
    const p = dx / abs_sum;
    return (if (dy > 0.0) 3.0 - p else 1.0 + p) / 4.0;
}

/// Squared Euclidean distance between two 2D points.
pub fn dist(ax: f64, ay: f64, bx: f64, by: f64): f64 {
    const dx = ax - bx;
    const dy = ay - by;
    return dx * dx + dy * dy;
}

/// Check whether point P is inside a circle formed by points A, B, C.
pub fn inCircle(
    ax: f64, ay: f64,
    bx: f64, by: f64,
    cx: f64, cy: f64,
    px: f64, py: f64,
): bool {
    const dx = ax - px;
    const dy = ay - py;
    const ex = bx - px;
    const ey = by - py;
    const fx = cx - px;
    const fy = cy - py;

    const ap = dx * dx + dy * dy;
    const bp = ex * ex + ey * ey;
    const cp = fx * fx + fy * fy;

    return dx * (ey * cp - bp * fy) -
           dy * (ex * cp - bp * fx) +
           ap * (ex * fy - ey * fx) < 0.0;
}

/// Squared radius of the circumcircle formed by points A, B, C.
pub fn circumradius(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): f64 {
    const dx = bx - ax;
    const dy = by - ay;
    const ex = cx - ax;
    const ey = cy - ay;

    const bl = dx * dx + dy * dy;
    const cl = ex * ex + ey * ey;
    const denom = dx * ey - dy * ex;
    if (denom == 0.0) {
        return std.math.inf(f64);
    }
    const d = 0.5 / denom;

    const x = (ey * bl - dy * cl) * d;
    const y = (dx * cl - ex * bl) * d;

    return x * x + y * y;
}

/// Get coordinates of the circumcenter for points A, B, C.
pub fn circumcenter(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): Point2D {
    const dx = bx - ax;
    const dy = by - ay;
    const ex = cx - ax;
    const ey = cy - ay;

    const bl = dx * dx + dy * dy;
    const cl = ex * ex + ey * ey;
    const d = 0.5 / (dx * ey - dy * ex);

    const x = ax + (ey * bl - dy * cl) * d;
    const y = ay + (dx * cl - ex * bl) * d;

    return Point2D { x: x, y: y };
}

/// Sort point indices by distance via an array of point indices and an array of calculated distances.
pub fn quicksort(ids: []u32, dists: []const f64, left: i64, right: i64) {
    if (right - left <= 20) {
        let i = left + 1;
        while (i <= right) : (i += 1) {
            const iu: usize = @intCast(i);
            const temp = ids[iu];
            const tempDist = dists[temp];
            let j = i - 1;
            while (j >= left) {
                const ju: usize = @intCast(j);
                if (!(dists[ids[ju]] > tempDist)) {
                    break;
                }
                ids[ju + 1] = ids[ju];
                j -= 1;
            }
            const j1u: usize = @intCast(j + 1);
            ids[j1u] = temp;
        }
    } else {
        const median = (left + right) >> 1;
        let i = left + 1;
        let j = right;
        const left_u: usize = @intCast(left);
        const right_u: usize = @intCast(right);
        const med_u: usize = @intCast(median);
        const i_init_u: usize = @intCast(i);
        swap(ids, med_u, i_init_u);
        if (dists[ids[left_u]] > dists[ids[right_u]]) {
            swap(ids, left_u, right_u);
        }
        if (dists[ids[i_init_u]] > dists[ids[right_u]]) {
            swap(ids, i_init_u, right_u);
        }
        if (dists[ids[left_u]] > dists[ids[i_init_u]]) {
            swap(ids, left_u, i_init_u);
        }

        const temp = ids[i_init_u];
        const tempDist = dists[temp];
        while (true) {
            i += 1;
            while (true) {
                const iu: usize = @intCast(i);
                if (!(dists[ids[iu]] < tempDist)) {
                    break;
                }
                i += 1;
            }
            j -= 1;
            while (true) {
                const ju: usize = @intCast(j);
                if (!(dists[ids[ju]] > tempDist)) {
                    break;
                }
                j -= 1;
            }
            if (j < i) {
                break;
            }
            swap(ids, @as(usize, @intCast(i)), @as(usize, @intCast(j)));
        }
        const ju_final: usize = @intCast(j);
        ids[left_u + 1] = ids[ju_final];
        ids[ju_final] = temp;

        if (right - i + 1 >= j - left) {
            quicksort(ids, dists, i, right);
            quicksort(ids, dists, left, j - 1);
        } else {
            quicksort(ids, dists, left, j - 1);
            quicksort(ids, dists, i, right);
        }
    }
}

/// Swap two elements in a `u32` slice.
pub fn swap(arr: []u32, i: usize, j: usize) {
    const tmp = arr[i];
    arr[i] = arr[j];
    arr[j] = tmp;
}

/// Default X coordinate accessor for `[x, y]` tuples.
pub fn defaultGetX(p: [2]f64): f64 {
    return p[0];
}

/// Default Y coordinate accessor for `[x, y]` tuples.
pub fn defaultGetY(p: [2]f64): f64 {
    return p[1];
}
