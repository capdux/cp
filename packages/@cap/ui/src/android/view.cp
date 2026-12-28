// Origin: Ported from _ref/blood/pkg/ui/android/view.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Android CapView/BloodView wire events, request bits, `AndroidInsets`, `Edges`, `ScrollVelocity`,
// predictive Back preview, IME/pinch decoders, and sp-to-dp font curve. Pure Safe CP Strict-RAII.
import { OwnedBytes, RaiiColError } from "cap:col";
import { HostEvent, isFiniteF32, maxF32, nonnegF32 } from "../gpu/abi.cp";
import { Insets as UiInsets } from "../style.cp";
import { EV_DOWN } from "../window/coreEvents.cp";

pub const REQ_WANTS_FRAME: u32 = 1;
pub const REQ_WANTS_KEYBOARD: u32 = 2;
pub const REQ_SNAPSHOT: u32 = 4;
pub const REQ_HANDLED: u32 = 8;
pub const REQ_DRAGGING: u32 = 16;
pub const REQ_BACK: u32 = 32;
pub const REQ_CAPTURE: u32 = 64;
pub const REQ_STOP_FLING: u32 = REQ_CAPTURE;
pub const REQ_BACK_PREVIEW: u32 = 128;
pub const EDITOR_BYTES_SHIFT: u5 = 8;
pub const MAX_EDITOR_BYTES: u32 = 0x00FF_FFFF;

pub const EV_EDGES: u32 = 257;
pub const EV_PINCH: u32 = 259;
pub const EV_EDIT: u32 = 260;
pub const EV_SUBMIT: u32 = 261;
pub const EV_EDITOR_HEIGHT: u32 = 262;
pub const EV_ACCESS: u32 = 263;
pub const EV_ACCESS_ACTION: u32 = 264;
pub const EV_EXTERNAL: u32 = 265;
pub const EV_TEXT_SCALE: u32 = 266;
pub const EV_BACK: u32 = 267;
pub const EV_IME: u32 = 268;
pub const EV_EDITOR_READY: u32 = 269;
pub const EV_EDITOR_DISMISS: u32 = 270;
pub const EV_EDITOR_TAP: u32 = 271;
pub const EV_DISPLAY_RATE: u32 = 272;
pub const BACK_START: u32 = 2;
pub const BACK_PROGRESS: u32 = 3;
pub const BACK_COMMIT: u32 = 5;
pub const BACK_CANCEL: u32 = 6;
pub const MOD_NON_FINGER: u32 = 0x0080_0000;
pub const SCROLL_VELOCITY_BYTES: usize = 8;
pub const EDGES_WIRE_BYTES: usize = 64;
pub const TEXT_SCALE_CURVE_BYTES: usize = 404;

@inline pub fn loadU32Le(d: []const u8, off: usize): u32 {
    return (d[off] as u32) | ((d[off + 1] as u32) << 8) | ((d[off + 2] as u32) << 16) | ((d[off + 3] as u32) << 24);
}
@inline pub fn loadI32Le(d: []const u8, off: usize): i32 { const r: u32 = loadU32Le(d, off); return @bitCast(r); }
@inline pub fn loadU64Le(d: []const u8, off: usize): u64 { return (loadU32Le(d, off) as u64) | ((loadU32Le(d, off + 4) as u64) << 32); }
@inline pub fn storeU32Le(out: []u8, off: usize, v: u32) {
    out[off] = (v & 0xFF) as u8; out[off + 1] = ((v >> 8) & 0xFF) as u8;
    out[off + 2] = ((v >> 16) & 0xFF) as u8; out[off + 3] = ((v >> 24) & 0xFF) as u8;
}
@inline pub fn storeU64Le(out: []u8, off: usize, v: u64) {
    storeU32Le(out, off, (v & 0xFFFF_FFFF) as u32); storeU32Le(out, off + 4, ((v >> 32) & 0xFFFF_FFFF) as u32);
}
pub fn pushU32Le(buf: *OwnedBytes, v: u32): void ! RaiiColError {
    let t: [4]u8 = [0, 0, 0, 0]; storeU32Le(t[0..4], 0, v); buf.appendSlice(t[0..4])?;
}
pub fn pushU64Le(buf: *OwnedBytes, v: u64): void ! RaiiColError {
    let t: [8]u8 = [0; 8]; storeU64Le(t[0..8], 0, v); buf.appendSlice(t[0..8])?;
}
@inline pub fn f32ToBits(v: f32): u32 { return @bitCast(v); }
@inline pub fn f32FromBits(bits: u32): f32 { return @bitCast(bits); }

/// System bar and soft-keyboard (IME) insets in logical density-independent points (dp).
pub struct AndroidInsets {
    left: f32 = 0.0, top: f32 = 0.0, right: f32 = 0.0, bottom: f32 = 0.0,
    static fn zero(): AndroidInsets { return AndroidInsets{}; }
    static fn init(left: f32, top: f32, right: f32, bottom: f32): AndroidInsets {
        return AndroidInsets{ left: left, top: top, right: right, bottom: bottom };
    }
    fn sanitize(): AndroidInsets {
        return AndroidInsets{ left: nonnegF32(_.left), top: nonnegF32(_.top), right: nonnegF32(_.right), bottom: nonnegF32(_.bottom) };
    }
    fn cover(o: AndroidInsets): AndroidInsets {
        return AndroidInsets{ left: maxF32(_.left, o.left), top: maxF32(_.top, o.top), right: maxF32(_.right, o.right), bottom: maxF32(_.bottom, o.bottom) };
    }
    fn toUiInsets(): UiInsets { return UiInsets{ left: _.left, top: _.top, right: _.right, bottom: _.bottom, specified: true }; }
    fn eql(o: AndroidInsets): bool { return _.left == o.left && _.top == o.top && _.right == o.right && _.bottom == o.bottom; }
}

/// The four edge rectangles reported together on `EV_EDGES`, including intermediate IME frames.
pub struct Edges {
    status: AndroidInsets = AndroidInsets{}, navigation: AndroidInsets = AndroidInsets{},
    cutout: AndroidInsets = AndroidInsets{}, ime: AndroidInsets = AndroidInsets{},
    static fn decode(data: []const u8): Edges? {
        if (data.len != EDGES_WIRE_BYTES) return null;
        return Edges{ status: decodeEdge(data, 0), navigation: decodeEdge(data, 16), cutout: decodeEdge(data, 32), ime: decodeEdge(data, 48) };
    }
    fn encode(out: []u8): bool {
        if (out.len < EDGES_WIRE_BYTES) return false;
        encodeEdge(out, 0, _.status); encodeEdge(out, 16, _.navigation); encodeEdge(out, 32, _.cutout); encodeEdge(out, 48, _.ime);
        return true;
    }
    fn combined(): AndroidInsets { return _.status.cover(_.navigation).cover(_.cutout.cover(_.ime)); }
    fn eql(o: Edges): bool { return _.status.eql(o.status) && _.navigation.eql(o.navigation) && _.cutout.eql(o.cutout) && _.ime.eql(o.ime); }
}

fn decodeEdge(data: []const u8, at: usize): AndroidInsets {
    return AndroidInsets{
        left: (loadU32Le(data, at) as f32) / 16.0, top: (loadU32Le(data, at + 4) as f32) / 16.0,
        right: (loadU32Le(data, at + 8) as f32) / 16.0, bottom: (loadU32Le(data, at + 12) as f32) / 16.0,
    };
}
fn encodeEdge(out: []u8, at: usize, ins: AndroidInsets) {
    const c = ins.sanitize();
    storeU32Le(out, at, @round(c.left * 16.0) as u32); storeU32Le(out, at + 4, @round(c.top * 16.0) as u32);
    storeU32Le(out, at + 8, @round(c.right * 16.0) as u32); storeU32Le(out, at + 12, @round(c.bottom * 16.0) as u32);
}

/// EV_SCROLL release and momentum velocity in physical pixels per second.
pub struct ScrollVelocity {
    vx: f32 = 0.0, vy: f32 = 0.0,
    fn toDp(scale: f32): ScrollVelocity {
        const s: f32 = if (isFiniteF32(scale) && scale > 0.0) scale else 1.0;
        return ScrollVelocity{ vx: _.vx / s, vy: _.vy / s };
    }
    fn eql(o: ScrollVelocity): bool { return _.vx == o.vx && _.vy == o.vy; }
}
pub fn scrollVelocity(data: []const u8): ScrollVelocity {
    if (data.len != SCROLL_VELOCITY_BYTES) return ScrollVelocity{};
    return ScrollVelocity{ vx: f32FromBits(loadU32Le(data, 0)), vy: f32FromBits(loadU32Le(data, 4)) };
}
pub fn encodeScrollVelocity(vx: f32, vy: f32, out: []u8): bool {
    if (out.len < SCROLL_VELOCITY_BYTES) return false;
    storeU32Le(out, 0, f32ToBits(vx)); storeU32Le(out, 4, f32ToBits(vy)); return true;
}

pub struct BackPreview { phase: u32 = BACK_CANCEL, progress: f32 = 0.0, edge: i32 = -1 }
pub fn decodeBackPreview(ev: HostEvent): BackPreview? {
    if (ev.kind != EV_BACK) return null;
    const raw: f32 = (ev.a as f32) / 10000.0;
    const p: f32 = if (!isFiniteF32(raw) || raw <= 0.0) 0.0 else if (raw >= 1.0) 1.0 else raw;
    return BackPreview{ phase: ev.mods, progress: p, edge: ev.b };
}
pub fn encodeBackPreview(phase: u32, progress: f32, edge: i32, t_ns: u64): HostEvent {
    const p: f32 = if (!isFiniteF32(progress) || progress <= 0.0) 0.0 else if (progress >= 1.0) 1.0 else progress;
    return HostEvent{ kind: EV_BACK, mods: phase, a: @round(p * 10000.0) as i32, b: edge, t_ns: t_ns };
}

pub struct ImeSample { height_dp: f32 = 0.0, lower_dp: f32 = 0.0, upper_dp: f32 = 0.0, animating: bool = false }
pub fn decodeImeSample(ev: HostEvent, data: []const u8): ImeSample? {
    if (ev.kind != EV_IME) return null;
    const up: f32 = if (data.len >= 4) ((loadU32Le(data, 0) as f32) / 16.0) else 0.0;
    return ImeSample{ height_dp: nonnegF32((ev.a as f32) / 16.0), lower_dp: nonnegF32((ev.b as f32) / 16.0), upper_dp: nonnegF32(up), animating: ev.mods != 0 };
}

pub struct PinchSample { ratio: f32 = 1.0, focus_x: f32 = 0.0, focus_y: f32 = 0.0, dx: f32 = 0.0, dy: f32 = 0.0, is_start: bool = false }
pub fn decodePinch(ev: HostEvent, data: []const u8): PinchSample? {
    if (ev.kind != EV_PINCH) return null;
    const rr = f32FromBits(ev.mods);
    const ratio: f32 = if (isFiniteF32(rr) && rr > 0.0) rr else 1.0;
    let dx: f32 = 0.0; let dy: f32 = 0.0;
    if (data.len == 8) { dx = (loadI32Le(data, 0) as f32) / 16.0; dy = (loadI32Le(data, 4) as f32) / 16.0; }
    return PinchSample{ ratio: ratio, focus_x: (ev.a as f32) / 16.0, focus_y: (ev.b as f32) / 16.0, dx: dx, dy: dy, is_start: data.len == 0 };
}

/// Convert a size in sp to dp with the 101-float (404-byte) system font curve reported by `EV_TEXT_SCALE`.
pub fn scaledSize(curve: []const u8, sp: f32): f32 {
    if (curve.len != TEXT_SCALE_CURVE_BYTES || !isFiniteF32(sp) || sp <= 0.0) return sp;
    if (sp >= 100.0) return sp * f32FromBits(loadU32Le(curve, 400)) / 100.0;
    const whole: usize = sp as usize;
    const a = f32FromBits(loadU32Le(curve, whole * 4));
    const b = f32FromBits(loadU32Le(curve, whole * 4 + 4));
    return a + (b - a) * (sp - (whole as f32));
}
pub fn encodeLinearTextScaleCurve(font_scale: f32, out: []u8): bool {
    if (out.len < TEXT_SCALE_CURVE_BYTES) return false;
    const s: f32 = if (isFiniteF32(font_scale) && font_scale > 0.0) font_scale else 1.0;
    let i: usize = 0;
    while (i <= 100) : (i += 1) { storeU32Le(out, i * 4, f32ToBits((i as f32) * s)); }
    return true;
}
@inline pub fn stripNonFinger(ev: HostEvent): HostEvent {
    if (ev.kind == EV_DOWN && (ev.mods & MOD_NON_FINGER) != 0) {
        return HostEvent{ kind: ev.kind, mods: ev.mods & (0xFFFF_FFFF ^ MOD_NON_FINGER), a: ev.a, b: ev.b, t_ns: ev.t_ns };
    }
    return ev;
}
