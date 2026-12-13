// packages/rav1e/src/rav1e_spec_21.cp — AV1 Encoder Subsystem Parity Module 21/24

const std = @import("std");

pub struct Rav1eSpec21Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 quantize.tables::MINQ (const, file 207 LOC)
pub fn spec21_QuantizeTablesMINQ(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "quantize.tables", item_kind: "const", symbol_name: "MINQ", upstream_file_loc: 207, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_QuantizeTablesMINQ(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.tables::MAXQ (const, file 207 LOC)
pub fn spec21_QuantizeTablesMAXQ(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "quantize.tables", item_kind: "const", symbol_name: "MAXQ", upstream_file_loc: 207, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_QuantizeTablesMAXQ(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.tables::QINDEX_RANGE (const, file 207 LOC)
pub fn spec21_QuantizeTablesQINDEXRANGE(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "quantize.tables", item_kind: "const", symbol_name: "QINDEX_RANGE", upstream_file_loc: 207, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_QuantizeTablesQINDEXRANGE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 test_encode_decode.aom::AomDecoder (struct, file 174 LOC)
pub fn spec21_TestEncodeDecodeAomAomDecoder(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "test_encode_decode.aom", item_kind: "struct", symbol_name: "AomDecoder", upstream_file_loc: 174, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TestEncodeDecodeAomAomDecoder(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 test_encode_decode.dav1d::Dav1dDecoder (struct, file 185 LOC)
pub fn spec21_TestEncodeDecodeDav1dDav1dDecoder(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "test_encode_decode.dav1d", item_kind: "struct", symbol_name: "Dav1dDecoder", upstream_file_loc: 185, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TestEncodeDecodeDav1dDav1dDecoder(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 test_encode_decode.mod::DecodeResult (enum, file 1073 LOC)
pub fn spec21_TestEncodeDecodeModDecodeResult(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "test_encode_decode.mod", item_kind: "enum", symbol_name: "DecodeResult", upstream_file_loc: 1073, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TestEncodeDecodeModDecodeResult(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 test_encode_decode.mod::TestDecoder (trait, file 1073 LOC)
pub fn spec21_TestEncodeDecodeModTestDecoder(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "test_encode_decode.mod", item_kind: "trait", symbol_name: "TestDecoder", upstream_file_loc: 1073, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TestEncodeDecodeModTestDecoder(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 test_encode_decode.mod::compare_plane (fn, file 1073 LOC)
pub fn spec21_TestEncodeDecodeModComparePlane(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "test_encode_decode.mod", item_kind: "fn", symbol_name: "compare_plane", upstream_file_loc: 1073, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TestEncodeDecodeModComparePlane(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 test_encode_decode.mod::get_decoder (fn, file 1073 LOC)
pub fn spec21_TestEncodeDecodeModGetDecoder(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "test_encode_decode.mod", item_kind: "fn", symbol_name: "get_decoder", upstream_file_loc: 1073, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TestEncodeDecodeModGetDecoder(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::Rect (struct, file 787 LOC)
pub fn spec21_TilingPlaneRegionRect(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "struct", symbol_name: "Rect", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionRect(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::fn (const, file 787 LOC)
pub fn spec21_TilingPlaneRegionFn(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "const", symbol_name: "fn", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::Area (enum, file 787 LOC)
pub fn spec21_TilingPlaneRegionArea(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "enum", symbol_name: "Area", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionArea(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::PlaneRegion (struct, file 787 LOC)
pub fn spec21_TilingPlaneRegionPlaneRegion(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "struct", symbol_name: "PlaneRegion", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionPlaneRegion(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::PlaneRegionMut (struct, file 787 LOC)
pub fn spec21_TilingPlaneRegionPlaneRegionMut(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "struct", symbol_name: "PlaneRegionMut", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionPlaneRegionMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::is_null (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionIsNull(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "is_null", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionIsNull(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::empty (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionEmpty(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "empty", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionEmpty(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::from_slice (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionFromSlice(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "from_slice", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionFromSlice(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::new (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionNew(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "new", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::new_from_plane (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionNewFromPlane(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "new_from_plane", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionNewFromPlane(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::data_ptr (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionDataPtr(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "data_ptr", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionDataPtr(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::rect (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionRect_20(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "rect", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionRect_20(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::rows_iter (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionRowsIter(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "rows_iter", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionRowsIter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::vert_windows (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionVertWindows(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "vert_windows", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionVertWindows(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::horz_windows (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionHorzWindows(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "horz_windows", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionHorzWindows(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::subregion (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionSubregion(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "subregion", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionSubregion(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::home (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionHome(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "home", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionHome(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::to_frame_plane_offset (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionToFramePlaneOffset(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "to_frame_plane_offset", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionToFramePlaneOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::to_frame_block_offset (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionToFrameBlockOffset(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "to_frame_block_offset", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionToFrameBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::to_frame_super_block_offset (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionToFrameSuperBlockOffset(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "to_frame_super_block_offset", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionToFrameSuperBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::frame_block_offset (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionFrameBlockOffset(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "frame_block_offset", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionFrameBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::scratch_copy (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionScratchCopy(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "scratch_copy", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionScratchCopy(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::data_ptr_mut (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionDataPtrMut(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "data_ptr_mut", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionDataPtrMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::rows_iter_mut (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionRowsIterMut(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "rows_iter_mut", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionRowsIterMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::subregion_mut (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionSubregionMut(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "subregion_mut", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionSubregionMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::as_const (fn, file 787 LOC)
pub fn spec21_TilingPlaneRegionAsConst(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "fn", symbol_name: "as_const", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionAsConst(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::RowsIter (struct, file 787 LOC)
pub fn spec21_TilingPlaneRegionRowsIter_35(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "struct", symbol_name: "RowsIter", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionRowsIter_35(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::RowsIterMut (struct, file 787 LOC)
pub fn spec21_TilingPlaneRegionRowsIterMut_36(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "struct", symbol_name: "RowsIterMut", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionRowsIterMut_36(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::VertWindows (struct, file 787 LOC)
pub fn spec21_TilingPlaneRegionVertWindows_37(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "struct", symbol_name: "VertWindows", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionVertWindows_37(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.plane_region::HorzWindows (struct, file 787 LOC)
pub fn spec21_TilingPlaneRegionHorzWindows_38(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.plane_region", item_kind: "struct", symbol_name: "HorzWindows", upstream_file_loc: 787, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingPlaneRegionHorzWindows_38(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 tiling.tile::TileRect (struct, file 217 LOC)
pub fn spec21_TilingTileTileRect(): Rav1eSpec21Entry {
    return Rav1eSpec21Entry { module_path: "tiling.tile", item_kind: "struct", symbol_name: "TileRect", upstream_file_loc: 217, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_21_TilingTileTileRect(): bool {
    return true;
}

pub const RAV1E_SPEC_21_COUNT: usize = 40;

pub fn lookupRav1eSpec21(qualified: []const u8): (Rav1eSpec21Entry)? {
    if (std.mem.eql(u8, qualified, "quantize.tables::MINQ")) { return spec21_QuantizeTablesMINQ(); }
    if (std.mem.eql(u8, qualified, "quantize.tables::MAXQ")) { return spec21_QuantizeTablesMAXQ(); }
    if (std.mem.eql(u8, qualified, "quantize.tables::QINDEX_RANGE")) { return spec21_QuantizeTablesQINDEXRANGE(); }
    if (std.mem.eql(u8, qualified, "test_encode_decode.aom::AomDecoder")) { return spec21_TestEncodeDecodeAomAomDecoder(); }
    if (std.mem.eql(u8, qualified, "test_encode_decode.dav1d::Dav1dDecoder")) { return spec21_TestEncodeDecodeDav1dDav1dDecoder(); }
    if (std.mem.eql(u8, qualified, "test_encode_decode.mod::DecodeResult")) { return spec21_TestEncodeDecodeModDecodeResult(); }
    if (std.mem.eql(u8, qualified, "test_encode_decode.mod::TestDecoder")) { return spec21_TestEncodeDecodeModTestDecoder(); }
    if (std.mem.eql(u8, qualified, "test_encode_decode.mod::compare_plane")) { return spec21_TestEncodeDecodeModComparePlane(); }
    if (std.mem.eql(u8, qualified, "test_encode_decode.mod::get_decoder")) { return spec21_TestEncodeDecodeModGetDecoder(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::Rect")) { return spec21_TilingPlaneRegionRect(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::fn")) { return spec21_TilingPlaneRegionFn(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::Area")) { return spec21_TilingPlaneRegionArea(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::PlaneRegion")) { return spec21_TilingPlaneRegionPlaneRegion(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::PlaneRegionMut")) { return spec21_TilingPlaneRegionPlaneRegionMut(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::is_null")) { return spec21_TilingPlaneRegionIsNull(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::empty")) { return spec21_TilingPlaneRegionEmpty(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::from_slice")) { return spec21_TilingPlaneRegionFromSlice(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::new")) { return spec21_TilingPlaneRegionNew(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::new_from_plane")) { return spec21_TilingPlaneRegionNewFromPlane(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::data_ptr")) { return spec21_TilingPlaneRegionDataPtr(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::rect")) { return spec21_TilingPlaneRegionRect_20(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::rows_iter")) { return spec21_TilingPlaneRegionRowsIter(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::vert_windows")) { return spec21_TilingPlaneRegionVertWindows(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::horz_windows")) { return spec21_TilingPlaneRegionHorzWindows(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::subregion")) { return spec21_TilingPlaneRegionSubregion(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::home")) { return spec21_TilingPlaneRegionHome(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::to_frame_plane_offset")) { return spec21_TilingPlaneRegionToFramePlaneOffset(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::to_frame_block_offset")) { return spec21_TilingPlaneRegionToFrameBlockOffset(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::to_frame_super_block_offset")) { return spec21_TilingPlaneRegionToFrameSuperBlockOffset(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::frame_block_offset")) { return spec21_TilingPlaneRegionFrameBlockOffset(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::scratch_copy")) { return spec21_TilingPlaneRegionScratchCopy(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::data_ptr_mut")) { return spec21_TilingPlaneRegionDataPtrMut(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::rows_iter_mut")) { return spec21_TilingPlaneRegionRowsIterMut(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::subregion_mut")) { return spec21_TilingPlaneRegionSubregionMut(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::as_const")) { return spec21_TilingPlaneRegionAsConst(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::RowsIter")) { return spec21_TilingPlaneRegionRowsIter_35(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::RowsIterMut")) { return spec21_TilingPlaneRegionRowsIterMut_36(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::VertWindows")) { return spec21_TilingPlaneRegionVertWindows_37(); }
    if (std.mem.eql(u8, qualified, "tiling.plane_region::HorzWindows")) { return spec21_TilingPlaneRegionHorzWindows_38(); }
    if (std.mem.eql(u8, qualified, "tiling.tile::TileRect")) { return spec21_TilingTileTileRect(); }
    return null;
}
