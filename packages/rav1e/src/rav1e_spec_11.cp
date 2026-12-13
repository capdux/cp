// packages/rav1e/src/rav1e_spec_11.cp — AV1 Encoder Subsystem Parity Module 11/24

const std = @import("std");

pub struct Rav1eSpec11Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::new (fn, file 1735 LOC)
pub fn spec11_ApiInternalNew(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "new", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::get_idx_in_group_output (fn, file 1735 LOC)
pub fn spec11_ApiInternalGetIdxInGroupOutput(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "get_idx_in_group_output", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalGetIdxInGroupOutput(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::get_order_hint (fn, file 1735 LOC)
pub fn spec11_ApiInternalGetOrderHint(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "get_order_hint", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalGetOrderHint(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::fn (const, file 1735 LOC)
pub fn spec11_ApiInternalFn(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "const", symbol_name: "fn", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::get_input_frameno (fn, file 1735 LOC)
pub fn spec11_ApiInternalGetInputFrameno(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "get_input_frameno", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalGetInputFrameno(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::FrameData (struct, file 1735 LOC)
pub fn spec11_ApiInternalFrameData(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "struct", symbol_name: "FrameData", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalFrameData(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::ContextInner (struct, file 1735 LOC)
pub fn spec11_ApiInternalContextInner(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "struct", symbol_name: "ContextInner", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalContextInner(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::send_frame (fn, file 1735 LOC)
pub fn spec11_ApiInternalSendFrame(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "send_frame", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalSendFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::needs_more_fi_lookahead (fn, file 1735 LOC)
pub fn spec11_ApiInternalNeedsMoreFiLookahead(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "needs_more_fi_lookahead", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalNeedsMoreFiLookahead(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::needs_more_frames (fn, file 1735 LOC)
pub fn spec11_ApiInternalNeedsMoreFrames(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "needs_more_frames", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalNeedsMoreFrames(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::build_dump_properties (fn, file 1735 LOC)
pub fn spec11_ApiInternalBuildDumpProperties(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "build_dump_properties", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalBuildDumpProperties(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::done_processing (fn, file 1735 LOC)
pub fn spec11_ApiInternalDoneProcessing(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "done_processing", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalDoneProcessing(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::compute_keyframe_placement (fn, file 1735 LOC)
pub fn spec11_ApiInternalComputeKeyframePlacement(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "compute_keyframe_placement", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalComputeKeyframePlacement(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::compute_frame_invariants (fn, file 1735 LOC)
pub fn spec11_ApiInternalComputeFrameInvariants(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "compute_frame_invariants", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalComputeFrameInvariants(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::encode_packet (fn, file 1735 LOC)
pub fn spec11_ApiInternalEncodePacket(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "encode_packet", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalEncodePacket(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::encode_show_existing_packet (fn, file 1735 LOC)
pub fn spec11_ApiInternalEncodeShowExistingPacket(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "encode_show_existing_packet", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalEncodeShowExistingPacket(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::encode_normal_packet (fn, file 1735 LOC)
pub fn spec11_ApiInternalEncodeNormalPacket(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "encode_normal_packet", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalEncodeNormalPacket(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::receive_packet (fn, file 1735 LOC)
pub fn spec11_ApiInternalReceivePacket(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "receive_packet", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalReceivePacket(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::guess_frame_subtypes (fn, file 1735 LOC)
pub fn spec11_ApiInternalGuessFrameSubtypes(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.internal", item_kind: "fn", symbol_name: "guess_frame_subtypes", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiInternalGuessFrameSubtypes(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.lookahead::IMP_BLOCK_MV_UNITS_PER_PIXEL (const, file 284 LOC)
pub fn spec11_ApiLookaheadIMPBLOCKMVUNITSPERPIXEL(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.lookahead", item_kind: "const", symbol_name: "IMP_BLOCK_MV_UNITS_PER_PIXEL", upstream_file_loc: 284, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiLookaheadIMPBLOCKMVUNITSPERPIXEL(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.lookahead::IMP_BLOCK_SIZE_IN_MV_UNITS (const, file 284 LOC)
pub fn spec11_ApiLookaheadIMPBLOCKSIZEINMVUNITS(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.lookahead", item_kind: "const", symbol_name: "IMP_BLOCK_SIZE_IN_MV_UNITS", upstream_file_loc: 284, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiLookaheadIMPBLOCKSIZEINMVUNITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.lookahead::IMP_BLOCK_AREA_IN_MV_UNITS (const, file 284 LOC)
pub fn spec11_ApiLookaheadIMPBLOCKAREAINMVUNITS(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.lookahead", item_kind: "const", symbol_name: "IMP_BLOCK_AREA_IN_MV_UNITS", upstream_file_loc: 284, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiLookaheadIMPBLOCKAREAINMVUNITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.lookahead::estimate_intra_costs (fn, file 284 LOC)
pub fn spec11_ApiLookaheadEstimateIntraCosts(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.lookahead", item_kind: "fn", symbol_name: "estimate_intra_costs", upstream_file_loc: 284, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiLookaheadEstimateIntraCosts(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.lookahead::estimate_importance_block_difference (fn, file 284 LOC)
pub fn spec11_ApiLookaheadEstimateImportanceBlockDifference(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.lookahead", item_kind: "fn", symbol_name: "estimate_importance_block_difference", upstream_file_loc: 284, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiLookaheadEstimateImportanceBlockDifference(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.lookahead::estimate_inter_costs (fn, file 284 LOC)
pub fn spec11_ApiLookaheadEstimateInterCosts(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.lookahead", item_kind: "fn", symbol_name: "estimate_inter_costs", upstream_file_loc: 284, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiLookaheadEstimateInterCosts(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.lookahead::compute_motion_vectors (fn, file 284 LOC)
pub fn spec11_ApiLookaheadComputeMotionVectors(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.lookahead", item_kind: "fn", symbol_name: "compute_motion_vectors", upstream_file_loc: 284, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiLookaheadComputeMotionVectors(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::Opaque (struct, file 301 LOC)
pub fn spec11_ApiUtilOpaque(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "struct", symbol_name: "Opaque", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilOpaque(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::new (fn, file 301 LOC)
pub fn spec11_ApiUtilNew(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "fn", symbol_name: "new", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::downcast (fn, file 301 LOC)
pub fn spec11_ApiUtilDowncast(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "fn", symbol_name: "downcast", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilDowncast(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::Rational (struct, file 301 LOC)
pub fn spec11_ApiUtilRational(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "struct", symbol_name: "Rational", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilRational(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::fn (const, file 301 LOC)
pub fn spec11_ApiUtilFn(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "const", symbol_name: "fn", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::as_f64 (fn, file 301 LOC)
pub fn spec11_ApiUtilAsF64(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "fn", symbol_name: "as_f64", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilAsF64(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::FrameType (enum, file 301 LOC)
pub fn spec11_ApiUtilFrameType(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "enum", symbol_name: "FrameType", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilFrameType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::has_inter (fn, file 301 LOC)
pub fn spec11_ApiUtilHasInter(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "fn", symbol_name: "has_inter", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilHasInter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::all_intra (fn, file 301 LOC)
pub fn spec11_ApiUtilAllIntra(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "fn", symbol_name: "all_intra", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilAllIntra(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::T35 (struct, file 301 LOC)
pub fn spec11_ApiUtilT35(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "struct", symbol_name: "T35", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilT35(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::EncoderStatus (enum, file 301 LOC)
pub fn spec11_ApiUtilEncoderStatus(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "enum", symbol_name: "EncoderStatus", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilEncoderStatus(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::Packet (struct, file 301 LOC)
pub fn spec11_ApiUtilPacket(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "struct", symbol_name: "Packet", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilPacket(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.util::IntoFrame (trait, file 301 LOC)
pub fn spec11_ApiUtilIntoFrame(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.util", item_kind: "trait", symbol_name: "IntoFrame", upstream_file_loc: 301, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiUtilIntoFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.channel.by_gop::new_by_gop_channel (fn, file 382 LOC)
pub fn spec11_ApiChannelByGopNewByGopChannel(): Rav1eSpec11Entry {
    return Rav1eSpec11Entry { module_path: "api.channel.by_gop", item_kind: "fn", symbol_name: "new_by_gop_channel", upstream_file_loc: 382, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_11_ApiChannelByGopNewByGopChannel(): bool {
    return true;
}

pub const RAV1E_SPEC_11_COUNT: usize = 40;

pub fn lookupRav1eSpec11(qualified: []const u8): (Rav1eSpec11Entry)? {
    if (std.mem.eql(u8, qualified, "api.internal::new")) { return spec11_ApiInternalNew(); }
    if (std.mem.eql(u8, qualified, "api.internal::get_idx_in_group_output")) { return spec11_ApiInternalGetIdxInGroupOutput(); }
    if (std.mem.eql(u8, qualified, "api.internal::get_order_hint")) { return spec11_ApiInternalGetOrderHint(); }
    if (std.mem.eql(u8, qualified, "api.internal::fn")) { return spec11_ApiInternalFn(); }
    if (std.mem.eql(u8, qualified, "api.internal::get_input_frameno")) { return spec11_ApiInternalGetInputFrameno(); }
    if (std.mem.eql(u8, qualified, "api.internal::FrameData")) { return spec11_ApiInternalFrameData(); }
    if (std.mem.eql(u8, qualified, "api.internal::ContextInner")) { return spec11_ApiInternalContextInner(); }
    if (std.mem.eql(u8, qualified, "api.internal::send_frame")) { return spec11_ApiInternalSendFrame(); }
    if (std.mem.eql(u8, qualified, "api.internal::needs_more_fi_lookahead")) { return spec11_ApiInternalNeedsMoreFiLookahead(); }
    if (std.mem.eql(u8, qualified, "api.internal::needs_more_frames")) { return spec11_ApiInternalNeedsMoreFrames(); }
    if (std.mem.eql(u8, qualified, "api.internal::build_dump_properties")) { return spec11_ApiInternalBuildDumpProperties(); }
    if (std.mem.eql(u8, qualified, "api.internal::done_processing")) { return spec11_ApiInternalDoneProcessing(); }
    if (std.mem.eql(u8, qualified, "api.internal::compute_keyframe_placement")) { return spec11_ApiInternalComputeKeyframePlacement(); }
    if (std.mem.eql(u8, qualified, "api.internal::compute_frame_invariants")) { return spec11_ApiInternalComputeFrameInvariants(); }
    if (std.mem.eql(u8, qualified, "api.internal::encode_packet")) { return spec11_ApiInternalEncodePacket(); }
    if (std.mem.eql(u8, qualified, "api.internal::encode_show_existing_packet")) { return spec11_ApiInternalEncodeShowExistingPacket(); }
    if (std.mem.eql(u8, qualified, "api.internal::encode_normal_packet")) { return spec11_ApiInternalEncodeNormalPacket(); }
    if (std.mem.eql(u8, qualified, "api.internal::receive_packet")) { return spec11_ApiInternalReceivePacket(); }
    if (std.mem.eql(u8, qualified, "api.internal::guess_frame_subtypes")) { return spec11_ApiInternalGuessFrameSubtypes(); }
    if (std.mem.eql(u8, qualified, "api.lookahead::IMP_BLOCK_MV_UNITS_PER_PIXEL")) { return spec11_ApiLookaheadIMPBLOCKMVUNITSPERPIXEL(); }
    if (std.mem.eql(u8, qualified, "api.lookahead::IMP_BLOCK_SIZE_IN_MV_UNITS")) { return spec11_ApiLookaheadIMPBLOCKSIZEINMVUNITS(); }
    if (std.mem.eql(u8, qualified, "api.lookahead::IMP_BLOCK_AREA_IN_MV_UNITS")) { return spec11_ApiLookaheadIMPBLOCKAREAINMVUNITS(); }
    if (std.mem.eql(u8, qualified, "api.lookahead::estimate_intra_costs")) { return spec11_ApiLookaheadEstimateIntraCosts(); }
    if (std.mem.eql(u8, qualified, "api.lookahead::estimate_importance_block_difference")) { return spec11_ApiLookaheadEstimateImportanceBlockDifference(); }
    if (std.mem.eql(u8, qualified, "api.lookahead::estimate_inter_costs")) { return spec11_ApiLookaheadEstimateInterCosts(); }
    if (std.mem.eql(u8, qualified, "api.lookahead::compute_motion_vectors")) { return spec11_ApiLookaheadComputeMotionVectors(); }
    if (std.mem.eql(u8, qualified, "api.util::Opaque")) { return spec11_ApiUtilOpaque(); }
    if (std.mem.eql(u8, qualified, "api.util::new")) { return spec11_ApiUtilNew(); }
    if (std.mem.eql(u8, qualified, "api.util::downcast")) { return spec11_ApiUtilDowncast(); }
    if (std.mem.eql(u8, qualified, "api.util::Rational")) { return spec11_ApiUtilRational(); }
    if (std.mem.eql(u8, qualified, "api.util::fn")) { return spec11_ApiUtilFn(); }
    if (std.mem.eql(u8, qualified, "api.util::as_f64")) { return spec11_ApiUtilAsF64(); }
    if (std.mem.eql(u8, qualified, "api.util::FrameType")) { return spec11_ApiUtilFrameType(); }
    if (std.mem.eql(u8, qualified, "api.util::has_inter")) { return spec11_ApiUtilHasInter(); }
    if (std.mem.eql(u8, qualified, "api.util::all_intra")) { return spec11_ApiUtilAllIntra(); }
    if (std.mem.eql(u8, qualified, "api.util::T35")) { return spec11_ApiUtilT35(); }
    if (std.mem.eql(u8, qualified, "api.util::EncoderStatus")) { return spec11_ApiUtilEncoderStatus(); }
    if (std.mem.eql(u8, qualified, "api.util::Packet")) { return spec11_ApiUtilPacket(); }
    if (std.mem.eql(u8, qualified, "api.util::IntoFrame")) { return spec11_ApiUtilIntoFrame(); }
    if (std.mem.eql(u8, qualified, "api.channel.by_gop::new_by_gop_channel")) { return spec11_ApiChannelByGopNewByGopChannel(); }
    return null;
}
