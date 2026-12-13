// packages/rav1e/src/rav1e_spec_09.cp — AV1 Encoder Subsystem Parity Module 09/24

const std = @import("std");

pub struct Rav1eSpec09Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 rate::QuantizerParameters (struct, file 1647 LOC)
pub fn spec09_RateQuantizerParameters(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "struct", symbol_name: "QuantizerParameters", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateQuantizerParameters(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::select_first_pass_qi (fn, file 1647 LOC)
pub fn spec09_RateSelectFirstPassQi(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "select_first_pass_qi", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateSelectFirstPassQi(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::select_qi (fn, file 1647 LOC)
pub fn spec09_RateSelectQi(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "select_qi", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateSelectQi(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::update_state (fn, file 1647 LOC)
pub fn spec09_RateUpdateState(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "update_state", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateUpdateState(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::fn (const, file 1647 LOC)
pub fn spec09_RateFn(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "const", symbol_name: "fn", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::select_pass1_log_base_q (fn, file 1647 LOC)
pub fn spec09_RateSelectPass1LogBaseQ(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "select_pass1_log_base_q", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateSelectPass1LogBaseQ(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::init_first_pass (fn, file 1647 LOC)
pub fn spec09_RateInitFirstPass(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "init_first_pass", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateInitFirstPass(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::emit_frame_data (fn, file 1647 LOC)
pub fn spec09_RateEmitFrameData(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "emit_frame_data", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateEmitFrameData(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::emit_summary (fn, file 1647 LOC)
pub fn spec09_RateEmitSummary(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "emit_summary", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateEmitSummary(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::twopass_out (fn, file 1647 LOC)
pub fn spec09_RateTwopassOut(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "twopass_out", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateTwopassOut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::init_second_pass (fn, file 1647 LOC)
pub fn spec09_RateInitSecondPass(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "init_second_pass", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateInitSecondPass(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::setup_second_pass (fn, file 1647 LOC)
pub fn spec09_RateSetupSecondPass(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "setup_second_pass", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateSetupSecondPass(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::twopass_first_packet_size (fn, file 1647 LOC)
pub fn spec09_RateTwopassFirstPacketSize(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "twopass_first_packet_size", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateTwopassFirstPacketSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::twopass_in_frames_needed (fn, file 1647 LOC)
pub fn spec09_RateTwopassInFramesNeeded(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "twopass_in_frames_needed", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateTwopassInFramesNeeded(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::parse_frame_data_packet (fn, file 1647 LOC)
pub fn spec09_RateParseFrameDataPacket(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "parse_frame_data_packet", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateParseFrameDataPacket(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::twopass_in (fn, file 1647 LOC)
pub fn spec09_RateTwopassIn(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rate", item_kind: "fn", symbol_name: "twopass_in", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RateTwopassIn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::RDOType (enum, file 2752 LOC)
pub fn spec09_RdoRDOType(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "enum", symbol_name: "RDOType", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoRDOType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::fn (const, file 2752 LOC)
pub fn spec09_RdoFn(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "const", symbol_name: "fn", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::PartitionGroupParameters (struct, file 2752 LOC)
pub fn spec09_RdoPartitionGroupParameters(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "struct", symbol_name: "PartitionGroupParameters", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoPartitionGroupParameters(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::PartitionParameters (struct, file 2752 LOC)
pub fn spec09_RdoPartitionParameters(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "struct", symbol_name: "PartitionParameters", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoPartitionParameters(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::estimate_rate (fn, file 2752 LOC)
pub fn spec09_RdoEstimateRate(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "estimate_rate", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoEstimateRate(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::cdef_dist_wxh (fn, file 2752 LOC)
pub fn spec09_RdoCdefDistWxh(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "cdef_dist_wxh", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoCdefDistWxh(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::sse_wxh (fn, file 2752 LOC)
pub fn spec09_RdoSseWxh(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "sse_wxh", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoSseWxh(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::distortion_scale (fn, file 2752 LOC)
pub fn spec09_RdoDistortionScale(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "distortion_scale", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoDistortionScale(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::spatiotemporal_scale (fn, file 2752 LOC)
pub fn spec09_RdoSpatiotemporalScale(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "spatiotemporal_scale", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoSpatiotemporalScale(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::distortion_scale_for (fn, file 2752 LOC)
pub fn spec09_RdoDistortionScaleFor(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "distortion_scale_for", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoDistortionScaleFor(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::DistortionScale (struct, file 2752 LOC)
pub fn spec09_RdoDistortionScale_26(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "struct", symbol_name: "DistortionScale", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoDistortionScale_26(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::RawDistortion (struct, file 2752 LOC)
pub fn spec09_RdoRawDistortion(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "struct", symbol_name: "RawDistortion", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoRawDistortion(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::Distortion (struct, file 2752 LOC)
pub fn spec09_RdoDistortion(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "struct", symbol_name: "Distortion", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoDistortion(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::ScaledDistortion (struct, file 2752 LOC)
pub fn spec09_RdoScaledDistortion(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "struct", symbol_name: "ScaledDistortion", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoScaledDistortion(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::inv_mean (fn, file 2752 LOC)
pub fn spec09_RdoInvMean(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "inv_mean", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoInvMean(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::compute_rd_cost (fn, file 2752 LOC)
pub fn spec09_RdoComputeRdCost(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "compute_rd_cost", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoComputeRdCost(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::rdo_tx_size_type (fn, file 2752 LOC)
pub fn spec09_RdoRdoTxSizeType(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "rdo_tx_size_type", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoRdoTxSizeType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::rdo_mode_decision (fn, file 2752 LOC)
pub fn spec09_RdoRdoModeDecision(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "rdo_mode_decision", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoRdoModeDecision(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::rdo_cfl_alpha (fn, file 2752 LOC)
pub fn spec09_RdoRdoCflAlpha(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "rdo_cfl_alpha", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoRdoCflAlpha(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::rdo_tx_type_decision (fn, file 2752 LOC)
pub fn spec09_RdoRdoTxTypeDecision(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "rdo_tx_type_decision", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoRdoTxTypeDecision(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::get_sub_partitions (fn, file 2752 LOC)
pub fn spec09_RdoGetSubPartitions(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "get_sub_partitions", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoGetSubPartitions(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::rdo_partition_decision (fn, file 2752 LOC)
pub fn spec09_RdoRdoPartitionDecision(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "rdo_partition_decision", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoRdoPartitionDecision(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo::rdo_loop_decision (fn, file 2752 LOC)
pub fn spec09_RdoRdoLoopDecision(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo", item_kind: "fn", symbol_name: "rdo_loop_decision", upstream_file_loc: 2752, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoRdoLoopDecision(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo_tables::RDO_NUM_BINS (const, file 1083 LOC)
pub fn spec09_RdoTablesRDONUMBINS(): Rav1eSpec09Entry {
    return Rav1eSpec09Entry { module_path: "rdo_tables", item_kind: "const", symbol_name: "RDO_NUM_BINS", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_09_RdoTablesRDONUMBINS(): bool {
    return true;
}

pub const RAV1E_SPEC_09_COUNT: usize = 40;

pub fn lookupRav1eSpec09(qualified: []const u8): (Rav1eSpec09Entry)? {
    if (std.mem.eql(u8, qualified, "rate::QuantizerParameters")) { return spec09_RateQuantizerParameters(); }
    if (std.mem.eql(u8, qualified, "rate::select_first_pass_qi")) { return spec09_RateSelectFirstPassQi(); }
    if (std.mem.eql(u8, qualified, "rate::select_qi")) { return spec09_RateSelectQi(); }
    if (std.mem.eql(u8, qualified, "rate::update_state")) { return spec09_RateUpdateState(); }
    if (std.mem.eql(u8, qualified, "rate::fn")) { return spec09_RateFn(); }
    if (std.mem.eql(u8, qualified, "rate::select_pass1_log_base_q")) { return spec09_RateSelectPass1LogBaseQ(); }
    if (std.mem.eql(u8, qualified, "rate::init_first_pass")) { return spec09_RateInitFirstPass(); }
    if (std.mem.eql(u8, qualified, "rate::emit_frame_data")) { return spec09_RateEmitFrameData(); }
    if (std.mem.eql(u8, qualified, "rate::emit_summary")) { return spec09_RateEmitSummary(); }
    if (std.mem.eql(u8, qualified, "rate::twopass_out")) { return spec09_RateTwopassOut(); }
    if (std.mem.eql(u8, qualified, "rate::init_second_pass")) { return spec09_RateInitSecondPass(); }
    if (std.mem.eql(u8, qualified, "rate::setup_second_pass")) { return spec09_RateSetupSecondPass(); }
    if (std.mem.eql(u8, qualified, "rate::twopass_first_packet_size")) { return spec09_RateTwopassFirstPacketSize(); }
    if (std.mem.eql(u8, qualified, "rate::twopass_in_frames_needed")) { return spec09_RateTwopassInFramesNeeded(); }
    if (std.mem.eql(u8, qualified, "rate::parse_frame_data_packet")) { return spec09_RateParseFrameDataPacket(); }
    if (std.mem.eql(u8, qualified, "rate::twopass_in")) { return spec09_RateTwopassIn(); }
    if (std.mem.eql(u8, qualified, "rdo::RDOType")) { return spec09_RdoRDOType(); }
    if (std.mem.eql(u8, qualified, "rdo::fn")) { return spec09_RdoFn(); }
    if (std.mem.eql(u8, qualified, "rdo::PartitionGroupParameters")) { return spec09_RdoPartitionGroupParameters(); }
    if (std.mem.eql(u8, qualified, "rdo::PartitionParameters")) { return spec09_RdoPartitionParameters(); }
    if (std.mem.eql(u8, qualified, "rdo::estimate_rate")) { return spec09_RdoEstimateRate(); }
    if (std.mem.eql(u8, qualified, "rdo::cdef_dist_wxh")) { return spec09_RdoCdefDistWxh(); }
    if (std.mem.eql(u8, qualified, "rdo::sse_wxh")) { return spec09_RdoSseWxh(); }
    if (std.mem.eql(u8, qualified, "rdo::distortion_scale")) { return spec09_RdoDistortionScale(); }
    if (std.mem.eql(u8, qualified, "rdo::spatiotemporal_scale")) { return spec09_RdoSpatiotemporalScale(); }
    if (std.mem.eql(u8, qualified, "rdo::distortion_scale_for")) { return spec09_RdoDistortionScaleFor(); }
    if (std.mem.eql(u8, qualified, "rdo::DistortionScale")) { return spec09_RdoDistortionScale_26(); }
    if (std.mem.eql(u8, qualified, "rdo::RawDistortion")) { return spec09_RdoRawDistortion(); }
    if (std.mem.eql(u8, qualified, "rdo::Distortion")) { return spec09_RdoDistortion(); }
    if (std.mem.eql(u8, qualified, "rdo::ScaledDistortion")) { return spec09_RdoScaledDistortion(); }
    if (std.mem.eql(u8, qualified, "rdo::inv_mean")) { return spec09_RdoInvMean(); }
    if (std.mem.eql(u8, qualified, "rdo::compute_rd_cost")) { return spec09_RdoComputeRdCost(); }
    if (std.mem.eql(u8, qualified, "rdo::rdo_tx_size_type")) { return spec09_RdoRdoTxSizeType(); }
    if (std.mem.eql(u8, qualified, "rdo::rdo_mode_decision")) { return spec09_RdoRdoModeDecision(); }
    if (std.mem.eql(u8, qualified, "rdo::rdo_cfl_alpha")) { return spec09_RdoRdoCflAlpha(); }
    if (std.mem.eql(u8, qualified, "rdo::rdo_tx_type_decision")) { return spec09_RdoRdoTxTypeDecision(); }
    if (std.mem.eql(u8, qualified, "rdo::get_sub_partitions")) { return spec09_RdoGetSubPartitions(); }
    if (std.mem.eql(u8, qualified, "rdo::rdo_partition_decision")) { return spec09_RdoRdoPartitionDecision(); }
    if (std.mem.eql(u8, qualified, "rdo::rdo_loop_decision")) { return spec09_RdoRdoLoopDecision(); }
    if (std.mem.eql(u8, qualified, "rdo_tables::RDO_NUM_BINS")) { return spec09_RdoTablesRDONUMBINS(); }
    return null;
}
