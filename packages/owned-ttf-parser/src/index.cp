// Source: crates.io/owned_ttf_parser@0.25.1 (https://github.com/alexheretic/owned-ttf-parser, Apache-2.0) | Upstream LOC: 377 -> CP LOC: 415 (110.1%)
//
// Extends `ttf_parser` (backed by `font-types`) with an owned version of `Face` (`OwnedFace`)
// and `PreParsedSubtables` for fast cmap & kern lookups.

export { Tag, GlyphId } from "font-types";

export {
    FaceParsingError,
    TableSlice,
    VariationCoord,
    FaceResult,
    Face,
    AsFaceRef,
    FaceMut,
    tagFromBytes,
} from "./convert.cp";

export {
    OwnedFaceResult,
    OwnedFace,
} from "./owned.cp";

export {
    GlyphVariationKind,
    GlyphVariationResult,
    CmapSubtable,
    KernSubtable,
    FaceSubtables,
    PreParsedSubtables,
} from "./preparse.cp";
