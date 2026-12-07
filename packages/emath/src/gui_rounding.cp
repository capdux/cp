// packages/emath/src/gui_rounding.cp — GUI pixel-grid rounding helpers (emath::GuiRounding)
const std = @import("std");
import { Vec2 } from "./vec2.cp";
import { Pos2 } from "./pos2.cp";
import { Rangef } from "./range.cp";
import { Rect } from "./rect.cp";

/// Logical-point rounding granularity used by egui (`1.0 / 32.0`).
pub const GUI_ROUNDING: f32 = 1.0 / 32.0;

/// Round a scalar `f32` to the nearest `GUI_ROUNDING` grid multiple (`round_ui`).
pub fn roundUiF32(v: f32): f32 {
    return @round(v / GUI_ROUNDING) * GUI_ROUNDING;
}

/// Floor a scalar `f32` to the `GUI_ROUNDING` grid (`floor_ui`).
pub fn floorUiF32(v: f32): f32 {
    return @floor(v / GUI_ROUNDING) * GUI_ROUNDING;
}

/// Ceil a scalar `f32` to the `GUI_ROUNDING` grid (`ceil_ui`).
pub fn ceilUiF32(v: f32): f32 {
    return @ceil(v / GUI_ROUNDING) * GUI_ROUNDING;
}

/// Round a `Vec2` to the `GUI_ROUNDING` grid.
pub fn roundUiVec2(v: Vec2): Vec2 {
    return Vec2{ .x = roundUiF32(v.x), .y = roundUiF32(v.y) };
}

/// Floor a `Vec2` to the `GUI_ROUNDING` grid.
pub fn floorUiVec2(v: Vec2): Vec2 {
    return Vec2{ .x = floorUiF32(v.x), .y = floorUiF32(v.y) };
}

/// Ceil a `Vec2` to the `GUI_ROUNDING` grid.
pub fn ceilUiVec2(v: Vec2): Vec2 {
    return Vec2{ .x = ceilUiF32(v.x), .y = ceilUiF32(v.y) };
}

/// Round a `Pos2` to the `GUI_ROUNDING` grid.
pub fn roundUiPos2(p: Pos2): Pos2 {
    return Pos2{ .x = roundUiF32(p.x), .y = roundUiF32(p.y) };
}

/// Floor a `Pos2` to the `GUI_ROUNDING` grid.
pub fn floorUiPos2(p: Pos2): Pos2 {
    return Pos2{ .x = floorUiF32(p.x), .y = floorUiF32(p.y) };
}

/// Ceil a `Pos2` to the `GUI_ROUNDING` grid.
pub fn ceilUiPos2(p: Pos2): Pos2 {
    return Pos2{ .x = ceilUiF32(p.x), .y = ceilUiF32(p.y) };
}

/// Round a `Rangef` to the `GUI_ROUNDING` grid.
pub fn roundUiRangef(r: Rangef): Rangef {
    return Rangef{ .min = roundUiF32(r.min), .max = roundUiF32(r.max) };
}

/// Floor a `Rangef` to the `GUI_ROUNDING` grid.
pub fn floorUiRangef(r: Rangef): Rangef {
    return Rangef{ .min = floorUiF32(r.min), .max = floorUiF32(r.max) };
}

/// Ceil a `Rangef` to the `GUI_ROUNDING` grid.
pub fn ceilUiRangef(r: Rangef): Rangef {
    return Rangef{ .min = ceilUiF32(r.min), .max = ceilUiF32(r.max) };
}

/// Round a `Rect` to the `GUI_ROUNDING` grid.
pub fn roundUiRect(r: Rect): Rect {
    return Rect{ .min = roundUiPos2(r.min), .max = roundUiPos2(r.max) };
}

/// Floor a `Rect` to the `GUI_ROUNDING` grid.
pub fn floorUiRect(r: Rect): Rect {
    return Rect{ .min = floorUiPos2(r.min), .max = floorUiPos2(r.max) };
}

/// Ceil a `Rect` to the `GUI_ROUNDING` grid.
pub fn ceilUiRect(r: Rect): Rect {
    return Rect{ .min = ceilUiPos2(r.min), .max = ceilUiPos2(r.max) };
}

/// Round a `Pos2` to physical pixel boundaries given `pixels_per_point`.
pub fn roundPosToPixels(p: Pos2, pixels_per_point: f32): Pos2 {
    return Pos2{
        .x = @round(p.x * pixels_per_point) / pixels_per_point,
        .y = @round(p.y * pixels_per_point) / pixels_per_point,
    };
}

/// Round a `Pos2` to physical pixel centers (`(floor(x * ppp) + 0.5) / ppp`) for crisp 1px strokes.
pub fn roundPosToPixelCenter(p: Pos2, pixels_per_point: f32): Pos2 {
    return Pos2{
        .x = (@floor(p.x * pixels_per_point) + 0.5) / pixels_per_point,
        .y = (@floor(p.y * pixels_per_point) + 0.5) / pixels_per_point,
    };
}

/// Round a `Vec2` to physical pixel boundaries given `pixels_per_point`.
pub fn roundVecToPixels(v: Vec2, pixels_per_point: f32): Vec2 {
    return Vec2{
        .x = @round(v.x * pixels_per_point) / pixels_per_point,
        .y = @round(v.y * pixels_per_point) / pixels_per_point,
    };
}

/// Round a `Rect` to physical pixel boundaries given `pixels_per_point`.
pub fn roundRectToPixels(r: Rect, pixels_per_point: f32): Rect {
    return Rect{
        .min = roundPosToPixels(r.min, pixels_per_point),
        .max = roundPosToPixels(r.max, pixels_per_point),
    };
}

/// Round a `Rect` to physical pixel centers for crisp hairline borders.
pub fn roundRectToPixelCenter(r: Rect, pixels_per_point: f32): Rect {
    return Rect{
        .min = roundPosToPixelCenter(r.min, pixels_per_point),
        .max = roundPosToPixelCenter(r.max, pixels_per_point),
    };
}
