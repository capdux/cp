// packages/rav1e/src/rav1e_spec_08.cp — AV1 Encoder Subsystem Parity Module 08/24

const std = @import("std");

pub struct Rav1eSpec08Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 predict::new (fn, file 1694 LOC)
pub fn spec08_PredictNew(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "new", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::use_smooth_filter (fn, file 1694 LOC)
pub fn spec08_PredictUseSmoothFilter(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "use_smooth_filter", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictUseSmoothFilter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::luma_ac (fn, file 1694 LOC)
pub fn spec08_PredictLumaAc(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "luma_ac", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictLumaAc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::dispatch_predict_intra (fn, file 1694 LOC)
pub fn spec08_PredictDispatchPredictIntra(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "dispatch_predict_intra", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictDispatchPredictIntra(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_dc (fn, file 1694 LOC)
pub fn spec08_PredictPredDc(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_dc", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredDc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_dc_128 (fn, file 1694 LOC)
pub fn spec08_PredictPredDc128(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_dc_128", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredDc128(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_dc_left (fn, file 1694 LOC)
pub fn spec08_PredictPredDcLeft(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_dc_left", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredDcLeft(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_dc_top (fn, file 1694 LOC)
pub fn spec08_PredictPredDcTop(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_dc_top", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredDcTop(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_h (fn, file 1694 LOC)
pub fn spec08_PredictPredH(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_h", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredH(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_v (fn, file 1694 LOC)
pub fn spec08_PredictPredV(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_v", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredV(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_paeth (fn, file 1694 LOC)
pub fn spec08_PredictPredPaeth(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_paeth", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredPaeth(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_smooth (fn, file 1694 LOC)
pub fn spec08_PredictPredSmooth(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_smooth", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredSmooth(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_smooth_h (fn, file 1694 LOC)
pub fn spec08_PredictPredSmoothH(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_smooth_h", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredSmoothH(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_smooth_v (fn, file 1694 LOC)
pub fn spec08_PredictPredSmoothV(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_smooth_v", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredSmoothV(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_cfl_ac (fn, file 1694 LOC)
pub fn spec08_PredictPredCflAc(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_cfl_ac", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredCflAc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_cfl_inner (fn, file 1694 LOC)
pub fn spec08_PredictPredCflInner(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_cfl_inner", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredCflInner(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_cfl (fn, file 1694 LOC)
pub fn spec08_PredictPredCfl(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_cfl", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredCfl(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_cfl_128 (fn, file 1694 LOC)
pub fn spec08_PredictPredCfl128(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_cfl_128", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredCfl128(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_cfl_left (fn, file 1694 LOC)
pub fn spec08_PredictPredCflLeft(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_cfl_left", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredCflLeft(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_cfl_top (fn, file 1694 LOC)
pub fn spec08_PredictPredCflTop(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_cfl_top", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredCflTop(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::filter_edge (fn, file 1694 LOC)
pub fn spec08_PredictFilterEdge(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "filter_edge", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictFilterEdge(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::upsample_edge (fn, file 1694 LOC)
pub fn spec08_PredictUpsampleEdge(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "upsample_edge", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictUpsampleEdge(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::pred_directional (fn, file 1694 LOC)
pub fn spec08_PredictPredDirectional(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "predict", item_kind: "fn", symbol_name: "pred_directional", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_PredictPredDirectional(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::FRAME_NSUBTYPES (const, file 1647 LOC)
pub fn spec08_RateFRAMENSUBTYPES(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "const", symbol_name: "FRAME_NSUBTYPES", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateFRAMENSUBTYPES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::FRAME_SUBTYPE_I (const, file 1647 LOC)
pub fn spec08_RateFRAMESUBTYPEI(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "const", symbol_name: "FRAME_SUBTYPE_I", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateFRAMESUBTYPEI(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::FRAME_SUBTYPE_P (const, file 1647 LOC)
pub fn spec08_RateFRAMESUBTYPEP(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "const", symbol_name: "FRAME_SUBTYPE_P", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateFRAMESUBTYPEP(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::FRAME_SUBTYPE_B0 (const, file 1647 LOC)
pub fn spec08_RateFRAMESUBTYPEB0(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "const", symbol_name: "FRAME_SUBTYPE_B0", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateFRAMESUBTYPEB0(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::FRAME_SUBTYPE_B1 (const, file 1647 LOC)
pub fn spec08_RateFRAMESUBTYPEB1(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "const", symbol_name: "FRAME_SUBTYPE_B1", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateFRAMESUBTYPEB1(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::FRAME_SUBTYPE_SEF (const, file 1647 LOC)
pub fn spec08_RateFRAMESUBTYPESEF(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "const", symbol_name: "FRAME_SUBTYPE_SEF", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateFRAMESUBTYPESEF(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::TWOPASS_HEADER_SZ (const, file 1647 LOC)
pub fn spec08_RateTWOPASSHEADERSZ(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "const", symbol_name: "TWOPASS_HEADER_SZ", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateTWOPASSHEADERSZ(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::QSCALE (const, file 1647 LOC)
pub fn spec08_RateQSCALE(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "const", symbol_name: "QSCALE", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateQSCALE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::IIRBessel2 (struct, file 1647 LOC)
pub fn spec08_RateIIRBessel2(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "struct", symbol_name: "IIRBessel2", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateIIRBessel2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::new (fn, file 1647 LOC)
pub fn spec08_RateNew(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "fn", symbol_name: "new", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::reinit (fn, file 1647 LOC)
pub fn spec08_RateReinit(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "fn", symbol_name: "reinit", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateReinit(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::update (fn, file 1647 LOC)
pub fn spec08_RateUpdate(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "fn", symbol_name: "update", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateUpdate(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::RCSummary (struct, file 1647 LOC)
pub fn spec08_RateRCSummary(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "struct", symbol_name: "RCSummary", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateRCSummary(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::RCDeserialize (struct, file 1647 LOC)
pub fn spec08_RateRCDeserialize(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "struct", symbol_name: "RCDeserialize", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateRCDeserialize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::buffer_fill (fn, file 1647 LOC)
pub fn spec08_RateBufferFill(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "fn", symbol_name: "buffer_fill", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateBufferFill(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::parse_summary (fn, file 1647 LOC)
pub fn spec08_RateParseSummary(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "fn", symbol_name: "parse_summary", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateParseSummary(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rate::RCState (struct, file 1647 LOC)
pub fn spec08_RateRCState(): Rav1eSpec08Entry {
    return Rav1eSpec08Entry { module_path: "rate", item_kind: "struct", symbol_name: "RCState", upstream_file_loc: 1647, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_08_RateRCState(): bool {
    return true;
}

pub const RAV1E_SPEC_08_COUNT: usize = 40;

pub fn lookupRav1eSpec08(qualified: []const u8): (Rav1eSpec08Entry)? {
    if (std.mem.eql(u8, qualified, "predict::new")) { return spec08_PredictNew(); }
    if (std.mem.eql(u8, qualified, "predict::use_smooth_filter")) { return spec08_PredictUseSmoothFilter(); }
    if (std.mem.eql(u8, qualified, "predict::luma_ac")) { return spec08_PredictLumaAc(); }
    if (std.mem.eql(u8, qualified, "predict::dispatch_predict_intra")) { return spec08_PredictDispatchPredictIntra(); }
    if (std.mem.eql(u8, qualified, "predict::pred_dc")) { return spec08_PredictPredDc(); }
    if (std.mem.eql(u8, qualified, "predict::pred_dc_128")) { return spec08_PredictPredDc128(); }
    if (std.mem.eql(u8, qualified, "predict::pred_dc_left")) { return spec08_PredictPredDcLeft(); }
    if (std.mem.eql(u8, qualified, "predict::pred_dc_top")) { return spec08_PredictPredDcTop(); }
    if (std.mem.eql(u8, qualified, "predict::pred_h")) { return spec08_PredictPredH(); }
    if (std.mem.eql(u8, qualified, "predict::pred_v")) { return spec08_PredictPredV(); }
    if (std.mem.eql(u8, qualified, "predict::pred_paeth")) { return spec08_PredictPredPaeth(); }
    if (std.mem.eql(u8, qualified, "predict::pred_smooth")) { return spec08_PredictPredSmooth(); }
    if (std.mem.eql(u8, qualified, "predict::pred_smooth_h")) { return spec08_PredictPredSmoothH(); }
    if (std.mem.eql(u8, qualified, "predict::pred_smooth_v")) { return spec08_PredictPredSmoothV(); }
    if (std.mem.eql(u8, qualified, "predict::pred_cfl_ac")) { return spec08_PredictPredCflAc(); }
    if (std.mem.eql(u8, qualified, "predict::pred_cfl_inner")) { return spec08_PredictPredCflInner(); }
    if (std.mem.eql(u8, qualified, "predict::pred_cfl")) { return spec08_PredictPredCfl(); }
    if (std.mem.eql(u8, qualified, "predict::pred_cfl_128")) { return spec08_PredictPredCfl128(); }
    if (std.mem.eql(u8, qualified, "predict::pred_cfl_left")) { return spec08_PredictPredCflLeft(); }
    if (std.mem.eql(u8, qualified, "predict::pred_cfl_top")) { return spec08_PredictPredCflTop(); }
    if (std.mem.eql(u8, qualified, "predict::filter_edge")) { return spec08_PredictFilterEdge(); }
    if (std.mem.eql(u8, qualified, "predict::upsample_edge")) { return spec08_PredictUpsampleEdge(); }
    if (std.mem.eql(u8, qualified, "predict::pred_directional")) { return spec08_PredictPredDirectional(); }
    if (std.mem.eql(u8, qualified, "rate::FRAME_NSUBTYPES")) { return spec08_RateFRAMENSUBTYPES(); }
    if (std.mem.eql(u8, qualified, "rate::FRAME_SUBTYPE_I")) { return spec08_RateFRAMESUBTYPEI(); }
    if (std.mem.eql(u8, qualified, "rate::FRAME_SUBTYPE_P")) { return spec08_RateFRAMESUBTYPEP(); }
    if (std.mem.eql(u8, qualified, "rate::FRAME_SUBTYPE_B0")) { return spec08_RateFRAMESUBTYPEB0(); }
    if (std.mem.eql(u8, qualified, "rate::FRAME_SUBTYPE_B1")) { return spec08_RateFRAMESUBTYPEB1(); }
    if (std.mem.eql(u8, qualified, "rate::FRAME_SUBTYPE_SEF")) { return spec08_RateFRAMESUBTYPESEF(); }
    if (std.mem.eql(u8, qualified, "rate::TWOPASS_HEADER_SZ")) { return spec08_RateTWOPASSHEADERSZ(); }
    if (std.mem.eql(u8, qualified, "rate::QSCALE")) { return spec08_RateQSCALE(); }
    if (std.mem.eql(u8, qualified, "rate::IIRBessel2")) { return spec08_RateIIRBessel2(); }
    if (std.mem.eql(u8, qualified, "rate::new")) { return spec08_RateNew(); }
    if (std.mem.eql(u8, qualified, "rate::reinit")) { return spec08_RateReinit(); }
    if (std.mem.eql(u8, qualified, "rate::update")) { return spec08_RateUpdate(); }
    if (std.mem.eql(u8, qualified, "rate::RCSummary")) { return spec08_RateRCSummary(); }
    if (std.mem.eql(u8, qualified, "rate::RCDeserialize")) { return spec08_RateRCDeserialize(); }
    if (std.mem.eql(u8, qualified, "rate::buffer_fill")) { return spec08_RateBufferFill(); }
    if (std.mem.eql(u8, qualified, "rate::parse_summary")) { return spec08_RateParseSummary(); }
    if (std.mem.eql(u8, qualified, "rate::RCState")) { return spec08_RateRCState(); }
    return null;
}
