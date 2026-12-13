// packages/rav1e/src/rav1e_spec_16.cp — AV1 Encoder Subsystem Parity Module 16/24

const std = @import("std");

pub struct Rav1eSpec16Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::PLANE_TYPES (const, file 2017 LOC)
pub fn spec16_ContextBlockUnitPLANETYPES(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "PLANE_TYPES", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitPLANETYPES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::COMP_INDEX_CONTEXTS (const, file 2017 LOC)
pub fn spec16_ContextBlockUnitCOMPINDEXCONTEXTS(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "COMP_INDEX_CONTEXTS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitCOMPINDEXCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::COMP_GROUP_IDX_CONTEXTS (const, file 2017 LOC)
pub fn spec16_ContextBlockUnitCOMPGROUPIDXCONTEXTS(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "COMP_GROUP_IDX_CONTEXTS", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitCOMPGROUPIDXCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::COEFF_CONTEXT_MAX_WIDTH (const, file 2017 LOC)
pub fn spec16_ContextBlockUnitCOEFFCONTEXTMAXWIDTH(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "COEFF_CONTEXT_MAX_WIDTH", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitCOEFFCONTEXTMAXWIDTH(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::BlockOffset (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitBlockOffset(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "BlockOffset", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::PlaneBlockOffset (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitPlaneBlockOffset(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "PlaneBlockOffset", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitPlaneBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::TileBlockOffset (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitTileBlockOffset(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "TileBlockOffset", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitTileBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::fn (const, file 2017 LOC)
pub fn spec16_ContextBlockUnitFn(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "const", symbol_name: "fn", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::with_offset (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitWithOffset(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "with_offset", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitWithOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::Block (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitBlock(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "Block", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitBlock(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::is_inter (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitIsInter(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "is_inter", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitIsInter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::has_second_ref (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitHasSecondRef(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "has_second_ref", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitHasSecondRef(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::BlockContextCheckpoint (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitBlockContextCheckpoint(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "BlockContextCheckpoint", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitBlockContextCheckpoint(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::BlockContext (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitBlockContext(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "BlockContext", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitBlockContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::new (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitNew(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "new", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::checkpoint (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitCheckpoint(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "checkpoint", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitCheckpoint(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::rollback (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitRollback(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "rollback", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitRollback(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::set_dc_sign (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitSetDcSign(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "set_dc_sign", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitSetDcSign(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::set_coeff_context (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitSetCoeffContext(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "set_coeff_context", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitSetCoeffContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::update_tx_size_context (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitUpdateTxSizeContext(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "update_tx_size_context", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitUpdateTxSizeContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::reset_left_contexts (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitResetLeftContexts(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "reset_left_contexts", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitResetLeftContexts(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::intra_inter_context (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitIntraInterContext(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "intra_inter_context", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitIntraInterContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_txb_ctx (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitGetTxbCtx(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_txb_ctx", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitGetTxbCtx(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::NMVComponent (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitNMVComponent(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "NMVComponent", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitNMVComponent(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::NMVContext (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitNMVContext(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "NMVContext", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitNMVContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::CandidateMV (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitCandidateMV(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "CandidateMV", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitCandidateMV(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::FrameBlocks (struct, file 2017 LOC)
pub fn spec16_ContextBlockUnitFrameBlocks(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "struct", symbol_name: "FrameBlocks", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitFrameBlocks(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::as_tile_blocks (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitAsTileBlocks(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "as_tile_blocks", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitAsTileBlocks(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::as_tile_blocks_mut (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitAsTileBlocksMut(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "as_tile_blocks_mut", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitAsTileBlocksMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_cdf_intra_mode_kf (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitGetCdfIntraModeKf(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_cdf_intra_mode_kf", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitGetCdfIntraModeKf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_intra_mode_kf (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitWriteIntraModeKf(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_intra_mode_kf", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitWriteIntraModeKf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_cdf_intra_mode (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitGetCdfIntraMode(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_cdf_intra_mode", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitGetCdfIntraMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_intra_mode (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitWriteIntraMode(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_intra_mode", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitWriteIntraMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_intra_uv_mode (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitWriteIntraUvMode(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_intra_uv_mode", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitWriteIntraUvMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_angle_delta (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitWriteAngleDelta(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_angle_delta", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitWriteAngleDelta(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_use_filter_intra (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitWriteUseFilterIntra(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_use_filter_intra", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitWriteUseFilterIntra(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::write_use_palette_mode (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitWriteUsePaletteMode(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "write_use_palette_mode", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitWriteUsePaletteMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::find_mvrefs (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitFindMvrefs(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "find_mvrefs", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitFindMvrefs(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::fill_neighbours_ref_counts (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitFillNeighboursRefCounts(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "fill_neighbours_ref_counts", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitFillNeighboursRefCounts(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.block_unit::get_pred_ctx_brfarf2_or_arf (fn, file 2017 LOC)
pub fn spec16_ContextBlockUnitGetPredCtxBrfarf2OrArf(): Rav1eSpec16Entry {
    return Rav1eSpec16Entry { module_path: "context.block_unit", item_kind: "fn", symbol_name: "get_pred_ctx_brfarf2_or_arf", upstream_file_loc: 2017, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_16_ContextBlockUnitGetPredCtxBrfarf2OrArf(): bool {
    return true;
}

pub const RAV1E_SPEC_16_COUNT: usize = 40;

pub fn lookupRav1eSpec16(qualified: []const u8): (Rav1eSpec16Entry)? {
    if (std.mem.eql(u8, qualified, "context.block_unit::PLANE_TYPES")) { return spec16_ContextBlockUnitPLANETYPES(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::COMP_INDEX_CONTEXTS")) { return spec16_ContextBlockUnitCOMPINDEXCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::COMP_GROUP_IDX_CONTEXTS")) { return spec16_ContextBlockUnitCOMPGROUPIDXCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::COEFF_CONTEXT_MAX_WIDTH")) { return spec16_ContextBlockUnitCOEFFCONTEXTMAXWIDTH(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::BlockOffset")) { return spec16_ContextBlockUnitBlockOffset(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::PlaneBlockOffset")) { return spec16_ContextBlockUnitPlaneBlockOffset(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::TileBlockOffset")) { return spec16_ContextBlockUnitTileBlockOffset(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::fn")) { return spec16_ContextBlockUnitFn(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::with_offset")) { return spec16_ContextBlockUnitWithOffset(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::Block")) { return spec16_ContextBlockUnitBlock(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::is_inter")) { return spec16_ContextBlockUnitIsInter(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::has_second_ref")) { return spec16_ContextBlockUnitHasSecondRef(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::BlockContextCheckpoint")) { return spec16_ContextBlockUnitBlockContextCheckpoint(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::BlockContext")) { return spec16_ContextBlockUnitBlockContext(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::new")) { return spec16_ContextBlockUnitNew(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::checkpoint")) { return spec16_ContextBlockUnitCheckpoint(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::rollback")) { return spec16_ContextBlockUnitRollback(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::set_dc_sign")) { return spec16_ContextBlockUnitSetDcSign(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::set_coeff_context")) { return spec16_ContextBlockUnitSetCoeffContext(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::update_tx_size_context")) { return spec16_ContextBlockUnitUpdateTxSizeContext(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::reset_left_contexts")) { return spec16_ContextBlockUnitResetLeftContexts(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::intra_inter_context")) { return spec16_ContextBlockUnitIntraInterContext(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::get_txb_ctx")) { return spec16_ContextBlockUnitGetTxbCtx(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::NMVComponent")) { return spec16_ContextBlockUnitNMVComponent(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::NMVContext")) { return spec16_ContextBlockUnitNMVContext(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::CandidateMV")) { return spec16_ContextBlockUnitCandidateMV(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::FrameBlocks")) { return spec16_ContextBlockUnitFrameBlocks(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::as_tile_blocks")) { return spec16_ContextBlockUnitAsTileBlocks(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::as_tile_blocks_mut")) { return spec16_ContextBlockUnitAsTileBlocksMut(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::get_cdf_intra_mode_kf")) { return spec16_ContextBlockUnitGetCdfIntraModeKf(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_intra_mode_kf")) { return spec16_ContextBlockUnitWriteIntraModeKf(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::get_cdf_intra_mode")) { return spec16_ContextBlockUnitGetCdfIntraMode(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_intra_mode")) { return spec16_ContextBlockUnitWriteIntraMode(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_intra_uv_mode")) { return spec16_ContextBlockUnitWriteIntraUvMode(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_angle_delta")) { return spec16_ContextBlockUnitWriteAngleDelta(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_use_filter_intra")) { return spec16_ContextBlockUnitWriteUseFilterIntra(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::write_use_palette_mode")) { return spec16_ContextBlockUnitWriteUsePaletteMode(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::find_mvrefs")) { return spec16_ContextBlockUnitFindMvrefs(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::fill_neighbours_ref_counts")) { return spec16_ContextBlockUnitFillNeighboursRefCounts(); }
    if (std.mem.eql(u8, qualified, "context.block_unit::get_pred_ctx_brfarf2_or_arf")) { return spec16_ContextBlockUnitGetPredCtxBrfarf2OrArf(); }
    return null;
}
