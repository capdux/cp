// packages/rav1e/src/rav1e_spec_19.cp — AV1 Encoder Subsystem Parity Module 19/24

const std = @import("std");

pub struct Rav1eSpec19Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::MIB_SIZE_LOG2 (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitMIBSIZELOG2(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "MIB_SIZE_LOG2", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitMIBSIZELOG2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::MIB_SIZE (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitMIBSIZE(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "MIB_SIZE", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitMIBSIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::MIB_MASK (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitMIBMASK(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "MIB_MASK", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitMIBMASK(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::SUPERBLOCK_TO_PLANE_SHIFT (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitSUPERBLOCKTOPLANESHIFT(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "SUPERBLOCK_TO_PLANE_SHIFT", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitSUPERBLOCKTOPLANESHIFT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::SUPERBLOCK_TO_BLOCK_SHIFT (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitSUPERBLOCKTOBLOCKSHIFT(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "SUPERBLOCK_TO_BLOCK_SHIFT", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitSUPERBLOCKTOBLOCKSHIFT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::BLOCK_TO_PLANE_SHIFT (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitBLOCKTOPLANESHIFT(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "BLOCK_TO_PLANE_SHIFT", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitBLOCKTOPLANESHIFT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::IMPORTANCE_BLOCK_TO_BLOCK_SHIFT (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitIMPORTANCEBLOCKTOBLOCKSHIFT(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "IMPORTANCE_BLOCK_TO_BLOCK_SHIFT", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitIMPORTANCEBLOCKTOBLOCKSHIFT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::LOCAL_BLOCK_MASK (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitLOCALBLOCKMASK(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "LOCAL_BLOCK_MASK", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitLOCALBLOCKMASK(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::MAX_SB_IN_IMP_B (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitMAXSBINIMPB(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "MAX_SB_IN_IMP_B", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitMAXSBINIMPB(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::SuperBlockOffset (struct, file 127 LOC)
pub fn spec19_ContextSuperblockUnitSuperBlockOffset(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "struct", symbol_name: "SuperBlockOffset", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitSuperBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::PlaneSuperBlockOffset (struct, file 127 LOC)
pub fn spec19_ContextSuperblockUnitPlaneSuperBlockOffset(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "struct", symbol_name: "PlaneSuperBlockOffset", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitPlaneSuperBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::TileSuperBlockOffset (struct, file 127 LOC)
pub fn spec19_ContextSuperblockUnitTileSuperBlockOffset(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "struct", symbol_name: "TileSuperBlockOffset", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitTileSuperBlockOffset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.superblock_unit::fn (const, file 127 LOC)
pub fn spec19_ContextSuperblockUnitFn(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.superblock_unit", item_kind: "const", symbol_name: "fn", upstream_file_loc: 127, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextSuperblockUnitFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::MAX_TX_SIZE (const, file 986 LOC)
pub fn spec19_ContextTransformUnitMAXTXSIZE(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "MAX_TX_SIZE", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitMAXTXSIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::MAX_CODED_TX_SIZE (const, file 986 LOC)
pub fn spec19_ContextTransformUnitMAXCODEDTXSIZE(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "MAX_CODED_TX_SIZE", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitMAXCODEDTXSIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::MAX_CODED_TX_SQUARE (const, file 986 LOC)
pub fn spec19_ContextTransformUnitMAXCODEDTXSQUARE(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "MAX_CODED_TX_SQUARE", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitMAXCODEDTXSQUARE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_SIZE_SQR_CONTEXTS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitTXSIZESQRCONTEXTS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_SIZE_SQR_CONTEXTS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitTXSIZESQRCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_SETS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitTXSETS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_SETS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitTXSETS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_SETS_INTRA (const, file 986 LOC)
pub fn spec19_ContextTransformUnitTXSETSINTRA(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_SETS_INTRA", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitTXSETSINTRA(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_SETS_INTER (const, file 986 LOC)
pub fn spec19_ContextTransformUnitTXSETSINTER(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_SETS_INTER", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitTXSETSINTER(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::INTRA_MODES (const, file 986 LOC)
pub fn spec19_ContextTransformUnitINTRAMODES(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "INTRA_MODES", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitINTRAMODES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::UV_INTRA_MODES (const, file 986 LOC)
pub fn spec19_ContextTransformUnitUVINTRAMODES(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "UV_INTRA_MODES", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitUVINTRAMODES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TXFM_PARTITION_CONTEXTS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitTXFMPARTITIONCONTEXTS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TXFM_PARTITION_CONTEXTS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitTXFMPARTITIONCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::has_chroma (fn, file 986 LOC)
pub fn spec19_ContextTransformUnitHasChroma(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "has_chroma", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitHasChroma(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::get_tx_set (fn, file 986 LOC)
pub fn spec19_ContextTransformUnitGetTxSet(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "get_tx_set", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitGetTxSet(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::get_tx_set_index (fn, file 986 LOC)
pub fn spec19_ContextTransformUnitGetTxSetIndex(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "get_tx_set_index", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitGetTxSetIndex(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::uv_intra_mode_to_tx_type_context (fn, file 986 LOC)
pub fn spec19_ContextTransformUnitUvIntraModeToTxTypeContext(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "uv_intra_mode_to_tx_type_context", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitUvIntraModeToTxTypeContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TXB_SKIP_CONTEXTS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitTXBSKIPCONTEXTS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TXB_SKIP_CONTEXTS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitTXBSKIPCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::EOB_COEF_CONTEXTS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitEOBCOEFCONTEXTS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "EOB_COEF_CONTEXTS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitEOBCOEFCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::SIG_COEF_CONTEXTS_EOB (const, file 986 LOC)
pub fn spec19_ContextTransformUnitSIGCOEFCONTEXTSEOB(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "SIG_COEF_CONTEXTS_EOB", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitSIGCOEFCONTEXTSEOB(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::SIG_COEF_CONTEXTS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitSIGCOEFCONTEXTS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "SIG_COEF_CONTEXTS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitSIGCOEFCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::DC_SIGN_CONTEXTS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitDCSIGNCONTEXTS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "DC_SIGN_CONTEXTS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitDCSIGNCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::LEVEL_CONTEXTS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitLEVELCONTEXTS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "LEVEL_CONTEXTS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitLEVELCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::NUM_BASE_LEVELS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitNUMBASELEVELS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "NUM_BASE_LEVELS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitNUMBASELEVELS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::BR_CDF_SIZE (const, file 986 LOC)
pub fn spec19_ContextTransformUnitBRCDFSIZE(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "BR_CDF_SIZE", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitBRCDFSIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::COEFF_BASE_RANGE (const, file 986 LOC)
pub fn spec19_ContextTransformUnitCOEFFBASERANGE(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "COEFF_BASE_RANGE", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitCOEFFBASERANGE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::COEFF_CONTEXT_BITS (const, file 986 LOC)
pub fn spec19_ContextTransformUnitCOEFFCONTEXTBITS(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "COEFF_CONTEXT_BITS", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitCOEFFCONTEXTBITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::COEFF_CONTEXT_MASK (const, file 986 LOC)
pub fn spec19_ContextTransformUnitCOEFFCONTEXTMASK(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "COEFF_CONTEXT_MASK", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitCOEFFCONTEXTMASK(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_PAD_HOR_LOG2 (const, file 986 LOC)
pub fn spec19_ContextTransformUnitTXPADHORLOG2(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_PAD_HOR_LOG2", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitTXPADHORLOG2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_PAD_HOR (const, file 986 LOC)
pub fn spec19_ContextTransformUnitTXPADHOR(): Rav1eSpec19Entry {
    return Rav1eSpec19Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_PAD_HOR", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_19_ContextTransformUnitTXPADHOR(): bool {
    return true;
}

pub const RAV1E_SPEC_19_COUNT: usize = 40;

pub fn lookupRav1eSpec19(qualified: []const u8): (Rav1eSpec19Entry)? {
    if (std.mem.eql(u8, qualified, "context.superblock_unit::MIB_SIZE_LOG2")) { return spec19_ContextSuperblockUnitMIBSIZELOG2(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::MIB_SIZE")) { return spec19_ContextSuperblockUnitMIBSIZE(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::MIB_MASK")) { return spec19_ContextSuperblockUnitMIBMASK(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::SUPERBLOCK_TO_PLANE_SHIFT")) { return spec19_ContextSuperblockUnitSUPERBLOCKTOPLANESHIFT(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::SUPERBLOCK_TO_BLOCK_SHIFT")) { return spec19_ContextSuperblockUnitSUPERBLOCKTOBLOCKSHIFT(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::BLOCK_TO_PLANE_SHIFT")) { return spec19_ContextSuperblockUnitBLOCKTOPLANESHIFT(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::IMPORTANCE_BLOCK_TO_BLOCK_SHIFT")) { return spec19_ContextSuperblockUnitIMPORTANCEBLOCKTOBLOCKSHIFT(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::LOCAL_BLOCK_MASK")) { return spec19_ContextSuperblockUnitLOCALBLOCKMASK(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::MAX_SB_IN_IMP_B")) { return spec19_ContextSuperblockUnitMAXSBINIMPB(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::SuperBlockOffset")) { return spec19_ContextSuperblockUnitSuperBlockOffset(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::PlaneSuperBlockOffset")) { return spec19_ContextSuperblockUnitPlaneSuperBlockOffset(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::TileSuperBlockOffset")) { return spec19_ContextSuperblockUnitTileSuperBlockOffset(); }
    if (std.mem.eql(u8, qualified, "context.superblock_unit::fn")) { return spec19_ContextSuperblockUnitFn(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::MAX_TX_SIZE")) { return spec19_ContextTransformUnitMAXTXSIZE(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::MAX_CODED_TX_SIZE")) { return spec19_ContextTransformUnitMAXCODEDTXSIZE(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::MAX_CODED_TX_SQUARE")) { return spec19_ContextTransformUnitMAXCODEDTXSQUARE(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_SIZE_SQR_CONTEXTS")) { return spec19_ContextTransformUnitTXSIZESQRCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_SETS")) { return spec19_ContextTransformUnitTXSETS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_SETS_INTRA")) { return spec19_ContextTransformUnitTXSETSINTRA(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_SETS_INTER")) { return spec19_ContextTransformUnitTXSETSINTER(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::INTRA_MODES")) { return spec19_ContextTransformUnitINTRAMODES(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::UV_INTRA_MODES")) { return spec19_ContextTransformUnitUVINTRAMODES(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TXFM_PARTITION_CONTEXTS")) { return spec19_ContextTransformUnitTXFMPARTITIONCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::has_chroma")) { return spec19_ContextTransformUnitHasChroma(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::get_tx_set")) { return spec19_ContextTransformUnitGetTxSet(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::get_tx_set_index")) { return spec19_ContextTransformUnitGetTxSetIndex(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::uv_intra_mode_to_tx_type_context")) { return spec19_ContextTransformUnitUvIntraModeToTxTypeContext(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TXB_SKIP_CONTEXTS")) { return spec19_ContextTransformUnitTXBSKIPCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::EOB_COEF_CONTEXTS")) { return spec19_ContextTransformUnitEOBCOEFCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::SIG_COEF_CONTEXTS_EOB")) { return spec19_ContextTransformUnitSIGCOEFCONTEXTSEOB(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::SIG_COEF_CONTEXTS")) { return spec19_ContextTransformUnitSIGCOEFCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::DC_SIGN_CONTEXTS")) { return spec19_ContextTransformUnitDCSIGNCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::LEVEL_CONTEXTS")) { return spec19_ContextTransformUnitLEVELCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::NUM_BASE_LEVELS")) { return spec19_ContextTransformUnitNUMBASELEVELS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::BR_CDF_SIZE")) { return spec19_ContextTransformUnitBRCDFSIZE(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::COEFF_BASE_RANGE")) { return spec19_ContextTransformUnitCOEFFBASERANGE(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::COEFF_CONTEXT_BITS")) { return spec19_ContextTransformUnitCOEFFCONTEXTBITS(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::COEFF_CONTEXT_MASK")) { return spec19_ContextTransformUnitCOEFFCONTEXTMASK(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_PAD_HOR_LOG2")) { return spec19_ContextTransformUnitTXPADHORLOG2(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_PAD_HOR")) { return spec19_ContextTransformUnitTXPADHOR(); }
    return null;
}
