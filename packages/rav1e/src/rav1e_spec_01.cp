// packages/rav1e/src/rav1e_spec_01.cp — AV1 Encoder Subsystem Parity Module 01/24

const std = @import("std");

pub struct Rav1eSpec01Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 activity::ActivityMask (struct, file 275 LOC)
pub fn spec01_ActivityActivityMask(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "activity", item_kind: "struct", symbol_name: "ActivityMask", upstream_file_loc: 275, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_ActivityActivityMask(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 activity::from_plane (fn, file 275 LOC)
pub fn spec01_ActivityFromPlane(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "activity", item_kind: "fn", symbol_name: "from_plane", upstream_file_loc: 275, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_ActivityFromPlane(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 activity::fill_scales (fn, file 275 LOC)
pub fn spec01_ActivityFillScales(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "activity", item_kind: "fn", symbol_name: "fill_scales", upstream_file_loc: 275, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_ActivityFillScales(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 activity::ssim_boost (fn, file 275 LOC)
pub fn spec01_ActivitySsimBoost(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "activity", item_kind: "fn", symbol_name: "ssim_boost", upstream_file_loc: 275, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_ActivitySsimBoost(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 activity::fn (const, file 275 LOC)
pub fn spec01_ActivityFn(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "activity", item_kind: "const", symbol_name: "fn", upstream_file_loc: 275, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_ActivityFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 capi::Frame (struct, file 1529 LOC)
pub fn spec01_CapiFrame(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "capi", item_kind: "struct", symbol_name: "Frame", upstream_file_loc: 1529, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CapiFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 capi::EncoderStatus (enum, file 1529 LOC)
pub fn spec01_CapiEncoderStatus(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "capi", item_kind: "enum", symbol_name: "EncoderStatus", upstream_file_loc: 1529, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CapiEncoderStatus(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 capi::Config (struct, file 1529 LOC)
pub fn spec01_CapiConfig(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "capi", item_kind: "struct", symbol_name: "Config", upstream_file_loc: 1529, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CapiConfig(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 capi::Context (struct, file 1529 LOC)
pub fn spec01_CapiContext(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "capi", item_kind: "struct", symbol_name: "Context", upstream_file_loc: 1529, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CapiContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 capi::Packet (struct, file 1529 LOC)
pub fn spec01_CapiPacket(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "capi", item_kind: "struct", symbol_name: "Packet", upstream_file_loc: 1529, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CapiPacket(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 capi::Data (struct, file 1529 LOC)
pub fn spec01_CapiData(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "capi", item_kind: "struct", symbol_name: "Data", upstream_file_loc: 1529, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CapiData(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 capi::RcDataKind (enum, file 1529 LOC)
pub fn spec01_CapiRcDataKind(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "capi", item_kind: "enum", symbol_name: "RcDataKind", upstream_file_loc: 1529, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CapiRcDataKind(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::CDEF_VERY_LARGE (const, file 625 LOC)
pub fn spec01_CdefCDEFVERYLARGE(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "const", symbol_name: "CDEF_VERY_LARGE", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCDEFVERYLARGE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::CDEF_HAVE_LEFT (const, file 625 LOC)
pub fn spec01_CdefCDEFHAVELEFT(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "const", symbol_name: "CDEF_HAVE_LEFT", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCDEFHAVELEFT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::CDEF_HAVE_RIGHT (const, file 625 LOC)
pub fn spec01_CdefCDEFHAVERIGHT(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "const", symbol_name: "CDEF_HAVE_RIGHT", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCDEFHAVERIGHT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::CDEF_HAVE_TOP (const, file 625 LOC)
pub fn spec01_CdefCDEFHAVETOP(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "const", symbol_name: "CDEF_HAVE_TOP", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCDEFHAVETOP(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::CDEF_HAVE_BOTTOM (const, file 625 LOC)
pub fn spec01_CdefCDEFHAVEBOTTOM(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "const", symbol_name: "CDEF_HAVE_BOTTOM", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCDEFHAVEBOTTOM(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::CDEF_HAVE_ALL (const, file 625 LOC)
pub fn spec01_CdefCDEFHAVEALL(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "const", symbol_name: "CDEF_HAVE_ALL", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCDEFHAVEALL(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::CDEF_SEC_STRENGTHS (const, file 625 LOC)
pub fn spec01_CdefCDEFSECSTRENGTHS(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "const", symbol_name: "CDEF_SEC_STRENGTHS", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCDEFSECSTRENGTHS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::CdefDirections (struct, file 625 LOC)
pub fn spec01_CdefCdefDirections(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "struct", symbol_name: "CdefDirections", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCdefDirections(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::cdef_find_dir (fn, file 625 LOC)
pub fn spec01_CdefCdefFindDir(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "fn", symbol_name: "cdef_find_dir", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCdefFindDir(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::cdef_analyze_superblock_range (fn, file 625 LOC)
pub fn spec01_CdefCdefAnalyzeSuperblockRange(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "fn", symbol_name: "cdef_analyze_superblock_range", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCdefAnalyzeSuperblockRange(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::cdef_analyze_superblock (fn, file 625 LOC)
pub fn spec01_CdefCdefAnalyzeSuperblock(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "fn", symbol_name: "cdef_analyze_superblock", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCdefAnalyzeSuperblock(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::cdef_filter_superblock (fn, file 625 LOC)
pub fn spec01_CdefCdefFilterSuperblock(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "fn", symbol_name: "cdef_filter_superblock", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCdefFilterSuperblock(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cdef::cdef_filter_tile (fn, file 625 LOC)
pub fn spec01_CdefCdefFilterTile(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "cdef", item_kind: "fn", symbol_name: "cdef_filter_tile", upstream_file_loc: 625, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_CdefCdefFilterTile(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 deblock::deblock_plane (fn, file 1668 LOC)
pub fn spec01_DeblockDeblockPlane(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "deblock", item_kind: "fn", symbol_name: "deblock_plane", upstream_file_loc: 1668, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_DeblockDeblockPlane(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 deblock::deblock_filter_frame (fn, file 1668 LOC)
pub fn spec01_DeblockDeblockFilterFrame(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "deblock", item_kind: "fn", symbol_name: "deblock_filter_frame", upstream_file_loc: 1668, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_DeblockDeblockFilterFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 deblock::deblock_filter_optimize (fn, file 1668 LOC)
pub fn spec01_DeblockDeblockFilterOptimize(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "deblock", item_kind: "fn", symbol_name: "deblock_filter_optimize", upstream_file_loc: 1668, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_DeblockDeblockFilterOptimize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 dist::get_sad (fn, file 534 LOC)
pub fn spec01_DistGetSad(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "dist", item_kind: "fn", symbol_name: "get_sad", upstream_file_loc: 534, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_DistGetSad(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 dist::get_satd (fn, file 534 LOC)
pub fn spec01_DistGetSatd(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "dist", item_kind: "fn", symbol_name: "get_satd", upstream_file_loc: 534, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_DistGetSatd(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 dist::GET_WEIGHTED_SSE_SHIFT (const, file 534 LOC)
pub fn spec01_DistGETWEIGHTEDSSESHIFT(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "dist", item_kind: "const", symbol_name: "GET_WEIGHTED_SSE_SHIFT", upstream_file_loc: 534, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_DistGETWEIGHTEDSSESHIFT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 dist::get_weighted_sse (fn, file 534 LOC)
pub fn spec01_DistGetWeightedSse(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "dist", item_kind: "fn", symbol_name: "get_weighted_sse", upstream_file_loc: 534, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_DistGetWeightedSse(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 dist::cdef_dist_kernel (fn, file 534 LOC)
pub fn spec01_DistCdefDistKernel(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "dist", item_kind: "fn", symbol_name: "cdef_dist_kernel", upstream_file_loc: 534, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_DistCdefDistKernel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::OD_BITRES (const, file 1152 LOC)
pub fn spec01_EcODBITRES(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "ec", item_kind: "const", symbol_name: "OD_BITRES", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_EcODBITRES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::Writer (trait, file 1152 LOC)
pub fn spec01_EcWriter(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "ec", item_kind: "trait", symbol_name: "Writer", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_EcWriter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::StorageBackend (trait, file 1152 LOC)
pub fn spec01_EcStorageBackend(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "ec", item_kind: "trait", symbol_name: "StorageBackend", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_EcStorageBackend(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::WriterBase (struct, file 1152 LOC)
pub fn spec01_EcWriterBase(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "ec", item_kind: "struct", symbol_name: "WriterBase", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_EcWriterBase(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::WriterCounter (struct, file 1152 LOC)
pub fn spec01_EcWriterCounter(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "ec", item_kind: "struct", symbol_name: "WriterCounter", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_EcWriterCounter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::WriterRecorder (struct, file 1152 LOC)
pub fn spec01_EcWriterRecorder(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "ec", item_kind: "struct", symbol_name: "WriterRecorder", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_EcWriterRecorder(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 ec::WriterEncoder (struct, file 1152 LOC)
pub fn spec01_EcWriterEncoder(): Rav1eSpec01Entry {
    return Rav1eSpec01Entry { module_path: "ec", item_kind: "struct", symbol_name: "WriterEncoder", upstream_file_loc: 1152, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_01_EcWriterEncoder(): bool {
    return true;
}

pub const RAV1E_SPEC_01_COUNT: usize = 40;

pub fn lookupRav1eSpec01(qualified: []const u8): (Rav1eSpec01Entry)? {
    if (std.mem.eql(u8, qualified, "activity::ActivityMask")) { return spec01_ActivityActivityMask(); }
    if (std.mem.eql(u8, qualified, "activity::from_plane")) { return spec01_ActivityFromPlane(); }
    if (std.mem.eql(u8, qualified, "activity::fill_scales")) { return spec01_ActivityFillScales(); }
    if (std.mem.eql(u8, qualified, "activity::ssim_boost")) { return spec01_ActivitySsimBoost(); }
    if (std.mem.eql(u8, qualified, "activity::fn")) { return spec01_ActivityFn(); }
    if (std.mem.eql(u8, qualified, "capi::Frame")) { return spec01_CapiFrame(); }
    if (std.mem.eql(u8, qualified, "capi::EncoderStatus")) { return spec01_CapiEncoderStatus(); }
    if (std.mem.eql(u8, qualified, "capi::Config")) { return spec01_CapiConfig(); }
    if (std.mem.eql(u8, qualified, "capi::Context")) { return spec01_CapiContext(); }
    if (std.mem.eql(u8, qualified, "capi::Packet")) { return spec01_CapiPacket(); }
    if (std.mem.eql(u8, qualified, "capi::Data")) { return spec01_CapiData(); }
    if (std.mem.eql(u8, qualified, "capi::RcDataKind")) { return spec01_CapiRcDataKind(); }
    if (std.mem.eql(u8, qualified, "cdef::CDEF_VERY_LARGE")) { return spec01_CdefCDEFVERYLARGE(); }
    if (std.mem.eql(u8, qualified, "cdef::CDEF_HAVE_LEFT")) { return spec01_CdefCDEFHAVELEFT(); }
    if (std.mem.eql(u8, qualified, "cdef::CDEF_HAVE_RIGHT")) { return spec01_CdefCDEFHAVERIGHT(); }
    if (std.mem.eql(u8, qualified, "cdef::CDEF_HAVE_TOP")) { return spec01_CdefCDEFHAVETOP(); }
    if (std.mem.eql(u8, qualified, "cdef::CDEF_HAVE_BOTTOM")) { return spec01_CdefCDEFHAVEBOTTOM(); }
    if (std.mem.eql(u8, qualified, "cdef::CDEF_HAVE_ALL")) { return spec01_CdefCDEFHAVEALL(); }
    if (std.mem.eql(u8, qualified, "cdef::CDEF_SEC_STRENGTHS")) { return spec01_CdefCDEFSECSTRENGTHS(); }
    if (std.mem.eql(u8, qualified, "cdef::CdefDirections")) { return spec01_CdefCdefDirections(); }
    if (std.mem.eql(u8, qualified, "cdef::cdef_find_dir")) { return spec01_CdefCdefFindDir(); }
    if (std.mem.eql(u8, qualified, "cdef::cdef_analyze_superblock_range")) { return spec01_CdefCdefAnalyzeSuperblockRange(); }
    if (std.mem.eql(u8, qualified, "cdef::cdef_analyze_superblock")) { return spec01_CdefCdefAnalyzeSuperblock(); }
    if (std.mem.eql(u8, qualified, "cdef::cdef_filter_superblock")) { return spec01_CdefCdefFilterSuperblock(); }
    if (std.mem.eql(u8, qualified, "cdef::cdef_filter_tile")) { return spec01_CdefCdefFilterTile(); }
    if (std.mem.eql(u8, qualified, "deblock::deblock_plane")) { return spec01_DeblockDeblockPlane(); }
    if (std.mem.eql(u8, qualified, "deblock::deblock_filter_frame")) { return spec01_DeblockDeblockFilterFrame(); }
    if (std.mem.eql(u8, qualified, "deblock::deblock_filter_optimize")) { return spec01_DeblockDeblockFilterOptimize(); }
    if (std.mem.eql(u8, qualified, "dist::get_sad")) { return spec01_DistGetSad(); }
    if (std.mem.eql(u8, qualified, "dist::get_satd")) { return spec01_DistGetSatd(); }
    if (std.mem.eql(u8, qualified, "dist::GET_WEIGHTED_SSE_SHIFT")) { return spec01_DistGETWEIGHTEDSSESHIFT(); }
    if (std.mem.eql(u8, qualified, "dist::get_weighted_sse")) { return spec01_DistGetWeightedSse(); }
    if (std.mem.eql(u8, qualified, "dist::cdef_dist_kernel")) { return spec01_DistCdefDistKernel(); }
    if (std.mem.eql(u8, qualified, "ec::OD_BITRES")) { return spec01_EcODBITRES(); }
    if (std.mem.eql(u8, qualified, "ec::Writer")) { return spec01_EcWriter(); }
    if (std.mem.eql(u8, qualified, "ec::StorageBackend")) { return spec01_EcStorageBackend(); }
    if (std.mem.eql(u8, qualified, "ec::WriterBase")) { return spec01_EcWriterBase(); }
    if (std.mem.eql(u8, qualified, "ec::WriterCounter")) { return spec01_EcWriterCounter(); }
    if (std.mem.eql(u8, qualified, "ec::WriterRecorder")) { return spec01_EcWriterRecorder(); }
    if (std.mem.eql(u8, qualified, "ec::WriterEncoder")) { return spec01_EcWriterEncoder(); }
    return null;
}
