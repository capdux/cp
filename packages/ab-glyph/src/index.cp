// Source: crates.io/ab_glyph@0.2.32 (https://github.com/alexheretic/ab-glyph, Apache-2.0) | Upstream LOC: 1931 -> CP LOC: 1794 (92.9%)
//
// API for loading, scaling, positioning, and rasterizing OpenType/TrueType font glyphs.
// Ported 1:1 from Rust `ab_glyph` 0.2.32 to pure CP, reusing `ab-glyph-rasterizer`.

export {
    Point,
    point,
} from "ab-glyph-rasterizer";

export {
    InvalidFont,
    truncF32,
    fractF32,
    roundF32,
    PxScale,
    PxScaleFactor,
    Rect,
    GlyphId,
    Glyph,
    GlyphImageFormat,
    GlyphImage,
    GlyphSvg,
    CodepointIdPair,
    CodepointIdIter,
    VariationAxis,
    tagEql,
} from "./types.cp";

export {
    LineCurve,
    QuadCurve,
    CubicCurve,
    OutlineCurve,
    Outline,
    OutlineCurveBuilder,
    DrawPixelFn,
    OutlinedGlyph,
} from "./outlined.cp";

export {
    TableSlice,
    VariationCoord,
    SfntFaceResult,
    SfntFace,
} from "./sfnt.cp";

export {
    FontRefResult,
    FontVecResult,
    FontArcResult,
    FontRef,
    FontVec,
    FontArc,
} from "./font.cp";

export {
    PxScaleFont,
} from "./scale.cp";
