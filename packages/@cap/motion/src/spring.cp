// Origin: Ported from _ref/blood/pkg/motion/spring.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Core spring vocabulary (`Spring`, `Token`, `Value`, `omega`, `zeta`, `flat`, `rest`, `retarget`,
// `moving`, `advance`) ported from `_ref/blood/pkg/motion/motion.blood` (same commit).
//
// The closed-form spring for every damping regime. A `Segment` starts at `(x0, v0)` toward
// `target`, and `pose(seg, t)` is a pure function of `t` seconds since start. A retarget starts
// a new segment from the exact current pose (`retargetAt`), preserving position and velocity.

const std = @import("std");

// ── Spring vocabulary (from motion.blood) ──────────────────────────────────────────────────────

/// Designer spring: settles in ~`duration` seconds; `bounce = 0` has no overshoot.
/// `duration` clamps to `[0.01, 1.0e6]` (non-finite -> `0.01`), `bounce` clamps to
/// `[-0.999, 0.999]` (`NaN` -> `0.0`), `omega = 2π / duration`, and
/// `zeta = 1 - bounce` (`bounce >= 0`) or `1 / (1 + bounce)` (`bounce < 0`).
pub struct Spring {
    duration: f32,
    bounce: f32,
    static fn init(duration: f32, bounce: f32): Spring { return Spring{ duration: duration, bounce: bounce }; }
    fn eql(other: Spring): bool { return _.duration == other.duration && _.bounce == other.bounce; }
}

/// A named token: the spring in and the shorter one out.
pub struct Token {
    enter: Spring,
    exit: Spring,
    fn eql(other: Token): bool { return _.enter.eql(other.enter) && _.exit.eql(other.exit); }
}

pub const TAU: f32 = 6.2831855;
const MAX_DURATION: f32 = 1.0e6;

/// Angular frequency `omega = 2π / clamped(duration)` in rad/s.
pub fn omega(s: Spring): f32 {
    const d: f32 = if (!std.math.isFinite(s.duration) || !(s.duration > 0.01))
        0.01
    else if (s.duration > MAX_DURATION)
        MAX_DURATION
    else
        s.duration;
    return TAU / d;
}

/// Damping ratio `zeta` derived from `bounce` clamped to `[-0.999, 0.999]` (`NaN` -> `0.0`).
pub fn zeta(s: Spring): f32 {
    const b: f32 = if (!(s.bounce == s.bounce))
        0.0
    else if (s.bounce > 0.999)
        0.999
    else if (s.bounce < -0.999)
        -0.999
    else
        s.bounce;
    return if (b >= 0.0) 1.0 - b else 1.0 / (1.0 + b);
}

/// `s` with its bounce taken out: utility UI keeps bounce 0 even on a bouncy token.
pub fn flat(s: Spring): Spring { return Spring{ duration: s.duration, bounce: 0.0 }; }

/// A sprung number: where it is drawn (`x`), how fast it moves (`v`) and where it is going (`to`).
pub struct Value {
    x: f32,
    v: f32,
    to: f32,
    fn eql(other: Value): bool { return _.x == other.x && _.v == other.v && _.to == other.to; }
}

/// At rest at `x`: first paint and direct manipulation start here with no animation.
pub fn rest(x: f32): Value {
    const rx: f32 = if (std.math.isFinite(x)) x else 0.0;
    return Value{ x: rx, v: 0.0, to: rx };
}

/// Redirect mid-flight, keeping current position and velocity exact.
pub fn retarget(m: *Value, to: f32) {
    if (std.math.isFinite(to)) m.to = to;
}

pub fn moving(m: Value): bool { return m.x != m.to || m.v != 0.0; }

/// Move `m` `dt` seconds along spring `s` exactly (`sample`, no substeps), landing on target once
/// within `eps` in position and `eps * omega(s)` in speed. Returns whether it is still moving.
pub fn advance(m: *Value, s: Spring, dt: f32, eps: f32): bool {
    if (!std.math.isFinite(m.to)) {
        m.to = if (std.math.isFinite(m.x)) m.x else 0.0;
    }
    if (!moving(m.*)) return false;
    const p: Pose = sample(s, m.x, m.v, m.to, dt);
    m.x = p.x;
    m.v = p.v;
    if (eps > 0.0 && @abs(m.x - m.to) < eps && @abs(m.v) < eps * omega(s)) {
        m.x = m.to;
        m.v = 0.0;
    }
    return moving(m.*);
}

// ── Closed-form spring solver (from spring.blood) ──────────────────────────────────────────────

/// Where a sprung value is (`x`) and how fast it moves (`v`, units a second).
pub struct Pose {
    x: f32,
    v: f32,
    fn eql(other: Pose): bool { return _.x == other.x && _.v == other.v; }
}

struct Envelope {
    ex: f32,
    ev: f32,
}

/// A segment's offset from its target as a closed form in `t`, one variant per damping regime.
pub enum Form {
    /// Already at the target and still.
    Rest,
    /// Underdamped: `e^(-decay t) (x_cos cos omega t + x_sin sin omega t)`.
    Under: { decay: f32, omega: f32, x_cos: f32, x_sin: f32, v_cos: f32, v_sin: f32 },
    /// Critically damped: `(x_const + x_lin t) e^(-decay t)`.
    Critical: { decay: f32, x_const: f32, x_lin: f32, v_const: f32, v_lin: f32 },
    /// Overdamped: `x_slow e^(slow t) + x_fast e^(fast t)`; `slow` nearer zero.
    Over: { slow: f32, fast: f32, x_slow: f32, x_fast: f32 },
}

/// One spring segment: it left `(x0, v0)` toward `target`, and `form` is its closed form.
pub struct Segment {
    target: f32,
    x0: f32,
    v0: f32,
    form: Form,
}

/// Start of the C2 quintic settle taper window (`3.0..4.0` s) before `MAX_SETTLE`.
const SETTLE_TAPER_START: f32 = 3.0;

/// Longest any segment may take to settle, in seconds.
pub const MAX_SETTLE: f32 = 4.0;

fn restSegment(at: f32): Segment {
    const x: f32 = if (std.math.isFinite(at)) at else 0.0;
    return Segment{ target: x, x0: x, v0: 0.0, form: .Rest };
}

fn finitePose(x: f32, v: f32, fallback: f32): Pose {
    if (std.math.isFinite(x) && std.math.isFinite(v)) return Pose{ x: x, v: v };
    return Pose{ x: fallback, v: 0.0 };
}

/// Clamped C2 quintic taper weight `(1 - u)^3 (1 + 3u + 6u^2)` for `u in [0, 1)`.
@inline
fn taperWeight(u: f32): f32 {
    const om: f32 = 1.0 - u;
    const s_raw: f32 = om * om * om * (1.0 + u * (3.0 + 6.0 * u));
    return if (s_raw > 1.0) 1.0 else s_raw;
}

/// C2 quintic settle taper over `(SETTLE_TAPER_START, MAX_SETTLE)`: zero value, slope, and
/// curvature error at `SETTLE_TAPER_START`, landing smoothly at `(target, 0.0)` at `MAX_SETTLE`.
fn taperPose(dx: f32, v: f32, target: f32, t: f32): Pose {
    if (!(t > SETTLE_TAPER_START)) return finitePose(target + dx, v, target);
    const span: f32 = MAX_SETTLE - SETTLE_TAPER_START;
    const u: f32 = (t - SETTLE_TAPER_START) / span;
    if (!(u < 1.0)) return Pose{ x: target, v: 0.0 };
    const u2: f32 = u * u;
    const om: f32 = 1.0 - u;
    const s: f32 = taperWeight(u);
    const ds: f32 = -(30.0 * u2 * om * om) / span;
    return finitePose(target + s * dx, s * v + ds * dx, target);
}

/// The segment of spring `s` leaving `x0` with velocity `v0` toward `target`. Critical when
/// `|zeta - 1| < 1e-4`. Non-finite inputs or duration snap immediately to `Form.Rest`.
pub fn segment(s: Spring, x0: f32, v0: f32, target: f32): Segment {
    const safe_target: f32 = if (std.math.isFinite(target)) target else if (std.math.isFinite(x0)) x0 else 0.0;
    if (!std.math.isFinite(s.duration) || !std.math.isFinite(x0) || !std.math.isFinite(v0) || !std.math.isFinite(target)) {
        return restSegment(safe_target);
    }
    const a: f32 = x0 - target;
    const w: f32 = omega(s);
    const z: f32 = zeta(s);
    if (!std.math.isFinite(a) || !(w > 0.0) || !std.math.isFinite(w) || !(z > 0.0) || !std.math.isFinite(z)) {
        return restSegment(safe_target);
    }
    let form: Form = .Rest;
    if (a == 0.0 && v0 == 0.0) {
        form = .Rest;
    } else if (@abs(z - 1.0) < 0.000_1) {
        const b: f32 = v0 + w * a;
        const vl: f32 = -(w * b);
        // Store v0 directly: b - w * a == v0 avoids cancellation when |w * a| >> |v0|.
        if (!std.math.isFinite(b) || !std.math.isFinite(vl)) return restSegment(safe_target);
        form = .Critical { decay: w, x_const: a, x_lin: b, v_const: v0, v_lin: vl };
    } else if (z < 1.0) {
        const sigma: f32 = z * w;
        const wd: f32 = w * @sqrt(1.0 - z * z);
        if (!(sigma > 0.0) || !(wd > 0.0)) return restSegment(safe_target);
        const b: f32 = (v0 + sigma * a) / wd;
        const vs: f32 = -(a * wd) - sigma * b;
        // Store v0 directly: b * wd - sigma * a == v0 avoids cancellation.
        if (!std.math.isFinite(b) || !std.math.isFinite(vs)) return restSegment(safe_target);
        form = .Under { decay: sigma, omega: wd, x_cos: a, x_sin: b, v_cos: v0, v_sin: vs };
    } else {
        const root: f32 = @sqrt(z * z - 1.0);
        const sum: f32 = z + root;
        // Rationalized form avoids catastrophic cancellation in `z - sqrt(z^2 - 1)` at high zeta.
        const slow: f32 = -w / sum;
        const fast: f32 = -(w * sum);
        const gap: f32 = slow - fast;
        if (!(slow < 0.0) || !(gap > 0.0) || !std.math.isFinite(fast)) return restSegment(safe_target);
        const x_slow: f32 = (v0 - fast * a) / gap;
        // Direct formula avoids catastrophic cancellation in `a - x_slow` at high zeta.
        const x_fast: f32 = (slow * a - v0) / gap;
        if (!std.math.isFinite(x_slow) || !std.math.isFinite(x_fast) || !std.math.isFinite(x_slow * slow) || !std.math.isFinite(x_fast * fast)) {
            return restSegment(safe_target);
        }
        form = .Over { slow: slow, fast: fast, x_slow: x_slow, x_fast: x_fast };
    }
    return Segment{ target: target, x0: x0, v0: v0, form: form };
}

/// The pose `t` seconds into `seg`. At `t <= 0` (or `NaN`) it is `(x0, v0)`; across
/// `(SETTLE_TAPER_START, MAX_SETTLE)` a C2 quintic envelope lands smoothly at `(target, 0.0)`;
/// at `t >= MAX_SETTLE` (including `+Inf`) or exponential underflow it returns `(target, 0.0)`.
pub fn pose(seg: Segment, t: f32): Pose {
    const safe_target: f32 = if (std.math.isFinite(seg.target)) seg.target else 0.0;
    if (!(t > 0.0)) return finitePose(seg.x0, seg.v0, safe_target);
    if (!(t < MAX_SETTLE)) return Pose{ x: safe_target, v: 0.0 };
    let out = Pose{ x: safe_target, v: 0.0 };
    switch (seg.form) {
        .Rest => { out = Pose{ x: safe_target, v: 0.0 }; },
        .Under { decay, omega: wd, x_cos, x_sin, v_cos, v_sin } => {
            const e: f32 = @exp(-(decay * t));
            if (e > 0.0 && std.math.isFinite(e)) {
                const s: f32 = @sin(wd * t);
                const c: f32 = @cos(wd * t);
                out = taperPose(scaledOsc(x_cos, c, x_sin, s, e), scaledOsc(v_cos, c, v_sin, s, e), safe_target, t);
            }
        },
        .Critical { decay, x_const, x_lin, v_const, v_lin } => {
            const e: f32 = @exp(-(decay * t));
            if (e > 0.0 && std.math.isFinite(e)) {
                out = taperPose(scaledLin(x_const, x_lin, t, e), scaledLin(v_const, v_lin, t, e), safe_target, t);
            }
        },
        .Over { slow, fast, x_slow, x_fast } => {
            const e1: f32 = @exp(slow * t);
            const e2: f32 = @exp(fast * t);
            const dx1: f32 = if (e1 > 0.0 && std.math.isFinite(e1)) x_slow * e1 else 0.0;
            const dx2: f32 = if (e2 > 0.0 && std.math.isFinite(e2)) x_fast * e2 else 0.0;
            out = taperPose(dx1 + dx2, dx1 * slow + dx2 * fast, safe_target, t);
        },
    }
    return out;
}

/// The pose `t` seconds after leaving `x0` with velocity `v0` toward `target`, exact in every
/// regime. Allocation-free; build the `segment` once to sample it often.
pub fn sample(s: Spring, x0: f32, v0: f32, target: f32, t: f32): Pose {
    return pose(segment(s, x0, v0, target), t);
}

/// A new segment toward `target` from where `seg` is `t` seconds in, keeping exact `(x, v)`.
pub fn retargetAt(s: Spring, seg: Segment, t: f32, target: f32): Segment {
    const p: Pose = pose(seg, t);
    return segment(s, p.x, p.v, target);
}

@inline
fn scaledLin(a: f32, b: f32, u: f32, e: f32): f32 {
    return (((a as f64) + (b as f64) * (u as f64)) * (e as f64)) as f32;
}

@inline
fn scaledHypot(a: f32, b: f32, e: f32): f32 {
    return (std.math.hypot(a as f64, b as f64) * (e as f64)) as f32;
}

@inline
fn scaledOsc(a: f32, c: f32, b: f32, s: f32, e: f32): f32 {
    const sum: f32 = a * c + b * s;
    return if (std.math.isFinite(sum)) e * sum else (a * e) * c + (b * e) * s;
}

const W_LO_SCALE: f64 = 0.999999940395355224609375;      // 1 - 2^-24
const EXP_UPPER_PAD: f64 = 1.00000095367431640625;       // 1 + 2^-20
const SUB_EXP_PAD: f64 = 2.80259692864963414185e-45;     // 2^-148
const EXP_ZERO_CUTOFF: f64 = 105.0;                      // exp(-105) -> 0.0 in f32

@inline
fn fmaxNanF64(x: f64, y: f64): f64 {
    if (x != x) return x;
    if (y != y || y > x) return y;
    return x;
}

/// Rounds a non-negative `f64` upward to `f32` (requires `!(x < 0.0)`).
@inline
fn f64ToF32Up(x: f64): f32 {
    const r: f32 = x as f32;
    if (std.math.isFinite(r) && (r as f64) < x) {
        const bits: u32 = @as(u32, @bitCast(r)) + 1;
        return @as(f32, @bitCast(bits));
    }
    return r;
}

fn criticalMagF64(a: f32, b: f32, w_lo: f64, u: f64): f64 {
    const e: f64 = @exp(-(w_lo * u));
    if (!(e > 0.0)) return 0.0;
    return (@abs((a as f64) + (b as f64) * u) * e) * EXP_UPPER_PAD;
}

/// Conservative upper bound on `|scaledLin(a, b, u, e)|` for all finite `f32` `u >= t >= 0`.
fn criticalTail(a: f32, b: f32, w: f32, t: f32): f32 {
    if (!(w > 0.0)) return if (a == 0.0 && b == 0.0) 0.0 else std.math.inf(f32);
    if (!std.math.isFinite(w)) {
        if (t > 0.0) return 0.0;
        return if (std.math.isFinite(a)) @abs(a) else std.math.inf(f32);
    }
    const w_lo: f64 = (w as f64) * W_LO_SCALE;
    const tf: f64 = t;
    if (!(w_lo * tf <= EXP_ZERO_CUTOFF)) return 0.0;
    const t1_at_t: f64 = criticalMagF64(a, b, w_lo, tf);
    const af: f64 = a;
    const bf: f64 = b;
    const ext: f64 = if (b == 0.0) -1.0 else 1.0 / w_lo - af / bf;
    const t1_at_ext: f64 = if (std.math.isFinite(ext) && ext > tf) criticalMagF64(a, b, w_lo, ext) else 0.0;
    const t1: f64 = fmaxNanF64(t1_at_t, t1_at_ext);
    const u_max: f64 = (EXP_ZERO_CUTOFF / w_lo) * EXP_UPPER_PAD;
    const t2: f64 = fmaxNanF64(@abs(af + bf * tf), @abs(af + bf * u_max)) * SUB_EXP_PAD;
    return f64ToF32Up((t1 + t2) * EXP_UPPER_PAD);
}

/// Raw untapered upper envelopes `(ex, ev)` of `|x_raw(u) - target|` and `|v_raw(u)|` for all `u >= t`.
fn rawEnvelopes(seg: Segment, t: f32): Envelope {
    let out = Envelope{ ex: 0.0, ev: 0.0 };
    switch (seg.form) {
        .Rest => { out = Envelope{ ex: 0.0, ev: 0.0 }; },
        .Under { decay, omega: *, x_cos, x_sin, v_cos, v_sin } => {
            if (!(decay >= 0.0)) {
                out = Envelope{ ex: std.math.inf(f32), ev: std.math.inf(f32) };
            } else if (!std.math.isFinite(decay)) {
                if (t > 0.0) {
                    out = Envelope{ ex: 0.0, ev: 0.0 };
                } else {
                    out = Envelope{ ex: scaledHypot(x_cos, x_sin, 1.0), ev: scaledHypot(v_cos, v_sin, 1.0) };
                }
            } else {
                const e: f32 = @exp(-(decay * t));
                if (e > 0.0) {
                    out = Envelope{ ex: scaledHypot(x_cos, x_sin, e), ev: scaledHypot(v_cos, v_sin, e) };
                }
            }
        },
        .Critical { decay, x_const, x_lin, v_const, v_lin } => {
            out = Envelope{
                ex: criticalTail(x_const, x_lin, decay, t),
                ev: criticalTail(v_const, v_lin, decay, t),
            };
        },
        .Over { slow, fast, x_slow, x_fast } => {
            if (!(slow <= 0.0) || !(fast <= 0.0)) {
                out = Envelope{ ex: std.math.inf(f32), ev: std.math.inf(f32) };
            } else {
                const e1: f32 = if (!std.math.isFinite(slow)) (if (t > 0.0) 0.0 else 1.0) else @exp(slow * t);
                const e2: f32 = if (!std.math.isFinite(fast)) (if (t > 0.0) 0.0 else 1.0) else @exp(fast * t);
                const p1: f32 = if (e1 > 0.0) @abs(x_slow) * e1 else 0.0;
                const p2: f32 = if (e2 > 0.0) @abs(x_fast) * e2 else 0.0;
                const v1: f32 = if (p1 == 0.0) 0.0 else p1 * @abs(slow);
                const v2: f32 = if (p2 == 0.0) 0.0 else p2 * @abs(fast);
                out = Envelope{ ex: p1 + p2, ev: v1 + v2 };
            }
        },
    }
    return out;
}

/// Upper bound on `|s * v_raw + ds * dx|` across the settle taper window from `tau >= SETTLE_TAPER_START`.
@inline
fn taperSpeedWithinEnv(tau: f32, ex: f32, ev_raw: f32, ev: f32): bool {
    if (!(tau < MAX_SETTLE)) return true;
    const span: f32 = MAX_SETTLE - SETTLE_TAPER_START;
    const u: f32 = if (tau > SETTLE_TAPER_START) (tau - SETTLE_TAPER_START) / span else 0.0;
    const u2: f32 = u * u;
    const om: f32 = 1.0 - u;
    const s: f32 = taperWeight(u);
    const ds_max: f32 = if (u > 0.5) (30.0 * u2 * om * om) / span else 1.875 / span;
    return s * ev_raw + ds_max * ex <= ev;
}

/// Whether displacement stays within `ep` and speed within `ev` from `t` onward (including taper).
fn settledFromCached(seg: Segment, t: f32, ep: f32, ev: f32, taper_state: *u8): bool {
    const env = rawEnvelopes(seg, t);
    if (!(env.ex <= ep && env.ev <= ev)) return false;
    if (t > SETTLE_TAPER_START) return taperSpeedWithinEnv(t, env.ex, env.ev, ev);
    if (taper_state.* == 0) {
        const env3 = rawEnvelopes(seg, SETTLE_TAPER_START);
        taper_state.* = if (taperSpeedWithinEnv(SETTLE_TAPER_START, env3.ex, env3.ev, ev)) 2 else 1;
    }
    return taper_state.* == 2;
}

/// The time `form`'s envelope takes to shrink by `e`: the bracket `settleWithin` doubles from.
fn timeScale(form: Form): f32 {
    return switch (form) {
        .Rest => 0.0,
        .Under { decay, omega: *, x_cos: *, x_sin: *, v_cos: *, v_sin: * } => 1.0 / decay,
        .Critical { decay, x_const: *, x_lin: *, v_const: *, v_lin: * } => 1.0 / decay,
        .Over { slow, fast: *, x_slow: *, x_fast: * } => -1.0 / slow,
    };
}

fn isRestForm(form: Form): bool {
    return switch (form) { .Rest => true, else => false };
}

/// Seconds into `seg` after which its offset stays within `ep` and its speed within `ev` (units/s),
/// capped at `MAX_SETTLE`. Doubles an upper bracket from `timeScale`, then runs 32 bisections.
pub fn settleWithin(seg: Segment, ep: f32, ev: f32): f32 {
    if (isRestForm(seg.form)) return 0.0;
    if (!(ep > 0.0) || !(ev > 0.0)) return MAX_SETTLE;
    let taper_state: u8 = 0;
    if (settledFromCached(seg, 0.0, ep, ev, *taper_state)) return 0.0;
    const scale: f32 = timeScale(seg.form);
    const start_h: f32 = if (std.math.isFinite(scale) && scale > 0.001)
        (if (scale < MAX_SETTLE) scale else MAX_SETTLE)
    else
        0.001;
    let hi: f32 = start_h;
    while (true) {
        if (hi >= MAX_SETTLE) { hi = MAX_SETTLE; break; }
        if (settledFromCached(seg, hi, ep, ev, *taper_state)) break;
        hi = hi * 2.0;
    }
    if (hi >= MAX_SETTLE && !settledFromCached(seg, MAX_SETTLE, ep, ev, *taper_state)) return MAX_SETTLE;
    let lo: f32 = 0.0;
    let h: f32 = hi;
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        const mid: f32 = 0.5 * (lo + h);
        if (settledFromCached(seg, mid, ep, ev, *taper_state)) { h = mid; } else { lo = mid; }
    }
    return h;
}

/// `settleWithin` with thresholds `eps` in position and `10 * eps` a second in speed.
pub fn settleAfter(seg: Segment, eps: f32): f32 { return settleWithin(seg, eps, eps * 10.0); }

/// Seconds until a unit step (0 to 1 from rest) on `s` stays within `eps` and `10 * eps` / s.
pub fn settling(s: Spring, eps: f32): f32 { return settleAfter(segment(s, 0.0, 0.0, 1.0), eps); }
