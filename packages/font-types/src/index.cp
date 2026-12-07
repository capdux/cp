// Source: crates.io/font-types@0.12.7 (https://github.com/googlefonts/fontations, MIT OR Apache-2.0) | Upstream LOC: 2829 -> CP LOC: 2745 (97.0%)
//
// Common scalar data types used in OpenType/TrueType font files.
//
// Ported 1:1 from `crates.io/font-types@0.12.7` into pure CP:
// - `raw.cp`:      Big-endian scalar helpers (`BeU16`, `BeI16`, `BeU32`, `BeI32`, `BeI64`, `TableDataRef`)
// - `tag.cp`:      `Tag`, `InvalidTag`, `InvalidTagError`, `TTC_HEADER_TAG`, SFNT version constants
// - `fixed.cp`:    `F2Dot14`, `F4Dot12`, `F6Dot10`, `Fixed`, `F26Dot6`, `F48Dot16`, `formatFixedShortest`
// - `scalars.cp`:  `FWord`, `UfWord`, `Uint24`, `Int24`, `LongDateTime`, `Offset16/24/32`, `NullableOffset16/24/32`
// - `ids.cp`:      `GlyphId`, `GlyphId16`, `GlyphId24`, `NameId`, `PREDEFINED_NAME_IDS`, `Version16Dot16`, `MajorMinor`
// - `geometry.cp`: `BoundingBox*`, `Point*`, `Matrix*`

export {
    readBeU16,
    writeBeU16,
    readBeI16,
    writeBeI16,
    readBeU32,
    writeBeU32,
    readBeI32,
    writeBeI32,
    readBeU64,
    writeBeU64,
    readBeI64,
    writeBeI64,
    BeU16,
    BeI16,
    BeU32,
    BeI32,
    BeI64,
    TableDataRef,
} from "./raw.cp";

export {
    InvalidTagError,
    InvalidTagKind,
    InvalidTag,
    Tag,
    TTC_HEADER_TAG,
    TT_SFNT_VERSION,
    TRUE_SFNT_VERSION,
    CFF_SFNT_VERSION,
} from "./tag.cp";

export {
    formatFixedShortest,
    F2Dot14,
    F4Dot12,
    F6Dot10,
    Fixed,
    F26Dot6,
    F48Dot16,
} from "./fixed.cp";

export {
    TryFromUint24Error,
    FWord,
    UfWord,
    Uint24,
    Int24,
    LongDateTime,
    Offset16,
    Offset24,
    Offset32,
    NullableOffset16,
    NullableOffset24,
    NullableOffset32,
} from "./scalars.cp";

export {
    TryFromGlyphIdError,
    GlyphId16,
    GlyphId24,
    GlyphId,
    NameId,
    PREDEFINED_NAME_IDS,
    VersionPair,
    Version16Dot16,
    MajorMinor,
} from "./ids.cp";

export {
    BoundingBoxI32,
    BoundingBoxF32,
    BoundingBoxFixed,
    PointI32,
    PointF32,
    PointF64,
    PointF26Dot6,
    PointFixed,
    MatrixF32,
    MatrixF64,
    MatrixFixed,
} from "./geometry.cp";
