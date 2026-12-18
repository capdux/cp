// cap/test/testPkgDpi.cp — Comprehensive unit tests for dpi package
// Covers:
//   1. Portable IEEE-754 round/trunc/copysign and Pixel saturating rounded conversions
//   2. validateScaleFactor (positive normal, 0.0, negative, NaN, Inf)
//   3. LogicalPosition / PhysicalPosition / Position conversions & array conversions
//   4. LogicalSize / PhysicalSize / Size conversions & Size.clamp()
//   5. LogicalUnit / PhysicalUnit / PixelUnit & LogicalInsets / PhysicalInsets / Insets

import { test, expect } from "cap:test";
import {
    round,
    trunc,
    copysign,
    validateScaleFactor,
    pixelFromF64ToU8,
    pixelFromF64ToU16,
    pixelFromF64ToU32,
    pixelFromF64ToI8,
    pixelFromF64ToI16,
    pixelFromF64ToI32,
    LogicalUnit,
    PhysicalUnit,
    PixelUnit,
    LogicalPosition,
    PhysicalPosition,
    Position,
    LogicalSize,
    PhysicalSize,
    Size,
    LogicalInsets,
    PhysicalInsets,
    Insets,
} from "dpi";

test("dpi: portable IEEE-754 rounding and Pixel conversions", () => {
    expect(round(37.0) == 37.0).toBe(true);
    expect(round(37.4) == 37.0).toBe(true);
    expect(round(37.5) == 38.0).toBe(true);
    expect(round(37.9) == 38.0).toBe(true);
    expect(round(-37.4) == -37.0).toBe(true);
    expect(round(-37.5) == -38.0).toBe(true);
    expect(trunc(3.9) == 3.0).toBe(true);
    expect(trunc(-3.9) == -3.0).toBe(true);
    expect(copysign(5.0, -1.0) == -5.0).toBe(true);

    expect(pixelFromF64ToU8(37.5)).toBe(38 as u8);
    expect(pixelFromF64ToU8(-5.0)).toBe(0 as u8);
    expect(pixelFromF64ToU8(300.0)).toBe(255 as u8);
    expect(pixelFromF64ToU16(37.4)).toBe(37 as u16);
    expect(pixelFromF64ToU32(37.5)).toBe(38 as u32);
    expect(pixelFromF64ToI8(-37.5)).toBe(-38 as i8);
    expect(pixelFromF64ToI16(-37.5)).toBe(-38 as i16);
    expect(pixelFromF64ToI32(-37.5)).toBe(-38 as i32);
});

test("dpi: validateScaleFactor", () => {
    expect(validateScaleFactor(1.0)).toBe(true);
    expect(validateScaleFactor(1.5)).toBe(true);
    expect(validateScaleFactor(2.0)).toBe(true);
    expect(validateScaleFactor(0.0)).toBe(false);
    expect(validateScaleFactor(-1.0)).toBe(false);
    const inf: f64 = std.math.inf(f64);
    const nan: f64 = std.math.nan(f64);
    expect(validateScaleFactor(inf)).toBe(false);
    expect(validateScaleFactor(nan)).toBe(false);
});

test("dpi: LogicalPosition, PhysicalPosition, and Position", () => {
    const lp = LogicalPosition.new(100.0, 50.0);
    const pp = lp.toPhysical(2.0);
    expect(pp.x).toBe(200 as i32);
    expect(pp.y).toBe(100 as i32);

    const lp2 = pp.toLogical(2.0);
    expect(lp2.x == 100.0 && lp2.y == 50.0).toBe(true);

    const pos_l = Position.fromLogical(LogicalPosition.new(10.0, 20.0));
    expect(pos_l.isLogical()).toBe(true);
    const pos_p = pos_l.toPhysical(1.5);
    expect(pos_p.x).toBe(15 as i32);
    expect(pos_p.y).toBe(30 as i32);

    const pos_phys = Position.fromPhysical(PhysicalPosition.new(-30, 60));
    expect(pos_phys.isPhysical()).toBe(true);
    const back = pos_phys.toLogical(2.0);
    expect(back.x == -15.0 && back.y == 30.0).toBe(true);
});

test("dpi: LogicalSize, PhysicalSize, and Size.clamp", () => {
    const ls = LogicalSize.new(800.0, 600.0);
    const ps = ls.toPhysical(1.5);
    expect(ps.width).toBe(1200 as u32);
    expect(ps.height).toBe(900 as u32);

    const clamped = Size.clamp(
        Size.fromLogical(LogicalSize.new(1000.0, 200.0)),
        Size.fromPhysical(PhysicalSize.new(640, 480)),
        Size.fromPhysical(PhysicalSize.new(1920, 1080)),
        2.0,
    );
    expect(clamped.isPhysical()).toBe(true);
    expect(clamped.physical.width).toBe(1920 as u32);
    expect(clamped.physical.height).toBe(480 as u32);
});

test("dpi: PixelUnit and Insets", () => {
    const lu = LogicalUnit.new(50.0);
    const pu = lu.toPhysical(1.5);
    expect(pu.value).toBe(75 as i32);

    const u = PixelUnit.fromLogical(lu);
    expect(u.toPhysical(2.0).value).toBe(100 as i32);

    const li = LogicalInsets.new(10.0, 20.0, 30.0, 40.0);
    const pi = li.toPhysical(2.0);
    expect(pi.top).toBe(20 as u32);
    expect(pi.left).toBe(40 as u32);
    expect(pi.bottom).toBe(60 as u32);
    expect(pi.right).toBe(80 as u32);

    const ins = Insets.fromPhysical(pi);
    const li2 = ins.toLogical(2.0);
    expect(li2.eq(li)).toBe(true);
});
