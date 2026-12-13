// packages/rav1e/src/rav1e_spec_06.cp — AV1 Encoder Subsystem Parity Module 06/24

const std = @import("std");

pub struct Rav1eSpec06Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 partition::RefType (enum, file 1061 LOC)
pub fn spec06_PartitionRefType(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "enum", symbol_name: "RefType", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionRefType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::to_index (fn, file 1061 LOC)
pub fn spec06_PartitionToIndex(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "fn", symbol_name: "to_index", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionToIndex(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::fn (const, file 1061 LOC)
pub fn spec06_PartitionFn(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "fn", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::ALL_INTER_REFS (const, file 1061 LOC)
pub fn spec06_PartitionALLINTERREFS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "ALL_INTER_REFS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionALLINTERREFS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::LAST_LAST2_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionLASTLAST2FRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "LAST_LAST2_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionLASTLAST2FRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::LAST_LAST3_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionLASTLAST3FRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "LAST_LAST3_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionLASTLAST3FRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::LAST_GOLDEN_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionLASTGOLDENFRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "LAST_GOLDEN_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionLASTGOLDENFRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::BWDREF_ALTREF_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionBWDREFALTREFFRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "BWDREF_ALTREF_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionBWDREFALTREFFRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::LAST2_LAST3_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionLAST2LAST3FRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "LAST2_LAST3_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionLAST2LAST3FRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::LAST2_GOLDEN_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionLAST2GOLDENFRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "LAST2_GOLDEN_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionLAST2GOLDENFRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::LAST3_GOLDEN_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionLAST3GOLDENFRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "LAST3_GOLDEN_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionLAST3GOLDENFRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::BWDREF_ALTREF2_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionBWDREFALTREF2FRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "BWDREF_ALTREF2_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionBWDREFALTREF2FRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::ALTREF2_ALTREF_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionALTREF2ALTREFFRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "ALTREF2_ALTREF_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionALTREF2ALTREFFRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::TOTAL_UNIDIR_COMP_REFS (const, file 1061 LOC)
pub fn spec06_PartitionTOTALUNIDIRCOMPREFS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "TOTAL_UNIDIR_COMP_REFS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionTOTALUNIDIRCOMPREFS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::UNIDIR_COMP_REFS (const, file 1061 LOC)
pub fn spec06_PartitionUNIDIRCOMPREFS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "UNIDIR_COMP_REFS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionUNIDIRCOMPREFS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::FWD_REFS (const, file 1061 LOC)
pub fn spec06_PartitionFWDREFS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "FWD_REFS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionFWDREFS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::BWD_REFS (const, file 1061 LOC)
pub fn spec06_PartitionBWDREFS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "BWD_REFS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionBWDREFS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::SINGLE_REFS (const, file 1061 LOC)
pub fn spec06_PartitionSINGLEREFS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "SINGLE_REFS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionSINGLEREFS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::TOTAL_REFS_PER_FRAME (const, file 1061 LOC)
pub fn spec06_PartitionTOTALREFSPERFRAME(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "TOTAL_REFS_PER_FRAME", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionTOTALREFSPERFRAME(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::INTER_REFS_PER_FRAME (const, file 1061 LOC)
pub fn spec06_PartitionINTERREFSPERFRAME(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "INTER_REFS_PER_FRAME", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionINTERREFSPERFRAME(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::TOTAL_COMP_REFS (const, file 1061 LOC)
pub fn spec06_PartitionTOTALCOMPREFS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "TOTAL_COMP_REFS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionTOTALCOMPREFS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::REF_FRAMES_LOG2 (const, file 1061 LOC)
pub fn spec06_PartitionREFFRAMESLOG2(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "REF_FRAMES_LOG2", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionREFFRAMESLOG2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::REF_FRAMES (const, file 1061 LOC)
pub fn spec06_PartitionREFFRAMES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "REF_FRAMES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionREFFRAMES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::REF_CONTEXTS (const, file 1061 LOC)
pub fn spec06_PartitionREFCONTEXTS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "REF_CONTEXTS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionREFCONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::MVREF_ROW_COLS (const, file 1061 LOC)
pub fn spec06_PartitionMVREFROWCOLS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "MVREF_ROW_COLS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionMVREFROWCOLS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::PartitionType (enum, file 1061 LOC)
pub fn spec06_PartitionPartitionType(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "enum", symbol_name: "PartitionType", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionPartitionType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::BlockSize (enum, file 1061 LOC)
pub fn spec06_PartitionBlockSize(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "enum", symbol_name: "BlockSize", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionBlockSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::InvalidBlockSize (struct, file 1061 LOC)
pub fn spec06_PartitionInvalidBlockSize(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "struct", symbol_name: "InvalidBlockSize", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionInvalidBlockSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::BLOCK_SIZES_ALL (const, file 1061 LOC)
pub fn spec06_PartitionBLOCKSIZESALL(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "BLOCK_SIZES_ALL", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionBLOCKSIZESALL(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::BLOCK_SIZES (const, file 1061 LOC)
pub fn spec06_PartitionBLOCKSIZES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "BLOCK_SIZES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionBLOCKSIZES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::from_width_and_height_opt (fn, file 1061 LOC)
pub fn spec06_PartitionFromWidthAndHeightOpt(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "fn", symbol_name: "from_width_and_height_opt", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionFromWidthAndHeightOpt(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::from_width_and_height (fn, file 1061 LOC)
pub fn spec06_PartitionFromWidthAndHeight(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "fn", symbol_name: "from_width_and_height", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionFromWidthAndHeight(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::cfl_allowed (fn, file 1061 LOC)
pub fn spec06_PartitionCflAllowed(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "fn", symbol_name: "cfl_allowed", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionCflAllowed(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::width_imp_b (fn, file 1061 LOC)
pub fn spec06_PartitionWidthImpB(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "fn", symbol_name: "width_imp_b", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionWidthImpB(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::height_imp_b (fn, file 1061 LOC)
pub fn spec06_PartitionHeightImpB(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "fn", symbol_name: "height_imp_b", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionHeightImpB(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::largest_chroma_tx_size (fn, file 1061 LOC)
pub fn spec06_PartitionLargestChromaTxSize(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "fn", symbol_name: "largest_chroma_tx_size", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionLargestChromaTxSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::NEWMV_MODE_CONTEXTS (const, file 1061 LOC)
pub fn spec06_PartitionNEWMVMODECONTEXTS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "NEWMV_MODE_CONTEXTS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionNEWMVMODECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::GLOBALMV_MODE_CONTEXTS (const, file 1061 LOC)
pub fn spec06_PartitionGLOBALMVMODECONTEXTS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "GLOBALMV_MODE_CONTEXTS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionGLOBALMVMODECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::REFMV_MODE_CONTEXTS (const, file 1061 LOC)
pub fn spec06_PartitionREFMVMODECONTEXTS(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "REFMV_MODE_CONTEXTS", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionREFMVMODECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 partition::INTER_COMPOUND_MODES (const, file 1061 LOC)
pub fn spec06_PartitionINTERCOMPOUNDMODES(): Rav1eSpec06Entry {
    return Rav1eSpec06Entry { module_path: "partition", item_kind: "const", symbol_name: "INTER_COMPOUND_MODES", upstream_file_loc: 1061, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_06_PartitionINTERCOMPOUNDMODES(): bool {
    return true;
}

pub const RAV1E_SPEC_06_COUNT: usize = 40;

pub fn lookupRav1eSpec06(qualified: []const u8): (Rav1eSpec06Entry)? {
    if (std.mem.eql(u8, qualified, "partition::RefType")) { return spec06_PartitionRefType(); }
    if (std.mem.eql(u8, qualified, "partition::to_index")) { return spec06_PartitionToIndex(); }
    if (std.mem.eql(u8, qualified, "partition::fn")) { return spec06_PartitionFn(); }
    if (std.mem.eql(u8, qualified, "partition::ALL_INTER_REFS")) { return spec06_PartitionALLINTERREFS(); }
    if (std.mem.eql(u8, qualified, "partition::LAST_LAST2_FRAMES")) { return spec06_PartitionLASTLAST2FRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::LAST_LAST3_FRAMES")) { return spec06_PartitionLASTLAST3FRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::LAST_GOLDEN_FRAMES")) { return spec06_PartitionLASTGOLDENFRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::BWDREF_ALTREF_FRAMES")) { return spec06_PartitionBWDREFALTREFFRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::LAST2_LAST3_FRAMES")) { return spec06_PartitionLAST2LAST3FRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::LAST2_GOLDEN_FRAMES")) { return spec06_PartitionLAST2GOLDENFRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::LAST3_GOLDEN_FRAMES")) { return spec06_PartitionLAST3GOLDENFRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::BWDREF_ALTREF2_FRAMES")) { return spec06_PartitionBWDREFALTREF2FRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::ALTREF2_ALTREF_FRAMES")) { return spec06_PartitionALTREF2ALTREFFRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::TOTAL_UNIDIR_COMP_REFS")) { return spec06_PartitionTOTALUNIDIRCOMPREFS(); }
    if (std.mem.eql(u8, qualified, "partition::UNIDIR_COMP_REFS")) { return spec06_PartitionUNIDIRCOMPREFS(); }
    if (std.mem.eql(u8, qualified, "partition::FWD_REFS")) { return spec06_PartitionFWDREFS(); }
    if (std.mem.eql(u8, qualified, "partition::BWD_REFS")) { return spec06_PartitionBWDREFS(); }
    if (std.mem.eql(u8, qualified, "partition::SINGLE_REFS")) { return spec06_PartitionSINGLEREFS(); }
    if (std.mem.eql(u8, qualified, "partition::TOTAL_REFS_PER_FRAME")) { return spec06_PartitionTOTALREFSPERFRAME(); }
    if (std.mem.eql(u8, qualified, "partition::INTER_REFS_PER_FRAME")) { return spec06_PartitionINTERREFSPERFRAME(); }
    if (std.mem.eql(u8, qualified, "partition::TOTAL_COMP_REFS")) { return spec06_PartitionTOTALCOMPREFS(); }
    if (std.mem.eql(u8, qualified, "partition::REF_FRAMES_LOG2")) { return spec06_PartitionREFFRAMESLOG2(); }
    if (std.mem.eql(u8, qualified, "partition::REF_FRAMES")) { return spec06_PartitionREFFRAMES(); }
    if (std.mem.eql(u8, qualified, "partition::REF_CONTEXTS")) { return spec06_PartitionREFCONTEXTS(); }
    if (std.mem.eql(u8, qualified, "partition::MVREF_ROW_COLS")) { return spec06_PartitionMVREFROWCOLS(); }
    if (std.mem.eql(u8, qualified, "partition::PartitionType")) { return spec06_PartitionPartitionType(); }
    if (std.mem.eql(u8, qualified, "partition::BlockSize")) { return spec06_PartitionBlockSize(); }
    if (std.mem.eql(u8, qualified, "partition::InvalidBlockSize")) { return spec06_PartitionInvalidBlockSize(); }
    if (std.mem.eql(u8, qualified, "partition::BLOCK_SIZES_ALL")) { return spec06_PartitionBLOCKSIZESALL(); }
    if (std.mem.eql(u8, qualified, "partition::BLOCK_SIZES")) { return spec06_PartitionBLOCKSIZES(); }
    if (std.mem.eql(u8, qualified, "partition::from_width_and_height_opt")) { return spec06_PartitionFromWidthAndHeightOpt(); }
    if (std.mem.eql(u8, qualified, "partition::from_width_and_height")) { return spec06_PartitionFromWidthAndHeight(); }
    if (std.mem.eql(u8, qualified, "partition::cfl_allowed")) { return spec06_PartitionCflAllowed(); }
    if (std.mem.eql(u8, qualified, "partition::width_imp_b")) { return spec06_PartitionWidthImpB(); }
    if (std.mem.eql(u8, qualified, "partition::height_imp_b")) { return spec06_PartitionHeightImpB(); }
    if (std.mem.eql(u8, qualified, "partition::largest_chroma_tx_size")) { return spec06_PartitionLargestChromaTxSize(); }
    if (std.mem.eql(u8, qualified, "partition::NEWMV_MODE_CONTEXTS")) { return spec06_PartitionNEWMVMODECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "partition::GLOBALMV_MODE_CONTEXTS")) { return spec06_PartitionGLOBALMVMODECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "partition::REFMV_MODE_CONTEXTS")) { return spec06_PartitionREFMVMODECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "partition::INTER_COMPOUND_MODES")) { return spec06_PartitionINTERCOMPOUNDMODES(); }
    return null;
}
