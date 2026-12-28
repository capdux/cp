// Origin: Ported from _ref/blood/pkg/motion/flow.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// A reach is a nonempty measured curve. A mark carries both a place and the distance from the
// source. Starting two reaches at the same mark forks the route without resetting distance or
// allocating any node IDs. A pulse is a change of coordinates between seconds and measured distance.

const std = @import("std");
import { ManagedVec } from "cap:col";

/// Why a reach or pulse was refused. Nothing is computed for refused input.
pub err FlowError {
    /// The start mark, a guide, a distance or a pulse timing was invalid or degenerate.
    Timeline,
    /// Allocation failure while constructing a measured reach path.
    OutOfMemory,
}

/// Radius is in drawing units. Drag multiplies distance: 2 takes twice as long as 1.
pub struct Knot {
    x: f32,
    y: f32,
    radius: f32,
    drag: f32 = 1.0,

    fn start(): Mark { return Mark{ site: _, distance: 0.0 }; }
}

/// A site along a flow path paired with its cumulative measured distance from the origin.
pub struct Mark {
    site: Knot,
    distance: f32,

    /// Start a narrower branch on exactly the same clock.
    fn fork(radius: f32): Mark {
        return Mark{
            site: Knot{ x: _.site.x, y: _.site.y, radius: radius, drag: _.site.drag },
            distance: _.distance,
        };
    }

    /// Build a measured `Reach` starting at this mark and passing through `guides`.
    fn through(alloc: std.mem.Allocator, guides: []const Knot): Reach ! FlowError {
        return Reach.build(alloc, _, guides);
    }
}

fn validKnot(k: Knot): bool {
    return std.math.isFinite(k.x) && std.math.isFinite(k.y)
        && k.radius > 0.0 && std.math.isFinite(k.radius)
        && k.drag > 0.0 && std.math.isFinite(k.drag);
}

fn spanF64(a: Knot, b: Knot): f64 {
    return std.math.hypot((b.x as f64) - (a.x as f64), (b.y as f64) - (a.y as f64));
}

fn betweenKnots(a: Knot, b: Knot, t: f64): Knot {
    const om: f64 = 1.0 - t;
    return Knot{
        x: ((a.x as f64) * om + (b.x as f64) * t) as f32,
        y: ((a.y as f64) * om + (b.y as f64) * t) as f32,
        radius: ((a.radius as f64) * om + (b.radius as f64) * t) as f32,
        drag: ((a.drag as f64) * om + (b.drag as f64) * t) as f32,
    };
}

/// Cubic through the guides with chord-length tangents. Radius and drag stay between authored values.
fn curveKnot(a: Knot, b: Knot, c: Knot, d: Knot, u: f32): Knot {
    const uf: f64 = u;
    const p: Knot = betweenKnots(b, c, uf);
    const vf: f64 = 1.0 - uf;
    const h: f64 = spanF64(b, c);
    const k: f64 = uf * vf * (vf - uf);
    const m: f64 = uf * vf * vf * h / (spanF64(a, b) + h);
    const n: f64 = uf * uf * vf * h / (spanF64(c, d) + h);
    const bx: f64 = b.x;
    const by: f64 = b.y;
    const cx: f64 = c.x;
    const cy: f64 = c.y;
    const x: f64 = bx + (cx - bx) * uf - k * (cx - bx) + m * (cx - (a.x as f64)) - n * ((d.x as f64) - bx);
    const y: f64 = by + (cy - by) * uf - k * (cy - by) + m * (cy - (a.y as f64)) - n * ((d.y as f64) - by);
    return Knot{ x: x as f32, y: y as f32, radius: p.radius, drag: p.drag };
}

/// A nonempty measured curve of sampled `Mark`s with RAII-managed storage.
pub struct Reach {
    path: ManagedVec<Mark>,

    /// Builds a measured `Reach` from `start` through one or more `guides`.
    static fn build(alloc: std.mem.Allocator, start: Mark, guides: []const Knot): Reach ! FlowError {
        if (guides.len == 0 || !validKnot(start.site) || !std.math.isFinite(start.distance)) {
            return FlowError.Timeline;
        }
        let path = ManagedVec<Mark>.init(alloc);
        const steps_per: usize = if (guides.len == 1) 1 else 8;
        path.reserve(1 + guides.len * steps_per) catch return FlowError.OutOfMemory;
        path.push(start) catch return FlowError.OutOfMemory;

        let a: Knot = start.site;
        let b: Knot = a;
        let prev: Mark = start;
        let i: usize = 0;
        while (i < guides.len) : (i += 1) {
            const c: Knot = guides[i];
            if (!validKnot(c) || !(spanF64(b, c) > 0.0)) return FlowError.Timeline;
            const d: Knot = if (i + 1 < guides.len) guides[i + 1] else c;
            let j: usize = 1;
            while (j <= steps_per) : (j += 1) {
                const site: Knot = if (j == steps_per) c else curveKnot(a, b, c, d, (j as f32) / (steps_per as f32));
                const distance: f32 = ((prev.distance as f64) + spanF64(prev.site, site) * 0.5 * ((prev.site.drag as f64) + (site.drag as f64))) as f32;
                if (!(distance > prev.distance) || !std.math.isFinite(distance)) return FlowError.Timeline;
                prev = Mark{ site: site, distance: distance };
                path.push(prev) catch return FlowError.OutOfMemory;
            }
            a = b;
            b = c;
        }
        return Reach{ path: move path };
    }

    /// Constructs a `Reach` directly from pre-measured, strictly increasing marks.
    static fn fromMarks(alloc: std.mem.Allocator, marks: []const Mark): Reach ! FlowError {
        if (marks.len < 2) return FlowError.Timeline;
        let path = ManagedVec<Mark>.init(alloc);
        path.reserve(marks.len) catch return FlowError.OutOfMemory;
        let i: usize = 0;
        while (i < marks.len) : (i += 1) {
            const m = marks[i];
            if (!validKnot(m.site) || !std.math.isFinite(m.distance)) return FlowError.Timeline;
            if (i > 0 && !(m.distance > marks[i - 1].distance)) return FlowError.Timeline;
            path.push(m) catch return FlowError.OutOfMemory;
        }
        return Reach{ path: move path };
    }

    fn first(): Mark { return _.path.asSlice()[0]; }
    fn last(): Mark { const s = _.path.asSlice(); return s[s.len - 1]; }
    fn count(): usize { return _.path.length(); }
    fn mark(i: usize): Mark { return _.path.asSlice()[i]; }

    /// Clamp outside this branch so cameras leading/trailing never extrapolate off-curve.
    fn at(distance: f32): Mark {
        const s = _.path.asSlice();
        if (!(distance > s[0].distance)) return s[0];
        if (distance >= s[s.len - 1].distance) return s[s.len - 1];
        let lo: usize = 0;
        let hi: usize = s.len - 1;
        while (lo + 1 < hi) {
            const mid: usize = lo + (hi - lo) / 2;
            if (s[mid].distance <= distance) { lo = mid; } else { hi = mid; }
        }
        const a: Mark = s[lo];
        const b: Mark = s[hi];
        const t: f64 = ((distance as f64) - (a.distance as f64)) / ((b.distance as f64) - (a.distance as f64));
        return Mark{ site: betweenKnots(a.site, b.site, t), distance: distance };
    }

    /// Samples this reach at normalized progress `t` in `[0, 1]`.
    fn fraction(t: f32): Mark {
        if (!(t > 0.0)) return _.first();
        if (t >= 1.0) return _.last();
        const first_d: f64 = _.first().distance;
        const last_d: f64 = _.last().distance;
        return _.at((first_d + (last_d - first_d) * (t as f64)) as f32);
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.path.deinit(); }
}

/// Linear coordinate transform between wall-clock seconds and measured reach distance.
pub struct Pulse {
    anchor: f32,
    at_s: f64,
    pulse_speed: f32,

    /// The pulse crosses this mark at `at_s`. Negative speeds run upstream.
    static fn cross(mark: Mark, at_s: f64, spd: f32): Pulse ! FlowError {
        if (!std.math.isFinite(at_s) || !std.math.isFinite(mark.distance) || !std.math.isFinite(spd) || spd == 0.0) {
            return FlowError.Timeline;
        }
        return Pulse{ anchor: mark.distance, at_s: at_s, pulse_speed: spd };
    }

    /// Fit to two crossings; downstream/upstream arms can arrive at different times from a shared fork.
    static fn between(start_mark: Mark, depart_s: f64, end_mark: Mark, arrive_s: f64): Pulse ! FlowError {
        const elapsed: f64 = arrive_s - depart_s;
        if (!(elapsed > 0.0) || !std.math.isFinite(elapsed)) return FlowError.Timeline;
        return Pulse.cross(start_mark, depart_s, (((end_mark.distance as f64) - (start_mark.distance as f64)) / elapsed) as f32);
    }

    fn speed(): f32 { return _.pulse_speed; }

    fn at(seconds: f64): f32 {
        return ((_.anchor as f64) + (seconds - _.at_s) * (_.pulse_speed as f64)) as f32;
    }

    fn when(mark: Mark): f64 {
        return _.at_s + ((mark.distance as f64) - (_.anchor as f64)) / (_.pulse_speed as f64);
    }
}
