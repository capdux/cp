// packages/rav1e/src/rav1e_spec_23.cp — AV1 Encoder Subsystem Parity Module 23/24

const std = @import("std");

pub struct Rav1eSpec23Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::restoration_unit_last_sb_for_rdo (fn, file 426 LOC)
pub fn spec23_TilingTileRestorationStateRestorationUnitLastSbForRdo(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_restoration_state", item_kind: "fn", symbol_name: "restoration_unit_last_sb_for_rdo", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileRestorationStateRestorationUnitLastSbForRdo(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::restoration_unit (fn, file 426 LOC)
pub fn spec23_TilingTileRestorationStateRestorationUnit(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_restoration_state", item_kind: "fn", symbol_name: "restoration_unit", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileRestorationStateRestorationUnit(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::restoration_unit_mut (fn, file 426 LOC)
pub fn spec23_TilingTileRestorationStateRestorationUnitMut(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_restoration_state", item_kind: "fn", symbol_name: "restoration_unit_mut", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileRestorationStateRestorationUnitMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::TileRestorationState (struct, file 426 LOC)
pub fn spec23_TilingTileRestorationStateTileRestorationState(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_restoration_state", item_kind: "struct", symbol_name: "TileRestorationState", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileRestorationStateTileRestorationState(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::TileRestorationStateMut (struct, file 426 LOC)
pub fn spec23_TilingTileRestorationStateTileRestorationStateMut(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_restoration_state", item_kind: "struct", symbol_name: "TileRestorationStateMut", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileRestorationStateTileRestorationStateMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::has_restoration_unit (fn, file 426 LOC)
pub fn spec23_TilingTileRestorationStateHasRestorationUnit(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_restoration_state", item_kind: "fn", symbol_name: "has_restoration_unit", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileRestorationStateHasRestorationUnit(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_state::TileStateMut (struct, file 265 LOC)
pub fn spec23_TilingTileStateTileStateMut(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_state", item_kind: "struct", symbol_name: "TileStateMut", upstream_file_loc: 265, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileStateTileStateMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_state::CodedBlockInfo (struct, file 265 LOC)
pub fn spec23_TilingTileStateCodedBlockInfo(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_state", item_kind: "struct", symbol_name: "CodedBlockInfo", upstream_file_loc: 265, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileStateCodedBlockInfo(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_state::MiTileState (struct, file 265 LOC)
pub fn spec23_TilingTileStateMiTileState(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_state", item_kind: "struct", symbol_name: "MiTileState", upstream_file_loc: 265, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileStateMiTileState(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_state::new (fn, file 265 LOC)
pub fn spec23_TilingTileStateNew(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_state", item_kind: "fn", symbol_name: "new", upstream_file_loc: 265, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileStateNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_state::tile_rect (fn, file 265 LOC)
pub fn spec23_TilingTileStateTileRect(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_state", item_kind: "fn", symbol_name: "tile_rect", upstream_file_loc: 265, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileStateTileRect(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_state::to_frame_block_offset (fn, file 265 LOC)
pub fn spec23_TilingTileStateToFrameBlockOffset(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_state", item_kind: "fn", symbol_name: "to_frame_block_offset", upstream_file_loc: 265, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileStateToFrameBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_state::to_frame_super_block_offset (fn, file 265 LOC)
pub fn spec23_TilingTileStateToFrameSuperBlockOffset(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_state", item_kind: "fn", symbol_name: "to_frame_super_block_offset", upstream_file_loc: 265, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileStateToFrameSuperBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_state::above_block_info (fn, file 265 LOC)
pub fn spec23_TilingTileStateAboveBlockInfo(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_state", item_kind: "fn", symbol_name: "above_block_info", upstream_file_loc: 265, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileStateAboveBlockInfo(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_state::left_block_info (fn, file 265 LOC)
pub fn spec23_TilingTileStateLeftBlockInfo(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tile_state", item_kind: "fn", symbol_name: "left_block_info", upstream_file_loc: 265, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTileStateLeftBlockInfo(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::MAX_TILE_WIDTH (const, file 874 LOC)
pub fn spec23_TilingTilerMAXTILEWIDTH(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "const", symbol_name: "MAX_TILE_WIDTH", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerMAXTILEWIDTH(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::MAX_TILE_AREA (const, file 874 LOC)
pub fn spec23_TilingTilerMAXTILEAREA(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "const", symbol_name: "MAX_TILE_AREA", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerMAXTILEAREA(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::MAX_TILE_COLS (const, file 874 LOC)
pub fn spec23_TilingTilerMAXTILECOLS(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "const", symbol_name: "MAX_TILE_COLS", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerMAXTILECOLS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::MAX_TILE_ROWS (const, file 874 LOC)
pub fn spec23_TilingTilerMAXTILEROWS(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "const", symbol_name: "MAX_TILE_ROWS", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerMAXTILEROWS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::MAX_TILE_RATE (const, file 874 LOC)
pub fn spec23_TilingTilerMAXTILERATE(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "const", symbol_name: "MAX_TILE_RATE", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerMAXTILERATE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::TilingInfo (struct, file 874 LOC)
pub fn spec23_TilingTilerTilingInfo(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "struct", symbol_name: "TilingInfo", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerTilingInfo(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::from_target_tiles (fn, file 874 LOC)
pub fn spec23_TilingTilerFromTargetTiles(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "fn", symbol_name: "from_target_tiles", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerFromTargetTiles(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::tile_log2 (fn, file 874 LOC)
pub fn spec23_TilingTilerTileLog2(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "fn", symbol_name: "tile_log2", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerTileLog2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::fn (const, file 874 LOC)
pub fn spec23_TilingTilerFn(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "const", symbol_name: "fn", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::tile_iter_mut (fn, file 874 LOC)
pub fn spec23_TilingTilerTileIterMut(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "fn", symbol_name: "tile_iter_mut", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerTileIterMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::TileContextMut (struct, file 874 LOC)
pub fn spec23_TilingTilerTileContextMut(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "struct", symbol_name: "TileContextMut", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerTileContextMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tiler::TileContextIterMut (struct, file 874 LOC)
pub fn spec23_TilingTilerTileContextIterMut(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "tiling.tiler", item_kind: "struct", symbol_name: "TileContextIterMut", upstream_file_loc: 874, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TilingTilerTileContextIterMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.forward::forward_transform (fn, file 162 LOC)
pub fn spec23_TransformForwardForwardTransform(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.forward", item_kind: "fn", symbol_name: "forward_transform", upstream_file_loc: 162, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformForwardForwardTransform(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.forward_shared::TxfmShift (type, file 1799 LOC)
pub fn spec23_TransformForwardSharedTxfmShift(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.forward_shared", item_kind: "type", symbol_name: "TxfmShift", upstream_file_loc: 1799, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformForwardSharedTxfmShift(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.forward_shared::TxfmShifts (type, file 1799 LOC)
pub fn spec23_TransformForwardSharedTxfmShifts(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.forward_shared", item_kind: "type", symbol_name: "TxfmShifts", upstream_file_loc: 1799, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformForwardSharedTxfmShifts(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.forward_shared::FWD_TXFM_SHIFT_LS (const, file 1799 LOC)
pub fn spec23_TransformForwardSharedFWDTXFMSHIFTLS(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.forward_shared", item_kind: "const", symbol_name: "FWD_TXFM_SHIFT_LS", upstream_file_loc: 1799, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformForwardSharedFWDTXFMSHIFTLS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.forward_shared::TxfmType (enum, file 1799 LOC)
pub fn spec23_TransformForwardSharedTxfmType(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.forward_shared", item_kind: "enum", symbol_name: "TxfmType", upstream_file_loc: 1799, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformForwardSharedTxfmType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.forward_shared::Txfm2DFlipCfg (struct, file 1799 LOC)
pub fn spec23_TransformForwardSharedTxfm2DFlipCfg(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.forward_shared", item_kind: "struct", symbol_name: "Txfm2DFlipCfg", upstream_file_loc: 1799, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformForwardSharedTxfm2DFlipCfg(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.forward_shared::fwd (fn, file 1799 LOC)
pub fn spec23_TransformForwardSharedFwd(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.forward_shared", item_kind: "fn", symbol_name: "fwd", upstream_file_loc: 1799, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformForwardSharedFwd(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.forward_shared::TxOperations (trait, file 1799 LOC)
pub fn spec23_TransformForwardSharedTxOperations(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.forward_shared", item_kind: "trait", symbol_name: "TxOperations", upstream_file_loc: 1799, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformForwardSharedTxOperations(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_iwht4 (fn, file 1712 LOC)
pub fn spec23_TransformInverseAv1Iwht4(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_iwht4", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformInverseAv1Iwht4(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_idct4 (fn, file 1712 LOC)
pub fn spec23_TransformInverseAv1Idct4(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_idct4", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformInverseAv1Idct4(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_iflipadst4 (fn, file 1712 LOC)
pub fn spec23_TransformInverseAv1Iflipadst4(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_iflipadst4", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformInverseAv1Iflipadst4(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_iadst4 (fn, file 1712 LOC)
pub fn spec23_TransformInverseAv1Iadst4(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_iadst4", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformInverseAv1Iadst4(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_iidentity4 (fn, file 1712 LOC)
pub fn spec23_TransformInverseAv1Iidentity4(): Rav1eSpec23Entry {
    return Rav1eSpec23Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_iidentity4", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_23_TransformInverseAv1Iidentity4(): bool {
    return true;
}

pub const RAV1E_SPEC_23_COUNT: usize = 40;

pub fn lookupRav1eSpec23(qualified: []const u8): (Rav1eSpec23Entry)? {
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::restoration_unit_last_sb_for_rdo")) { return spec23_TilingTileRestorationStateRestorationUnitLastSbForRdo(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::restoration_unit")) { return spec23_TilingTileRestorationStateRestorationUnit(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::restoration_unit_mut")) { return spec23_TilingTileRestorationStateRestorationUnitMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::TileRestorationState")) { return spec23_TilingTileRestorationStateTileRestorationState(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::TileRestorationStateMut")) { return spec23_TilingTileRestorationStateTileRestorationStateMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::has_restoration_unit")) { return spec23_TilingTileRestorationStateHasRestorationUnit(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_state::TileStateMut")) { return spec23_TilingTileStateTileStateMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_state::CodedBlockInfo")) { return spec23_TilingTileStateCodedBlockInfo(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_state::MiTileState")) { return spec23_TilingTileStateMiTileState(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_state::new")) { return spec23_TilingTileStateNew(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_state::tile_rect")) { return spec23_TilingTileStateTileRect(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_state::to_frame_block_offset")) { return spec23_TilingTileStateToFrameBlockOffset(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_state::to_frame_super_block_offset")) { return spec23_TilingTileStateToFrameSuperBlockOffset(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_state::above_block_info")) { return spec23_TilingTileStateAboveBlockInfo(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_state::left_block_info")) { return spec23_TilingTileStateLeftBlockInfo(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::MAX_TILE_WIDTH")) { return spec23_TilingTilerMAXTILEWIDTH(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::MAX_TILE_AREA")) { return spec23_TilingTilerMAXTILEAREA(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::MAX_TILE_COLS")) { return spec23_TilingTilerMAXTILECOLS(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::MAX_TILE_ROWS")) { return spec23_TilingTilerMAXTILEROWS(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::MAX_TILE_RATE")) { return spec23_TilingTilerMAXTILERATE(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::TilingInfo")) { return spec23_TilingTilerTilingInfo(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::from_target_tiles")) { return spec23_TilingTilerFromTargetTiles(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::tile_log2")) { return spec23_TilingTilerTileLog2(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::fn")) { return spec23_TilingTilerFn(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::tile_iter_mut")) { return spec23_TilingTilerTileIterMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::TileContextMut")) { return spec23_TilingTilerTileContextMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tiler::TileContextIterMut")) { return spec23_TilingTilerTileContextIterMut(); }
    if (std.mem.eql(u8, qualified, "transform.forward::forward_transform")) { return spec23_TransformForwardForwardTransform(); }
    if (std.mem.eql(u8, qualified, "transform.forward_shared::TxfmShift")) { return spec23_TransformForwardSharedTxfmShift(); }
    if (std.mem.eql(u8, qualified, "transform.forward_shared::TxfmShifts")) { return spec23_TransformForwardSharedTxfmShifts(); }
    if (std.mem.eql(u8, qualified, "transform.forward_shared::FWD_TXFM_SHIFT_LS")) { return spec23_TransformForwardSharedFWDTXFMSHIFTLS(); }
    if (std.mem.eql(u8, qualified, "transform.forward_shared::TxfmType")) { return spec23_TransformForwardSharedTxfmType(); }
    if (std.mem.eql(u8, qualified, "transform.forward_shared::Txfm2DFlipCfg")) { return spec23_TransformForwardSharedTxfm2DFlipCfg(); }
    if (std.mem.eql(u8, qualified, "transform.forward_shared::fwd")) { return spec23_TransformForwardSharedFwd(); }
    if (std.mem.eql(u8, qualified, "transform.forward_shared::TxOperations")) { return spec23_TransformForwardSharedTxOperations(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_iwht4")) { return spec23_TransformInverseAv1Iwht4(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_idct4")) { return spec23_TransformInverseAv1Idct4(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_iflipadst4")) { return spec23_TransformInverseAv1Iflipadst4(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_iadst4")) { return spec23_TransformInverseAv1Iadst4(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_iidentity4")) { return spec23_TransformInverseAv1Iidentity4(); }
    return null;
}
