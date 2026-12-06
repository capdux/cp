// Type definitions for CP

import { Vec } from "cap:collections";
export enum QoiErrorKind {
    None,
    InvalidMagic,
    InvalidChannels,
    InvalidColorSpace,
    InvalidImageDimensions,
    InvalidImageLength,
    OutputBufferTooSmall,
    UnexpectedBufferEnd,
    InvalidPadding,
    IoError
}

export class QoiError {
    kind: QoiErrorKind,
    magic: u32,
    channels: u8,
    colorspace: u8,
    width: u32,
    height: u32,
    size: usize,
    required: usize,
    message: string,
    fn ok(): QoiError;
    fn invalidMagic(magic: u32): QoiError;
    fn invalidChannels(channels: u8): QoiError;
    fn invalidColorSpace(colorspace: u8): QoiError;
    fn invalidImageDimensions(width: u32, height: u32): QoiError;
    fn invalidImageLength(size: usize, width: u32, height: u32): QoiError;
    fn outputBufferTooSmall(size: usize, required: usize): QoiError;
    fn unexpectedBufferEnd(): QoiError;
    fn invalidPadding(): QoiError;
    fn ioError(msg: string): QoiError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn description(): string;
}

export enum ColorSpace {
    Srgb = 0,
    Linear = 1
}

export class ColorSpaceResult {
    ok: bool,
    value: ColorSpace,
    err: QoiError,
}

export fn colorSpaceFromU8(raw: u8): ColorSpaceResult;
export enum Channels {
    Rgb = 3,
    Rgba = 4
}

export class ChannelsResult {
    ok: bool,
    value: Channels,
    err: QoiError,
}

export fn channelsFromU8(raw: u8): ChannelsResult;
export fn saturatingMulUsize(a: usize, b: usize): usize;
export fn readBeU32(data: &[]u8, offset: usize): u32;
export fn writeBeU32(buf: []u8, offset: usize, val: u32);
export fn isValidPadding(data: &[]u8, offset: usize): bool;
export fn writePadding(buf: []u8, offset: usize);
export class HeaderResult {
    ok: bool,
    value: Header,
    err: QoiError,
}

export class Header {
    width: u32,
    height: u32,
    channels: Channels,
    colorspace: ColorSpace,
    fn default(): Header;
    fn tryNew(width: u32, height: u32, channels: Channels, colorspace: ColorSpace): HeaderResult;
    fn withChannels(channels: Channels): Header;
    fn withColorspace(colorspace: ColorSpace): Header;
    fn encodeInto(out: []u8): bool;
    fn encode(): [14]u8;
    fn decode(data: &[]u8): HeaderResult;
    fn nPixels(): usize;
    fn nBytes(): usize;
    fn encodeMaxLen(): usize;
    fn equals(other: Header): bool;
}

export class Pixel {
    r: u8,
    g: u8,
    b: u8,
    a: u8,
    fn zero(): Pixel;
    fn initialPrev(): Pixel;
    fn fromRgba(r: u8, g: u8, b: u8, a: u8): Pixel;
    fn fromRgb(r: u8, g: u8, b: u8): Pixel;
    fn withA(alpha: u8): Pixel;
    fn equals(other: Pixel): bool;
    fn updateRgb(_: auto, r: u8, g: u8, b: u8);
    fn updateRgba(_: auto, r: u8, g: u8, b: u8, a: u8);
    fn updateDiff(_: auto, b1: u8);
    fn updateLuma(_: auto, b1: u8, b2: u8);
    fn hashIndex(): u8;
    fn encodeInto(px_prev: Pixel, is_rgba: bool, out: []u8, pos: usize): usize;
}

export class SizeResult {
    ok: bool,
    size: usize,
    err: QoiError,
}

export class EncodeVecResult {
    ok: bool,
    data: []u8,
    err: QoiError,
    fn deinit(_: auto);
}

export class DecodeVecResult {
    ok: bool,
    header: Header,
    data: []u8,
    err: QoiError,
    fn deinit(_: auto);
}

export class EncoderResult {
    ok: bool,
    encoder: Encoder,
    err: QoiError,
}

export class DecoderResult {
    ok: bool,
    decoder: Decoder,
    err: QoiError,
}

export fn encodeMaxLen(width: u32, height: u32, channels: Channels): usize;
export fn encodeMaxLenU8(width: u32, height: u32, channels: u8): usize;
export fn encodePixelsInto(out: []u8, start_pos: usize, data: &[]u8, channels: Channels): usize;
export class Encoder {
    data: &[]u8,
    hdr: Header,
    fn empty(): Encoder;
    fn tryNew(data: &[]u8, width: u32, height: u32): EncoderResult;
    fn withColorspace(colorspace: ColorSpace): Encoder;
    fn channels(): Channels;
    fn header(): Header;
    fn requiredBufLen(): usize;
    fn encodeToBuf(buf: []u8): SizeResult;
    fn encodeToVec(): EncodeVecResult;
}

export fn encodeToBuf(buf: []u8, data: &[]u8, width: u32, height: u32): SizeResult;
export fn encodeToVec(data: &[]u8, width: u32, height: u32): EncodeVecResult;
export fn decodePixelsSlice(data: &[]u8, start_pos: usize, out: []u8, dst_channels: u8, src_channels: u8): SizeResult;
export class Decoder {
    raw_data: &[]u8,
    cursor: usize,
    hdr: Header,
    target_channels: Channels,
    fn empty(): Decoder;
    fn tryNew(input_data: &[]u8): DecoderResult;
    fn withChannels(ch: Channels): Decoder;
    fn channels(): Channels;
    fn header(): Header;
    fn data(): &[]u8;
    fn requiredBufLen(): usize;
    fn decodeToBuf(_: auto, buf: []u8): SizeResult;
    fn decodeToVec(_: auto): DecodeVecResult;
}

export fn decodeHeader(data: &[]u8): HeaderResult;
export fn decodeToBuf(buf: []u8, data: &[]u8): HeaderResult;
export fn decodeToVec(data: &[]u8): DecodeVecResult;
