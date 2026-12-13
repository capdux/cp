// Type definitions for CP

export class Tag {
    raw: [4]u8,
    fn defaultTag(): Tag;
    fn new(src: [4]u8): Tag;
    fn read(src: &[]u8): Tag?;
    fn newChecked(src: &[]u8): !Tag;
    fn fromStr(src: &[]u8): !Tag;
    fn fromU32(src: u32): Tag;
    fn toU32(): u32;
    fn fromBeBytes(bytes: [4]u8): Tag;
    fn toBeBytes(): [4]u8;
    fn intoBytes(): [4]u8;
    fn validate(): !bool;
    fn eql(other: Tag): bool;
    fn eqlStr(other: &[]u8): bool;
    fn cmp(other: Tag): i8;
}

export class F2Dot14 {
    bits: i16,
    fn fromBits(bits: i16): F2Dot14;
    fn toBits(): i16;
    fn round(): F2Dot14;
    fn abs(): F2Dot14;
    fn floor(): F2Dot14;
    fn fract(): F2Dot14;
    fn wrappingAdd(other: F2Dot14): F2Dot14;
    fn saturatingAdd(other: F2Dot14): F2Dot14;
    fn checkedAdd(other: F2Dot14): F2Dot14?;
    fn wrappingSub(other: F2Dot14): F2Dot14;
    fn saturatingSub(other: F2Dot14): F2Dot14;
    fn neg(): F2Dot14;
    fn fromF32(x: f32): F2Dot14;
    fn toF32(): f32;
    fn fromF64(x: f64): F2Dot14;
    fn toF64(): f64;
    fn applyDelta(delta: F48Dot16): f32;
    fn toFixed(): Fixed;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): F2Dot14;
    fn read(slice: &[]u8): F2Dot14?;
    fn eql(other: F2Dot14): bool;
}

export class Fixed {
    bits: i32,
    fn fromBits(bits: i32): Fixed;
    fn toBits(): i32;
    fn fromI32(i: i32): Fixed;
    fn toI32(): i32;
    fn round(): Fixed;
    fn abs(): Fixed;
    fn floor(): Fixed;
    fn fract(): Fixed;
    fn wrappingAdd(other: Fixed): Fixed;
    fn saturatingAdd(other: Fixed): Fixed;
    fn checkedAdd(other: Fixed): Fixed?;
    fn wrappingSub(other: Fixed): Fixed;
    fn saturatingSub(other: Fixed): Fixed;
    fn neg(): Fixed;
    fn mulDiv(a: Fixed, b: Fixed): Fixed;
    fn mul(other: Fixed): Fixed;
    fn div(other: Fixed): Fixed;
    fn fromF64(x: f64): Fixed;
    fn toF64(): f64;
    fn toF32(): f32;
    fn toF26Dot6(): F26Dot6;
    fn toF2Dot14(): F2Dot14;
    fn toF48Dot16(): F48Dot16;
    fn applyDelta(delta: F48Dot16): f32;
    fn mulI32(value: i32): F48Dot16;
    fn toBeBytes(): [4]u8;
    fn fromBeBytes(bytes: [4]u8): Fixed;
    fn read(slice: &[]u8): Fixed?;
    fn eql(other: Fixed): bool;
}

export class F26Dot6 {
    bits: i32,
    fn fromBits(bits: i32): F26Dot6;
    fn toBits(): i32;
    fn fromI32(i: i32): F26Dot6;
    fn toI32(): i32;
    fn round(): F26Dot6;
    fn abs(): F26Dot6;
    fn floor(): F26Dot6;
    fn fract(): F26Dot6;
    fn wrappingAdd(other: F26Dot6): F26Dot6;
    fn saturatingAdd(other: F26Dot6): F26Dot6;
    fn wrappingSub(other: F26Dot6): F26Dot6;
    fn saturatingSub(other: F26Dot6): F26Dot6;
    fn neg(): F26Dot6;
    fn mul(other: F26Dot6): F26Dot6;
    fn div(other: F26Dot6): F26Dot6;
    fn fromF64(x: f64): F26Dot6;
    fn toF64(): f64;
    fn toF32(): f32;
    fn toBeBytes(): [4]u8;
    fn fromBeBytes(bytes: [4]u8): F26Dot6;
    fn eql(other: F26Dot6): bool;
}

export class GlyphId16 {
    raw: u16,
    fn new(raw: u16): GlyphId16;
    fn toU16(): u16;
    fn toU32(): u32;
    fn toUsize(): usize;
    fn toGlyphId(): GlyphId;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): GlyphId16;
    fn read(slice: &[]u8): GlyphId16?;
    fn eql(other: GlyphId16): bool;
    fn eqlGlyphId(other: GlyphId): bool;
}

export class GlyphId {
    raw: u32,
    fn new(raw: u32): GlyphId;
    fn fromU16(val: u16): GlyphId;
    fn toU32(): u32;
    fn tryToGlyphId16(): !GlyphId16;
    fn tryToGlyphId24(): !GlyphId24;
    fn eql(other: GlyphId): bool;
    fn eqlGlyphId16(other: GlyphId16): bool;
}

export class NameId {
    raw: u16,
    fn defaultId(): NameId;
    fn new(raw: u16): NameId;
    fn toU16(): u16;
    fn isReserved(): bool;
    fn checkedAdd(rhs: u16): NameId?;
    fn toBeBytes(): [2]u8;
    fn fromBeBytes(bytes: [2]u8): NameId;
    fn read(slice: &[]u8): NameId?;
    fn predefinedName(): (&[]u8)?;
    fn eql(other: NameId): bool;
}

export class BoundingBoxI32 {
    xMin: i32,
    yMin: i32,
    xMax: i32,
    yMax: i32,
    fn new(xMin: i32, yMin: i32, xMax: i32, yMax: i32): BoundingBoxI32;
    fn scale(factor: i32): BoundingBoxI32;
    fn isNormalized(): bool;
    fn normalize(): BoundingBoxI32;
    fn eql(other: BoundingBoxI32): bool;
}

export class BoundingBoxF32 {
    xMin: f32,
    yMin: f32,
    xMax: f32,
    yMax: f32,
    fn new(xMin: f32, yMin: f32, xMax: f32, yMax: f32): BoundingBoxF32;
    fn scale(factor: f32): BoundingBoxF32;
    fn isNormalized(): bool;
    fn normalize(): BoundingBoxF32;
    fn eql(other: BoundingBoxF32): bool;
}

export class PointI32 {
    x: i32,
    y: i32,
    fn new(x: i32, y: i32): PointI32;
    fn broadcast(xy: i32): PointI32;
    fn add(rhs: PointI32): PointI32;
    fn sub(rhs: PointI32): PointI32;
    fn mul(rhs: PointI32): PointI32;
    fn mulScalar(s: i32): PointI32;
    fn neg(): PointI32;
    fn eql(other: PointI32): bool;
}

export class PointF32 {
    x: f32,
    y: f32,
    fn new(x: f32, y: f32): PointF32;
    fn broadcast(xy: f32): PointF32;
    fn add(rhs: PointF32): PointF32;
    fn sub(rhs: PointF32): PointF32;
    fn mul(rhs: PointF32): PointF32;
    fn mulScalar(s: f32): PointF32;
    fn div(rhs: PointF32): PointF32;
    fn divScalar(s: f32): PointF32;
    fn neg(): PointF32;
    fn eql(other: PointF32): bool;
}

export error ReadError { OutOfBounds, MalformedData, NullOffset, InvalidFormat, InvalidVersion, TableIsMissing, InvalidCollectionIndex, InvalidSfnt, InvalidTtc, GlyphNotFound, Overflow, NestingLimitExceeded, InvalidEncoding, OutOfMemory, UnexpectedEof, InvalidPostScript, InvalidVariation, CycleDetected }

export class FontData {
    bytes: &[]u8,
    fn new(bytes: &[]u8): FontData;
    fn fromTableDataRef(td: TableDataRef): FontData;
    fn toTableDataRef(): TableDataRef;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn cursor(): Cursor;
    fn cursorAt(offset: usize): !Cursor;
    fn splitOff(offset: usize): FontData?;
    fn splitOffChecked(offset: usize): !FontData;
    fn sliceRange(start: usize, end: usize): FontData?;
    fn sliceRangeChecked(start: usize, end: usize): !FontData;
    fn readBytes(offset: usize, count: usize): !&[]u8;
    fn readSubData(offset: usize, count: usize): !FontData;
    fn readU8(offset: usize): !u8;
    fn readI8(offset: usize): !i8;
    fn readU16(offset: usize): !u16;
    fn readI16(offset: usize): !i16;
    fn readUint24(offset: usize): !Uint24;
    fn readInt24(offset: usize): !Int24;
    fn readU32(offset: usize): !u32;
    fn readI32(offset: usize): !i32;
    fn readU64(offset: usize): !u64;
    fn readI64(offset: usize): !i64;
    fn readTag(offset: usize): !Tag;
    fn readFixed(offset: usize): !Fixed;
    fn readF2Dot14(offset: usize): !F2Dot14;
    fn readFWord(offset: usize): !FWord;
    fn readUfWord(offset: usize): !UfWord;
    fn readLongDateTime(offset: usize): !LongDateTime;
    fn readGlyphId16(offset: usize): !GlyphId16;
    fn readGlyphId24(offset: usize): !GlyphId24;
    fn readNameId(offset: usize): !NameId;
    fn readVersion16Dot16(offset: usize): !Version16Dot16;
    fn readMajorMinor(offset: usize): !MajorMinor;
    fn readOffset16(offset: usize): !Offset16;
    fn readOffset24(offset: usize): !Offset24;
    fn readOffset32(offset: usize): !Offset32;
    fn resolveOffset16(off: Offset16): !FontData;
    fn resolveNullableOffset16(off: Offset16): !FontData?;
    fn resolveOffset24(off: Offset24): !FontData;
    fn resolveNullableOffset24(off: Offset24): !FontData?;
    fn resolveOffset32(off: Offset32): !FontData;
    fn resolveNullableOffset32(off: Offset32): !FontData?;
    fn readAndResolveOffset16(fieldOffset: usize): !FontData;
    fn readAndResolveNullableOffset16(fieldOffset: usize): !FontData?;
    fn readAndResolveOffset32(fieldOffset: usize): !FontData;
    fn readAndResolveNullableOffset32(fieldOffset: usize): !FontData?;
    fn computeChecksum(): u32;
}

export class FontRef {
    data: FontData,
    tableDirectory: TableDirectory,
    fn new(bytes: &[]u8): !FontRef;
    fn fromIndex(bytes: &[]u8, index: u32): !FontRef;
    fn rawData(): FontData;
    fn tableData(tag: Tag): FontData?;
    fn expectTableData(tag: Tag): !FontData;
    fn hasTable(tag: Tag): bool;
    fn tableCount(): usize;
    fn isVariable(): bool;
    fn hasTrueTypeOutlines(): bool;
    fn hasCffOutlines(): bool;
    fn isColorFont(): bool;
    fn head(): !Head;
    fn maxp(): !Maxp;
    fn hhea(): !Hhea;
    fn hmtx(): !Hmtx;
    fn vhea(): !Vhea;
    fn vmtx(): !Vmtx;
    fn vorg(): !Vorg;
    fn cvar(): !Cvar;
    fn name(): !Name;
    fn post(): !Post;
    fn os2(): !Os2;
    fn cmap(): !Cmap;
    fn gasp(): !Gasp;
    fn hdmx(): !Hdmx;
    fn ltsh(): !Ltsh;
    fn pclt(): !Pclt;
    fn vdmx(): !Vdmx;
    fn dsig(): !Dsig;
    fn loca(): !Loca;
    fn glyf(): !Glyf;
    fn fpgm(): !FontData;
    fn prep(): !FontData;
    fn cvt(): !FontData;
    fn fvar(): !Fvar;
    fn avar(): !Avar;
    fn stat(): !Stat;
    fn gvar(): !Gvar;
    fn hvar(): !Hvar;
    fn vvar(): !Vvar;
    fn mvar(): !Mvar;
    fn gdef(): !Gdef;
    fn gsub(): !Gsub;
    fn gpos(): !Gpos;
    fn base(): !Base;
    fn jstf(): !Jstf;
    fn math(): !MathTable;
    fn colr(): !Colr;
    fn cpal(): !Cpal;
    fn sbix(): !Sbix;
    fn cblc(): !Cblc;
    fn cbdt(): !Cbdt;
    fn eblc(): !Eblc;
    fn ebdt(): !Ebdt;
    fn svg(): !Svg;
    fn meta(): !Meta;
    fn kern(): !Kern;
    fn kerx(): !Kerx;
    fn ankr(): !Ankr;
    fn feat(): !Feat;
    fn ltag(): !Ltag;
    fn trak(): !Trak;
    fn mort(): !Mort;
    fn morx(): !Morx;
    fn ift(): !Ift;
    fn iftx(): !Ift;
    fn varc(): !Varc;
    fn cff(): !Cff;
    fn cff2(): !Cff2;
    fn glyphCount(): u16;
    fn unitsPerEm(): u16;
    fn verifyChecksums(): usize;
}

export class CmapMapping {
    codepoint: u32,
    glyphId: GlyphId,
    fn eql(other: CmapMapping): bool;
}

export class MapVariant {
    kind: MapVariantKind,
    glyphId: GlyphId,
    fn useDefault(): MapVariant;
    fn variant(gid: GlyphId): MapVariant;
    fn isUseDefault(): bool;
    fn isVariant(): bool;
    fn variantGlyph(): GlyphId?;
    fn eql(other: MapVariant): bool;
}

export class ColorRecord {
    blue: u8,
    green: u8,
    red: u8,
    alpha: u8,
    fn new(red: u8, green: u8, blue: u8, alpha: u8): ColorRecord;
    fn read(data: FontData, offset: usize): !ColorRecord;
    fn toRgbaU32(): u32;
    fn toArgbU32(): u32;
    fn redF32(): f32;
    fn greenF32(): f32;
    fn blueF32(): f32;
    fn alphaF32(): f32;
    fn withMultipliedAlpha(factor: f32): ColorRecord;
    fn eql(other: ColorRecord): bool;
}

export enum Extend {
    Pad,
    Repeat,
    Reflect
}

export enum CompositeMode {
    Clear,
    Src,
    Dest,
    SrcOver,
    DestOver,
    SrcIn,
    DestIn,
    SrcOut,
    DestOut,
    SrcAtop,
    DestAtop,
    Xor,
    Plus,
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
    Multiply,
    HslHue,
    HslSaturation,
    HslColor,
    HslLuminosity
}

export class Stretch {
    value: f32,
    fn init(ratioVal: f32): Stretch;
    fn defaultVal(): Stretch;
    fn fromWidthClass(widthClass: u16): Stretch;
    fn fromPercentage(pct: f32): Stretch;
    fn ratio(): f32;
    fn percentage(): f32;
    fn eql(other: Stretch): bool;
    fn lessThan(other: Stretch): bool;
    fn toWidthClass(): u16;
}

export enum StyleKind {
    normal,
    italic,
    oblique
}

export class Style {
    kind: StyleKind,
    angle: f32?,
    fn oblique(angleDeg: f32?): Style;
    fn defaultVal(): Style;
    fn isNormal(): bool;
    fn isItalic(): bool;
    fn isOblique(): bool;
    fn obliqueAngle(): f32?;
    fn eql(other: Style): bool;
}

export class Weight {
    raw: f32,
    fn init(weightVal: f32): Weight;
    fn defaultVal(): Weight;
    fn value(): f32;
    fn eql(other: Weight): bool;
    fn lessThan(other: Weight): bool;
    fn isBold(): bool;
}

export class Attributes {
    stretch: Stretch,
    style: Style,
    weight: Weight,
    fn defaultVal(): Attributes;
    fn fromFont(font: FontRef): Attributes;
    fn fromOs2Post(os2: Os2, postOpt: Post?): Attributes;
    fn fromHead(head: Head): Attributes;
    fn eql(other: Attributes): bool;
    fn matchDistance(target: Attributes): f32;
}

export class Size {
    ppemVal: f32?,
    fn new(ppemVal: f32): Size;
    fn unscaled(): Size;
    fn fromPoints(points: f32, dpi: f32): Size;
    fn ppem(): f32?;
    fn isUnscaled(): bool;
    fn linearScale(unitsPerEm: u16): f32;
    fn fixedLinearScale(unitsPerEm: u16): Fixed;
    fn ppemRounded(): u16;
    fn eql(other: Size): bool;
}

export class LocationRef {
    coordsSlice: &[]NormalizedCoord,
    fn new(coordsSlice: &[]NormalizedCoord): LocationRef;
    fn defaultVal(): LocationRef;
    fn coords(): &[]NormalizedCoord;
    fn len(): usize;
    fn isDefault(): bool;
    fn get(index: usize): NormalizedCoord;
    fn effectiveCoords(): &[]NormalizedCoord;
    fn eql(other: LocationRef): bool;
}

export class Location {
    inlineBuf: [LOCATION_INLINE_CAP]NormalizedCoord,
    heapCoords: std.ArrayListUnmanaged(NormalizedCoord),
    count: usize,
    useHeap: bool,
    fn empty(): Location;
    fn new(allocator: std.mem.Allocator, axisCount: usize): !Location;
    fn fromSlice(allocator: std.mem.Allocator, src: &[]NormalizedCoord): !Location;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn coords(): &[]NormalizedCoord;
    fn coordsMut(_: auto): []NormalizedCoord;
    fn asRef(): LocationRef;
    fn isDefault(): bool;
    fn push(_: auto, allocator: std.mem.Allocator, coord: NormalizedCoord): !void;
    fn clear(_: auto);
    fn eql(other: Location): bool;
}

export fn Setting(comptime T: type): type;
export fn variationSetting(tagBytes: [4]u8, value: f32): VariationSetting;
export fn featureSetting(tagBytes: [4]u8, value: u16): FeatureSetting;
export fn Decycler(comptime T: type, comptime D: usize): type;
export fn primaryLanguageSubtag(tag: &[]u8): &[]u8;
export fn scoreBcp47Match(candidate: &[]u8, requested: &[]u8): u8;
export class Chars {
    inner: NameCharIter,
    fn next(_: auto): u21?;
    fn count(_: auto): usize;
}

export class LocalizedString {
    nameTable: Name,
    record: NameRecord,
    langBuf: [32]u8,
    langLen: usize,
    hasLang: bool,
    fn fromRecord(nameTable: Name, record: NameRecord): LocalizedString;
    fn resolveLanguage(_: auto);
    fn id(): StringId;
    fn language(): (&[]u8)?;
    fn platformId(): PlatformId;
    fn encodingId(): u16;
    fn languageId(): u16;
    fn nameString(): NameString?;
    fn chars(): Chars;
    fn toUtf8(allocator: std.mem.Allocator): ![]u8;
    fn eqlAscii(expected: &[]u8): bool;
    fn copyToBuf(buf: &mut []u8): &[]u8;
}

export class LocalizedStrings {
    nameOpt: Name?,
    targetId: StringId,
    index: usize,
    totalCount: usize,
    fn new(font: FontRef, targetId: StringId): LocalizedStrings;
    fn fromName(nameTable: Name, targetId: StringId): LocalizedStrings;
    fn id(): StringId;
    fn next(_: auto): LocalizedString?;
    fn reset(_: auto);
    fn englishOrFirst(): LocalizedString?;
    fn bestMatch(requestedLocale: &[]u8): LocalizedString?;
    fn count(): usize;
}

export class Axis {
    indexVal: usize,
    record: VariationAxisRecord,
    fn fromRecord(indexVal: usize, record: VariationAxisRecord): Axis;
    fn index(): usize;
    fn tag(): Tag;
    fn nameId(): StringId;
    fn isHidden(): bool;
    fn minValue(): f32;
    fn defaultValue(): f32;
    fn maxValue(): f32;
    fn minFixed(): Fixed;
    fn defaultFixed(): Fixed;
    fn maxFixed(): Fixed;
    fn normalize(value: f32): NormalizedCoord;
    fn normalizeFixed(value: Fixed): Fixed;
}

export class AxisIter {
    fvarOpt: Fvar?,
    index: usize,
    totalCount: usize,
    fn next(_: auto): Axis?;
}

export class AxisCollection {
    fvarOpt: Fvar?,
    avarOpt: Avar?,
    fn new(font: FontRef): AxisCollection;
    fn fromTables(fvarOpt: Fvar?, avarOpt: Avar?): AxisCollection;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): Axis?;
    fn getByTag(tag: Tag): Axis?;
    fn iter(): AxisIter;
    fn location(allocator: std.mem.Allocator, settings: &[]VariationSetting): !Location;
    fn locationToSlice(settings: &[]VariationSetting, out: &mut []NormalizedCoord);
    fn normalizeUserCoords(userCoords: &[]Fixed, out: &mut []NormalizedCoord);
}

export class NamedInstance {
    fvarTable: Fvar,
    avarOpt: Avar?,
    record: InstanceRecord,
    indexVal: usize,
    fn index(): usize;
    fn subfamilyNameId(): StringId;
    fn postscriptNameId(): StringId?;
    fn axisCount(): usize;
    fn userCoord(axisIndex: usize): f32?;
    fn location(allocator: std.mem.Allocator): !Location;
    fn locationToSlice(out: &mut []NormalizedCoord);
}

export class NamedInstanceIter {
    fvarOpt: Fvar?,
    avarOpt: Avar?,
    index: usize,
    totalCount: usize,
    fn next(_: auto): NamedInstance?;
}

export class NamedInstanceCollection {
    fvarOpt: Fvar?,
    avarOpt: Avar?,
    fn new(font: FontRef): NamedInstanceCollection;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): NamedInstance?;
    fn iter(): NamedInstanceIter;
}

export class MappingIndex {
    bestSubtableIndex: usize?,
    isSymbolEncoding: bool,
    uvsSubtableIndex: usize?,
    fn new(font: FontRef): MappingIndex;
    fn fromCmap(cmapTable: Cmap): MappingIndex;
    fn isSymbol(): bool;
    fn hasVariantMap(): bool;
    fn charmap(font: FontRef): Charmap;
}

export class Charmap {
    cmapOpt: Cmap?,
    subtableOpt: CmapSubtable?,
    uvsOpt: Cmap14?,
    isSymbolEncoding: bool,
    fn new(font: FontRef): Charmap;
    fn fromMappingIndex(font: FontRef, index: MappingIndex): Charmap;
    fn fromCmap(cmapTable: Cmap): Charmap;
    fn isSymbol(): bool;
    fn hasSubtable(): bool;
    fn hasVariantMap(): bool;
    fn map(codepoint: u32): GlyphId?;
    fn mapVariant(codepoint: u32, selector: u32): GlyphId?;
    fn mapVariantRaw(codepoint: u32, selector: u32): MapVariant?;
    fn mappings(): CharmapMappings;
    fn mappingCount(): usize;
    fn codepointsForGlyph(targetGid: GlyphId, out: &mut []u32): usize;
}

export class CharmapMappings {
    iter: CmapSubtableIter,
    hasIter: bool,
    fn next(_: auto): CmapMapping?;
}

export enum GlyphNameSource {
    post,
    cff,
    synthesized
}

export class GlyphName {
    borrowed: (&[]u8)?,
    inlineBuf: [32]u8,
    inlineLen: usize,
    sourceVal: GlyphNameSource,
    fn fromBorrowed(nameSlice: &[]u8, src: GlyphNameSource): GlyphName;
    fn synthesized(gid: GlyphId): GlyphName;
    fn asStr(): &[]u8;
    fn isSynthesized(): bool;
    fn source(): GlyphNameSource;
    fn eql(expected: &[]u8): bool;
}

export class GlyphNames {
    postOpt: Post?,
    cffOpt: Cff?,
    numGlyphsVal: u32,
    fn new(font: FontRef): GlyphNames;
    fn numGlyphs(): u32;
    fn get(gid: GlyphId): GlyphName?;
    fn getU32(rawGid: u32): GlyphName?;
    fn iter(): GlyphNamesIter;
}

export class GlyphNamePair {
    glyphId: GlyphId,
    name: GlyphName,
}

export class GlyphNamesIter {
    names: GlyphNames,
    cur: u32,
    fn next(_: auto): GlyphNamePair?;
}

export class DecorationMetrics {
    offset: f32,
    thickness: f32,
    fn new(offset: f32, thickness: f32): DecorationMetrics;
    fn scaled(scale: f32): DecorationMetrics;
    fn eql(other: DecorationMetrics): bool;
}

export class Metrics {
    unitsPerEm: u16,
    glyphCount: u16,
    isMonospace: bool,
    italicAngle: f32,
    ascent: f32,
    descent: f32,
    leading: f32,
    capHeight: f32?,
    xHeight: f32?,
    averageWidth: f32?,
    maxWidth: f32?,
    bounds: BoundingBox?,
    underline: DecorationMetrics?,
    strikeout: DecorationMetrics?,
    fn new(font: FontRef, size: Size, location: LocationRef): Metrics;
    fn lineHeight(): f32;
}

export class GlyphMetrics {
    font: FontRef,
    sizeVal: Size,
    locationVal: LocationRef,
    unitsPerEmVal: u16,
    scaleVal: f32,
    hmtxOpt: Hmtx?,
    vmtxOpt: Vmtx?,
    hvarOpt: Hvar?,
    vvarOpt: Vvar?,
    locaOpt: Loca?,
    glyfOpt: Glyf?,
    gvarOpt: Gvar?,
    fn new(font: FontRef, sizeArg: Size, locationArg: LocationRef): GlyphMetrics;
    fn unitsPerEm(): u16;
    fn size(): Size;
    fn location(): LocationRef;
    fn scale(): f32;
    fn advanceWidth(gid: GlyphId): f32?;
    fn leftSideBearing(gid: GlyphId): f32?;
    fn advanceHeight(gid: GlyphId): f32?;
    fn topSideBearing(gid: GlyphId): f32?;
    fn bounds(gid: GlyphId): BoundingBox?;
    fn unscaledAdvanceWidth(gid: GlyphId): u16?;
    fn unscaledLeftSideBearing(gid: GlyphId): i16?;
}

export enum BitmapFormat {
    sbix,
    cbdt,
    ebdt
}

export enum Origin {
    topLeft,
    bottomLeft
}

export enum BitmapDataKind {
    png,
    jpeg,
    tiff,
    rawRaster,
    other
}

export class BitmapData {
    kind: BitmapDataKind,
    bytes: &[]u8,
    bitDepth: u8,
    width: u32,
    height: u32,
    isAligned: bool,
    fn data(): &[]u8;
    fn isPng(): bool;
}

export class BitmapGlyph {
    dataVal: BitmapData,
    bearingX: f32,
    bearingY: f32,
    innerBearingX: f32,
    innerBearingY: f32,
    ppemX: f32,
    ppemY: f32,
    advance: f32?,
    placementOrigin: Origin,
    fn data(): BitmapData;
    fn leftSideBearing(): f32;
    fn topSideBearing(): f32;
    fn origin(): Origin;
}

export class BitmapStrike {
    formatVal: BitmapFormat,
    indexVal: usize,
    ppemVal: f32,
    ppemXVal: f32,
    ppemYVal: f32,
    bitDepthVal: u8,
    sbixOpt: Sbix?,
    cblcOpt: Cblc?,
    cbdtOpt: Cbdt?,
    eblcOpt: Eblc?,
    ebdtOpt: Ebdt?,
    fn format(): BitmapFormat;
    fn ppem(): f32;
    fn ppemX(): f32;
    fn ppemY(): f32;
    fn bitDepth(): u8;
    fn get(gid: GlyphId): BitmapGlyph?;
    fn getSbix(gid16: GlyphId16): BitmapGlyph?;
    fn getCbdt(gid16: GlyphId16): BitmapGlyph?;
    fn getEbdt(gid16: GlyphId16): BitmapGlyph?;
    fn buildSbitGlyph(bd: ReadBitmapData, isColor: bool): BitmapGlyph;
}

export class BitmapStrikes {
    formatOpt: BitmapFormat?,
    sbixOpt: Sbix?,
    cblcOpt: Cblc?,
    cbdtOpt: Cbdt?,
    eblcOpt: Eblc?,
    ebdtOpt: Ebdt?,
    strikeCountVal: usize,
    fn new(font: FontRef): BitmapStrikes;
    fn withFormat(font: FontRef, fmt: BitmapFormat): BitmapStrikes?;
    fn format(): BitmapFormat?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): BitmapStrike?;
    fn strikeForPpem(targetPpem: f32): BitmapStrike?;
    fn glyphForSize(gid: GlyphId, targetPpem: f32): BitmapGlyph?;
}

export class MetadataProvider {
    font: FontRef,
    fn new(font: FontRef): MetadataProvider;
    fn fontRef(): FontRef;
    fn attributes(): Attributes;
    fn localizedStrings(id: StringId): LocalizedStrings;
    fn axes(): AxisCollection;
    fn namedInstances(): NamedInstanceCollection;
    fn charmap(): Charmap;
    fn mappingIndex(): MappingIndex;
    fn glyphNames(): GlyphNames;
    fn metrics(size: Size, location: LocationRef): Metrics;
    fn glyphMetrics(size: Size, location: LocationRef): GlyphMetrics;
    fn bitmapStrikes(): BitmapStrikes;
    fn bitmapStrikesWithFormat(fmt: BitmapFormat): BitmapStrikes?;
    fn glyphCount(): u16;
    fn unitsPerEm(): u16;
}

export enum ColorGlyphFormat {
    colrV0,
    colrV1
}

export class Transform {
    xx: f32,
    yx: f32,
    xy: f32,
    yy: f32,
    dx: f32,
    dy: f32,
    fn new(xx: f32, yx: f32, xy: f32, yy: f32, dx: f32, dy: f32): Transform;
    fn translate(dx: f32, dy: f32): Transform;
    fn scale(sx: f32, sy: f32): Transform;
    fn scaleAroundCenter(sx: f32, sy: f32, cx: f32, cy: f32): Transform;
    fn rotateDegrees(angleDeg: f32): Transform;
    fn rotateAroundCenter(angleDeg: f32, cx: f32, cy: f32): Transform;
    fn skewDegrees(xSkewDeg: f32, ySkewDeg: f32): Transform;
    fn skewAroundCenter(xSkewDeg: f32, ySkewDeg: f32, cx: f32, cy: f32): Transform;
    fn multiply(other: Transform): Transform;
    fn transformPoint(x: f32, y: f32): [2]f32;
    fn transformBox(box: BoundingBoxF32): BoundingBoxF32;
    fn isIdentity(): bool;
    fn isDegenerate(): bool;
    fn eql(other: Transform): bool;
}

export class ColorStop {
    offset: f32,
    alpha: f32,
    paletteIndex: u16,
    fn isForeground(): bool;
    fn eql(other: ColorStop): bool;
}

export enum BrushKind {
    solid,
    linearGradient,
    radialGradient,
    sweepGradient
}

export class Brush {
    kind: BrushKind,
    paletteIndex: u16,
    alpha: f32,
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
    r0: f32,
    r1: f32,
    startAngle: f32,
    endAngle: f32,
    extend: Extend,
    stops: [MAX_INLINE_COLOR_STOPS]ColorStop,
    stopCount: usize,
    fn solid(paletteIndex: u16, alpha: f32): Brush;
    fn linearGradient(x0: f32, y0: f32, x1: f32, y1: f32, extend: Extend, stopsSlice: &[]ColorStop): Brush;
    fn radialGradient(x0: f32, y0: f32, r0: f32, x1: f32, y1: f32, r1: f32, extend: Extend, stopsSlice: &[]ColorStop): Brush;
    fn sweepGradient(cx: f32, cy: f32, startAngle: f32, endAngle: f32, extend: Extend, stopsSlice: &[]ColorStop): Brush;
    fn colorStops(): &[]ColorStop;
}

export enum ColorOpKind {
    pushTransform,
    popTransform,
    pushClipGlyph,
    pushClipBox,
    popClip,
    fill,
    pushLayer,
    popLayer,
    fillGlyph
}

export class ColorOp {
    kind: ColorOpKind,
    transform: Transform,
    glyphId: GlyphId,
    clipBox: BoundingBoxF32,
    brush: Brush,
    compositeMode: CompositeMode,
}

export class ColorPainter {
    ops: std.ArrayListUnmanaged(ColorOp),
    allocator: std.mem.Allocator,
    transformDepth: usize,
    clipDepth: usize,
    layerDepth: usize,
    fn init(allocator: std.mem.Allocator): ColorPainter;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn items(): &[]ColorOp;
    fn len(): usize;
    fn pushTransform(_: auto, transform: Transform): !void;
    fn popTransform(_: auto): !void;
    fn pushClipGlyph(_: auto, glyphId: GlyphId): !void;
    fn pushClipBox(_: auto, clipBox: BoundingBoxF32): !void;
    fn popClip(_: auto): !void;
    fn fill(_: auto, brush: Brush): !void;
    fn fillGlyph(_: auto, glyphId: GlyphId, brush: Brush): !void;
    fn pushLayer(_: auto, mode: CompositeMode): !void;
    fn popLayer(_: auto): !void;
    fn countKind(kind: ColorOpKind): usize;
}

export class ColorGlyph {
    colr: Colr,
    glyphId: GlyphId,
    formatVal: ColorGlyphFormat,
    v0Record: BaseGlyphRecord?,
    v1Paint: Paint?,
    fn format(): ColorGlyphFormat;
    fn glyph(): GlyphId;
    fn clipBox(location: LocationRef): BoundingBoxF32?;
    fn paint(location: LocationRef, painter: &mut ColorPainter): !void;
}

export class ColorGlyphCollection {
    colrOpt: Colr?,
    cpalOpt: Cpal?,
    fn new(font: FontRef): ColorGlyphCollection;
    fn hasColorGlyphs(): bool;
    fn cpal(): Cpal?;
    fn get(gid: GlyphId): ColorGlyph?;
    fn getWithFormat(gid: GlyphId, fmt: ColorGlyphFormat): ColorGlyph?;
    fn resolveColor(paletteIndex: u16, entryIndex: u16): ColorRecord?;
}

export class ResolvedClipBox {
    xMin: f32,
    yMin: f32,
    xMax: f32,
    yMax: f32,
    fn toBoundingBox(): BoundingBoxF32;
    fn width(): f32;
    fn height(): f32;
}

export class ResolvedColorLine {
    extend: Extend,
    stops: [MAX_INLINE_COLOR_STOPS]ColorStop,
    count: usize,
    fn slice(): &[]ColorStop;
    fn normalizeOffsets(_: auto): [2]f32;
}

export class ColrInstance {
    colr: Colr,
    location: LocationRef,
    varIndexMapOpt: DeltaSetIndexMap?,
    varStoreOpt: ItemVariationStore?,
    fn new(colr: Colr, location: LocationRef): ColrInstance;
    fn varDelta(varIndexBase: u32, offset: u32): f32;
    fn varDeltaF2Dot14(varIndexBase: u32, offset: u32): f32;
    fn varDeltaFixed(varIndexBase: u32, offset: u32): f32;
    fn clipBox(gid: GlyphId16): ResolvedClipBox?;
    fn resolveColorLine(line: ColorLine): ResolvedColorLine;
    fn resolveVarColorLine(line: VarColorLine): ResolvedColorLine;
    fn resolveAffine(aff: Affine2x3): Transform;
    fn resolveVarAffine(vaff: VarAffine2x3): Transform;
    fn resolveLinearGradientPoints(x0: f32, y0: f32, x1: f32, y1: f32, x2: f32, y2: f32): [4]f32;
    fn sweepAngleToDegrees(f2dot14Val: f32): f32;
    fn halfTurnsToDegrees(f2dot14Val: f32): f32;
}

export fn traverseV0(colr: Colr, rec: BaseGlyphRecord, painter: &mut ColorPainter): !void;
export fn traverseV1(inst: ColrInstance, glyphId: GlyphId16, rootPaint: Paint, painter: &mut ColorPainter): !void;
export fn drawErrorMessage(err: DrawError): &[]u8;
export fn hintErrorMessage(err: HintError): &[]u8;
export enum OutlineGlyphFormat {
    glyf,
    cff,
    cff2,
    varc
}

export enum PathCommandKind {
    MoveTo,
    LineTo,
    QuadTo,
    CurveTo,
    Close
}

export class PathCommand {
    kind: PathCommandKind,
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
    x2: f32,
    y2: f32,
    fn makeMoveTo(x: f32, y: f32): PathCommand;
    fn makeLineTo(x: f32, y: f32): PathCommand;
    fn makeQuadTo(cx: f32, cy: f32, x: f32, y: f32): PathCommand;
    fn makeCurveTo(cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): PathCommand;
    fn makeClose(): PathCommand;
}

export class OutlinePen {
    commands: std.ArrayListUnmanaged(PathCommand),
    allocator: std.mem.Allocator,
    hasPoints: bool,
    minX: f32,
    minY: f32,
    maxX: f32,
    maxY: f32,
    contourCount: usize,
    fn init(allocator: std.mem.Allocator): OutlinePen;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn expandBounds(_: auto, x: f32, y: f32);
    fn moveTo(_: auto, x: f32, y: f32): !void;
    fn lineTo(_: auto, x: f32, y: f32): !void;
    fn quadTo(_: auto, cx: f32, cy: f32, x: f32, y: f32): !void;
    fn curveTo(_: auto, cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): !void;
    fn close(_: auto): !void;
    fn items(): &[]PathCommand;
    fn len(): usize;
    fn isEmpty(): bool;
    fn contours(): usize;
    fn bounds(): BoundingBoxF32?;
    fn countKind(kind: PathCommandKind): usize;
    fn toSvgPath(allocator: std.mem.Allocator): ![]u8;
}

export class AdjustedMetrics {
    hasTrueTypeInstructions: bool,
    lsb: f32?,
    advanceWidth: f32?,
    fn defaultVal(): AdjustedMetrics;
}

export enum LcdLayout {
    horizontal,
    vertical
}

export enum SmoothMode {
    normal,
    light,
    lcd,
    verticalLcd
}

export enum TargetKind {
    mono,
    smooth
}

export class Target {
    kind: TargetKind,
    smoothMode: SmoothMode,
    preserveLinearMetrics: bool,
    fn smooth(mode: SmoothMode, preserveLinear: bool): Target;
    fn isMono(): bool;
    fn isLight(): bool;
    fn isLcd(): bool;
}

export enum HintingEngine {
    auto,
    native,
    autohint
}

export enum HintingModeKind {
    none,
    strong,
    smooth
}

export class HintingMode {
    kind: HintingModeKind,
    target: Target,
    engine: HintingEngine,
    fn smoothWith(target: Target, engine: HintingEngine): HintingMode;
    fn isHinted(): bool;
}

export class DrawSettings {
    size: Size,
    location: LocationRef,
    hinting: HintingMode,
    fn unhinted(size: Size, location: LocationRef): DrawSettings;
    fn hinted(size: Size, location: LocationRef, mode: HintingMode): DrawSettings;
}

export class UnscaledPoint {
    x: i16,
    y: i16,
    flags: PointFlags,
    isContourStart: bool,
    fn isOnCurve(): bool;
    fn isOffCurveQuad(): bool;
    fn isOffCurveCubic(): bool;
}

export class UnscaledOutline {
    points: std.ArrayListUnmanaged(UnscaledPoint),
    contourEnds: std.ArrayListUnmanaged(u16),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): UnscaledOutline;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn pointCount(): usize;
    fn contourCount(): usize;
    fn toPath(scale: f32, pen: &mut OutlinePen): !void;
}

export fn emitUnscaledContour(pts: &[]UnscaledPoint, scale: f32, pen: &mut OutlinePen): !void;
export fn emitScaledContoursF32(points: &[]PointF32, flags: &[]PointFlags, contourEnds: &[]u16, pen: &mut OutlinePen): !void;
export fn emitSingleContourF32(pts: &[]PointF32, flags: &[]PointFlags, pen: &mut OutlinePen): !void;
export fn emitScaledContoursF26Dot6(points: &[]PointI32, flags: &[]PointFlags, contourEnds: &[]u16, pen: &mut OutlinePen): !void;
export class HintingInstance {
    allocator: std.mem.Allocator,
    sizeVal: Size,
    modeVal: HintingMode,
    formatVal: OutlineGlyphFormat,
    ttEngineOpt: HintEngine?,
    autohintOpt: AutohintInstance?,
    useCffHinting: bool,
    fn new(allocator: std.mem.Allocator, outlines: OutlineGlyphCollection, sizeArg: Size, location: LocationRef, modeArg: HintingMode): !HintingInstance;
    fn deinit(_: auto);
    fn reconfigure(_: auto, outlines: OutlineGlyphCollection, sizeArg: Size, location: LocationRef, modeArg: HintingMode): !void;
    fn size(): Size;
    fn mode(): HintingMode;
    fn isAutohint(): bool;
}

export class OutlineGlyph {
    collection: OutlineGlyphCollection,
    gid: GlyphId,
    fn glyphId(): GlyphId;
    fn format(): OutlineGlyphFormat?;
    fn draw(allocator: std.mem.Allocator, settings: DrawSettings, pen: &mut OutlinePen): !AdjustedMetrics;
    fn drawWithHinting(allocator: std.mem.Allocator, location: LocationRef, hinting: &mut HintingInstance, pen: &mut OutlinePen): !AdjustedMetrics;
}

export class OutlineGlyphCollection {
    font: FontRef,
    formatOpt: OutlineGlyphFormat?,
    glyfOpt: GlyfOutlines?,
    cffOpt: CffOutlines?,
    varcOpt: VarcOutlines?,
    glyphCountVal: u32,
    fn new(font: FontRef): OutlineGlyphCollection;
    fn format(): OutlineGlyphFormat?;
    fn len(): u32;
    fn isEmpty(): bool;
    fn get(gid: GlyphId): OutlineGlyph?;
    fn drawUnhinted(allocator: std.mem.Allocator, gid: GlyphId, size: Size, location: LocationRef, pen: &mut OutlinePen): !AdjustedMetrics;
}

export class ScaledOutline {
    allocator: std.mem.Allocator,
    unscaled: std.ArrayListUnmanaged(PointI32),
    original: std.ArrayListUnmanaged(PointI32),
    points: std.ArrayListUnmanaged(PointI32),
    flags: std.ArrayListUnmanaged(PointFlags),
    touched: std.ArrayListUnmanaged(u8),
    contours: std.ArrayListUnmanaged(u16),
    hasInstructions: bool,
    glyphPointCount: usize,
    fn init(allocator: std.mem.Allocator): ScaledOutline;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn resizePoints(_: auto, totalPoints: usize): !void;
    fn asZone(_: auto): Zone;
    fn phantomPoints(): &[]PointI32;
    fn alignToLeftPhantom(_: auto);
}

export fn applySimpleGlyphDeltas(allocator: std.mem.Allocator, gvar: Gvar, gid: GlyphId, coords: &[]F2Dot14, points: &mut []PointI32, contourEnds: &[]u16): !void;
export fn computeCompositeGlyphDeltas(allocator: std.mem.Allocator, gvar: Gvar, gid: GlyphId, coords: &[]F2Dot14, outDeltas: &mut []PointI32): !void;
export fn interpolateUntouchedContour1D(orig: &[]i32, deltas: &mut []i32, touched: &[]bool, start: usize, end: usize);
export class GlyfOutlines {
    font: FontRef,
    loca: Loca,
    glyf: Glyf,
    hmtxOpt: Hmtx?,
    vmtxOpt: Vmtx?,
    gvarOpt: Gvar?,
    hvarOpt: Hvar?,
    vvarOpt: Vvar?,
    unitsPerEmVal: u16,
    glyphCountVal: u16,
    isScaledCompositeOffsetDefault: bool,
    fn new(font: FontRef): GlyfOutlines?;
    fn unitsPerEm(): u16;
    fn glyphCount(): u16;
    fn phantomPoints(gid: GlyphId, coords: &[]F2Dot14, bboxXMin: i16, bboxYMax: i16): [4]PointI32;
    fn draw(allocator: std.mem.Allocator, gid: GlyphId, size: Size, location: LocationRef, hintEngineOpt: (&mut HintEngine)?, pen: &mut OutlinePen): !AdjustedMetrics;
    fn loadGlyphRecursive(allocator: std.mem.Allocator, gid: GlyphId, coords: &[]F2Dot14, fixedScale: i32, isUnscaled: bool, hintEngineOpt: (&mut HintEngine)?, decycler: &mut GlyphDecycler, out: &mut ScaledOutline): !void;
    fn loadSimpleGlyph(allocator: std.mem.Allocator, gid: GlyphId, simple: SimpleGlyph, coords: &[]F2Dot14, fixedScale: i32, isUnscaled: bool, hintEngineOpt: (&mut HintEngine)?, out: &mut ScaledOutline): !void;
    fn loadCompositeGlyph(allocator: std.mem.Allocator, gid: GlyphId, comp: CompositeGlyph, coords: &[]F2Dot14, fixedScale: i32, isUnscaled: bool, hintEngineOpt: (&mut HintEngine)?, decycler: &mut GlyphDecycler, out: &mut ScaledOutline): !void;
}

export enum ProgramKind {
    font,
    controlValue,
    glyph
}

export class CallRecord {
    callerProgram: ProgramKind,
    returnPc: usize,
    currentCount: u32,
    calleeStartPc: usize,
    calleeEndPc: usize,
    calleeProgram: ProgramKind,
    defId: i32,
}

export class CallStack {
    records: [MAX_CALL_STACK_DEPTH]CallRecord,
    lenVal: usize,
    fn new(): CallStack;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn push(_: auto, rec: CallRecord): !void;
    fn pop(_: auto): !CallRecord;
    fn peekMut(_: auto): (&mut CallRecord)?;
    fn peek(): CallRecord?;
}

export class ProgramState {
    fontBytes: &[]u8,
    cvtBytes: &[]u8,
    glyphBytes: &[]u8,
    initial: ProgramKind,
    current: ProgramKind,
    pc: usize,
    endPc: usize,
    callStack: CallStack,
    fn new(fontBytes: &[]u8, cvtBytes: &[]u8, glyphBytes: &[]u8, initial: ProgramKind): ProgramState;
    fn bytecodeFor(kind: ProgramKind): &[]u8;
    fn currentBytecode(): &[]u8;
    fn isAtEnd(): bool;
    fn readByte(_: auto): !u8;
    fn readI16(_: auto): !i16;
    fn jumpRelative(_: auto, originPc: usize, delta: i32): !void;
    fn leave(_: auto): !bool;
}

export class ValueStack {
    values: std.ArrayListUnmanaged(i32),
    allocator: std.mem.Allocator,
    maxDepth: usize,
    isPedantic: bool,
    fn init(allocator: std.mem.Allocator, maxDepth: usize, isPedantic: bool): ValueStack;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(): &[]i32;
    fn push(_: auto, value: i32): !void;
    fn pop(_: auto): !i32;
    fn popUsize(_: auto): !usize;
    fn peek(): i32?;
    fn dup(_: auto): !void;
    fn swap(_: auto): !void;
    fn pushDepth(_: auto): !void;
    fn copyIndex(_: auto): !void;
    fn moveIndex(_: auto): !void;
    fn roll(_: auto): !void;
}

export fn mulDiv(a: i32, b: i32, c: i32): i32;
export fn mul26Dot6(a: i32, b: i32): i32;
export fn div26Dot6(a: i32, b: i32): i32;
export fn mulFix(a: i32, b: i32): i32;
export fn mulF2Dot14(a: i32, f2d14: i32): i32;
export fn dotProduct14(ax: i32, ay: i32, bx: i32, by: i32): i32;
export fn vectorLength(dx: i32, dy: i32): i32;
export fn normalizeVector14(dx: i32, dy: i32): [2]i32;
export fn floor26Dot6(val: i32): i32;
export fn ceil26Dot6(val: i32): i32;
export fn round26Dot6(val: i32): i32;
export fn absI32(val: i32): i32;
export enum RoundMode {
    toHalfGrid,
    toGrid,
    toDoubleGrid,
    downToGrid,
    upToGrid,
    super,
    super45,
    off
}

export class RoundState {
    mode: RoundMode,
    period: i32,
    phase: i32,
    threshold: i32,
    thresholdIsZero: bool,
    fn defaultVal(): RoundState;
    fn setSuper(_: auto, selector: i32);
    fn setSuper45(_: auto, selector: i32);
    fn decodePhaseAndThreshold(_: auto, selector: i32);
    fn round(distance: i32, compensation: i32): i32;
    fn roundSuper(distance: i32, compensation: i32): i32;
}

export enum ZonePointer {
    twilight = 0,
    glyph = 1
}

export enum CoordAxis {
    x,
    y,
    both
}

export class UnitVector {
    x: i32,
    y: i32,
    fn new(x: i32, y: i32): UnitVector;
    fn fromLine(dx: i32, dy: i32, perpendicular: bool): UnitVector;
    fn project(dx: i32, dy: i32): i32;
    fn dot(other: UnitVector): i32;
    fn isXAxis(): bool;
    fn isYAxis(): bool;
}

export class GraphicsState {
    rp0: usize,
    rp1: usize,
    rp2: usize,
    zp0: ZonePointer,
    zp1: ZonePointer,
    zp2: ZonePointer,
    freedomVector: UnitVector,
    projVector: UnitVector,
    dualProjVector: UnitVector,
    fvDotPv: i32,
    loop: u32,
    minDistance: i32,
    controlValueCutIn: i32,
    singleWidthCutIn: i32,
    singleWidthValue: i32,
    deltaBase: u16,
    deltaShift: u16,
    autoFlip: bool,
    roundState: RoundState,
    scanControl: u32,
    scanType: i32,
    instructControl: u8,
    backwardCompatibility: bool,
    isSubpixel: bool,
    isMono: bool,
    ppem: i32,
    pointSize: i32,
    scale: i32,
    iupX: bool,
    iupY: bool,
    fn defaultVal(): GraphicsState;
    fn updateProjection(_: auto);
    fn setProjVector(_: auto, v: UnitVector);
    fn setFreedomVector(_: auto, v: UnitVector);
    fn resetForGlyph(_: auto);
    fn moveDelta(distance: i32): [2]i32;
    fn isGridFitInhibited(): bool;
    fn isIupDone(): bool;
}

export class Zone {
    unscaled: []PointI32,
    original: []PointI32,
    points: []PointI32,
    flags: []PointFlags,
    touched: []u8,
    contours: &[]u16,
    fn empty(): Zone;
    fn len(): usize;
    fn point(idx: usize): !PointI32;
    fn originalPoint(idx: usize): !PointI32;
    fn touch(_: auto, idx: usize, gs: GraphicsState);
    fn movePoint(_: auto, idx: usize, distance: i32, gs: GraphicsState): !void;
    fn shiftPoint(_: auto, idx: usize, dx: i32, dy: i32, gs: GraphicsState): !void;
    fn projectDiff(p1: PointI32, p2: PointI32, gs: GraphicsState): i32;
    fn dualProjectDiff(p1: PointI32, p2: PointI32, gs: GraphicsState): i32;
    fn setOnCurve(_: auto, idx: usize, onCurve: bool): !void;
    fn flipOnCurve(_: auto, idx: usize): !void;
    fn untouch(_: auto, idx: usize, gs: GraphicsState): !void;
    fn interpolateUntouched(_: auto, isX: bool);
    fn iupContour(_: auto, start: usize, end: usize, isX: bool, touchMask: u8);
    fn iupInterpolateRange(_: auto, pStart: usize, pEnd: usize, ref1: usize, ref2: usize, isX: bool);
}

export class Cvt {
    values: std.ArrayListUnmanaged(i32),
    allocator: std.mem.Allocator,
    isPedantic: bool,
    fn init(allocator: std.mem.Allocator, isPedantic: bool): Cvt;
    fn deinit(_: auto);
    fn len(): usize;
    fn load(_: auto, cvtDataOpt: FontData?, cvarOpt: Cvar?, coords: &[]F2Dot14, scale: i32): !void;
    fn get(index: usize): !i32;
    fn set(_: auto, index: usize, value: i32): !void;
    fn addDelta(_: auto, index: usize, delta: i32): !void;
}

export class Storage {
    values: std.ArrayListUnmanaged(i32),
    allocator: std.mem.Allocator,
    isPedantic: bool,
    fn init(allocator: std.mem.Allocator, count: usize, isPedantic: bool): !Storage;
    fn deinit(_: auto);
    fn len(): usize;
    fn get(index: usize): !i32;
    fn set(_: auto, index: usize, value: i32): !void;
}

export class Definition {
    program: ProgramKind,
    startPc: usize,
    endPc: usize,
    key: i32,
    isValid: bool,
}

export class DefinitionMap {
    entries: std.ArrayListUnmanaged(Definition),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): DefinitionMap;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn define(_: auto, key: i32, program: ProgramKind, startPc: usize, endPc: usize): !void;
    fn get(key: i32): Definition?;
}

export fn inlineOperandBytes(code: &[]u8, pcAfterOpcode: usize, opcode: u8): !usize;
export fn skipConditionalBranch(prog: &mut ProgramState, stopAtElse: bool): !void;
export fn scanFunctionBodyEnd(prog: &mut ProgramState): !usize;
export fn execPush(opcode: u8, prog: &mut ProgramState, stack: &mut ValueStack): !void;
export fn execCoreOpcode(opcode: u8, opcodePc: usize, prog: &mut ProgramState, stack: &mut ValueStack, gs: &mut GraphicsState, cvt: &mut Cvt, storage: &mut Storage, fdefs: &mut DefinitionMap, idefs: &mut DefinitionMap): !bool;
export fn execOutlineOpcode(opcode: u8, stack: &mut ValueStack, gs: &mut GraphicsState, cvt: &mut Cvt, twilight: &mut Zone, glyph: &mut Zone): !bool;
export class HintEngine {
    allocator: std.mem.Allocator,
    stack: ValueStack,
    gs: GraphicsState,
    defaultGs: GraphicsState,
    cvt: Cvt,
    storage: Storage,
    fdefs: DefinitionMap,
    idefs: DefinitionMap,
    fpgmBytes: &[]u8,
    prepBytes: &[]u8,
    twilightOrig: std.ArrayListUnmanaged(PointI32),
    twilightPts: std.ArrayListUnmanaged(PointI32),
    twilightFlags: std.ArrayListUnmanaged(PointFlags),
    twilightTouched: std.ArrayListUnmanaged(u8),
    fpgmExecuted: bool,
    prepExecuted: bool,
    isPedantic: bool,
    fn init(allocator: std.mem.Allocator, isPedantic: bool): !HintEngine;
    fn deinit(_: auto);
    fn ensureTwilightSize(_: auto, count: usize): !void;
    fn twilightZone(_: auto): Zone;
    fn configure(_: auto, font: FontRef, size: Size, location: LocationRef, target: Target): !void;
    fn hintGlyph(_: auto, glyphProgram: &[]u8, glyphZone: &mut Zone): !void;
    fn runStandalone(_: auto, bytecode: &[]u8, glyphZone: &mut Zone): !void;
    fn runProgram(_: auto, initial: ProgramKind, glyphBytes: &[]u8, glyphZone: &mut Zone): !void;
}

export fn fixedMul(a: i32, b: i32): i32;
export fn fixedDiv(a: i32, b: i32): i32;
export fn fixedRound(v: i32): i32;
export fn fixedFloor(v: i32): i32;
export fn fixedCeil(v: i32): i32;
export fn fixedFrac(v: i32): i32;
export fn fixedToF32(v: i32): f32;
export fn f32ToFixed(v: f32): i32;
export class BlueZone {
    isBottom: bool,
    csBottomEdge: i32,
    csTopEdge: i32,
    csFlatEdge: i32,
    dsFlatEdge: i32,
    fn zero(): BlueZone;
    fn contains(csCoord: i32, fuzzVal: i32): bool;
}

export class BlueZones {
    zones: [MAX_BLUE_ZONES]BlueZone,
    count: usize,
    suppressOvershoot: bool,
    blueScale: i32,
    blueShift: i32,
    blueFuzz: i32,
    scaleY: i32,
    darkenY: i32,
    fn empty(): BlueZones;
    fn fromPrivateDict(pd: PrivateDict, scaleY: i32, darkenY: i32): BlueZones;
    fn addZone(_: auto, csBottom: i32, csTop: i32, isBottom: bool);
    fn captureStem(csBottom: i32, csTop: i32, outDsBottom: &mut i32, outDsTop: &mut i32, outBottomLocked: &mut bool, outTopLocked: &mut bool);
    fn snapToZone(z: BlueZone, csCoord: i32): i32;
}

export class StemHint {
    isGhost: bool,
    minCoord: i32,
    maxCoord: i32,
    isActive: bool,
    isUsed: bool,
    fn new(minCoord: i32, maxCoord: i32, isGhost: bool): StemHint;
    fn width(): i32;
}

export class HintMask {
    bytes: [12]u8,
    bitCount: usize,
    isValid: bool,
    fn allActive(count: usize): HintMask;
    fn fromBytes(src: &[]u8, count: usize): HintMask;
    fn isSet(index: usize): bool;
    fn setBit(_: auto, index: usize, value: bool);
}

export class HintEdge {
    csCoord: i32,
    dsCoord: i32,
    scale: i32,
    isLocked: bool,
    isGhost: bool,
    isBottom: bool,
    stemIndex: u16,
    fn zero(): HintEdge;
}

export class HintMap {
    edges: [MAX_HINT_EDGES]HintEdge,
    edgeCount: usize,
    scale: i32,
    darkenAmount: i32,
    isValid: bool,
    fn init(scale: i32, darkenAmount: i32): HintMap;
    fn clear(_: auto);
    fn len(): usize;
    fn build(_: auto, stems: &[]StemHint, mask: HintMask, blues: BlueZones);
    fn insertStem(_: auto, st: StemHint, stemIndex: u16, blues: BlueZones);
    fn adjustEdges(_: auto);
    fn map(csCoord: i32): i32;
}

export class HintParams {
    scaleX: i32,
    scaleY: i32,
    darkenX: i32,
    darkenY: i32,
    blues: BlueZones,
    isHinted: bool,
    fn fromPrivateDict(pd: PrivateDict, scaleX: i32, scaleY: i32, isHinted: bool): HintParams;
    fn unhinted(scaleX: i32, scaleY: i32): HintParams;
}

export fn computeDarkeningAmount(scale: i32, stdWidth: i32): i32;
export class HintState {
    params: HintParams,
    hStems: [MAX_STEM_HINTS]StemHint,
    hStemCount: usize,
    vStems: [MAX_STEM_HINTS]StemHint,
    vStemCount: usize,
    hMap: HintMap,
    fn init(params: HintParams): HintState;
    fn addHStem(_: auto, csMin: i32, csMax: i32);
    fn addVStem(_: auto, csMin: i32, csMax: i32);
    fn rebuildMap(_: auto, maskOpt: HintMask?);
    fn hintPoint(csX: i32, csY: i32): [2]f32;
    fn emitToPen(_: auto, sink: CharStringSink, pen: &mut OutlinePen): !void;
}

export class CffSubfont {
    indexVal: u16,
    subfont: Subfont,
    hintParams: HintParams,
    isCff2: bool,
    fn index(): u16;
    fn privateDict(): PrivateDict;
    fn hintingParams(): HintParams;
}

export class CffOutlines {
    cffRef: CffFontRef,
    hmtxOpt: Hmtx?,
    hvarOpt: Hvar?,
    unitsPerEmVal: u16,
    glyphCountVal: u32,
    isCff2Val: bool,
    fn new(font: FontRef): CffOutlines?;
    fn format(): OutlineGlyphFormat;
    fn isCff2(): bool;
    fn unitsPerEm(): u16;
    fn glyphCount(): u32;
    fn subfontCount(): u16;
    fn subfontIndex(gid: GlyphId): u16;
    fn subfont(subfontIdx: u16, size: Size, location: LocationRef, isHinted: bool): !CffSubfont;
    fn draw(allocator: std.mem.Allocator, gid: GlyphId, size: Size, location: LocationRef, isHinted: bool, pen: &mut OutlinePen): !AdjustedMetrics;
    fn drawWithSubfont(allocator: std.mem.Allocator, gid: GlyphId, sf: CffSubfont, size: Size, location: LocationRef, pen: &mut OutlinePen): !AdjustedMetrics;
}

export enum ScriptGroup {
    defaultGroup,
    cjk,
    indic
}

export enum ScriptId {
    latin = 0,
    greek = 1,
    cyrillic = 2,
    arabic = 3,
    armenian = 4,
    bengali = 5,
    cherokee = 6,
    coptic = 7,
    devanagari = 8,
    ethiopic = 9,
    georgian = 10,
    gujarati = 11,
    gurmukhi = 12,
    hebrew = 13,
    kannada = 14,
    khmer = 15,
    khmerSymbols = 16,
    lao = 17,
    malayalam = 18,
    myanmar = 19,
    oriya = 20,
    sinhala = 21,
    tamil = 22,
    telugu = 23,
    thai = 24,
    cjk = 25,
    hangul = 26,
    adlam = 27,
    avestan = 28,
    bamum = 29,
    buhid = 30,
    chakma = 31,
    deseret = 32,
    glagolitic = 33,
    kayahLi = 34,
    lisu = 35,
    mongolian = 36,
    nko = 37,
    olChiki = 38,
    osage = 39,
    osmanya = 40,
    saurashtra = 41,
    shavian = 42,
    sundanese = 43,
    taiViet = 44,
    tifinagh = 45,
    vai = 46,
    none = 47
}

export class BlueProperty {
    bits: u16,
    fn isTop(): bool;
    fn isXHeight(): bool;
    fn isNeutral(): bool;
    fn isLong(): bool;
    fn isCjkHoriz(): bool;
}

export class BlueZoneSpec {
    chars: &[]u21,
    properties: BlueProperty,
}

export class ScriptClass {
    id: ScriptId,
    name: &[]u8,
    group: ScriptGroup,
    tag: Tag,
    standardChars: [3]u21,
    hintTopToBottom: bool,
    fn forId(id: ScriptId): ScriptClass;
}

export fn blueZoneSpecsForScript(scriptId: ScriptId): &[]BlueZoneSpec;
export class ScriptRange {
    first: u32,
    last: u32,
    script: ScriptId,
    isNonBase: bool,
}

export fn scriptForCodepoint(codepoint: u32): ScriptId;
export fn isNonBaseCodepoint(codepoint: u32): bool;
export class GlyphStyle {
    bits: u16,
    fn new(script: ScriptId, nonBaseFlag: bool, digitFlag: bool): GlyphStyle;
    fn isUnassigned(): bool;
    fn scriptId(): ScriptId;
    fn isNonBase(): bool;
    fn isDigit(): bool;
}

export class GlyphStyleMap {
    styles: std.ArrayListUnmanaged(GlyphStyle),
    allocator: std.mem.Allocator,
    defaultScript: ScriptId,
    fn build(allocator: std.mem.Allocator, font: FontRef): !GlyphStyleMap;
    fn deinit(_: auto);
    fn get(gid: GlyphId): GlyphStyle;
}

export class Scale {
    xScale: i32,
    yScale: i32,
    xDelta: i32,
    yDelta: i32,
    unitsPerEm: u16,
    ppem: f32,
    flags: u32,
    fn new(size: Size, unitsPerEm: u16, isLight: bool): Scale;
    fn isHorizontalHinted(): bool;
    fn isVerticalHinted(): bool;
    fn scaleX(val: i32): i32;
    fn scaleY(val: i32): i32;
}

export class ScaledWidth {
    org: i32,
    cur: i32,
    fit: i32,
    fn zero(): ScaledWidth;
}

export class ScaledBlue {
    refOrg: i32,
    refCur: i32,
    refFit: i32,
    shootOrg: i32,
    shootCur: i32,
    shootFit: i32,
    properties: BlueProperty,
    isActive: bool,
    fn zero(): ScaledBlue;
}

export class ScaledAxisMetrics {
    dim: u8,
    scale: i32,
    delta: i32,
    widths: [MAX_AUTOHINT_WIDTHS]ScaledWidth,
    widthCount: usize,
    edgeDistanceThreshold: i32,
    standardWidth: i32,
    extraLight: bool,
    fn init(dim: u8, scale: i32): ScaledAxisMetrics;
    fn snapWidth(width: i32): i32;
    fn computeStemWidth(dist: i32, isSerif: bool, isBase: bool): i32;
}

export class ScaledStyleMetrics {
    scriptId: ScriptId,
    scale: Scale,
    axes: [2]ScaledAxisMetrics,
    blues: [MAX_AUTOHINT_BLUES]ScaledBlue,
    blueCount: usize,
    hasBlues: bool,
    fn init(scriptId: ScriptId, scale: Scale, unscaledWidthsX: &[]i32, unscaledWidthsY: &[]i32, unscaledBlues: &[]ScaledBlue): ScaledStyleMetrics;
    fn scaleBlues(_: auto);
    fn scaleAxisWidths(_: auto, dim: usize, unscaledWidths: &[]i32);
    fn snapToBlue(orgY: i32, isTopEdge: bool): i32?;
}

export fn clusterWidths(rawWidths: &[]i32, unitsPerEm: u16, out: &mut [MAX_AUTOHINT_WIDTHS]i32): usize;
export enum Direction {
    none = 0,
    right = 1,
    left = -1,
    up = 2,
    down = -2
}

export class AutohintPointFlags {
    bits: u16,
    fn isOnCurve(): bool;
    fn isOffCurve(): bool;
    fn isWeak(): bool;
    fn isTouchedX(): bool;
    fn isTouchedY(): bool;
}

export class AutohintPoint {
    fx: i32,
    fy: i32,
    ox: i32,
    oy: i32,
    x: i32,
    y: i32,
    inDir: Direction,
    outDir: Direction,
    prev: u16,
    next: u16,
    flags: AutohintPointFlags,
    fn orgCoord(dim: u8): i32;
    fn scaledCoord(dim: u8): i32;
    fn curCoord(dim: u8): i32;
    fn setCurCoord(_: auto, dim: u8, val: i32);
}

export class AutohintContour {
    start: usize,
    end: usize,
    isClockwise: bool,
}

export class AutohintOutline {
    allocator: std.mem.Allocator,
    points: std.ArrayListUnmanaged(AutohintPoint),
    contours: std.ArrayListUnmanaged(AutohintContour),
    unitsPerEm: u16,
    orientationFillRight: bool,
    fn init(allocator: std.mem.Allocator, unitsPerEm: u16): AutohintOutline;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn loadFromPen(_: auto, pen: OutlinePen, scale: Scale): !void;
    fn appendPoint(_: auto, fxF: f32, fyF: f32, flagBits: u16, scale: Scale): !void;
    fn finishContour(_: auto, start: usize): !void;
    fn computeDirectionsAndFlags(_: auto);
    fn emitToPen(pen: &mut OutlinePen): !void;
}

export class Segment {
    flags: u8,
    dir: Direction,
    pos: i16,
    minCoord: i16,
    maxCoord: i16,
    firstIdx: u16,
    lastIdx: u16,
    linkIdx: u16,
    serifIdx: u16,
    edgeIdx: u16,
    score: i32,
    lenVal: i32,
    fn isRound(): bool;
    fn hasLink(): bool;
}

export class Edge {
    fpos: i16,
    opos: i32,
    pos: i32,
    dir: Direction,
    flags: u8,
    linkIdx: u16,
    serifIdx: u16,
    blueEdgePos: i32?,
    firstSegIdx: u16,
    segCount: u16,
    fn isDone(): bool;
    fn markDone(_: auto);
    fn isRound(): bool;
    fn hasBlue(): bool;
    fn hasLink(): bool;
    fn hasSerif(): bool;
}

export class AxisHints {
    allocator: std.mem.Allocator,
    dim: u8,
    majorDir: Direction,
    segments: std.ArrayListUnmanaged(Segment),
    edges: std.ArrayListUnmanaged(Edge),
    fn init(allocator: std.mem.Allocator, dim: u8): AxisHints;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn computeSegments(_: auto, outline: AutohintOutline): !void;
    fn linkSegments(_: auto, maxWidth: i32);
    fn computeEdges(_: auto, axisMetrics: ScaledAxisMetrics, styleMetrics: ScaledStyleMetrics): !void;
}

export fn hintAxisEdges(axis: &mut AxisHints, axisMetrics: ScaledAxisMetrics);
export fn alignEdgePoints(outline: &mut AutohintOutline, axis: AxisHints);
export fn alignStrongPoints(outline: &mut AutohintOutline, axis: AxisHints);
export fn alignWeakPoints(outline: &mut AutohintOutline, dim: u8);
export class AutohintInstance {
    allocator: std.mem.Allocator,
    unitsPerEm: u16,
    scale: Scale,
    styleMetrics: ScaledStyleMetrics,
    styleMap: GlyphStyleMap,
    fn new(allocator: std.mem.Allocator, font: FontRef, size: Size, target: Target): !AutohintInstance;
    fn deinit(_: auto);
    fn hintOutline(gid: GlyphId, unscaledPen: OutlinePen, outPen: &mut OutlinePen): !void;
}

export fn decomposedToAffine(dt: DecomposedTransform): Transform;
export fn evalMultiVarDeltas(store: MultiItemVariationStore, varIdx: u32, coords: &[]F2Dot14, outDeltas: &mut []f32);
export fn emitTransformedPen(srcPen: OutlinePen, mat: Transform, dstPen: &mut OutlinePen): !void;
export class VarcOutlines {
    font: FontRef,
    varc: Varc,
    glyfOpt: GlyfOutlines?,
    cffOpt: CffOutlines?,
    unitsPerEmVal: u16,
    fn new(font: FontRef): VarcOutlines?;
    fn contains(gid: GlyphId): bool;
    fn draw(allocator: std.mem.Allocator, gid: GlyphId, size: Size, location: LocationRef, pen: &mut OutlinePen): !AdjustedMetrics;
    fn drawRecursive(allocator: std.mem.Allocator, gid: GlyphId, location: LocationRef, parentTransform: Transform, decycler: &mut GlyphDecycler, pen: &mut OutlinePen): !void;
}

export class Context {
    allocator: std.mem.Allocator,
    locationBuf: Location,
    fn new(allocator: std.mem.Allocator): Context;
    fn deinit(_: auto);
    fn newScaler(_: auto, font: FontRef): ScalerBuilder;
}

export class ScalerBuilder {
    ctx: &mut Context,
    font: FontRef,
    sizeVal: Size,
    hintingVal: HintingMode,
    normalizedOpt: LocationRef?,
    fn size(_: auto, sizeArg: Size): &mut ScalerBuilder;
    fn hint(_: auto, mode: HintingMode): &mut ScalerBuilder;
    fn normalizedCoords(_: auto, coords: &[]NormalizedCoord): &mut ScalerBuilder;
    fn variationSettings(_: auto, settings: &[]VariationSetting): !&mut ScalerBuilder;
    fn build(_: auto): !Scaler;
}

export class Scaler {
    allocator: std.mem.Allocator,
    outlines: OutlineGlyphCollection,
    sizeVal: Size,
    locationVal: LocationRef,
    hintingVal: HintingMode,
    hintInstOpt: HintingInstance?,
    fn deinit(_: auto);
    fn size(): Size;
    fn location(): LocationRef;
    fn hintingMode(): HintingMode;
    fn outline(_: auto, gid: GlyphId, pen: &mut OutlinePen): !AdjustedMetrics;
}

export class VerticalMetrics {
    ascent: f32,
    descent: f32,
    lineGap: f32,
    advanceHeightMax: f32,
    defaultVertOriginY: f32?,
    hasVhea: bool,
    fn new(font: FontRef, size: Size, location: LocationRef): VerticalMetrics;
    fn glyphVertOriginY(font: FontRef, gid: GlyphId, size: Size): f32?;
}

export class CaretMetrics {
    slopeRise: i16,
    slopeRun: i16,
    offset: f32,
    fn horizontal(font: FontRef, size: Size, location: LocationRef): CaretMetrics?;
    fn angleDegrees(): f32;
}

export class GaspRecommendation {
    gridFit: bool,
    doGray: bool,
    symmetricGridFit: bool,
    symmetricSmoothing: bool,
    hasGaspTable: bool,
    fn forPpem(font: FontRef, ppem: u16): GaspRecommendation;
}

export class FontSummary {
    unitsPerEm: u16,
    glyphCount: u16,
    tableCount: usize,
    isVariable: bool,
    axisCount: usize,
    hasGlyf: bool,
    hasCff: bool,
    hasCff2: bool,
    hasColr: bool,
    hasBitmap: bool,
    hasVarc: bool,
    attributes: Attributes,
    fn inspect(font: FontRef): FontSummary;
}

export class ReverseCharmap {
    codepoints: std.ArrayListUnmanaged(u32),
    allocator: std.mem.Allocator,
    mappedCount: usize,
    fn build(allocator: std.mem.Allocator, font: FontRef): !ReverseCharmap;
    fn deinit(_: auto);
    fn codepointFor(gid: GlyphId): u32?;
    fn mappedGlyphCount(): usize;
}

export class ScriptCoverageProfile {
    counts: [48]usize,
    totalMapped: usize,
    fn compute(font: FontRef): ScriptCoverageProfile;
    fn countFor(script: ScriptId): usize;
    fn dominantScript(): ScriptId;
}

export class FontHealthReport {
    hasHead: bool,
    hasMaxp: bool,
    hasHhea: bool,
    hasHmtx: bool,
    hasCmap: bool,
    hasName: bool,
    hasPost: bool,
    hasOs2: bool,
    hasOutlines: bool,
    validChecksums: usize,
    totalTables: usize,
    fn check(font: FontRef): FontHealthReport;
    fn isMinimallyValid(): bool;
}

export class ResolvedAxisLabel {
    valueNameId: NameId,
    isElidable: bool,
    isOlderSiblingAttribute: bool,
}

export fn matchStatAxisValue(font: FontRef, axisTag: Tag, userValue: f32): ResolvedAxisLabel?;
export class NearestInstanceMatch {
    instance: NamedInstance,
    squaredDistance: f32,
}

export fn findNearestNamedInstance(font: FontRef, targetLocation: LocationRef): NearestInstanceMatch?;
export class DecodedRgbaImage {
    width: u32,
    height: u32,
    pixels: []u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn pixelAt(x: u32, y: u32): [4]u8?;
}

export class PngHeaderInfo {
    width: u32,
    height: u32,
    bitDepth: u8,
    colorType: u8,
    fn parse(bytes: &[]u8): PngHeaderInfo?;
}

export fn decodeRawBitmapToRgba(allocator: std.mem.Allocator, data: BitmapData, foregroundRgba: [4]u8): !DecodedRgbaImage?;
export fn resolveSbixDupeGlyph(strike: SbixStrike, gid: GlyphId16): SbixGlyph?;
export class SfntTableEntry {
    tag: Tag,
    data: &[]u8,
}

export fn computeTableChecksum(bytes: &[]u8): u32;
export class SfntBuilder {
    allocator: std.mem.Allocator,
    sfntVersion: u32,
    tables: std.ArrayListUnmanaged(SfntTableEntry),
    fn initTrueType(allocator: std.mem.Allocator): SfntBuilder;
    fn initOpenTypeCff(allocator: std.mem.Allocator): SfntBuilder;
    fn deinit(_: auto);
    fn addTable(_: auto, tag: Tag, data: &[]u8): !void;
    fn build(_: auto): ![]u8;
}

export class BoundsEvaluator {
    transformStack: [MAX_BOUNDS_STACK]Transform,
    transformDepth: usize,
    clipStack: [MAX_BOUNDS_STACK]BoundingBoxF32?,
    clipDepth: usize,
    hasBounds: bool,
    unionBox: BoundingBoxF32,
    fn init(): BoundsEvaluator;
    fn currentTransform(): Transform;
    fn processOp(_: auto, op: ColorOp, metrics: GlyphMetrics);
    fn unionWith(_: auto, box: BoundingBoxF32);
    fn result(): BoundingBoxF32?;
}

export fn computeColorGlyphBounds(allocator: std.mem.Allocator, font: FontRef, colorGlyph: ColorGlyph, location: LocationRef, size: Size): !BoundingBoxF32?;
export class PaletteResolver {
    cpalOpt: Cpal?,
    paletteIndex: u16,
    foreground: ColorRecord,
    fn new(cpalOpt: Cpal?, paletteIndex: u16, foreground: ColorRecord): PaletteResolver;
    fn resolve(entryIndex: u16, alphaMul: f32): ColorRecord;
}

export fn compositeModeToCss(mode: CompositeMode): &[]u8;
export fn extendToSvgSpread(ext: Extend): &[]u8;
export fn serializeColorOpsToSvg(allocator: std.mem.Allocator, painter: ColorPainter, palette: PaletteResolver): ![]u8;
export class RgbaF32 {
    r: f32,
    g: f32,
    b: f32,
    a: f32,
    fn fromRecord(rec: ColorRecord): RgbaF32;
    fn toU8(): [4]u8;
    fn lerpPremul(other: RgbaF32, tIn: f32): RgbaF32;
}

export fn applyExtend(t: f32, extend: Extend): f32;
export fn sampleColorLine(stops: &[]ColorStop, extend: Extend, tRaw: f32, palette: PaletteResolver): RgbaF32;
export fn sampleBrushAt(brush: Brush, x: f32, y: f32, palette: PaletteResolver): RgbaF32;
export fn compositeRgba(src: RgbaF32, dst: RgbaF32, mode: CompositeMode): RgbaF32;
export fn compositeFullRgba(src: RgbaF32, dst: RgbaF32, mode: CompositeMode): RgbaF32;
export class DropoutMode {
    scanControl: u32,
    scanType: i32,
    fn defaultVal(): DropoutMode;
    fn isEnabled(ppem: i32, isRotated: bool, isStretched: bool): bool;
    fn excludesStubs(): bool;
    fn isSmart(): bool;
}

export class ClearTypeState {
    enabled: bool,
    symmetricalSmoothing: bool,
    backwardCompatibility: bool,
    nativeClearType: bool,
    isComposite: bool,
    iupX: bool,
    iupY: bool,
    inhibitPostIupShpix: bool,
    inhibitXDelta: bool,
    fn fromTarget(target: Target): ClearTypeState;
    fn resetForGlyph(_: auto, isComposite: bool);
    fn setNativeClearType(_: auto, active: bool);
    fn inBackwardCompatibility(): bool;
    fn isPostIup(): bool;
    fn inhibitMoveX(): bool;
    fn inhibitMoveY(isShpix: bool, isTwilight: bool): bool;
    fn getInfoResponse(selector: i32, isRotated: bool, isStretched: bool): i32;
}

export enum VectorAxis {
    x,
    y,
    arbitrary
}

export class ProjectionState {
    proj: UnitVector,
    dualProj: UnitVector,
    freedom: UnitVector,
    fvDotPv: i32,
    projAxis: VectorAxis,
    dualAxis: VectorAxis,
    freedomAxis: VectorAxis,
    fn defaultVal(): ProjectionState;
    fn classifyAxis(v: UnitVector): VectorAxis;
    fn setProj(_: auto, v: UnitVector);
    fn setFreedom(_: auto, v: UnitVector);
    fn setDualProj(_: auto, v: UnitVector);
    fn recomputeDot(_: auto);
    fn project(dx: i32, dy: i32): i32;
    fn dualProject(dx: i32, dy: i32): i32;
    fn computeMove(distance: i32, ct: ClearTypeState, isShpix: bool, isTwilight: bool): [2]i32;
}

export class CowSlice {
    base: &[]i32,
    owned: std.ArrayListUnmanaged(i32),
    allocator: std.mem.Allocator,
    isMutated: bool,
    fn fromBase(allocator: std.mem.Allocator, base: &[]i32): CowSlice;
    fn deinit(_: auto);
    fn len(): usize;
    fn get(index: usize): i32?;
    fn set(_: auto, index: usize, value: i32): !void;
    fn reset(_: auto);
}

export fn opcodeMnemonic(opcode: u8): &[]u8;
export class ProgramStats {
    instructionCount: usize,
    fdefCount: usize,
    idefCount: usize,
    callCount: usize,
    ifCount: usize,
    maxIfDepth: usize,
    iupCount: usize,
    deltaCount: usize,
    isBalanced: bool,
    fn analyze(bytecode: &[]u8): ProgramStats;
}

export fn disassembleBytecode(allocator: std.mem.Allocator, bytecode: &[]u8): ![]u8;
export enum DistanceColor {
    gray = 0,
    black = 1,
    white = 2,
    reserved = 3
}

export class EngineCompensation {
    gray: i32,
    black: i32,
    white: i32,
    fn forColor(color: DistanceColor): i32;
    fn roundWithColor(rs: RoundState, distance: i32, color: DistanceColor): i32;
}

export fn execGetVariation(coords: &[]F2Dot14, stack: &mut ValueStack): !void;
export fn execGetData(stack: &mut ValueStack): !void;
export class BytecodeBuilder {
    bytes: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): BytecodeBuilder;
    fn deinit(_: auto);
    fn slice(): &[]u8;
    fn len(): usize;
    fn op(_: auto, opcode: u8): !void;
    fn pushInt(_: auto, v: i16): !void;
    fn pushBytes(_: auto, vals: &[]u8): !void;
    fn pushWords(_: auto, vals: &[]i16): !void;
    fn svtcaY(_: auto): !void;
    fn svtcaX(_: auto): !void;
    fn rtg(_: auto): !void;
    fn rthg(_: auto): !void;
    fn rtdg(_: auto): !void;
    fn rdtg(_: auto): !void;
    fn rutg(_: auto): !void;
    fn roff(_: auto): !void;
    fn dup(_: auto): !void;
    fn pop(_: auto): !void;
    fn swap(_: auto): !void;
    fn add(_: auto): !void;
    fn sub(_: auto): !void;
    fn mul(_: auto): !void;
    fn div(_: auto): !void;
    fn mdap(_: auto, roundFlag: bool): !void;
    fn miap(_: auto, roundFlag: bool): !void;
    fn shpix(_: auto): !void;
    fn iupY(_: auto): !void;
    fn iupX(_: auto): !void;
    fn fdef(_: auto): !void;
    fn endf(_: auto): !void;
    fn call(_: auto): !void;
    fn loopCall(_: auto): !void;
    fn ifOp(_: auto): !void;
    fn elseOp(_: auto): !void;
    fn eifOp(_: auto): !void;
}

export fn movePointClearType(zone: &mut Zone, idx: usize, distance: i32, proj: ProjectionState, ct: ClearTypeState, isShpix: bool, isTwilight: bool): !void;
export fn computeMdrpDistance(opcode: u8, origDistRaw: i32, gs: GraphicsState, comp: EngineCompensation): i32;
export fn computeMirpDistance(opcode: u8, origDist: i32, cvtDistRaw: i32, sameZone: bool, gs: GraphicsState, comp: EngineCompensation): i32;
export class HintSnapshot {
    allocator: std.mem.Allocator,
    cvtBase: []i32,
    storageBase: []i32,
    cvtCow: CowSlice,
    storageCow: CowSlice,
    savedGs: GraphicsState,
    fn capture(allocator: std.mem.Allocator, cvt: Cvt, storage: Storage, gs: GraphicsState): !HintSnapshot;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn restoreIntoEngine(engine: &mut HintEngine);
}

export class HintInstanceKey {
    ppemBits: u32,
    targetIsMono: bool,
    locationHash: u64,
    fn compute(size: Size, location: LocationRef, target: Target): HintInstanceKey;
    fn eql(other: HintInstanceKey): bool;
}

export class HintEngineCache {
    engine: HintEngine,
    lastKey: HintInstanceKey?,
    hits: usize,
    misses: usize,
    fn init(allocator: std.mem.Allocator): !HintEngineCache;
    fn deinit(_: auto);
    fn getOrConfigure(_: auto, font: FontRef, size: Size, location: LocationRef, target: Target): !&mut HintEngine;
}

export enum OpcodeCategory {
    vector,
    referencePoint,
    zonePointer,
    rounding,
    push,
    stack,
    storage,
    cvt,
    arithmetic,
    logical,
    controlFlow,
    definition,
    outlineMove,
    delta,
    misc,
    reserved
}

export class OpcodeSpec {
    opcode: u8,
    name: &[]u8,
    category: OpcodeCategory,
    pops: i8,
    pushes: i8,
    mutatesPoints: bool,
}

export fn opcodeSpec(opcode: u8): OpcodeSpec;
export fn estimatePeakStackDepth(bytecode: &[]u8): usize;
export class TwilightZone {
    allocator: std.mem.Allocator,
    original: std.ArrayListUnmanaged(PointI32),
    points: std.ArrayListUnmanaged(PointI32),
    flags: std.ArrayListUnmanaged(PointFlags),
    touched: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator, pointCount: usize): !TwilightZone;
    fn deinit(_: auto);
    fn resize(_: auto, count: usize): !void;
    fn clear(_: auto);
    fn len(): usize;
    fn asZone(_: auto): Zone;
}

export class PhantomMetrics {
    pp0: PointI32,
    pp1: PointI32,
    pp2: PointI32,
    pp3: PointI32,
    fn fromSlice(slice: &[]PointI32): PhantomMetrics?;
    fn roundHorizontal(_: auto);
    fn advanceWidthF26Dot6(): i32;
    fn advanceWidthPx(): f32;
    fn lsbPx(): f32;
    fn advanceHeightF26Dot6(): i32;
    fn advanceHeightPx(): f32;
}

export class NormalizedFontMatrix {
    scale: i32,
    transform: Transform,
    isStandard: bool,
    fn standard(): NormalizedFontMatrix;
    fn fromRaw(raw: [6]f64, ppem: f32, unitsPerEm: u16): NormalizedFontMatrix;
    fn multiplyRaw(top: [6]f64, sub: [6]f64): [6]f64;
}

export class DarkeningParams {
    x1: i32,
    y1: i32,
    x2: i32,
    y2: i32,
    x3: i32,
    y3: i32,
    x4: i32,
    y4: i32,
    fn evaluate(scale: i32, stdWidth: i32): i32;
}

export class CffCharStringHinter {
    isCff2: bool,
    globalSubrs: CffIndex,
    localSubrs: CffIndex,
    hintState: HintState,
    stack: [CFF_STACK_MAX]i32,
    stackLen: usize,
    curX: i32,
    curY: i32,
    isOpen: bool,
    hasSeenWidth: bool,
    stemCoordHint: i32,
    totalStems: usize,
    maskByteCount: usize,
    fn init(isCff2: bool, globalSubrs: CffIndex, localSubrs: CffIndex, params: HintParams): CffCharStringHinter;
    fn push(_: auto, val: i32): !void;
    fn clearStack(_: auto);
    fn consumeWidth(_: auto, isOddExpected: bool): usize;
    fn processHStems(_: auto);
    fn processVStems(_: auto);
    fn emitMoveTo(_: auto, dx: i32, dy: i32, pen: &mut OutlinePen): !void;
    fn emitLineTo(_: auto, dx: i32, dy: i32, pen: &mut OutlinePen): !void;
    fn emitCurveTo(_: auto, dx1: i32, dy1: i32, dx2: i32, dy2: i32, dx3: i32, dy3: i32, pen: &mut OutlinePen): !void;
    fn evaluate(_: auto, bytes: &[]u8, pen: &mut OutlinePen): !void;
    fn evalSubr(_: auto, bytes: &[]u8, depth: usize, pen: &mut OutlinePen): !void;
}

export fn execCff2Blend(stack: &mut []i32, stackLen: &mut usize, blendState: BlendState): !void;
export fn execRCurveLine(args: &[]i32, curX: &mut i32, curY: &mut i32, hintState: &mut HintState, pen: &mut OutlinePen): !void;
export fn execRLineCurve(args: &[]i32, curX: &mut i32, curY: &mut i32, hintState: &mut HintState, pen: &mut OutlinePen): !void;
export fn execVvCurveTo(args: &[]i32, curX: &mut i32, curY: &mut i32, hintState: &mut HintState, pen: &mut OutlinePen): !void;
export fn execHhCurveTo(args: &[]i32, curX: &mut i32, curY: &mut i32, hintState: &mut HintState, pen: &mut OutlinePen): !void;
export fn execAlternatingCurveTo(args: &[]i32, startHorizontal: bool, curX: &mut i32, curY: &mut i32, hintState: &mut HintState, pen: &mut OutlinePen): !void;
export fn execFlexOperator(escOp: u8, args: &[]i32, curX: &mut i32, curY: &mut i32, hintState: &mut HintState, pen: &mut OutlinePen): !void;
export fn execCffEscapeArith(escOp: u8, stack: &mut []i32, stackLen: &mut usize, transient: &mut [32]i32): !bool;
export enum StyleClassId {
    latnC2cp = 0,
    latnC2sc = 1,
    latnOrdn = 2,
    latnPcap = 3,
    latnSinf = 4,
    latnSmcp = 5,
    latnSubs = 6,
    latnSups = 7,
    latnTitl = 8,
    latnDflt = 9,
    cyrlC2cp = 10,
    cyrlC2sc = 11,
    cyrlOrdn = 12,
    cyrlPcap = 13,
    cyrlSinf = 14,
    cyrlSmcp = 15,
    cyrlSubs = 16,
    cyrlSups = 17,
    cyrlTitl = 18,
    cyrlDflt = 19,
    grekC2cp = 20,
    grekC2sc = 21,
    grekOrdn = 22,
    grekPcap = 23,
    grekSinf = 24,
    grekSmcp = 25,
    grekSubs = 26,
    grekSups = 27,
    grekTitl = 28,
    grekDflt = 29,
    haniDflt = 30,
    hangDflt = 31,
    arabDflt = 32,
    armnDflt = 33,
    bengDflt = 34,
    cherDflt = 35,
    coptDflt = 36,
    devaDflt = 37,
    ethiDflt = 38,
    georDflt = 39,
    gujrDflt = 40,
    guruDflt = 41,
    hebrDflt = 42,
    kndaDflt = 43,
    khmrDflt = 44,
    khmsDflt = 45,
    laoDflt = 46,
    mlymDflt = 47,
    mymrDflt = 48,
    oryaDflt = 49,
    sinhDflt = 50,
    tamlDflt = 51,
    teluDflt = 52,
    thaiDflt = 53,
    adlmDflt = 54,
    avstDflt = 55,
    bamuDflt = 56,
    buhdDflt = 57,
    cakmDflt = 58,
    dsrtDflt = 59,
    glagDflt = 60,
    kaliDflt = 61,
    lisuDflt = 62,
    mongDflt = 63,
    nkoDflt = 64,
    olckDflt = 65,
    osgeDflt = 66,
    osmaDflt = 67,
    saurDflt = 68,
    shawDflt = 69,
    sundDflt = 70,
    tavtDflt = 71,
    tfngDflt = 72,
    vaiDflt = 73,
    noneDflt = 74
}

export class StyleClass {
    id: StyleClassId,
    name: &[]u8,
    script: ScriptId,
    featureTag: Tag?,
    fn forId(id: StyleClassId): StyleClass;
    fn defaultForScript(script: ScriptId): StyleClassId;
}

export fn fullBlueZoneSpecs(scriptId: ScriptId): &[]BlueZoneSpec;
export fn styleClassForScriptAndFeature(script: ScriptId, featureTagOpt: Tag?): StyleClassId;
export fn lookupExtendedScriptRange(codepoint: u32): ScriptRange?;
export fn isExtendedNonBase(codepoint: u32): bool;
export fn extendedBlueZoneSpecs(scriptId: ScriptId): &[]BlueZoneSpec;
export class BlueMeasurement {
    y: i32,
    isRound: bool,
    valid: bool,
}

export fn measureOutlineBlueExtremum(outline: AutohintOutline, findTop: bool): BlueMeasurement;
export fn medianI32(values: &[]i32): i32;
export class UnscaledStyleMetrics {
    scriptId: ScriptId,
    blues: [MAX_AUTOHINT_BLUES]ScaledBlue,
    blueCount: usize,
    widthsX: [MAX_AUTOHINT_WIDTHS]i32,
    widthCountX: usize,
    widthsY: [MAX_AUTOHINT_WIDTHS]i32,
    widthCountY: usize,
    fn empty(scriptId: ScriptId): UnscaledStyleMetrics;
    fn compute(allocator: std.mem.Allocator, font: FontRef, scriptId: ScriptId, location: LocationRef): !UnscaledStyleMetrics;
}

export enum ShaperMode {
    bestEffort,
    none
}

export class Shaper {
    font: FontRef,
    gsubOpt: Gsub?,
    mode: ShaperMode,
    fn new(font: FontRef, mode: ShaperMode): Shaper;
    fn hasGsub(): bool;
    fn collectFeatureGlyphs(allocator: std.mem.Allocator, featureTag: Tag, seedGlyphs: &IntSet, outGlyphs: &mut IntSet): !void;
    fn assignFeatureStyles(allocator: std.mem.Allocator, baseScripts: &[]ScriptId, styleIds: &mut []StyleClassId): !void;
}

export fn linkCjkSegments(axis: &mut AxisHints, unitsPerEm: u16);
export fn hintCjkEdges(axis: &mut AxisHints, axisMetrics: ScaledAxisMetrics);
export fn hintIndicEdgesTopToBottom(axis: &mut AxisHints, axisMetrics: ScaledAxisMetrics);
export class BlueZoneMatch {
    blueIndex: usize,
    snappedPos: i32,
    usedShoot: bool,
    unscaledDelta: i32,
}

export class BlueZoneMatcher {
    styleMetrics: ScaledStyleMetrics,
    fuzzUnits: i32,
    fn new(styleMetrics: ScaledStyleMetrics): BlueZoneMatcher;
    fn matchEdge(fpos: i32, isTop: bool, isRound: bool): BlueZoneMatch?;
    fn attachBlueEdges(axisY: &mut AxisHints): usize;
}

export class AutohintDiagnostics {
    contourCount: usize,
    pointCount: usize,
    weakPointCount: usize,
    strongPointCount: usize,
    vSegmentCount: usize,
    hSegmentCount: usize,
    vEdgeCount: usize,
    hEdgeCount: usize,
    vStemPairCount: usize,
    hStemPairCount: usize,
    blueAttachedEdges: usize,
    fn inspect(outline: AutohintOutline, axisX: AxisHints, axisY: AxisHints): AutohintDiagnostics;
}

export class HintedGlyphMetrics {
    lsbDelta: i32,
    rsbDelta: i32,
    hEdgeCount: usize,
    vEdgeCount: usize,
    styleClass: StyleClassId,
    fn zero(sc: StyleClassId): HintedGlyphMetrics;
}

export class StyleMetricsCache {
    entries: [STYLE_CLASS_COUNT]ScaledStyleMetrics?,
    populatedCount: usize,
    fn init(): StyleMetricsCache;
    fn clear(_: auto);
    fn get(id: StyleClassId): ScaledStyleMetrics?;
    fn put(_: auto, id: StyleClassId, metrics: ScaledStyleMetrics);
    fn count(): usize;
}

export class AutohintContext {
    allocator: std.mem.Allocator,
    font: FontRef,
    size: Size,
    location: LocationRef,
    target: Target,
    unitsPerEm: u16,
    scale: Scale,
    styleMap: GlyphStyleMap,
    glyphStyleClasses: std.ArrayListUnmanaged(StyleClassId),
    cache: StyleMetricsCache,
    fn new(allocator: std.mem.Allocator, font: FontRef, size: Size, location: LocationRef, target: Target, shaperMode: ShaperMode): !AutohintContext;
    fn deinit(_: auto);
    fn styleClassForGlyph(gid: GlyphId): StyleClassId;
    fn styleMetricsFor(_: auto, scId: StyleClassId): !ScaledStyleMetrics;
    fn hintGlyph(_: auto, gid: GlyphId, unscaledPen: OutlinePen, outPen: &mut OutlinePen): !HintedGlyphMetrics;
}

export fn evaluateVarcCondition(condList: ConditionList, conditionIndex: u32, coords: &[]F2Dot14): bool;
export fn mapVarcComponentLocation(allocator: std.mem.Allocator, parentCoords: &[]NormalizedCoord, axisIndices: &[]u16, axisValues: &[]F2Dot14, resetUnspecifiedAxes: bool): !Location;
export fn applyVarcAxisValueDeltas(store: MultiItemVariationStore, varIdx: u32, parentCoords: &[]F2Dot14, axisValues: &mut []F2Dot14);
export class TrueTypeScaler {
    allocator: std.mem.Allocator,
    outlines: GlyfOutlines,
    size: Size,
    location: LocationRef,
    engineOpt: HintEngine?,
    glyphsScaled: usize,
    fn new(allocator: std.mem.Allocator, font: FontRef, size: Size, location: LocationRef, hintTargetOpt: Target?): !TrueTypeScaler;
    fn deinit(_: auto);
    fn isHinted(): bool;
    fn scaleGlyph(_: auto, gid: GlyphId, pen: &mut OutlinePen): !AdjustedMetrics;
}

export class PostScriptScaler {
    allocator: std.mem.Allocator,
    outlines: CffOutlines,
    size: Size,
    location: LocationRef,
    isHintedVal: bool,
    glyphsScaled: usize,
    fn new(allocator: std.mem.Allocator, font: FontRef, size: Size, location: LocationRef, isHinted: bool): !PostScriptScaler;
    fn isCff2(): bool;
    fn scaleGlyph(_: auto, gid: GlyphId, pen: &mut OutlinePen): !AdjustedMetrics;
}

export class PathStats {
    commandCount: usize,
    contourCount: usize,
    moveCount: usize,
    lineCount: usize,
    quadCount: usize,
    curveCount: usize,
    closeCount: usize,
    signedArea: f64,
    perimeter: f64,
    bounds: BoundingBoxF32?,
}

export fn evalQuad(p0: PointF32, p1: PointF32, p2: PointF32, t: f32): PointF32;
export fn evalCubic(p0: PointF32, p1: PointF32, p2: PointF32, p3: PointF32, t: f32): PointF32;
export fn analyzePath(pen: OutlinePen): PathStats;
export fn flattenPath(srcPen: OutlinePen, subdivisions: usize, dstPen: &mut OutlinePen): !void;
export fn pathsApproxEqual(a: OutlinePen, b: OutlinePen, epsilon: f32): bool;
export class TextRunMetrics {
    totalAdvance: f32,
    codepointCount: usize,
    mappedCount: usize,
    missingCount: usize,
    ascent: f32,
    descent: f32,
    lineHeight: f32,
    fn measureUtf8(font: FontRef, text: &[]u8, size: Size, location: LocationRef): TextRunMetrics;
}

export class OutlineCacheKey {
    glyphId: u32,
    ppemBits: u32,
    isHinted: bool,
    fn make(gid: GlyphId, size: Size, isHinted: bool): OutlineCacheKey;
    fn eql(other: OutlineCacheKey): bool;
}

export class CachedOutline {
    key: OutlineCacheKey,
    pen: OutlinePen,
    metrics: AdjustedMetrics,
    occupied: bool,
}

export class GlyphOutlineCache {
    allocator: std.mem.Allocator,
    slots: []CachedOutline,
    nextEvict: usize,
    hits: usize,
    misses: usize,
    fn init(allocator: std.mem.Allocator, capacity: usize): !GlyphOutlineCache;
    fn deinit(_: auto);
    fn getOrDraw(_: auto, outlines: OutlineGlyphCollection, gid: GlyphId, settings: DrawSettings): !&CachedOutline;
}

export fn matchBestFaceInFile(fileRef: FileRef, target: Attributes): u32?;
export class AlphaMask {
    width: u32,
    height: u32,
    left: i32,
    top: i32,
    pixels: []u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn coverageAt(x: u32, y: u32): u8;
    fn coveredPixelCount(): usize;
    fn totalCoverage(): u64;
}

export class Rasterizer {
    allocator: std.mem.Allocator,
    width: usize,
    height: usize,
    accum: []f32,
    fn init(allocator: std.mem.Allocator, width: usize, height: usize): !Rasterizer;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn drawLine(_: auto, x0In: f32, y0In: f32, x1In: f32, y1In: f32);
    fn drawQuad(_: auto, p0: PointF32, p1: PointF32, p2: PointF32);
    fn drawCubic(_: auto, p0: PointF32, p1: PointF32, p2: PointF32, p3: PointF32);
    fn finishToPixels(outPixels: &mut []u8);
    fn rasterizePen(allocator: std.mem.Allocator, pen: OutlinePen): !AlphaMask?;
}

export fn quadTightBounds(p0: PointF32, p1: PointF32, p2: PointF32): BoundingBoxF32;
export fn cubicTightBounds(p0: PointF32, p1: PointF32, p2: PointF32, p3: PointF32): BoundingBoxF32;
export fn exactTightBounds(pen: OutlinePen): BoundingBoxF32?;
export class SplitQuad {
    left: [3]PointF32,
    right: [3]PointF32,
}

export fn splitQuad(p0: PointF32, p1: PointF32, p2: PointF32, t: f32): SplitQuad;
export fn elevateQuadToCubic(p0: PointF32, p1: PointF32, p2: PointF32): [4]PointF32;
export fn windingNumber(pen: OutlinePen, px: f32, py: f32): i32;
export fn pointInOutline(pen: OutlinePen, px: f32, py: f32): bool;
export fn buildHeadTable(allocator: std.mem.Allocator, unitsPerEm: u16, xMin: i16, yMin: i16, xMax: i16, yMax: i16, macStyle: u16, indexToLocFormat: i16): ![]u8;
export fn buildMaxpV10Table(allocator: std.mem.Allocator, numGlyphs: u16, maxPoints: u16, maxContours: u16, maxStackElements: u16, maxStorage: u16, maxTwilightPoints: u16): ![]u8;
export fn buildHheaTable(allocator: std.mem.Allocator, ascender: i16, descender: i16, lineGap: i16, advanceWidthMax: u16, numberOfHMetrics: u16): ![]u8;
export class HmtxEntry {
    advanceWidth: u16,
    lsb: i16,
}

export fn buildHmtxTable(allocator: std.mem.Allocator, entries: &[]HmtxEntry): ![]u8;
export fn buildOs2V4Table(allocator: std.mem.Allocator, xAvgCharWidth: i16, usWeightClass: u16, usWidthClass: u16, fsSelection: u16, sTypoAscender: i16, sTypoDescender: i16, sTypoLineGap: i16, sxHeight: i16, sCapHeight: i16): ![]u8;
export fn buildPostV3Table(allocator: std.mem.Allocator, italicAngleDeg: f32, underlinePos: i16, underlineThickness: i16, isFixedPitch: u32): ![]u8;
export class NameTableEntry {
    nameId: u16,
    asciiText: &[]u8,
}

export fn buildNameTable(allocator: std.mem.Allocator, entries: &[]NameTableEntry): ![]u8;
export class Cmap4Segment {
    startCode: u16,
    endCode: u16,
    idDelta: i16,
}

export fn buildCmap4Table(allocator: std.mem.Allocator, segs: &[]Cmap4Segment): ![]u8;
export fn buildSimpleRectGlyph(allocator: std.mem.Allocator, xMin: i16, yMin: i16, xMax: i16, yMax: i16, instructions: &[]u8): ![]u8;
export fn buildCompositeGlyphSingle(allocator: std.mem.Allocator, compGid: u16, dx: i16, dy: i16, xMin: i16, yMin: i16, xMax: i16, yMax: i16): ![]u8;
export class FvarAxisSpec {
    tag: Tag,
    minVal: f32,
    defaultVal: f32,
    maxVal: f32,
    nameId: u16,
}

export fn buildFvarTable(allocator: std.mem.Allocator, axes: &[]FvarAxisSpec): ![]u8;
export fn buildCpalTable(allocator: std.mem.Allocator, colorsRgba: &[][4]u8): ![]u8;
export fn buildColrV0Table(allocator: std.mem.Allocator, baseGid: u16, layerGids: &[]u16, paletteIndices: &[]u16): ![]u8;
export class HintTraceEntry {
    step: usize,
    program: ProgramKind,
    pc: usize,
    opcode: u8,
    stackDepthBefore: usize,
    stackDepthAfter: usize,
    topOfStack: i32?,
    fn mnemonic(): &[]u8;
}

export class HintTraceLog {
    entries: std.ArrayListUnmanaged(HintTraceEntry),
    allocator: std.mem.Allocator,
    maxEntries: usize,
    fn init(allocator: std.mem.Allocator, maxEntries: usize): HintTraceLog;
    fn deinit(_: auto);
    fn len(): usize;
    fn items(): &[]HintTraceEntry;
    fn record(_: auto, entry: HintTraceEntry): !void;
}

export fn runStandaloneWithTrace(engine: &mut HintEngine, bytecode: &[]u8, glyphZone: &mut Zone, traceLog: &mut HintTraceLog): !void;
export class HintedZoneCheck {
    pointCount: usize,
    touchedXCount: usize,
    touchedYCount: usize,
    maxDisplacement: i32,
    contoursValid: bool,
    fn inspect(zone: Zone): HintedZoneCheck;
}

export fn encodeCffDictInt(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), v: i32): !void;
export fn encodeCharStringInt(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), v: i32): !void;
export fn encodeCffIndex(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), items: &[]&[]u8): !void;
export fn buildCffRectCharString(allocator: std.mem.Allocator, x0: i32, y0: i32, x1: i32, y1: i32, includeHStem: bool): ![]u8;
export fn buildMinimalCffTable(allocator: std.mem.Allocator, fontName: &[]u8, charstrings: &[]&[]u8, defaultWidthX: i32, nominalWidthX: i32): ![]u8;
