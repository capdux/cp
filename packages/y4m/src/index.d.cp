// Type definitions for CP

export enum ParseError {
    InvalidY4M,
    Int,
    Utf8,
    General
}

export fn errorDescription(e: Error): &[]u8;
export class ByteReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): ByteReader;
    fn readUntil(_: auto, ch: u8, buf: []u8): usize ! Error;
    fn readExact(_: auto, dst: []u8): void ! Error;
    fn remaining(): usize;
}

export fn parseBytes(buf: &[]u8): usize ! Error;
export class VendorExtensionString {
    allocator: std.mem.Allocator,
    bytes: []u8,
    fn new(allocator: std.mem.Allocator, val: &[]u8): VendorExtensionString ! Error;
    fn value(): &[]u8;
    fn deinit(_: auto);
}

export class Ratio {
    num: usize,
    den: usize,
    fn new(num: usize, den: usize): Ratio;
    fn parse(val: &[]u8): Ratio ! Error;
    fn eql(other: Ratio): bool;
    fn toString(allocator: std.mem.Allocator): []u8 ! Error;
}

export enum Colorspace {
    Cmono,
    Cmono12,
    C420,
    C420p10,
    C420p12,
    C420jpeg,
    C420paldv,
    C420mpeg2,
    C422,
    C422p10,
    C422p12,
    C444,
    C444p10,
    C444p12
}

export class PlaneSizes {
    y_len: usize,
    u_len: usize,
    v_len: usize,
    fn total(): usize;
}

export fn getPlaneSizes(width: usize, height: usize, colorspace: Colorspace): PlaneSizes;
export class Limits {
    bytes: usize,
    fn defaultLimits(): Limits;
}

export class Frame {
    planes: [3]&[]u8,
    raw_params: (&[]u8)?,
    owned_params: ([]u8)?,
    allocator: std.mem.Allocator?,
    fn new(planes: [3]&[]u8, raw_params: (&[]u8)?): Frame;
    fn newOwnedParams(allocator: std.mem.Allocator, planes: [3]&[]u8, owned_params: ([]u8)?): Frame;
    fn fromU16(planes: [3]&[]u16, raw_params: (&[]u8)?): Frame;
    fn getYPlane(): &[]u8;
    fn getUPlane(): &[]u8;
    fn getVPlane(): &[]u8;
    fn getRawParams(): (&[]u8)?;
    fn deinit(_: auto);
}

export class Decoder {
    allocator: std.mem.Allocator,
    reader: ByteReader,
    params_buf: [MAX_PARAMS_SIZE]u8,
    frame_buf: []u8,
    raw_params: []u8,
    width: usize,
    height: usize,
    framerate: Ratio,
    pixel_aspect: Ratio,
    colorspace: Colorspace,
    y_len: usize,
    u_len: usize,
    fn new(allocator: std.mem.Allocator, data: &[]u8): Decoder ! Error;
    fn newWithLimits(allocator: std.mem.Allocator, data: &[]u8, limits: Limits): Decoder ! Error;
    fn readFrame(_: auto): Frame ! Error;
    fn getWidth(): usize;
    fn getHeight(): usize;
    fn getFramerate(): Ratio;
    fn getPixelAspect(): Ratio;
    fn getColorspace(): Colorspace;
    fn getRawParams(): &[]u8;
    fn getBitDepth(): usize;
    fn getBytesPerSample(): usize;
    fn deinit(_: auto);
}

export class Encoder {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    y_len: usize,
    u_len: usize,
    v_len: usize,
    fn writeFrame(_: auto, frame: &Frame): void ! Error;
    fn bytes(): &[]u8;
    fn toOwnedSlice(_: auto): []u8 ! Error;
    fn deinit(_: auto);
}

export class EncoderBuilder {
    allocator: std.mem.Allocator,
    width: usize,
    height: usize,
    framerate: Ratio,
    pixel_aspect: Ratio,
    colorspace: Colorspace,
    vendor_extensions: std.ArrayListUnmanaged([]u8),
    fn new(allocator: std.mem.Allocator, width: usize, height: usize, framerate: Ratio): EncoderBuilder;
    fn withColorspace(_: auto, colorspace: Colorspace): &mut EncoderBuilder;
    fn withPixelAspect(_: auto, pixel_aspect: Ratio): &mut EncoderBuilder;
    fn appendVendorExtension(_: auto, x_option: VendorExtensionString): &mut EncoderBuilder ! Error;
    fn writeHeader(_: auto): Encoder ! Error;
    fn deinit(_: auto);
}

export fn decode(allocator: std.mem.Allocator, data: &[]u8): Decoder ! Error;
export fn encode(allocator: std.mem.Allocator, width: usize, height: usize, framerate: Ratio): EncoderBuilder;
