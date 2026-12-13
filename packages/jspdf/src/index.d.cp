// Type definitions for CP

export error JsPdfError { OutOfMemory, InvalidFormat, InvalidUnit, InvalidOrientation, InvalidPageNumber, InvalidFont, InvalidColor, InvalidImage, UnsupportedImageFormat, CorruptImageData, CompressionFailed, DecompressionFailed, EncryptionFailed, InvalidPassword, InvalidFilter, InvalidHex, InvalidBase64, InvalidAnnotation, InvalidFormField, InvalidSvgPath, InvalidHtml, BufferTooSmall, FileNotFound, InvalidArgument, InvalidMatrix, NotSingular, MaxDepthExceeded }

export enum PdfVersion {
    V1_3,
    V1_4,
    V1_5,
    V1_6,
    V1_7
}

export enum Unit {
    Pt,
    Mm,
    Cm,
    In,
    Px,
    Pc,
    Em,
    Ex
}

export enum Orientation {
    Portrait,
    Landscape
}

export enum PageFormat {
    A0,
    A1,
    A2,
    A3,
    A4,
    A5,
    A6,
    A7,
    A8,
    A9,
    A10,
    B0,
    B1,
    B2,
    B3,
    B4,
    B5,
    B6,
    B7,
    B8,
    B9,
    B10,
    C0,
    C1,
    C2,
    C3,
    C4,
    C5,
    C6,
    C7,
    C8,
    C9,
    C10,
    Dl,
    Letter,
    GovernmentLetter,
    Legal,
    JuniorLegal,
    Ledger,
    Tabloid,
    CreditCard,
    Executive
}

export class PageSizeSpec {
    format: PageFormat?,
    custom_width: f64,
    custom_height: f64,
    fn standard(fmt: PageFormat): PageSizeSpec;
    fn custom(w: f64, h: f64): PageSizeSpec;
    fn resolvePt(unit: Unit, orientation: Orientation): [2]f64;
}

export enum ColorSpace {
    Gray,
    Rgb,
    Cmyk
}

export class Color {
    space: ColorSpace,
    c1: f64,
    c2: f64,
    c3: f64,
    c4: f64,
    alpha: f64,
    fn gray(g: f64): Color;
    fn rgb(r: u8, g: u8, b: u8): Color;
    fn rgba(r: u8, g: u8, b: u8, a: f64): Color;
    fn cmyk(c: f64, m: f64, y: f64, k: f64): Color;
    fn black(): Color;
    fn white(): Color;
    fn toRgbBytes(): [3]u8;
    fn toPdfOperator(alloc: std.mem.Allocator, is_stroke: bool): ![]u8;
}

export class Matrix {
    sx: f64,
    shy: f64,
    shx: f64,
    sy: f64,
    tx: f64,
    ty: f64,
    fn identity(): Matrix;
    fn init(sx: f64, shy: f64, shx: f64, sy: f64, tx: f64, ty: f64): Matrix;
    fn translation(tx: f64, ty: f64): Matrix;
    fn scaling(sx: f64, sy: f64): Matrix;
    fn rotation(angle_rad: f64): Matrix;
    fn rotationDeg(angle_deg: f64): Matrix;
    fn skew(ax_rad: f64, ay_rad: f64): Matrix;
    fn determinant(): f64;
    fn isIdentity(): bool;
    fn multiply(other: Matrix): Matrix;
    fn inversed(): Matrix?;
    fn applyToPoint(x: f64, y: f64): [2]f64;
    fn applyToVector(dx: f64, dy: f64): [2]f64;
    fn applyToRectangle(x: f64, y: f64, w: f64, h: f64): [4]f64;
    fn decompose(): MatrixDecomposition;
    fn join(alloc: std.mem.Allocator, sep: &[]u8): ![]u8;
    fn toPdfCm(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: Matrix): bool;
}

export class MatrixDecomposition {
    scale: Matrix,
    shear: Matrix,
    rotate: Matrix,
    translate: Matrix,
}

export enum BlendMode {
    Normal,
    Multiply,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Difference,
    Exclusion,
    Hue,
    Saturation,
    Color,
    Luminosity
}

export class GState {
    opacity: f64?,
    stroke_opacity: f64?,
    blend_mode: BlendMode?,
    line_width: f64?,
    line_cap: u8?,
    line_join: u8?,
    miter_limit: f64?,
    flatness: f64?,
    overprint_stroke: bool?,
    overprint_fill: bool?,
    fn init(): GState;
    fn withOpacity(fill_alpha: f64, stroke_alpha: f64): GState;
    fn eql(other: GState): bool;
    fn toPdfDict(alloc: std.mem.Allocator): ![]u8;
}

export class ColorStop {
    offset: f64,
    color: Color,
}

export enum ShadingType {
    Axial,
    Radial
}

export class ShadingPattern {
    shading_type: ShadingType,
    coords: [6]f64,
    colors: &[]ColorStop,
    gstate: GState?,
    matrix: Matrix,
    fn axial(x0: f64, y0: f64, x1: f64, y1: f64, stops: &[]ColorStop): ShadingPattern;
    fn radial(x0: f64, y0: f64, r0: f64, x1: f64, y1: f64, r1: f64, stops: &[]ColorStop): ShadingPattern;
}

export class TilingPattern {
    bounding_box: [4]f64,
    x_step: f64,
    y_step: f64,
    gstate: GState?,
    matrix: Matrix,
    paint_type: u8,
    tiling_type: u8,
    stream: &[]u8,
    fn init(bbox: [4]f64, x_step: f64, y_step: f64): TilingPattern;
}

export enum TextAlign {
    Left,
    Center,
    Right,
    Justify
}

export enum TextBaseline {
    Alphabetic,
    Ideographic,
    Bottom,
    Top,
    Middle,
    Hanging
}

export enum TextRenderingMode {
    Fill,
    Stroke,
    FillThenStroke,
    Invisible,
    FillAndAddForClipping,
    StrokeAndAddPathForClipping,
    FillThenStrokeAndAddToPathForClipping,
    AddToPathForClipping
}

export class TextOptions {
    align: TextAlign,
    baseline: TextBaseline,
    angle: f64,
    rotation_direction: i8,
    char_space: f64,
    horizontal_scale: f64,
    line_height_factor: f64,
    max_width: f64,
    rendering_mode: TextRenderingMode,
    is_input_visual: bool,
    is_output_visual: bool,
    is_input_rtl: bool,
    is_output_rtl: bool,
    is_symmetric: bool,
}

export class DocumentProperties {
    title: &[]u8,
    subject: &[]u8,
    author: &[]u8,
    keywords: &[]u8,
    creator: &[]u8,
    producer: &[]u8,
}

export enum ZoomMode {
    FullWidth,
    FullHeight,
    FullPage,
    Original,
    Percent
}

export enum LayoutMode {
    Continuous,
    Single,
    TwoLeft,
    TwoRight,
    Two
}

export enum PageMode {
    UseNone,
    UseOutlines,
    UseThumbs,
    FullScreen
}

export class DisplayMode {
    zoom: ZoomMode,
    zoom_percent: f64,
    layout: LayoutMode,
    page_mode: PageMode,
}

export enum NonFullScreenPageMode {
    UseNone,
    UseOutlines,
    UseThumbs,
    UseOC
}

export enum ReadingDirection {
    L2R,
    R2L
}

export enum PrintScaling {
    AppDefault,
    None
}

export enum DuplexMode {
    Simplex,
    DuplexFlipShortEdge,
    DuplexFlipLongEdge
}

export class ViewerPreferences {
    hide_toolbar: bool,
    hide_menubar: bool,
    hide_window_ui: bool,
    fit_window: bool,
    center_window: bool,
    display_doc_title: bool,
    non_full_screen_page_mode: NonFullScreenPageMode?,
    direction: ReadingDirection?,
    view_area: (&[]u8)?,
    view_clip: (&[]u8)?,
    print_area: (&[]u8)?,
    print_clip: (&[]u8)?,
    print_scaling: PrintScaling?,
    duplex: DuplexMode?,
    pick_tray_by_pdf_size: bool?,
    num_copies: u32?,
    fn isEmpty(): bool;
    fn toPdfDict(alloc: std.mem.Allocator): ![]u8;
}

export enum OutputFormat {
    RawBytes,
    DataUriString,
    DataUrlString,
    Base64String
}

export enum LineCapStyle {
    Butt,
    Round,
    ProjectingSquare
}

export enum LineJoinStyle {
    Miter,
    Round,
    Bevel
}

export enum PaintStyle {
    Stroke,
    Fill,
    FillThenStroke,
    StrokeThenFill,
    FillEvenOdd,
    FillThenStrokeEvenOdd,
    None
}

export class EncryptionPermissions {
    print: bool,
    modify: bool,
    copy: bool,
    annot_forms: bool,
    fn toPdfFlags(): i32;
}

export class EncryptionOptions {
    user_password: &[]u8,
    owner_password: &[]u8,
    permissions: EncryptionPermissions,
}

export class JsPdfOptions {
    orientation: Orientation,
    unit: Unit,
    format: PageSizeSpec,
    compress: bool,
    precision: u8,
    user_unit: f64,
    put_only_used_fonts: bool,
    float_precision_smart: bool,
    encryption: EncryptionOptions?,
    pdf_version: PdfVersion,
    hotfixes: bool,
}

export class Point2D {
    x: f64,
    y: f64,
}

export class Rect2D {
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    fn right(): f64;
    fn bottom(): f64;
    fn contains(px: f64, py: f64): bool;
}

export fn clampF64(v: f64, lo: f64, hi: f64): f64;
export fn optF64Eql(a: f64?, b: f64?): bool;
export fn f2(alloc: std.mem.Allocator, number: f64): ![]u8;
export fn f3(alloc: std.mem.Allocator, number: f64): ![]u8;
export fn f5(alloc: std.mem.Allocator, number: f64): ![]u8;
export fn hpf(alloc: std.mem.Allocator, number: f64, precision: u8): ![]u8;
export fn appendF2(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), number: f64): !void;
export fn appendF3(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), number: f64): !void;
export fn appendF5(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), number: f64): !void;
export fn pdfEscape(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn pdfUnescape(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn toPDFName(alloc: std.mem.Allocator, str: &[]u8): ![]u8;
export fn bytesToHex(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn bytesToHexUpper(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn hexNibble(c: u8): u8?;
export fn hexToBytes(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;
export fn pdfEscape16(alloc: std.mem.Allocator, utf8_text: &[]u8): ![]u8;
export fn hasNonAscii(s: &[]u8): bool;
export fn formatPdfDate(alloc: std.mem.Allocator, year: u16, month: u8, day: u8, hour: u8, minute: u8, second: u8, tz_offset_minutes: i16): ![]u8;
export fn unixSecondsToPdfDate(alloc: std.mem.Allocator, epoch_sec: i64): ![]u8;
export fn padd2(alloc: std.mem.Allocator, n: u32): ![]u8;
export fn padd10(alloc: std.mem.Allocator, n: usize): ![]u8;
export class NamedColorEntry {
    name: &[]u8,
    r: u8,
    g: u8,
    b: u8,
}

export fn lookupCssColor(name: &[]u8): Color?;
export fn parseColor(raw: &[]u8): Color?;
export fn hslToRgb(h_deg: f64, s: f64, l: f64): [3]u8;
export fn colorToHex(alloc: std.mem.Allocator, color: Color): ![]u8;
export fn colorToRgbString(alloc: std.mem.Allocator, color: Color): ![]u8;
export fn transformY(y: f64, page_height_pt: f64, scale_factor: f64): f64;
export fn scaleToPt(v: f64, scale_factor: f64): f64;
export fn ptToUserUnit(v_pt: f64, scale_factor: f64): f64;
export fn escapeXml(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn generateFileIdHex(alloc: std.mem.Allocator, seed: &[]u8): ![]u8;
export class PubSubSubscription {
    topic: PubSubTopic,
    callback: PubSubCallback,
    ctx: &mut anyopaque,
    once: bool,
}

export class PubSub {
    subs: std.ArrayListUnmanaged(PubSubSubscription),
    fn init(): PubSub;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn subscribe(_: auto, alloc: std.mem.Allocator, topic: PubSubTopic, cb: PubSubCallback, ctx: &mut anyopaque, once: bool): !usize;
    fn publish(_: auto, topic: PubSubTopic);
    fn count(_: auto, topic: PubSubTopic): usize;
}

export class Md5 {
    state: [4]u32,
    count: u64,
    buffer: [64]u8,
    fn init(): Md5;
    fn update(_: auto, input: &[]u8);
    fn finalize(_: auto): [16]u8;
    fn transform(_: auto, block: &[64]u8);
}

export fn md5Bytes(data: &[]u8): [16]u8;
export fn md5Hex(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn rc4(alloc: std.mem.Allocator, key: &[]u8, data: &[]u8): ![]u8;
export fn rc4InPlace(key: &[]u8, buf: []u8);
export fn padPdfPassword(password: &[]u8): [32]u8;
export class PdfSecurity {
    permissions: i32,
    encryption_key: [16]u8,
    owner_key: [32]u8,
    user_key: [32]u8,
    file_id_bytes: [16]u8,
    fn init(alloc: std.mem.Allocator, perms: EncryptionPermissions, user_password: &[]u8, owner_password: &[]u8, file_id_hex: &[]u8): !PdfSecurity;
    fn deriveObjectKey(obj_id: u32): [16]u8;
    fn encryptObject(alloc: std.mem.Allocator, obj_id: u32, data: &[]u8): ![]u8;
    fn encryptObjectHex(alloc: std.mem.Allocator, obj_id: u32, data: &[]u8): ![]u8;
    fn toEncryptDict(alloc: std.mem.Allocator): ![]u8;
}

export enum PdfFilter {
    ASCIIHexEncode,
    ASCII85Encode,
    FlateEncode,
    RunLengthEncode
}

export fn asciiHexEncode(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn asciiHexDecode(alloc: std.mem.Allocator, encoded: &[]u8): ![]u8;
export fn ascii85Encode(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn ascii85Decode(alloc: std.mem.Allocator, encoded: &[]u8): ![]u8;
export fn flateEncode(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn flateEncodeWithLevel(alloc: std.mem.Allocator, data: &[]u8, level: u8): ![]u8;
export fn flateDecode(alloc: std.mem.Allocator, compressed: &[]u8): ![]u8;
export fn flateDecodeMax(alloc: std.mem.Allocator, compressed: &[]u8, max_bytes: usize): ![]u8;
export fn computeCrc32(data: &[]u8): u32;
export fn computeAdler32(data: &[]u8): u32;
export fn runLengthEncode(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn runLengthDecode(alloc: std.mem.Allocator, encoded: &[]u8): ![]u8;
export fn applyFilters(alloc: std.mem.Allocator, data: &[]u8, filters: &[]PdfFilter): ![]u8;
export fn paethPredictor(left: u8, up: u8, up_left: u8): u8;
export fn applyPngScanlineFilter(alloc: std.mem.Allocator, line: &[]u8, prev_line: (&[]u8)?, bpp: usize, filter_type: u8): ![]u8;
export fn unfilterPngScanline(filter_type: u8, row: []u8, prev_row: (&[]u8)?, bpp: usize): !void;
export class CharWidthEntry {
    code: u16,
    width: u16,
}

export class KerningPair {
    code: u16,
    prev_code: u16,
    shift: i16,
}

export class EncodingMapEntry {
    unicode: u16,
    encoded: u8,
}

export class StandardFontMetrics {
    postscript_name: &[]u8,
    widths_fof: f64,
    kerning_fof: f64,
    default_width: u16,
    widths: &[]CharWidthEntry,
    kerning: &[]KerningPair,
}

export fn unicodeToWinAnsi(cp: u21): u8;
export fn unicodeToMacRoman(cp: u21): u8;
export fn encodeWinAnsi(alloc: std.mem.Allocator, utf8_text: &[]u8): ![]u8;
export fn lookupCharWidth(metrics: StandardFontMetrics, char_code: u16): f64;
export fn lookupKerning(metrics: StandardFontMetrics, char_code: u16, prev_code: u16): f64;
export fn getStandardFontMetrics(postscript_name: &[]u8): StandardFontMetrics?;
export class StandardFontAfmDescriptor {
    postscript_name: &[]u8,
    full_name: &[]u8,
    family_name: &[]u8,
    weight: &[]u8,
    italic_angle: f64,
    is_fixed_pitch: bool,
    underline_position: i16,
    underline_thickness: i16,
    bbox: [4]i16,
    cap_height: i16,
    x_height: i16,
    ascender: i16,
    descender: i16,
    std_hw: i16,
    std_vw: i16,
    flags: u32,
}

export fn getStandardFontAfmDescriptor(postscript_name: &[]u8): StandardFontAfmDescriptor?;
export class AdobeGlyphEntry {
    name: &[]u8,
    unicode: u16,
}

export fn glyphNameToUnicode(name: &[]u8): u16?;
export fn compressMetricInt(alloc: std.mem.Allocator, value: i32): ![]u8;
export fn uncompressMetricInt(token: &[]u8): !i32;
export fn getHelveticaObliqueMetrics(): StandardFontMetrics;
export fn getHelveticaBoldObliqueMetrics(): StandardFontMetrics;
export class GlyphCodeMapping {
    code: u8,
    unicode: u16,
    glyph_name: &[]u8,
}

export fn unicodeToSymbol(cp: u21): u8?;
export fn unicodeToZapfDingbats(cp: u21): u8?;
export fn encodeSymbolFont(alloc: std.mem.Allocator, utf8_text: &[]u8): ![]u8;
export fn encodeZapfDingbatsFont(alloc: std.mem.Allocator, utf8_text: &[]u8): ![]u8;
export enum FontEncoding {
    StandardEncoding,
    WinAnsiEncoding,
    MacRomanEncoding,
    IdentityH
}

export class PdfFont {
    id: []u8,
    postscript_name: []u8,
    font_name: []u8,
    font_style: []u8,
    font_weight: u16,
    encoding: FontEncoding,
    is_standard_font: bool,
    is_used: bool,
    object_number: u32,
    metrics: StandardFontMetrics?,
    ttf_units_per_em: u16,
    ttf_ascent: i16,
    ttf_descent: i16,
    ttf_bbox: [4]i16,
    ttf_italic_angle: f64,
    ttf_cap_height: i16,
    ttf_flags: u32,
    ttf_vfs_name: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StandardFontDef {
    postscript_name: &[]u8,
    family: &[]u8,
    style: &[]u8,
    weight: u16,
    encoding: FontEncoding,
}

export class FontRegistry {
    fonts: std.ArrayListUnmanaged(PdfFont),
    active_index: usize,
    active_font_size: f64,
    fn init(alloc: std.mem.Allocator): !FontRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addStandardFont(_: auto, alloc: std.mem.Allocator, def: StandardFontDef): !usize;
    fn addFont(_: auto, alloc: std.mem.Allocator, postscript_name: &[]u8, font_name: &[]u8, font_style: &[]u8, font_weight: u16, encoding: FontEncoding, is_standard: bool): !&[]u8;
    fn findFontIndex(font_name: &[]u8, font_style: &[]u8): usize?;
    fn setFont(_: auto, font_name: &[]u8, font_style: &[]u8): bool;
    fn setFontSize(_: auto, size_pt: f64);
    fn getFontSize(): f64;
    fn activeFont(): PdfFont;
    fn activeFontMut(_: auto): &mut PdfFont;
    fn count(): usize;
    fn getFontList(alloc: std.mem.Allocator): ![][]u8;
    fn getCharWidthsArray(alloc: std.mem.Allocator, text: &[]u8, do_kerning: bool): ![]f64;
    fn getStringUnitWidth(text: &[]u8, do_kerning: bool): f64;
    fn getTextWidth(text: &[]u8, scale_factor: f64): f64;
    fn splitTextToSize(alloc: std.mem.Allocator, text: &[]u8, max_width: f64, scale_factor: f64): ![][]u8;
    fn splitLongWordInto(alloc: std.mem.Allocator, word: &[]u8, max_unit_len: f64, lines: &mut std.ArrayListUnmanaged([]u8), cur_line: &mut std.ArrayListUnmanaged(u8), cur_len: &mut f64): !void;
}

export fn canonicalFontFamily(name: &[]u8): &[]u8;
export fn normalizeFontStyleName(style: &[]u8): &[]u8;
export fn normalizeFontWeight(weight_str: &[]u8): u16;
export class ParsedCssFont {
    family: &[]u8,
    style: &[]u8,
    weight: u16,
    size_px: f64,
}

export fn parseCssFont(css_font: &[]u8): ParsedCssFont;
export class SfntTableRecord {
    tag: [4]u8,
    checksum: u32,
    offset: u32,
    length: u32,
}

export class TtfHeadTable {
    units_per_em: u16,
    x_min: i16,
    y_min: i16,
    x_max: i16,
    y_max: i16,
    mac_style: u16,
    index_to_loc_format: i16,
}

export class TtfHheaTable {
    ascender: i16,
    descender: i16,
    line_gap: i16,
    advance_width_max: u16,
    number_of_hmetrics: u16,
}

export class TtfMaxpTable {
    num_glyphs: u16,
}

export class TtfOs2Table {
    weight_class: u16,
    width_class: u16,
    fs_type: u16,
    typo_ascender: i16,
    typo_descender: i16,
    cap_height: i16,
}

export class TtfPostTable {
    italic_angle: f64,
    underline_position: i16,
    underline_thickness: i16,
    is_fixed_pitch: u32,
}

export class TtfFontInfo {
    head: TtfHeadTable,
    hhea: TtfHheaTable,
    maxp: TtfMaxpTable,
    os2: TtfOs2Table?,
    post: TtfPostTable?,
    num_tables: u16,
}

export fn findSfntTable(data: &[]u8, tag: &[4]u8): !SfntTableRecord?;
export fn parseTtfInfo(data: &[]u8): !TtfFontInfo;
export fn buildToUnicodeCMap(alloc: std.mem.Allocator, codepoints: &[]u16): ![]u8;
export class TtfDataReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): TtfDataReader;
    fn seek(_: auto, offset: usize): !void;
    fn skip(_: auto, delta: usize): !void;
    fn remaining(): usize;
    fn readByte(_: auto): !u8;
    fn readU16(_: auto): !u16;
    fn readI16(_: auto): !i16;
    fn readU32(_: auto): !u32;
    fn readI32(_: auto): !i32;
    fn readSlice(_: auto, length: usize): !&[]u8;
}

export class TtfDataWriter {
    buf: std.ArrayListUnmanaged(u8),
    fn init(): TtfDataWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeByte(_: auto, alloc: std.mem.Allocator, v: u8): !void;
    fn writeU16(_: auto, alloc: std.mem.Allocator, v: u16): !void;
    fn writeI16(_: auto, alloc: std.mem.Allocator, v: i16): !void;
    fn writeU32(_: auto, alloc: std.mem.Allocator, v: u32): !void;
    fn writeSlice(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): !void;
    fn padTo4(_: auto, alloc: std.mem.Allocator): !void;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn computeSfntChecksum(table_bytes: &[]u8): u32;
export class CmapFormat4Segment {
    start_code: u16,
    end_code: u16,
    id_delta: i16,
    id_range_offset: u16,
    range_offset_pos: usize,
}

export class TtfCmapTable {
    font_data: &[]u8,
    subtable_offset: usize,
    format: u16,
    segments: std.ArrayListUnmanaged(CmapFormat4Segment),
    fn parse(alloc: std.mem.Allocator, font_data: &[]u8): !TtfCmapTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn lookupGlyphId(codepoint: u21): u16;
}

export class HMetric {
    advance_width: u16,
    left_side_bearing: i16,
}

export fn parseHmtxTable(alloc: std.mem.Allocator, font_data: &[]u8, num_hmetrics: u16, num_glyphs: u16): ![]HMetric;
export fn parseLocaTable(alloc: std.mem.Allocator, font_data: &[]u8, num_glyphs: u16, index_to_loc_format: i16): ![]u32;
export class CompoundGlyphComponent {
    flags: u16,
    glyph_index: u16,
}

export fn parseCompoundGlyphComponents(alloc: std.mem.Allocator, glyf_bytes: &[]u8): ![]CompoundGlyphComponent;
export class TtfSubset {
    used_codepoints: std.ArrayListUnmanaged(u16),
    used_glyph_ids: std.ArrayListUnmanaged(u16),
    fn init(alloc: std.mem.Allocator): !TtfSubset;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn useText(_: auto, alloc: std.mem.Allocator, cmap: &TtfCmapTable, utf8_text: &[]u8): !void;
    fn containsCodepoint(cp: u16): bool;
    fn containsGlyphId(gid: u16): bool;
    fn glyphCount(): usize;
    fn buildCMap(alloc: std.mem.Allocator): ![]u8;
    fn buildFontDescriptorDict(alloc: std.mem.Allocator, postscript_name: &[]u8, info: TtfFontInfo, font_file2_obj_num: u32): ![]u8;
}

export enum FontStretch {
    UltraCondensed,
    ExtraCondensed,
    Condensed,
    SemiCondensed,
    Normal,
    SemiExpanded,
    Expanded,
    ExtraExpanded,
    UltraExpanded
}

export enum CssFontStyle {
    Normal,
    Italic,
    Oblique
}

export class CssFontFace {
    family: &[]u8,
    style: CssFontStyle,
    weight: u16,
    stretch: FontStretch,
    ref_name: &[]u8,
    ref_style: &[]u8,
}

export class FontMatchRule {
    family: &[]u8,
    style: CssFontStyle,
    weight: u16,
    stretch: FontStretch,
}

export fn cssNormalizeFontWeight(weight_in: u16): u16;
export fn parseFontFamilyList(alloc: std.mem.Allocator, input: &[]u8): ![][]u8;
export fn resolveGenericFamily(family: &[]u8): &[]u8;
export fn resolveFontFace(faces: &[]CssFontFace, rule: FontMatchRule): CssFontFace?;
export enum PathOpKind {
    MoveTo,
    LineTo,
    CurveTo,
    Close
}

export class PathOp {
    kind: PathOpKind,
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    x3: f64,
    y3: f64,
}

export class GraphicsStateSnapshot {
    line_width: f64,
    line_cap: LineCapStyle,
    line_join: LineJoinStyle,
    miter_limit: f64,
    draw_color: Color,
    fill_color: Color,
    text_color: Color,
    ctm: Matrix,
}

export class GraphicsWriter {
    page_height_pt: f64,
    scale_factor: f64,
    state: GraphicsStateSnapshot,
    stack: std.ArrayListUnmanaged(GraphicsStateSnapshot),
    fn init(page_height_pt: f64, scale_factor: f64): GraphicsWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn updatePageMetrics(_: auto, page_height_pt: f64, scale_factor: f64);
    fn sx(x: f64): f64;
    fn sy(y: f64): f64;
    fn saveGraphicsState(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn restoreGraphicsState(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn setLineWidth(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), width: f64): !void;
    fn setLineCap(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cap: LineCapStyle): !void;
    fn setLineJoin(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), join: LineJoinStyle): !void;
    fn setLineMiterLimit(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), limit: f64): !void;
    fn setLineDashPattern(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), dash_array: &[]f64, dash_phase: f64): !void;
    fn setDrawColor(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), color: Color): !void;
    fn setFillColor(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), color: Color): !void;
    fn setTextColor(_: auto, color: Color);
    fn applyGStateRef(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), gs_id: &[]u8): !void;
    fn setCurrentTransformationMatrix(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), m: Matrix): !void;
    fn moveTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), x: f64, y: f64): !void;
    fn lineTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), x: f64, y: f64): !void;
    fn curveTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64): !void;
    fn close(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn stroke(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn fill(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn fillEvenOdd(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn fillStroke(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn fillStrokeEvenOdd(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn clip(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn clipEvenOdd(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn discardPath(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn emitPaintStyle(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), style: PaintStyle): !void;
    fn line(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), x1: f64, y1: f64, x2: f64, y2: f64, style: PaintStyle): !void;
    fn lines(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), segments: &[]&[]f64, x: f64, y: f64, scale_x: f64, scale_y: f64, style: PaintStyle, closed: bool): !void;
    fn rect(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), x: f64, y: f64, w: f64, h: f64, style: PaintStyle): !void;
    fn roundedRect(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), x: f64, y: f64, w: f64, h: f64, rx_in: f64, ry_in: f64, style: PaintStyle): !void;
    fn ellipse(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cx: f64, cy: f64, rx: f64, ry: f64, style: PaintStyle): !void;
    fn circle(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cx: f64, cy: f64, r: f64, style: PaintStyle): !void;
    fn triangle(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64, style: PaintStyle): !void;
    fn polygon(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), points: &[]Point2D, style: PaintStyle): !void;
    fn emitPathOps(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ops: &[]PathOp): !void;
}

export class FormXObject {
    id: []u8,
    key: []u8,
    bbox: [4]f64,
    matrix: Matrix,
    stream: []u8,
    object_number: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn serializeShadingPatternDict(alloc: std.mem.Allocator, pattern: ShadingPattern): ![]u8;
export fn serializeTilingPatternDict(alloc: std.mem.Allocator, pattern: TilingPattern): ![]u8;
export enum ImageFormat {
    Jpeg,
    Png,
    Bmp,
    Gif,
    Webp,
    Unknown
}

export enum ImageColorSpace {
    DeviceGray,
    DeviceRGB,
    DeviceCMYK,
    Indexed
}

export enum ImageCompression {
    None,
    Fast,
    Medium,
    Slow
}

export class ImageProperties {
    width: u32,
    height: u32,
    format: ImageFormat,
    color_space: ImageColorSpace,
    bits_per_component: u8,
    has_alpha: bool,
}

export class ImageResource {
    alias: []u8,
    index: usize,
    width: u32,
    height: u32,
    format: ImageFormat,
    color_space: ImageColorSpace,
    bits_per_component: u8,
    filter: &[]u8,
    data: []u8,
    smask: ([]u8)?,
    palette: ([]u8)?,
    object_number: u32,
    smask_object_number: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn detectImageFormat(data: &[]u8): ImageFormat;
export fn decodeImageDataUri(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn encodeDataUri(alloc: std.mem.Allocator, mime: &[]u8, raw_bytes: &[]u8): ![]u8;
export fn parseJpegInfo(data: &[]u8): !ImageProperties;
export class DecodedPng {
    width: u32,
    height: u32,
    bit_depth: u8,
    color_type: u8,
    interlace_method: u8,
    color_space: ImageColorSpace,
    rgb_or_gray: []u8,
    alpha: ([]u8)?,
    palette: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parsePngInfo(data: &[]u8): !ImageProperties;
export fn decodePng(alloc: std.mem.Allocator, data: &[]u8): !DecodedPng;
export fn parseBmpInfo(data: &[]u8): !ImageProperties;
export fn decodeBmpRgb(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn parseGifInfo(data: &[]u8): !ImageProperties;
export fn decodeGifLzw(alloc: std.mem.Allocator, code_stream: &[]u8, min_code_size: u8, output_len: usize): ![]u8;
export fn parseWebpInfo(data: &[]u8): !ImageProperties;
export fn getImageProperties(data: &[]u8): !ImageProperties;
export fn prepareImageResource(alloc: std.mem.Allocator, raw_bytes: &[]u8, alias: &[]u8, index: usize): !ImageResource;
export class HuffCode {
    code: u16,
    len: u8,
}

export class JpegEncoder {
    y_table: [64]u8,
    uv_table: [64]u8,
    fdtbl_y: [64]f64,
    fdtbl_uv: [64]f64,
    ydc_ht: [256]HuffCode,
    uvdc_ht: [256]HuffCode,
    yac_ht: [256]HuffCode,
    uvac_ht: [256]HuffCode,
    bit_buf: u32,
    bit_pos: u8,
    fn init(quality_in: u8): JpegEncoder;
    fn initQuantTables(_: auto, quality_in: u8);
    fn computeHuffmanTable(nrcodes: &[]u8, values: &[]u8, out_table: &mut [256]HuffCode);
    fn writeBits(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), code: u16, length: u8): !void;
    fn flushBits(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn writeU16BE(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: u16): !void;
    fn encodeNumber(val: i32): [2]u16;
    fn fdctQuant(block: &mut [64]f64, fdtbl: &[64]f64, out_du: &mut [64]i32);
    fn processDU(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), block: &mut [64]f64, fdtbl: &[64]f64, prev_dc: i32, dc_ht: &[256]HuffCode, ac_ht: &[256]HuffCode): !i32;
    fn encodeRgb(_: auto, alloc: std.mem.Allocator, pixels: &[]u8, width: u32, height: u32, bytes_per_pixel: u8): ![]u8;
}

export class GifFrameInfo {
    x: u16,
    y: u16,
    width: u16,
    height: u16,
    has_local_palette: bool,
    local_palette_offset: usize,
    local_palette_size: usize,
    interlaced: bool,
    transparent_index: u8?,
    disposal: u8,
    delay_cs: u16,
    data_offset: usize,
    min_code_size: u8,
}

export class GifReader {
    buf: &[]u8,
    width: u16,
    height: u16,
    has_global_palette: bool,
    global_palette_offset: usize,
    global_palette_size: usize,
    bg_color_index: u8,
    frames: std.ArrayListUnmanaged(GifFrameInfo),
    fn init(alloc: std.mem.Allocator, data: &[]u8): !GifReader;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn numFrames(): usize;
    fn decodeFrameRgba(alloc: std.mem.Allocator, frame_idx: usize): ![]u8;
    fn blitGifRow(rgba: []u8, indices: &[]u8, frame: GifFrameInfo, src_y: usize, dst_local_y: usize, pal_off: usize, pal_size: usize);
}

export enum BmpCompression {
    Rgb,
    Rle8,
    Rle4,
    Bitfields,
    Unknown
}

export class BmpHeader {
    file_size: u32,
    pixel_offset: u32,
    dib_header_size: u32,
    width: u32,
    height: u32,
    top_down: bool,
    planes: u16,
    bit_count: u16,
    compression: BmpCompression,
    image_size: u32,
    x_ppm: i32,
    y_ppm: i32,
    colors_used: u32,
    important_colors: u32,
    red_mask: u32,
    green_mask: u32,
    blue_mask: u32,
    alpha_mask: u32,
}

export class DecodedBmp {
    header: BmpHeader,
    rgba: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toRgb(alloc: std.mem.Allocator): ![]u8;
}

export fn parseBmpHeader(data: &[]u8): !BmpHeader;
export fn decodeBmpFull(alloc: std.mem.Allocator, data: &[]u8): !DecodedBmp;
export fn encodeBmp24(alloc: std.mem.Allocator, rgb: &[]u8, width: u32, height: u32): ![]u8;
export enum PngColorType {
    Grayscale,
    TruecolorRgb,
    Indexed,
    GrayscaleAlpha,
    TruecolorRgba
}

export fn selectBestPngFilter(alloc: std.mem.Allocator, line: &[]u8, prev_line: (&[]u8)?, bpp: usize): ![]u8;
export fn encodePng(alloc: std.mem.Allocator, pixels: &[]u8, width: u32, height: u32, color_type: PngColorType, use_optimal_filter: bool): ![]u8;
export fn convert16BitTo8Bit(alloc: std.mem.Allocator, data_16be: &[]u8): ![]u8;
export fn verifyPngChecksums(png_bytes: &[]u8): bool;
export fn clampU8(v: i32): u8;
export fn yuvToRgb(y_in: u8, u_in: u8, v_in: u8): [3]u8;
export fn getVp8KfBmodeProbs(above_mode: u8, left_mode: u8): &[9]u8;
export fn getVp8CoeffUpdateProb(plane: u8, band: u8, ctx: u8, node: u8): u8;
export class Vp8BoolDecoder {
    data: &[]u8,
    pos: usize,
    range: u32,
    value: u32,
    bit_count: i32,
    fn init(data: &[]u8): !Vp8BoolDecoder;
    fn readBool(_: auto, prob: u8): u8;
    fn readLiteral(_: auto, n: u5): u32;
    fn readSigned(_: auto, n: u5): i32;
    fn readTree(_: auto, tree: &[]i8, probs: &[]u8): i8;
}

export fn vp8InverseWht4x4(input: &[16]i32, output: &mut [16]i32);
export fn vp8InverseDct4x4(input: &[16]i32, dst: []u8, dst_stride: usize);
export fn vp8Predict16x16(dst: []u8, stride: usize, above: (&[]u8)?, left: (&[]u8)?, top_left: u8, mode: u8);
export class Vp8lBitReader {
    data: &[]u8,
    byte_pos: usize,
    bit_buf: u64,
    bit_count: u6,
    fn init(data: &[]u8): Vp8lBitReader;
    fn refill(_: auto);
    fn readBits(_: auto, n: u5): !u32;
}

export fn vp8lInverseSubtractGreen(rgba: []u8);
export fn vp8lPredictPixel(mode: u8, left: [4]u8, top: [4]u8, top_left: [4]u8, top_right: [4]u8): [4]u8;
export fn yuv420ToRgba(alloc: std.mem.Allocator, y_plane: &[]u8, u_plane: &[]u8, v_plane: &[]u8, width: usize, height: usize): ![]u8;
export fn vp8lPlaneCodeToDistance(xsize: usize, plane_code: usize): usize;
export enum Vp8BMode {
    DcPred,
    TmPred,
    VePred,
    HePred,
    LdPred,
    RdPred,
    VrPred,
    VlPred,
    HdPred,
    HuPred
}

export fn vp8Predict4x4(dst: []u8, stride: usize, above: &[8]u8, left: &[4]u8, top_left: u8, mode: Vp8BMode);
export fn vp8SimpleFilterEdge(p1: &mut u8, p0: &mut u8, q0: &mut u8, q1: &mut u8, limit: i32);
export class Vp8lHuffmanCode {
    max_bits: u5,
    symbols: &[]u16,
    lengths: &[]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn build(alloc: std.mem.Allocator, code_lengths: &[]u8): !Vp8lHuffmanCode;
    fn decodeSymbol(reader: &mut Vp8lBitReader): !u16;
}

export enum AnnotationType {
    Link,
    Text,
    FreeText,
    Square,
    Circle,
    Highlight,
    Underline,
    StrikeOut,
    Stamp,
    Ink
}

export class Annotation {
    page_number: usize,
    ann_type: AnnotationType,
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    url: &[]u8,
    target_page: usize?,
    target_top: f64?,
    title: &[]u8,
    contents: &[]u8,
    open: bool,
    color: Color?,
    border_width: f64,
    object_number: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AnnotationOptions {
    ann_type: AnnotationType,
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    url: &[]u8,
    target_page: usize?,
    target_top: f64?,
    title: &[]u8,
    contents: &[]u8,
    open: bool,
    color: Color?,
    border_width: f64,
}

export class AnnotationRegistry {
    items: std.ArrayListUnmanaged(Annotation),
    fn init(): AnnotationRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, page_number: usize, opts: AnnotationOptions): !usize;
    fn addUriLink(_: auto, alloc: std.mem.Allocator, page_number: usize, x: f64, y: f64, w: f64, h: f64, url: &[]u8): !usize;
    fn addPageLink(_: auto, alloc: std.mem.Allocator, page_number: usize, x: f64, y: f64, w: f64, h: f64, target_page: usize, target_top: f64?): !usize;
    fn count(): usize;
    fn countForPage(page_number: usize): usize;
}

export fn serializeAnnotationDict(alloc: std.mem.Allocator, ann: Annotation, page_height_pt: f64, scale_factor: f64, page_object_numbers: &[]u32): ![]u8;
export fn setBit(number: u32, bit_position: u5): u32;
export fn clearBit(number: u32, bit_position: u5): u32;
export fn getBit(number: u32, bit_position: u5): bool;
export fn getBitForPdf(number: u32, pdf_bit_position: u5): bool;
export fn setBitForPdf(number: u32, pdf_bit_position: u5): u32;
export fn clearBitForPdf(number: u32, pdf_bit_position: u5): u32;
export enum AcroFormFieldKind {
    TextField,
    PasswordField,
    CheckBox,
    RadioButton,
    ComboBox,
    ListBox,
    EditBox,
    PushButton
}

export enum AcroFormTextAlign {
    Left,
    Center,
    Right
}

export enum AcroFormCheckStyle {
    Check,
    Circle,
    Cross,
    Diamond,
    Square,
    Star
}

export class ChoiceOption {
    export_value: []u8,
    display_value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RadioButtonOption {
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    appearance_state: []u8,
    caption: []u8,
    checked: bool,
    object_number: u32,
    on_ap_obj_num: u32,
    off_ap_obj_num: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AcroFormField {
    kind: AcroFormFieldKind,
    page_number: usize,
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    field_name: []u8,
    value: []u8,
    default_value: []u8,
    caption: []u8,
    font_name: []u8,
    font_style: []u8,
    font_size: f64,
    color: Color,
    background_color: Color?,
    border_color: Color?,
    text_align: AcroFormTextAlign,
    max_length: u32,
    field_flags: u32,
    annot_flags: u32,
    check_style: AcroFormCheckStyle,
    checked: bool,
    options: std.ArrayListUnmanaged(ChoiceOption),
    radio_options: std.ArrayListUnmanaged(RadioButtonOption),
    object_number: u32,
    ap_normal_obj_num: u32,
    ap_off_obj_num: u32,
    fn initTextField(alloc: std.mem.Allocator, name: &[]u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField;
    fn initPasswordField(alloc: std.mem.Allocator, name: &[]u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField;
    fn initCheckBox(alloc: std.mem.Allocator, name: &[]u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField;
    fn initRadioButton(alloc: std.mem.Allocator, name: &[]u8): !AcroFormField;
    fn initComboBox(alloc: std.mem.Allocator, name: &[]u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField;
    fn initEditBox(alloc: std.mem.Allocator, name: &[]u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField;
    fn initListBox(alloc: std.mem.Allocator, name: &[]u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField;
    fn initPushButton(alloc: std.mem.Allocator, name: &[]u8, caption: &[]u8, x: f64, y: f64, w: f64, h: f64): !AcroFormField;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setValue(_: auto, alloc: std.mem.Allocator, val: &[]u8): !void;
    fn setDefaultValue(_: auto, alloc: std.mem.Allocator, val: &[]u8): !void;
    fn setReadOnly(_: auto, v: bool);
    fn isReadOnly(): bool;
    fn setRequired(_: auto, v: bool);
    fn isRequired(): bool;
    fn setMultiline(_: auto, v: bool);
    fn isMultiline(): bool;
    fn setMultiSelect(_: auto, v: bool);
    fn isMultiSelect(): bool;
    fn setDoNotSpellCheck(_: auto, v: bool);
    fn setDoNotScroll(_: auto, v: bool);
    fn setComb(_: auto, v: bool);
    fn setSort(_: auto, v: bool);
    fn addOption(_: auto, alloc: std.mem.Allocator, export_val: &[]u8, display_val: &[]u8): !void;
    fn addRadioOption(_: auto, alloc: std.mem.Allocator, x: f64, y: f64, w: f64, h: f64, appearance_state: &[]u8, checked: bool): !usize;
}

export fn buildCheckBoxAppearanceOn(alloc: std.mem.Allocator, w_pt: f64, h_pt: f64, style: AcroFormCheckStyle): ![]u8;
export fn buildCheckBoxAppearanceOff(alloc: std.mem.Allocator, w_pt: f64, h_pt: f64): ![]u8;
export fn buildPushButtonAppearance(alloc: std.mem.Allocator, w_pt: f64, h_pt: f64, caption: &[]u8): ![]u8;
export fn buildTextFieldAppearance(alloc: std.mem.Allocator, w_pt: f64, h_pt: f64, text: &[]u8, font_size_in: f64): ![]u8;
export class AcroFormRegistry {
    fields: std.ArrayListUnmanaged(AcroFormField),
    acroform_dict_obj_num: u32,
    need_appearances: bool,
    fn init(): AcroFormRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addField(_: auto, alloc: std.mem.Allocator, page_number: usize, field_in: AcroFormField): !usize;
    fn isEmpty(): bool;
    fn count(): usize;
    fn serializeFieldDict(alloc: std.mem.Allocator, field: AcroFormField, page_height_pt: f64, scale_factor: f64): ![]u8;
    fn serializeAcroFormDict(alloc: std.mem.Allocator): ![]u8;
}

export class OutlineItem {
    title: []u8,
    page_number: usize,
    parent: usize?,
    children: std.ArrayListUnmanaged(usize),
    object_number: u32,
    top_pt: f64?,
    closed: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Outline {
    items: std.ArrayListUnmanaged(OutlineItem),
    root_children: std.ArrayListUnmanaged(usize),
    root_object_number: u32,
    fn init(): Outline;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, parent: usize?, title: &[]u8, page_number: usize): !usize;
    fn isEmpty(): bool;
    fn count(): usize;
    fn countDescendants(idx: usize): usize;
    fn assignObjectNumbers(_: auto, start_obj_num: u32): u32;
    fn serializeRootDict(alloc: std.mem.Allocator): ![]u8;
    fn serializeItemDict(alloc: std.mem.Allocator, idx: usize, page_object_numbers: &[]u32, page_heights_pt: &[]f64): ![]u8;
}

export class ArabicFormEntry {
    base: u16,
    isolated: u16,
    final: u16,
    initial: u16,
    medial: u16,
    form_count: u8,
}

export class ArabicLigature2 {
    first: u16,
    second: u16,
    ligature: u16,
}

export fn lookupArabicForm(cp: u21): ArabicFormEntry?;
export fn isArabicLetter(cp: u21): bool;
export fn isArabicEndLetter(cp: u21): bool;
export fn isArabicAlfLetter(cp: u21): bool;
export fn isArabicDiacritic(cp: u21): bool;
export fn getCorrectArabicForm(cur: u21, before: u21, next: u21): i8;
export fn resolveArabicLigatures(alloc: std.mem.Allocator, cps: &[]u21): ![]u21;
export fn processArabic(alloc: std.mem.Allocator, utf8_text: &[]u8): ![]u8;
export enum BidiClass {
    L,
    R,
    AL,
    EN,
    AN,
    WS,
    ON
}

export fn classifyBidiChar(cp: u21): BidiClass;
export fn mirrorBidiChar(cp: u21): u21;
export class BidiOptions {
    is_input_rtl: bool,
    is_symmetric_swapping: bool,
}

export fn doBidiReorder(alloc: std.mem.Allocator, utf8_text: &[]u8, opts: BidiOptions): ![]u8;
export enum Uax9Type {
    L,
    R,
    AL,
    EN,
    ES,
    ET,
    AN,
    CS,
    NSM,
    BN,
    B,
    S,
    WS,
    ON
}

export class BidiRangeEntry {
    start: u21,
    end: u21,
    bidi_type: Uax9Type,
}

export class BidiMirrorPair {
    a: u21,
    b: u21,
}

export fn getUax9Type(cp: u21): Uax9Type;
export fn getUax9Mirror(cp: u21): u21;
export fn resolveUax9Levels(alloc: std.mem.Allocator, cps: &[]u21, base_rtl: bool): ![]u8;
export fn reorderUax9Visual(alloc: std.mem.Allocator, cps: &[]u21, base_rtl: bool, mirror: bool): ![]u21;
export class PdfPage {
    width_pt: f64,
    height_pt: f64,
    content: std.ArrayListUnmanaged(u8),
    page_object_number: u32,
    content_object_number: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn widthInUnit(scale_factor: f64): f64;
    fn heightInUnit(scale_factor: f64): f64;
}

export class VfsEntry {
    filename: []u8,
    content: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RegisteredGState {
    id: []u8,
    state: GState,
    object_number: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PdfObjectWriter {
    buf: std.ArrayListUnmanaged(u8),
    offsets: std.ArrayListUnmanaged(usize),
    object_count: u32,
    fn init(): PdfObjectWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeHeader(_: auto, alloc: std.mem.Allocator, version: PdfVersion): !void;
    fn beginObject(_: auto, alloc: std.mem.Allocator): !u32;
    fn beginFixedObject(_: auto, alloc: std.mem.Allocator, obj_num: u32): !void;
    fn writeRaw(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn endObject(_: auto, alloc: std.mem.Allocator): !void;
    fn writeXrefAndTrailer(_: auto, alloc: std.mem.Allocator, root_obj: u32, info_obj: u32, encrypt_obj: u32?, file_id_hex: &[]u8): !void;
}

export class JsPDF {
    alloc: std.mem.Allocator,
    pdf_version: PdfVersion,
    unit: Unit,
    orientation: Orientation,
    default_format: PageSizeSpec,
    scale_factor: f64,
    user_unit: f64,
    compress: bool,
    precision: u8,
    put_only_used_fonts: bool,
    line_height_factor: f64,
    r2l: bool,
    advanced_api_mode: bool,
    pages: std.ArrayListUnmanaged(PdfPage),
    current_page: usize,
    fonts: FontRegistry,
    graphics: GraphicsWriter,
    images: std.ArrayListUnmanaged(ImageResource),
    gstates: std.ArrayListUnmanaged(RegisteredGState),
    form_xobjects: std.ArrayListUnmanaged(FormXObject),
    annotations: AnnotationRegistry,
    acroform: AcroFormRegistry,
    outline: Outline,
    vfs: std.ArrayListUnmanaged(VfsEntry),
    properties: DocumentProperties,
    display_mode: DisplayMode,
    viewer_prefs: ViewerPreferences,
    language: []u8,
    creation_date: []u8,
    file_id: []u8,
    xmp_metadata: []u8,
    xmp_namespace_uri: []u8,
    javascript: []u8,
    auto_print_mode: []u8,
    security: PdfSecurity?,
    fn init(alloc: std.mem.Allocator, opts: JsPdfOptions): !JsPDF;
    fn initDefault(alloc: std.mem.Allocator): !JsPDF;
    fn deinit(_: auto);
    fn addPage(_: auto): !void;
    fn addPageWithSpec(_: auto, format: PageSizeSpec, orientation: Orientation): !void;
    fn insertPage(_: auto, before_page: usize): !void;
    fn movePage(_: auto, target_page: usize, before_page: usize): !void;
    fn deletePage(_: auto, target_page: usize): !void;
    fn setPage(_: auto, page_number: usize): !void;
    fn getNumberOfPages(): usize;
    fn getCurrentPageNumber(): usize;
    fn getPageWidth(): f64;
    fn getPageHeight(): f64;
    fn currentPageStream(_: auto): &mut std.ArrayListUnmanaged(u8);
    fn out(_: auto, raw: &[]u8): !void;
    fn setFont(_: auto, font_name: &[]u8, font_style: &[]u8): bool;
    fn setFontSize(_: auto, size_pt: f64);
    fn getFontSize(): f64;
    fn setLineHeightFactor(_: auto, factor: f64);
    fn getLineHeightFactor(): f64;
    fn getLineHeight(): f64;
    fn getStringUnitWidth(text_str: &[]u8): f64;
    fn getTextWidth(text_str: &[]u8): f64;
    fn splitTextToSize(text_str: &[]u8, max_width: f64): ![][]u8;
    fn setR2L(_: auto, value: bool);
    fn getR2L(): bool;
    fn text(_: auto, content: &[]u8, x: f64, y: f64, opts: TextOptions): !void;
    fn textSimple(_: auto, content: &[]u8, x: f64, y: f64): !void;
    fn lstext(_: auto, content: &[]u8, x: f64, y: f64, spacing: f64): !void;
    fn emitSingleTextLine(_: auto, text_line: &[]u8, x: f64, y: f64, opts: TextOptions): !void;
    fn setLineWidth(_: auto, width: f64): !void;
    fn setLineCap(_: auto, cap: LineCapStyle): !void;
    fn setLineJoin(_: auto, join: LineJoinStyle): !void;
    fn setLineMiterLimit(_: auto, limit: f64): !void;
    fn setLineDashPattern(_: auto, dash_array: &[]f64, dash_phase: f64): !void;
    fn setDrawColor(_: auto, color: Color): !void;
    fn setFillColor(_: auto, color: Color): !void;
    fn setTextColor(_: auto, color: Color);
    fn saveGraphicsState(_: auto): !void;
    fn restoreGraphicsState(_: auto): !void;
    fn setCurrentTransformationMatrix(_: auto, m: Matrix): !void;
    fn setGState(_: auto, gs: GState): !void;
    fn moveTo(_: auto, x: f64, y: f64): !void;
    fn lineTo(_: auto, x: f64, y: f64): !void;
    fn curveTo(_: auto, x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64): !void;
    fn close(_: auto): !void;
    fn stroke(_: auto): !void;
    fn fill(_: auto): !void;
    fn fillStroke(_: auto): !void;
    fn clip(_: auto): !void;
    fn discardPath(_: auto): !void;
    fn line(_: auto, x1: f64, y1: f64, x2: f64, y2: f64, style: PaintStyle): !void;
    fn lines(_: auto, segments: &[]&[]f64, x: f64, y: f64, scale_x: f64, scale_y: f64, style: PaintStyle, closed: bool): !void;
    fn rect(_: auto, x: f64, y: f64, w: f64, h: f64, style: PaintStyle): !void;
    fn roundedRect(_: auto, x: f64, y: f64, w: f64, h: f64, rx: f64, ry: f64, style: PaintStyle): !void;
    fn ellipse(_: auto, cx: f64, cy: f64, rx: f64, ry: f64, style: PaintStyle): !void;
    fn circle(_: auto, cx: f64, cy: f64, r: f64, style: PaintStyle): !void;
    fn triangle(_: auto, x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64, style: PaintStyle): !void;
    fn addImage(_: auto, raw_bytes: &[]u8, x: f64, y: f64, w: f64, h: f64, alias: &[]u8): !void;
    fn addImageDataUri(_: auto, data_uri: &[]u8, x: f64, y: f64, w: f64, h: f64, alias: &[]u8): !void;
    fn link(_: auto, x: f64, y: f64, w: f64, h: f64, url: &[]u8): !void;
    fn linkToPage(_: auto, x: f64, y: f64, w: f64, h: f64, target_page: usize, top: f64?): !void;
    fn textWithLink(_: auto, label: &[]u8, x: f64, y: f64, url: &[]u8): !f64;
    fn createAnnotation(_: auto, opts: AnnotationOptions): !usize;
    fn addField(_: auto, field: AcroFormField): !usize;
    fn addOutline(_: auto, parent: usize?, title: &[]u8, page_number: usize): !usize;
    fn setDocumentProperties(_: auto, props: DocumentProperties);
    fn setDisplayMode(_: auto, zoom: ZoomMode, zoom_percent: f64, layout: LayoutMode, page_mode: PageMode);
    fn setViewerPreferences(_: auto, prefs: ViewerPreferences);
    fn setLanguage(_: auto, lang_code: &[]u8): !void;
    fn setCreationDate(_: auto, pdf_date: &[]u8): !void;
    fn setFileId(_: auto, hex_id: &[]u8): !void;
    fn getFileId(): &[]u8;
    fn addMetadata(_: auto, metadata: &[]u8, namespace_uri: &[]u8): !void;
    fn addJS(_: auto, script: &[]u8): !void;
    fn autoPrint(_: auto, variant: &[]u8): !void;
    fn putTotalPages(_: auto, placeholder: &[]u8): !void;
    fn addFileToVFS(_: auto, filename: &[]u8, content: &[]u8): !void;
    fn getFileFromVFS(filename: &[]u8): (&[]u8)?;
    fn existsFileInVFS(filename: &[]u8): bool;
    fn output(_: auto, format: OutputFormat): ![]u8;
    fn buildPdfBytes(_: auto): ![]u8;
    fn writeInfoEntry(_: auto, writer: &mut PdfObjectWriter, key: &[]u8, val: &[]u8, obj_num: u32): !void;
    fn writeFormXObjectStream(_: auto, writer: &mut PdfObjectWriter, w_pt: f64, h_pt: f64, stream_data: &[]u8): !u32;
}

export class TableHeader {
    name: &[]u8,
    prompt: &[]u8,
    width: f64,
    align: TextAlign,
    padding: f64,
}

export class TableConfig {
    auto_size: bool,
    print_headers: bool,
    font_size: f64,
    padding: f64,
    margins_top: f64,
    margins_bottom: f64,
    margins_left: f64,
    margins_right: f64,
    header_background_color: Color,
    header_text_color: Color,
    row_background_color: Color?,
    alt_row_background_color: Color?,
    border_color: Color,
    border_width: f64,
    css_font_size_px_ratio: f64,
}

export class CellLayoutState {
    last_cell_x: f64,
    last_cell_y: f64,
    last_cell_w: f64,
    last_cell_h: f64,
    last_cell_ln: usize,
    table_x: f64,
    table_y: f64,
    margin_top: f64,
    margin_bottom: f64,
    margin_left: f64,
    margin_right: f64,
    padding: f64,
    font_size: f64,
    printing_header_row: bool,
    header_row_height: f64,
    header_bg: Color,
    header_fg: Color,
    border_color: Color,
    border_width: f64,
    headers: &[]TableHeader,
    fn init(): CellLayoutState;
    fn reset(_: auto);
    fn cellInitialize(_: auto, x: f64, y: f64, config: TableConfig);
    fn setTableHeaderRow(_: auto, headers: &[]TableHeader);
    fn cellAddPage(_: auto, doc: &mut JsPDF, col_widths: &[]f64, print_headers: bool): !void;
    fn printHeaderRow(_: auto, doc: &mut JsPDF, col_widths: &[]f64, line_number: usize): !void;
    fn cell(_: auto, doc: &mut JsPDF, x: f64, y: f64, w: f64, h: f64, txt: &[]u8, ln: usize, align: TextAlign): !void;
    fn renderCellBox(_: auto, doc: &mut JsPDF, x: f64, y: f64, w: f64, h: f64, txt: &[]u8, ln: usize, align: TextAlign, bg_color: Color?, text_color: Color): !void;
    fn calculateHeaderHeight(doc: &mut JsPDF, col_widths: &[]f64): f64;
    fn computeColumnWidths(alloc: std.mem.Allocator, doc: &mut JsPDF, headers: &[]TableHeader, rows: &[]&[]&[]u8, config: TableConfig): ![]f64;
    fn renderTable(_: auto, doc: &mut JsPDF, x: f64, y: f64, headers: &[]TableHeader, rows: &[]&[]&[]u8, config: TableConfig): !f64;
}

export fn renderTable(doc: &mut JsPDF, x: f64, y: f64, headers: &[]TableHeader, rows: &[]&[]&[]u8, config: TableConfig): !f64;
export class TextMetrics {
    width: f64,
}

export class Context2DState {
    fill_style: Color,
    stroke_style: Color,
    line_width: f64,
    line_cap: LineCapStyle,
    line_join: LineJoinStyle,
    miter_limit: f64,
    line_dash_offset: f64,
    global_alpha: f64,
    font_family: &[]u8,
    font_style: &[]u8,
    font_size_px: f64,
    text_align: TextAlign,
    text_baseline: TextBaseline,
    transform: Matrix,
}

export class Context2D {
    doc: &mut JsPDF,
    state: Context2DState,
    stack: std.ArrayListUnmanaged(Context2DState),
    path: std.ArrayListUnmanaged(PathOp),
    line_dash: std.ArrayListUnmanaged(f64),
    cur_x: f64,
    cur_y: f64,
    subpath_start_x: f64,
    subpath_start_y: f64,
    has_current_point: bool,
    auto_paging: bool,
    page_wrap_x_enabled: bool,
    page_wrap_y_enabled: bool,
    fn init(doc: &mut JsPDF): Context2D;
    fn deinit(_: auto);
    fn save(_: auto): !void;
    fn restore(_: auto): !void;
    fn setFillStyle(_: auto, css_color: &[]u8);
    fn setFillColor(_: auto, color: Color);
    fn setStrokeStyle(_: auto, css_color: &[]u8);
    fn setStrokeColor(_: auto, color: Color);
    fn setLineWidth(_: auto, width: f64);
    fn setLineCap(_: auto, cap: LineCapStyle);
    fn setLineJoin(_: auto, join: LineJoinStyle);
    fn setMiterLimit(_: auto, limit: f64);
    fn setGlobalAlpha(_: auto, alpha: f64);
    fn setFont(_: auto, css_font: &[]u8);
    fn setTextAlign(_: auto, align: TextAlign);
    fn setTextBaseline(_: auto, baseline: TextBaseline);
    fn setLineDash(_: auto, segments: &[]f64): !void;
    fn getLineDash(): &[]f64;
    fn setLineDashOffset(_: auto, offset: f64);
    fn translate(_: auto, tx: f64, ty: f64);
    fn rotate(_: auto, angle_rad: f64);
    fn scale(_: auto, sx: f64, sy: f64);
    fn transform(_: auto, a: f64, b: f64, c: f64, d: f64, e: f64, f: f64);
    fn setTransform(_: auto, a: f64, b: f64, c: f64, d: f64, e: f64, f: f64);
    fn resetTransform(_: auto);
    fn mapPoint(x: f64, y: f64): [2]f64;
    fn beginPath(_: auto);
    fn closePath(_: auto): !void;
    fn moveTo(_: auto, x: f64, y: f64): !void;
    fn lineTo(_: auto, x: f64, y: f64): !void;
    fn quadraticCurveTo(_: auto, cpx: f64, cpy: f64, x: f64, y: f64): !void;
    fn bezierCurveTo(_: auto, cp1x: f64, cp1y: f64, cp2x: f64, cp2y: f64, x: f64, y: f64): !void;
    fn arc(_: auto, x: f64, y: f64, r: f64, start_angle: f64, end_angle: f64, counterclockwise: bool): !void;
    fn ellipse(_: auto, cx: f64, cy: f64, rx: f64, ry: f64, rotation: f64, start_angle_in: f64, end_angle_in: f64, counterclockwise: bool): !void;
    fn arcTo(_: auto, x1: f64, y1: f64, x2: f64, y2: f64, radius: f64): !void;
    fn rect(_: auto, x: f64, y: f64, w: f64, h: f64): !void;
    fn applyStrokeState(_: auto): !void;
    fn applyFillState(_: auto): !void;
    fn stroke(_: auto): !void;
    fn fill(_: auto): !void;
    fn fillEvenOdd(_: auto): !void;
    fn clip(_: auto): !void;
    fn fillRect(_: auto, x: f64, y: f64, w: f64, h: f64): !void;
    fn strokeRect(_: auto, x: f64, y: f64, w: f64, h: f64): !void;
    fn clearRect(_: auto, x: f64, y: f64, w: f64, h: f64): !void;
    fn applyTextState(_: auto);
    fn fillText(_: auto, text_str: &[]u8, x: f64, y: f64, max_width: f64): !void;
    fn strokeText(_: auto, text_str: &[]u8, x: f64, y: f64, max_width: f64): !void;
    fn measureText(_: auto, text_str: &[]u8): TextMetrics;
    fn drawImage(_: auto, raw_bytes: &[]u8, x: f64, y: f64, w: f64, h: f64): !void;
}

export fn parseSvgPath(alloc: std.mem.Allocator, d_attr: &[]u8): ![]PathOp;
export fn renderSvgPath(doc: &mut JsPDF, d_attr: &[]u8, offset_x: f64, offset_y: f64, scale_x: f64, scale_y: f64, style: PaintStyle): !void;
export fn parseSvgTransform(transform_attr: &[]u8): Matrix;
export class HtmlRenderOptions {
    x: f64,
    y: f64,
    width: f64,
    base_font_size: f64,
    margin_bottom: f64,
    margin_top: f64,
    auto_paging: bool,
}

export fn decodeHtmlEntities(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn htmlToPdf(doc: &mut JsPDF, html: &[]u8, opts: HtmlRenderOptions): !f64;
export fn buildXmpMetadataPacket(alloc: std.mem.Allocator, metadata: &[]u8, namespace_uri: &[]u8): ![]u8;
export class PdfIndirectRef {
    obj_num: u32,
    gen_num: u16,
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class PdfDictEntry {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PdfDictBuilder {
    entries: std.ArrayListUnmanaged(PdfDictEntry),
    fn init(): PdfDictBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn putRaw(_: auto, alloc: std.mem.Allocator, key: &[]u8, raw_val: &[]u8): !void;
    fn putName(_: auto, alloc: std.mem.Allocator, key: &[]u8, name: &[]u8): !void;
    fn putString(_: auto, alloc: std.mem.Allocator, key: &[]u8, text: &[]u8): !void;
    fn putHexString(_: auto, alloc: std.mem.Allocator, key: &[]u8, bytes: &[]u8): !void;
    fn putInt(_: auto, alloc: std.mem.Allocator, key: &[]u8, num: i64): !void;
    fn putFloat(_: auto, alloc: std.mem.Allocator, key: &[]u8, num: f64): !void;
    fn putBool(_: auto, alloc: std.mem.Allocator, key: &[]u8, b: bool): !void;
    fn putRef(_: auto, alloc: std.mem.Allocator, key: &[]u8, iref: PdfIndirectRef): !void;
    fn serialize(alloc: std.mem.Allocator): ![]u8;
}

export class PdfArrayBuilder {
    items: std.ArrayListUnmanaged([]u8),
    fn init(): PdfArrayBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushRaw(_: auto, alloc: std.mem.Allocator, raw: &[]u8): !void;
    fn pushFloat(_: auto, alloc: std.mem.Allocator, num: f64): !void;
    fn pushInt(_: auto, alloc: std.mem.Allocator, num: i64): !void;
    fn pushRef(_: auto, alloc: std.mem.Allocator, iref: PdfIndirectRef): !void;
    fn serialize(alloc: std.mem.Allocator): ![]u8;
}

export class PdfValidationReport {
    is_valid: bool,
    version_major: u8,
    version_minor: u8,
    object_count: usize,
    page_count: usize,
    has_xref: bool,
    has_trailer: bool,
    has_eof: bool,
    has_catalog: bool,
    has_encrypt: bool,
    has_acroform: bool,
    has_outlines: bool,
    xref_offset: usize,
}

export fn validatePdfStructure(pdf_bytes: &[]u8): PdfValidationReport;
export enum PdfTokenKind {
    Number,
    Name,
    String,
    HexString,
    ArrayStart,
    ArrayEnd,
    DictStart,
    DictEnd,
    Operator
}

export class PdfToken {
    kind: PdfTokenKind,
    lexeme: &[]u8,
}

export class XrefEntry {
    object_number: u32,
    offset: usize,
    generation: u16,
    in_use: bool,
}

export fn tokenizePdfContentStream(alloc: std.mem.Allocator, stream: &[]u8): ![]PdfToken;
export fn extractTextFromContentStream(alloc: std.mem.Allocator, stream: &[]u8): ![]u8;
export fn parseXrefTable(alloc: std.mem.Allocator, pdf_bytes: &[]u8): ![]XrefEntry;
export fn extractIndirectObjectAt(pdf_bytes: &[]u8, offset: usize): (&[]u8)?;
export class TextDimensions {
    w: f64,
    h: f64,
}

export fn getTextDimensions(doc: &mut JsPDF, text_str: &[]u8, font_size_opt: f64?, max_width: f64): !TextDimensions;
export class RegisteredPattern {
    id: []u8,
    key: []u8,
    is_shading: bool,
    pdf_dict: []u8,
    object_number: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PatternRegistry {
    patterns: std.ArrayListUnmanaged(RegisteredPattern),
    fn init(): PatternRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addShadingPattern(_: auto, alloc: std.mem.Allocator, key: &[]u8, pattern: ShadingPattern): !&[]u8;
    fn addTilingPattern(_: auto, alloc: std.mem.Allocator, key: &[]u8, pattern: TilingPattern): !&[]u8;
    fn findByKey(key: &[]u8): (&[]u8)?;
    fn count(): usize;
}

export class FormXObjectRecorder {
    active: bool,
    bbox: [4]f64,
    matrix: Matrix,
    stream: std.ArrayListUnmanaged(u8),
    fn init(): FormXObjectRecorder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn begin(_: auto, x: f64, y: f64, w: f64, h: f64, matrix: Matrix);
    fn appendOp(_: auto, alloc: std.mem.Allocator, op: &[]u8): !void;
    fn finish(_: auto, alloc: std.mem.Allocator, id: &[]u8, key: &[]u8): !FormXObject;
}

export fn doFormObject(doc: &mut JsPDF, form_id: &[]u8, matrix: Matrix): !void;
export fn setFillPattern(doc: &mut JsPDF, pattern_id: &[]u8): !void;
export fn setStrokePattern(doc: &mut JsPDF, pattern_id: &[]u8): !void;
export fn buildAdvancedApiTransform(page_height_pt: f64, scale_factor: f64): Matrix;
export fn enterAdvancedApi(doc: &mut JsPDF): !void;
export fn exitAdvancedApi(doc: &mut JsPDF): !void;
export fn cubicBezierPoint(p0: Point2D, p1: Point2D, p2: Point2D, p3: Point2D, t: f64): Point2D;
export fn cubicBezierDerivative(p0: Point2D, p1: Point2D, p2: Point2D, p3: Point2D, t: f64): Point2D;
export fn quadraticBezierPoint(p0: Point2D, p1: Point2D, p2: Point2D, t: f64): Point2D;
export fn splitCubicBezier(p0: Point2D, p1: Point2D, p2: Point2D, p3: Point2D, t: f64): [2][4]Point2D;
export fn flattenCubicBezier(alloc: std.mem.Allocator, p0: Point2D, p1: Point2D, p2: Point2D, p3: Point2D, steps: usize): ![]Point2D;
export fn cubicBezierArcLength(p0: Point2D, p1: Point2D, p2: Point2D, p3: Point2D, steps: usize): f64;
export fn computePointsBoundingBox(pts: &[]Point2D): Rect2D;
export fn drawRegularPolygon(doc: &mut JsPDF, cx: f64, cy: f64, r: f64, sides: usize, start_angle_deg: f64, style: PaintStyle): !void;
export fn drawStar(doc: &mut JsPDF, cx: f64, cy: f64, outer_r: f64, inner_r: f64, points: usize, start_angle_deg: f64, style: PaintStyle): !void;
export fn drawArrow(doc: &mut JsPDF, x1: f64, y1: f64, x2: f64, y2: f64, head_len: f64, head_angle_deg: f64): !void;
export fn drawPieSlice(doc: &mut JsPDF, cx: f64, cy: f64, r: f64, start_deg: f64, end_deg: f64, style: PaintStyle): !void;
export fn drawWatermark(doc: &mut JsPDF, label: &[]u8, font_size: f64, angle_deg: f64, opacity: f64, color: Color): !void;
export fn drawGrid(doc: &mut JsPDF, x: f64, y: f64, w: f64, h: f64, step_x: f64, step_y: f64, color: Color): !void;
export fn drawMultiColumnText(doc: &mut JsPDF, content: &[]u8, x: f64, y: f64, total_width: f64, col_height: f64, num_columns: usize, gutter: f64): !usize;
export class Margins {
    top: f64,
    right: f64,
    bottom: f64,
    left: f64,
    fn uniform(m: f64): Margins;
    fn symmetric(vertical: f64, horizontal: f64): Margins;
}

export fn computeContentBox(doc: &mut JsPDF, margins: Margins): Rect2D;
export fn fitRectContain(src_w: f64, src_h: f64, bounds: Rect2D): Rect2D;
export fn centerRect(w: f64, h: f64, container: Rect2D): Rect2D;
export fn applyRunningHeader(doc: &mut JsPDF, template: &[]u8, y: f64, font_size: f64, align: TextAlign, color: Color): !void;
export fn applyRunningFooter(doc: &mut JsPDF, template: &[]u8, bottom_offset: f64, font_size: f64, align: TextAlign, color: Color): !void;
export fn drawBadge(doc: &mut JsPDF, x: f64, y: f64, label: &[]u8, bg_color: Color, fg_color: Color, pad_x: f64, pad_y: f64): !Rect2D;
export fn drawProgressBar(doc: &mut JsPDF, x: f64, y: f64, w: f64, h: f64, ratio_in: f64, track_color: Color, fill_color: Color): !void;
export class Code39Entry {
    ch: u8,
    pattern: &[9]u8,
}

export fn drawCode39Barcode(doc: &mut JsPDF, value: &[]u8, x: f64, y: f64, module_w: f64, height: f64): !f64;
