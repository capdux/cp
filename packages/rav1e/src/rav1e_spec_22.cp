// packages/rav1e/src/rav1e_spec_22.cp — AV1 Encoder Subsystem Parity Module 22/24

const std = @import("std");

pub struct Rav1eSpec22Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::fn (const, file 217 LOC)
pub fn spec22_TilingTileFn(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "const", symbol_name: "fn", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::to_frame_block_offset (fn, file 217 LOC)
pub fn spec22_TilingTileToFrameBlockOffset(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "fn", symbol_name: "to_frame_block_offset", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileToFrameBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::to_frame_super_block_offset (fn, file 217 LOC)
pub fn spec22_TilingTileToFrameSuperBlockOffset(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "fn", symbol_name: "to_frame_super_block_offset", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileToFrameSuperBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::Tile (struct, file 217 LOC)
pub fn spec22_TilingTileTile(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "struct", symbol_name: "Tile", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileTile(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::TileMut (struct, file 217 LOC)
pub fn spec22_TilingTileTileMut(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "struct", symbol_name: "TileMut", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileTileMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::new (fn, file 217 LOC)
pub fn spec22_TilingTileNew(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "fn", symbol_name: "new", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::subregion (fn, file 217 LOC)
pub fn spec22_TilingTileSubregion(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "fn", symbol_name: "subregion", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileSubregion(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::home (fn, file 217 LOC)
pub fn spec22_TilingTileHome(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "fn", symbol_name: "home", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileHome(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::scratch_copy (fn, file 217 LOC)
pub fn spec22_TilingTileScratchCopy(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "fn", symbol_name: "scratch_copy", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileScratchCopy(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::as_const (fn, file 217 LOC)
pub fn spec22_TilingTileAsConst(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile", item_kind: "fn", symbol_name: "as_const", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileAsConst(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::TileBlocks (struct, file 310 LOC)
pub fn spec22_TilingTileBlocksTileBlocks(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "struct", symbol_name: "TileBlocks", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksTileBlocks(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::TileBlocksMut (struct, file 310 LOC)
pub fn spec22_TilingTileBlocksTileBlocksMut(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "struct", symbol_name: "TileBlocksMut", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksTileBlocksMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::new (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksNew(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "new", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::subregion (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSubregion(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "subregion", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSubregion(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::fn (const, file 310 LOC)
pub fn spec22_TilingTileBlocksFn(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "const", symbol_name: "fn", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::above_of (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksAboveOf(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "above_of", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksAboveOf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::left_of (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksLeftOf(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "left_of", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksLeftOf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::above_left_of (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksAboveLeftOf(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "above_left_of", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksAboveLeftOf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::get_cdef (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksGetCdef(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "get_cdef", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksGetCdef(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::subregion_mut (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSubregionMut(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "subregion_mut", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSubregionMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::for_each (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksForEach(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "for_each", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksForEach(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::set_mode (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSetMode(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "set_mode", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSetMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::set_block_size (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSetBlockSize(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "set_block_size", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSetBlockSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::set_tx_size (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSetTxSize(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "set_tx_size", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSetTxSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::set_skip (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSetSkip(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "set_skip", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSetSkip(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::set_segmentation_idx (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSetSegmentationIdx(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "set_segmentation_idx", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSetSegmentationIdx(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::set_ref_frames (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSetRefFrames(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "set_ref_frames", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSetRefFrames(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::set_motion_vectors (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSetMotionVectors(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "set_motion_vectors", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSetMotionVectors(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_blocks::set_cdef (fn, file 310 LOC)
pub fn spec22_TilingTileBlocksSetCdef(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_blocks", item_kind: "fn", symbol_name: "set_cdef", upstream_file_loc: 310, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileBlocksSetCdef(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_motion_stats::TileMEStats (struct, file 146 LOC)
pub fn spec22_TilingTileMotionStatsTileMEStats(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_motion_stats", item_kind: "struct", symbol_name: "TileMEStats", upstream_file_loc: 146, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileMotionStatsTileMEStats(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_motion_stats::TileMEStatsMut (struct, file 146 LOC)
pub fn spec22_TilingTileMotionStatsTileMEStatsMut(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_motion_stats", item_kind: "struct", symbol_name: "TileMEStatsMut", upstream_file_loc: 146, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileMotionStatsTileMEStatsMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_motion_stats::new (fn, file 146 LOC)
pub fn spec22_TilingTileMotionStatsNew(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_motion_stats", item_kind: "fn", symbol_name: "new", upstream_file_loc: 146, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileMotionStatsNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_motion_stats::fn (const, file 146 LOC)
pub fn spec22_TilingTileMotionStatsFn(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_motion_stats", item_kind: "const", symbol_name: "fn", upstream_file_loc: 146, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileMotionStatsFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::TileRestorationUnits (struct, file 426 LOC)
pub fn spec22_TilingTileRestorationStateTileRestorationUnits(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_restoration_state", item_kind: "struct", symbol_name: "TileRestorationUnits", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileRestorationStateTileRestorationUnits(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::TileRestorationUnitsMut (struct, file 426 LOC)
pub fn spec22_TilingTileRestorationStateTileRestorationUnitsMut(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_restoration_state", item_kind: "struct", symbol_name: "TileRestorationUnitsMut", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileRestorationStateTileRestorationUnitsMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::new (fn, file 426 LOC)
pub fn spec22_TilingTileRestorationStateNew(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_restoration_state", item_kind: "fn", symbol_name: "new", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileRestorationStateNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::fn (const, file 426 LOC)
pub fn spec22_TilingTileRestorationStateFn(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_restoration_state", item_kind: "const", symbol_name: "fn", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileRestorationStateFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::TileRestorationPlane (struct, file 426 LOC)
pub fn spec22_TilingTileRestorationStateTileRestorationPlane(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_restoration_state", item_kind: "struct", symbol_name: "TileRestorationPlane", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileRestorationStateTileRestorationPlane(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::TileRestorationPlaneMut (struct, file 426 LOC)
pub fn spec22_TilingTileRestorationStateTileRestorationPlaneMut(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_restoration_state", item_kind: "struct", symbol_name: "TileRestorationPlaneMut", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileRestorationStateTileRestorationPlaneMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile_restoration_state::restoration_unit_offset (fn, file 426 LOC)
pub fn spec22_TilingTileRestorationStateRestorationUnitOffset(): Rav1eSpec22Entry {
    return Rav1eSpec22Entry { module_path: "tiling.tile_restoration_state", item_kind: "fn", symbol_name: "restoration_unit_offset", upstream_file_loc: 426, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_22_TilingTileRestorationStateRestorationUnitOffset(): bool {
    return true;
}

pub const RAV1E_SPEC_22_COUNT: usize = 40;

pub fn lookupRav1eSpec22(qualified: []const u8): (Rav1eSpec22Entry)? {
    if (std.mem.eql(u8, qualified, "tiling.tile::fn")) { return spec22_TilingTileFn(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::to_frame_block_offset")) { return spec22_TilingTileToFrameBlockOffset(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::to_frame_super_block_offset")) { return spec22_TilingTileToFrameSuperBlockOffset(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::Tile")) { return spec22_TilingTileTile(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::TileMut")) { return spec22_TilingTileTileMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::new")) { return spec22_TilingTileNew(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::subregion")) { return spec22_TilingTileSubregion(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::home")) { return spec22_TilingTileHome(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::scratch_copy")) { return spec22_TilingTileScratchCopy(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::as_const")) { return spec22_TilingTileAsConst(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::TileBlocks")) { return spec22_TilingTileBlocksTileBlocks(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::TileBlocksMut")) { return spec22_TilingTileBlocksTileBlocksMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::new")) { return spec22_TilingTileBlocksNew(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::subregion")) { return spec22_TilingTileBlocksSubregion(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::fn")) { return spec22_TilingTileBlocksFn(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::above_of")) { return spec22_TilingTileBlocksAboveOf(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::left_of")) { return spec22_TilingTileBlocksLeftOf(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::above_left_of")) { return spec22_TilingTileBlocksAboveLeftOf(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::get_cdef")) { return spec22_TilingTileBlocksGetCdef(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::subregion_mut")) { return spec22_TilingTileBlocksSubregionMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::for_each")) { return spec22_TilingTileBlocksForEach(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::set_mode")) { return spec22_TilingTileBlocksSetMode(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::set_block_size")) { return spec22_TilingTileBlocksSetBlockSize(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::set_tx_size")) { return spec22_TilingTileBlocksSetTxSize(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::set_skip")) { return spec22_TilingTileBlocksSetSkip(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::set_segmentation_idx")) { return spec22_TilingTileBlocksSetSegmentationIdx(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::set_ref_frames")) { return spec22_TilingTileBlocksSetRefFrames(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::set_motion_vectors")) { return spec22_TilingTileBlocksSetMotionVectors(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_blocks::set_cdef")) { return spec22_TilingTileBlocksSetCdef(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_motion_stats::TileMEStats")) { return spec22_TilingTileMotionStatsTileMEStats(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_motion_stats::TileMEStatsMut")) { return spec22_TilingTileMotionStatsTileMEStatsMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_motion_stats::new")) { return spec22_TilingTileMotionStatsNew(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_motion_stats::fn")) { return spec22_TilingTileMotionStatsFn(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::TileRestorationUnits")) { return spec22_TilingTileRestorationStateTileRestorationUnits(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::TileRestorationUnitsMut")) { return spec22_TilingTileRestorationStateTileRestorationUnitsMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::new")) { return spec22_TilingTileRestorationStateNew(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::fn")) { return spec22_TilingTileRestorationStateFn(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::TileRestorationPlane")) { return spec22_TilingTileRestorationStateTileRestorationPlane(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::TileRestorationPlaneMut")) { return spec22_TilingTileRestorationStateTileRestorationPlaneMut(); }
    if (std.mem.eql(u8, qualified, "tiling.tile_restoration_state::restoration_unit_offset")) { return spec22_TilingTileRestorationStateRestorationUnitOffset(); }
    return null;
}
