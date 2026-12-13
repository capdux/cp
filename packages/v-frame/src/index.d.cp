// Type definitions for CP

export class ChromaDimensions {
    width: usize,
    height: usize,
    fn eql(other: ChromaDimensions): bool;
    fn pixelCount(): usize;
}

export class SubsampleRatio {
    x: u8,
    y: u8,
    fn eql(other: SubsampleRatio): bool;
    fn isSubsampled(): bool;
}

export fn isPixelType(comptime T: type): bool;
export fn assertPixelType(comptime T: type);
export fn pixelByteWidth(comptime T: type): usize;
export fn isValidBitDepth(bit_depth: u8): bool;
export fn matchesBitDepth(comptime T: type, bit_depth: u8): bool;
export fn bitDepthMax(bit_depth: u8): !u16;
export fn bitDepthMidpoint(bit_depth: u8): !u16;
export fn pixelToU16(comptime T: type, val: T): u16;
export fn pixelFromU8(comptime T: type, val: u8): T;
export fn pixelTryToU8(comptime T: type, val: T): !u8;
export fn pixelTryFromU16(comptime T: type, val: u16): !T;
export fn clampToBitDepth(value: i32, bit_depth: u8): !u16;
export fn pixelAbsDiff(comptime T: type, a: T, b: T): u32;
export fn pixelToLeBytes(comptime T: type, val: T): [2]u8;
export fn pixelFromLeBytes(comptime T: type, bytes: &[]u8): T;
export fn convertBitDepth(val: u16, src_depth: u8, dst_depth: u8): !u16;
export fn effectiveAlignment(comptime T: type): usize;
export fn AlignedData(comptime T: type): type;
export class PlaneGeometry {
    width_val: usize,
    height_val: usize,
    stride_val: usize,
    pad_left_val: usize,
    pad_right_val: usize,
    pad_top_val: usize,
    pad_bottom_val: usize,
    subsampling_x_val: u8,
    subsampling_y_val: u8,
    fn new(w: usize, h: usize, p_left: usize, p_right: usize, p_top: usize, p_bottom: usize, ss_x: u8, ss_y: u8): PlaneGeometry?;
    fn unpadded(w: usize, h: usize, ss_x: u8, ss_y: u8): PlaneGeometry?;
    fn width(): usize;
    fn height(): usize;
    fn stride(): usize;
    fn padLeft(): usize;
    fn padRight(): usize;
    fn padTop(): usize;
    fn padBottom(): usize;
    fn subsamplingX(): u8;
    fn subsamplingY(): u8;
    fn hasPadding(): bool;
    fn forSubsampling(subsampling: ChromaSubsampling): !PlaneGeometry?;
    fn subsampled(x: usize, y: usize): !PlaneGeometry;
    fn dataOrigin(): usize;
    fn allocHeight(): usize;
    fn allocSize(): usize;
    fn visiblePixelCount(): usize;
    fn rowOffset(y: usize): usize?;
    fn pixelOffset(x: usize, y: usize): usize?;
    fn isInBounds(x: usize, y: usize): bool;
    fn eql(other: PlaneGeometry): bool;
}

export fn MinMax(comptime T: type): type;
export fn RowIter(comptime T: type): type;
export fn RowIterMut(comptime T: type): type;
export fn PixelIter(comptime T: type): type;
export fn ByteDataIter(comptime T: type): type;
export fn Plane(comptime T: type): type;
export fn describeFrameError(err: FrameError): &[]u8;
export fn Frame(comptime T: type): type;
export class FrameBuilder {
    width: usize,
    height: usize,
    subsampling: ChromaSubsampling,
    bit_depth: u8,
    pad_left: usize,
    pad_right: usize,
    pad_top: usize,
    pad_bottom: usize,
    fn new(width: usize, height: usize, subsampling: ChromaSubsampling, bit_depth: u8): FrameBuilder;
    fn lumaPaddingLeft(_: auto, pad: usize): &mut FrameBuilder;
    fn lumaPaddingRight(_: auto, pad: usize): &mut FrameBuilder;
    fn lumaPaddingTop(_: auto, pad: usize): &mut FrameBuilder;
    fn lumaPaddingBottom(_: auto, pad: usize): &mut FrameBuilder;
    fn lumaPaddingAll(_: auto, pad: usize): &mut FrameBuilder;
    fn build(comptime T: type, alloc: std.mem.Allocator): !Frame(T);
}

