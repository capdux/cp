// Type definitions for CP

import { LabValue, DeltaE, DE2000 } from "../../deltae/src/index.cp";
import { ALMOST_ONE, MINVAL, F32_TO_U8_TABLE, F64Quad, linearF32ToSrgbF32, srgbF32ToLinearF32, linearF32ToSrgb8UsingTable, linearU8ToSrgb8, srgb8ToLinearF32, rgbToLinearF32, rgbHueToRybHue, rybHueToRgbHue, normalizeAngle, applyScale, applyFixed, srgbToHsla, hslaToSrgb, srgbToLaba } from "./tables.cp";
import { NamedRgba, lookupNamedColor } from "./named.cp";
import { ParseColorError, ParsedRgba, xParseColorComponent, parseColorString } from "./parser.cp";
export class RgbaU8 {
    r: u8,
    g: u8,
    b: u8,
    a: u8,
}

export class RgbaF32 {
    r: f32,
    g: f32,
    b: f32,
    a: f32,
}

export class SrgbaTriad {
    first: SrgbaTuple,
    second: SrgbaTuple,
}

export class SrgbaSquare {
    first: SrgbaTuple,
    second: SrgbaTuple,
    third: SrgbaTuple,
}

export class SrgbaPixel {
    word: u32,
    fn rgba(red: u8, green: u8, blue: u8, alpha: u8): SrgbaPixel;
    fn withSrgbaU32(word_be: u32): SrgbaPixel;
    fn asRgba(): RgbaU8;
    fn toLinear(): LinearRgba;
    fn asSrgba32(): u32;
    fn asSrgbaTuple(): RgbaF32;
    fn eql(other: SrgbaPixel): bool;
}

export class SrgbaTuple {
    r: f32,
    g: f32,
    b: f32,
    a: f32,
    fn new(r: f32, g: f32, b: f32, a: f32): SrgbaTuple;
    fn default(): SrgbaTuple;
    fn fromPixel(pixel: SrgbaPixel): SrgbaTuple;
    fn fromRgbaU8(r: u8, g: u8, b: u8, a: u8): SrgbaTuple;
    fn fromRgbU8(r: u8, g: u8, b: u8): SrgbaTuple;
    fn fromNamed(name: &[]u8): SrgbaTuple?;
    fn fromStr(s: &[]u8): SrgbaTuple ! ParseColorError;
    fn fromHsla(h: f64, s: f64, l: f64, a: f64): SrgbaTuple;
    fn premultiply(): SrgbaTuple;
    fn demultiply(): SrgbaTuple;
    fn toTupleRgba(): RgbaF32;
    fn asRgbaU8(): RgbaU8;
    fn toSrgbU8(): RgbaU8;
    fn interpolate(other: SrgbaTuple, k_in: f64): SrgbaTuple;
    fn mulAlpha(alpha: f32): SrgbaTuple;
    fn toLinear(): LinearRgba;
    fn toRgbString(alloc: std.mem.Allocator): ![]u8;
    fn toRgbaString(alloc: std.mem.Allocator): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn toX1116BitRgbString(alloc: std.mem.Allocator): ![]u8;
    fn toLaba(): F64Quad;
    fn toHsla(): F64Quad;
    fn saturate(factor: f64): SrgbaTuple;
    fn saturateFixed(amount: f64): SrgbaTuple;
    fn lighten(factor: f64): SrgbaTuple;
    fn lightenFixed(amount: f64): SrgbaTuple;
    fn adjustHueFixed(amount: f64): SrgbaTuple;
    fn adjustHueFixedRyb(amount: f64): SrgbaTuple;
    fn complement(): SrgbaTuple;
    fn complementRyb(): SrgbaTuple;
    fn triad(): SrgbaTriad;
    fn square(): SrgbaSquare;
    fn labValue(): LabValue;
    fn deltaE(other: SrgbaTuple): f32;
    fn contrastRatio(other: SrgbaTuple): f64;
    fn eql(other: SrgbaTuple): bool;
    fn hashBits(): u64;
}

export class LinearRgba {
    r: f32,
    g: f32,
    b: f32,
    a: f32,
    fn withSrgba(red: u8, green: u8, blue: u8, alpha: u8): LinearRgba;
    fn withRgba(red: u8, green: u8, blue: u8, alpha: u8): LinearRgba;
    fn withComponents(red: f32, green: f32, blue: f32, alpha: f32): LinearRgba;
    fn fromArray(arr: [4]f32): LinearRgba;
    fn toArray(): [4]f32;
    fn isFullyTransparent(): bool;
    fn whenFullyTransparent(other: LinearRgba): LinearRgba;
    fn mulAlpha(alpha: f32): LinearRgba;
    fn srgbaPixel(): SrgbaPixel;
    fn tuple(): RgbaF32;
    fn toSrgb(): SrgbaTuple;
    fn eql(other: LinearRgba): bool;
}

