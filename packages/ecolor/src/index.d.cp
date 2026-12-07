// Type definitions for CP

import {  } from "./gamma.cp";
import {  } from "./rgba.cp";
import {  } from "./color32.cp";
import {  } from "./hsva.cp";
import {  } from "./hex_color.cp";
import {  } from "./cint_impl.cp";
export class LinearRgb {
    r: f32,
    g: f32,
    b: f32,
    fn fromRgba(c: Rgba): LinearRgb;
    fn toRgba(alpha: f32): Rgba;
}

export class EncodedSrgb {
    r: u8,
    g: u8,
    b: u8,
    fn fromColor32(c: Color32): EncodedSrgb;
    fn toColor32(alpha: u8): Color32;
}

export fn relativeLuminance(c: Color32): f32;
export fn contrastRatio(a: Color32, b: Color32): f32;
export fn rgbaFromColor32(c: Color32): Rgba;
export fn color32FromRgba(c: Rgba): Color32;
export fn buildSrgbToLinearLut(): [256]f32;
