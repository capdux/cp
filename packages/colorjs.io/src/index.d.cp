// Type definitions for CP

export fn noneCoord(): f64;
export fn isNone(v: f64): bool;
export fn skipNone(v: f64): f64;
export fn isFiniteF64(v: f64): bool;
export fn vec3(x: f64, y: f64, z: f64): Vec3;
export fn vec2(x: f64, y: f64): Vec2;
export fn multiplyV3M3x3(v: Vec3, m: Mat3): Vec3;
export fn multiplyMat3(a: Mat3, b: Mat3): Mat3;
export fn transposeMat3(m: Mat3): Mat3;
export fn detMat3(m: Mat3): f64;
export fn invertMat3(m: Mat3): Mat3?;
export fn dot3(a: Vec3, b: Vec3): f64;
export fn dot2(a: Vec2, b: Vec2): f64;
export fn scaleVec3(v: Vec3, s: f64): Vec3;
export fn mulVec3(a: Vec3, b: Vec3): Vec3;
export fn subVec3(a: Vec3, b: Vec3): Vec3;
export fn distVec3(a: Vec3, b: Vec3): f64;
export fn spow(base: f64, exp_val: f64): f64;
export fn copySign(x: f64, y: f64): f64;
export fn signF64(x: f64): f64;
export fn cbrtF64(x: f64): f64;
export fn zdiv(a: f64, b: f64): f64;
export fn clamp(min_v: f64, val: f64, max_v: f64): f64;
export fn min2(a: f64, b: f64): f64;
export fn max2(a: f64, b: f64): f64;
export fn min3(a: f64, b: f64, c: f64): f64;
export fn max3(a: f64, b: f64, c: f64): f64;
export fn interpolate(start: f64, end: f64, p: f64): f64;
export fn mapRange(from_min: f64, from_max: f64, to_min: f64, to_max: f64, val: f64): f64;
export fn bisectLeft(arr: &[]f64, val: f64): usize;
export fn toPrecision(n: f64, precision: u32): f64;
export fn fmodPos(x: f64, m: f64): f64;
export fn constrainAngle(angle: f64): f64;
export enum HueArc {
    Shorter,
    Longer,
    Increasing,
    Decreasing,
    Raw
}

export fn parseHueArc(name: &[]u8): HueArc?;
export fn adjustAngles(arc: HueArc, angles: Vec2): Vec2;
export fn approxEq(a: f64, b: f64, eps: f64): bool;
export fn approxEqVec3(a: Vec3, b: Vec3, eps: f64): bool;
export fn pow7(x: f64): f64;
export fn pow4(x: f64): f64;
export fn pow3(x: f64): f64;
export fn formatNumberBuf(val: f64, precision: u32, unit: &[]u8, buf: []u8): &[]u8;
export enum WhitePoint {
    D50,
    D65,
    A,
    C,
    D55,
    D75,
    E,
    F2,
    F7,
    F11,
    ACES
}

export enum CatMethod {
    Bradford,
    VonKries,
    CAT02,
    CAT16
}

export fn whitePointXYZ(wp: WhitePoint): Vec3;
export fn parseWhitePoint(name: &[]u8): WhitePoint?;
export fn getWhiteByName(name: &[]u8): Vec3?;
export fn parseCatMethod(name: &[]u8): CatMethod?;
export fn catToConeMatrix(method: CatMethod): Mat3;
export fn catFromConeMatrix(method: CatMethod): Mat3;
export fn computeAdaptMatrix(w1: Vec3, w2: Vec3, method: CatMethod): Mat3;
export fn adaptXYZ(w1: WhitePoint, w2: WhitePoint, xyz: Vec3, method: CatMethod): Vec3;
export fn adaptBradford(w1: WhitePoint, w2: WhitePoint, xyz: Vec3): Vec3;
export fn adaptXYZCustom(w1: Vec3, w2: Vec3, xyz: Vec3, method: CatMethod): Vec3;
export fn xyzToXy(xyz: Vec3): Vec2;
export fn xyzToUv(xyz: Vec3): Vec2;
export fn xyToXyz(x: f64, y: f64, lum_y: f64): Vec3;
export fn uvToXyz(u_prime: f64, v_prime: f64, lum_y: f64): Vec3;
export fn xyToCCT(x: f64, y: f64): f64;
export class NamedColorEntry {
    name: &[]u8,
    r: u8,
    g: u8,
    b: u8,
    fn toSrgb(): Vec3;
}

export class KeywordResult {
    coords: Vec3,
    alpha: f64,
}

export fn lookupKeyword(name: &[]u8): KeywordResult?;
export fn findExactKeyword(srgb: Vec3): (&[]u8)?;
export fn findNearestKeyword(srgb: Vec3): &[]u8;
export enum SpaceId {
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
    HpluvPrism
}

export class CoordMeta {
    id: &[]u8,
    name: &[]u8,
    is_angle: bool,
    has_range: bool,
    range_min: f64,
    range_max: f64,
    ref_min: f64,
    ref_max: f64,
    fn effMin(): f64;
    fn effMax(): f64;
}

export class SpaceInfo {
    id: SpaceId,
    str_id: &[]u8,
    css_id: &[]u8,
    name: &[]u8,
    white: WhitePoint,
    base: SpaceId?,
    is_rgb: bool,
    is_polar: bool,
    is_unbounded: bool,
    hue_index: i8,
    gamut_space: SpaceId?,
    linear_gamut: SpaceId?,
    rgb_gamut: SpaceId?,
    coords: [3]CoordMeta,
}

export class CoordRef {
    space: SpaceId,
    index: usize,
}

export fn getSpaceInfo(id: SpaceId): SpaceInfo;
export fn findSpaceById(raw: &[]u8): SpaceId?;
export fn findCoordIndex(space: SpaceId, coord_name: &[]u8): usize?;
export fn resolveCoordRef(ref_str: &[]u8, default_space: SpaceId): CoordRef?;
export fn xyzD65ToAbsD65(xyz: Vec3): Vec3;
export fn absD65ToXyzD65(abs_xyz: Vec3): Vec3;
export fn srgbLinearToXyzD65(rgb: Vec3): Vec3;
export fn xyzD65ToSrgbLinear(xyz: Vec3): Vec3;
export fn linearChannelToSrgb(val: f64): f64;
export fn srgbChannelToLinear(val: f64): f64;
export fn srgbLinearToSrgb(rgb: Vec3): Vec3;
export fn srgbToSrgbLinear(rgb: Vec3): Vec3;
export fn p3LinearToXyzD65(rgb: Vec3): Vec3;
export fn xyzD65ToP3Linear(xyz: Vec3): Vec3;
export fn p3LinearToP3(rgb: Vec3): Vec3;
export fn p3ToP3Linear(rgb: Vec3): Vec3;
export fn a98LinearToXyzD65(rgb: Vec3): Vec3;
export fn xyzD65ToA98Linear(xyz: Vec3): Vec3;
export fn a98ToLinear(rgb: Vec3): Vec3;
export fn a98FromLinear(rgb: Vec3): Vec3;
export fn proPhotoLinearToXyzD50(rgb: Vec3): Vec3;
export fn xyzD50ToProPhotoLinear(xyz: Vec3): Vec3;
export fn proPhotoToLinear(rgb: Vec3): Vec3;
export fn proPhotoFromLinear(rgb: Vec3): Vec3;
export fn rec2020LinearToXyzD65(rgb: Vec3): Vec3;
export fn xyzD65ToRec2020Linear(xyz: Vec3): Vec3;
export fn rec2020ToLinear(rgb: Vec3): Vec3;
export fn rec2020FromLinear(rgb: Vec3): Vec3;
export fn rec2020OetfToLinear(rgb: Vec3): Vec3;
export fn rec2020OetfFromLinear(rgb: Vec3): Vec3;
export fn rec2100PqToLinear(rgb: Vec3): Vec3;
export fn rec2100PqFromLinear(rgb: Vec3): Vec3;
export fn rec2100HlgToLinear(rgb: Vec3): Vec3;
export fn rec2100HlgFromLinear(rgb: Vec3): Vec3;
export fn acescgToXyzD65(rgb: Vec3): Vec3;
export fn xyzD65ToAcescg(xyz_d65: Vec3): Vec3;
export fn acesccToAcescg(rgb: Vec3): Vec3;
export fn acescgToAcescc(rgb: Vec3): Vec3;
export fn rgbToHsl(rgb: Vec3): Vec3;
export fn hslToRgb(hsl: Vec3): Vec3;
export fn rgbToHsv(rgb: Vec3): Vec3;
export fn hsvToRgb(hsv: Vec3): Vec3;
export fn hsvToHwb(hsv: Vec3): Vec3;
export fn hwbToHsv(hwb: Vec3): Vec3;
export fn rectToPolar(lab: Vec3, eps: f64): Vec3;
export fn polarToRect(lch: Vec3): Vec3;
export fn xyzD50ToLab(xyz: Vec3): Vec3;
export fn labToXyzD50(lab: Vec3): Vec3;
export fn xyzD65ToLabD65(xyz: Vec3): Vec3;
export fn labD65ToXyzD65(lab: Vec3): Vec3;
export fn labToLch(lab: Vec3): Vec3;
export fn lchToLab(lch: Vec3): Vec3;
export fn xyzD65ToLuv(xyz_in: Vec3): Vec3;
export fn luvToXyzD65(luv: Vec3): Vec3;
export fn luvToLchuv(luv: Vec3): Vec3;
export fn lchuvToLuv(lchuv: Vec3): Vec3;
export class BoundingLines {
    r0s: f64,
    r0i: f64,
    r1s: f64,
    r1i: f64,
    g0s: f64,
    g0i: f64,
    g1s: f64,
    g1i: f64,
    b0s: f64,
    b0i: f64,
    b1s: f64,
    b1i: f64,
}

export fn calculateBoundingLines(l: f64): BoundingLines;
export fn lchuvToHsluv(lch: Vec3): Vec3;
export fn hsluvToLchuv(hsl: Vec3): Vec3;
export fn lchuvToHpluv(lch: Vec3): Vec3;
export fn hpluvToLchuv(hsl: Vec3): Vec3;
export fn xyzD65ToOklab(xyz: Vec3): Vec3;
export fn oklabToXyzD65(lab: Vec3): Vec3;
export fn oklabToOklch(lab: Vec3): Vec3;
export fn oklchToOklab(lch: Vec3): Vec3;
export fn okToe(x: f64): f64;
export fn okToeInv(x: f64): f64;
export fn oklabToOklrab(lab: Vec3): Vec3;
export fn oklrabToOklab(lrab: Vec3): Vec3;
export fn oklrabToOklrch(lrab: Vec3): Vec3;
export fn oklrchToOklrab(lrch: Vec3): Vec3;
export fn oklabToLinearSrgbDirect(lab: Vec3): Vec3;
export fn okFindCusp(a: f64, b: f64): Vec2;
export fn okFindGamutIntersection(a: f64, b: f64, l1: f64, c1: f64, l0: f64, cusp: Vec2): f64;
export fn okhslToOklab(hsl: Vec3): Vec3;
export fn oklabToOkhsl(lab: Vec3): Vec3;
export fn okhsvToOklab(hsv: Vec3): Vec3;
export fn oklabToOkhsv(lab: Vec3): Vec3;
export fn absXyzD65ToJzazbz(xyz: Vec3): Vec3;
export fn jzazbzToAbsXyzD65(jzazbz: Vec3): Vec3;
export fn jzazbzToJzczhz(jz: Vec3): Vec3;
export fn jzczhzToJzazbz(jzczhz: Vec3): Vec3;
export fn absXyzD65ToIctcp(xyz: Vec3): Vec3;
export fn ictcpToAbsXyzD65(ictcp: Vec3): Vec3;
export enum Cam16Surround {
    Dark,
    Dim,
    Average
}

export class Cam16Environment {
    ref_white: Vec3,
    la: f64,
    yb: f64,
    c: f64,
    nc: f64,
    fl: f64,
    fl_root: f64,
    n: f64,
    z: f64,
    nbb: f64,
    ncb: f64,
    d_rgb: Vec3,
    d_rgb_inv: Vec3,
    a_w: f64,
    discounting: bool,
}

export class Cam16Correlates {
    j: f64,
    c: f64,
    h: f64,
    s: f64,
    q: f64,
    m: f64,
    h_quad: f64,
}

export fn cam16Adapt(coords: Vec3, fl: f64): Vec3;
export fn cam16Unadapt(adapted: Vec3, fl: f64): Vec3;
export fn cam16HueQuadrature(h: f64): f64;
export fn cam16InvHueQuadrature(big_h: f64): f64;
export fn cam16Environment(ref_white: Vec3, adapting_luminance: f64, background_luminance: f64, surround: Cam16Surround, discounting: bool): Cam16Environment;
export fn defaultCam16Env(): Cam16Environment;
export fn toCam16(xyz_d65: Vec3, env: Cam16Environment): Cam16Correlates;
export fn fromCam16JCh(j: f64, c: f64, h: f64, env: Cam16Environment): Vec3;
export fn fromCam16JMh(j: f64, m: f64, h: f64, env: Cam16Environment): Vec3;
export fn xyzD65ToCam16Jmh(xyz: Vec3): Vec3;
export fn cam16JmhToXyzD65(jmh: Vec3): Vec3;
export fn toLstar(y: f64): f64;
export fn fromLstar(lstar: f64): f64;
export fn hctViewingConditions(): Cam16Environment;
export fn xyzD65ToHct(xyz: Vec3): Vec3;
export fn hctToXyzD65(hct: Vec3): Vec3;
export fn xyzD65ToHelmlab(xyz: Vec3): Vec3;
export fn helmlabToXyzD65(lab: Vec3): Vec3;
export fn xyzD65ToHelmGen(xyz: Vec3): Vec3;
export fn helmGenToXyzD65(lab: Vec3): Vec3;
export fn helmGenToHelmGenLch(lab: Vec3): Vec3;
export fn helmGenLchToHelmGen(lch: Vec3): Vec3;
export fn toXyzD65(coords: Vec3, space: SpaceId): Vec3;
export fn fromXyzD65(xyz: Vec3, space: SpaceId): Vec3;
export fn convertCoords(coords: Vec3, from_space: SpaceId, to_space: SpaceId): Vec3;
export fn inGamutCoords(coords: Vec3, src_space: SpaceId, target_space: SpaceId, epsilon: f64): bool;
export fn computeMaxChroma(coords: Vec3, base_space: SpaceId, gamut_space: SpaceId): f64;
export fn clipCoordsToSpace(coords: Vec3, space: SpaceId): Vec3;
export fn getCoordInSpace(coords: Vec3, src_space: SpaceId, target_space: SpaceId, index: usize): f64;
export fn setCoordInSpace(coords: Vec3, src_space: SpaceId, target_space: SpaceId, index: usize, value: f64): Vec3;
export enum DeltaEMethod {
    DeltaE76,
    DeltaE2000,
    DeltaECMC,
    DeltaEOK,
    DeltaEOK2,
    DeltaEITP,
    DeltaEJz,
    DeltaEHCT,
    DeltaEHelmlab
}

export fn parseDeltaEMethod(name: &[]u8): DeltaEMethod?;
export fn distanceCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, space: SpaceId): f64;
export fn deltasCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, space: SpaceId): Vec3;
export fn deltaE76Coords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export class DeltaE2000Options {
    k_l: f64,
    k_c: f64,
    k_h: f64,
}

export fn deltaE2000CoordsOpts(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, opts: DeltaE2000Options): f64;
export fn deltaE2000Coords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export class DeltaECMCOptions {
    l: f64,
    c: f64,
}

export fn deltaECMCCoordsOpts(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, opts: DeltaECMCOptions): f64;
export fn deltaECMCCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn deltaEOKCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn deltaEOK2Coords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn deltaEITPCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn deltaEJzCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn deltaEHCTCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn deltaEHelmlabCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn deltaECoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId, method: DeltaEMethod): f64;
export enum ContrastMethod {
    WCAG21,
    APCA,
    Lstar,
    Michelson,
    Weber,
    DeltaPhi
}

export fn parseContrastMethod(name: &[]u8): ContrastMethod?;
export fn getLuminanceCoords(coords: Vec3, space: SpaceId): f64;
export fn setLuminanceCoords(coords: Vec3, space: SpaceId, lum_y: f64): Vec3;
export fn contrastWCAG21Coords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn meetsWcagAA(ratio: f64, large_text: bool): bool;
export fn meetsWcagAAA(ratio: f64, large_text: bool): bool;
export fn contrastAPCACoords(bg: Vec3, bg_s: SpaceId, fg: Vec3, fg_s: SpaceId): f64;
export fn contrastLstarCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn contrastMichelsonCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn contrastWeberCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn contrastDeltaPhiCoords(c1: Vec3, s1: SpaceId, c2: Vec3, s2: SpaceId): f64;
export fn contrastCoords(bg: Vec3, bg_s: SpaceId, fg: Vec3, fg_s: SpaceId, method: ContrastMethod): f64;
export enum GamutMethod {
    Clip,
    Css,
    Raytrace,
    LchChroma,
    OklchChroma,
    Hct,
    HctTonal,
    CustomCoord
}

export fn parseGamutMethod(name: &[]u8): GamutMethod?;
export class GamutOptions {
    target_space: SpaceId?,
    method: GamutMethod,
    delta_e: DeltaEMethod,
    jnd: f64,
    custom_space: SpaceId,
    custom_coord_index: usize,
}

export fn toGamutClipCoords(coords: Vec3, src_space: SpaceId, target_space: SpaceId): Vec3;
export fn toGamutCSSCoords(coords: Vec3, src_space: SpaceId, target_space: SpaceId): Vec3;
export fn raytraceBox(start: Vec3, end: Vec3, bmin: Vec3, bmax: Vec3): Vec3?;
export fn toGamutRayTraceCoords(coords: Vec3, src_space: SpaceId, target_space: SpaceId): Vec3;
export fn toGamutCoords(coords: Vec3, src_space: SpaceId, opts: GamutOptions): Vec3;
export class PlainColor {
    space: SpaceId,
    coords: Vec3,
    alpha: f64,
}

export class RangeOptions {
    space: SpaceId,
    output_space: SpaceId?,
    hue: HueArc,
    premultiplied: bool,
}

export class StepsOptions {
    range: RangeOptions,
    steps: usize,
    max_steps: usize,
    max_delta_e: f64,
    delta_e_method: DeltaEMethod,
}

export fn premultiplyCoords(coords: Vec3, alpha: f64, hue_index: i8, undo: bool): Vec3;
export class ColorRange {
    interp_space: SpaceId,
    output_space: SpaceId,
    hue_index: i8,
    premultiplied: bool,
    start_coords: Vec3,
    end_coords: Vec3,
    start_alpha: f64,
    end_alpha: f64,
    fn at(p: f64): PlainColor;
}

export fn createRange(c1: PlainColor, c2: PlainColor, opts: RangeOptions): ColorRange;
export fn mixPlain(c1: PlainColor, c2: PlainColor, p: f64, opts: RangeOptions): PlainColor;
export fn stepsPlain(c1: PlainColor, c2: PlainColor, opts: StepsOptions, allocator: std.mem.Allocator): ![]PlainColor;
export fn lightenPlain(c: PlainColor, amount: f64): PlainColor;
export fn darkenPlain(c: PlainColor, amount: f64): PlainColor;
export fn saturatePlain(c: PlainColor, amount: f64): PlainColor;
export fn rotateHuePlain(c: PlainColor, degrees: f64): PlainColor;
export fn invertPlain(c: PlainColor): PlainColor;
export error ParseError { EmptyInput, InvalidSyntax, UnknownColorSpace, InvalidCoordCount, InvalidNumber, InvalidHex, UnknownKeyword }

export enum ArgType {
    Number,
    Percentage,
    Angle,
    None,
    Ident
}

export class ParsedArg {
    value: f64,
    unitless: f64,
    kind: ArgType,
    raw: &[]u8,
}

export class ParsedColor {
    space: SpaceId,
    coords: Vec3,
    alpha: f64,
    commas: bool,
}

export fn parseArgumentToken(raw: &[]u8): ParsedArg;
export fn parseHexColor(s: &[]u8): ParsedColor ! ParseError;
export fn parseColor(input: &[]u8): ParsedColor ! ParseError;
export fn tryParseColor(input: &[]u8): ParsedColor?;
export enum SerializeFormat {
    Default,
    Hex,
    Rgb,
    Rgba,
    Hsl,
    Hsla,
    Hwb,
    Lab,
    Lch,
    Oklab,
    Oklch,
    ColorFunc,
    Keyword
}

export enum AlphaMode {
    Auto,
    Always,
    Never
}

export class SerializeOptions {
    format: SerializeFormat,
    precision: u32,
    in_gamut: bool,
    gamut_method: GamutMethod,
    commas: bool,
    collapse_hex: bool,
    alpha_mode: AlphaMode,
    alpha_percent: bool,
}

export fn serializeColorBuf(space: SpaceId, coords_in: Vec3, alpha: f64, opts: SerializeOptions, buf: []u8): &[]u8;
export fn serializeColor(space: SpaceId, coords: Vec3, alpha: f64, opts: SerializeOptions, allocator: std.mem.Allocator): ![]u8;
export class Color {
    space: SpaceId,
    coords: Vec3,
    alpha: f64,
    fn init(space: SpaceId, coords: Vec3, alpha: f64): Color;
    fn initOpaque(space: SpaceId, coords: Vec3): Color;
    fn fromPlain(p: PlainColor): Color;
    fn fromSrgb(r: f64, g: f64, b: f64): Color;
    fn fromSrgbAlpha(r: f64, g: f64, b: f64, a: f64): Color;
    fn fromSrgb8(r: u8, g: u8, b: u8): Color;
    fn parse(css_str: &[]u8): Color ! ParseError;
    fn tryParse(css_str: &[]u8): Color?;
    fn clone(): Color;
    fn toPlain(): PlainColor;
    fn spaceInfo(): SpaceInfo;
    fn equals(other: Color): bool;
    fn approxEquals(other: Color, eps: f64): bool;
    fn to(target: SpaceId): Color;
    fn toInPlace(_: auto, target: SpaceId);
    fn getAll(target: SpaceId): Vec3;
    fn get(target: SpaceId, index: usize): f64;
    fn set(_: auto, target: SpaceId, index: usize, value: f64);
    fn getByRef(ref_str: &[]u8): f64?;
    fn setByRef(_: auto, ref_str: &[]u8, value: f64): bool;
    fn inGamut(target: SpaceId): bool;
    fn inGamutEps(target: SpaceId, epsilon: f64): bool;
    fn toGamut(opts: GamutOptions): Color;
    fn toGamutInPlace(_: auto, opts: GamutOptions);
    fn luminance(): f64;
    fn setLuminance(_: auto, y: f64);
    fn xy(): Vec2;
    fn uv(): Vec2;
    fn deltaE(other: Color, method: DeltaEMethod): f64;
    fn deltaE76(other: Color): f64;
    fn deltaE2000(other: Color): f64;
    fn deltaE2000Opts(other: Color, opts: DeltaE2000Options): f64;
    fn deltaECMC(other: Color): f64;
    fn deltaECMCOpts(other: Color, opts: DeltaECMCOptions): f64;
    fn deltaEOK(other: Color): f64;
    fn deltaEOK2(other: Color): f64;
    fn deltaEITP(other: Color): f64;
    fn deltaEJz(other: Color): f64;
    fn deltaEHCT(other: Color): f64;
    fn deltaEHelmlab(other: Color): f64;
    fn distance(other: Color, space: SpaceId): f64;
    fn deltas(other: Color, space: SpaceId): Vec3;
    fn contrast(other: Color, method: ContrastMethod): f64;
    fn contrastWCAG21(other: Color): f64;
    fn contrastAPCA(foreground: Color): f64;
    fn contrastLstar(other: Color): f64;
    fn contrastMichelson(other: Color): f64;
    fn contrastWeber(other: Color): f64;
    fn contrastDeltaPhi(other: Color): f64;
    fn range(other: Color, opts: RangeOptions): ColorRange;
    fn mix(other: Color, p: f64, opts: RangeOptions): Color;
    fn steps(other: Color, opts: StepsOptions, allocator: std.mem.Allocator): ![]Color;
    fn lighten(amount: f64): Color;
    fn darken(amount: f64): Color;
    fn saturate(amount: f64): Color;
    fn rotateHue(degrees: f64): Color;
    fn invert(): Color;
    fn toStringBuf(opts: SerializeOptions, buf: []u8): &[]u8;
    fn toString(opts: SerializeOptions, allocator: std.mem.Allocator): ![]u8;
    fn toHex(buf: []u8): &[]u8;
}

export class ColorDefaults {
    gamut_mapping: GamutMethod,
    precision: u32,
    delta_e: DeltaEMethod,
    interpolation_space: SpaceId,
    display_space: SpaceId,
    gamut_epsilon: f64,
}

export enum ValueTypeKind {
    Number,
    Percentage,
    Angle
}

export class ValueTypeSpec {
    kind: ValueTypeKind,
    has_range: bool,
    range_min: f64,
    range_max: f64,
    unit: &[]u8,
    fn number(lo: f64, hi: f64): ValueTypeSpec;
    fn numberUnbounded(): ValueTypeSpec;
    fn percentage(lo: f64, hi: f64): ValueTypeSpec;
    fn angle(): ValueTypeSpec;
    fn resolve(val: f64, coord_min: f64, coord_max: f64): f64;
    fn serializeVal(val: f64, coord_min: f64, coord_max: f64): f64;
}

export enum FormatKind {
    Function,
    Custom
}

export class FormatDescriptor {
    name: &[]u8,
    space: SpaceId,
    kind: FormatKind,
    commas: bool,
    to_gamut: bool,
    can_parse: bool,
    can_serialize: bool,
    serialize_format: SerializeFormat,
    coord_types: [3]ValueTypeSpec,
}

export fn getDefaultFormat(space: SpaceId): FormatDescriptor;
export fn findFormatByName(name: &[]u8, fallback_space: SpaceId): FormatDescriptor?;
export class DisplayOptions {
    space: SpaceId,
    fallback_space: SpaceId,
    gamut_method: GamutMethod,
    precision: u32,
}

export class DisplayResult {
    color: Color,
    space: SpaceId,
    was_gamut_mapped: bool,
}

export fn prepareForDisplay(c: Color, opts: DisplayOptions): DisplayResult;
export fn selectDisplayGamut(c: Color): SpaceId;
export fn displayColorBuf(c: Color, opts: DisplayOptions, buf: []u8): &[]u8;
export enum HookEvent {
    ParseStart,
    ChromaticAdaptationStart,
    ChromaticAdaptationEnd,
    SerializeEnd
}

export class HookRegistry {
    parse_hooks: [4]HookCallback?,
    parse_len: usize,
    cat_hooks: [4]HookCallback?,
    cat_len: usize,
    fn init(): HookRegistry;
    fn add(_: auto, event: HookEvent, cb: HookCallback): bool;
    fn run(event: HookEvent, coords: &mut Vec3);
}

export fn parse(css_str: &[]u8): Color ! ParseError;
export fn tryColor(css_str: &[]u8): Color?;
export fn clone(c: Color): Color;
export fn equals(c1: Color, c2: Color): bool;
export fn to(c: Color, space: SpaceId): Color;
export fn get(c: Color, space: SpaceId, index: usize): f64;
export fn set(c: &mut Color, space: SpaceId, index: usize, value: f64);
export fn getAll(c: Color, space: SpaceId): Vec3;
export fn setAll(c: &mut Color, space: SpaceId, coords: Vec3);
export fn inGamut(c: Color, space: SpaceId): bool;
export fn inGamutEps(c: Color, space: SpaceId, epsilon: f64): bool;
export fn toGamut(c: Color, opts: GamutOptions): Color;
export fn deltaE(c1: Color, c2: Color, method: DeltaEMethod): f64;
export fn deltaE76(c1: Color, c2: Color): f64;
export fn deltaE2000(c1: Color, c2: Color): f64;
export fn deltaE2000Opts(c1: Color, c2: Color, opts: DeltaE2000Options): f64;
export fn deltaECMC(c1: Color, c2: Color): f64;
export fn deltaECMCOpts(c1: Color, c2: Color, opts: DeltaECMCOptions): f64;
export fn deltaEOK(c1: Color, c2: Color): f64;
export fn deltaEOK2(c1: Color, c2: Color): f64;
export fn deltaEITP(c1: Color, c2: Color): f64;
export fn deltaEJz(c1: Color, c2: Color): f64;
export fn deltaEHCT(c1: Color, c2: Color): f64;
export fn deltaEHelmlab(c1: Color, c2: Color): f64;
export fn distance(c1: Color, c2: Color, space: SpaceId): f64;
export fn deltas(c1: Color, c2: Color, space: SpaceId): Vec3;
export fn getLuminance(c: Color): f64;
export fn setLuminance(c: &mut Color, y: f64);
export fn contrast(bg: Color, fg: Color, method: ContrastMethod): f64;
export fn contrastWCAG21(c1: Color, c2: Color): f64;
export fn contrastAPCA(bg: Color, fg: Color): f64;
export fn contrastLstar(c1: Color, c2: Color): f64;
export fn contrastMichelson(c1: Color, c2: Color): f64;
export fn contrastWeber(c1: Color, c2: Color): f64;
export fn contrastDeltaPhi(c1: Color, c2: Color): f64;
export fn xy(c: Color): Vec2;
export fn uv(c: Color): Vec2;
export fn range(c1: Color, c2: Color, opts: RangeOptions): ColorRange;
export fn mix(c1: Color, c2: Color, p: f64, opts: RangeOptions): Color;
export fn steps(c1: Color, c2: Color, opts: StepsOptions, allocator: std.mem.Allocator): ![]Color;
export fn lighten(c: Color, amount: f64): Color;
export fn darken(c: Color, amount: f64): Color;
export fn serialize(c: Color, opts: SerializeOptions, allocator: std.mem.Allocator): ![]u8;
export fn serializeBuf(c: Color, opts: SerializeOptions, buf: []u8): &[]u8;
export class RgbChannels {
    r: f64,
    g: f64,
    b: f64,
    fn toVec3(): Vec3;
    fn fromVec3(v: Vec3): RgbChannels;
}

export class HslChannels {
    h: f64,
    s: f64,
    l: f64,
    fn toVec3(): Vec3;
    fn fromVec3(v: Vec3): HslChannels;
}

export class HwbChannels {
    h: f64,
    w: f64,
    b: f64,
    fn toVec3(): Vec3;
    fn fromVec3(v: Vec3): HwbChannels;
}

export class HsvChannels {
    h: f64,
    s: f64,
    v: f64,
    fn toVec3(): Vec3;
    fn fromVec3(v: Vec3): HsvChannels;
}

export class LabChannels {
    l: f64,
    a: f64,
    b: f64,
    fn toVec3(): Vec3;
    fn fromVec3(v: Vec3): LabChannels;
}

export class LchChannels {
    l: f64,
    c: f64,
    h: f64,
    fn toVec3(): Vec3;
    fn fromVec3(v: Vec3): LchChannels;
}

export class XyzChannels {
    x: f64,
    y: f64,
    z: f64,
    fn toVec3(): Vec3;
    fn fromVec3(v: Vec3): XyzChannels;
}

export class HctChannels {
    h: f64,
    c: f64,
    t: f64,
    fn toVec3(): Vec3;
    fn fromVec3(v: Vec3): HctChannels;
}

export fn asSrgb(c: Color): RgbChannels;
export fn asSrgbLinear(c: Color): RgbChannels;
export fn asP3(c: Color): RgbChannels;
export fn asA98Rgb(c: Color): RgbChannels;
export fn asProPhoto(c: Color): RgbChannels;
export fn asRec2020(c: Color): RgbChannels;
export fn asHsl(c: Color): HslChannels;
export fn asHsv(c: Color): HsvChannels;
export fn asHwb(c: Color): HwbChannels;
export fn asLab(c: Color): LabChannels;
export fn asLabD65(c: Color): LabChannels;
export fn asLch(c: Color): LchChannels;
export fn asOklab(c: Color): LabChannels;
export fn asOklch(c: Color): LchChannels;
export fn asXyzD65(c: Color): XyzChannels;
export fn asXyzD50(c: Color): XyzChannels;
export fn asHct(c: Color): HctChannels;
export fn compositeOver(fg: Color, bg: Color, work_space: SpaceId): Color;
export fn complement(c: Color): Color;
export fn triad(c: Color): [3]Color;
export fn analogous(c: Color): [3]Color;
export fn splitComplement(c: Color): [3]Color;
export fn tetrad(c: Color): [4]Color;
export fn isInSrgbGamut(c: Color): bool;
export fn normalizeHue(deg: f64): f64;
