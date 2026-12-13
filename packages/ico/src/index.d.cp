// Type definitions for CP

export class ByteReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): ByteReader;
    fn remaining(): usize;
    fn readU8(_: auto): u8 ! IcoError;
    fn readU16Le(_: auto): u16 ! IcoError;
    fn readU32Le(_: auto): u32 ! IcoError;
    fn readI32Le(_: auto): i32 ! IcoError;
    fn skip(_: auto, n: usize): void ! IcoError;
}

export class ByteWriter {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): ByteWriter;
    fn deinit(_: auto);
    fn ensureCapacity(_: auto, cap: usize): void ! IcoError;
    fn writeU8(_: auto, v: u8): void ! IcoError;
    fn writeU16Le(_: auto, v: u16): void ! IcoError;
    fn writeU32Le(_: auto, v: u32): void ! IcoError;
    fn writeI32Le(_: auto, v: i32): void ! IcoError;
    fn writeAll(_: auto, data: &[]u8): void ! IcoError;
    fn writeZeros(_: auto, count: usize): void ! IcoError;
    fn toOwnedSlice(_: auto): []u8 ! IcoError;
}

export enum BmpDepth {
    One,
    Four,
    Eight,
    Sixteen,
    TwentyFour,
    ThirtyTwo
}

export enum ResourceType {
    Icon,
    Cursor
}

export class Hotspot {
    x: u16,
    y: u16,
}

export class Dimensions {
    width: u32,
    height: u32,
}

export class Rgb {
    r: u8,
    g: u8,
    b: u8,
    fn eql(other: Rgb): bool;
    fn lessThan(other: Rgb): bool;
}

export class BmpEncodeResult {
    num_colors: u8,
    bits_per_pixel: u16,
    data: []u8,
}

export class PngEncodeResult {
    bits_per_pixel: u16,
    data: []u8,
}

export class ImageStats {
    allocator: std.mem.Allocator,
    has_alpha: bool,
    has_nonbinary_alpha: bool,
    colors: std.ArrayListUnmanaged(Rgb),
    too_many_colors: bool,
    fn deinit(_: auto);
    fn findColorIndex(target: Rgb): usize?;
    fn insertColor(_: auto, target: Rgb): void ! IcoError;
}

export class IconImage {
    allocator: std.mem.Allocator,
    img_width: u32,
    img_height: u32,
    hotspot: Hotspot?,
    pixels: []u8,
    fn init(allocator: std.mem.Allocator, w: u32, h: u32): IconImage ! IcoError;
    fn fromRgbaData(allocator: std.mem.Allocator, w: u32, h: u32, rgba_bytes: &[]u8): IconImage ! IcoError;
    fn fromOwnedRgbaData(allocator: std.mem.Allocator, w: u32, h: u32, owned_rgba: []u8): IconImage ! IcoError;
    fn deinit(_: auto);
    fn clone(): IconImage ! IcoError;
    fn width(): u32;
    fn height(): u32;
    fn cursorHotspot(): Hotspot?;
    fn setCursorHotspot(_: auto, hs: Hotspot?);
    fn rgbaData(): &[]u8;
    fn rgbaDataMut(_: auto): []u8;
    fn intoRgbaData(_: auto): []u8;
    fn readPngSize(png_bytes: &[]u8): Dimensions ! IcoError;
    fn readPng(allocator: std.mem.Allocator, png_bytes: &[]u8): IconImage ! IcoError;
    fn writePng(allocator: std.mem.Allocator): []u8 ! IcoError;
    fn writePngInternal(allocator: std.mem.Allocator, stats: &ImageStats): PngEncodeResult ! IcoError;
    fn readBmpSize(reader: &mut ByteReader): Dimensions ! IcoError;
    fn readBmp(allocator: std.mem.Allocator, bmp_bytes: &[]u8): IconImage ! IcoError;
    fn writeBmpInternal(allocator: std.mem.Allocator, stats: &ImageStats): BmpEncodeResult ! IcoError;
    fn computeStats(allocator: std.mem.Allocator): ImageStats ! IcoError;
}

export class IconDirEntry {
    allocator: std.mem.Allocator,
    restype: ResourceType,
    entry_width: u32,
    entry_height: u32,
    num_colors: u8,
    color_planes: u16,
    bpp: u16,
    raw_data: []u8,
    fn deinit(_: auto);
    fn clone(): IconDirEntry ! IcoError;
    fn resourceType(): ResourceType;
    fn width(): u32;
    fn height(): u32;
    fn bitsPerPixel(): u16;
    fn cursorHotspot(): Hotspot?;
    fn isPng(): bool;
    fn data(): &[]u8;
    fn decodeSize(): Dimensions ! IcoError;
    fn decode(allocator: std.mem.Allocator): IconImage ! IcoError;
    fn encode(allocator: std.mem.Allocator, img: &IconImage): IconDirEntry ! IcoError;
    fn encodeAsBmp(allocator: std.mem.Allocator, img: &IconImage): IconDirEntry ! IcoError;
    fn encodeAsBmpInternal(allocator: std.mem.Allocator, img: &IconImage, stats: &ImageStats): IconDirEntry ! IcoError;
    fn encodeAsPng(allocator: std.mem.Allocator, img: &IconImage): IconDirEntry ! IcoError;
    fn encodeAsPngInternal(allocator: std.mem.Allocator, img: &IconImage, stats: &ImageStats): IconDirEntry ! IcoError;
}

export class IconDir {
    allocator: std.mem.Allocator,
    restype: ResourceType,
    items: std.ArrayListUnmanaged(IconDirEntry),
    fn init(allocator: std.mem.Allocator, resource_type: ResourceType): IconDir;
    fn deinit(_: auto);
    fn resourceType(): ResourceType;
    fn entries(): &[]IconDirEntry;
    fn addEntry(_: auto, entry: IconDirEntry): void ! IcoError;
    fn read(allocator: std.mem.Allocator, bytes: &[]u8): IconDir ! IcoError;
    fn write(allocator: std.mem.Allocator): []u8 ! IcoError;
}

