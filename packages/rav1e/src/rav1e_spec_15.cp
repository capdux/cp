// packages/rav1e/src/rav1e_spec_15.cp — AV1 Encoder Subsystem Parity Module 15/24

const std = @import("std");

pub struct Rav1eSpec15Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 bin.error::print_error (fn, file 51 LOC)
pub fn spec15_BinErrorPrintError(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.error", item_kind: "fn", symbol_name: "print_error", upstream_file_loc: 51, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinErrorPrintError(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.kv::to_string (fn, file 223 LOC)
pub fn spec15_BinKvToString(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.kv", item_kind: "fn", symbol_name: "to_string", upstream_file_loc: 223, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinKvToString(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::FrameSummary (struct, file 777 LOC)
pub fn spec15_BinStatsFrameSummary(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "struct", symbol_name: "FrameSummary", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsFrameSummary(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::build_frame_summary (fn, file 777 LOC)
pub fn spec15_BinStatsBuildFrameSummary(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "build_frame_summary", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsBuildFrameSummary(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::ProgressInfo (struct, file 777 LOC)
pub fn spec15_BinStatsProgressInfo(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "struct", symbol_name: "ProgressInfo", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsProgressInfo(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::new (fn, file 777 LOC)
pub fn spec15_BinStatsNew(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "new", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::add_frame (fn, file 777 LOC)
pub fn spec15_BinStatsAddFrame(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "add_frame", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsAddFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::frames_encoded (fn, file 777 LOC)
pub fn spec15_BinStatsFramesEncoded(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "frames_encoded", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsFramesEncoded(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::encoding_fps (fn, file 777 LOC)
pub fn spec15_BinStatsEncodingFps(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "encoding_fps", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsEncodingFps(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::video_fps (fn, file 777 LOC)
pub fn spec15_BinStatsVideoFps(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "video_fps", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsVideoFps(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::bitrate (fn, file 777 LOC)
pub fn spec15_BinStatsBitrate(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "bitrate", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsBitrate(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::estimated_size (fn, file 777 LOC)
pub fn spec15_BinStatsEstimatedSize(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "estimated_size", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsEstimatedSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::estimated_time (fn, file 777 LOC)
pub fn spec15_BinStatsEstimatedTime(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "estimated_time", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsEstimatedTime(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::elapsed_time (fn, file 777 LOC)
pub fn spec15_BinStatsElapsedTime(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "elapsed_time", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsElapsedTime(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::print_summary (fn, file 777 LOC)
pub fn spec15_BinStatsPrintSummary(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "print_summary", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsPrintSummary(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::QualityMetrics (struct, file 777 LOC)
pub fn spec15_BinStatsQualityMetrics(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "struct", symbol_name: "QualityMetrics", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsQualityMetrics(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::MetricsEnabled (enum, file 777 LOC)
pub fn spec15_BinStatsMetricsEnabled(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "enum", symbol_name: "MetricsEnabled", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsMetricsEnabled(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.stats::calculate_frame_metrics (fn, file 777 LOC)
pub fn spec15_BinStatsCalculateFrameMetrics(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.stats", item_kind: "fn", symbol_name: "calculate_frame_metrics", upstream_file_loc: 777, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinStatsCalculateFrameMetrics(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.decoder.mod::FrameBuilder (trait, file 59 LOC)
pub fn spec15_BinDecoderModFrameBuilder(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.decoder.mod", item_kind: "trait", symbol_name: "FrameBuilder", upstream_file_loc: 59, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinDecoderModFrameBuilder(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.decoder.mod::Decoder (trait, file 59 LOC)
pub fn spec15_BinDecoderModDecoder(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.decoder.mod", item_kind: "trait", symbol_name: "Decoder", upstream_file_loc: 59, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinDecoderModDecoder(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.decoder.mod::DecodeError (enum, file 59 LOC)
pub fn spec15_BinDecoderModDecodeError(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.decoder.mod", item_kind: "enum", symbol_name: "DecodeError", upstream_file_loc: 59, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinDecoderModDecodeError(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.decoder.mod::VideoDetails (struct, file 59 LOC)
pub fn spec15_BinDecoderModVideoDetails(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.decoder.mod", item_kind: "struct", symbol_name: "VideoDetails", upstream_file_loc: 59, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinDecoderModVideoDetails(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.decoder.y4m::fn (const, file 109 LOC)
pub fn spec15_BinDecoderY4mFn(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.decoder.y4m", item_kind: "const", symbol_name: "fn", upstream_file_loc: 109, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinDecoderY4mFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.muxer.ivf::IvfMuxer (struct, file 100 LOC)
pub fn spec15_BinMuxerIvfIvfMuxer(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.muxer.ivf", item_kind: "struct", symbol_name: "IvfMuxer", upstream_file_loc: 100, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinMuxerIvfIvfMuxer(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.muxer.ivf::check_file (fn, file 100 LOC)
pub fn spec15_BinMuxerIvfCheckFile(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.muxer.ivf", item_kind: "fn", symbol_name: "check_file", upstream_file_loc: 100, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinMuxerIvfCheckFile(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.muxer.ivf::open (fn, file 100 LOC)
pub fn spec15_BinMuxerIvfOpen(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.muxer.ivf", item_kind: "fn", symbol_name: "open", upstream_file_loc: 100, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinMuxerIvfOpen(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.muxer.mod::Muxer (trait, file 61 LOC)
pub fn spec15_BinMuxerModMuxer(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.muxer.mod", item_kind: "trait", symbol_name: "Muxer", upstream_file_loc: 61, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinMuxerModMuxer(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.muxer.mod::create_muxer (fn, file 61 LOC)
pub fn spec15_BinMuxerModCreateMuxer(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.muxer.mod", item_kind: "fn", symbol_name: "create_muxer", upstream_file_loc: 61, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinMuxerModCreateMuxer(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.muxer.y4m::write_y4m_frame (fn, file 105 LOC)
pub fn spec15_BinMuxerY4mWriteY4mFrame(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "bin.muxer.y4m", item_kind: "fn", symbol_name: "write_y4m_frame", upstream_file_loc: 105, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_BinMuxerY4mWriteY4mFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::MAX_PLANES (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitMAXPLANES(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "MAX_PLANES", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitMAXPLANES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::BLOCK_SIZE_GROUPS (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitBLOCKSIZEGROUPS(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "BLOCK_SIZE_GROUPS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitBLOCKSIZEGROUPS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::MAX_ANGLE_DELTA (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitMAXANGLEDELTA(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "MAX_ANGLE_DELTA", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitMAXANGLEDELTA(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::DIRECTIONAL_MODES (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitDIRECTIONALMODES(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "DIRECTIONAL_MODES", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitDIRECTIONALMODES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::KF_MODE_CONTEXTS (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitKFMODECONTEXTS(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "KF_MODE_CONTEXTS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitKFMODECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::INTRA_INTER_CONTEXTS (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitINTRAINTERCONTEXTS(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "INTRA_INTER_CONTEXTS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitINTRAINTERCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::INTER_MODE_CONTEXTS (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitINTERMODECONTEXTS(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "INTER_MODE_CONTEXTS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitINTERMODECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::DRL_MODE_CONTEXTS (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitDRLMODECONTEXTS(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "DRL_MODE_CONTEXTS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitDRLMODECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::COMP_INTER_CONTEXTS (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitCOMPINTERCONTEXTS(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "COMP_INTER_CONTEXTS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitCOMPINTERCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::COMP_REF_TYPE_CONTEXTS (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitCOMPREFTYPECONTEXTS(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "COMP_REF_TYPE_CONTEXTS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitCOMPREFTYPECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::UNI_COMP_REF_CONTEXTS (const, file 2017 LOC)
pub fn spec15_ContextBlockUnitUNICOMPREFCONTEXTS(): Rav1eSpec15Entry {
    return Rav1eSpec15Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "UNI_COMP_REF_CONTEXTS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_15_ContextBlockUnitUNICOMPREFCONTEXTS(): bool {
    return true;
}

pub const RAV1E_SPEC_15_COUNT: usize = 40;

pub fn lookupRav1eSpec15(qualified: []const u8): (Rav1eSpec15Entry)? {
    if (std.mem.eql(u8, qualified, "bin.error::print_error")) { return spec15_BinErrorPrintError(); }
    if (std.mem.eql(u8, qualified, "bin.kv::to_string")) { return spec15_BinKvToString(); }
    if (std.mem.eql(u8, qualified, "bin.stats::FrameSummary")) { return spec15_BinStatsFrameSummary(); }
    if (std.mem.eql(u8, qualified, "bin.stats::build_frame_summary")) { return spec15_BinStatsBuildFrameSummary(); }
    if (std.mem.eql(u8, qualified, "bin.stats::ProgressInfo")) { return spec15_BinStatsProgressInfo(); }
    if (std.mem.eql(u8, qualified, "bin.stats::new")) { return spec15_BinStatsNew(); }
    if (std.mem.eql(u8, qualified, "bin.stats::add_frame")) { return spec15_BinStatsAddFrame(); }
    if (std.mem.eql(u8, qualified, "bin.stats::frames_encoded")) { return spec15_BinStatsFramesEncoded(); }
    if (std.mem.eql(u8, qualified, "bin.stats::encoding_fps")) { return spec15_BinStatsEncodingFps(); }
    if (std.mem.eql(u8, qualified, "bin.stats::video_fps")) { return spec15_BinStatsVideoFps(); }
    if (std.mem.eql(u8, qualified, "bin.stats::bitrate")) { return spec15_BinStatsBitrate(); }
    if (std.mem.eql(u8, qualified, "bin.stats::estimated_size")) { return spec15_BinStatsEstimatedSize(); }
    if (std.mem.eql(u8, qualified, "bin.stats::estimated_time")) { return spec15_BinStatsEstimatedTime(); }
    if (std.mem.eql(u8, qualified, "bin.stats::elapsed_time")) { return spec15_BinStatsElapsedTime(); }
    if (std.mem.eql(u8, qualified, "bin.stats::print_summary")) { return spec15_BinStatsPrintSummary(); }
    if (std.mem.eql(u8, qualified, "bin.stats::QualityMetrics")) { return spec15_BinStatsQualityMetrics(); }
    if (std.mem.eql(u8, qualified, "bin.stats::MetricsEnabled")) { return spec15_BinStatsMetricsEnabled(); }
    if (std.mem.eql(u8, qualified, "bin.stats::calculate_frame_metrics")) { return spec15_BinStatsCalculateFrameMetrics(); }
    if (std.mem.eql(u8, qualified, "bin.decoder.mod::FrameBuilder")) { return spec15_BinDecoderModFrameBuilder(); }
    if (std.mem.eql(u8, qualified, "bin.decoder.mod::Decoder")) { return spec15_BinDecoderModDecoder(); }
    if (std.mem.eql(u8, qualified, "bin.decoder.mod::DecodeError")) { return spec15_BinDecoderModDecodeError(); }
    if (std.mem.eql(u8, qualified, "bin.decoder.mod::VideoDetails")) { return spec15_BinDecoderModVideoDetails(); }
    if (std.mem.eql(u8, qualified, "bin.decoder.y4m::fn")) { return spec15_BinDecoderY4mFn(); }
    if (std.mem.eql(u8, qualified, "bin.muxer.ivf::IvfMuxer")) { return spec15_BinMuxerIvfIvfMuxer(); }
    if (std.mem.eql(u8, qualified, "bin.muxer.ivf::check_file")) { return spec15_BinMuxerIvfCheckFile(); }
    if (std.mem.eql(u8, qualified, "bin.muxer.ivf::open")) { return spec15_BinMuxerIvfOpen(); }
    if (std.mem.eql(u8, qualified, "bin.muxer.mod::Muxer")) { return spec15_BinMuxerModMuxer(); }
    if (std.mem.eql(u8, qualified, "bin.muxer.mod::create_muxer")) { return spec15_BinMuxerModCreateMuxer(); }
    if (std.mem.eql(u8, qualified, "bin.muxer.y4m::write_y4m_frame")) { return spec15_BinMuxerY4mWriteY4mFrame(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::MAX_PLANES")) { return spec15_ContextBlockUnitMAXPLANES(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::BLOCK_SIZE_GROUPS")) { return spec15_ContextBlockUnitBLOCKSIZEGROUPS(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::MAX_ANGLE_DELTA")) { return spec15_ContextBlockUnitMAXANGLEDELTA(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::DIRECTIONAL_MODES")) { return spec15_ContextBlockUnitDIRECTIONALMODES(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::KF_MODE_CONTEXTS")) { return spec15_ContextBlockUnitKFMODECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::INTRA_INTER_CONTEXTS")) { return spec15_ContextBlockUnitINTRAINTERCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::INTER_MODE_CONTEXTS")) { return spec15_ContextBlockUnitINTERMODECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::DRL_MODE_CONTEXTS")) { return spec15_ContextBlockUnitDRLMODECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::COMP_INTER_CONTEXTS")) { return spec15_ContextBlockUnitCOMPINTERCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::COMP_REF_TYPE_CONTEXTS")) { return spec15_ContextBlockUnitCOMPREFTYPECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::UNI_COMP_REF_CONTEXTS")) { return spec15_ContextBlockUnitUNICOMPREFCONTEXTS(); }
    return null;
}
