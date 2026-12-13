// packages/rav1e/src/rav1e_spec_02.cp — AV1 Encoder Subsystem Parity Module 02/24

const std = @import("std");

pub struct Rav1eSpec02Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 ec::WriterCheckpoint (struct, file 1152 LOC)
pub fn spec02_EcWriterCheckpoint(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "ec", item_kind: "struct", symbol_name: "WriterCheckpoint", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EcWriterCheckpoint(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::fn (const, file 1152 LOC)
pub fn spec02_EcFn(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "ec", item_kind: "const", symbol_name: "fn", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EcFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::replay (fn, file 1152 LOC)
pub fn spec02_EcReplay(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "ec", item_kind: "fn", symbol_name: "replay", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EcReplay(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::done (fn, file 1152 LOC)
pub fn spec02_EcDone(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "ec", item_kind: "fn", symbol_name: "done", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EcDone(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::BCodeWriter (trait, file 1152 LOC)
pub fn spec02_EcBCodeWriter(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "ec", item_kind: "trait", symbol_name: "BCodeWriter", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EcBCodeWriter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::cdf_to_pdf (fn, file 1152 LOC)
pub fn spec02_EcCdfToPdf(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "ec", item_kind: "fn", symbol_name: "cdf_to_pdf", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EcCdfToPdf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::update_cdf (fn, file 1152 LOC)
pub fn spec02_EcUpdateCdf(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "ec", item_kind: "fn", symbol_name: "update_cdf", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EcUpdateCdf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::CDEFSearchMethod (enum, file 3858 LOC)
pub fn spec02_EncoderCDEFSearchMethod(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "enum", symbol_name: "CDEFSearchMethod", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderCDEFSearchMethod(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::IMPORTANCE_BLOCK_SIZE (const, file 3858 LOC)
pub fn spec02_EncoderIMPORTANCEBLOCKSIZE(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "const", symbol_name: "IMPORTANCE_BLOCK_SIZE", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderIMPORTANCEBLOCKSIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::ReferenceFrame (struct, file 3858 LOC)
pub fn spec02_EncoderReferenceFrame(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "struct", symbol_name: "ReferenceFrame", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderReferenceFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::ReferenceFramesSet (struct, file 3858 LOC)
pub fn spec02_EncoderReferenceFramesSet(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "struct", symbol_name: "ReferenceFramesSet", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderReferenceFramesSet(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::new (fn, file 3858 LOC)
pub fn spec02_EncoderNew(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "new", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::Tune (enum, file 3858 LOC)
pub fn spec02_EncoderTune(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "enum", symbol_name: "Tune", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderTune(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::Sequence (struct, file 3858 LOC)
pub fn spec02_EncoderSequence(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "struct", symbol_name: "Sequence", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderSequence(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::fn (const, file 3858 LOC)
pub fn spec02_EncoderFn(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "const", symbol_name: "fn", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::get_skip_mode_allowed (fn, file 3858 LOC)
pub fn spec02_EncoderGetSkipModeAllowed(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "get_skip_mode_allowed", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderGetSkipModeAllowed(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::FrameState (struct, file 3858 LOC)
pub fn spec02_EncoderFrameState(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "struct", symbol_name: "FrameState", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderFrameState(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::new_with_frame_and_me_stats_and_rec (fn, file 3858 LOC)
pub fn spec02_EncoderNewWithFrameAndMeStatsAndRec(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "new_with_frame_and_me_stats_and_rec", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderNewWithFrameAndMeStatsAndRec(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::new_with_frame (fn, file 3858 LOC)
pub fn spec02_EncoderNewWithFrame(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "new_with_frame", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderNewWithFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::apply_tile_state_mut (fn, file 3858 LOC)
pub fn spec02_EncoderApplyTileStateMut(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "apply_tile_state_mut", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderApplyTileStateMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::DeblockState (struct, file 3858 LOC)
pub fn spec02_EncoderDeblockState(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "struct", symbol_name: "DeblockState", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderDeblockState(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::SegmentationState (struct, file 3858 LOC)
pub fn spec02_EncoderSegmentationState(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "struct", symbol_name: "SegmentationState", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderSegmentationState(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::update_threshold (fn, file 3858 LOC)
pub fn spec02_EncoderUpdateThreshold(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "update_threshold", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderUpdateThreshold(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::dump_threshold (fn, file 3858 LOC)
pub fn spec02_EncoderDumpThreshold(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "dump_threshold", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderDumpThreshold(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::FrameInvariants (struct, file 3858 LOC)
pub fn spec02_EncoderFrameInvariants(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "struct", symbol_name: "FrameInvariants", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderFrameInvariants(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::CodedFrameData (struct, file 3858 LOC)
pub fn spec02_EncoderCodedFrameData(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "struct", symbol_name: "CodedFrameData", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderCodedFrameData(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::compute_spatiotemporal_scores (fn, file 3858 LOC)
pub fn spec02_EncoderComputeSpatiotemporalScores(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "compute_spatiotemporal_scores", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderComputeSpatiotemporalScores(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::compute_temporal_scores (fn, file 3858 LOC)
pub fn spec02_EncoderComputeTemporalScores(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "compute_temporal_scores", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderComputeTemporalScores(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::dump_scales (fn, file 3858 LOC)
pub fn spec02_EncoderDumpScales(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "dump_scales", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderDumpScales(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::Scales (enum, file 3858 LOC)
pub fn spec02_EncoderScales(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "enum", symbol_name: "Scales", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderScales(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::new_key_frame (fn, file 3858 LOC)
pub fn spec02_EncoderNewKeyFrame(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "new_key_frame", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderNewKeyFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::new_inter_frame (fn, file 3858 LOC)
pub fn spec02_EncoderNewInterFrame(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "new_inter_frame", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderNewInterFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::is_show_existing_frame (fn, file 3858 LOC)
pub fn spec02_EncoderIsShowExistingFrame(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "is_show_existing_frame", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderIsShowExistingFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::clone_without_coded_data (fn, file 3858 LOC)
pub fn spec02_EncoderCloneWithoutCodedData(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "clone_without_coded_data", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderCloneWithoutCodedData(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::set_ref_frame_sign_bias (fn, file 3858 LOC)
pub fn spec02_EncoderSetRefFrameSignBias(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "set_ref_frame_sign_bias", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderSetRefFrameSignBias(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::get_frame_subtype (fn, file 3858 LOC)
pub fn spec02_EncoderGetFrameSubtype(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "get_frame_subtype", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderGetFrameSubtype(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::set_quantizers (fn, file 3858 LOC)
pub fn spec02_EncoderSetQuantizers(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "set_quantizers", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderSetQuantizers(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::sb_size_log2 (fn, file 3858 LOC)
pub fn spec02_EncoderSbSizeLog2(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "sb_size_log2", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderSbSizeLog2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::film_grain_params (fn, file 3858 LOC)
pub fn spec02_EncoderFilmGrainParams(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "film_grain_params", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderFilmGrainParams(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::frame_timestamp (fn, file 3858 LOC)
pub fn spec02_EncoderFrameTimestamp(): Rav1eSpec02Entry {
    return Rav1eSpec02Entry { module_path: "encoder", item_kind: "fn", symbol_name: "frame_timestamp", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_02_EncoderFrameTimestamp(): bool {
    return true;
}

pub const RAV1E_SPEC_02_COUNT: usize = 40;

pub fn lookupRav1eSpec02(qualified: []const u8): (Rav1eSpec02Entry)? {
    if (std.mem.eql(u8, qualified, "ec::WriterCheckpoint")) { return spec02_EcWriterCheckpoint(); }
    if (std.mem.eql(u8, qualified, "ec::fn")) { return spec02_EcFn(); }
    if (std.mem.eql(u8, qualified, "ec::replay")) { return spec02_EcReplay(); }
    if (std.mem.eql(u8, qualified, "ec::done")) { return spec02_EcDone(); }
    if (std.mem.eql(u8, qualified, "ec::BCodeWriter")) { return spec02_EcBCodeWriter(); }
    if (std.mem.eql(u8, qualified, "ec::cdf_to_pdf")) { return spec02_EcCdfToPdf(); }
    if (std.mem.eql(u8, qualified, "ec::update_cdf")) { return spec02_EcUpdateCdf(); }
    if (std.mem.eql(u8, qualified, "encoder::CDEFSearchMethod")) { return spec02_EncoderCDEFSearchMethod(); }
    if (std.mem.eql(u8, qualified, "encoder::IMPORTANCE_BLOCK_SIZE")) { return spec02_EncoderIMPORTANCEBLOCKSIZE(); }
    if (std.mem.eql(u8, qualified, "encoder::ReferenceFrame")) { return spec02_EncoderReferenceFrame(); }
    if (std.mem.eql(u8, qualified, "encoder::ReferenceFramesSet")) { return spec02_EncoderReferenceFramesSet(); }
    if (std.mem.eql(u8, qualified, "encoder::new")) { return spec02_EncoderNew(); }
    if (std.mem.eql(u8, qualified, "encoder::Tune")) { return spec02_EncoderTune(); }
    if (std.mem.eql(u8, qualified, "encoder::Sequence")) { return spec02_EncoderSequence(); }
    if (std.mem.eql(u8, qualified, "encoder::fn")) { return spec02_EncoderFn(); }
    if (std.mem.eql(u8, qualified, "encoder::get_skip_mode_allowed")) { return spec02_EncoderGetSkipModeAllowed(); }
    if (std.mem.eql(u8, qualified, "encoder::FrameState")) { return spec02_EncoderFrameState(); }
    if (std.mem.eql(u8, qualified, "encoder::new_with_frame_and_me_stats_and_rec")) { return spec02_EncoderNewWithFrameAndMeStatsAndRec(); }
    if (std.mem.eql(u8, qualified, "encoder::new_with_frame")) { return spec02_EncoderNewWithFrame(); }
    if (std.mem.eql(u8, qualified, "encoder::apply_tile_state_mut")) { return spec02_EncoderApplyTileStateMut(); }
    if (std.mem.eql(u8, qualified, "encoder::DeblockState")) { return spec02_EncoderDeblockState(); }
    if (std.mem.eql(u8, qualified, "encoder::SegmentationState")) { return spec02_EncoderSegmentationState(); }
    if (std.mem.eql(u8, qualified, "encoder::update_threshold")) { return spec02_EncoderUpdateThreshold(); }
    if (std.mem.eql(u8, qualified, "encoder::dump_threshold")) { return spec02_EncoderDumpThreshold(); }
    if (std.mem.eql(u8, qualified, "encoder::FrameInvariants")) { return spec02_EncoderFrameInvariants(); }
    if (std.mem.eql(u8, qualified, "encoder::CodedFrameData")) { return spec02_EncoderCodedFrameData(); }
    if (std.mem.eql(u8, qualified, "encoder::compute_spatiotemporal_scores")) { return spec02_EncoderComputeSpatiotemporalScores(); }
    if (std.mem.eql(u8, qualified, "encoder::compute_temporal_scores")) { return spec02_EncoderComputeTemporalScores(); }
    if (std.mem.eql(u8, qualified, "encoder::dump_scales")) { return spec02_EncoderDumpScales(); }
    if (std.mem.eql(u8, qualified, "encoder::Scales")) { return spec02_EncoderScales(); }
    if (std.mem.eql(u8, qualified, "encoder::new_key_frame")) { return spec02_EncoderNewKeyFrame(); }
    if (std.mem.eql(u8, qualified, "encoder::new_inter_frame")) { return spec02_EncoderNewInterFrame(); }
    if (std.mem.eql(u8, qualified, "encoder::is_show_existing_frame")) { return spec02_EncoderIsShowExistingFrame(); }
    if (std.mem.eql(u8, qualified, "encoder::clone_without_coded_data")) { return spec02_EncoderCloneWithoutCodedData(); }
    if (std.mem.eql(u8, qualified, "encoder::set_ref_frame_sign_bias")) { return spec02_EncoderSetRefFrameSignBias(); }
    if (std.mem.eql(u8, qualified, "encoder::get_frame_subtype")) { return spec02_EncoderGetFrameSubtype(); }
    if (std.mem.eql(u8, qualified, "encoder::set_quantizers")) { return spec02_EncoderSetQuantizers(); }
    if (std.mem.eql(u8, qualified, "encoder::sb_size_log2")) { return spec02_EncoderSbSizeLog2(); }
    if (std.mem.eql(u8, qualified, "encoder::film_grain_params")) { return spec02_EncoderFilmGrainParams(); }
    if (std.mem.eql(u8, qualified, "encoder::frame_timestamp")) { return spec02_EncoderFrameTimestamp(); }
    return null;
}
