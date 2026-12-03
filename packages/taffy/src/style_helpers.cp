// Source: 1:1 port from vendor/taffy/src/style_helpers.rs
// Style construction traits (TaffyZero, TaffyAuto, TaffyMinContent, TaffyMaxContent,
// TaffyFitContent, TaffyGridLine, TaffyGridSpan, FromLength, FromPercent, FromFr)
// and ergonomic DSL helper functions for @cap/taffy.
//
// Helper functions which it make it easier to create instances of types in the `style` and `geometry` modules.

import { Point, Size, Rect, Line } from "./geometry.cp";
import {
    Dimension,
    LengthPercentage,
    LengthPercentageAuto,
    TrackSizingFunction,
    GridPlacement,
} from "./style.cp";
import { CompactLength } from "./compact_length.cp";

// ============================================================================
// 1. Style Construction Traits (10 Traits from vendor/taffy/src/style_helpers.rs)
// ============================================================================

/// Trait to abstract over zero values (`0px` / `0.0`).
pub trait TaffyZero {
    fn taffyZero(): Self;
}

/// Trait to abstract over `auto` values.
pub trait TaffyAuto {
    fn taffyAuto(): Self;
}

/// Trait to abstract over `min-content` values.
pub trait TaffyMinContent {
    fn taffyMinContent(): Self;
}

/// Trait to abstract over `max-content` values.
pub trait TaffyMaxContent {
    fn taffyMaxContent(): Self;
}

/// Trait to create `fit-content(...)` values from a `LengthPercentage` argument.
pub trait TaffyFitContent {
    fn taffyFitContent(argument: LengthPercentage): Self;
}

/// Trait to abstract over CSS Grid line index placement values.
pub trait TaffyGridLine {
    // Converts an i16 into Self
    fn fromLineIndex(index: i16): Self;
}

/// Trait to abstract over CSS Grid span placement values.
pub trait TaffyGridSpan {
    // Converts an u16 into Self
    fn fromSpan(count: u16): Self;
}

/// Trait to create absolute length values from plain `f32` numbers.
pub trait FromLength {
    // Converts into an `Into<f64>` into Self
    fn fromLength(val: f32): Self;
}

/// Trait to create percentage values (in [0.0, 1.0]) from plain `f32` numbers.
pub trait FromPercent {
    // Converts into an `Into<f64>` into Self
    fn fromPercent(val: f32): Self;
}

/// Trait to create CSS Grid fractional (`fr`) values from plain `f32` numbers.
pub trait FromFr {
    // Converts into an `Into<f64>` into Self
    fn fromFr(val: f32): Self;
}

// ============================================================================
// 2. Trait Implementations for Dimension / LengthPercentage / LengthPercentageAuto /
//    TrackSizingFunction / GridPlacement / CompactLength
// ============================================================================

impl TaffyZero for Dimension {
    fn taffyZero(): Dimension {
        return Dimension.zero();
    }
}

impl TaffyAuto for Dimension {
    fn taffyAuto(): Dimension {
        return Dimension.auto();
    }
}

impl FromLength for Dimension {
    fn fromLength(val: f32): Dimension {
        return Dimension.length(val);
    }
}

impl FromPercent for Dimension {
    fn fromPercent(val: f32): Dimension {
        return Dimension.percent(val);
    }
}

impl TaffyZero for LengthPercentage {
    fn taffyZero(): LengthPercentage {
        return LengthPercentage.zero();
    }
}

impl FromLength for LengthPercentage {
    fn fromLength(val: f32): LengthPercentage {
        return LengthPercentage.length(val);
    }
}

impl FromPercent for LengthPercentage {
    fn fromPercent(val: f32): LengthPercentage {
        return LengthPercentage.percent(val);
    }
}

impl TaffyZero for LengthPercentageAuto {
    fn taffyZero(): LengthPercentageAuto {
        return LengthPercentageAuto.zero();
    }
}

impl TaffyAuto for LengthPercentageAuto {
    fn taffyAuto(): LengthPercentageAuto {
        return LengthPercentageAuto.auto();
    }
}

impl FromLength for LengthPercentageAuto {
    fn fromLength(val: f32): LengthPercentageAuto {
        return LengthPercentageAuto.length(val);
    }
}

impl FromPercent for LengthPercentageAuto {
    fn fromPercent(val: f32): LengthPercentageAuto {
        return LengthPercentageAuto.percent(val);
    }
}

impl TaffyZero for TrackSizingFunction {
    fn taffyZero(): TrackSizingFunction {
        return TrackSizingFunction.length(0.0);
    }
}

impl TaffyAuto for TrackSizingFunction {
    fn taffyAuto(): TrackSizingFunction {
        return TrackSizingFunction.auto();
    }
}

impl TaffyMinContent for TrackSizingFunction {
    fn taffyMinContent(): TrackSizingFunction {
        return TrackSizingFunction.minContent();
    }
}

impl TaffyMaxContent for TrackSizingFunction {
    fn taffyMaxContent(): TrackSizingFunction {
        return TrackSizingFunction.maxContent();
    }
}

impl TaffyFitContent for TrackSizingFunction {
    fn taffyFitContent(argument: LengthPercentage): TrackSizingFunction {
        if (argument.kind == .Percent) {
            return TrackSizingFunction.minmax(
                TrackSizingFunction.minContent(),
                TrackSizingFunction.percent(argument.value),
            );
        }
        return TrackSizingFunction.minmax(
            TrackSizingFunction.minContent(),
            TrackSizingFunction.length(argument.value),
        );
    }
}

impl FromLength for TrackSizingFunction {
    fn fromLength(val: f32): TrackSizingFunction {
        return TrackSizingFunction.length(val);
    }
}

impl FromPercent for TrackSizingFunction {
    fn fromPercent(val: f32): TrackSizingFunction {
        return TrackSizingFunction.percent(val);
    }
}

impl FromFr for TrackSizingFunction {
    fn fromFr(val: f32): TrackSizingFunction {
        return TrackSizingFunction.fr(val);
    }
}

impl TaffyAuto for GridPlacement {
    fn taffyAuto(): GridPlacement {
        return GridPlacement.auto();
    }
}

impl TaffyGridLine for GridPlacement {
    fn fromLineIndex(index: i16): GridPlacement {
        return GridPlacement.line(index);
    }
}

impl TaffyGridSpan for GridPlacement {
    fn fromSpan(count: u16): GridPlacement {
        return GridPlacement.span(count);
    }
}

impl TaffyZero for CompactLength {
    fn taffyZero(): CompactLength {
        return CompactLength.zero();
    }
}

impl TaffyAuto for CompactLength {
    fn taffyAuto(): CompactLength {
        return CompactLength.auto();
    }
}

impl TaffyMinContent for CompactLength {
    fn taffyMinContent(): CompactLength {
        return CompactLength.minContent();
    }
}

impl TaffyMaxContent for CompactLength {
    fn taffyMaxContent(): CompactLength {
        return CompactLength.maxContent();
    }
}

impl TaffyFitContent for CompactLength {
    fn taffyFitContent(argument: LengthPercentage): CompactLength {
        return CompactLength.fitContent(argument);
    }
}

impl FromLength for CompactLength {
    fn fromLength(val: f32): CompactLength {
        return CompactLength.length(val);
    }
}

impl FromPercent for CompactLength {
    fn fromPercent(val: f32): CompactLength {
        return CompactLength.percent(val);
    }
}

impl FromFr for CompactLength {
    fn fromFr(val: f32): CompactLength {
        return CompactLength.fr(val);
    }
}

// ============================================================================
// 3. Generic Trait-Driven DSL Constructors (comptime T: type)
// ============================================================================

/// Returns the zero value for type `T` implementing `TaffyZero`.
pub fn zero(comptime T: type): T {
    return T.zero();
}

/// Returns the `auto` value for type `T` implementing `TaffyAuto`.
pub fn auto(comptime T: type): T {
    return T.auto();
}

/// Returns the `min-content` value for type `T` implementing `TaffyMinContent`.
pub fn minContent(comptime T: type): T {
    return T.minContent();
}

/// Returns the `max-content` value for type `T` implementing `TaffyMaxContent`.
pub fn maxContent(comptime T: type): T {
    return T.maxContent();
}

/// Returns a `fit-content(argument)` value for type `T` implementing `TaffyFitContent`.
pub fn fitContent(comptime T: type, argument: LengthPercentage): T {
    return T.fitContent(argument);
}

/// Returns an absolute length value for type `T` implementing `FromLength`.
pub fn fromLength(comptime T: type, val: f32): T {
    return T.length(val);
}

/// Returns a percentage value (in [0.0, 1.0]) for type `T` implementing `FromPercent`.
pub fn fromPercent(comptime T: type, val: f32): T {
    return T.percent(val);
}

/// Returns a fractional (`fr`) value for type `T` implementing `FromFr`.
pub fn fromFr(comptime T: type, val: f32): T {
    return T.fr(val);
}

/// Returns a grid line placement for type `T` implementing `TaffyGridLine`.
// Specifies a grid line to place a grid item between in CSS Grid Line coordinates:
//  - Positive indices count upwards from the start (top or left) of the explicit grid
//  - Negative indices count downwards from the end (bottom or right) of the explicit grid
//  - ZERO IS INVALID index, and will be treated as a GridPlacement::Auto.
pub fn line(comptime T: type, index: i16): T {
    return T.line(index);
}

/// Returns a grid span placement for type `T` implementing `TaffyGridSpan`.
pub fn span(comptime T: type, count: u16): T {
    return T.span(count);
}

// ============================================================================
// 4. Concrete Style & Track DSL Free Functions
// ============================================================================

/// Create a `Dimension` with an absolute pixel length.
pub fn lengthPx(v: f32): Dimension {
    return Dimension.length(v);
}

/// Create a `Dimension` with a percentage in [0.0, 1.0].
pub fn percentVal(v: f32): Dimension {
    return Dimension.percent(v);
}

/// Create an `auto` `Dimension`.
pub fn autoDim(): Dimension {
    return Dimension.auto();
}

/// Create a zero-length `Dimension`.
pub fn zeroDim(): Dimension {
    return Dimension.zero();
}

/// Create a `LengthPercentage` with an absolute pixel length.
pub fn lpPx(v: f32): LengthPercentage {
    return LengthPercentage.length(v);
}

/// Create a `LengthPercentage` with a percentage in [0.0, 1.0].
pub fn lpPercentVal(v: f32): LengthPercentage {
    return LengthPercentage.percent(v);
}

/// Create a zero-length `LengthPercentage`.
pub fn lpZeroVal(): LengthPercentage {
    return LengthPercentage.zero();
}

/// Create a `LengthPercentageAuto` with an absolute pixel length.
pub fn lpaPx(v: f32): LengthPercentageAuto {
    return LengthPercentageAuto.length(v);
}

/// Create a `LengthPercentageAuto` with a percentage in [0.0, 1.0].
pub fn lpaPercentVal(v: f32): LengthPercentageAuto {
    return LengthPercentageAuto.percent(v);
}

/// Create an `auto` `LengthPercentageAuto`.
pub fn lpaAutoVal(): LengthPercentageAuto {
    return LengthPercentageAuto.auto();
}

/// Create a zero-length `LengthPercentageAuto`.
pub fn lpaZeroVal(): LengthPercentageAuto {
    return LengthPercentageAuto.zero();
}

/// Create a `TrackSizingFunction` representing `Nfr`.
pub fn frVal(v: f32): TrackSizingFunction {
    return TrackSizingFunction.fr(v);
}

/// Shorthand for `minmax(0px, Nfr)` (evenly sized flexible grid track).
pub fn flexTrack(flex_fraction: f32): TrackSizingFunction {
    return TrackSizingFunction.minmax(
        TrackSizingFunction.length(0.0),
        TrackSizingFunction.fr(flex_fraction),
    );
}

/// Create an `auto` grid track sizing function.
pub fn autoTrack(): TrackSizingFunction {
    return TrackSizingFunction.auto();
}

/// Create a fixed-length grid track sizing function.
pub fn lengthTrack(v: f32): TrackSizingFunction {
    return TrackSizingFunction.length(v);
}

/// Create a percentage grid track sizing function.
pub fn percentTrack(v: f32): TrackSizingFunction {
    return TrackSizingFunction.percent(v);
}

/// Create a `min-content` grid track sizing function.
pub fn minContentTrack(): TrackSizingFunction {
    return TrackSizingFunction.minContent();
}

/// Create a `max-content` grid track sizing function.
pub fn maxContentTrack(): TrackSizingFunction {
    return TrackSizingFunction.maxContent();
}

/// Create a `fit-content(<length>)` grid track sizing function (`minmax(min-content, limit)`).
pub fn fitContentPxTrack(limit: f32): TrackSizingFunction {
    return TrackSizingFunction.minmax(
        TrackSizingFunction.minContent(),
        TrackSizingFunction.length(limit),
    );
}

/// Create a `fit-content(<percentage>)` grid track sizing function (`minmax(min-content, limit)`).
pub fn fitContentPercentTrack(limit: f32): TrackSizingFunction {
    return TrackSizingFunction.minmax(
        TrackSizingFunction.minContent(),
        TrackSizingFunction.percent(limit),
    );
}

/// Create a `minmax(min_fn, max_fn)` grid track sizing function.
pub fn minmaxTrack(min_fn: TrackSizingFunction, max_fn: TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.minmax(min_fn, max_fn);
}

/// Create a single-track `repeat(count, track)` definition.
pub fn repeatTrack(count: u16, track: TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatCount(count, track);
}

/// Create a multi-track `repeat(count, tracks)` definition.
pub fn repeatTracks(count: u16, tracks: []const TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatTracks(count, tracks);
}

/// Create a single-track `repeat(auto-fill, track)` definition.
pub fn repeatAutoFill(track: TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatAutoFill(track);
}

/// Create a single-track `repeat(auto-fit, track)` definition.
pub fn repeatAutoFit(track: TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatAutoFit(track);
}

/// Create a multi-track `repeat(auto-fill, tracks)` definition.
pub fn repeatAutoFillTracks(tracks: []const TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatAutoFillTracks(tracks);
}

/// Create a multi-track `repeat(auto-fit, tracks)` definition.
pub fn repeatAutoFitTracks(tracks: []const TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatAutoFitTracks(tracks);
}

/// Create a grid template track representing `count` evenly sized `minmax(0, 1fr)` tracks.
pub fn evenlySizedTracks(count: u16): TrackSizingFunction {
    return TrackSizingFunction.repeatCount(count, flexTrack(1.0));
}

/// Create a `GridPlacement` targeting a 1-based CSS Grid line index.
// Specifies a grid line to place a grid item between in CSS Grid Line coordinates:
//  - Positive indices count upwards from the start (top or left) of the explicit grid
//  - Negative indices count downwards from the end (bottom or right) of the explicit grid
//  - ZERO IS INVALID index, and will be treated as a GridPlacement::Auto.
pub fn gridLine(index: i16): GridPlacement {
    return GridPlacement.line(index);
}

/// Create a `GridPlacement` spanning `count` grid tracks.
pub fn gridSpan(count: u16): GridPlacement {
    return GridPlacement.span(count);
}

/// Create an `auto` `GridPlacement`.
pub fn gridAutoPlacement(): GridPlacement {
    return GridPlacement.auto();
}

/// Create a named-line `GridPlacement`.
pub fn gridNamedLinePlacement(line_name: string, nth: i16): GridPlacement {
    return GridPlacement.namedLine(line_name, nth);
}

/// Create a named-span `GridPlacement`.
pub fn gridNamedSpanPlacement(line_name: string, count: u16): GridPlacement {
    return GridPlacement.namedSpan(line_name, count);
}

// ============================================================================
// 5. Geometry Combinators (Point / Line / Size / Rect)
// ============================================================================

/// Create a `Point<T>` from explicit `x` and `y`.
pub fn pointVal(comptime T: type, x: T, y: T): Point<T> {
    return Point<T>{ x: x, y: y };
}

/// Create a `Point<T>` with identical `x` and `y`.
pub fn pointAll(comptime T: type, v: T): Point<T> {
    return Point<T>{ x: v, y: v };
}

/// Create a `Point<T>` filled with `T.zero()`.
pub fn pointZeroOf(comptime T: type): Point<T> {
    const z = T.zero();
    return Point<T>{ x: z, y: z };
}

/// Create a `Point<T>` filled with `T.auto()`.
pub fn pointAutoOf(comptime T: type): Point<T> {
    const a = T.auto();
    return Point<T>{ x: a, y: a };
}

/// Create a `Point<T>` filled with `T.length(v)`.
pub fn pointLengthOf(comptime T: type, v: f32): Point<T> {
    const l = T.length(v);
    return Point<T>{ x: l, y: l };
}

/// Create a `Point<T>` filled with `T.percent(v)`.
pub fn pointPercentOf(comptime T: type, v: f32): Point<T> {
    const p = T.percent(v);
    return Point<T>{ x: p, y: p };
}

/// Create a `Line<T>` from explicit `start` and `end`.
pub fn lineVal(comptime T: type, start: T, end: T): Line<T> {
    return Line<T>{ start: start, end: end };
}

/// Create a `Line<T>` with identical `start` and `end`.
pub fn lineAll(comptime T: type, v: T): Line<T> {
    return Line<T>{ start: v, end: v };
}

/// Create a `Line<T>` filled with `T.zero()`.
pub fn lineZeroOf(comptime T: type): Line<T> {
    const z = T.zero();
    return Line<T>{ start: z, end: z };
}

/// Create a `Line<T>` filled with `T.auto()`.
pub fn lineAutoOf(comptime T: type): Line<T> {
    const a = T.auto();
    return Line<T>{ start: a, end: a };
}

/// Create a `Line<T>` filled with `T.length(v)`.
pub fn lineLengthOf(comptime T: type, v: f32): Line<T> {
    const l = T.length(v);
    return Line<T>{ start: l, end: l };
}

/// Create a `Line<T>` filled with `T.percent(v)`.
pub fn linePercentOf(comptime T: type, v: f32): Line<T> {
    const p = T.percent(v);
    return Line<T>{ start: p, end: p };
}

/// Create a `Size<T>` from explicit `width` and `height`.
pub fn sizeVal(comptime T: type, width: T, height: T): Size<T> {
    return Size<T>{ width: width, height: height };
}

/// Create a `Size<T>` with identical `width` and `height`.
pub fn sizeAll(comptime T: type, v: T): Size<T> {
    return Size<T>{ width: v, height: v };
}

/// Create a `Size<T>` filled with `T.zero()`.
pub fn sizeZeroOf(comptime T: type): Size<T> {
    const z = T.zero();
    return Size<T>{ width: z, height: z };
}

/// Create a `Size<T>` filled with `T.auto()`.
pub fn sizeAutoOf(comptime T: type): Size<T> {
    const a = T.auto();
    return Size<T>{ width: a, height: a };
}

/// Create a `Size<T>` filled with `T.length(v)`.
pub fn sizeLengthOf(comptime T: type, v: f32): Size<T> {
    const l = T.length(v);
    return Size<T>{ width: l, height: l };
}

/// Create a `Size<T>` filled with `T.percent(v)`.
pub fn sizePercentOf(comptime T: type, v: f32): Size<T> {
    const p = T.percent(v);
    return Size<T>{ width: p, height: p };
}

/// Create a `Rect<T>` with all four edges set to `v`.
pub fn rectAll(comptime T: type, v: T): Rect<T> {
    return Rect<T>{ left: v, right: v, top: v, bottom: v };
}

/// Create a `Rect<T>` with horizontal (`left`/`right`) and vertical (`top`/`bottom`) values.
pub fn rectAxes(comptime T: type, horizontal: T, vertical: T): Rect<T> {
    return Rect<T>{ left: horizontal, right: horizontal, top: vertical, bottom: vertical };
}

/// Create a `Rect<T>` from explicit `left`, `right`, `top`, `bottom`.
pub fn rectSides(comptime T: type, left: T, right: T, top: T, bottom: T): Rect<T> {
    return Rect<T>{ left: left, right: right, top: top, bottom: bottom };
}

/// Create a `Rect<T>` filled with `T.zero()`.
pub fn rectZeroOf(comptime T: type): Rect<T> {
    const z = T.zero();
    return Rect<T>{ left: z, right: z, top: z, bottom: z };
}

/// Create a `Rect<T>` filled with `T.auto()`.
pub fn rectAutoOf(comptime T: type): Rect<T> {
    const a = T.auto();
    return Rect<T>{ left: a, right: a, top: a, bottom: a };
}

/// Create a `Rect<T>` filled with `T.length(v)`.
pub fn rectLengthOf(comptime T: type, v: f32): Rect<T> {
    const l = T.length(v);
    return Rect<T>{ left: l, right: l, top: l, bottom: l };
}

/// Create a `Rect<T>` filled with `T.percent(v)`.
pub fn rectPercentOf(comptime T: type, v: f32): Rect<T> {
    const p = T.percent(v);
    return Rect<T>{ left: p, right: p, top: p, bottom: p };
}
