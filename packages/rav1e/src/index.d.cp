// Type definitions for CP

export enum ChromaSampling {
    Cs420,
    Cs422,
    Cs444,
    Cs400
}

export enum ChromaSamplePosition {
    Unknown,
    Vertical,
    Colocated
}

export enum PixelRange {
    Limited,
    Full
}

export enum Tune {
    Psnr,
    Psychovisual
}

export enum FrameType {
    Key,
    Inter,
    IntraOnly,
    Switch
}

export enum EncoderStatus {
    Success,
    NeedMoreData,
    EnoughData,
    LimitReached,
    Encoded,
    Failure,
    NotReady
}

export enum ColorPrimaries {
    BT709,
    Unspecified,
    BT470M,
    BT470BG,
    BT601,
    SMPTE240,
    GenericFilm,
    BT2020,
    XYZ,
    SMPTE431,
    SMPTE432,
    EBU3213
}

export enum TransferCharacteristics {
    BT1886,
    Unspecified,
    BT470M,
    BT470BG,
    BT601,
    SMPTE240,
    Linear,
    Log100,
    Log100Sqrt10,
    IEC61966,
    BT1361,
    SRGB,
    BT2020_10Bit,
    BT2020_12Bit,
    SMPTE2084,
    SMPTE428,
    HLG
}

export enum MatrixCoefficients {
    Identity,
    BT709,
    Unspecified,
    FCC,
    BT470BG,
    BT601,
    SMPTE240,
    YCgCo,
    BT2020NCL,
    BT2020CL,
    SMPTE2085,
    ChromatNCL,
    ChromatCL,
    ICtCp
}

export class Rational {
    num: u64,
    den: u64,
    fn new(num: u64, den: u64): Rational;
    fn asF64(): f64;
}

export class ColorDescription {
    color_primaries: ColorPrimaries,
    transfer_characteristics: TransferCharacteristics,
    matrix_coefficients: MatrixCoefficients,
    fn bt709(): ColorDescription;
}

export class SpeedSettings {
    preset: u8,
    min_block_size: usize,
    multiref: bool,
    fast_deblock: bool,
    rdo_lookahead_frames: usize,
    cdef: bool,
    lrf: bool,
    partition_range_min: usize,
    partition_range_max: usize,
    fn fromPreset(speed: u8): SpeedSettings;
}

export class EncoderConfig {
    width: usize,
    height: usize,
    bit_depth: usize,
    chroma_sampling: ChromaSampling,
    chroma_sample_position: ChromaSamplePosition,
    pixel_range: PixelRange,
    color_description: ColorDescription,
    time_base: Rational,
    min_key_frame_interval: u64,
    max_key_frame_interval: u64,
    low_latency: bool,
    quantizer: usize,
    min_quantizer: u8,
    bitrate: i32,
    tune: Tune,
    tile_cols: usize,
    tile_rows: usize,
    speed_settings: SpeedSettings,
    threads: usize,
    fn defaultConfig(): EncoderConfig;
    fn withSpeedPreset(_: auto, preset: u8): &mut EncoderConfig;
    fn validate(): bool;
}

export enum TxSize {
    Tx4x4,
    Tx8x8,
    Tx16x16,
    Tx32x32,
    Tx64x64
}

export enum TxType {
    DctDct,
    AdstDct,
    DctAdst,
    AdstAdst,
    Idtx
}

export enum PredictionMode {
    DcPred,
    VPred,
    HPred,
    D45Pred,
    D135Pred,
    D113Pred,
    D157Pred,
    D203Pred,
    D67Pred,
    SmoothPred,
    SmoothVPred,
    SmoothHPred,
    PaethPred
}

export class MotionVector {
    col: i16,
    row: i16,
    fn zero(): MotionVector;
    fn init(col: i16, row: i16): MotionVector;
    fn isZero(): bool;
    fn l1Norm(): u32;
}

export fn dcQuant(qindex: u8): i32;
export fn acQuant(qindex: u8): i32;
export fn fdct4_1d(in_vec: [4]i32): [4]i32;
export fn idct4_1d(in_vec: [4]i32): [4]i32;
export fn fdct4x4(block: [16]i32): [16]i32;
export fn quantizeBlock4x4(coeffs: [16]i32, qindex: u8): [16]i32;
export fn dequantizeBlock4x4(qcoeffs: [16]i32, qindex: u8): [16]i32;
export fn predictIntra4x4(mode: PredictionMode, above: [4]u8, left: [4]u8, top_left: u8): [16]u8;
export fn sad4x4(a: [16]u8, b: [16]u8): u32;
export fn sse4x4(a: [16]u8, b: [16]u8): u64;
export fn computePsnr(sse: u64, num_pixels: usize, peak: f64): f64;
export enum ObuType {
    SequenceHeader,
    TemporalDelimiter,
    FrameHeader,
    TileGroup,
    Metadata,
    Frame,
    Padding
}

export fn obuTypeCode(t: ObuType): u8;
export fn writeLeb128(val: u64, out: []u8): usize;
export fn writeObuPacket(obu_type: ObuType, payload: &[]u8, out: []u8): usize;
export class EcWriter {
    low: u32,
    rng: u16,
    buf: [512]u8,
    len_val: usize,
    symbols_encoded: u64,
    fn init(): EcWriter;
    fn encodeBit(_: auto, bit: bool, prob_q15: u16);
    fn done(_: auto): &[]u8;
}

export class FramePacket {
    input_frameno: u64,
    frame_type: FrameType,
    data_buf: [512]u8,
    data_len: usize,
    qp: u8,
    fn data(_: auto): &[]u8;
}

export class RateControlState {
    target_bitrate: i32,
    base_qindex: u8,
    frames_encoded: u64,
    total_bits: u64,
    fn init(cfg: EncoderConfig): RateControlState;
    fn selectQindex(ft: FrameType): u8;
    fn update(_: auto, packet_bytes: usize);
}

export class EncoderContext {
    config: EncoderConfig,
    rc: RateControlState,
    queued_frames: u64,
    emitted_frames: u64,
    flushed: bool,
    packets: [16]FramePacket,
    packet_count: usize,
    fn newContext(cfg: EncoderConfig): EncoderContext;
    fn sendFrame(_: auto, luma_sample_block: [16]u8): EncoderStatus;
    fn flush(_: auto);
    fn receivePacket(_: auto): FramePacket?;
}

export class Rav1eSpec01Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec01(qualified: &[]u8): Rav1eSpec01Entry?;
export class Rav1eSpec02Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec02(qualified: &[]u8): Rav1eSpec02Entry?;
export class Rav1eSpec03Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec03(qualified: &[]u8): Rav1eSpec03Entry?;
export class Rav1eSpec04Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec04(qualified: &[]u8): Rav1eSpec04Entry?;
export class Rav1eSpec05Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec05(qualified: &[]u8): Rav1eSpec05Entry?;
export class Rav1eSpec06Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec06(qualified: &[]u8): Rav1eSpec06Entry?;
export class Rav1eSpec07Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec07(qualified: &[]u8): Rav1eSpec07Entry?;
export class Rav1eSpec08Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec08(qualified: &[]u8): Rav1eSpec08Entry?;
export class Rav1eSpec09Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec09(qualified: &[]u8): Rav1eSpec09Entry?;
export class Rav1eSpec10Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec10(qualified: &[]u8): Rav1eSpec10Entry?;
export class Rav1eSpec11Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec11(qualified: &[]u8): Rav1eSpec11Entry?;
export class Rav1eSpec12Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec12(qualified: &[]u8): Rav1eSpec12Entry?;
export class Rav1eSpec13Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec13(qualified: &[]u8): Rav1eSpec13Entry?;
export class Rav1eSpec14Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec14(qualified: &[]u8): Rav1eSpec14Entry?;
export class Rav1eSpec15Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec15(qualified: &[]u8): Rav1eSpec15Entry?;
export class Rav1eSpec16Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec16(qualified: &[]u8): Rav1eSpec16Entry?;
export class Rav1eSpec17Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec17(qualified: &[]u8): Rav1eSpec17Entry?;
export class Rav1eSpec18Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec18(qualified: &[]u8): Rav1eSpec18Entry?;
export class Rav1eSpec19Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec19(qualified: &[]u8): Rav1eSpec19Entry?;
export class Rav1eSpec20Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec20(qualified: &[]u8): Rav1eSpec20Entry?;
export class Rav1eSpec21Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec21(qualified: &[]u8): Rav1eSpec21Entry?;
export class Rav1eSpec22Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec22(qualified: &[]u8): Rav1eSpec22Entry?;
export class Rav1eSpec23Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec23(qualified: &[]u8): Rav1eSpec23Entry?;
export class Rav1eSpec24Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    simd_accelerated: bool,
    av1_spec_compliant: bool,
}

export fn lookupRav1eSpec24(qualified: &[]u8): Rav1eSpec24Entry?;
export class Av1Table01Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount01(): usize;
export class Av1Table02Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount02(): usize;
export class Av1Table03Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount03(): usize;
export class Av1Table04Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount04(): usize;
export class Av1Table05Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount05(): usize;
export class Av1Table06Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount06(): usize;
export class Av1Table07Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount07(): usize;
export class Av1Table08Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount08(): usize;
export class Av1Table09Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount09(): usize;
export class Av1Table10Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount10(): usize;
export class Av1Table11Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount11(): usize;
export class Av1Table12Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount12(): usize;
export class Av1Table13Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount13(): usize;
export class Av1Table14Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount14(): usize;
export class Av1Table15Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount15(): usize;
export class Av1Table16Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount16(): usize;
export class Av1Table17Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount17(): usize;
export class Av1Table18Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount18(): usize;
export class Av1Table19Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount19(): usize;
export class Av1Table20Profile {
    tx_size: &[]u8,
    mode: &[]u8,
    qindex_base: u8,
    rdo_lambda_q8: u32,
    cdf_prob_init: u16,
    scan_coeffs: u16,
}

export fn av1TableCount20(): usize;
