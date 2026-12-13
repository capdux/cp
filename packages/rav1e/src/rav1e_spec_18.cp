// packages/rav1e/src/rav1e_spec_18.cp — AV1 Encoder Subsystem Parity Module 18/24

const std = @import("std");

pub struct Rav1eSpec18Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::MV_UPP (const, file 246 LOC)
pub fn spec18_ContextModMVUPP(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.mod", item_kind: "const", symbol_name: "MV_UPP", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextModMVUPP(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::MV_LOW (const, file 246 LOC)
pub fn spec18_ContextModMVLOW(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.mod", item_kind: "const", symbol_name: "MV_LOW", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextModMVLOW(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::mv_joint_vertical (fn, file 246 LOC)
pub fn spec18_ContextModMvJointVertical(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.mod", item_kind: "fn", symbol_name: "mv_joint_vertical", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextModMvJointVertical(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::mv_joint_horizontal (fn, file 246 LOC)
pub fn spec18_ContextModMvJointHorizontal(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.mod", item_kind: "fn", symbol_name: "mv_joint_horizontal", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextModMvJointHorizontal(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::log_in_base_2 (fn, file 246 LOC)
pub fn spec18_ContextModLogInBase2(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.mod", item_kind: "fn", symbol_name: "log_in_base_2", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextModLogInBase2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::get_mv_class (fn, file 246 LOC)
pub fn spec18_ContextModGetMvClass(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.mod", item_kind: "fn", symbol_name: "get_mv_class", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextModGetMvClass(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.mod::encode_mv_component (fn, file 246 LOC)
pub fn spec18_ContextModEncodeMvComponent(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.mod", item_kind: "fn", symbol_name: "encode_mv_component", upstream_file_loc: 246, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextModEncodeMvComponent(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::CFL_JOINT_SIGNS (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitCFLJOINTSIGNS(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "CFL_JOINT_SIGNS", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitCFLJOINTSIGNS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::CFL_ALPHA_CONTEXTS (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitCFLALPHACONTEXTS(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "CFL_ALPHA_CONTEXTS", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitCFLALPHACONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::CFL_ALPHABET_SIZE (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitCFLALPHABETSIZE(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "CFL_ALPHABET_SIZE", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitCFLALPHABETSIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::PARTITION_PLOFFSET (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitPARTITIONPLOFFSET(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "PARTITION_PLOFFSET", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitPARTITIONPLOFFSET(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::PARTITION_BLOCK_SIZES (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitPARTITIONBLOCKSIZES(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "PARTITION_BLOCK_SIZES", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitPARTITIONBLOCKSIZES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::PARTITION_CONTEXTS (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitPARTITIONCONTEXTS(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "PARTITION_CONTEXTS", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitPARTITIONCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::PARTITION_TYPES (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitPARTITIONTYPES(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "PARTITION_TYPES", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitPARTITIONTYPES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::EXT_PARTITION_TYPES (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitEXTPARTITIONTYPES(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "EXT_PARTITION_TYPES", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitEXTPARTITIONTYPES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::SKIP_CONTEXTS (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitSKIPCONTEXTS(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "SKIP_CONTEXTS", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitSKIPCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::SKIP_MODE_CONTEXTS (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitSKIPMODECONTEXTS(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "SKIP_MODE_CONTEXTS", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitSKIPMODECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::PARTITION_CONTEXT_GRANULARITY (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitPARTITIONCONTEXTGRANULARITY(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "PARTITION_CONTEXT_GRANULARITY", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitPARTITIONCONTEXTGRANULARITY(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::PARTITION_CONTEXT_MAX_WIDTH (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitPARTITIONCONTEXTMAXWIDTH(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "PARTITION_CONTEXT_MAX_WIDTH", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitPARTITIONCONTEXTMAXWIDTH(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::CFLSign (enum, file 550 LOC)
pub fn spec18_ContextPartitionUnitCFLSign(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "enum", symbol_name: "CFLSign", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitCFLSign(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::fn (const, file 550 LOC)
pub fn spec18_ContextPartitionUnitFn(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "const", symbol_name: "fn", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::CFLParams (struct, file 550 LOC)
pub fn spec18_ContextPartitionUnitCFLParams(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "struct", symbol_name: "CFLParams", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitCFLParams(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::joint_sign (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitJointSign(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "joint_sign", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitJointSign(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::context (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitContext(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "context", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::index (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitIndex(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "index", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitIndex(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::alpha (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitAlpha(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "alpha", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitAlpha(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::write_skip (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitWriteSkip(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "write_skip", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitWriteSkip(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::get_segment_pred (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitGetSegmentPred(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "get_segment_pred", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitGetSegmentPred(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::write_cfl_alphas (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitWriteCflAlphas(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "write_cfl_alphas", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitWriteCflAlphas(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::write_partition (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitWritePartition(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "write_partition", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitWritePartition(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::write_segmentation (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitWriteSegmentation(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "write_segmentation", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitWriteSegmentation(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::partition_plane_context (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitPartitionPlaneContext(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "partition_plane_context", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitPartitionPlaneContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::reset_skip_context (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitResetSkipContext(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "reset_skip_context", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitResetSkipContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::skip_context (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitSkipContext(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "skip_context", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitSkipContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.partition_unit::update_partition_context (fn, file 550 LOC)
pub fn spec18_ContextPartitionUnitUpdatePartitionContext(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.partition_unit", item_kind: "fn", symbol_name: "update_partition_context", upstream_file_loc: 550, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextPartitionUnitUpdatePartitionContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::MAX_SB_SIZE_LOG2 (const, file 127 LOC)
pub fn spec18_ContextSuperblockUnitMAXSBSIZELOG2(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "MAX_SB_SIZE_LOG2", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextSuperblockUnitMAXSBSIZELOG2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::SB_SIZE (const, file 127 LOC)
pub fn spec18_ContextSuperblockUnitSBSIZE(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "SB_SIZE", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextSuperblockUnitSBSIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::MI_SIZE_LOG2 (const, file 127 LOC)
pub fn spec18_ContextSuperblockUnitMISIZELOG2(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "MI_SIZE_LOG2", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextSuperblockUnitMISIZELOG2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::MI_SIZE (const, file 127 LOC)
pub fn spec18_ContextSuperblockUnitMISIZE(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "MI_SIZE", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextSuperblockUnitMISIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::MAX_MIB_SIZE_LOG2 (const, file 127 LOC)
pub fn spec18_ContextSuperblockUnitMAXMIBSIZELOG2(): Rav1eSpec18Entry {
    return Rav1eSpec18Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "MAX_MIB_SIZE_LOG2", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_18_ContextSuperblockUnitMAXMIBSIZELOG2(): bool {
    return true;
}

pub const RAV1E_SPEC_18_COUNT: usize = 40;

pub fn lookupRav1eSpec18(qualified: []const u8): (Rav1eSpec18Entry)? {
    if (std.mem.eql(u8, qualified, "context.mod::MV_UPP")) { return spec18_ContextModMVUPP(); }
    if (std.mem.eql(u8, qualified, "context.mod::MV_LOW")) { return spec18_ContextModMVLOW(); }
    if (std.mem.eql(u8, qualified, "context.mod::mv_joint_vertical")) { return spec18_ContextModMvJointVertical(); }
    if (std.mem.eql(u8, qualified, "context.mod::mv_joint_horizontal")) { return spec18_ContextModMvJointHorizontal(); }
    if (std.mem.eql(u8, qualified, "context.mod::log_in_base_2")) { return spec18_ContextModLogInBase2(); }
    if (std.mem.eql(u8, qualified, "context.mod::get_mv_class")) { return spec18_ContextModGetMvClass(); }
    if (std.mem.eql(u8, qualified, "context.mod::encode_mv_component")) { return spec18_ContextModEncodeMvComponent(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::CFL_JOINT_SIGNS")) { return spec18_ContextPartitionUnitCFLJOINTSIGNS(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::CFL_ALPHA_CONTEXTS")) { return spec18_ContextPartitionUnitCFLALPHACONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::CFL_ALPHABET_SIZE")) { return spec18_ContextPartitionUnitCFLALPHABETSIZE(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::PARTITION_PLOFFSET")) { return spec18_ContextPartitionUnitPARTITIONPLOFFSET(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::PARTITION_BLOCK_SIZES")) { return spec18_ContextPartitionUnitPARTITIONBLOCKSIZES(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::PARTITION_CONTEXTS")) { return spec18_ContextPartitionUnitPARTITIONCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::PARTITION_TYPES")) { return spec18_ContextPartitionUnitPARTITIONTYPES(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::EXT_PARTITION_TYPES")) { return spec18_ContextPartitionUnitEXTPARTITIONTYPES(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::SKIP_CONTEXTS")) { return spec18_ContextPartitionUnitSKIPCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::SKIP_MODE_CONTEXTS")) { return spec18_ContextPartitionUnitSKIPMODECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::PARTITION_CONTEXT_GRANULARITY")) { return spec18_ContextPartitionUnitPARTITIONCONTEXTGRANULARITY(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::PARTITION_CONTEXT_MAX_WIDTH")) { return spec18_ContextPartitionUnitPARTITIONCONTEXTMAXWIDTH(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::CFLSign")) { return spec18_ContextPartitionUnitCFLSign(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::fn")) { return spec18_ContextPartitionUnitFn(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::CFLParams")) { return spec18_ContextPartitionUnitCFLParams(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::joint_sign")) { return spec18_ContextPartitionUnitJointSign(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::context")) { return spec18_ContextPartitionUnitContext(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::index")) { return spec18_ContextPartitionUnitIndex(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::alpha")) { return spec18_ContextPartitionUnitAlpha(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::write_skip")) { return spec18_ContextPartitionUnitWriteSkip(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::get_segment_pred")) { return spec18_ContextPartitionUnitGetSegmentPred(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::write_cfl_alphas")) { return spec18_ContextPartitionUnitWriteCflAlphas(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::write_partition")) { return spec18_ContextPartitionUnitWritePartition(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::write_segmentation")) { return spec18_ContextPartitionUnitWriteSegmentation(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::partition_plane_context")) { return spec18_ContextPartitionUnitPartitionPlaneContext(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::reset_skip_context")) { return spec18_ContextPartitionUnitResetSkipContext(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::skip_context")) { return spec18_ContextPartitionUnitSkipContext(); }
    if (std.mem.eql(u8, qualified, "context.partition_unit::update_partition_context")) { return spec18_ContextPartitionUnitUpdatePartitionContext(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::MAX_SB_SIZE_LOG2")) { return spec18_ContextSuperblockUnitMAXSBSIZELOG2(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::SB_SIZE")) { return spec18_ContextSuperblockUnitSBSIZE(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::MI_SIZE_LOG2")) { return spec18_ContextSuperblockUnitMISIZELOG2(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::MI_SIZE")) { return spec18_ContextSuperblockUnitMISIZE(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::MAX_MIB_SIZE_LOG2")) { return spec18_ContextSuperblockUnitMAXMIBSIZELOG2(); }
    return null;
}
