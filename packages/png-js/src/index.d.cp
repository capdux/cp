// Type definitions for CP

import { decompressZlib, crc32 } from "cap:deflate";
export error PngJsError { InvalidSignature, CorruptPng, InvalidChunkCrc, InvalidHeader, InvalidFilter, DecompressionFailed, UnsupportedColorType, NoAnimation, FrameOutOfRange, OutOfMemory }

export enum ColorSpace {
    DeviceGray = 1,
    DeviceRGB = 3
}

export class TextEntry {
    key: []u8,
    value: []u8,
}

export class RgbKey {
    r: u16,
    g: u16,
    b: u16,
}

export class Transparency {
    indexed: ([]u8)?,
    grayscale: u16?,
    rgb: RgbKey?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ApngFrame {
    width: u32,
    height: u32,
    x_offset: u32,
    y_offset: u32,
    delay_ms: f64,
    dispose_op: u8,
    blend_op: u8,
    data: std.ArrayList(u8),
    image_data: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Animation {
    num_frames: u32,
    num_plays: u32,
    infinite_loop: bool,
    frames: std.ArrayList(ApngFrame),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ImageSurface {
    width: u32,
    height: u32,
    data: []u8,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, width: u32, height: u32): ImageSurface ! PngJsError;
    fn deinit(_: auto);
    fn clearRect(_: auto, x: u32, y: u32, w: u32, h: u32);
    fn putImageData(_: auto, src: &[]u8, src_w: u32, src_h: u32, dx: u32, dy: u32);
    fn blendImageOver(_: auto, src: &[]u8, src_w: u32, src_h: u32, dx: u32, dy: u32);
}

export class ParseOptions {
    verify_crc: bool,
}

export class PNG {
    alloc: std.mem.Allocator,
    data: &[]u8,
    pos: usize,
    width: u32,
    height: u32,
    bits: u8,
    color_type: u8,
    compression_method: u8,
    filter_method: u8,
    interlace_method: u8,
    colors: u8,
    has_alpha_channel: bool,
    pixel_bitlength: u16,
    color_space: ColorSpace,
    palette: std.ArrayList(u8),
    decoded_palette: ([]u8)?,
    img_data: std.ArrayList(u8),
    transparency: Transparency,
    animation: Animation?,
    text: std.ArrayList(TextEntry),
    fn init(alloc: std.mem.Allocator, data: &[]u8): PNG ! PngJsError;
    fn initWithOptions(alloc: std.mem.Allocator, data: &[]u8, opts: ParseOptions): PNG ! PngJsError;
    fn deinit(_: auto);
    fn getText(key: &[]u8): (&[]u8)?;
    fn readByte(_: auto): u8;
    fn readUInt32(_: auto): u32;
    fn readUInt16(_: auto): u16;
    fn decodePixels(custom_data: (&[]u8)?): []u8 ! PngJsError;
    fn decodePixelsForSize(custom_data: (&[]u8)?, target_w: u32, target_h: u32): []u8 ! PngJsError;
    fn decodePalette(): []u8 ! PngJsError;
    fn copyToImageData(_: auto, out_rgba: []u8, pixels: &[]u8): void ! PngJsError;
    fn decode(_: auto): []u8 ! PngJsError;
    fn decodeFrames(_: auto): void ! PngJsError;
    fn renderFrame(_: auto, surface: &mut ImageSurface, frame_number: usize): void ! PngJsError;
}

export fn decodeBuffer(alloc: std.mem.Allocator, data: &[]u8): []u8 ! PngJsError;
export fn readU32BE(buf: &[]u8, pos: usize): u32;
export fn paethPredictor(a: u8, b: u8, c: u8): u8;
export fn unfilterPass(alloc: std.mem.Allocator, raw: &[]u8, pos_ptr: &mut usize, pixels: []u8, width: u32, height: u32, bpp: usize, pixel_bitlength: u16, x0: u32, y0: u32, dx: u32, dy: u32, single_pass: bool): void ! PngJsError;
