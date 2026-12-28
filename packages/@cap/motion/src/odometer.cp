// Origin: Ported from _ref/blood/pkg/motion/odometer.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Decimal wheels keyed by place. Travel is continuous even when several turns are requested
// between display ticks. `x` and `v` are measured in faces.

const std = @import("std");
import { ManagedVec, OwnedStr } from "cap:col";
import { clamp01 } from "./ease.cp";
import { Spring, Value, omega, rest, retarget, moving, advance } from "./spring.cp";

/// Active Hermite braking state for a decimal digit wheel.
pub struct OdometerBrake {
    start_x: f32,
    speed: f32,
    elapsed: f32,
    span: f32,
}

/// The two adjacent decimal glyphs covering a wheel's window.
pub struct OdometerFaces {
    first: u64,
    second: u64,
    fraction: f32,
    reveal: f32,

    fn eql(other: OdometerFaces): bool {
        return _.first == other.first && _.second == other.second
            && _.fraction == other.fraction && _.reveal == other.reveal;
    }
}

/// One decimal digit column of an `Odometer`.
pub struct OdometerWheel {
    phase: Value,
    reveal: Value,
    delay: f32 = 0.0,
    brake: OdometerBrake? = null,

    /// The two adjacent glyphs that cover the window. Works to the left of zero.
    fn faces(): OdometerFaces {
        const x: f32 = @floor(_.phase.x);
        const a: u64 = digitAt(x as i32) as u64;
        return OdometerFaces{ first: a, second: (a + 1) % 10, fraction: _.phase.x - x, reveal: clamp01(_.reveal.x) };
    }

    fn roll(*_, digit: i32, direction: i32, w_omega: f32) {
        const old: i32 = _.phase.to as i32;
        let target: i32 = direct(old, digit, direction);
        if (target == old) return;
        const moved: f32 = (target - old) as f32;
        const here: i32 = @round(_.phase.x) as i32;
        const ahead: i32 = target - here;
        const lag: f32 = _.phase.to - _.phase.x;
        const v: f32 = _.phase.v;
        const remaining: f32 = (target as f32) - _.phase.x;
        // Producer bursts never queue unbounded revolutions; reversals brake toward the closer face.
        const sign: i32 = if (ahead < 0) -1 else 1;
        if (v * moved < 0.0 && v * remaining > 0.0 && @abs(remaining) > 5.0) {
            target -= 10 * sign;
        } else if (@abs(ahead) > 14) {
            const abs_ahead: i32 = @as(i32, @intCast(@abs(ahead)));
            target = here + sign * (5 + @rem(abs_ahead - 5, 10));
        }
        retarget(*_.phase, target as f32);
        const d: f32 = _.phase.to - _.phase.x;
        const cruise: f32 = @max(@as(f32, 36.0), 1.8 * w_omega);
        if (v * d > 0.0 && moved * d > 0.0 && lag * d > 0.0 && @abs(lag) >= 1.5 && @abs(d) * w_omega > 2.0 * cruise) {
            _.brake = makeBrake(_.phase, 1.5 * @abs(d) / cruise);
        } else {
            _.brake = null;
        }
    }

    fn tick(*_, spring: Spring, dt: f32): bool {
        const left: f32 = @max(@as(f32, 0.0), dt - _.delay);
        _.delay = @max(@as(f32, 0.0), _.delay - dt);
        if (left == 0.0) return wheelMoving(_.*);
        * = advance(*_.reveal, spring, left, 0.0005);
        if (b := _.brake) {
            const elapsed: f32 = b.elapsed + left;
            if (elapsed >= b.span) {
                _.phase = rest(_.phase.to);
                _.brake = null;
            } else {
                const u: f32 = elapsed / b.span;
                const inv: f32 = 1.0 - u;
                const dist: f32 = _.phase.to - b.start_x;
                _.phase.x = b.start_x + u * u * (3.0 - 2.0 * u) * dist + (u * inv * inv) * b.span * b.speed;
                _.phase.v = 6.0 * u * inv * dist / b.span + inv * (1.0 - 3.0 * u) * b.speed;
                _.brake = OdometerBrake{ start_x: b.start_x, speed: b.speed, elapsed: elapsed, span: b.span };
            }
        } else if (moving(_.phase)) {
            * = advance(*_.phase, spring, left, 0.0005);
        }
        // Keep fractional precision for long-running counters.
        if (@abs(_.phase.x) > 512.0) {
            const turns: f32 = @round(_.phase.x / 10.0) * 10.0;
            _.phase.x -= turns;
            _.phase.to -= turns;
            if (b := _.brake) {
                _.brake = OdometerBrake{ start_x: b.start_x - turns, speed: b.speed, elapsed: b.elapsed, span: b.span };
            }
        }
        return wheelMoving(_.*);
    }
}

fn places(n: u64): u64 {
    let q: u64 = n;
    let count: u64 = 1;
    while (q >= 10) { q /= 10; count += 1; }
    return count;
}

fn wheelMoving(w: OdometerWheel): bool {
    return moving(w.phase) || moving(w.reveal) || w.delay > 0.0 || w.brake != null;
}

fn digitAt(place: i32): i32 { return @mod(place, 10); }

fn direct(start_place: i32, face: i32, trend: i32): i32 {
    const travel: i32 = face - digitAt(start_place);
    const delta: i32 = if (trend > 0 && travel < 0) travel + 10 else if (trend < 0 && travel > 0) travel - 10 else travel;
    return start_place + delta;
}

fn makeBrake(m: Value, span: f32): OdometerBrake {
    const d: f32 = m.to - m.x;
    // A Hermite stop is monotone if v0 * duration <= 3 * distance.
    const limit: f32 = if (m.v * d > 0.0) 3.0 * d / m.v else span;
    return OdometerBrake{ start_x: m.x, speed: m.v, elapsed: 0.0, span: if (span < limit) span else limit };
}

fn formatU64Into(out: *OwnedStr, value: u64) {
    out.clearRetainingCapacity();
    let buf: [24]u8 = [0; 24];
    const formatted = std.fmt.bufPrint(buf[0..], "{d}", .{value}) catch return;
    out.appendSlice(formatted) catch return;
}

/// `wheels()[0]` is the units place, independent of how many columns are on screen.
/// The formatted value is also available as one string slice via `label()`.
pub struct Odometer {
    wheel_list: ManagedVec<OdometerWheel>,
    target_val: u64,
    label_str: OwnedStr,
    /// Stagger base in seconds used for newly revealed digit delays in `Odometer.set`.
    duration: f32,
    spring: Spring,

    /// Builds an odometer resting at `value` across `columns` decimal places, with `duration` in
    /// seconds (`Spring{ duration: duration * 0.62831853, bounce: 0.0 }`). Returns `null` when
    /// `columns` is outside `1..=20`, `value` needs > `columns` digits, or `duration` is outside `[0.01, 10.0]`.
    static fn init(alloc: std.mem.Allocator, value: u64, columns: u64, duration: f32): Odometer? {
        if (columns == 0 || columns > 20 || places(value) > columns || !(duration >= 0.01 && duration <= 10.0)) {
            return null;
        }
        let wheel_list = ManagedVec<OdometerWheel>.init(alloc);
        const col_usize: usize = columns as usize;
        wheel_list.reserve(col_usize) catch return null;
        let q: u64 = value;
        let i: usize = 0;
        while (i < col_usize) : (i += 1) {
            const shown: f32 = if (i == 0 || q > 0) 1.0 else 0.0;
            wheel_list.push(OdometerWheel{ phase: rest((q % 10) as f32), reveal: rest(shown) }) catch return null;
            q /= 10;
        }
        // Pre-reserve 24 bytes so u64 updates never reallocate.
        let label_str = OwnedStr.init(alloc);
        label_str.reserve(24) catch return null;
        formatU64Into(*label_str, value);
        return Odometer{
            wheel_list: move wheel_list,
            target_val: value,
            label_str: move label_str,
            duration: duration,
            spring: Spring{ duration: duration * 0.62831853, bounce: 0.0 },
        };
    }

    /// Same bounds as `Odometer.init` (checked against `spring.duration`), advancing on `spring` directly.
    static fn withSpring(alloc: std.mem.Allocator, value: u64, columns: u64, spring: Spring): Odometer? {
        if (base := Odometer.init(alloc, value, columns, spring.duration)) {
            let out = move base;
            out.spring = spring;
            return out;
        }
        return null;
    }

    /// Read-only view of the digit wheels, with index `0` as the units place.
    fn wheels(): []const OdometerWheel { return _.wheel_list.asSlice(); }
    /// Mutable view of the digit wheels (index `0` is the units place).
    fn wheelsMut(*_): []OdometerWheel { return _.wheel_list.asMutSlice(); }
    /// Decimal text of the current target value.
    fn label(): []const u8 { return _.label_str.asSlice(); }
    /// Current target value.
    fn target(): u64 { return _.target_val; }

    /// Returns whether any wheel is still moving, delayed, or braking.
    fn isMoving(): bool {
        const ws = _.wheel_list.asSlice();
        let i: usize = 0;
        while (i < ws.len) : (i += 1) {
            if (wheelMoving(ws[i])) return true;
        }
        return false;
    }

    /// Retarget without dropping position or velocity; carries start together, new places cascade.
    fn set(*_, value: u64, reduced: bool): bool {
        let ws = _.wheel_list.asMutSlice();
        if (places(value) > ws.len as u64) return false;
        if (value == _.target_val && !reduced) return true;
        const old_count: usize = places(_.target_val) as usize;
        const direction: i32 = if (value < _.target_val) -1 else 1;
        const w_omega: f32 = omega(_.spring);
        let q: u64 = value;
        let i: usize = 0;
        while (i < ws.len) : (i += 1) {
            let w: OdometerWheel = ws[i];
            const digit: i32 = (q % 10) as i32;
            const show: f32 = if (i == 0 || q > 0) 1.0 else 0.0;
            if (reduced) {
                w = OdometerWheel{ phase: rest(digit as f32), reveal: rest(show) };
            } else if (show == 0.0) {
                w.delay = 0.0;
                retarget(*w.reveal, 0.0);
            } else if (w.reveal.to == 0.0 && w.reveal.x == 0.0) {
                const newly: f32 = if (i > old_count) (i - old_count) as f32 else 0.0;
                w.phase = rest(digit as f32);
                w.brake = null;
                w.delay = _.duration * @min(@as(f32, 0.30), 0.14 + 0.045 * newly);
                retarget(*w.reveal, 1.0);
            } else {
                retarget(*w.reveal, 1.0);
                w.roll(digit, direction, w_omega);
            }
            ws[i] = w;
            q /= 10;
        }
        _.target_val = value;
        formatU64Into(*_.label_str, value);
        return true;
    }

    /// Drop unseen full laps and Hermite-brake moving wheels into the nearest forward copy in `span` s.
    fn finish(*_, span: f32) {
        if (!(span > 0.0 && std.math.isFinite(span))) {
            * = _.set(_.target_val, true);
            return;
        }
        let ws = _.wheel_list.asMutSlice();
        let i: usize = 0;
        while (i < ws.len) : (i += 1) {
            let w: OdometerWheel = ws[i];
            const d: f32 = w.phase.to - w.phase.x;
            if (@abs(d) > 10.0) {
                const laps: f32 = @floor(@abs(d) / 10.0) * 10.0;
                w.phase.to += if (d > 0.0) -laps else laps;
            }
            if (moving(w.phase)) w.brake = makeBrake(w.phase, span);
            w.delay = 0.0;
            ws[i] = w;
        }
    }

    /// Advances every wheel by `dt` seconds (non-positive/non-finite `dt` -> `0.0`).
    fn advance(*_, dt: f32): bool {
        const s: Spring = _.spring;
        let active: bool = false;
        const step: f32 = if (dt > 0.0 && std.math.isFinite(dt)) dt else 0.0;
        let ws = _.wheel_list.asMutSlice();
        let i: usize = 0;
        while (i < ws.len) : (i += 1) {
            let w: OdometerWheel = ws[i];
            const more: bool = w.tick(s, step);
            active = active || more;
            ws[i] = w;
        }
        return active;
    }

    /// Retarget to `value` and advance by `dt` seconds; with `reduced`, snaps immediately.
    fn update(*_, value: u64, dt: f32, reduced: bool): bool {
        * = _.set(value, reduced);
        return _.advance(dt);
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.wheel_list.deinit();
        _.label_str.deinit();
    }
}
