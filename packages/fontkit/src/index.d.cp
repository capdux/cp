// Type definitions for CP

export error FontkitError { InvalidFormat, UnexpectedEOF, UnsupportedVersion, UnsupportedTable, InvalidGlyphId, InvalidTable, DecompressionFailed, FontNotFound, OutOfMemory, InvalidBase64, InvalidTrie, InvalidCharString, InvalidVariation }

export fn tagToU32(tag: &[]u8): u32;
export fn u32ToTag(val: u32): [4]u8;
export fn tagEquals(tag: [4]u8, s: &[]u8): bool;
export fn binarySearchU32(arr: &[]u32, target: u32): i64;
export fn binarySearchU16(arr: &[]u16, target: u16): i64;
export fn rangeU32(allocator: std.mem.Allocator, start: u32, end: u32): ![]u32;
export fn decodeBase64(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn encodeBase64(allocator: std.mem.Allocator, data: &[]u8): ![]u8;
export class DecodeStream {
    buffer: &[]u8,
    pos: usize,
    fn init(buffer: &[]u8): DecodeStream;
    fn initAt(buffer: &[]u8, offset: usize): DecodeStream;
    fn remaining(): usize;
    fn seek(_: auto, pos: usize);
    fn skip(_: auto, n: usize);
    fn readU8(_: auto): !u8;
    fn readI8(_: auto): !i8;
    fn readU16(_: auto): !u16;
    fn readI16(_: auto): !i16;
    fn readU24(_: auto): !u32;
    fn readU32(_: auto): !u32;
    fn readI32(_: auto): !i32;
    fn readI64(_: auto): !i64;
    fn readFixed1616(_: auto): !f64;
    fn readF2Dot14(_: auto): !f64;
    fn readTag(_: auto): ![4]u8;
    fn readBytes(_: auto, len: usize): !&[]u8;
    fn readUIntBase128(_: auto): !u32;
    fn read255UInt16(_: auto): !u16;
}

export class EncodeStream {
    buf: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): EncodeStream;
    fn deinit(_: auto);
    fn len(): usize;
    fn writeU8(_: auto, v: u8): !void;
    fn writeI8(_: auto, v: i8): !void;
    fn writeU16(_: auto, v: u16): !void;
    fn writeI16(_: auto, v: i16): !void;
    fn writeU24(_: auto, v: u32): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeI32(_: auto, v: i32): !void;
    fn writeTag(_: auto, tag: [4]u8): !void;
    fn writeBytes(_: auto, data: &[]u8): !void;
    fn padTo4(_: auto): !void;
    fn toOwnedSlice(_: auto): ![]u8;
}

export fn computeTableChecksum(data: &[]u8): u32;
export fn utf8ToCodePoints(allocator: std.mem.Allocator, text: &[]u8): ![]u32;
export fn utf16beToUtf8(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn appendCodePointUtf8(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u32): !void;
export class DfaMatch {
    start: usize,
    end: usize,
    tag: &[]u8,
}

export class StateMachine {
    numStates: usize,
    numCols: usize,
    transitionFn: (usize, usize) => u16,
    acceptingFn: (usize) => bool,
    tagFn: (usize) => &[]u8,
    fn match(allocator: std.mem.Allocator, input: &[]u8): ![]DfaMatch;
}

export class UnicodeTrie {
    data: []u32,
    highStart: u32,
    errorValue: u32,
    allocator: std.mem.Allocator,
    fn fromCompressed(allocator: std.mem.Allocator, compressed: &[]u8): !UnicodeTrie;
    fn fromBase64(allocator: std.mem.Allocator, b64: &[]u8): !UnicodeTrie;
    fn deinit(_: auto);
    fn get(codePoint: u32): u32;
}

export fn getEncoding(platformID: u16, encodingID: u16, languageID: u16): &[]u8;
export fn isSingleByteEncoding(encoding: &[]u8): bool;
export fn getLanguageTag(platformID: u16, languageID: u16): &[]u8;
export fn decodeNameString(allocator: std.mem.Allocator, platformID: u16, encodingID: u16, languageID: u16, raw: &[]u8): ![]u8;
export fn getStandardGlyphName(idx: usize): &[]u8;
export fn getCffStandardString(sid: usize): (&[]u8)?;
export class BBox {
    minX: f64,
    minY: f64,
    maxX: f64,
    maxY: f64,
    fn empty(): BBox;
    fn init(minX: f64, minY: f64, maxX: f64, maxY: f64): BBox;
    fn width(): f64;
    fn height(): f64;
    fn isEmpty(): bool;
    fn addPoint(_: auto, x: f64, y: f64);
    fn merge(_: auto, other: BBox);
    fn copy(): BBox;
}

export class Point {
    onCurve: bool,
    endContour: bool,
    x: f64,
    y: f64,
    fn init(onCurve: bool, endContour: bool, x: f64, y: f64): Point;
    fn copy(): Point;
}

export enum PathCommandKind {
    MoveTo,
    LineTo,
    QuadraticCurveTo,
    BezierCurveTo,
    ClosePath
}

export class PathCommand {
    kind: PathCommandKind,
    args: [6]f64,
    argCount: u8,
    fn moveTo(x: f64, y: f64): PathCommand;
    fn lineTo(x: f64, y: f64): PathCommand;
    fn quadraticCurveTo(cpx: f64, cpy: f64, x: f64, y: f64): PathCommand;
    fn bezierCurveTo(cp1x: f64, cp1y: f64, cp2x: f64, cp2y: f64, x: f64, y: f64): PathCommand;
    fn closePath(): PathCommand;
}

export class Path {
    commands: std.ArrayListUnmanaged(PathCommand),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Path;
    fn deinit(_: auto);
    fn moveTo(_: auto, x: f64, y: f64): !void;
    fn lineTo(_: auto, x: f64, y: f64): !void;
    fn quadraticCurveTo(_: auto, cpx: f64, cpy: f64, x: f64, y: f64): !void;
    fn bezierCurveTo(_: auto, cp1x: f64, cp1y: f64, cp2x: f64, cp2y: f64, x: f64, y: f64): !void;
    fn closePath(_: auto): !void;
    fn cbox(): BBox;
    fn bbox(): BBox;
    fn transform(allocator: std.mem.Allocator, m0: f64, m1: f64, m2: f64, m3: f64, m4: f64, m5: f64): !Path;
    fn translate(allocator: std.mem.Allocator, x: f64, y: f64): !Path;
    fn rotate(allocator: std.mem.Allocator, angle: f64): !Path;
    fn scale(allocator: std.mem.Allocator, scaleX: f64, scaleY: f64): !Path;
    fn toSVG(allocator: std.mem.Allocator): ![]u8;
}

export class TableEntry {
    tag: [4]u8,
    checkSum: u32,
    offset: u32,
    length: u32,
}

export class Directory {
    tag: [4]u8,
    numTables: u16,
    searchRange: u16,
    entrySelector: u16,
    rangeShift: u16,
    tables: []TableEntry,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, buffer: &[]u8, baseOffset: usize): !Directory;
    fn deinit(_: auto);
    fn findTable(name: &[]u8): TableEntry?;
    fn tableBytes(buffer: &[]u8, name: &[]u8): (&[]u8)?;
}

export class HeadTable {
    version: i32,
    revision: i32,
    checkSumAdjustment: u32,
    magicNumber: u32,
    flags: u16,
    unitsPerEm: u16,
    created: i64,
    modified: i64,
    xMin: i16,
    yMin: i16,
    xMax: i16,
    yMax: i16,
    macStyle: u16,
    lowestRecPPEM: u16,
    fontDirectionHint: i16,
    indexToLocFormat: i16,
    glyphDataFormat: i16,
    fn parse(data: &[]u8): !HeadTable;
}

export class HheaTable {
    version: i32,
    ascent: i16,
    descent: i16,
    lineGap: i16,
    advanceWidthMax: u16,
    minLeftSideBearing: i16,
    minRightSideBearing: i16,
    xMaxExtent: i16,
    caretSlopeRise: i16,
    caretSlopeRun: i16,
    caretOffset: i16,
    metricDataFormat: i16,
    numberOfMetrics: u16,
    fn parse(data: &[]u8): !HheaTable;
}

export class MaxpTable {
    version: i32,
    numGlyphs: u16,
    maxPoints: u16,
    maxContours: u16,
    maxComponentPoints: u16,
    maxComponentContours: u16,
    maxZones: u16,
    maxTwilightPoints: u16,
    maxStorage: u16,
    maxFunctionDefs: u16,
    maxInstructionDefs: u16,
    maxStackElements: u16,
    maxSizeOfInstructions: u16,
    maxComponentElements: u16,
    maxComponentDepth: u16,
    fn parse(data: &[]u8): !MaxpTable;
}

export class HmtxEntry {
    advance: u16,
    bearing: i16,
}

export class HmtxTable {
    metrics: []HmtxEntry,
    bearings: []i16,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8, numberOfMetrics: u16, numGlyphs: u16): !HmtxTable;
    fn deinit(_: auto);
    fn getAdvanceWidth(glyphId: u16): u16;
    fn getLeftSideBearing(glyphId: u16): i16;
}

export class VheaTable {
    version: i32,
    ascent: i16,
    descent: i16,
    lineGap: i16,
    advanceHeightMax: i16,
    minTopSideBearing: i16,
    minBottomSideBearing: i16,
    yMaxExtent: i16,
    caretSlopeRise: i16,
    caretSlopeRun: i16,
    caretOffset: i16,
    metricDataFormat: i16,
    numberOfMetrics: u16,
    fn parse(data: &[]u8): !VheaTable;
}

export class OS2Table {
    version: u16,
    xAvgCharWidth: i16,
    usWeightClass: u16,
    usWidthClass: u16,
    fsType: u16,
    ySubscriptXSize: i16,
    ySubscriptYSize: i16,
    ySubscriptXOffset: i16,
    ySubscriptYOffset: i16,
    ySuperscriptXSize: i16,
    ySuperscriptYSize: i16,
    ySuperscriptXOffset: i16,
    ySuperscriptYOffset: i16,
    yStrikeoutSize: i16,
    yStrikeoutPosition: i16,
    sFamilyClass: i16,
    panose: [10]u8,
    ulCharRange: [4]u32,
    vendorID: [4]u8,
    fsSelection: u16,
    fsFirstCharIndex: u16,
    fsLastCharIndex: u16,
    typoAscender: i16,
    typoDescender: i16,
    typoLineGap: i16,
    winAscent: u16,
    winDescent: u16,
    xHeight: i16,
    capHeight: i16,
    defaultChar: u16,
    breakChar: u16,
    maxContent: u16,
    fn parse(data: &[]u8): !OS2Table;
}

export class NameRecord {
    platformID: u16,
    encodingID: u16,
    languageID: u16,
    nameID: u16,
    text: []u8,
    language: &[]u8,
}

export class NameTable {
    format: u16,
    records: []NameRecord,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !NameTable;
    fn deinit(_: auto);
    fn getName(nameID: u16, preferredLang: &[]u8): (&[]u8)?;
}

export class PostTable {
    version: i32,
    italicAngle: f64,
    underlinePosition: i16,
    underlineThickness: i16,
    isFixedPitch: u32,
    minMemType42: u32,
    maxMemType42: u32,
    minMemType1: u32,
    maxMemType1: u32,
    glyphNameIndex: []u16,
    names: [][]u8,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !PostTable;
    fn deinit(_: auto);
    fn getGlyphName(glyphId: u16): (&[]u8)?;
}

export class LocaTable {
    offsets: []u32,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8, indexToLocFormat: i16, numGlyphs: u16): !LocaTable;
    fn deinit(_: auto);
}

export class CmapSubtableHeader {
    platformID: u16,
    encodingID: u16,
    offset: u32,
    format: u16,
}

export class CmapTable {
    version: u16,
    numSubtables: u16,
    subtables: []CmapSubtableHeader,
    rawData: &[]u8,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !CmapTable;
    fn deinit(_: auto);
}

export class KernPair {
    left: u16,
    right: u16,
    value: i16,
}

export class KernSubtableData {
    format: u8,
    horizontal: bool,
    crossStream: bool,
    override: bool,
    pairs: []KernPair,
}

export class KernTable {
    version: u16,
    subtables: []KernSubtableData,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !KernTable;
    fn deinit(_: auto);
}

export class ColorRGBA {
    blue: u8,
    green: u8,
    red: u8,
    alpha: u8,
}

export class CpalTable {
    version: u16,
    numPaletteEntries: u16,
    colorRecords: []ColorRGBA,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !CpalTable;
    fn deinit(_: auto);
}

export class BaseGlyphRecord {
    gid: u16,
    firstLayerIndex: u16,
    numLayers: u16,
}

export class LayerRecord {
    gid: u16,
    paletteIndex: u16,
}

export class ColrTable {
    version: u16,
    baseGlyphRecords: []BaseGlyphRecord,
    layerRecords: []LayerRecord,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !ColrTable;
    fn deinit(_: auto);
}

export class GaspRange {
    rangeMaxPPEM: u16,
    rangeGaspBehavior: u16,
}

export class GaspTable {
    version: u16,
    ranges: []GaspRange,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !GaspTable;
    fn deinit(_: auto);
}

export class CoverageRange {
    start: u16,
    end: u16,
    startCoverageIndex: u16,
}

export class Coverage {
    format: u16,
    glyphs: []u16,
    ranges: []CoverageRange,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8, offset: usize): !Coverage;
    fn deinit(_: auto);
    fn getIndex(gid: u16): i32;
}

export class ClassRange {
    start: u16,
    end: u16,
    classVal: u16,
}

export class ClassDef {
    format: u16,
    startGlyph: u16,
    classValues: []u16,
    ranges: []ClassRange,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8, offset: usize): !ClassDef;
    fn deinit(_: auto);
    fn getClass(gid: u16): u16;
}

export class GDEFTable {
    majorVersion: u16,
    minorVersion: u16,
    glyphClassDef: ClassDef?,
    markAttachClassDef: ClassDef?,
    rawData: &[]u8,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !GDEFTable;
    fn deinit(_: auto);
    fn getGlyphClass(gid: u16): u16;
    fn getMarkAttachClass(gid: u16): u16;
}

export class LangSysRecord {
    tag: [4]u8,
    reqFeatureIndex: u16,
    featureIndices: []u16,
}

export class ScriptRecord {
    tag: [4]u8,
    defaultLangSys: LangSysRecord?,
    langSysRecords: []LangSysRecord,
}

export class FeatureRecord {
    tag: [4]u8,
    lookupListIndices: []u16,
}

export class LookupHeader {
    lookupType: u16,
    flags: u16,
    subtableOffsets: []usize,
    markFilteringSet: u16,
}

export class OTLayoutTable {
    majorVersion: u16,
    minorVersion: u16,
    scripts: []ScriptRecord,
    features: []FeatureRecord,
    lookups: []LookupHeader,
    rawData: &[]u8,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !OTLayoutTable;
    fn deinit(_: auto);
    fn findScript(tag: &[]u8): ScriptRecord?;
}

export class VariationAxis {
    axisTag: [4]u8,
    minValue: f64,
    defaultValue: f64,
    maxValue: f64,
    flags: u16,
    nameID: u16,
}

export class VariationInstance {
    nameID: u16,
    flags: u16,
    coord: []f64,
    postscriptNameID: u16,
}

export class FvarTable {
    majorVersion: u16,
    minorVersion: u16,
    axes: []VariationAxis,
    instances: []VariationInstance,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !FvarTable;
    fn deinit(_: auto);
}

export class AxisValueMap {
    fromCoordinate: f64,
    toCoordinate: f64,
}

export class SegmentMap {
    maps: []AxisValueMap,
}

export class AvarTable {
    majorVersion: u16,
    minorVersion: u16,
    segments: []SegmentMap,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !AvarTable;
    fn deinit(_: auto);
    fn mapCoordinate(axisIdx: usize, value: f64): f64;
}

export class GvarTable {
    version: u32,
    axisCount: u16,
    globalCoordCount: u16,
    globalCoordsOffset: u32,
    glyphCount: u16,
    flags: u16,
    offsetToData: u32,
    offsets: []u32,
    rawData: &[]u8,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !GvarTable;
    fn deinit(_: auto);
}

export class HvarTable {
    majorVersion: u16,
    minorVersion: u16,
    itemVariationStoreOffset: u32,
    advanceWidthMappingOffset: u32,
    lsbMappingOffset: u32,
    rsbMappingOffset: u32,
    rawData: &[]u8,
    fn parse(data: &[]u8): !HvarTable;
}

export class AATFeatureSetting {
    setting: u16,
    nameIndex: i16,
}

export class AATFeatureName {
    feature: u16,
    nSettings: u16,
    settingTableOffset: u32,
    featureFlags: u16,
    nameIndex: i16,
    settings: []AATFeatureSetting,
}

export class FeatTable {
    version: i32,
    featureNames: []AATFeatureName,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !FeatTable;
    fn deinit(_: auto);
}

export class MorxFeatureEntry {
    featureType: u16,
    featureSetting: u16,
    enableFlags: u32,
    disableFlags: u32,
}

export class MorxSubtableHeader {
    length: u32,
    coverage: u32,
    subFeatureFlags: u32,
    subtableType: u8,
    dataOffset: usize,
}

export class MorxChain {
    defaultFlags: u32,
    chainLength: u32,
    features: []MorxFeatureEntry,
    subtables: []MorxSubtableHeader,
}

export class MorxTable {
    version: u16,
    chains: []MorxChain,
    rawData: &[]u8,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !MorxTable;
    fn deinit(_: auto);
}

export class AATFeaturePair {
    otTag: &[]u8,
    featureType: u16,
    onSetting: u16,
    offSetting: u16,
}

export fn mapOTToAAT(otTag: &[]u8, enabled: bool): AATFeaturePair?;
export fn mapAATToOT(featureType: u16, featureSetting: u16): (&[]u8)?;
export class AATLookupTable {
    rawData: &[]u8,
    offset: usize,
    fn init(rawData: &[]u8, offset: usize): AATLookupTable;
    fn lookup(glyph: u16): u16?;
}

export class CFFIndex {
    count: usize,
    offSize: u8,
    offsets: []u32,
    dataStart: usize,
    endOffset: usize,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8, offset: usize, isCFF2: bool): !CFFIndex;
    fn deinit(_: auto);
    fn getItem(data: &[]u8, index: usize): (&[]u8)?;
}

export fn decodeCFFOperand(s: &mut DecodeStream, b0: u8): !f64;
export class CFFTopDict {
    version: u32,
    notice: u32,
    fullName: u32,
    familyName: u32,
    weight: u32,
    isFixedPitch: bool,
    italicAngle: f64,
    underlinePosition: f64,
    underlineThickness: f64,
    fontBBox: [4]f64,
    fontMatrix: [6]f64,
    charsetOffset: usize,
    encodingOffset: usize,
    charStringsOffset: usize,
    privateSize: usize,
    privateOffset: usize,
    fdArrayOffset: usize,
    fdSelectOffset: usize,
    vstoreOffset: usize,
    isCIDFont: bool,
    fn defaults(): CFFTopDict;
    fn parse(data: &[]u8): !CFFTopDict;
}

export class CFFPrivateDict {
    defaultWidthX: f64,
    nominalWidthX: f64,
    subrsOffset: usize,
    fn defaults(): CFFPrivateDict;
    fn parse(data: &[]u8): !CFFPrivateDict;
}

export class CFFFont {
    majorVersion: u8,
    minorVersion: u8,
    hdrSize: u8,
    isCFF2: bool,
    rawData: &[]u8,
    nameIndex: CFFIndex,
    topDictIndex: CFFIndex,
    stringIndex: CFFIndex,
    globalSubrIndex: CFFIndex,
    charStringsIndex: CFFIndex,
    localSubrIndex: CFFIndex,
    topDict: CFFTopDict,
    privateDict: CFFPrivateDict,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, data: &[]u8): !CFFFont;
    fn deinit(_: auto);
    fn getString(sid: usize): (&[]u8)?;
    fn getCharString(gid: usize): (&[]u8)?;
    fn nGlyphs(): usize;
    fn subrBias(count: usize, isCFF2: bool): i32;
    fn getCharsetName(gid: usize): (&[]u8)?;
    fn getEncodingGlyph(code: usize): u16;
}

export class GlyphMetrics {
    advanceWidth: f64,
    advanceHeight: f64,
    leftBearing: f64,
    topBearing: f64,
}

export class Glyph {
    id: u16,
    codePoints: &[]u32,
    advanceWidth: f64,
    leftBearing: f64,
    bbox: BBox,
    name: &[]u8,
    isMark: bool,
    isLigature: bool,
    fn init(id: u16, advanceWidth: f64, leftBearing: f64, name: &[]u8): Glyph;
}

export class TTFGlyphData {
    numberOfContours: i16,
    xMin: i16,
    yMin: i16,
    xMax: i16,
    yMax: i16,
    points: []Point,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn bbox(): BBox;
}

export fn decodeTTFGlyph(allocator: std.mem.Allocator, glyfData: &[]u8, locaOffsets: &[]u32, gid: u16, depth: u8): !TTFGlyphData;
export fn ttfPointsToPath(allocator: std.mem.Allocator, points: &[]Point): !Path;
export fn decodeCFFCharString(allocator: std.mem.Allocator, cff: &CFFFont, gid: usize): !Path;
export class ColorLayer {
    gid: u16,
    color: ColorRGBA,
}

export fn resolveColrLayers(allocator: std.mem.Allocator, colr: &ColrTable, cpal: &CpalTable, gid: u16): ![]ColorLayer;
export class GlyphVariationProcessor {
    normalizedCoords: []f64,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, fvar: &FvarTable, avar: (&AvarTable)?, userCoords: &[]f64): !GlyphVariationProcessor;
    fn deinit(_: auto);
    fn tupleFactor(peak: &[]f64, start: &[]f64, end: &[]f64): f64;
}

export class CmapProcessor {
    cmap: &CmapTable,
    selectedSubtable: CmapSubtableHeader?,
    uvsSubtable: CmapSubtableHeader?,
    fn init(cmap: &CmapTable): CmapProcessor;
    fn lookup(codePoint: u32, variationSelector: u32): u16;
    fn lookupFormat0(offset: usize, codePoint: u32): u16;
    fn lookupFormat4(offset: usize, codePoint: u32): u16;
    fn lookupFormat6(offset: usize, codePoint: u32): u16;
    fn lookupFormat10(offset: usize, codePoint: u32): u16;
    fn lookupFormat12(offset: usize, codePoint: u32, isFormat13: bool): u16;
    fn lookupFormat14(offset: usize, codePoint: u32, variationSelector: u32): u16?;
    fn getCharacterSet(allocator: std.mem.Allocator): ![]u32;
}

export class KernProcessor {
    kern: &KernTable,
    fn init(kern: &KernTable): KernProcessor;
    fn getKerning(left: u16, right: u16): i32;
}

export class GlyphPosition {
    xAdvance: i32,
    yAdvance: i32,
    xOffset: i32,
    yOffset: i32,
    fn init(xAdvance: i32, yAdvance: i32, xOffset: i32, yOffset: i32): GlyphPosition;
}

export class GlyphInfo {
    id: u16,
    codePoint: u32,
    cluster: u32,
    mask: u32,
    shaperCategory: u16,
    shaperPosition: u16,
    syllableIndex: u16,
    syllableType: u8,
    substituted: bool,
    isLigated: bool,
    isMultiplied: bool,
    ligatureID: u16,
    ligatureComponent: u16,
    isMark: bool,
    isBase: bool,
    isLigature: bool,
    markAttachmentType: u16,
    fn init(id: u16, codePoint: u32, cluster: u32): GlyphInfo;
    fn applyGDEF(_: auto, gdef: &GDEFTable);
}

export class GlyphRun {
    glyphs: []GlyphInfo,
    positions: []GlyphPosition,
    script: &[]u8,
    language: &[]u8,
    direction: &[]u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn advanceWidth(): i32;
    fn advanceHeight(): i32;
}

export class ShapingPlan {
    script: &[]u8,
    direction: &[]u8,
    globalFeatures: std.ArrayListUnmanaged([]const u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, script: &[]u8, direction: &[]u8): ShapingPlan;
    fn deinit(_: auto);
    fn addFeature(_: auto, tag: &[]u8): !void;
    fn addFeatures(_: auto, tags: &[]&[]u8): !void;
    fn hasFeature(tag: &[]u8): bool;
}

export class GSUBProcessor {
    table: &OTLayoutTable,
    gdef: (&GDEFTable)?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, table: &OTLayoutTable, gdef: (&GDEFTable)?): GSUBProcessor;
    fn applyFeatures(_: auto, glyphs: &mut std.ArrayListUnmanaged(GlyphInfo), plan: &ShapingPlan): !void;
    fn applyLookup(_: auto, glyphs: &mut std.ArrayListUnmanaged(GlyphInfo), lookupIndex: usize): !void;
    fn applySingleSubst(_: auto, glyphs: &mut std.ArrayListUnmanaged(GlyphInfo), pos: usize, subOff: usize): !bool;
    fn applyMultipleSubst(_: auto, glyphs: &mut std.ArrayListUnmanaged(GlyphInfo), pos: usize, subOff: usize): !bool;
    fn applyAlternateSubst(_: auto, glyphs: &mut std.ArrayListUnmanaged(GlyphInfo), pos: usize, subOff: usize): !bool;
    fn applyLigatureSubst(_: auto, glyphs: &mut std.ArrayListUnmanaged(GlyphInfo), pos: usize, subOff: usize): !bool;
}

export class GPOSProcessor {
    table: &OTLayoutTable,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, table: &OTLayoutTable): GPOSProcessor;
    fn applyFeatures(_: auto, glyphs: &[]GlyphInfo, positions: []GlyphPosition, plan: &ShapingPlan): !void;
    fn applyLookup(_: auto, glyphs: &[]GlyphInfo, positions: []GlyphPosition, lookupIndex: usize): !void;
    fn applyValueRecord(s: &mut DecodeStream, valueFormat: u16, pos: &mut GlyphPosition): !void;
    fn valueRecordSize(valueFormat: u16): usize;
    fn applySinglePos(_: auto, glyphs: &[]GlyphInfo, positions: []GlyphPosition, idx: usize, subOff: usize): !bool;
    fn applyPairPos(_: auto, glyphs: &[]GlyphInfo, positions: []GlyphPosition, idx: usize, subOff: usize): !bool;
}

export enum ShaperKind {
    Default,
    Arabic,
    Hebrew,
    Hangul,
    Thai,
    Myanmar,
    Indic,
    Universal
}

export fn isRtlScript(script: &[]u8): bool;
export fn directionForScript(script: &[]u8): &[]u8;
export fn scriptForCodePoint(cp: u32): &[]u8;
export fn scriptForCodePoints(codePoints: &[]u32): &[]u8;
export fn chooseShaper(script: &[]u8): ShaperKind;
export class DefaultShaper {
    fn planFeatures(plan: &mut ShapingPlan): !void;
    fn isZeroMarkWidth(cp: u32): bool;
}

export class ArabicStateEntry {
    prevAction: u8,
    curAction: u8,
    nextState: usize,
}

export fn getArabicJoiningClass(cp: u32): usize;
export fn arabicActionFeature(action: u8): &[]u8;
export class ArabicShaper {
    fn planFeatures(plan: &mut ShapingPlan): !void;
    fn assignJoiningForms(glyphs: &mut []GlyphInfo);
}

export fn composeHebrewPair(a: u32, b: u32): u32?;
export fn isHebrewPatahOrQamats(cp: u32): bool;
export fn isHebrewShevaOrHiriq(cp: u32): bool;
export fn isHebrewMetegOrBelow(cp: u32): bool;
export class HebrewShaper {
    fn planFeatures(plan: &mut ShapingPlan): !void;
    fn reorderMarks(glyphs: &mut []GlyphInfo);
}

export fn getHangulType(code: u32): usize;
export class HangulDecomposed {
    l: u32,
    v: u32,
    t: u32,
    hasT: bool,
}

export fn decomposeHangulSyllable(code: u32): HangulDecomposed?;
export fn composeHangulSyllable(l: u32, v: u32, t: u32): u32?;
export class HangulShaper {
    fn planFeatures(plan: &mut ShapingPlan): !void;
    fn reorderToneMarks(glyphs: &mut []GlyphInfo);
}

export fn isThaiSaraAm(u: u32): bool;
export fn nikhahitFromSaraAm(u: u32): u32;
export fn saraAaFromSaraAm(u: u32): u32;
export fn isThaiAboveBaseMark(u: u32): bool;
export fn getThaiConsonantType(u: u32): usize;
export fn thaiPuaMap(u: u32, action: u8): u32;
export class ThaiShaper {
    fn planFeatures(plan: &mut ShapingPlan): !void;
    fn preprocess(allocator: std.mem.Allocator, glyphs: &mut std.ArrayListUnmanaged(GlyphInfo)): !void;
}

export class IndicConfig {
    script: &[]u8,
    hasOldSpec: bool,
    virama: u32,
    rephPos: u8,
    rephMode: u8,
}

export fn getIndicConfig(script: &[]u8): IndicConfig;
export class IndicShaper {
    fn stateMachine(): StateMachine;
    fn loadTrie(allocator: std.mem.Allocator): !UnicodeTrie;
    fn planFeatures(plan: &mut ShapingPlan): !void;
    fn matchSyllables(allocator: std.mem.Allocator, categories: &[]u8): ![]DfaMatch;
    fn setupSyllables(allocator: std.mem.Allocator, glyphs: &mut []GlyphInfo): !void;
}

export fn lookupMyanmarCategory(cp: u32): u8;
export class MyanmarShaper {
    fn stateMachine(): StateMachine;
    fn planFeatures(plan: &mut ShapingPlan): !void;
    fn matchSyllables(allocator: std.mem.Allocator, categories: &[]u8): ![]DfaMatch;
    fn setupSyllables(allocator: std.mem.Allocator, glyphs: &mut []GlyphInfo): !void;
}

export class UniversalShaper {
    fn stateMachine(): StateMachine;
    fn planFeatures(plan: &mut ShapingPlan): !void;
    fn matchSyllables(allocator: std.mem.Allocator, categories: &[]u8): ![]DfaMatch;
    fn categoryName(catIdx: usize): &[]u8;
    fn hasDecomposition(cp: u32): bool;
}

export fn setDefaultLanguage(lang: &[]u8);
export class TTFFont {
    buffer: &[]u8,
    directory: Directory,
    head: HeadTable,
    hhea: HheaTable,
    maxp: MaxpTable,
    hmtx: HmtxTable?,
    vhea: VheaTable?,
    os2: OS2Table?,
    name: NameTable?,
    post: PostTable?,
    loca: LocaTable?,
    cmap: CmapTable?,
    kern: KernTable?,
    gdef: GDEFTable?,
    gsub: OTLayoutTable?,
    gpos: OTLayoutTable?,
    fvar: FvarTable?,
    avar: AvarTable?,
    gvar: GvarTable?,
    hvar: HvarTable?,
    feat: FeatTable?,
    morx: MorxTable?,
    colr: ColrTable?,
    cpal: CpalTable?,
    gasp: GaspTable?,
    cff: CFFFont?,
    glyfBytes: (&[]u8)?,
    variationCoords: []f64,
    allocator: std.mem.Allocator,
    fn probe(buffer: &[]u8): bool;
    fn parse(allocator: std.mem.Allocator, buffer: &[]u8): !TTFFont;
    fn parseAt(allocator: std.mem.Allocator, buffer: &[]u8, offset: usize): !TTFFont;
    fn deinit(_: auto);
    fn getName(nameID: u16): (&[]u8)?;
    fn copyright(): (&[]u8)?;
    fn familyName(): (&[]u8)?;
    fn subfamilyName(): (&[]u8)?;
    fn fullName(): (&[]u8)?;
    fn version(): (&[]u8)?;
    fn postscriptName(): (&[]u8)?;
    fn unitsPerEm(): u16;
    fn ascent(): i16;
    fn descent(): i16;
    fn lineGap(): i16;
    fn numGlyphs(): u16;
    fn bbox(): BBox;
    fn italicAngle(): f64;
    fn xHeight(): i16;
    fn capHeight(): i16;
    fn glyphIdForCodePoint(codePoint: u32): u16;
    fn hasGlyphForCodePoint(codePoint: u32): bool;
    fn characterSet(allocator: std.mem.Allocator): ![]u32;
    fn getAdvanceWidth(gid: u16): u16;
    fn getLeftSideBearing(gid: u16): i16;
    fn getGlyphName(gid: u16): &[]u8;
    fn getGlyph(gid: u16): Glyph;
    fn getGlyphPath(allocator: std.mem.Allocator, gid: u16): !Path;
    fn layout(allocator: std.mem.Allocator, text: &[]u8, userFeatures: &[]&[]u8): !GlyphRun;
    fn normalizeVariationCoords(allocator: std.mem.Allocator, userCoords: &[]f64): !GlyphVariationProcessor;
}

export class SerializedTable {
    tag: [4]u8,
    data: []u8,
}

export class TTFGlyphEncoder {
    fn encodeSimpleGlyph(allocator: std.mem.Allocator, xMin: i16, yMin: i16, xMax: i16, yMax: i16, points: &[]Point): ![]u8;
}

export class TTFSubset {
    font: &TTFFont,
    glyphs: std.ArrayListUnmanaged(u16),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, font: &TTFFont): !TTFSubset;
    fn deinit(_: auto);
    fn includeGlyph(_: auto, origGid: u16): !u16;
    fn encode(_: auto): ![]u8;
}

export fn assembleSfnt(allocator: std.mem.Allocator, sfntVersion: [4]u8, tables: &[]SerializedTable): ![]u8;
export class CFFSubset {
    font: &TTFFont,
    glyphs: std.ArrayListUnmanaged(u16),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, font: &TTFFont): !CFFSubset;
    fn deinit(_: auto);
    fn includeGlyph(_: auto, origGid: u16): !u16;
    fn glyphCount(): usize;
}

export enum FontFormatKind {
    Unknown,
    TTF,
    TTC,
    WOFF,
    WOFF2,
    DFont
}

export fn detectFormat(buffer: &[]u8): FontFormatKind;
export class TrueTypeCollection {
    buffer: &[]u8,
    version: u32,
    offsets: []u32,
    allocator: std.mem.Allocator,
    fn probe(buffer: &[]u8): bool;
    fn parse(allocator: std.mem.Allocator, buffer: &[]u8): !TrueTypeCollection;
    fn deinit(_: auto);
    fn fontCount(): usize;
    fn getFontAt(allocator: std.mem.Allocator, index: usize): !TTFFont;
    fn getFontByPostscriptName(allocator: std.mem.Allocator, psName: &[]u8): !TTFFont;
}

export class WOFFTableEntry {
    tag: [4]u8,
    offset: u32,
    compLength: u32,
    origLength: u32,
    origChecksum: u32,
}

export class WOFFFont {
    flavor: [4]u8,
    length: u32,
    numTables: u16,
    totalSfntSize: u32,
    majorVersion: u16,
    minorVersion: u16,
    entries: []WOFFTableEntry,
    sfntBytes: []u8,
    ttf: TTFFont,
    allocator: std.mem.Allocator,
    fn probe(buffer: &[]u8): bool;
    fn parse(allocator: std.mem.Allocator, buffer: &[]u8): !WOFFFont;
    fn deinit(_: auto);
}

export class WOFF2TableDirEntry {
    flags: u8,
    tag: [4]u8,
    origLength: u32,
    transformVersion: u8,
    transformLength: u32,
}

export class WOFF2Header {
    flavor: [4]u8,
    length: u32,
    numTables: u16,
    totalSfntSize: u32,
    totalCompressedSize: u32,
    majorVersion: u16,
    minorVersion: u16,
    entries: []WOFF2TableDirEntry,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class WOFF2Font {
    fn probe(buffer: &[]u8): bool;
    fn parseHeader(allocator: std.mem.Allocator, buffer: &[]u8): !WOFF2Header;
    fn withSign(flag: u8, baseval: i32): i32;
}

export class DFont {
    buffer: &[]u8,
    sfntOffsets: []usize,
    sfntLengths: []usize,
    allocator: std.mem.Allocator,
    fn probe(buffer: &[]u8): bool;
    fn parse(allocator: std.mem.Allocator, buffer: &[]u8): !DFont;
    fn deinit(_: auto);
    fn fontCount(): usize;
    fn getFontAt(allocator: std.mem.Allocator, index: usize): !TTFFont;
}

export fn create(allocator: std.mem.Allocator, buffer: &[]u8, postscriptName: (&[]u8)?): !TTFFont;
