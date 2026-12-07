// Source: crates.io/tiny-skia-path@0.12.0 (https://github.com/linebender/tiny-skia/tree/master/path, BSD-3-Clause) | Upstream LOC: 6628 -> CP LOC: 5564 (83.9%)
//
// A tiny-skia Bezier path implementation (1:1 port of crates.io/tiny-skia-path@0.12.0).
//
// Provides:
// - Compact Bezier `Path`, `PathBuilder`, `PathVerb`, `PathSegment`, `PathSegmentsIter`
// - `Point`, `F32x2`/`f32x2`, `F32x4`/`f32x4`, `Transform`, `IntSize`, `Size`, `IntRect`, `Rect`, `NonZeroRect`
// - `path_geometry` Bezier evaluation, subdivision, extrema, inflections, cusps, and conic-to-quad conversion
// - `StrokeDash` and `dashPath` (arc-length contour measurement & dashing)
// - `Stroke`, `LineCap`, `LineJoin`, `PathStroker`, and `strokePath` (full Skia path stroker)

import { FiniteF32 as _FiniteF32, NonZeroPositiveF32 as _NonZeroPositiveF32, NormalizedF32 as _NormalizedF32 } from "strict-num";
import * as _fp from "./floating_point.cp";
import * as _sc from "./scalar.cp";
import * as _f2 from "./f32x2_t.cp";
import * as _f4 from "./f32x4_t.cp";
import * as _pt from "./point.cp";
import * as _tr from "./transform.cp";
import * as _rc from "./rect.cp";
import * as _pg from "./path_geometry.cp";
import * as _pa from "./path.cp";
import * as _da from "./dash.cp";
import * as _st from "./stroker.cp";

// Re-exports from strict-num
pub const FiniteF32 = _FiniteF32;
pub const NonZeroPositiveF32 = _NonZeroPositiveF32;
pub const NormalizedF32 = _NormalizedF32;

// Floating-point helpers & NormalizedF32Exclusive
pub const FLOAT_PI = _fp.FLOAT_PI;
pub const F32_EPSILON = _fp.F32_EPSILON;
pub const F32_MAX = _fp.F32_MAX;
pub const F32_MIN = _fp.F32_MIN;
pub const saturateFromF32 = _fp.saturateFromF32;
pub const saturateFromF64 = _fp.saturateFromF64;
pub const saturateFloor = _fp.saturateFloor;
pub const saturateCeil = _fp.saturateCeil;
pub const saturateRound = _fp.saturateRound;
pub const f32As2sCompliment = _fp.f32As2sCompliment;
pub const NormalizedF32Exclusive = _fp.NormalizedF32Exclusive;

// Scalar constants & helpers
pub const SCALAR_MAX = _sc.SCALAR_MAX;
pub const SCALAR_NEARLY_ZERO = _sc.SCALAR_NEARLY_ZERO;
pub const SCALAR_ROOT_2_OVER_2 = _sc.SCALAR_ROOT_2_OVER_2;
pub const half = _sc.half;
pub const ave = _sc.ave;
pub const sqr = _sc.sqr;
pub const invert = _sc.invert;
pub const bound = _sc.bound;
pub const isNearlyEqual = _sc.isNearlyEqual;
pub const isNearlyEqualWithinTolerance = _sc.isNearlyEqualWithinTolerance;
pub const isNearlyZero = _sc.isNearlyZero;
pub const isNearlyZeroWithinTolerance = _sc.isNearlyZeroWithinTolerance;
pub const almostDequalUlps = _sc.almostDequalUlps;

// SIMD-style tuples & Point
pub const F32x2 = _f2.F32x2;
pub const f32x2 = _f2.f32x2;
pub const F32x4 = _f4.F32x4;
pub const f32x4 = _f4.f32x4;
pub const Point = _pt.Point;

// Affine transform
pub const ScalePair = _tr.ScalePair;
pub const Transform = _tr.Transform;

// Sizes & rectangles
pub const IntDimensions = _rc.IntDimensions;
pub const IntSize = _rc.IntSize;
pub const Size = _rc.Size;
pub const IntRect = _rc.IntRect;
pub const Rect = _rc.Rect;
pub const NonZeroRect = _rc.NonZeroRect;

// Path & PathBuilder
pub const PathVerb = _pa.PathVerb;
pub const PathSegment = _pa.PathSegment;
pub const Path = _pa.Path;
pub const PathSegmentsIter = _pa.PathSegmentsIter;
pub const PathBuilder = _pa.PathBuilder;

// Path geometry module
pub const path_geometry = _pg;

// Stroke dashing
pub const StrokeDash = _da.StrokeDash;
pub const dashPath = _da.dashPath;

// Path stroker
pub const LineCap = _st.LineCap;
pub const LineJoin = _st.LineJoin;
pub const Stroke = _st.Stroke;
pub const PathStroker = _st.PathStroker;
pub const strokePath = _st.strokePath;
