// Color.js ColorSpace Registry and Coordinate Metadata
// Pure CP port of src/ColorSpace.js, src/RGBColorSpace.js, and src/spaces/index-fn.js

import { eqIgnoreCase } from "cap:ascii";
import { WhitePoint } from "./cat.cp";

/// All 51 built-in color spaces supported by Color.js 0.7.1.
pub enum SpaceId {
    XyzD65,
    XyzD50,
    XyzAbsD65,
    SrgbLinear,
    Srgb,
    Hsl,
    Hsv,
    Hwb,
    P3Linear,
    P3,
    HslP3,
    A98RgbLinear,
    A98Rgb,
    ProPhotoLinear,
    ProPhoto,
    Rec2020Linear,
    Rec2020,
    Rec2020Oetf,
    HslRec2020,
    Rec2100Linear,
    Rec2100Pq,
    Rec2100Hlg,
    Acescg,
    Acescc,
    Lab,
    LabD65,
    Lch,
    LchSrgb,
    LchP3,
    LchRec2020,
    Oklab,
    Oklch,
    OklchSrgb,
    OklchP3,
    OklchRec2020,
    Oklrab,
    Oklrch,
    Okhsl,
    Okhsv,
    Luv,
    Lchuv,
    Hsluv,
    Hpluv,
    Jzazbz,
    Jzczhz,
    Ictcp,
    Cam16Jmh,
    Hct,
    Helmlab,
    HelmGen,
    HelmGenLch,
    OkhslPrism,
    OkhsvPrism,
    HpluvPrism,
}

/// Metadata for a single coordinate channel of a color space.
pub struct CoordMeta {
    id: []const u8;
    name: []const u8;
    is_angle: bool;
    has_range: bool;
    range_min: f64;
    range_max: f64;
    ref_min: f64;
    ref_max: f64;

    /// Effective minimum bound (range if bounded, else refRange).
    fn effMin(): f64 {
        return if (_.has_range) _.range_min else _.ref_min;
    }

    /// Effective maximum bound (range if bounded, else refRange).
    fn effMax(): f64 {
        return if (_.has_range) _.range_max else _.ref_max;
    }
}

/// Complete descriptor for a registered ColorSpace.
pub struct SpaceInfo {
    id: SpaceId;
    str_id: []const u8;
    css_id: []const u8;
    name: []const u8;
    white: WhitePoint;
    base: SpaceId?;
    is_rgb: bool;
    is_polar: bool;
    is_unbounded: bool;
    /// Index of the hue channel (0..2), or -1 if none.
    hue_index: i8;
    /// Gamut space used for inGamut() checks (null means self).
    gamut_space: SpaceId?;
    /// Linear RGB equivalent for raytrace gamut mapping, if applicable.
    linear_gamut: SpaceId?;
    /// RGB gamut space for cylindrical/gamut-relative spaces, if applicable.
    rgb_gamut: SpaceId?;
    coords: [3]CoordMeta;
}

/// Resolved coordinate reference (e.g. `"lch.c"` -> `(SpaceId.Lch, 1)`).
pub struct CoordRef {
    space: SpaceId;
    index: usize;
}

fn boundedCoord(id: []const u8, name: []const u8, lo: f64, hi: f64): CoordMeta {
    return CoordMeta{
        id: id,
        name: name,
        is_angle: false,
        has_range: true,
        range_min: lo,
        range_max: hi,
        ref_min: lo,
        ref_max: hi,
    };
}

fn refCoord(id: []const u8, name: []const u8, lo: f64, hi: f64): CoordMeta {
    return CoordMeta{
        id: id,
        name: name,
        is_angle: false,
        has_range: false,
        range_min: 0.0,
        range_max: 0.0,
        ref_min: lo,
        ref_max: hi,
    };
}

fn angleCoord(id: []const u8, name: []const u8): CoordMeta {
    return CoordMeta{
        id: id,
        name: name,
        is_angle: true,
        has_range: false,
        range_min: 0.0,
        range_max: 360.0,
        ref_min: 0.0,
        ref_max: 360.0,
    };
}

fn coordTriple(a: CoordMeta, b: CoordMeta, c: CoordMeta): [3]CoordMeta {
    const out: [3]CoordMeta = [a, b, c];
    return out;
}

fn rgbCoords01(): [3]CoordMeta {
    return coordTriple(boundedCoord("r", "Red", 0.0, 1.0), boundedCoord("g", "Green", 0.0, 1.0), boundedCoord("b", "Blue", 0.0, 1.0));
}

fn hslCoords(): [3]CoordMeta {
    return coordTriple(angleCoord("h", "Hue"), boundedCoord("s", "Saturation", 0.0, 100.0), boundedCoord("l", "Lightness", 0.0, 100.0));
}

/// Return full `SpaceInfo` metadata for any `SpaceId`.
pub fn getSpaceInfo(id: SpaceId): SpaceInfo {
    switch (id) {
        .XyzD65 => return SpaceInfo{
            id: .XyzD65,
            str_id: "xyz-d65",
            css_id: "xyz-d65",
            name: "XYZ D65",
            white: .D65,
            base: null,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("x", "X", 0.0, 1.0), refCoord("y", "Y", 0.0, 1.0), refCoord("z", "Z", 0.0, 1.0)),
        },
        .XyzD50 => return SpaceInfo{
            id: .XyzD50,
            str_id: "xyz-d50",
            css_id: "xyz-d50",
            name: "XYZ D50",
            white: .D50,
            base: .XyzD65,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("x", "X", 0.0, 1.0), refCoord("y", "Y", 0.0, 1.0), refCoord("z", "Z", 0.0, 1.0)),
        },
        .XyzAbsD65 => return SpaceInfo{
            id: .XyzAbsD65,
            str_id: "xyz-abs-d65",
            css_id: "--xyz-abs-d65",
            name: "Absolute XYZ D65",
            white: .D65,
            base: .XyzD65,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("x", "Xa", 0.0, 9504.7), refCoord("y", "Ya", 0.0, 10000.0), refCoord("z", "Za", 0.0, 10888.3)),
        },
        .SrgbLinear => return SpaceInfo{
            id: .SrgbLinear,
            str_id: "srgb-linear",
            css_id: "srgb-linear",
            name: "Linear sRGB",
            white: .D65,
            base: .XyzD65,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .SrgbLinear,
            coords: rgbCoords01(),
        },
        .Srgb => return SpaceInfo{
            id: .Srgb,
            str_id: "srgb",
            css_id: "srgb",
            name: "sRGB",
            white: .D65,
            base: .SrgbLinear,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: .SrgbLinear,
            rgb_gamut: .Srgb,
            coords: rgbCoords01(),
        },
        .Hsl => return SpaceInfo{
            id: .Hsl,
            str_id: "hsl",
            css_id: "hsl",
            name: "HSL",
            white: .D65,
            base: .Srgb,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 0,
            gamut_space: .Srgb,
            linear_gamut: .SrgbLinear,
            rgb_gamut: .Srgb,
            coords: hslCoords(),
        },
        .Hsv => return SpaceInfo{
            id: .Hsv,
            str_id: "hsv",
            css_id: "--hsv",
            name: "HSV",
            white: .D65,
            base: .Srgb,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 0,
            gamut_space: .Srgb,
            linear_gamut: .SrgbLinear,
            rgb_gamut: .Srgb,
            coords: coordTriple(angleCoord("h", "Hue"), boundedCoord("s", "Saturation", 0.0, 100.0), boundedCoord("v", "Value", 0.0, 100.0)),
        },
        .Hwb => return SpaceInfo{
            id: .Hwb,
            str_id: "hwb",
            css_id: "hwb",
            name: "HWB",
            white: .D65,
            base: .Hsv,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 0,
            gamut_space: .Srgb,
            linear_gamut: .SrgbLinear,
            rgb_gamut: .Srgb,
            coords: coordTriple(angleCoord("h", "Hue"), boundedCoord("w", "Whiteness", 0.0, 100.0), boundedCoord("b", "Blackness", 0.0, 100.0)),
        },
        .P3Linear => return SpaceInfo{
            id: .P3Linear,
            str_id: "p3-linear",
            css_id: "display-p3-linear",
            name: "Linear P3",
            white: .D65,
            base: .XyzD65,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .P3Linear,
            coords: rgbCoords01(),
        },
        .P3 => return SpaceInfo{
            id: .P3,
            str_id: "p3",
            css_id: "display-p3",
            name: "P3",
            white: .D65,
            base: .P3Linear,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: .P3Linear,
            rgb_gamut: .P3,
            coords: rgbCoords01(),
        },
        .HslP3 => return SpaceInfo{
            id: .HslP3,
            str_id: "hsl-p3",
            css_id: "--hsl-p3",
            name: "HSL P3",
            white: .D65,
            base: .P3,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 0,
            gamut_space: .P3,
            linear_gamut: .P3Linear,
            rgb_gamut: .P3,
            coords: hslCoords(),
        },
        .A98RgbLinear => return SpaceInfo{
            id: .A98RgbLinear,
            str_id: "a98rgb-linear",
            css_id: "--a98-rgb-linear",
            name: "Linear Adobe 98 RGB",
            white: .D65,
            base: .XyzD65,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .A98RgbLinear,
            coords: rgbCoords01(),
        },
        .A98Rgb => return SpaceInfo{
            id: .A98Rgb,
            str_id: "a98rgb",
            css_id: "a98-rgb",
            name: "Adobe 98 RGB",
            white: .D65,
            base: .A98RgbLinear,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: .A98RgbLinear,
            rgb_gamut: .A98Rgb,
            coords: rgbCoords01(),
        },
        .ProPhotoLinear => return SpaceInfo{
            id: .ProPhotoLinear,
            str_id: "prophoto-linear",
            css_id: "--prophoto-rgb-linear",
            name: "Linear ProPhoto",
            white: .D50,
            base: .XyzD50,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .ProPhotoLinear,
            coords: rgbCoords01(),
        },
        .ProPhoto => return SpaceInfo{
            id: .ProPhoto,
            str_id: "prophoto",
            css_id: "prophoto-rgb",
            name: "ProPhoto",
            white: .D50,
            base: .ProPhotoLinear,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: .ProPhotoLinear,
            rgb_gamut: .ProPhoto,
            coords: rgbCoords01(),
        },
        .Rec2020Linear => return SpaceInfo{
            id: .Rec2020Linear,
            str_id: "rec2020-linear",
            css_id: "--rec2020-linear",
            name: "Linear REC.2020",
            white: .D65,
            base: .XyzD65,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .Rec2020Linear,
            coords: rgbCoords01(),
        },
        .Rec2020 => return SpaceInfo{
            id: .Rec2020,
            str_id: "rec2020",
            css_id: "rec2020",
            name: "REC.2020",
            white: .D65,
            base: .Rec2020Linear,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: .Rec2020Linear,
            rgb_gamut: .Rec2020,
            coords: rgbCoords01(),
        },
        .Rec2020Oetf => return SpaceInfo{
            id: .Rec2020Oetf,
            str_id: "--rec2020-oetf",
            css_id: "--rec2020-oetf",
            name: "REC.2020 Scene Referred",
            white: .D65,
            base: .Rec2020Linear,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: .Rec2020Linear,
            rgb_gamut: .Rec2020Oetf,
            coords: rgbCoords01(),
        },
        .HslRec2020 => return SpaceInfo{
            id: .HslRec2020,
            str_id: "hsl-rec2020",
            css_id: "--hsl-rec2020",
            name: "HSL REC.2020",
            white: .D65,
            base: .Rec2020,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 0,
            gamut_space: .Rec2020,
            linear_gamut: .Rec2020Linear,
            rgb_gamut: .Rec2020,
            coords: hslCoords(),
        },
        .Rec2100Linear => return SpaceInfo{
            id: .Rec2100Linear,
            str_id: "rec2100-linear",
            css_id: "rec2100-linear",
            name: "Linear REC.2100",
            white: .D65,
            base: .XyzD65,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .Rec2100Linear,
            coords: rgbCoords01(),
        },
        .Rec2100Pq => return SpaceInfo{
            id: .Rec2100Pq,
            str_id: "rec2100pq",
            css_id: "rec2100-pq",
            name: "REC.2100-PQ",
            white: .D65,
            base: .Rec2100Linear,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: .Rec2100Linear,
            rgb_gamut: .Rec2100Pq,
            coords: rgbCoords01(),
        },
        .Rec2100Hlg => return SpaceInfo{
            id: .Rec2100Hlg,
            str_id: "rec2100hlg",
            css_id: "rec2100-hlg",
            name: "REC.2100-HLG",
            white: .D65,
            base: .Rec2100Linear,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: .Rec2100Linear,
            rgb_gamut: .Rec2100Hlg,
            coords: rgbCoords01(),
        },
        .Acescg => return SpaceInfo{
            id: .Acescg,
            str_id: "acescg",
            css_id: "--acescg",
            name: "ACEScg",
            white: .ACES,
            base: .XyzD65,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .Acescg,
            coords: coordTriple(
                boundedCoord("r", "Red", 0.0, 65504.0),
                boundedCoord("g", "Green", 0.0, 65504.0),
                boundedCoord("b", "Blue", 0.0, 65504.0),
            ),
        },
        .Acescc => return SpaceInfo{
            id: .Acescc,
            str_id: "acescc",
            css_id: "--acescc",
            name: "ACEScc",
            white: .ACES,
            base: .Acescg,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: .Acescg,
            rgb_gamut: .Acescc,
            coords: coordTriple(
                boundedCoord("r", "Red", -0.35828683, 1.4679963120447177),
                boundedCoord("g", "Green", -0.35828683, 1.4679963120447177),
                boundedCoord("b", "Blue", -0.35828683, 1.4679963120447177),
            ),
        },
        .Lab => return SpaceInfo{
            id: .Lab,
            str_id: "lab",
            css_id: "lab",
            name: "Lab",
            white: .D50,
            base: .XyzD50,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 100.0), refCoord("a", "a", -125.0, 125.0), refCoord("b", "b", -125.0, 125.0)),
        },
        .LabD65 => return SpaceInfo{
            id: .LabD65,
            str_id: "lab-d65",
            css_id: "lab-d65",
            name: "Lab D65",
            white: .D65,
            base: .XyzD65,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 100.0), refCoord("a", "a", -125.0, 125.0), refCoord("b", "b", -125.0, 125.0)),
        },
        .Lch => return SpaceInfo{
            id: .Lch,
            str_id: "lch",
            css_id: "lch",
            name: "LCH",
            white: .D50,
            base: .Lab,
            is_rgb: false,
            is_polar: true,
            is_unbounded: true,
            hue_index: 2,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 100.0), refCoord("c", "Chroma", 0.0, 150.0), angleCoord("h", "Hue")),
        },
        .LchSrgb => return SpaceInfo{
            id: .LchSrgb,
            str_id: "lch-srgb",
            css_id: "--lch-srgb",
            name: "LCH sRGB",
            white: .D50,
            base: .Lch,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 2,
            gamut_space: .Srgb,
            linear_gamut: .SrgbLinear,
            rgb_gamut: .Srgb,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 100.0), boundedCoord("c", "Chroma", 0.0, 1.0), angleCoord("h", "Hue")),
        },
        .LchP3 => return SpaceInfo{
            id: .LchP3,
            str_id: "lch-p3",
            css_id: "--lch-p3",
            name: "LCH P3",
            white: .D50,
            base: .Lch,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 2,
            gamut_space: .P3,
            linear_gamut: .P3Linear,
            rgb_gamut: .P3,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 100.0), boundedCoord("c", "Chroma", 0.0, 1.0), angleCoord("h", "Hue")),
        },
        .LchRec2020 => return SpaceInfo{
            id: .LchRec2020,
            str_id: "lch-rec2020",
            css_id: "--lch-rec2020",
            name: "LCH REC.2020",
            white: .D50,
            base: .Lch,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 2,
            gamut_space: .Rec2020,
            linear_gamut: .Rec2020Linear,
            rgb_gamut: .Rec2020,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 100.0), boundedCoord("c", "Chroma", 0.0, 1.0), angleCoord("h", "Hue")),
        },
        .Oklab => return SpaceInfo{
            id: .Oklab,
            str_id: "oklab",
            css_id: "oklab",
            name: "Oklab",
            white: .D65,
            base: .XyzD65,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.0), refCoord("a", "a", -0.4, 0.4), refCoord("b", "b", -0.4, 0.4)),
        },
        .Oklch => return SpaceInfo{
            id: .Oklch,
            str_id: "oklch",
            css_id: "oklch",
            name: "OkLCh",
            white: .D65,
            base: .Oklab,
            is_rgb: false,
            is_polar: true,
            is_unbounded: true,
            hue_index: 2,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.0), refCoord("c", "Chroma", 0.0, 0.4), angleCoord("h", "Hue")),
        },
        .OklchSrgb => return SpaceInfo{
            id: .OklchSrgb,
            str_id: "oklch-srgb",
            css_id: "--oklch-srgb",
            name: "OkLCh sRGB",
            white: .D65,
            base: .Oklch,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 2,
            gamut_space: .Srgb,
            linear_gamut: .SrgbLinear,
            rgb_gamut: .Srgb,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.0), boundedCoord("c", "Chroma", 0.0, 1.0), angleCoord("h", "Hue")),
        },
        .OklchP3 => return SpaceInfo{
            id: .OklchP3,
            str_id: "oklch-p3",
            css_id: "--oklch-p3",
            name: "OkLCh P3",
            white: .D65,
            base: .Oklch,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 2,
            gamut_space: .P3,
            linear_gamut: .P3Linear,
            rgb_gamut: .P3,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.0), boundedCoord("c", "Chroma", 0.0, 1.0), angleCoord("h", "Hue")),
        },
        .OklchRec2020 => return SpaceInfo{
            id: .OklchRec2020,
            str_id: "oklch-rec2020",
            css_id: "--oklch-rec2020",
            name: "OkLCh REC.2020",
            white: .D65,
            base: .Oklch,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 2,
            gamut_space: .Rec2020,
            linear_gamut: .Rec2020Linear,
            rgb_gamut: .Rec2020,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.0), boundedCoord("c", "Chroma", 0.0, 1.0), angleCoord("h", "Hue")),
        },
        .Oklrab => return SpaceInfo{
            id: .Oklrab,
            str_id: "oklrab",
            css_id: "--oklrab",
            name: "Oklrab",
            white: .D65,
            base: .Oklab,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.0), refCoord("a", "a", -0.4, 0.4), refCoord("b", "b", -0.4, 0.4)),
        },
        .Oklrch => return SpaceInfo{
            id: .Oklrch,
            str_id: "oklrch",
            css_id: "--oklrch",
            name: "OkLrCh",
            white: .D65,
            base: .Oklrab,
            is_rgb: false,
            is_polar: true,
            is_unbounded: true,
            hue_index: 2,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.0), refCoord("c", "Chroma", 0.0, 0.4), angleCoord("h", "Hue")),
        },
        .Okhsl => return SpaceInfo{
            id: .Okhsl,
            str_id: "okhsl",
            css_id: "--okhsl",
            name: "Okhsl",
            white: .D65,
            base: .Oklab,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 0,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .OkhslPrism,
            coords: coordTriple(angleCoord("h", "Hue"), boundedCoord("s", "Saturation", 0.0, 1.0), boundedCoord("l", "Lightness", 0.0, 1.0)),
        },
        .Okhsv => return SpaceInfo{
            id: .Okhsv,
            str_id: "okhsv",
            css_id: "--okhsv",
            name: "Okhsv",
            white: .D65,
            base: .Oklab,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 0,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .OkhsvPrism,
            coords: coordTriple(angleCoord("h", "Hue"), boundedCoord("s", "Saturation", 0.0, 1.0), boundedCoord("v", "Value", 0.0, 1.0)),
        },
        .Luv => return SpaceInfo{
            id: .Luv,
            str_id: "luv",
            css_id: "--luv",
            name: "Luv",
            white: .D65,
            base: .XyzD65,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 100.0), refCoord("u", "u", -215.0, 215.0), refCoord("v", "v", -215.0, 215.0)),
        },
        .Lchuv => return SpaceInfo{
            id: .Lchuv,
            str_id: "lchuv",
            css_id: "--lchuv",
            name: "LChuv",
            white: .D65,
            base: .Luv,
            is_rgb: false,
            is_polar: true,
            is_unbounded: true,
            hue_index: 2,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 100.0), refCoord("c", "Chroma", 0.0, 220.0), angleCoord("h", "Hue")),
        },
        .Hsluv => return SpaceInfo{
            id: .Hsluv,
            str_id: "hsluv",
            css_id: "--hsluv",
            name: "HSLuv",
            white: .D65,
            base: .Lchuv,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 0,
            gamut_space: .Srgb,
            linear_gamut: .SrgbLinear,
            rgb_gamut: .Srgb,
            coords: hslCoords(),
        },
        .Hpluv => return SpaceInfo{
            id: .Hpluv,
            str_id: "hpluv",
            css_id: "--hpluv",
            name: "HPLuv",
            white: .D65,
            base: .Lchuv,
            is_rgb: false,
            is_polar: true,
            is_unbounded: false,
            hue_index: 0,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .HpluvPrism,
            coords: hslCoords(),
        },
        .Jzazbz => return SpaceInfo{
            id: .Jzazbz,
            str_id: "jzazbz",
            css_id: "jzazbz",
            name: "Jzazbz",
            white: .D65,
            base: .XyzAbsD65,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("jz", "Jz", 0.0, 1.0), refCoord("az", "az", -0.21, 0.21), refCoord("bz", "bz", -0.21, 0.21)),
        },
        .Jzczhz => return SpaceInfo{
            id: .Jzczhz,
            str_id: "jzczhz",
            css_id: "jzczhz",
            name: "JzCzHz",
            white: .D65,
            base: .Jzazbz,
            is_rgb: false,
            is_polar: true,
            is_unbounded: true,
            hue_index: 2,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("jz", "Jz", 0.0, 1.0), refCoord("cz", "Chroma", 0.0, 0.26), angleCoord("hz", "Hue")),
        },
        .Ictcp => return SpaceInfo{
            id: .Ictcp,
            str_id: "ictcp",
            css_id: "ictcp",
            name: "ICTCP",
            white: .D65,
            base: .XyzAbsD65,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("i", "I", 0.0, 1.0), refCoord("ct", "CT", -0.5, 0.5), refCoord("cp", "CP", -0.5, 0.5)),
        },
        .Cam16Jmh => return SpaceInfo{
            id: .Cam16Jmh,
            str_id: "cam16-jmh",
            css_id: "--cam16-jmh",
            name: "CAM16-JMh",
            white: .D65,
            base: .XyzD65,
            is_rgb: false,
            is_polar: true,
            is_unbounded: true,
            hue_index: 2,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("j", "J", 0.0, 100.0), refCoord("m", "Colorfulness", 0.0, 105.0), angleCoord("h", "Hue")),
        },
        .Hct => return SpaceInfo{
            id: .Hct,
            str_id: "hct",
            css_id: "--hct",
            name: "HCT",
            white: .D65,
            base: .XyzD65,
            is_rgb: false,
            is_polar: true,
            is_unbounded: true,
            hue_index: 0,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(angleCoord("h", "Hue"), refCoord("c", "Colorfulness", 0.0, 145.0), refCoord("t", "Tone", 0.0, 100.0)),
        },
        .Helmlab => return SpaceInfo{
            id: .Helmlab,
            str_id: "helmlab-metric",
            css_id: "--helmlab-metric",
            name: "Helmlab MetricSpace",
            white: .D65,
            base: .XyzD65,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.6), refCoord("a", "a", -1.5, 1.5), refCoord("b", "b", -1.5, 1.5)),
        },
        .HelmGen => return SpaceInfo{
            id: .HelmGen,
            str_id: "helmgen",
            css_id: "--helmgen",
            name: "HelmGen",
            white: .D65,
            base: .XyzD65,
            is_rgb: false,
            is_polar: false,
            is_unbounded: true,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.0), refCoord("a", "a", -0.6, 0.6), refCoord("b", "b", -0.6, 0.6)),
        },
        .HelmGenLch => return SpaceInfo{
            id: .HelmGenLch,
            str_id: "helmgenlch",
            css_id: "--helmgenlch",
            name: "HelmGenLCh",
            white: .D65,
            base: .HelmGen,
            is_rgb: false,
            is_polar: true,
            is_unbounded: true,
            hue_index: 2,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: null,
            coords: coordTriple(refCoord("l", "Lightness", 0.0, 1.0), refCoord("c", "Chroma", 0.0, 0.65), angleCoord("h", "Hue")),
        },
        .OkhslPrism => return SpaceInfo{
            id: .OkhslPrism,
            str_id: "okhsl-prism",
            css_id: "--okhsl-prism",
            name: "Okhsl Prism",
            white: .D65,
            base: .Okhsl,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .OkhslPrism,
            coords: rgbCoords01(),
        },
        .OkhsvPrism => return SpaceInfo{
            id: .OkhsvPrism,
            str_id: "okhsv-prism",
            css_id: "--okhsv-prism",
            name: "Okhsv Prism",
            white: .D65,
            base: .Okhsv,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .OkhsvPrism,
            coords: rgbCoords01(),
        },
        .HpluvPrism => return SpaceInfo{
            id: .HpluvPrism,
            str_id: "hpluv-prism",
            css_id: "--hpluv-prism",
            name: "HPLuv Prism",
            white: .D65,
            base: .Hpluv,
            is_rgb: true,
            is_polar: false,
            is_unbounded: false,
            hue_index: -1,
            gamut_space: null,
            linear_gamut: null,
            rgb_gamut: .HpluvPrism,
            coords: rgbCoords01(),
        },
    }
}

/// Resolve a color space identifier (canonical ID, CSS ID, dashed-ident, or common alias).
pub fn findSpaceById(raw: []const u8): SpaceId? {
    const id = if (raw.len >= 2 && raw[0] == '-' && raw[1] == '-') raw[2..] else raw;

    if (eqIgnoreCase(id, "srgb")) return .Srgb;
    if (eqIgnoreCase(id, "srgb-linear")) return .SrgbLinear;
    if (eqIgnoreCase(id, "hsl")) return .Hsl;
    if (eqIgnoreCase(id, "hsv")) return .Hsv;
    if (eqIgnoreCase(id, "hwb")) return .Hwb;
    if (eqIgnoreCase(id, "p3") || eqIgnoreCase(id, "display-p3")) return .P3;
    if (eqIgnoreCase(id, "p3-linear") || eqIgnoreCase(id, "display-p3-linear")) return .P3Linear;
    if (eqIgnoreCase(id, "hsl-p3")) return .HslP3;
    if (eqIgnoreCase(id, "a98rgb") || eqIgnoreCase(id, "a98-rgb")) return .A98Rgb;
    if (eqIgnoreCase(id, "a98rgb-linear") || eqIgnoreCase(id, "a98-rgb-linear")) return .A98RgbLinear;
    if (eqIgnoreCase(id, "prophoto") || eqIgnoreCase(id, "prophoto-rgb")) return .ProPhoto;
    if (eqIgnoreCase(id, "prophoto-linear") || eqIgnoreCase(id, "prophoto-rgb-linear")) return .ProPhotoLinear;
    if (eqIgnoreCase(id, "rec2020")) return .Rec2020;
    if (eqIgnoreCase(id, "rec2020-linear")) return .Rec2020Linear;
    if (eqIgnoreCase(id, "rec2020-oetf")) return .Rec2020Oetf;
    if (eqIgnoreCase(id, "hsl-rec2020")) return .HslRec2020;
    if (eqIgnoreCase(id, "rec2100-linear") || eqIgnoreCase(id, "rec2100linear")) return .Rec2100Linear;
    if (eqIgnoreCase(id, "rec2100pq") || eqIgnoreCase(id, "rec2100-pq")) return .Rec2100Pq;
    if (eqIgnoreCase(id, "rec2100hlg") || eqIgnoreCase(id, "rec2100-hlg")) return .Rec2100Hlg;
    if (eqIgnoreCase(id, "acescg")) return .Acescg;
    if (eqIgnoreCase(id, "acescc")) return .Acescc;
    if (eqIgnoreCase(id, "xyz") || eqIgnoreCase(id, "xyz-d65")) return .XyzD65;
    if (eqIgnoreCase(id, "xyz-d50")) return .XyzD50;
    if (eqIgnoreCase(id, "xyz-abs-d65")) return .XyzAbsD65;
    if (eqIgnoreCase(id, "lab")) return .Lab;
    if (eqIgnoreCase(id, "lab-d65")) return .LabD65;
    if (eqIgnoreCase(id, "lch")) return .Lch;
    if (eqIgnoreCase(id, "lch-srgb")) return .LchSrgb;
    if (eqIgnoreCase(id, "lch-p3")) return .LchP3;
    if (eqIgnoreCase(id, "lch-rec2020")) return .LchRec2020;
    if (eqIgnoreCase(id, "oklab")) return .Oklab;
    if (eqIgnoreCase(id, "oklch")) return .Oklch;
    if (eqIgnoreCase(id, "oklch-srgb")) return .OklchSrgb;
    if (eqIgnoreCase(id, "oklch-p3")) return .OklchP3;
    if (eqIgnoreCase(id, "oklch-rec2020")) return .OklchRec2020;
    if (eqIgnoreCase(id, "oklrab")) return .Oklrab;
    if (eqIgnoreCase(id, "oklrch")) return .Oklrch;
    if (eqIgnoreCase(id, "okhsl")) return .Okhsl;
    if (eqIgnoreCase(id, "okhsv")) return .Okhsv;
    if (eqIgnoreCase(id, "luv")) return .Luv;
    if (eqIgnoreCase(id, "lchuv")) return .Lchuv;
    if (eqIgnoreCase(id, "hsluv")) return .Hsluv;
    if (eqIgnoreCase(id, "hpluv")) return .Hpluv;
    if (eqIgnoreCase(id, "jzazbz")) return .Jzazbz;
    if (eqIgnoreCase(id, "jzczhz")) return .Jzczhz;
    if (eqIgnoreCase(id, "ictcp")) return .Ictcp;
    if (eqIgnoreCase(id, "cam16-jmh") || eqIgnoreCase(id, "cam16")) return .Cam16Jmh;
    if (eqIgnoreCase(id, "hct")) return .Hct;
    if (eqIgnoreCase(id, "helmlab") || eqIgnoreCase(id, "helmlab-metric")) return .Helmlab;
    if (eqIgnoreCase(id, "helmgen")) return .HelmGen;
    if (eqIgnoreCase(id, "helmgenlch")) return .HelmGenLch;
    if (eqIgnoreCase(id, "okhsl-prism")) return .OkhslPrism;
    if (eqIgnoreCase(id, "okhsv-prism")) return .OkhsvPrism;
    if (eqIgnoreCase(id, "hpluv-prism")) return .HpluvPrism;
    return null;
}

/// Find the coordinate index (0..2) by channel name or short id within a space.
pub fn findCoordIndex(space: SpaceId, coord_name: []const u8): usize? {
    const info = getSpaceInfo(space);
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        if (eqIgnoreCase(info.coords[i].id, coord_name) || eqIgnoreCase(info.coords[i].name, coord_name)) {
            return i;
        }
    }
    return null;
}

/// Resolve a coordinate reference string such as `"lch.c"`, `"oklch.l"`, `"srgb.r"`, or `"l"`.
pub fn resolveCoordRef(ref_str: []const u8, default_space: SpaceId): CoordRef? {
    let dot_pos: usize? = null;
    let i: usize = 0;
    while (i < ref_str.len) : (i += 1) {
        if (ref_str[i] == '.') {
            dot_pos = i;
            break;
        }
    }
    if (pos := dot_pos) {
        const sp_str = ref_str[0..pos];
        const ch_str = ref_str[pos + 1 ..];
        if (sp := findSpaceById(sp_str)) {
            if (idx := findCoordIndex(sp, ch_str)) {
                return CoordRef{ space: sp, index: idx };
            }
        }
        return null;
    }
    if (idx := findCoordIndex(default_space, ref_str)) {
        return CoordRef{ space: default_space, index: idx };
    }
    return null;
}
