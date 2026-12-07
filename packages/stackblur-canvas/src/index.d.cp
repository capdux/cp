// Type definitions for CP

export error StackBlurError { InvalidDimensions, OutOfBounds }

export class BlurStack {
    r: u64,
    g: u64,
    b: u64,
    a: u64,
    next: usize,
}

export class ImageData {
    width: usize,
    height: usize,
    data: []u8,
    fn init(alloc: std.mem.Allocator, width: usize, height: usize): !ImageData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ImageSource {
    naturalWidth: usize,
    naturalHeight: usize,
    offsetWidth: usize,
    offsetHeight: usize,
    data: &[]u8,
}

export class Canvas {
    alloc: std.mem.Allocator,
    width: usize,
    height: usize,
    styleWidth: usize,
    styleHeight: usize,
    data: []u8,
    fn init(alloc: std.mem.Allocator, width: usize, height: usize): !Canvas;
    fn deinit(_: auto);
    fn resize(_: auto, width: usize, height: usize, skipStyles: bool): !void;
    fn clearRect(_: auto, x: usize, y: usize, w: usize, h: usize);
    fn drawImage(_: auto, src: ImageSource, dstW: usize, dstH: usize);
    fn getImageData(topX: usize, topY: usize, width: usize, height: usize): !ImageData;
    fn putImageData(_: auto, imgData: ImageData, topX: usize, topY: usize);
}

export fn clampU8Int(v: u64): u8;
export fn clampU8Float(v: f64): u8;
export fn normalizeRadius(radius: f64): usize?;
export fn initBlurRing(stacks: &mut [512]BlurStack, div: usize);
export fn processImage(img: ImageSource, canvas: &mut Canvas, radius: f64, blurAlphaChannel: bool, useOffset: bool, skipStyles: bool): !void;
export fn processCanvasRGBA(canvas: &mut Canvas, topX: usize, topY: usize, width: usize, height: usize, radius: f64): !void;
export fn processImageDataRGBA(imageData: &mut ImageData, topX: usize, topY: usize, width: usize, height: usize, radius: f64): &mut ImageData;
export fn processCanvasRGB(canvas: &mut Canvas, topX: usize, topY: usize, width: usize, height: usize, radius: f64): !void;
export fn processImageDataRGB(imageData: &mut ImageData, topX: usize, topY: usize, width: usize, height: usize, radius: f64): &mut ImageData;
