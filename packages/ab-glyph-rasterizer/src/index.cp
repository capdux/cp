// Source: crates.io/ab_glyph_rasterizer@0.1.10 (https://github.com/alexheretic/ab-glyph, Apache-2.0) | Upstream LOC: 545 -> CP LOC: 518 (95.0%)
//
// Coverage rasterization for lines, quadratic & cubic beziers.
// Useful for drawing .otf font glyphs.
//
// Ported 1:1 from Rust `ab_glyph_rasterizer` 0.1.10 to pure CP.

export {
    FloatExt,
    floorF32,
    ceilF32,
    sqrtF32,
    absF32,
    F32_EPSILON,
} from "./nostd_float.cp";

export {
    Point,
    point,
    lerp,
} from "./geometry.cp";

export {
    Dimensions,
    DrawLineFn,
    OBJSPACE_FLATNESS,
    OBJSPACE_FLATNESS_SQUARED,
    MAX_RECURSION_DEPTH,
    Rasterizer,
    optimalDrawLineFn,
} from "./raster.cp";
