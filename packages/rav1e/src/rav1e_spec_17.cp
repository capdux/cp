// packages/rav1e/src/rav1e_spec_17.cp — AV1 Encoder Subsystem Parity Module 17/24

const std = @import("std");

pub struct Rav1eSpec17Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_pred_ctx_ll2_or_l3gld (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitGetPredCtxLl2OrL3gld(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_pred_ctx_ll2_or_l3gld", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitGetPredCtxLl2OrL3gld(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_pred_ctx_last_or_last2 (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitGetPredCtxLastOrLast2(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_pred_ctx_last_or_last2", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitGetPredCtxLastOrLast2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_pred_ctx_last3_or_gold (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitGetPredCtxLast3OrGold(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_pred_ctx_last3_or_gold", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitGetPredCtxLast3OrGold(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_pred_ctx_brf_or_arf2 (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitGetPredCtxBrfOrArf2(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_pred_ctx_brf_or_arf2", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitGetPredCtxBrfOrArf2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_comp_mode_ctx (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitGetCompModeCtx(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_comp_mode_ctx", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitGetCompModeCtx(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_comp_ref_type_ctx (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitGetCompRefTypeCtx(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_comp_ref_type_ctx", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitGetCompRefTypeCtx(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_compound_mode (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitWriteCompoundMode(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_compound_mode", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitWriteCompoundMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_inter_mode (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitWriteInterMode(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_inter_mode", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitWriteInterMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_drl_mode (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitWriteDrlMode(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_drl_mode", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitWriteDrlMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_mv (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitWriteMv(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_mv", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitWriteMv(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_block_deblock_deltas (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitWriteBlockDeblockDeltas(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_block_deblock_deltas", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitWriteBlockDeblockDeltas(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_is_inter (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitWriteIsInter(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_is_inter", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitWriteIsInter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_coeffs_lv_map (fn, file 2017 LOC)
pub fn spec17_ContextBlockUnitWriteCoeffsLvMap(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_coeffs_lv_map", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextBlockUnitWriteCoeffsLvMap(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::CDF_LEN_MAX (const, file 745 LOC)
pub fn spec17_ContextCdfContextCDFLENMAX(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "const", symbol_name: "CDF_LEN_MAX", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextCDFLENMAX(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::CDFContextCheckpoint (struct, file 745 LOC)
pub fn spec17_ContextCdfContextCDFContextCheckpoint(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "struct", symbol_name: "CDFContextCheckpoint", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextCDFContextCheckpoint(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::CDFContext (struct, file 745 LOC)
pub fn spec17_ContextCdfContextCDFContext(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "struct", symbol_name: "CDFContext", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextCDFContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::CDFOffset (struct, file 745 LOC)
pub fn spec17_ContextCdfContextCDFOffset(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "struct", symbol_name: "CDFOffset", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextCDFOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::new (fn, file 745 LOC)
pub fn spec17_ContextCdfContextNew(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "fn", symbol_name: "new", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::reset_counts (fn, file 745 LOC)
pub fn spec17_ContextCdfContextResetCounts(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "fn", symbol_name: "reset_counts", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextResetCounts(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::build_map (fn, file 745 LOC)
pub fn spec17_ContextCdfContextBuildMap(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "fn", symbol_name: "build_map", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextBuildMap(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::offset (fn, file 745 LOC)
pub fn spec17_ContextCdfContextOffset(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "fn", symbol_name: "offset", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::ContextWriterCheckpoint (struct, file 745 LOC)
pub fn spec17_ContextCdfContextContextWriterCheckpoint(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "struct", symbol_name: "ContextWriterCheckpoint", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextContextWriterCheckpoint(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::CDFContextLog (struct, file 745 LOC)
pub fn spec17_ContextCdfContextCDFContextLog(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "struct", symbol_name: "CDFContextLog", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextCDFContextLog(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::push (fn, file 745 LOC)
pub fn spec17_ContextCdfContextPush(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "fn", symbol_name: "push", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextPush(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::rollback (fn, file 745 LOC)
pub fn spec17_ContextCdfContextRollback(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "fn", symbol_name: "rollback", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextRollback(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::clear (fn, file 745 LOC)
pub fn spec17_ContextCdfContextClear(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "fn", symbol_name: "clear", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextClear(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::ContextWriter (struct, file 745 LOC)
pub fn spec17_ContextCdfContextContextWriter(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "struct", symbol_name: "ContextWriter", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextContextWriter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::fn (const, file 745 LOC)
pub fn spec17_ContextCdfContextFn(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "const", symbol_name: "fn", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.cdf_context::checkpoint (fn, file 745 LOC)
pub fn spec17_ContextCdfContextCheckpoint(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.cdf_context", item_kind: "fn", symbol_name: "checkpoint", upstream_file_loc: 745, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextCdfContextCheckpoint(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.frame_header::count_lrf_switchable (fn, file 275 LOC)
pub fn spec17_ContextFrameHeaderCountLrfSwitchable(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.frame_header", item_kind: "fn", symbol_name: "count_lrf_switchable", upstream_file_loc: 275, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextFrameHeaderCountLrfSwitchable(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.frame_header::write_ref_frames (fn, file 275 LOC)
pub fn spec17_ContextFrameHeaderWriteRefFrames(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.frame_header", item_kind: "fn", symbol_name: "write_ref_frames", upstream_file_loc: 275, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextFrameHeaderWriteRefFrames(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.frame_header::write_lrf (fn, file 275 LOC)
pub fn spec17_ContextFrameHeaderWriteLrf(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.frame_header", item_kind: "fn", symbol_name: "write_lrf", upstream_file_loc: 275, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextFrameHeaderWriteLrf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.frame_header::write_cdef (fn, file 275 LOC)
pub fn spec17_ContextFrameHeaderWriteCdef(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.frame_header", item_kind: "fn", symbol_name: "write_cdef", upstream_file_loc: 275, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextFrameHeaderWriteCdef(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::REF_CAT_LEVEL (const, file 246 LOC)
pub fn spec17_ContextModREFCATLEVEL(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.mod", item_kind: "const", symbol_name: "REF_CAT_LEVEL", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextModREFCATLEVEL(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::FRAME_LF_COUNT (const, file 246 LOC)
pub fn spec17_ContextModFRAMELFCOUNT(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.mod", item_kind: "const", symbol_name: "FRAME_LF_COUNT", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextModFRAMELFCOUNT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::MAX_LOOP_FILTER (const, file 246 LOC)
pub fn spec17_ContextModMAXLOOPFILTER(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.mod", item_kind: "const", symbol_name: "MAX_LOOP_FILTER", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextModMAXLOOPFILTER(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::DELTA_LF_PROBS (const, file 246 LOC)
pub fn spec17_ContextModDELTALFPROBS(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.mod", item_kind: "const", symbol_name: "DELTA_LF_PROBS", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextModDELTALFPROBS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::DELTA_Q_PROBS (const, file 246 LOC)
pub fn spec17_ContextModDELTAQPROBS(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.mod", item_kind: "const", symbol_name: "DELTA_Q_PROBS", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextModDELTAQPROBS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::FieldMap (struct, file 246 LOC)
pub fn spec17_ContextModFieldMap(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.mod", item_kind: "struct", symbol_name: "FieldMap", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextModFieldMap(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::fn (const, file 246 LOC)
pub fn spec17_ContextModFn(): Rav1eSpec17Entry {
    return Rav1eSpec17Entry { module_path: "context.mod", item_kind: "const", symbol_name: "fn", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_17_ContextModFn(): bool {
    return true;
}

pub const RAV1E_SPEC_17_COUNT: usize = 40;

pub fn lookupRav1eSpec17(qualified: []const u8): (Rav1eSpec17Entry)? {
    if (std.mem.eql(u8, qualified, "context.block_unit::get_pred_ctx_ll2_or_l3gld")) { return spec17_ContextBlockUnitGetPredCtxLl2OrL3gld(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::get_pred_ctx_last_or_last2")) { return spec17_ContextBlockUnitGetPredCtxLastOrLast2(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::get_pred_ctx_last3_or_gold")) { return spec17_ContextBlockUnitGetPredCtxLast3OrGold(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::get_pred_ctx_brf_or_arf2")) { return spec17_ContextBlockUnitGetPredCtxBrfOrArf2(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::get_comp_mode_ctx")) { return spec17_ContextBlockUnitGetCompModeCtx(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::get_comp_ref_type_ctx")) { return spec17_ContextBlockUnitGetCompRefTypeCtx(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_compound_mode")) { return spec17_ContextBlockUnitWriteCompoundMode(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_inter_mode")) { return spec17_ContextBlockUnitWriteInterMode(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_drl_mode")) { return spec17_ContextBlockUnitWriteDrlMode(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_mv")) { return spec17_ContextBlockUnitWriteMv(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_block_deblock_deltas")) { return spec17_ContextBlockUnitWriteBlockDeblockDeltas(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_is_inter")) { return spec17_ContextBlockUnitWriteIsInter(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_coeffs_lv_map")) { return spec17_ContextBlockUnitWriteCoeffsLvMap(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::CDF_LEN_MAX")) { return spec17_ContextCdfContextCDFLENMAX(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::CDFContextCheckpoint")) { return spec17_ContextCdfContextCDFContextCheckpoint(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::CDFContext")) { return spec17_ContextCdfContextCDFContext(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::CDFOffset")) { return spec17_ContextCdfContextCDFOffset(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::new")) { return spec17_ContextCdfContextNew(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::reset_counts")) { return spec17_ContextCdfContextResetCounts(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::build_map")) { return spec17_ContextCdfContextBuildMap(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::offset")) { return spec17_ContextCdfContextOffset(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::ContextWriterCheckpoint")) { return spec17_ContextCdfContextContextWriterCheckpoint(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::CDFContextLog")) { return spec17_ContextCdfContextCDFContextLog(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::push")) { return spec17_ContextCdfContextPush(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::rollback")) { return spec17_ContextCdfContextRollback(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::clear")) { return spec17_ContextCdfContextClear(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::ContextWriter")) { return spec17_ContextCdfContextContextWriter(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::fn")) { return spec17_ContextCdfContextFn(); }
    if (std.mem.eql(u8, qualified, "context.cdf_context::checkpoint")) { return spec17_ContextCdfContextCheckpoint(); }
    if (std.mem.eql(u8, qualified, "context.frame_header::count_lrf_switchable")) { return spec17_ContextFrameHeaderCountLrfSwitchable(); }
    if (std.mem.eql(u8, qualified, "context.frame_header::write_ref_frames")) { return spec17_ContextFrameHeaderWriteRefFrames(); }
    if (std.mem.eql(u8, qualified, "context.frame_header::write_lrf")) { return spec17_ContextFrameHeaderWriteLrf(); }
    if (std.mem.eql(u8, qualified, "context.frame_header::write_cdef")) { return spec17_ContextFrameHeaderWriteCdef(); }
    if (std.mem.eql(u8, qualified, "context.mod::REF_CAT_LEVEL")) { return spec17_ContextModREFCATLEVEL(); }
    if (std.mem.eql(u8, qualified, "context.mod::FRAME_LF_COUNT")) { return spec17_ContextModFRAMELFCOUNT(); }
    if (std.mem.eql(u8, qualified, "context.mod::MAX_LOOP_FILTER")) { return spec17_ContextModMAXLOOPFILTER(); }
    if (std.mem.eql(u8, qualified, "context.mod::DELTA_LF_PROBS")) { return spec17_ContextModDELTALFPROBS(); }
    if (std.mem.eql(u8, qualified, "context.mod::DELTA_Q_PROBS")) { return spec17_ContextModDELTAQPROBS(); }
    if (std.mem.eql(u8, qualified, "context.mod::FieldMap")) { return spec17_ContextModFieldMap(); }
    if (std.mem.eql(u8, qualified, "context.mod::fn")) { return spec17_ContextModFn(); }
    return null;
}
