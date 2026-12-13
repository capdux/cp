// Type definitions for CP

export { Img, ImgRef, ImgVec } from "imgref";
export class EncodingErrorDetail {
    code: u32,
}

export enum ErrorKind {
    None,
    TooFewPixels,
    Unsupported,
    EncodingError,
    InvalidParameter
}

export class RavifError {
    kind: ErrorKind,
    msg: &[]u8,
    detail: EncodingErrorDetail,
    fn ok(): RavifError;
    fn tooFewPixels(): RavifError;
    fn unsupported(msg: &[]u8): RavifError;
    fn encodingError(code: u32): RavifError;
    fn invalidParameter(msg: &[]u8): RavifError;
    fn isOk(): bool;
    fn message(): &[]u8;
}

export class RGB8 {
    r: u8,
    g: u8,
    b: u8,
    fn new(r: u8, g: u8, b: u8): RGB8;
    fn withAlpha(a: u8): RGBA8;
}

export class RGBA8 {
    r: u8,
    g: u8,
    b: u8,
    a: u8,
    fn new(r: u8, g: u8, b: u8, a: u8): RGBA8;
    fn zero(): RGBA8;
    fn rgb(): RGB8;
}

export class MinMax {
    low: u8,
    high: u8,
}

export class WeighedPixel {
    weight: u16,
    r: u32,
    g: u32,
    b: u32,
}

export fn weighedPixel(px: RGBA8): WeighedPixel;
export fn clampU8(px: u8, mm: MinMax): u8;
export fn premultipliedMinmax(px: u8, alpha: u8): MinMax;
export fn bleedOpaqueColor(alloc: std.mem.Allocator, img: ImgRef<RGBA8>, bg: RGBA8): ![]RGBA8;
export fn blurTransparentPixels(alloc: std.mem.Allocator, buf: &[]RGBA8, w: usize, h: usize): ![]RGBA8;
export fn blurredDirtyAlpha(alloc: std.mem.Allocator, img: ImgRef<RGBA8>): !([]RGBA8)?;
export enum ColorModel {
    YCbCr,
    RGB
}

export enum AlphaColorMode {
    UnassociatedDirty,
    UnassociatedClean,
    Premultiplied
}

export enum BitDepth {
    Eight,
    Ten,
    Auto
}

export enum PixelRange {
    Limited,
    Full
}

export enum MatrixCoefficients {
    Identity,
    BT709,
    Unspecified,
    BT601,
    YCgCo,
    BT2020NCL,
    BT2020CL
}

export enum ChromaSampling {
    Cs420,
    Cs422,
    Cs444,
    Cs400
}

export enum BlockSize {
    BLOCK_4X4,
    BLOCK_8X8,
    BLOCK_16X16,
    BLOCK_32X32,
    BLOCK_64X64,
    BLOCK_128X128
}

export enum SGRComplexityLevel {
    Full,
    Reduced
}

export enum PredictionModesSetting {
    Simple,
    ComplexAll
}

export class PartitionRange {
    min: BlockSize,
    max: BlockSize,
    fn new(min: BlockSize, max: BlockSize): PartitionRange;
}

export class SpeedSettings {
    speed_preset: u8,
    multiref: bool,
    rdo_lookahead_frames: usize,
    fast_deblock: bool,
    reduced_tx_set: bool,
    tx_domain_distortion: bool,
    tx_domain_rate: bool,
    encode_bottomup: bool,
    rdo_tx_decision: bool,
    cdef: bool,
    lrf: bool,
    enable_inter_tx_split: bool,
    sgr_complexity: SGRComplexityLevel,
    use_satd_subpel: bool,
    fine_directional_intra: bool,
    prediction_modes: PredictionModesSetting,
    partition_range: PartitionRange,
    fn fromPreset(preset: u8): SpeedSettings;
}

export class BlockRangeU8 {
    min: u8,
    max: u8,
}

export class SpeedTweaks {
    speed_preset: u8,
    fast_deblock: bool?,
    reduced_tx_set: bool?,
    tx_domain_distortion: bool?,
    tx_domain_rate: bool?,
    encode_bottomup: bool?,
    rdo_tx_decision: bool?,
    cdef: bool?,
    lrf: bool?,
    sgr_complexity_full: bool?,
    use_satd_subpel: bool?,
    inter_tx_split: bool?,
    fine_directional_intra: bool?,
    complex_prediction_modes: bool?,
    partition_range: BlockRangeU8?,
    min_tile_size: u16,
    fn fromMyPreset(speed: u8, quantizer: u8): SpeedTweaks;
    fn speedSettings(): SpeedSettings;
}

export class EncodedImage {
    avif_file: []u8,
    color_byte_size: usize,
    alpha_byte_size: usize,
    fn empty(): EncodedImage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EncodeResult {
    ok: bool,
    image: EncodedImage,
    err: RavifError,
}

export class Av1EncodeConfig {
    width: usize,
    height: usize,
    bit_depth: usize,
    quantizer: usize,
    speed: SpeedTweaks,
    threads: usize?,
    pixel_range: PixelRange,
    chroma_sampling: ChromaSampling,
    fn computeTiles(): usize;
}

export fn toTen(x: u8): u16;
export fn qualityToQuantizer(quality: f32): u8;
export class YCbCrF32 {
    y: f32,
    cb: f32,
    cr: f32,
}

export fn rgbToYcbcr(px: RGB8, depth: u8, matrix: [3]f32): YCbCrF32;
export fn rgbTo8BitYcbcr(px: RGB8, matrix: [3]f32): [3]u8;
export fn rgbTo10BitYcbcr(px: RGB8, matrix: [3]f32): [3]u16;
export fn rgbTo8BitGbr(px: RGB8): [3]u8;
export fn rgbTo10BitGbr(px: RGB8): [3]u16;
export class Encoder {
    quantizer: u8,
    alpha_quantizer: u8,
    speed: u8,
    premultiplied_alpha: bool,
    color_model: ColorModel,
    threads: usize?,
    alpha_color_mode: AlphaColorMode,
    output_depth: BitDepth,
    exif: (&[]u8)?,
    fn new(): Encoder;
    fn clone(): Encoder;
    fn withQuality(quality: f32): Encoder;
    fn withBitDepth(depth: BitDepth): Encoder;
    fn withAlphaQuality(quality: f32): Encoder;
    fn withSpeed(speed: u8): Encoder;
    fn withInternalColorModel(color_model: ColorModel): Encoder;
    fn withNumThreads(num_threads: usize?): Encoder;
    fn withAlphaColorMode(mode: AlphaColorMode): Encoder;
    fn withExif(exif_data: &[]u8): Encoder;
    fn encodeRgba(alloc: std.mem.Allocator, in_buffer: ImgRef<RGBA8>): EncodeResult;
    fn encodeRgb(alloc: std.mem.Allocator, buffer: ImgRef<RGB8>): EncodeResult;
    fn encodeRawPlanes8Bit(alloc: std.mem.Allocator, width: usize, height: usize, planes: &[][3]u8, alpha: (&[]u8)?, color_pixel_range: PixelRange, matrix_coefficients: MatrixCoefficients): EncodeResult;
    fn encodeRawPlanes10Bit(alloc: std.mem.Allocator, width: usize, height: usize, planes: &[][3]u16, alpha: (&[]u16)?, color_pixel_range: PixelRange, matrix_coefficients: MatrixCoefficients): EncodeResult;
    fn encodePlanesU16Internal(alloc: std.mem.Allocator, width: usize, height: usize, color_samples: &[]u16, alpha_samples: (&[]u16)?, color_pixel_range: PixelRange, matrix_coefficients: MatrixCoefficients, bit_depth: u8): EncodeResult;
}

