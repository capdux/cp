// Type definitions for CP

export enum CompressionFamily {
    BlockCompression,
    Etc,
    Eac,
    Pvrtc,
    Astc,
    Atc,
    Uncompressed
}

export enum AtcCompression {
    Rgb,
    RgbaExplicit,
    RgbaInterpolated,
    Unknown
}

export enum DdsCompression {
    Bc1,
    Bc2,
    Bc3,
    Bc4,
    Bc5,
    Bc6h,
    Bc7,
    Rgba32,
    Rgb24,
    Unknown
}

export enum Compression {
    Av1,
    Hevc,
    Jpeg,
    Unknown
}

export enum PkmCompression {
    Etc1,
    Etc2,
    Etc2A1,
    Etc2A8,
    EacR,
    EacRg,
    EacRSigned,
    EacRgSigned,
    Unknown
}

export enum PvrtcCompression {
    Pvrtc2BppRgb,
    Pvrtc2BppRgba,
    Pvrtc4BppRgb,
    Pvrtc4BppRgba,
    Etc2Rgb,
    Etc2Rgba,
    Etc2RgbA1,
    EacR11,
    EacRg11,
    Unknown
}

export enum ImageError {
    NotSupported,
    CorruptedImage,
    UnexpectedEof,
    InvalidData,
    IoError
}

export fn formatImageError(err: ImageError): &[]u8;
export enum SizeOrdering {
    Less,
    Equal,
    Greater
}

export class ImageSize {
    width: usize,
    height: usize,
    fn eql(other: ImageSize): bool;
    fn cmp(other: ImageSize): SizeOrdering;
}

export union(enum) ImageType {
    Aseprite: void,
    Astc: void,
    Atc: AtcCompression,
    Bmp: void,
    Dds: DdsCompression,
    Eac: PkmCompression,
    Etc2: PkmCompression,
    Exr: void,
    Farbfeld: void,
    Gif: void,
    Hdr: void,
    Heif: Compression,
    Ico: void,
    Ilbm: void,
    Jpeg: void,
    Jxl: void,
    Ktx2: void,
    Png: void,
    Pnm: void,
    Pvrtc: PvrtcCompression,
    Psd: void,
    Qoi: void,
    Tga: void,
    Tiff: void,
    Vtf: void,
    Webp: void,
    fn compressionFamily(): CompressionFamily?;
    fn isBlockCompressed(): bool;
    fn containerFormat(): (&[]u8)?;
    fn isMultiCompressionContainer(): bool;
}

export union(enum) ImageSizeResult {
    ok: ImageSize,
    err: ImageError,
}

export union(enum) ImageTypeResult {
    ok: ImageType,
    err: ImageError,
}

export union(enum) U8Result {
    ok: u8,
    err: ImageError,
}

export union(enum) U16Result {
    ok: u16,
    err: ImageError,
}

export union(enum) U32Result {
    ok: u32,
    err: ImageError,
}

export union(enum) I32Result {
    ok: i32,
    err: ImageError,
}

export union(enum) U64Result {
    ok: u64,
    err: ImageError,
}

export union(enum) UsizeResult {
    ok: usize,
    err: ImageError,
}

export class Cursor {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): Cursor;
    fn streamPosition(): u64;
    fn seekStart(_: auto, offset: u64): ImageError?;
    fn seekCurrent(_: auto, delta: i64): ImageError?;
    fn seekEnd(_: auto, delta: i64): ImageError?;
    fn readExact(_: auto, dst: []u8): ImageError?;
    fn read(_: auto, dst: []u8): usize;
    fn readLimited(_: auto, dst: []u8, limit: usize): usize;
}

export enum Endian {
    Little,
    Big
}

export fn readU64(reader: &mut Cursor, endianness: Endian): U64Result;
export fn readI32(reader: &mut Cursor, endianness: Endian): I32Result;
export fn readU32(reader: &mut Cursor, endianness: Endian): U32Result;
export fn readU24(reader: &mut Cursor, endianness: Endian): U32Result;
export fn readU16(reader: &mut Cursor, endianness: Endian): U16Result;
export fn readU8(reader: &mut Cursor): U8Result;
export fn readBits(source: u128, num_bits: usize, offset: usize, total_bits: usize): UsizeResult;
export class TagInfo {
    tag: [4]u8,
    size: usize,
}

export union(enum) TagResult {
    ok: TagInfo,
    err: ImageError,
}

export fn readTag(reader: &mut Cursor): TagResult;
export class CappedBuf {
    buf: [1024]u8,
    len: usize,
    fn slice(): &[]u8;
}

export union(enum) CappedBufResult {
    ok: CappedBuf,
    err: ImageError,
}

export fn isAsciiWhitespace(b: u8): bool;
export fn readUntilCapped(reader: &mut Cursor, delimiter: u8, max_size: usize): CappedBufResult;
export fn readUntilWhitespace(reader: &mut Cursor, max_size: usize): CappedBufResult;
export fn readLineCapped(reader: &mut Cursor, max_size: usize): CappedBufResult;
export fn readNullTerminatedString(reader: &mut Cursor, max_size: usize): CappedBufResult;
export fn bytesEqual(a: &[]u8, b: &[]u8): bool;
export fn startsWith(data: &[]u8, prefix: &[]u8): bool;
export fn trimAscii(s: &[]u8): &[]u8;
export fn parseUsizeAscii(s: &[]u8): usize?;
export fn atcSize(reader: &mut Cursor): ImageSizeResult;
export fn atcMatches(header: &[]u8): bool;
export fn atcDetectCompression(reader: &mut Cursor): AtcCompression;
export fn ddsSize(reader: &mut Cursor): ImageSizeResult;
export fn ddsMatches(header: &[]u8): bool;
export fn ddsDetectCompression(reader: &mut Cursor): DdsCompression;
export fn heifMatches(header: &[]u8, reader: &mut Cursor): Compression?;
export fn heifSize(reader: &mut Cursor): ImageSizeResult;
export fn pkmSize(reader: &mut Cursor): ImageSizeResult;
export fn pkmMatches(header: &[]u8): bool;
export fn pkmMatchesEac(header: &[]u8): bool;
export fn pkmDetectCompression(reader: &mut Cursor): PkmCompression;
export fn pvrtcSize(reader: &mut Cursor): ImageSizeResult;
export fn pvrtcMatches(header: &[]u8): bool;
export fn pvrtcDetectCompression(reader: &mut Cursor): PvrtcCompression;
export fn asepriteSize(reader: &mut Cursor): ImageSizeResult;
export fn asepriteMatches(header: &[]u8): bool;
export fn astcSize(reader: &mut Cursor): ImageSizeResult;
export fn astcMatches(header: &[]u8): bool;
export fn bmpSize(reader: &mut Cursor): ImageSizeResult;
export fn bmpMatches(header: &[]u8): bool;
export fn exrSize(reader: &mut Cursor): ImageSizeResult;
export fn exrMatches(header: &[]u8): bool;
export fn farbfeldSize(reader: &mut Cursor): ImageSizeResult;
export fn farbfeldMatches(header: &[]u8): bool;
export fn gifSize(reader: &mut Cursor): ImageSizeResult;
export fn gifMatches(header: &[]u8): bool;
export fn icoSize(reader: &mut Cursor): ImageSizeResult;
export fn icoMatches(header: &[]u8): bool;
export fn ilbmSize(reader: &mut Cursor): ImageSizeResult;
export fn ilbmMatches(header: &[]u8): bool;
export fn jpegSize(reader: &mut Cursor): ImageSizeResult;
export fn jpegMatches(header: &[]u8): bool;
export fn ktx2Size(reader: &mut Cursor): ImageSizeResult;
export fn ktx2Matches(header: &[]u8): bool;
export fn pngSize(reader: &mut Cursor): ImageSizeResult;
export fn pngMatches(header: &[]u8): bool;
export fn psdSize(reader: &mut Cursor): ImageSizeResult;
export fn psdMatches(header: &[]u8): bool;
export fn qoiSize(reader: &mut Cursor): ImageSizeResult;
export fn qoiMatches(header: &[]u8): bool;
export fn vtfSize(reader: &mut Cursor): ImageSizeResult;
export fn vtfMatches(header: &[]u8): bool;
export fn webpSize(reader: &mut Cursor): ImageSizeResult;
export fn webpMatches(header: &[]u8): bool;
export fn hdrSize(reader: &mut Cursor): ImageSizeResult;
export fn hdrMatches(header: &[]u8): bool;
export fn jxlSize(reader: &mut Cursor): ImageSizeResult;
export fn jxlMatches(header: &[]u8): bool;
export fn pnmSize(reader: &mut Cursor): ImageSizeResult;
export fn pnmMatches(header: &[]u8): bool;
export fn tgaSize(reader: &mut Cursor): ImageSizeResult;
export fn tgaMatches(header: &[]u8, reader: &mut Cursor): bool;
export fn tiffSize(reader: &mut Cursor): ImageSizeResult;
export fn tiffMatches(header: &[]u8): bool;
export fn readerType(reader: &mut Cursor): ImageTypeResult;
export fn readerSizeForType(img_type: ImageType, reader: &mut Cursor): ImageSizeResult;
export fn imageType(header: &[]u8): ImageTypeResult;
export fn readerSize(reader: &mut Cursor): ImageSizeResult;
export fn blobSize(data: &[]u8): ImageSizeResult;
export fn size(alloc: std.mem.Allocator, path: &[]u8): ImageSizeResult;
