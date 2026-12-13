// Type definitions for CP

export class ScalingPoint {
    x: u8,
    y: u8,
    fn new(x: u8, y: u8): ScalingPoint;
    fn eql(other: ScalingPoint): bool;
}

export class ScalingPointsY {
    data: [14]ScalingPoint,
    len: usize,
    fn empty(): ScalingPointsY;
    fn push(_: auto, pt: ScalingPoint): bool;
    fn slice(): &[]ScalingPoint;
    fn clear(_: auto);
}

export class ScalingPointsUv {
    data: [10]ScalingPoint,
    len: usize,
    fn empty(): ScalingPointsUv;
    fn push(_: auto, pt: ScalingPoint): bool;
    fn slice(): &[]ScalingPoint;
    fn clear(_: auto);
}

export class ArCoeffsY {
    data: [24]i8,
    len: usize,
    fn empty(): ArCoeffsY;
    fn push(_: auto, c: i8): bool;
    fn slice(): &[]i8;
}

export class ArCoeffsUv {
    data: [25]i8,
    len: usize,
    fn empty(): ArCoeffsUv;
    fn push(_: auto, c: i8): bool;
    fn slice(): &[]i8;
}

export class GrainTableSegment {
    start_time: u64,
    end_time: u64,
    scaling_points_y: ScalingPointsY,
    scaling_points_cb: ScalingPointsUv,
    scaling_points_cr: ScalingPointsUv,
    scaling_shift: u8,
    ar_coeff_lag: u8,
    ar_coeffs_y: ArCoeffsY,
    ar_coeffs_cb: ArCoeffsUv,
    ar_coeffs_cr: ArCoeffsUv,
    ar_coeff_shift: u8,
    cb_mult: u8,
    cb_luma_mult: u8,
    cb_offset: u16,
    cr_mult: u8,
    cr_luma_mult: u8,
    cr_offset: u16,
    overlap_flag: bool,
    chroma_scaling_from_luma: bool,
    grain_scale_shift: u8,
    random_seed: u16,
    fn defaultSegment(start_time: u64, end_time: u64): GrainTableSegment;
    fn eql(other: GrainTableSegment): bool;
}

export class Rational64 {
    numer: i64,
    denom: i64,
    fn new(numer: i64, denom: i64): Rational64;
}

export enum ChromaSubsampling {
    Yuv420,
    Yuv422,
    Yuv444,
    Monochrome
}

export class PlaneU8 {
    data: []u8,
    width: usize,
    height: usize,
    stride: usize,
    origin: usize,
    xdec: usize,
    ydec: usize,
    fn init(alloc: std.mem.Allocator, width: usize, height: usize, xdec: usize, ydec: usize): !PlaneU8;
    fn pixelAt(x: usize, y: usize): u8;
    fn setPixel(_: auto, x: usize, y: usize, val: u8);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PlaneU16 {
    data: []u16,
    width: usize,
    height: usize,
    stride: usize,
    origin: usize,
    xdec: usize,
    ydec: usize,
    fn init(alloc: std.mem.Allocator, width: usize, height: usize, xdec: usize, ydec: usize): !PlaneU16;
    fn pixelAt(x: usize, y: usize): u16;
    fn setPixel(_: auto, x: usize, y: usize, val: u16);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FrameU8 {
    y_plane: PlaneU8,
    u_plane: PlaneU8?,
    v_plane: PlaneU8?,
    subsampling: ChromaSubsampling,
    fn init(alloc: std.mem.Allocator, width: usize, height: usize, subsampling: ChromaSubsampling): !FrameU8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FrameU16 {
    y_plane: PlaneU16,
    u_plane: PlaneU16?,
    v_plane: PlaneU16?,
    subsampling: ChromaSubsampling,
    fn init(alloc: std.mem.Allocator, width: usize, height: usize, subsampling: ChromaSubsampling): !FrameU16;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn frameU16ToU8(alloc: std.mem.Allocator, src: &FrameU16, bit_depth: usize): !FrameU8;
export fn planeU16ToU8(alloc: std.mem.Allocator, src: &PlaneU16, bit_depth: usize): !PlaneU8;
export enum TransferFunction {
    BT1886,
    SMPTE2084
}

export class NoiseGenArgs {
    iso_setting: u32,
    width: u32,
    height: u32,
    transfer_function: TransferFunction,
    full_range: bool,
    chroma_grain: bool,
    random_seed: u16?,
}

export fn generatePhotonNoiseParams(start_time: u64, end_time: u64, args: NoiseGenArgs): GrainTableSegment;
export fn generateLumaNoisePoints(args: NoiseGenArgs): ScalingPointsY;
export fn formatGrainTable(alloc: std.mem.Allocator, params: &[]GrainTableSegment): ![]u8;
export fn writeGrainTable(alloc: std.mem.Allocator, filename: &[]u8, params: &[]GrainTableSegment): !bool;
export fn formatFilmGrainSegment(alloc: std.mem.Allocator, params: GrainTableSegment, out: &mut std.ArrayList(u8)): !void;
export enum ParseErrorKind {
    None,
    InvalidHeader,
    UnexpectedEof,
    UnexpectedTag,
    InvalidFieldCount,
    InvalidInteger,
    OutOfRange,
    InvalidOrder,
    AllocationFailed
}

export class ParseError {
    kind: ParseErrorKind,
    line_number: usize,
    msg: &[]u8,
    fn ok(): ParseError;
    fn fail(kind: ParseErrorKind, line_no: usize, msg: &[]u8): ParseError;
    fn isOk(): bool;
}

export class ParseGrainTableResult {
    ok: bool,
    segments: std.ArrayList(GrainTableSegment),
    err: ParseError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseGrainTable(alloc: std.mem.Allocator, input: &[]u8): ParseGrainTableResult;
export fn estimatePlaneNoiseU8(plane: &PlaneU8): f64?;
export fn estimatePlaneNoiseU16(plane: &PlaneU16, bit_depth: usize): f64?;
export fn linsolve(n: usize, a: []f64, stride: usize, b: []f64, x: []f64): bool;
export fn multiplyMat(m1: &[]f64, m2: &[]f64, res: []f64, m1_rows: usize, inner_dim: usize, m2_cols: usize);
export fn normalizedCrossCorrelation(a: &[]f64, b: &[]f64, n: usize): f64;
export class ArCoord {
    dx: isize,
    dy: isize,
}

export fn buildArCoords(lag: usize, out: &mut [24]ArCoord): usize;
export fn extractArRow(coords: &[]ArCoord, source: &[]u8, denoised: &[]u8, stride: usize, x: usize, y: usize, buffer: []f64): f64;
export fn getBlockMean(data: &[]u8, stride: usize, x_off: usize, y_off: usize, block_w: usize, block_h: usize): f64;
export fn getNoiseVar(source: &[]u8, denoised: &[]u8, stride: usize, x_off: usize, y_off: usize, block_w: usize, block_h: usize): f64;
export enum NoiseStatus {
    Ok,
    DifferentType,
    Error
}

export class IndexAndScore {
    index: usize,
    score: f64,
}

export class EquationSystem {
    n: usize,
    a: [625]f64,
    b: [25]f64,
    x: [25]f64,
    fn new(n: usize): EquationSystem;
    fn clear(_: auto);
    fn addRow(_: auto, row: &[]f64, rhs: f64);
    fn solve(_: auto): bool;
    fn addFrom(_: auto, other: &EquationSystem);
    fn copyFrom(_: auto, other: &EquationSystem);
}

export class NoiseStrengthLut {
    points: [14][2]f64,
    len: usize,
    fn empty(): NoiseStrengthLut;
    fn push(_: auto, x: f64, y: f64);
    fn eval(x: f64): f64;
}

export class FlatBlockResult {
    flat_blocks: []u8,
    num_flat_blocks: usize,
    num_blocks_w: usize,
    num_blocks_h: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FlatBlockFinder {
    block_size: usize,
    normalization: f64,
    mean_x: f64,
    mean_y: f64,
    var_x: f64,
    var_y: f64,
    fn new(): FlatBlockFinder;
    fn blockScore(plane: &PlaneU8, bx: usize, by: usize): f64;
    fn run(alloc: std.mem.Allocator, plane: &PlaneU8): !FlatBlockResult;
}

export class StrengthSolver {
    num_bins: usize,
    min_intensity: f64,
    max_intensity: f64,
    bin_sum_x: [20]f64,
    bin_sum_y: [20]f64,
    bin_count: [20]usize,
    total_samples: usize,
    fn new(num_bins: usize): StrengthSolver;
    fn clear(_: auto);
    fn addMeasurement(_: auto, intensity: f64, noise_std: f64);
    fn addFrom(_: auto, other: &StrengthSolver);
    fn solve(max_points: usize): NoiseStrengthLut;
}

export class NoiseModelState {
    eqns: EquationSystem,
    ar_gain: f64,
    num_observations: usize,
    strength_solver: StrengthSolver,
    fn new(n_params: usize, num_bins: usize): NoiseModelState;
    fn clear(_: auto);
    fn copyFrom(_: auto, other: &NoiseModelState);
    fn addFrom(_: auto, other: &NoiseModelState);
}

export class NoiseModel {
    lag: usize,
    coords: [24]ArCoord,
    n_coords: usize,
    combined_y: NoiseModelState,
    combined_cb: NoiseModelState,
    combined_cr: NoiseModelState,
    latest_y: NoiseModelState,
    latest_cb: NoiseModelState,
    latest_cr: NoiseModelState,
    has_combined: bool,
    fn new(): NoiseModel;
    fn update(_: auto, source: &FrameU8, denoised: &FrameU8, flat: &FlatBlockResult): NoiseStatus;
    fn saveLatest(_: auto);
    fn getGrainParameters(_: auto, start_time: u64, end_time: u64): GrainTableSegment;
}

export enum DiffErrorKind {
    None,
    LumaDimensionMismatch,
    ChromaDimensionMismatch,
    AllocationFailed
}

export class DiffError {
    kind: DiffErrorKind,
    msg: &[]u8,
    fn ok(): DiffError;
    fn lumaMismatch(): DiffError;
    fn chromaMismatch(): DiffError;
    fn allocFailed(): DiffError;
    fn isOk(): bool;
}

export fn verifyDimensionsMatch(source: &FrameU8, denoised: &FrameU8): DiffError;
export class DiffGenerator {
    alloc: std.mem.Allocator,
    fps: Rational64,
    source_bit_depth: usize,
    denoised_bit_depth: usize,
    frame_count: usize,
    prev_timestamp: u64,
    flat_block_finder: FlatBlockFinder,
    noise_model: NoiseModel,
    grain_table: std.ArrayList(GrainTableSegment),
    fn new(alloc: std.mem.Allocator, fps: Rational64, source_bit_depth: usize, denoised_bit_depth: usize): DiffGenerator;
    fn diffFrame(_: auto, source: &FrameU8, denoised: &FrameU8): DiffError;
    fn diffFrameU16(_: auto, source: &FrameU16, denoised: &FrameU16): DiffError;
    fn finish(_: auto): ![]GrainTableSegment;
    fn deinit(_: auto);
}

