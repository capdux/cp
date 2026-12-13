// packages/rav1e/src/rav1e_spec_07.cp — AV1 Encoder Subsystem Parity Module 07/24

const std = @import("std");

pub struct Rav1eSpec07Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 partition::REFMV_OFFSET (const, file 1061 LOC)
pub fn spec07_PartitionREFMVOFFSET(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "const", symbol_name: "REFMV_OFFSET", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionREFMVOFFSET(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::GLOBALMV_OFFSET (const, file 1061 LOC)
pub fn spec07_PartitionGLOBALMVOFFSET(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "const", symbol_name: "GLOBALMV_OFFSET", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionGLOBALMVOFFSET(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::NEWMV_CTX_MASK (const, file 1061 LOC)
pub fn spec07_PartitionNEWMVCTXMASK(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "const", symbol_name: "NEWMV_CTX_MASK", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionNEWMVCTXMASK(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::GLOBALMV_CTX_MASK (const, file 1061 LOC)
pub fn spec07_PartitionGLOBALMVCTXMASK(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "const", symbol_name: "GLOBALMV_CTX_MASK", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionGLOBALMVCTXMASK(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::REFMV_CTX_MASK (const, file 1061 LOC)
pub fn spec07_PartitionREFMVCTXMASK(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "const", symbol_name: "REFMV_CTX_MASK", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionREFMVCTXMASK(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::GlobalMVMode (enum, file 1061 LOC)
pub fn spec07_PartitionGlobalMVMode(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "enum", symbol_name: "GlobalMVMode", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionGlobalMVMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::MvSubpelPrecision (enum, file 1061 LOC)
pub fn spec07_PartitionMvSubpelPrecision(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "enum", symbol_name: "MvSubpelPrecision", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionMvSubpelPrecision(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::MV_JOINTS (const, file 1061 LOC)
pub fn spec07_PartitionMVJOINTS(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "const", symbol_name: "MV_JOINTS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionMVJOINTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::MvJointType (enum, file 1061 LOC)
pub fn spec07_PartitionMvJointType(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "enum", symbol_name: "MvJointType", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionMvJointType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::IntraEdge (struct, file 1061 LOC)
pub fn spec07_PartitionIntraEdge(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "struct", symbol_name: "IntraEdge", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionIntraEdge(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::mock (fn, file 1061 LOC)
pub fn spec07_PartitionMock(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "fn", symbol_name: "mock", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionMock(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::get_intra_edges (fn, file 1061 LOC)
pub fn spec07_PartitionGetIntraEdges(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "fn", symbol_name: "get_intra_edges", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionGetIntraEdges(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::has_tr (fn, file 1061 LOC)
pub fn spec07_PartitionHasTr(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "fn", symbol_name: "has_tr", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionHasTr(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::has_bl (fn, file 1061 LOC)
pub fn spec07_PartitionHasBl(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "partition", item_kind: "fn", symbol_name: "has_bl", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PartitionHasBl(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::ANGLE_STEP (const, file 1694 LOC)
pub fn spec07_PredictANGLESTEP(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "const", symbol_name: "ANGLE_STEP", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictANGLESTEP(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::PredictionMode (enum, file 1694 LOC)
pub fn spec07_PredictPredictionMode(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "enum", symbol_name: "PredictionMode", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictPredictionMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::PREDICTION_MODES (const, file 1694 LOC)
pub fn spec07_PredictPREDICTIONMODES(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "const", symbol_name: "PREDICTION_MODES", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictPREDICTIONMODES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::PredictionVariant (enum, file 1694 LOC)
pub fn spec07_PredictPredictionVariant(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "enum", symbol_name: "PredictionVariant", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictPredictionVariant(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::fn (const, file 1694 LOC)
pub fn spec07_PredictFn(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "const", symbol_name: "fn", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::is_compound (fn, file 1694 LOC)
pub fn spec07_PredictIsCompound(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "is_compound", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictIsCompound(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::has_nearmv (fn, file 1694 LOC)
pub fn spec07_PredictHasNearmv(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "has_nearmv", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictHasNearmv(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::has_newmv (fn, file 1694 LOC)
pub fn spec07_PredictHasNewmv(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "has_newmv", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictHasNewmv(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::ref_mv_idx (fn, file 1694 LOC)
pub fn spec07_PredictRefMvIdx(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "ref_mv_idx", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictRefMvIdx(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::predict_intra (fn, file 1694 LOC)
pub fn spec07_PredictPredictIntra(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "predict_intra", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictPredictIntra(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::is_intra (fn, file 1694 LOC)
pub fn spec07_PredictIsIntra(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "is_intra", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictIsIntra(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::is_cfl (fn, file 1694 LOC)
pub fn spec07_PredictIsCfl(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "is_cfl", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictIsCfl(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::is_directional (fn, file 1694 LOC)
pub fn spec07_PredictIsDirectional(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "is_directional", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictIsDirectional(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::predict_inter_single (fn, file 1694 LOC)
pub fn spec07_PredictPredictInterSingle(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "predict_inter_single", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictPredictInterSingle(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::predict_inter_compound (fn, file 1694 LOC)
pub fn spec07_PredictPredictInterCompound(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "predict_inter_compound", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictPredictInterCompound(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::predict_inter (fn, file 1694 LOC)
pub fn spec07_PredictPredictInter(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "fn", symbol_name: "predict_inter", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictPredictInter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::InterCompoundBuffers (struct, file 1694 LOC)
pub fn spec07_PredictInterCompoundBuffers(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "struct", symbol_name: "InterCompoundBuffers", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictInterCompoundBuffers(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::InterIntraMode (enum, file 1694 LOC)
pub fn spec07_PredictInterIntraMode(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "enum", symbol_name: "InterIntraMode", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictInterIntraMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::CompoundType (enum, file 1694 LOC)
pub fn spec07_PredictCompoundType(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "enum", symbol_name: "CompoundType", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictCompoundType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::MotionMode (enum, file 1694 LOC)
pub fn spec07_PredictMotionMode(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "enum", symbol_name: "MotionMode", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictMotionMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::PaletteSize (enum, file 1694 LOC)
pub fn spec07_PredictPaletteSize(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "enum", symbol_name: "PaletteSize", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictPaletteSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::PaletteColor (enum, file 1694 LOC)
pub fn spec07_PredictPaletteColor(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "enum", symbol_name: "PaletteColor", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictPaletteColor(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::FilterIntraMode (enum, file 1694 LOC)
pub fn spec07_PredictFilterIntraMode(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "enum", symbol_name: "FilterIntraMode", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictFilterIntraMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::IntraParam (enum, file 1694 LOC)
pub fn spec07_PredictIntraParam(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "enum", symbol_name: "IntraParam", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictIntraParam(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::AngleDelta (struct, file 1694 LOC)
pub fn spec07_PredictAngleDelta(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "struct", symbol_name: "AngleDelta", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictAngleDelta(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 predict::IntraEdgeFilterParameters (struct, file 1694 LOC)
pub fn spec07_PredictIntraEdgeFilterParameters(): Rav1eSpec07Entry {
    return Rav1eSpec07Entry { module_path: "predict", item_kind: "struct", symbol_name: "IntraEdgeFilterParameters", upstream_file_loc: 1694, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_07_PredictIntraEdgeFilterParameters(): bool {
    return true;
}

pub const RAV1E_SPEC_07_COUNT: usize = 40;

pub fn lookupRav1eSpec07(qualified: []const u8): (Rav1eSpec07Entry)? {
    if (std.mem.eql(u8, qualified, "partition::REFMV_OFFSET")) { return spec07_PartitionREFMVOFFSET(); }
    if (std.mem.eql(u8, qualified, "partition::GLOBALMV_OFFSET")) { return spec07_PartitionGLOBALMVOFFSET(); }
    if (std.mem.eql(u8, qualified, "partition::NEWMV_CTX_MASK")) { return spec07_PartitionNEWMVCTXMASK(); }
    if (std.mem.eql(u8, qualified, "partition::GLOBALMV_CTX_MASK")) { return spec07_PartitionGLOBALMVCTXMASK(); }
    if (std.mem.eql(u8, qualified, "partition::REFMV_CTX_MASK")) { return spec07_PartitionREFMVCTXMASK(); }
    if (std.mem.eql(u8, qualified, "partition::GlobalMVMode")) { return spec07_PartitionGlobalMVMode(); }
    if (std.mem.eql(u8, qualified, "partition::MvSubpelPrecision")) { return spec07_PartitionMvSubpelPrecision(); }
    if (std.mem.eql(u8, qualified, "partition::MV_JOINTS")) { return spec07_PartitionMVJOINTS(); }
    if (std.mem.eql(u8, qualified, "partition::MvJointType")) { return spec07_PartitionMvJointType(); }
    if (std.mem.eql(u8, qualified, "partition::IntraEdge")) { return spec07_PartitionIntraEdge(); }
    if (std.mem.eql(u8, qualified, "partition::mock")) { return spec07_PartitionMock(); }
    if (std.mem.eql(u8, qualified, "partition::get_intra_edges")) { return spec07_PartitionGetIntraEdges(); }
    if (std.mem.eql(u8, qualified, "partition::has_tr")) { return spec07_PartitionHasTr(); }
    if (std.mem.eql(u8, qualified, "partition::has_bl")) { return spec07_PartitionHasBl(); }
    if (std.mem.eql(u8, qualified, "predict::ANGLE_STEP")) { return spec07_PredictANGLESTEP(); }
    if (std.mem.eql(u8, qualified, "predict::PredictionMode")) { return spec07_PredictPredictionMode(); }
    if (std.mem.eql(u8, qualified, "predict::PREDICTION_MODES")) { return spec07_PredictPREDICTIONMODES(); }
    if (std.mem.eql(u8, qualified, "predict::PredictionVariant")) { return spec07_PredictPredictionVariant(); }
    if (std.mem.eql(u8, qualified, "predict::fn")) { return spec07_PredictFn(); }
    if (std.mem.eql(u8, qualified, "predict::is_compound")) { return spec07_PredictIsCompound(); }
    if (std.mem.eql(u8, qualified, "predict::has_nearmv")) { return spec07_PredictHasNearmv(); }
    if (std.mem.eql(u8, qualified, "predict::has_newmv")) { return spec07_PredictHasNewmv(); }
    if (std.mem.eql(u8, qualified, "predict::ref_mv_idx")) { return spec07_PredictRefMvIdx(); }
    if (std.mem.eql(u8, qualified, "predict::predict_intra")) { return spec07_PredictPredictIntra(); }
    if (std.mem.eql(u8, qualified, "predict::is_intra")) { return spec07_PredictIsIntra(); }
    if (std.mem.eql(u8, qualified, "predict::is_cfl")) { return spec07_PredictIsCfl(); }
    if (std.mem.eql(u8, qualified, "predict::is_directional")) { return spec07_PredictIsDirectional(); }
    if (std.mem.eql(u8, qualified, "predict::predict_inter_single")) { return spec07_PredictPredictInterSingle(); }
    if (std.mem.eql(u8, qualified, "predict::predict_inter_compound")) { return spec07_PredictPredictInterCompound(); }
    if (std.mem.eql(u8, qualified, "predict::predict_inter")) { return spec07_PredictPredictInter(); }
    if (std.mem.eql(u8, qualified, "predict::InterCompoundBuffers")) { return spec07_PredictInterCompoundBuffers(); }
    if (std.mem.eql(u8, qualified, "predict::InterIntraMode")) { return spec07_PredictInterIntraMode(); }
    if (std.mem.eql(u8, qualified, "predict::CompoundType")) { return spec07_PredictCompoundType(); }
    if (std.mem.eql(u8, qualified, "predict::MotionMode")) { return spec07_PredictMotionMode(); }
    if (std.mem.eql(u8, qualified, "predict::PaletteSize")) { return spec07_PredictPaletteSize(); }
    if (std.mem.eql(u8, qualified, "predict::PaletteColor")) { return spec07_PredictPaletteColor(); }
    if (std.mem.eql(u8, qualified, "predict::FilterIntraMode")) { return spec07_PredictFilterIntraMode(); }
    if (std.mem.eql(u8, qualified, "predict::IntraParam")) { return spec07_PredictIntraParam(); }
    if (std.mem.eql(u8, qualified, "predict::AngleDelta")) { return spec07_PredictAngleDelta(); }
    if (std.mem.eql(u8, qualified, "predict::IntraEdgeFilterParameters")) { return spec07_PredictIntraEdgeFilterParameters(); }
    return null;
}
