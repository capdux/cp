// Type definitions for CP

export error ExrError { Aborted, NotSupported, Invalid, Io, OutOfMemory, UnexpectedEof, IntegerOverflow, CompressionFailed, DecompressedSizeMismatch, InvalidMagicOrVersion, InvalidHeader, InvalidChannelList, InvalidBounds, InvalidTileDescription, InvalidChunk, InvalidDeepData, InvalidHuffmanData, InvalidDwaData }

export enum ErrorKind {
    aborted = 0,
    not_supported = 1,
    invalid = 2,
    io = 3
}

export class ErrorDetail {
    kind: ErrorKind,
    code: ExrError,
    message: &[]u8,
    fn invalid(message: &[]u8): ErrorDetail;
    fn unsupported(message: &[]u8): ErrorDetail;
    fn io(message: &[]u8): ErrorDetail;
    fn aborted(): ErrorDetail;
    fn fromError(err: ExrError): ErrorDetail;
    fn formatAlloc(allocator: std.mem.Allocator): []u8 ! ExrError;
}

export class ErrorContext {
    last_error: ErrorDetail?,
    fn init(): ErrorContext;
    fn setInvalid(_: auto, message: &[]u8): ExrError;
    fn setUnsupported(_: auto, message: &[]u8): ExrError;
    fn setIo(_: auto, message: &[]u8): ExrError;
    fn clear(_: auto);
}

export fn mapIoError(is_eof: bool): ExrError;
export fn i32ToUsize(value: i32): usize ! ExrError;
export fn i32ToUsizeCtx(value: i32, ctx: (&mut ErrorContext)?, msg: &[]u8): usize ! ExrError;
export fn usizeToU32(value: usize): u32 ! ExrError;
export fn usizeToU16(value: usize): u16 ! ExrError;
export fn u64ToUsize(value: u64): usize ! ExrError;
export fn u32ToUsize(value: u32): usize ! ExrError;
export fn usizeToI32(value: usize): i32 ! ExrError;
export fn usizeToU64(value: usize): u64 ! ExrError;
export fn i64ToUsize(value: i64): usize ! ExrError;
export fn usizeToU8(value: usize): u8 ! ExrError;
export fn checkedAddUsize(a: usize, b: usize): usize ! ExrError;
export fn checkedMulUsize(a: usize, b: usize): usize ! ExrError;
export fn checkedSubUsize(a: usize, b: usize): usize ! ExrError;
export fn checkedAddI32(a: i32, b: i32): i32 ! ExrError;
export fn checkedSubI32(a: i32, b: i32): i32 ! ExrError;
export fn checkedMulI32(a: i32, b: i32): i32 ! ExrError;
export fn checkedAddU64(a: u64, b: u64): u64 ! ExrError;
export fn checkedMulU64(a: u64, b: u64): u64 ! ExrError;
export fn validateAllocSize(count: usize, elem_size: usize, max_bytes: usize): usize ! ExrError;
export fn errorName(err: ExrError): &[]u8;
export class Vec2Usize {
    x: usize,
    y: usize,
    fn new(x: usize, y: usize): Vec2Usize;
    fn zero(): Vec2Usize;
    fn width(): usize;
    fn height(): usize;
    fn area(): usize;
    fn checkedArea(): usize ! ExrError;
    fn max(other: Vec2Usize): Vec2Usize;
    fn min(other: Vec2Usize): Vec2Usize;
    fn add(other: Vec2Usize): Vec2Usize;
    fn sub(other: Vec2Usize): Vec2Usize;
    fn mul(other: Vec2Usize): Vec2Usize;
    fn div(other: Vec2Usize): Vec2Usize;
    fn eql(other: Vec2Usize): bool;
    fn flatIndexForSize(resolution: Vec2Usize): usize;
    fn toI32(): Vec2I32 ! ExrError;
    fn toI32Unchecked(): Vec2I32;
}

export class Vec2I32 {
    x: i32,
    y: i32,
    fn new(x: i32, y: i32): Vec2I32;
    fn zero(): Vec2I32;
    fn width(): i32;
    fn height(): i32;
    fn area(): i32;
    fn max(other: Vec2I32): Vec2I32;
    fn min(other: Vec2I32): Vec2I32;
    fn add(other: Vec2I32): Vec2I32;
    fn checkedAdd(other: Vec2I32): Vec2I32 ! ExrError;
    fn sub(other: Vec2I32): Vec2I32;
    fn checkedSub(other: Vec2I32): Vec2I32 ! ExrError;
    fn neg(): Vec2I32;
    fn eql(other: Vec2I32): bool;
    fn toUsize(): Vec2Usize ! ExrError;
}

export class Vec2F32 {
    x: f32,
    y: f32,
    fn new(x: f32, y: f32): Vec2F32;
    fn zero(): Vec2F32;
    fn add(other: Vec2F32): Vec2F32;
    fn sub(other: Vec2F32): Vec2F32;
    fn scale(s: f32): Vec2F32;
    fn eql(other: Vec2F32): bool;
}

export fn vec2Usize(x: usize, y: usize): Vec2Usize;
export fn vec2I32(x: i32, y: i32): Vec2I32;
export fn vec2F32(x: f32, y: f32): Vec2F32;
export fn floorLog2(number_in: u32): u32;
export fn ceilLog2(number_in: u32): u32;
export enum RoundingMode {
    down = 0,
    up = 1
}

export fn divP(x: i32, y: i32): i32;
export fn modP(x: i32, y: i32): i32;
export fn divPUsize(x: usize, y: usize): usize;
export fn modPUsize(x: usize, y: usize): usize;
export class F16 {
    bits: u16,
    fn fromBits(bits: u16): F16;
    fn toBits(): u16;
    fn fromLeBytes(bytes: [2]u8): F16;
    fn toLeBytes(): [2]u8;
    fn fromF32(value: f32): F16;
    fn fromF64(value: f64): F16;
    fn toF32(): f32;
    fn toF64(): f64;
    fn isNan(): bool;
    fn isInfinite(): bool;
    fn isFinite(): bool;
    fn isNormal(): bool;
    fn isSubnormal(): bool;
    fn isSignNegative(): bool;
    fn isSignPositive(): bool;
    fn abs(): F16;
    fn neg(): F16;
    fn add(other: F16): F16;
    fn sub(other: F16): F16;
    fn mul(other: F16): F16;
    fn div(other: F16): F16;
    fn min(other: F16): F16;
    fn max(other: F16): F16;
    fn clamp(lo: F16, hi: F16): F16;
    fn bitsEql(other: F16): bool;
    fn eql(other: F16): bool;
}

export fn f32ToF16Bits(value: f32): u16;
export fn f16BitsToF32(h: u16): f32;
export fn clampF32(v: f32, lo: f32, hi: f32): f32;
export fn clampUsize(v: usize, lo: usize, hi: usize): usize;
export fn minUsize(a: usize, b: usize): usize;
export fn maxUsize(a: usize, b: usize): usize;
export fn minI32(a: i32, b: i32): i32;
export fn maxI32(a: i32, b: i32): i32;
export fn absI32(v: i32): u32;
export fn isNativeLittleEndian(): bool;
export class SliceReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): SliceReader;
    fn bytePosition(): usize;
    fn totalLen(): usize;
    fn remaining(): usize;
    fn isEof(): bool;
    fn remainingSlice(): &[]u8;
    fn seekTo(_: auto, position: usize): void ! ExrError;
    fn skipBytes(_: auto, count: usize): void ! ExrError;
    fn peekU8(): u8 ! ExrError;
    fn skipIfEq(_: auto, expected: u8): bool ! ExrError;
    fn readSlice(_: auto, count: usize): &[]u8 ! ExrError;
    fn readExact(_: auto, dst: []u8): void ! ExrError;
    fn readU8(_: auto): u8 ! ExrError;
    fn readI8(_: auto): i8 ! ExrError;
    fn readU16Le(_: auto): u16 ! ExrError;
    fn readI16Le(_: auto): i16 ! ExrError;
    fn readU32Le(_: auto): u32 ! ExrError;
    fn readI32Le(_: auto): i32 ! ExrError;
    fn readU64Le(_: auto): u64 ! ExrError;
    fn readI64Le(_: auto): i64 ! ExrError;
    fn readF16Le(_: auto): F16 ! ExrError;
    fn readF32Le(_: auto): f32 ! ExrError;
    fn readF64Le(_: auto): f64 ! ExrError;
    fn readNullTerminated(_: auto, max_len: usize): &[]u8 ! ExrError;
    fn readAlloc(_: auto, allocator: std.mem.Allocator, count: usize): []u8 ! ExrError;
    fn readU16SliceLe(_: auto, allocator: std.mem.Allocator, count: usize): []u16 ! ExrError;
    fn readU32SliceLe(_: auto, allocator: std.mem.Allocator, count: usize): []u32 ! ExrError;
    fn readU64SliceLe(_: auto, allocator: std.mem.Allocator, count: usize): []u64 ! ExrError;
    fn readF32SliceLe(_: auto, allocator: std.mem.Allocator, count: usize): []f32 ! ExrError;
    fn readF16SliceLe(_: auto, allocator: std.mem.Allocator, count: usize): []F16 ! ExrError;
}

export class BufferWriter {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    pos: usize,
    fn init(allocator: std.mem.Allocator): BufferWriter;
    fn initCapacity(allocator: std.mem.Allocator, cap: usize): BufferWriter ! ExrError;
    fn deinit(_: auto);
    fn toOwnedSlice(_: auto): []u8 ! ExrError;
    fn items(): &[]u8;
    fn bytePosition(): usize;
    fn len(): usize;
    fn seekTo(_: auto, position: usize): void ! ExrError;
    fn seekToEnd(_: auto);
    fn writeSlice(_: auto, bytes: &[]u8): void ! ExrError;
    fn writeU8(_: auto, v: u8): void ! ExrError;
    fn writeI8(_: auto, v: i8): void ! ExrError;
    fn writeU16Le(_: auto, v: u16): void ! ExrError;
    fn writeI16Le(_: auto, v: i16): void ! ExrError;
    fn writeU32Le(_: auto, v: u32): void ! ExrError;
    fn writeI32Le(_: auto, v: i32): void ! ExrError;
    fn writeU64Le(_: auto, v: u64): void ! ExrError;
    fn writeI64Le(_: auto, v: i64): void ! ExrError;
    fn writeF16Le(_: auto, v: F16): void ! ExrError;
    fn writeF32Le(_: auto, v: f32): void ! ExrError;
    fn writeF64Le(_: auto, v: f64): void ! ExrError;
    fn writeNullTerminated(_: auto, bytes: &[]u8): void ! ExrError;
    fn writeZeros(_: auto, count: usize): void ! ExrError;
    fn patchU64LeAt(_: auto, offset: usize, v: u64): void ! ExrError;
    fn patchU32LeAt(_: auto, offset: usize, v: u32): void ! ExrError;
    fn patchI32LeAt(_: auto, offset: usize, v: i32): void ! ExrError;
    fn writeU16SliceLe(_: auto, values: &[]u16): void ! ExrError;
    fn writeU32SliceLe(_: auto, values: &[]u32): void ! ExrError;
    fn writeU64SliceLe(_: auto, values: &[]u64): void ! ExrError;
    fn writeF32SliceLe(_: auto, values: &[]f32): void ! ExrError;
    fn writeF16SliceLe(_: auto, values: &[]F16): void ! ExrError;
}

export class PeekRead {
    inner: SliceReader,
    peeked: u8?,
    fn new(inner: SliceReader): PeekRead;
    fn peekU8(_: auto): u8 ! ExrError;
    fn skipIfEq(_: auto, expected: u8): bool ! ExrError;
    fn readU8(_: auto): u8 ! ExrError;
    fn bytePosition(): usize;
    fn skipTo(_: auto, position: usize): void ! ExrError;
}

export fn readU16Le(bytes: &[]u8): u16 ! ExrError;
export fn readI16Le(bytes: &[]u8): i16 ! ExrError;
export fn readU32Le(bytes: &[]u8): u32 ! ExrError;
export fn readI32Le(bytes: &[]u8): i32 ! ExrError;
export fn readU64Le(bytes: &[]u8): u64 ! ExrError;
export fn readF32Le(bytes: &[]u8): f32 ! ExrError;
export fn readF64Le(bytes: &[]u8): f64 ! ExrError;
export fn writeU16Le(dst: []u8, v: u16): void ! ExrError;
export fn writeU32Le(dst: []u8, v: u32): void ! ExrError;
export fn writeI32Le(dst: []u8, v: i32): void ! ExrError;
export fn writeU64Le(dst: []u8, v: u64): void ! ExrError;
export fn writeF32Le(dst: []u8, v: f32): void ! ExrError;
export fn writeF64Le(dst: []u8, v: f64): void ! ExrError;
export fn swapEndianness16InPlace(bytes: []u8);
export fn swapEndianness32InPlace(bytes: []u8);
export fn readFileBytes(allocator: std.mem.Allocator, path: &[]u8): []u8 ! ExrError;
export fn writeFileBytes(path: &[]u8, data: &[]u8): void ! ExrError;
export fn readByteLenI32(reader: &mut SliceReader): usize ! ExrError;
export fn writeByteLenI32(writer: &mut BufferWriter, len: usize): void ! ExrError;
export fn writeByteLenU32(writer: &mut BufferWriter, len: usize): void ! ExrError;
export fn readOffsetU64(reader: &mut SliceReader): usize ! ExrError;
export class Text {
    bytes: &[]u8,
    owned_buf: []u8?,
    fn empty(): Text;
    fn fromBorrowed(s: &[]u8): Text;
    fn fromSlice(allocator: std.mem.Allocator, s: &[]u8): Text ! ExrError;
    fn fromSliceChecked(allocator: std.mem.Allocator, s: &[]u8): Text ! ExrError;
    fn slice(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eql(other: Text): bool;
    fn eqlSlice(other: &[]u8): bool;
    fn eqCaseInsensitive(other: &[]u8): bool;
    fn order(other: Text): std.math.Order;
    fn validate(null_terminated: bool, max_len: usize?): void ! ExrError;
    fn isLong(): bool;
    fn clone(allocator: std.mem.Allocator): Text ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TextVector {
    items: []Text,
    fn empty(): TextVector;
    fn clone(allocator: std.mem.Allocator): TextVector ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Rational {
    numerator: i32,
    denominator: u32,
    fn new(numerator: i32, denominator: u32): Rational;
    fn toF64(): f64;
    fn eql(other: Rational): bool;
}

export class IntegerBounds {
    position: Vec2I32,
    size: Vec2Usize,
    fn fromDimensions(size: Vec2Usize): IntegerBounds;
    fn new(x: i32, y: i32, w: usize, h: usize): IntegerBounds;
    fn fromBox2I(min_x: i32, min_y: i32, max_x: i32, max_y: i32): IntegerBounds ! ExrError;
    fn end(): Vec2I32 ! ExrError;
    fn maxInclusive(): Vec2I32 ! ExrError;
    fn zeroOrigin(): IntegerBounds;
    fn withOrigin(origin: Vec2I32): IntegerBounds;
    fn area(): usize;
    fn checkedArea(): usize ! ExrError;
    fn contains(point: Vec2I32): bool;
    fn intersect(other: IntegerBounds): IntegerBounds?;
    fn validate(max_size: Vec2Usize?): void ! ExrError;
    fn eql(other: IntegerBounds): bool;
}

export class FloatRect {
    min: Vec2F32,
    max: Vec2F32,
    fn new(min_x: f32, min_y: f32, max_x: f32, max_y: f32): FloatRect;
    fn eql(other: FloatRect): bool;
}

export enum SampleType {
    u32 = 0,
    f16 = 1,
    f32 = 2
}

export class ChannelDescription {
    name: Text,
    sample_type: SampleType,
    quantize_linearly: bool,
    sampling: Vec2Usize,
    fn new(name: Text, sample_type: SampleType, quantize_linearly: bool): ChannelDescription;
    fn withSampling(name: Text, sample_type: SampleType, quantize_linearly: bool, sampling: Vec2Usize): ChannelDescription;
    fn namedF16(name: &[]u8, quantize_linearly: bool): ChannelDescription;
    fn namedF32(name: &[]u8, quantize_linearly: bool): ChannelDescription;
    fn namedU32(name: &[]u8, quantize_linearly: bool): ChannelDescription;
    fn byteSize(): usize;
    fn subsampledPixels(resolution: usize, sampling: usize): usize;
    fn subsampledSize(size: Vec2Usize): Vec2Usize;
    fn validate(allow_sampling: bool, data_window: IntegerBounds, strict: bool): void ! ExrError;
    fn clone(allocator: std.mem.Allocator): ChannelDescription ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn eql(other: ChannelDescription): bool;
}

export class ChannelList {
    list: []ChannelDescription,
    bytes_per_pixel: usize,
    uniform_sample_type: SampleType?,
    fn empty(): ChannelList;
    fn new(allocator: std.mem.Allocator, channels: &[]ChannelDescription): ChannelList ! ExrError;
    fn fromOwned(channels: []ChannelDescription): ChannelList;
    fn sortByName(_: auto);
    fn recomputeStats(_: auto);
    fn len(): usize;
    fn findIndex(name: &[]u8): usize?;
    fn findChannel(name: &[]u8): ChannelDescription?;
    fn bytesPerBlock(size: Vec2Usize): usize ! ExrError;
    fn serializedByteSize(): usize;
    fn hasLongNames(): bool;
    fn validate(allow_sampling: bool, data_window: IntegerBounds, strict: bool): void ! ExrError;
    fn clone(allocator: std.mem.Allocator): ChannelList ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum Compression {
    uncompressed = 0,
    rle = 1,
    zip1 = 2,
    zip16 = 3,
    piz = 4,
    pxr24 = 5,
    b44 = 6,
    b44a = 7,
    dwaa = 8,
    dwab = 9
}

export enum LineOrder {
    increasing = 0,
    decreasing = 1,
    unspecified = 2
}

export enum LevelMode {
    singular = 0,
    mip_map = 1,
    rip_map = 2
}

export class TileDescription {
    tile_size: Vec2Usize,
    level_mode: LevelMode,
    rounding_mode: RoundingMode,
    fn new(tile_size: Vec2Usize, level_mode: LevelMode, rounding_mode: RoundingMode): TileDescription;
    fn encodeModeByte(): u8;
    fn decodeModeByte(mode: u8, tile_size: Vec2Usize): TileDescription ! ExrError;
    fn validate(): void ! ExrError;
    fn eql(other: TileDescription): bool;
}

export class Chromaticities {
    red: Vec2F32,
    green: Vec2F32,
    blue: Vec2F32,
    white: Vec2F32,
    fn rec709(): Chromaticities;
    fn eql(other: Chromaticities): bool;
}

export enum EnvironmentMap {
    latitude_longitude = 0,
    cube = 1
}

export class KeyCode {
    film_manufacturer_code: i32,
    film_type: i32,
    film_roll_prefix: i32,
    count: i32,
    perforation_offset: i32,
    perforations_per_frame: i32,
    perforations_per_count: i32,
    fn eql(other: KeyCode): bool;
}

export class TimeCode {
    hours: u8,
    minutes: u8,
    seconds: u8,
    frame: u8,
    drop_frame: bool,
    color_frame: bool,
    field_phase: bool,
    binary_group_flags: [3]bool,
    binary_groups: [8]u8,
    fn packTimeAndFlags(): u32;
    fn packUserData(): u32;
    fn unpack(time_and_flags: u32, user_data: u32): TimeCode;
}

export class Preview {
    size: Vec2Usize,
    pixel_data: []u8,
    fn empty(): Preview;
    fn validate(): void ! ExrError;
    fn clone(allocator: std.mem.Allocator): Preview ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Matrix3x3 {
    data: [9]f32,
    fn identity(): Matrix3x3;
    fn eql(other: Matrix3x3): bool;
}

export class Matrix4x4 {
    data: [16]f32,
    fn identity(): Matrix4x4;
    fn eql(other: Matrix4x4): bool;
}

export enum BlockType {
    scan_line = 0,
    tile = 1,
    deep_scan_line = 2,
    deep_tile = 3
}

export class CustomBytes {
    type_name: Text,
    bytes: []u8,
    fn clone(allocator: std.mem.Allocator): CustomBytes ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export union AttributeValue {
    i32_val: i32,
    f32_val: f32,
    f64_val: f64,
    rational: Rational,
    text: Text,
    text_vector: TextVector,
    int_rect: IntegerBounds,
    float_rect: FloatRect,
    int_vec2: Vec2I32,
    float_vec2: Vec2F32,
    channel_list: ChannelList,
    chromaticities: Chromaticities,
    compression: Compression,
    environment_map: EnvironmentMap,
    key_code: KeyCode,
    line_order: LineOrder,
    matrix3x3: Matrix3x3,
    matrix4x4: Matrix4x4,
    preview: Preview,
    tile_description: TileDescription,
    time_code: TimeCode,
    block_type: BlockType,
    custom: CustomBytes,
    fn kindName(): &[]u8;
    fn clone(allocator: std.mem.Allocator): AttributeValue ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class NamedAttribute {
    name: Text,
    value: AttributeValue,
    fn clone(allocator: std.mem.Allocator): NamedAttribute ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class AttributeMap {
    entries: std.ArrayListUnmanaged(NamedAttribute),
    fn init(): AttributeMap;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(name: &[]u8): AttributeValue?;
    fn contains(name: &[]u8): bool;
    fn put(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: AttributeValue): void ! ExrError;
    fn remove(_: auto, allocator: std.mem.Allocator, name: &[]u8): bool;
    fn hasLongNames(): bool;
    fn clone(allocator: std.mem.Allocator): AttributeMap ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn attributeValueByteSize(value: AttributeValue): usize;
export fn attributeByteSize(name: &[]u8, value: AttributeValue): usize;
export fn writeAttribute(writer: &mut BufferWriter, name: &[]u8, value: AttributeValue): void ! ExrError;
export fn writeAttributePayload(writer: &mut BufferWriter, value: AttributeValue): void ! ExrError;
export fn writeIntRect(writer: &mut BufferWriter, rect: IntegerBounds): void ! ExrError;
export fn readIntRect(reader: &mut SliceReader): IntegerBounds ! ExrError;
export fn writeChannelList(writer: &mut BufferWriter, cl: ChannelList): void ! ExrError;
export fn readChannelList(allocator: std.mem.Allocator, reader: &mut SliceReader, byte_len: usize, max_name_len: usize): ChannelList ! ExrError;
export fn readAttribute(allocator: std.mem.Allocator, reader: &mut SliceReader, max_name_len: usize): NamedAttribute ! ExrError;
export fn readAttributePayload(allocator: std.mem.Allocator, reader: &mut SliceReader, attr_name: &[]u8, type_name: &[]u8, byte_len: usize, max_name_len: usize): AttributeValue ! ExrError;
export union BlockDescription {
    scan_lines: void,
    tiles: TileDescription,
    fn isTiled(): bool;
    fn tileDescription(): TileDescription?;
    fn eql(other: BlockDescription): bool;
}

export class ImageAttributes {
    display_window: IntegerBounds,
    pixel_aspect: f32,
    chromaticities: Chromaticities?,
    time_code: TimeCode?,
    other: AttributeMap,
    fn new(display_window: IntegerBounds): ImageAttributes;
    fn withSize(size: Vec2Usize): ImageAttributes;
    fn validate(strict: bool): void ! ExrError;
    fn clone(allocator: std.mem.Allocator): ImageAttributes ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class LayerAttributes {
    layer_name: Text?,
    layer_position: Vec2I32,
    screen_window_center: Vec2F32,
    screen_window_width: f32,
    owner: Text?,
    comments: Text?,
    capture_date: Text?,
    utc_offset: f32?,
    longitude: f32?,
    latitude: f32?,
    altitude: f32?,
    focus: f32?,
    exposure: f32?,
    aperture: f32?,
    iso_speed: f32?,
    environment_map: EnvironmentMap?,
    key_code: KeyCode?,
    white_luminance: f32?,
    adopted_neutral: Vec2F32?,
    rendering_transform_name: Text?,
    look_modification_transform_name: Text?,
    horizontal_density: f32?,
    frames_per_second: Rational?,
    multi_view_names: TextVector?,
    world_to_camera: Matrix4x4?,
    world_to_ndc: Matrix4x4?,
    deep_image_state: Text?,
    original_data_window: IntegerBounds?,
    dwa_compression_level: f32?,
    preview: Preview?,
    software_name: Text?,
    view_name: Text?,
    other: AttributeMap,
    fn init(): LayerAttributes;
    fn named(allocator: std.mem.Allocator, name: &[]u8): LayerAttributes ! ExrError;
    fn hasLongNames(): bool;
    fn clone(allocator: std.mem.Allocator): LayerAttributes ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Header {
    channels: ChannelList,
    compression: Compression,
    blocks: BlockDescription,
    line_order: LineOrder,
    layer_size: Vec2Usize,
    shared_attributes: ImageAttributes,
    own_attributes: LayerAttributes,
    chunk_count: usize,
    deep: bool,
    deep_data_version: i32?,
    max_samples_per_pixel: usize?,
    fn newScanline(size: Vec2Usize, channels: ChannelList, compression: Compression): Header;
    fn newTiled(size: Vec2Usize, tile_desc: TileDescription, channels: ChannelList, compression: Compression): Header;
    fn dataWindow(): IntegerBounds;
    fn isTiled(): bool;
    fn blockType(): BlockType;
    fn hasLongNames(): bool;
    fn computeChunkCount(): usize;
    fn refreshChunkCount(_: auto);
    fn maxBlockByteSize(): usize ! ExrError;
    fn dwaCompressionLevel(): f32;
    fn validate(is_multilayer: bool, strict: bool): void ! ExrError;
    fn write(writer: &mut BufferWriter, is_multilayer: bool): void ! ExrError;
    fn read(allocator: std.mem.Allocator, reader: &mut SliceReader, max_name_len: usize, is_multilayer: bool, strict: bool): Header ! ExrError;
    fn clone(allocator: std.mem.Allocator): Header ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeTiledChunkCount(full_size: Vec2Usize, td: TileDescription): usize;
export class Requirements {
    file_format_version: u8,
    is_single_layer_and_tiled: bool,
    has_long_names: bool,
    has_deep_data: bool,
    is_multilayer: bool,
    fn fromHeaders(headers: &[]Header): Requirements ! ExrError;
    fn maxNameLen(): usize;
    fn toVersionField(): u32;
    fn read(reader: &mut SliceReader, strict: bool): Requirements ! ExrError;
    fn write(writer: &mut BufferWriter): void ! ExrError;
}

export class TileCoordinates {
    tile_index: Vec2Usize,
    level_index: Vec2Usize,
    fn new(tile_x: usize, tile_y: usize, level_x: usize, level_y: usize): TileCoordinates;
    fn isLargestResolutionLevel(): bool;
    fn eql(other: TileCoordinates): bool;
}

export class TileIndices {
    size: Vec2Usize,
    location: TileCoordinates,
}

export class BlockGeometry {
    layer_index: usize,
    level: Vec2Usize,
    pixel_position: Vec2Usize,
    pixel_size: Vec2Usize,
}

export class OffsetTables {
    tables: [][]u64,
    fn read(allocator: std.mem.Allocator, reader: &mut SliceReader, headers: &[]Header): OffsetTables ! ExrError;
    fn write(writer: &mut BufferWriter): void ! ExrError;
    fn totalChunks(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MetaData {
    requirements: Requirements,
    headers: []Header,
    fn fromHeaders(headers: []Header): MetaData ! ExrError;
    fn fromSingleHeader(allocator: std.mem.Allocator, header: Header): MetaData ! ExrError;
    fn readFromSlice(allocator: std.mem.Allocator, data: &[]u8, strict: bool): MetaData ! ExrError;
    fn readFromReader(allocator: std.mem.Allocator, reader: &mut SliceReader, strict: bool): MetaData ! ExrError;
    fn writeToWriter(writer: &mut BufferWriter): void ! ExrError;
    fn totalChunkCount(): usize;
    fn validate(strict: bool): void ! ExrError;
    fn enumerateBlockGeometries(allocator: std.mem.Allocator): []BlockGeometry ! ExrError;
    fn clone(allocator: std.mem.Allocator): MetaData ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeBlockCount(full_res: usize, tile_size: usize): usize;
export fn calculateBlockSize(full_res: usize, tile_size: usize, block_index: usize): usize;
export class BlockPositionAndSize {
    position: Vec2Usize,
    size: Vec2Usize,
}

export fn calculateBlockPositionAndSize(total_size: Vec2Usize, block_size: Vec2Usize, block_index: Vec2Usize): BlockPositionAndSize ! ExrError;
export fn computeLevelCount(round: RoundingMode, full_res: usize): usize;
export fn computeLevelSize(round: RoundingMode, full_res: usize, level_index: usize): usize;
export fn computeChunkCount(compression: Compression, data_size: Vec2Usize, blocks: BlockDescription): usize;
export fn collectLevelIndices(allocator: std.mem.Allocator, full_size: Vec2Usize, td: TileDescription): []Vec2Usize ! ExrError;
export enum ValidationSeverity {
    warning = 0,
    err = 1
}

export enum ValidationCode {
    empty_headers = 1,
    invalid_data_window = 2,
    invalid_display_window = 3,
    empty_channel_list = 4,
    duplicate_channel_name = 5,
    unsorted_channel_list = 6,
    invalid_channel_sampling = 7,
    subsampling_not_allowed = 8,
    unsupported_deep_compression = 9,
    invalid_tile_size = 10,
    invalid_line_order = 11,
    missing_multipart_name = 12,
    duplicate_multipart_name = 13,
    non_finite_pixel_aspect = 14,
    non_finite_screen_window = 15,
    invalid_preview_size = 16,
    chunk_count_mismatch = 17,
    name_exceeds_short_limit = 18,
    name_exceeds_long_limit = 19,
    deep_version_unsupported = 20,
    invalid_dwa_level = 21,
    conflicting_version_flags = 22
}

export class ValidationIssue {
    severity: ValidationSeverity,
    code: ValidationCode,
    layer_index: usize?,
    message: &[]u8,
}

export class ValidationReport {
    issues: std.ArrayListUnmanaged(ValidationIssue),
    fn init(): ValidationReport;
    fn addError(_: auto, allocator: std.mem.Allocator, code: ValidationCode, layer: usize?, msg: &[]u8): void ! ExrError;
    fn addWarning(_: auto, allocator: std.mem.Allocator, code: ValidationCode, layer: usize?, msg: &[]u8): void ! ExrError;
    fn errorCount(): usize;
    fn warningCount(): usize;
    fn isValid(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MetaDataSummary {
    part_count: usize,
    total_chunks: usize,
    total_channels: usize,
    total_pixels: usize,
    estimated_uncompressed_bytes: usize,
    has_tiled_parts: bool,
    has_scanline_parts: bool,
    has_deep_parts: bool,
    has_mipmaps: bool,
    has_ripmaps: bool,
    requires_long_names: bool,
}

export fn inspectMetaDataSummary(meta: MetaData): MetaDataSummary;
export fn validateHeaderDetailed(allocator: std.mem.Allocator, header: Header, layer_index: usize, is_multilayer: bool, allow_long_names: bool, report: &mut ValidationReport): void ! ExrError;
export fn validateMetaDataDetailed(allocator: std.mem.Allocator, meta: MetaData): ValidationReport ! ExrError;
export fn headersHaveMatchingGeometry(a: Header, b: Header): bool;
export fn totalPixelsAcrossLevels(header: Header): usize ! ExrError;
export class CaptureDate {
    year: u16,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    fn parse(s: &[]u8): CaptureDate ! ExrError;
    fn format(): [19]u8;
    fn eql(other: CaptureDate): bool;
}

export fn formatTimeCodeSmpte(tc: TimeCode): [11]u8;
export fn parseTimeCodeSmpte(s: &[]u8): TimeCode ! ExrError;
export fn fps24(): Rational;
export fn fps23_976(): Rational;
export fn fps25(): Rational;
export fn fps29_97(): Rational;
export fn fps30(): Rational;
export fn fps60(): Rational;
export fn screenWindowWidthFromHorizontalFov(fov_degrees: f32): f32;
export fn horizontalFovFromScreenWindowWidth(screen_window_width: f32): f32;
export fn computeEv100(aperture: f32, exposure_seconds: f32, iso_speed: f32): f32;
export fn buildWorldToCameraMatrix(eye: Vec3F32, target: Vec3F32, up: Vec3F32): Matrix4x4;
export fn compressImageSection(allocator: std.mem.Allocator, header: Header, uncompressed_ne: &[]u8, pixel_section: IntegerBounds): []u8 ! ExrError;
export fn decompressImageSection(allocator: std.mem.Allocator, header: Header, compressed_le: &[]u8, pixel_section: IntegerBounds, pedantic: bool): []u8 ! ExrError;
export fn differencesToSamples(buffer: []u8);
export fn samplesToDifferences(buffer: []u8);
export fn interleaveByteBlocks(allocator: std.mem.Allocator, buffer: []u8): void ! ExrError;
export fn separateBytesFragments(allocator: std.mem.Allocator, buffer: []u8): void ! ExrError;
export fn convertEndiannessByChannels(data: []u8, channels: ChannelList, rectangle: IntegerBounds): void ! ExrError;
export fn expectedBlockByteSize(channels: ChannelList, rectangle: IntegerBounds): usize ! ExrError;
export fn packRleTokens(allocator: std.mem.Allocator, data_le: &[]u8): []u8 ! ExrError;
export fn unpackRleTokens(allocator: std.mem.Allocator, compressed_le: &[]u8, expected_byte_size: usize, pedantic: bool): []u8 ! ExrError;
export fn compressBytes(allocator: std.mem.Allocator, channels: ChannelList, uncompressed_ne: &[]u8, rectangle: IntegerBounds): []u8 ! ExrError;
export fn decompressBytes(allocator: std.mem.Allocator, channels: ChannelList, compressed_le: &[]u8, rectangle: IntegerBounds, expected_byte_size: usize, pedantic: bool): []u8 ! ExrError;
export fn compressBytes(allocator: std.mem.Allocator, channels: ChannelList, uncompressed_ne: &[]u8, rectangle: IntegerBounds): []u8 ! ExrError;
export fn decompressBytes(allocator: std.mem.Allocator, channels: ChannelList, compressed_le: &[]u8, rectangle: IntegerBounds, expected_byte_size: usize, pedantic: bool): []u8 ! ExrError;
export fn compressZlibRaw(allocator: std.mem.Allocator, input: &[]u8): []u8 ! ExrError;
export fn decompressZlibRaw(allocator: std.mem.Allocator, input: &[]u8): []u8 ! ExrError;
export fn f32ToF24(float_val: f32): u32;
export fn f24ToF32(bits24: u32): f32;
export fn compress(allocator: std.mem.Allocator, channels: ChannelList, bytes_ne: &[]u8, area: IntegerBounds): []u8 ! ExrError;
export fn decompress(allocator: std.mem.Allocator, channels: ChannelList, bytes_le: &[]u8, area: IntegerBounds, expected_byte_size: usize, pedantic: bool): []u8 ! ExrError;
export class WaveletPair {
    a: u16,
    b: u16,
}

export fn is14Bit(value: u16): bool;
export fn encode14Bit(a_in: u16, b_in: u16): WaveletPair;
export fn decode14Bit(l_in: u16, h_in: u16): WaveletPair;
export fn encode16Bit(a_in: u16, b_in: u16): WaveletPair;
export fn decode16Bit(l_in: u16, h_in: u16): WaveletPair;
export fn encode(buffer: []u16, count: Vec2Usize, stride: Vec2Usize, max_value: u16): void ! ExrError;
export fn decode(buffer: []u16, count: Vec2Usize, stride: Vec2Usize, max_value: u16): void ! ExrError;
export fn compress(allocator: std.mem.Allocator, uncompressed: &[]u16): []u8 ! ExrError;
export fn decompress(allocator: std.mem.Allocator, compressed: &[]u8, expected_size: usize): []u16 ! ExrError;
export class BitmapRange {
    min_non_zero: u16,
    max_non_zero: u16,
}

export fn bitmapFromData(data: &[]u16, bitmap: []u8): BitmapRange;
export class LookupTableResult {
    lut: []u16,
    max_value: u16,
}

export fn forwardLookupTableFromBitmap(allocator: std.mem.Allocator, bitmap: &[]u8): LookupTableResult ! ExrError;
export fn reverseLookupTableFromBitmap(allocator: std.mem.Allocator, bitmap: &[]u8): LookupTableResult ! ExrError;
export fn applyLookupTable(data: []u16, lut: &[]u16);
export fn compress(allocator: std.mem.Allocator, channels: ChannelList, uncompressed_ne: &[]u8, rectangle: IntegerBounds): []u8 ! ExrError;
export fn decompress(allocator: std.mem.Allocator, channels: ChannelList, compressed_le: &[]u8, rectangle: IntegerBounds, expected_byte_size: usize, pedantic: bool): []u8 ! ExrError;
export class PizHistogramStats {
    total_symbols: usize,
    unique_symbols: usize,
    min_symbol: u16,
    max_symbol: u16,
    bitmap_span_bytes: usize,
    uses_14bit_wavelet: bool,
}

export fn analyzePizSymbols(allocator: std.mem.Allocator, data: &[]u16): PizHistogramStats ! ExrError;
export fn estimateEntropyBitsPerSymbol(allocator: std.mem.Allocator, data: &[]u16): f64 ! ExrError;
export fn splitU32ToU16Lanes(src: &[]u32, dst: []u16): void ! ExrError;
export fn mergeU16LanesToU32(src: &[]u16, dst: []u32): void ! ExrError;
export fn b44LogHalf(bits: u16): u16;
export fn b44ExpHalf(bits: u16): u16;
export fn convertToLog(block: &mut [16]u16);
export fn convertFromLog(block: &mut [16]u16);
export fn shiftAndRound(x_in: i32, shift_in: i32): i32;
export fn packBlock(s: [16]u16, b: []u8, optimize_flat_fields: bool, exact_max: bool): usize;
export fn unpack14(b: &[]u8, s: &mut [16]u16);
export fn unpack3(b: &[]u8, s: &mut [16]u16);
export fn compress(allocator: std.mem.Allocator, channels: ChannelList, uncompressed_ne: &[]u8, rectangle: IntegerBounds, optimize_flat_fields: bool): []u8 ! ExrError;
export fn decompress(allocator: std.mem.Allocator, channels: ChannelList, compressed_le: &[]u8, rectangle: IntegerBounds, expected_byte_size: usize, pedantic: bool): []u8 ! ExrError;
export enum DwaCompressionScheme {
    unknown = 0,
    lossy_dct = 1,
    rle = 2
}

export enum CscChannelRole {
    none = 0,
    red = 1,
    green = 2,
    blue = 3
}

export class DwaChannelPlan {
    channel_index: usize,
    scheme: DwaCompressionScheme,
    csc_role: CscChannelRole,
    csc_group: i32,
    perceptual: bool,
}

export class ChannelNameParts {
    prefix: &[]u8,
    suffix: &[]u8,
}

export fn splitChannelSuffix(name: &[]u8): ChannelNameParts;
export fn classifyChannel(ch: ChannelDescription): DwaCompressionScheme;
export fn buildChannelPlans(allocator: std.mem.Allocator, channels: ChannelList): []DwaChannelPlan ! ExrError;
export fn csc709Forward(r: &mut f32, g: &mut f32, b: &mut f32);
export fn csc709Inverse(y: &mut f32, cb: &mut f32, cr: &mut f32);
export fn csc709Forward64(r: &mut [64]f32, g: &mut [64]f32, b: &mut [64]f32);
export fn csc709Inverse64(y: &mut [64]f32, cb: &mut [64]f32, cr: &mut [64]f32);
export fn forward8x8(block: &mut [64]f32);
export fn inverse8x8(block: &mut [64]f32);
export fn toZigZag(src: [64]f32): [64]f32;
export fn fromZigZag(src: [64]f32): [64]f32;
export fn dwaToNonlinear(x: F16): F16;
export fn dwaToLinear(x: F16): F16;
export fn quantizeHalf(src: f32, tolerance: f32): u16;
export fn encodeAcBlock(allocator: std.mem.Allocator, zig_zag_ac: &[]u16, ac_out: &mut std.ArrayListUnmanaged(u16)): void ! ExrError;
export fn decodeAcBlock(ac_in: &[]u16, cursor: &mut usize, out_ac: &mut [63]u16): void ! ExrError;
export fn encodeDcDeltas(dc_values: []u16);
export fn decodeDcDeltas(dc_values: []u16);
export enum DwaQualityPreset {
    near_lossless = 0,
    high = 1,
    standard = 2,
    compact = 3,
    aggressive = 4
}

export class DwaQuantTables {
    compression_level: f32,
    base_error: f32,
    y_tolerance: [64]f32,
    cbcr_tolerance: [64]f32,
    fn fromLevel(compression_level: f32): DwaQuantTables;
    fn toleranceY(zz_index: usize): f32;
    fn toleranceCbCr(zz_index: usize): f32;
}

export fn trailingZeroBitsU16(bits: u16): u8;
export fn quantizeHalfExact(src: f32, tolerance: f32): u16;
export fn measureBlockQuantizationError(zig_zag_f32: [64]f32, quantized_u16: [64]u16): f32;
export fn countNonZeroAc(quantized_u16: [64]u16): usize;
export class DwaChannelRule {
    suffix: &[]u8,
    scheme: DwaCompressionScheme,
    csc_index: i32,
    case_sensitive: bool,
    fn matches(channel_suffix: &[]u8): bool;
}

export fn findDefaultDwaRule(suffix: &[]u8): DwaChannelRule?;
export class DwaSectionSlices {
    unknown_data: &[]u8,
    ac_data: &[]u8,
    dc_data: &[]u8,
    rle_data: &[]u8,
    fn split(payload: &[]u8, unknown_size: usize, ac_size: usize, dc_size: usize, rle_size: usize, pedantic: bool): DwaSectionSlices ! ExrError;
    fn totalLen(): usize;
}

export class WireChannelRule {
    name: []u8,
    scheme: DwaCompressionScheme,
    csc_index: i8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn writeRuleTable(writer: &mut BufferWriter, rules: &[]DwaChannelRule): void ! ExrError;
export fn readRuleTable(allocator: std.mem.Allocator, reader: &mut SliceReader): []WireChannelRule ! ExrError;
export fn dwaErrorTolerance(compression_level: f32): f32;
export enum AcCompression {
    static_huffman = 0,
    deflate = 1
}

export class DwaHeader {
    version: u64,
    unknown_uncompressed_size: usize,
    unknown_compressed_size: usize,
    ac_compressed_size: usize,
    dc_compressed_size: usize,
    rle_compressed_size: usize,
    rle_uncompressed_size: usize,
    rle_raw_size: usize,
    ac_count: usize,
    dc_count: usize,
    ac_compression: AcCompression,
    fn parse(reader: &mut SliceReader): DwaHeader ! ExrError;
    fn write(writer: &mut BufferWriter): void ! ExrError;
}

export fn compress(allocator: std.mem.Allocator, channels: ChannelList, uncompressed_ne: &[]u8, rectangle: IntegerBounds, compression_level: f32): []u8 ! ExrError;
export fn decompress(allocator: std.mem.Allocator, channels: ChannelList, compressed_le: &[]u8, rectangle: IntegerBounds, expected_byte_size: usize, pedantic: bool): []u8 ! ExrError;
export union Sample {
    f16_val: F16,
    f32_val: f32,
    u32_val: u32,
    fn fromF16(v: F16): Sample;
    fn fromF32(v: f32): Sample;
    fn fromU32(v: u32): Sample;
    fn zero(sample_type: SampleType): Sample;
    fn one(sample_type: SampleType): Sample;
    fn sampleType(): SampleType;
    fn toF16(): F16;
    fn toF32(): f32;
    fn toU32(): u32;
    fn convertTo(target_type: SampleType): Sample;
    fn isZero(): bool;
    fn isNan(): bool;
    fn eql(other: Sample): bool;
    fn readLe(reader: &mut SliceReader, sample_type: SampleType): Sample ! ExrError;
    fn writeLe(writer: &mut BufferWriter): void ! ExrError;
}

export fn readSamplesIntoF32(src_bytes: &[]u8, src_type: SampleType, dst: []f32): void ! ExrError;
export fn readSamplesIntoF16(src_bytes: &[]u8, src_type: SampleType, dst: []F16): void ! ExrError;
export fn readSamplesIntoU32(src_bytes: &[]u8, src_type: SampleType, dst: []u32): void ! ExrError;
export fn writeF32SamplesAs(src: &[]f32, dst_type: SampleType, dst_bytes: []u8): void ! ExrError;
export fn writeF16SamplesAs(src: &[]F16, dst_type: SampleType, dst_bytes: []u8): void ! ExrError;
export fn writeU32SamplesAs(src: &[]u32, dst_type: SampleType, dst_bytes: []u8): void ! ExrError;
export class CompressedScanLineBlock {
    y_coordinate: i32,
    compressed_pixels_le: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CompressedTileBlock {
    coordinates: TileCoordinates,
    compressed_pixels_le: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CompressedDeepScanLineBlock {
    y_coordinate: i32,
    decompressed_sample_data_size: usize,
    compressed_pixel_offset_table: []u8,
    compressed_sample_data_le: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CompressedDeepTileBlock {
    coordinates: TileCoordinates,
    decompressed_sample_data_size: usize,
    compressed_pixel_offset_table: []u8,
    compressed_sample_data_le: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export union CompressedBlock {
    scan_line: CompressedScanLineBlock,
    tile: CompressedTileBlock,
    deep_scan_line: CompressedDeepScanLineBlock,
    deep_tile: CompressedDeepTileBlock,
    fn isDeep(): bool;
    fn isTiled(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Chunk {
    layer_index: usize,
    compressed_block: CompressedBlock,
    fn read(allocator: std.mem.Allocator, reader: &mut SliceReader, meta_data: MetaData): Chunk ! ExrError;
    fn write(writer: &mut BufferWriter, is_multilayer: bool): void ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class LineIndex {
    layer: usize,
    channel: usize,
    level: Vec2Usize,
    position: Vec2Usize,
    sample_count: usize,
    fn eql(other: LineIndex): bool;
}

export class LineRef {
    location: LineIndex,
    sample_type: SampleType,
    bytes: &[]u8,
    fn readIntoF32(dst: []f32): void ! ExrError;
    fn readIntoF16(dst: []F16): void ! ExrError;
    fn readIntoU32(dst: []u32): void ! ExrError;
}

export class LineRefMut {
    location: LineIndex,
    sample_type: SampleType,
    bytes: []u8,
    fn writeFromF32(src: &[]f32): void ! ExrError;
    fn writeFromF16(src: &[]F16): void ! ExrError;
    fn writeFromU32(src: &[]u32): void ! ExrError;
}

export class LineRange {
    location: LineIndex,
    sample_type: SampleType,
    byte_start: usize,
    byte_end: usize,
}

export fn enumerateBlockLines(allocator: std.mem.Allocator, layer_index: usize, level: Vec2Usize, channels: ChannelList, pixel_position: Vec2Usize, pixel_size: Vec2Usize, data_window_origin_y: i32): []LineRange ! ExrError;
export class BlockIndex {
    layer: usize,
    level: Vec2Usize,
    pixel_position: Vec2Usize,
    pixel_size: Vec2Usize,
    fn toAbsoluteBounds(data_window_origin: Vec2I32): IntegerBounds;
    fn eql(other: BlockIndex): bool;
}

export class UncompressedBlock {
    index: BlockIndex,
    data: []u8,
    fn decompressChunk(allocator: std.mem.Allocator, chunk: Chunk, meta_data: MetaData, pedantic: bool): UncompressedBlock ! ExrError;
    fn compressToChunk(allocator: std.mem.Allocator, headers: &[]Header): Chunk ! ExrError;
    fn enumerateLines(allocator: std.mem.Allocator, header: Header): []LineRange ! ExrError;
    fn lineRef(range: LineRange): LineRef;
    fn lineRefMut(_: auto, range: LineRange): LineRefMut;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BlockReader {
    allocator: std.mem.Allocator,
    reader: SliceReader,
    meta_data: MetaData,
    offset_tables: OffsetTables,
    pedantic: bool,
    current_layer: usize,
    current_chunk_in_layer: usize,
    chunks_read: usize,
    total_chunks: usize,
    fn fromSlice(allocator: std.mem.Allocator, data: &[]u8, pedantic: bool): BlockReader ! ExrError;
    fn metaData(): MetaData;
    fn expectedChunkCount(): usize;
    fn remainingChunks(): usize;
    fn nextChunk(_: auto): Chunk? ! ExrError;
    fn nextBlock(_: auto): UncompressedBlock? ! ExrError;
    fn readAllBlocksForLayer(_: auto, layer_index: usize): []UncompressedBlock ! ExrError;
    fn readAllBlocks(_: auto, on_progress: ProgressCallback?): []UncompressedBlock ! ExrError;
    fn reset(_: auto);
    fn validateOffsets(strict: bool): void ! ExrError;
    fn deinit(_: auto);
}

export class BlockWriter {
    allocator: std.mem.Allocator,
    writer: BufferWriter,
    headers: &[]Header,
    is_multilayer: bool,
    offset_table_starts: []usize,
    written_per_layer: []usize,
    total_expected_chunks: usize,
    total_written_chunks: usize,
    fn init(allocator: std.mem.Allocator, meta_data: MetaData, strict: bool): BlockWriter ! ExrError;
    fn writeChunk(_: auto, chunk: Chunk): void ! ExrError;
    fn writeBlock(_: auto, block: UncompressedBlock): void ! ExrError;
    fn writeBlocks(_: auto, blocks: &[]UncompressedBlock): void ! ExrError;
    fn finish(_: auto): []u8 ! ExrError;
    fn freeTables(_: auto);
    fn deinit(_: auto);
}

export class DeepSampleCountTable {
    resolution: Vec2Usize,
    cumulative_counts: []u32,
    fn fromPerPixelCounts(allocator: std.mem.Allocator, resolution: Vec2Usize, counts: &[]u32): DeepSampleCountTable ! ExrError;
    fn fromLittleEndianBytes(allocator: std.mem.Allocator, resolution: Vec2Usize, bytes: &[]u8): DeepSampleCountTable ! ExrError;
    fn toLittleEndianBytes(allocator: std.mem.Allocator): []u8 ! ExrError;
    fn totalSamples(): usize;
    fn sampleCountAt(pixel_idx: usize): usize;
    fn sampleStartAt(pixel_idx: usize): usize;
    fn maxSamplesPerPixel(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn compressDeepBuffer(allocator: std.mem.Allocator, compression: Compression, raw_le: &[]u8): []u8 ! ExrError;
export fn decompressDeepBuffer(allocator: std.mem.Allocator, compression: Compression, compressed_le: &[]u8, expected_len: usize, pedantic: bool): []u8 ! ExrError;
export class DeepScanLineBlock {
    y_coordinate: i32,
    sample_counts: DeepSampleCountTable,
    sample_data_le: []u8,
    fn decompress(allocator: std.mem.Allocator, block: CompressedDeepScanLineBlock, header: Header, pedantic: bool): DeepScanLineBlock ! ExrError;
    fn compress(allocator: std.mem.Allocator, compression: Compression): CompressedDeepScanLineBlock ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DeepRgbaSample {
    z: f32,
    r: f32,
    g: f32,
    b: f32,
    a: f32,
}

export fn compositeDeepSamplesFrontToBack(samples: &[]DeepRgbaSample): RgbaF32;
export fn sortDeepSamplesByDepth(samples: []DeepRgbaSample);
export class NoneMore {
    fn init(): NoneMore;
}

export class RgbF32 {
    r: f32,
    g: f32,
    b: f32,
    fn new(r: f32, g: f32, b: f32): RgbF32;
    fn zero(): RgbF32;
    fn withAlpha(a: f32): RgbaF32;
    fn toF16(): RgbF16;
    fn luminance(): f32;
    fn isZero(): bool;
    fn approxEql(other: RgbF32, eps: f32): bool;
}

export class RgbaF32 {
    r: f32,
    g: f32,
    b: f32,
    a: f32,
    fn new(r: f32, g: f32, b: f32, a: f32): RgbaF32;
    fn zero(): RgbaF32;
    fn opaqueBlack(): RgbaF32;
    fn opaqueWhite(): RgbaF32;
    fn rgb(): RgbF32;
    fn toF16(): RgbaF16;
    fn isZero(): bool;
    fn isTransparent(): bool;
    fn approxEql(other: RgbaF32, eps: f32): bool;
}

export class RgbF16 {
    r: F16,
    g: F16,
    b: F16,
    fn new(r: F16, g: F16, b: F16): RgbF16;
    fn zero(): RgbF16;
    fn toF32(): RgbF32;
    fn withAlpha(a: F16): RgbaF16;
}

export class RgbaF16 {
    r: F16,
    g: F16,
    b: F16,
    a: F16,
    fn new(r: F16, g: F16, b: F16, a: F16): RgbaF16;
    fn zero(): RgbaF16;
    fn toF32(): RgbaF32;
    fn rgb(): RgbF16;
}

export class RgbaSample {
    r: Sample,
    g: Sample,
    b: Sample,
    a: Sample,
    fn toRgbaF32(): RgbaF32;
}

export fn linearToSrgb(linear: f32): f32;
export fn srgbToLinear(srgb: f32): f32;
export class ChannelGroup {
    name: Text,
    channel_indices: []usize,
    fn len(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ChannelGroups {
    groups: []ChannelGroup,
    fn fromChannelList(allocator: std.mem.Allocator, channels: ChannelList): ChannelGroups ! ExrError;
    fn findGroup(prefix: &[]u8): ChannelGroup?;
    fn len(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn extractPrefix(channel_name: &[]u8): &[]u8;
export fn extractLeafName(channel_name: &[]u8): &[]u8;
export enum CropMode {
    zero = 0,
    transparent = 1,
    near_zero = 2
}

export class CropWindow {
    min_x: usize,
    min_y: usize,
    width: usize,
    height: usize,
    fn isEmpty(): bool;
    fn toIntegerBounds(source_origin: Vec2I32): IntegerBounds;
}

export fn detectCropWindowRgbaF32(pixels: &[]RgbaF32, size: Vec2Usize, mode: CropMode, epsilon: f32): CropWindow?;
export fn detectCropWindowF32(samples: &[]f32, size: Vec2Usize, epsilon: f32): CropWindow?;
export fn cropSamplesF32(allocator: std.mem.Allocator, src: &[]f32, src_size: Vec2Usize, window: CropWindow): []f32 ! ExrError;
export fn cropSamplesF16(allocator: std.mem.Allocator, src: &[]F16, src_size: Vec2Usize, window: CropWindow): []F16 ! ExrError;
export fn cropSamplesU32(allocator: std.mem.Allocator, src: &[]u32, src_size: Vec2Usize, window: CropWindow): []u32 ! ExrError;
export fn cropRgbaF32(allocator: std.mem.Allocator, src: &[]RgbaF32, src_size: Vec2Usize, window: CropWindow): []RgbaF32 ! ExrError;
export class PixelVecRgbaF32 {
    resolution: Vec2Usize,
    pixels: []RgbaF32,
    fn init(allocator: std.mem.Allocator, resolution: Vec2Usize, fill: RgbaF32): PixelVecRgbaF32 ! ExrError;
    fn getPixel(x: usize, y: usize): RgbaF32;
    fn setPixel(_: auto, x: usize, y: usize, pixel: RgbaF32);
    fn pixelCount(): usize;
    fn clone(allocator: std.mem.Allocator): PixelVecRgbaF32 ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PixelVecRgbF32 {
    resolution: Vec2Usize,
    pixels: []RgbF32,
    fn init(allocator: std.mem.Allocator, resolution: Vec2Usize, fill: RgbF32): PixelVecRgbF32 ! ExrError;
    fn getPixel(x: usize, y: usize): RgbF32;
    fn setPixel(_: auto, x: usize, y: usize, pixel: RgbF32);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PixelVecRgbaF16 {
    resolution: Vec2Usize,
    pixels: []RgbaF16,
    fn init(allocator: std.mem.Allocator, resolution: Vec2Usize, fill: RgbaF16): PixelVecRgbaF16 ! ExrError;
    fn getPixel(x: usize, y: usize): RgbaF16;
    fn setPixel(_: auto, x: usize, y: usize, pixel: RgbaF16);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PixelVecRgbF16 {
    resolution: Vec2Usize,
    pixels: []RgbF16,
    fn init(allocator: std.mem.Allocator, resolution: Vec2Usize, fill: RgbF16): PixelVecRgbF16 ! ExrError;
    fn getPixel(x: usize, y: usize): RgbF16;
    fn setPixel(_: auto, x: usize, y: usize, pixel: RgbF16);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export union Blocks {
    scan_lines: void,
    tiles: Vec2Usize,
    fn toBlockDescription(): BlockDescription;
    fn fromBlockDescription(bd: BlockDescription): Blocks;
}

export class Encoding {
    compression: Compression,
    blocks: Blocks,
    line_order: LineOrder,
    fn scanlines(compression: Compression): Encoding;
    fn tiled(tile_size: Vec2Usize, compression: Compression): Encoding;
}

export union FlatSamples {
    f16_samples: []F16,
    f32_samples: []f32,
    u32_samples: []u32,
    fn allocZero(allocator: std.mem.Allocator, sample_type: SampleType, count: usize): FlatSamples ! ExrError;
    fn sampleType(): SampleType;
    fn len(): usize;
    fn getSample(index: usize): Sample;
    fn getF32(index: usize): f32;
    fn getF16(index: usize): F16;
    fn toF32Slice(allocator: std.mem.Allocator): []f32 ! ExrError;
    fn clone(allocator: std.mem.Allocator): FlatSamples ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class AnyChannel {
    name: Text,
    sample_data: FlatSamples,
    quantize_linearly: bool,
    sampling: Vec2Usize,
    fn new(allocator: std.mem.Allocator, name: &[]u8, sample_data: FlatSamples, quantize_linearly: bool): AnyChannel ! ExrError;
    fn toChannelDescription(allocator: std.mem.Allocator): ChannelDescription ! ExrError;
    fn clone(allocator: std.mem.Allocator): AnyChannel ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class AnyChannels {
    list: []AnyChannel,
    fn empty(): AnyChannels;
    fn fromOwned(channels: []AnyChannel): AnyChannels;
    fn sortByName(_: auto);
    fn len(): usize;
    fn findIndex(name: &[]u8): usize?;
    fn findIndexCaseInsensitive(name: &[]u8): usize?;
    fn findChannel(name: &[]u8): AnyChannel?;
    fn toChannelList(allocator: std.mem.Allocator): ChannelList ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Layer {
    channel_data: AnyChannels,
    attributes: LayerAttributes,
    size: Vec2Usize,
    encoding: Encoding,
    fn new(size: Vec2Usize, attributes: LayerAttributes, encoding: Encoding, channels: AnyChannels): Layer;
    fn toHeader(allocator: std.mem.Allocator, shared_attributes: ImageAttributes): Header ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FlatImage {
    attributes: ImageAttributes,
    layers: []Layer,
    fn fromSingleLayer(allocator: std.mem.Allocator, attributes: ImageAttributes, layer: Layer): FlatImage ! ExrError;
    fn fromLayers(attributes: ImageAttributes, layers: []Layer): FlatImage;
    fn toMetaData(allocator: std.mem.Allocator): MetaData ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RgbaImage {
    attributes: ImageAttributes,
    layer_attributes: LayerAttributes,
    encoding: Encoding,
    pixels: PixelVecRgbaF32,
    fn width(): usize;
    fn height(): usize;
    fn getPixel(x: usize, y: usize): RgbaF32;
    fn setPixel(_: auto, x: usize, y: usize, pixel: RgbaF32);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RgbImage {
    attributes: ImageAttributes,
    layer_attributes: LayerAttributes,
    encoding: Encoding,
    pixels: PixelVecRgbF32,
    fn width(): usize;
    fn height(): usize;
    fn getPixel(x: usize, y: usize): RgbF32;
    fn setPixel(_: auto, x: usize, y: usize, pixel: RgbF32);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class LevelData {
    level_index: Vec2Usize,
    size: Vec2Usize,
    samples: FlatSamples,
    fn clone(allocator: std.mem.Allocator): LevelData ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RipMaps {
    level_count: Vec2Usize,
    rounding_mode: RoundingMode,
    map_data: []LevelData,
    fn getLevel(level_x: usize, level_y: usize): LevelData?;
    fn baseLevel(): LevelData?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export union Levels {
    singular: LevelData,
    mip_maps: struct {
        rounding_mode: RoundingMode,
        level_data: []LevelData,
    },
    rip_maps: RipMaps,
    fn levelMode(): LevelMode;
    fn baseLevel(): LevelData?;
    fn totalLevelCount(): usize;
    fn getLevel(lx: usize, ly: usize): LevelData?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn downsampleBoxF32(allocator: std.mem.Allocator, src: &[]f32, src_size: Vec2Usize, dst_size: Vec2Usize): []f32 ! ExrError;
export fn downsampleBoxF16(allocator: std.mem.Allocator, src: &[]F16, src_size: Vec2Usize, dst_size: Vec2Usize): []F16 ! ExrError;
export fn downsampleFlatSamples(allocator: std.mem.Allocator, src: FlatSamples, src_size: Vec2Usize, dst_size: Vec2Usize): FlatSamples ! ExrError;
export fn generateMipMaps(allocator: std.mem.Allocator, base_size: Vec2Usize, base_samples: FlatSamples, rounding_mode: RoundingMode): Levels ! ExrError;
export fn generateRipMaps(allocator: std.mem.Allocator, base_size: Vec2Usize, base_samples: FlatSamples, rounding_mode: RoundingMode): Levels ! ExrError;
export fn chromaticitiesRec709(): Chromaticities;
export fn chromaticitiesRec2020(): Chromaticities;
export fn chromaticitiesAcesCg(): Chromaticities;
export fn chromaticitiesAces2065(): Chromaticities;
export fn chromaticitiesDisplayP3(): Chromaticities;
export fn rgbToXyzMatrix(chroma: Chromaticities, white_luminance: f32): Matrix3x3 ! ExrError;
export fn invertMatrix3x3(m: Matrix3x3): Matrix3x3 ! ExrError;
export fn xyzToRgbMatrix(chroma: Chromaticities, white_luminance: f32): Matrix3x3 ! ExrError;
export fn transformRgb(m: Matrix3x3, c: RgbF32): RgbF32;
export fn mulMatrix3x3(a: Matrix3x3, b: Matrix3x3): Matrix3x3;
export fn applyExposureRgb(c: RgbF32, stops: f32): RgbF32;
export fn toneMapReinhard(c: RgbF32): RgbF32;
export fn toneMapAcesFilmic(c: RgbF32): RgbF32;
export fn rgbaHdrToSrgb8(p: RgbaF32): [4]u8;
export fn srgb8ToLinearRgba(rgba: [4]u8): RgbaF32;
export fn premultiplyAlpha(p: RgbaF32): RgbaF32;
export fn unpremultiplyAlpha(p: RgbaF32): RgbaF32;
export class Vec3F32 {
    x: f32,
    y: f32,
    z: f32,
    fn new(x: f32, y: f32, z: f32): Vec3F32;
    fn length(): f32;
    fn normalize(): Vec3F32;
    fn dot(other: Vec3F32): f32;
    fn cross(other: Vec3F32): Vec3F32;
}

export enum CubeFace {
    pos_x = 0,
    neg_x = 1,
    pos_y = 2,
    neg_y = 3,
    pos_z = 4,
    neg_z = 5
}

export class CubeFaceCoord {
    face: CubeFace,
    uv: Vec2F32,
}

export fn latLongAnglesToDirection(latitude: f32, longitude: f32): Vec3F32;
export fn directionToLatLongAngles(dir: Vec3F32): Vec2F32;
export fn latLongPixelToDirection(size: Vec2Usize, x: f32, y: f32): Vec3F32;
export fn directionToLatLongPixel(size: Vec2Usize, dir: Vec3F32): Vec2F32;
export fn directionToCubeFace(dir: Vec3F32): CubeFaceCoord;
export fn cubeFaceToDirection(face: CubeFace, uv: Vec2F32): Vec3F32;
export fn cubeFaceCoordToStripPixel(face_size: usize, coord: CubeFaceCoord): Vec2F32;
export fn sampleBilinearRgba(pixels: &[]RgbaF32, size: Vec2Usize, fx: f32, fy: f32, wrap_x: bool): RgbaF32;
export fn sampleEnvMapRgba(pixels: &[]RgbaF32, size: Vec2Usize, env_map: EnvironmentMap, dir: Vec3F32): RgbaF32;
export fn cubeMapToLatLong(allocator: std.mem.Allocator, cube_pixels: &[]RgbaF32, cube_size: Vec2Usize, out_size: Vec2Usize): []RgbaF32 ! ExrError;
export fn defaultViewName(multi_view: TextVector): &[]u8;
export fn viewFromChannelName(channel_name: &[]u8, multi_view: TextVector): &[]u8;
export fn removeViewName(allocator: std.mem.Allocator, channel_name: &[]u8, view_name: &[]u8): []u8 ! ExrError;
export fn insertViewName(allocator: std.mem.Allocator, channel_name: &[]u8, view_name: &[]u8): []u8 ! ExrError;
export fn channelIndicesInView(allocator: std.mem.Allocator, channels: ChannelList, multi_view: TextVector, view_name: &[]u8): []usize ! ExrError;
export fn areViewCounterparts(allocator: std.mem.Allocator, ch_a: &[]u8, ch_b: &[]u8, multi_view: TextVector): bool ! ExrError;
export fn flipHorizontalRgba(pixels: []RgbaF32, size: Vec2Usize);
export fn flipVerticalRgba(pixels: []RgbaF32, size: Vec2Usize);
export fn rotate90CwRgba(allocator: std.mem.Allocator, src: PixelVecRgbaF32): PixelVecRgbaF32 ! ExrError;
export fn rotate90CcwRgba(allocator: std.mem.Allocator, src: PixelVecRgbaF32): PixelVecRgbaF32 ! ExrError;
export fn resizeBilinearRgba(allocator: std.mem.Allocator, src: PixelVecRgbaF32, new_size: Vec2Usize): PixelVecRgbaF32 ! ExrError;
export enum BlendMode {
    over = 0,
    add = 1,
    multiply = 2,
    replace = 3
}

export fn compositeRgbaInPlace(bg: &mut PixelVecRgbaF32, fg: PixelVecRgbaF32, offset: Vec2I32, mode: BlendMode);
export fn alignDataWindowToDisplayWindow(allocator: std.mem.Allocator, data_pixels: PixelVecRgbaF32, data_window: IntegerBounds, display_window: IntegerBounds, fill_color: RgbaF32): PixelVecRgbaF32 ! ExrError;
export class ChannelStats {
    sample_count: usize,
    finite_count: usize,
    nan_count: usize,
    inf_count: usize,
    negative_count: usize,
    min_val: f64,
    max_val: f64,
    mean: f64,
    variance: f64,
    std_dev: f64,
    rms: f64,
    fn dynamicRangeStops(): f64;
}

export fn computeStatsF32(samples: &[]f32): ChannelStats;
export fn computeStatsFlatSamples(samples: FlatSamples): ChannelStats;
export fn logAverageLuminance(pixels: &[]RgbaF32): f64;
export class ImageDiffMetrics {
    max_abs_error: f64,
    mean_abs_error: f64,
    rmse: f64,
    psnr_db: f64,
}

export fn compareBuffersF32(reference: &[]f32, actual: &[]f32, peak_value: f64): ImageDiffMetrics ! ExrError;
export fn generatePreviewFromRgbaF32(allocator: std.mem.Allocator, src: &[]RgbaF32, src_size: Vec2Usize, preview_size: Vec2Usize): Preview ! ExrError;
export fn fitPreviewSize(src_size: Vec2Usize, max_dim: usize): Vec2Usize;
export class DeepRgbaImage {
    resolution: Vec2Usize,
    compression: Compression,
    pixels: []std.ArrayListUnmanaged(DeepRgbaSample),
    fn init(allocator: std.mem.Allocator, resolution: Vec2Usize, compression: Compression): DeepRgbaImage ! ExrError;
    fn addSample(_: auto, allocator: std.mem.Allocator, x: usize, y: usize, sample: DeepRgbaSample): void ! ExrError;
    fn samplesAt(x: usize, y: usize): &[]DeepRgbaSample;
    fn totalSampleCount(): usize;
    fn maxSamplesPerPixel(): usize;
    fn sortAllByDepth(_: auto);
    fn flattenToRgba(allocator: std.mem.Allocator): PixelVecRgbaF32 ! ExrError;
    fn writeToBuffer(allocator: std.mem.Allocator): []u8 ! ExrError;
    fn readFromSlice(allocator: std.mem.Allocator, data: &[]u8, pedantic: bool): DeepRgbaImage ! ExrError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn sanitizeNonFiniteRgba(pixels: []RgbaF32, replacement: f32): usize;
export fn clampRgbRange(pixels: []RgbaF32, min_val: f32, max_val: f32);
export fn extractBrightPassRgba(allocator: std.mem.Allocator, src: PixelVecRgbaF32, threshold: f32): PixelVecRgbaF32 ! ExrError;
export fn boxBlurRgba(allocator: std.mem.Allocator, src: PixelVecRgbaF32, radius: usize): PixelVecRgbaF32 ! ExrError;
export fn gaussianBlurRgba(allocator: std.mem.Allocator, src: PixelVecRgbaF32, sigma: f32): PixelVecRgbaF32 ! ExrError;
export fn sobelLuminanceGradient(allocator: std.mem.Allocator, src: PixelVecRgbaF32): []f32 ! ExrError;
export class ReadConfig {
    pedantic: bool,
    on_progress: ProgressCallback?,
    fn default(): ReadConfig;
    fn strict(): ReadConfig;
}

export fn readMetaDataFromSlice(allocator: std.mem.Allocator, data: &[]u8, pedantic: bool): MetaData ! ExrError;
export fn readMetaDataFromFile(allocator: std.mem.Allocator, path: &[]u8, pedantic: bool): MetaData ! ExrError;
export fn readAllFlatLayersFromSlice(allocator: std.mem.Allocator, data: &[]u8, config: ReadConfig): FlatImage ! ExrError;
export fn readFirstFlatLayerFromSlice(allocator: std.mem.Allocator, data: &[]u8, config: ReadConfig): FlatImage ! ExrError;
export fn layerToRgbaF32(allocator: std.mem.Allocator, layer: Layer, default_alpha: f32): PixelVecRgbaF32 ! ExrError;
export fn layerToRgbF32(allocator: std.mem.Allocator, layer: Layer): PixelVecRgbF32 ! ExrError;
export fn readFirstRgbaLayerFromSlice(allocator: std.mem.Allocator, data: &[]u8, config: ReadConfig): RgbaImage ! ExrError;
export fn readFirstRgbLayerFromSlice(allocator: std.mem.Allocator, data: &[]u8, config: ReadConfig): RgbImage ! ExrError;
export fn readAllFlatLayersFromFile(allocator: std.mem.Allocator, path: &[]u8): FlatImage ! ExrError;
export fn readFirstFlatLayerFromFile(allocator: std.mem.Allocator, path: &[]u8): FlatImage ! ExrError;
export fn readFirstRgbaLayerFromFile(allocator: std.mem.Allocator, path: &[]u8): RgbaImage ! ExrError;
export class ChannelRequest {
    name: &[]u8,
    required: bool,
    default_value: f32,
    case_insensitive: bool,
    fn requiredChannel(name: &[]u8): ChannelRequest;
    fn optionalChannel(name: &[]u8, default_value: f32): ChannelRequest;
}

export class ExtractedChannel {
    name: Text,
    found_in_file: bool,
    source_sample_type: SampleType?,
    samples: []f32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ExtractedChannels {
    resolution: Vec2Usize,
    channels: []ExtractedChannel,
    fn channelCount(): usize;
    fn find(name: &[]u8): ExtractedChannel?;
    fn sampleAt(channel_idx: usize, x: usize, y: usize): f32;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn extractSpecificChannelsFromLayer(allocator: std.mem.Allocator, layer: Layer, requests: &[]ChannelRequest): ExtractedChannels ! ExrError;
export fn readSpecificChannelsFromSlice(allocator: std.mem.Allocator, data: &[]u8, requests: &[]ChannelRequest, config: ReadConfig): ExtractedChannels ! ExrError;
export fn readSpecificChannelsFromNamedLayer(allocator: std.mem.Allocator, data: &[]u8, layer_name: &[]u8, requests: &[]ChannelRequest, config: ReadConfig): ExtractedChannels ! ExrError;
export class MultiLevelChannel {
    name: Text,
    levels: Levels,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MultiLevelLayer {
    base_size: Vec2Usize,
    level_mode: LevelMode,
    channels: []MultiLevelChannel,
    fn findChannel(name: &[]u8): MultiLevelChannel?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn readAllLevelsFromSlice(allocator: std.mem.Allocator, data: &[]u8, layer_index: usize, pedantic: bool): MultiLevelLayer ! ExrError;
export class ReadBuilder {
    config: ReadConfig,
    layer_index: usize,
    fn init(): ReadBuilder;
    fn pedantic(): ReadBuilder;
    fn nonStrict(): ReadBuilder;
    fn withProgress(cb: ProgressCallback): ReadBuilder;
    fn layer(index: usize): ReadBuilder;
    fn metaDataFromSlice(allocator: std.mem.Allocator, data: &[]u8): MetaData ! ExrError;
    fn metaDataFromFile(allocator: std.mem.Allocator, path: &[]u8): MetaData ! ExrError;
    fn firstFlatLayerFromSlice(allocator: std.mem.Allocator, data: &[]u8): FlatImage ! ExrError;
    fn allFlatLayersFromSlice(allocator: std.mem.Allocator, data: &[]u8): FlatImage ! ExrError;
    fn firstRgbaLayerFromSlice(allocator: std.mem.Allocator, data: &[]u8): RgbaImage ! ExrError;
    fn firstRgbLayerFromSlice(allocator: std.mem.Allocator, data: &[]u8): RgbImage ! ExrError;
    fn specificChannelsFromSlice(allocator: std.mem.Allocator, data: &[]u8, requests: &[]ChannelRequest): ExtractedChannels ! ExrError;
    fn specificChannelsFromNamedLayer(allocator: std.mem.Allocator, data: &[]u8, layer_name: &[]u8, requests: &[]ChannelRequest): ExtractedChannels ! ExrError;
    fn allLevelsFromSlice(allocator: std.mem.Allocator, data: &[]u8): MultiLevelLayer ! ExrError;
    fn firstFlatLayerFromFile(allocator: std.mem.Allocator, path: &[]u8): FlatImage ! ExrError;
    fn allFlatLayersFromFile(allocator: std.mem.Allocator, path: &[]u8): FlatImage ! ExrError;
    fn firstRgbaLayerFromFile(allocator: std.mem.Allocator, path: &[]u8): RgbaImage ! ExrError;
}

export fn read(): ReadBuilder;
export fn writeFlatImageToBuffer(allocator: std.mem.Allocator, image: FlatImage, strict: bool): []u8 ! ExrError;
export fn writeRgbaF32ToBuffer(allocator: std.mem.Allocator, resolution: Vec2Usize, pixels: &[]RgbaF32, encoding: Encoding, sample_type: SampleType): []u8 ! ExrError;
export fn writeRgbF32ToBuffer(allocator: std.mem.Allocator, resolution: Vec2Usize, pixels: &[]RgbF32, encoding: Encoding, sample_type: SampleType): []u8 ! ExrError;
export fn writeRgbaImageToBuffer(allocator: std.mem.Allocator, image: RgbaImage, sample_type: SampleType): []u8 ! ExrError;
export fn writeRgbImageToBuffer(allocator: std.mem.Allocator, image: RgbImage, sample_type: SampleType): []u8 ! ExrError;
export fn writeFlatImageToFile(allocator: std.mem.Allocator, path: &[]u8, image: FlatImage): void ! ExrError;
export fn writeRgbaFile(allocator: std.mem.Allocator, path: &[]u8, resolution: Vec2Usize, pixels: &[]RgbaF32): void ! ExrError;
export fn writeRgbFile(allocator: std.mem.Allocator, path: &[]u8, resolution: Vec2Usize, pixels: &[]RgbF32): void ! ExrError;
export class WriteBuilder {
    encoding: Encoding,
    sample_type: SampleType,
    strict: bool,
    fn init(): WriteBuilder;
    fn withCompression(comp: Compression): WriteBuilder;
    fn withEncoding(enc: Encoding): WriteBuilder;
    fn withTiles(tile_size: Vec2Usize): WriteBuilder;
    fn withLineOrder(order: LineOrder): WriteBuilder;
    fn withSampleType(st: SampleType): WriteBuilder;
    fn nonStrict(): WriteBuilder;
    fn rgbaToBuffer(allocator: std.mem.Allocator, resolution: Vec2Usize, pixels: &[]RgbaF32): []u8 ! ExrError;
    fn rgbToBuffer(allocator: std.mem.Allocator, resolution: Vec2Usize, pixels: &[]RgbF32): []u8 ! ExrError;
    fn flatImageToBuffer(allocator: std.mem.Allocator, image: FlatImage): []u8 ! ExrError;
    fn rgbaToFile(allocator: std.mem.Allocator, path: &[]u8, resolution: Vec2Usize, pixels: &[]RgbaF32): void ! ExrError;
    fn rgbToFile(allocator: std.mem.Allocator, path: &[]u8, resolution: Vec2Usize, pixels: &[]RgbF32): void ! ExrError;
}

export fn write(): WriteBuilder;
export fn writeMultiLevelLayerToBuffer(allocator: std.mem.Allocator, layer: MultiLevelLayer, tile_size: Vec2Usize, rounding_mode: RoundingMode, compression: Compression): []u8 ! ExrError;
