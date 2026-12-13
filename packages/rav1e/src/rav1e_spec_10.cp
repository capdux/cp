// packages/rav1e/src/rav1e_spec_10.cp — AV1 Encoder Subsystem Parity Module 10/24

const std = @import("std");

pub struct Rav1eSpec10Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 rdo_tables::RDO_MAX_BIN (const, file 1083 LOC)
pub fn spec10_RdoTablesRDOMAXBIN(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "rdo_tables", item_kind: "const", symbol_name: "RDO_MAX_BIN", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_RdoTablesRDOMAXBIN(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo_tables::RATE_EST_MAX_BIN (const, file 1083 LOC)
pub fn spec10_RdoTablesRATEESTMAXBIN(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "rdo_tables", item_kind: "const", symbol_name: "RATE_EST_MAX_BIN", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_RdoTablesRATEESTMAXBIN(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo_tables::RDO_QUANT_BINS (const, file 1083 LOC)
pub fn spec10_RdoTablesRDOQUANTBINS(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "rdo_tables", item_kind: "const", symbol_name: "RDO_QUANT_BINS", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_RdoTablesRDOQUANTBINS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo_tables::RDO_QUANT_DIV (const, file 1083 LOC)
pub fn spec10_RdoTablesRDOQUANTDIV(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "rdo_tables", item_kind: "const", symbol_name: "RDO_QUANT_DIV", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_RdoTablesRDOQUANTDIV(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo_tables::RDO_BIN_SIZE (const, file 1083 LOC)
pub fn spec10_RdoTablesRDOBINSIZE(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "rdo_tables", item_kind: "const", symbol_name: "RDO_BIN_SIZE", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_RdoTablesRDOBINSIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 rdo_tables::RATE_EST_BIN_SIZE (const, file 1083 LOC)
pub fn spec10_RdoTablesRATEESTBINSIZE(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "rdo_tables", item_kind: "const", symbol_name: "RATE_EST_BIN_SIZE", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_RdoTablesRATEESTBINSIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 recon_intra::get_has_tr_table (fn, file 450 LOC)
pub fn spec10_ReconIntraGetHasTrTable(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "recon_intra", item_kind: "fn", symbol_name: "get_has_tr_table", upstream_file_loc: 450, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ReconIntraGetHasTrTable(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 recon_intra::has_top_right (fn, file 450 LOC)
pub fn spec10_ReconIntraHasTopRight(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "recon_intra", item_kind: "fn", symbol_name: "has_top_right", upstream_file_loc: 450, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ReconIntraHasTopRight(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 recon_intra::get_has_bl_table (fn, file 450 LOC)
pub fn spec10_ReconIntraGetHasBlTable(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "recon_intra", item_kind: "fn", symbol_name: "get_has_bl_table", upstream_file_loc: 450, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ReconIntraGetHasBlTable(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 recon_intra::has_bottom_left (fn, file 450 LOC)
pub fn spec10_ReconIntraHasBottomLeft(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "recon_intra", item_kind: "fn", symbol_name: "has_bottom_left", upstream_file_loc: 450, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ReconIntraHasBottomLeft(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 scan_order::SCAN_ORDER (struct, file 1321 LOC)
pub fn spec10_ScanOrderSCANORDER(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "scan_order", item_kind: "struct", symbol_name: "SCAN_ORDER", upstream_file_loc: 1321, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ScanOrderSCANORDER(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 segmentation::MAX_SEGMENTS (const, file 196 LOC)
pub fn spec10_SegmentationMAXSEGMENTS(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "segmentation", item_kind: "const", symbol_name: "MAX_SEGMENTS", upstream_file_loc: 196, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_SegmentationMAXSEGMENTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 segmentation::segmentation_optimize (fn, file 196 LOC)
pub fn spec10_SegmentationSegmentationOptimize(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "segmentation", item_kind: "fn", symbol_name: "segmentation_optimize", upstream_file_loc: 196, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_SegmentationSegmentationOptimize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 segmentation::select_segment (fn, file 196 LOC)
pub fn spec10_SegmentationSelectSegment(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "segmentation", item_kind: "fn", symbol_name: "select_segment", upstream_file_loc: 196, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_SegmentationSelectSegment(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 stats::EncoderStats (struct, file 87 LOC)
pub fn spec10_StatsEncoderStats(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "stats", item_kind: "struct", symbol_name: "EncoderStats", upstream_file_loc: 87, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_StatsEncoderStats(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::ChromaSamplePosition (enum, file 270 LOC)
pub fn spec10_ApiColorChromaSamplePosition(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "enum", symbol_name: "ChromaSamplePosition", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorChromaSamplePosition(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::ColorPrimaries (enum, file 270 LOC)
pub fn spec10_ApiColorColorPrimaries(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "enum", symbol_name: "ColorPrimaries", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorColorPrimaries(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::TransferCharacteristics (enum, file 270 LOC)
pub fn spec10_ApiColorTransferCharacteristics(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "enum", symbol_name: "TransferCharacteristics", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorTransferCharacteristics(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::MatrixCoefficients (enum, file 270 LOC)
pub fn spec10_ApiColorMatrixCoefficients(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "enum", symbol_name: "MatrixCoefficients", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorMatrixCoefficients(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::ColorDescription (struct, file 270 LOC)
pub fn spec10_ApiColorColorDescription(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "struct", symbol_name: "ColorDescription", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorColorDescription(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::is_srgb_triple (fn, file 270 LOC)
pub fn spec10_ApiColorIsSrgbTriple(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "fn", symbol_name: "is_srgb_triple", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorIsSrgbTriple(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::PixelRange (enum, file 270 LOC)
pub fn spec10_ApiColorPixelRange(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "enum", symbol_name: "PixelRange", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorPixelRange(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::ContentLight (struct, file 270 LOC)
pub fn spec10_ApiColorContentLight(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "struct", symbol_name: "ContentLight", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorContentLight(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::ChromaticityPoint (struct, file 270 LOC)
pub fn spec10_ApiColorChromaticityPoint(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "struct", symbol_name: "ChromaticityPoint", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorChromaticityPoint(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.color::MasteringDisplay (struct, file 270 LOC)
pub fn spec10_ApiColorMasteringDisplay(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.color", item_kind: "struct", symbol_name: "MasteringDisplay", upstream_file_loc: 270, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiColorMasteringDisplay(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::Context (struct, file 471 LOC)
pub fn spec10_ApiContextContext(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "struct", symbol_name: "Context", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::new_frame (fn, file 471 LOC)
pub fn spec10_ApiContextNewFrame(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "new_frame", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextNewFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::send_frame (fn, file 471 LOC)
pub fn spec10_ApiContextSendFrame(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "send_frame", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextSendFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::twopass_out (fn, file 471 LOC)
pub fn spec10_ApiContextTwopassOut(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "twopass_out", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextTwopassOut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::twopass_bytes_needed (fn, file 471 LOC)
pub fn spec10_ApiContextTwopassBytesNeeded(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "twopass_bytes_needed", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextTwopassBytesNeeded(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::twopass_in (fn, file 471 LOC)
pub fn spec10_ApiContextTwopassIn(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "twopass_in", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextTwopassIn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::receive_packet (fn, file 471 LOC)
pub fn spec10_ApiContextReceivePacket(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "receive_packet", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextReceivePacket(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::flush (fn, file 471 LOC)
pub fn spec10_ApiContextFlush(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "flush", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextFlush(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::container_sequence_header (fn, file 471 LOC)
pub fn spec10_ApiContextContainerSequenceHeader(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "container_sequence_header", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextContainerSequenceHeader(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::RcData (enum, file 471 LOC)
pub fn spec10_ApiContextRcData(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "enum", symbol_name: "RcData", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextRcData(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::rc_summary_size (fn, file 471 LOC)
pub fn spec10_ApiContextRcSummarySize(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "rc_summary_size", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextRcSummarySize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::rc_receive_pass_data (fn, file 471 LOC)
pub fn spec10_ApiContextRcReceivePassData(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "rc_receive_pass_data", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextRcReceivePassData(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::rc_second_pass_data_required (fn, file 471 LOC)
pub fn spec10_ApiContextRcSecondPassDataRequired(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "rc_second_pass_data_required", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextRcSecondPassDataRequired(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.context::rc_send_pass_data (fn, file 471 LOC)
pub fn spec10_ApiContextRcSendPassData(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.context", item_kind: "fn", symbol_name: "rc_send_pass_data", upstream_file_loc: 471, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiContextRcSendPassData(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.internal::InterConfig (struct, file 1735 LOC)
pub fn spec10_ApiInternalInterConfig(): Rav1eSpec10Entry {
    return Rav1eSpec10Entry { module_path: "api.internal", item_kind: "struct", symbol_name: "InterConfig", upstream_file_loc: 1735, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_10_ApiInternalInterConfig(): bool {
    return true;
}

pub const RAV1E_SPEC_10_COUNT: usize = 40;

pub fn lookupRav1eSpec10(qualified: []const u8): (Rav1eSpec10Entry)? {
    if (std.mem.eql(u8, qualified, "rdo_tables::RDO_MAX_BIN")) { return spec10_RdoTablesRDOMAXBIN(); }
    if (std.mem.eql(u8, qualified, "rdo_tables::RATE_EST_MAX_BIN")) { return spec10_RdoTablesRATEESTMAXBIN(); }
    if (std.mem.eql(u8, qualified, "rdo_tables::RDO_QUANT_BINS")) { return spec10_RdoTablesRDOQUANTBINS(); }
    if (std.mem.eql(u8, qualified, "rdo_tables::RDO_QUANT_DIV")) { return spec10_RdoTablesRDOQUANTDIV(); }
    if (std.mem.eql(u8, qualified, "rdo_tables::RDO_BIN_SIZE")) { return spec10_RdoTablesRDOBINSIZE(); }
    if (std.mem.eql(u8, qualified, "rdo_tables::RATE_EST_BIN_SIZE")) { return spec10_RdoTablesRATEESTBINSIZE(); }
    if (std.mem.eql(u8, qualified, "recon_intra::get_has_tr_table")) { return spec10_ReconIntraGetHasTrTable(); }
    if (std.mem.eql(u8, qualified, "recon_intra::has_top_right")) { return spec10_ReconIntraHasTopRight(); }
    if (std.mem.eql(u8, qualified, "recon_intra::get_has_bl_table")) { return spec10_ReconIntraGetHasBlTable(); }
    if (std.mem.eql(u8, qualified, "recon_intra::has_bottom_left")) { return spec10_ReconIntraHasBottomLeft(); }
    if (std.mem.eql(u8, qualified, "scan_order::SCAN_ORDER")) { return spec10_ScanOrderSCANORDER(); }
    if (std.mem.eql(u8, qualified, "segmentation::MAX_SEGMENTS")) { return spec10_SegmentationMAXSEGMENTS(); }
    if (std.mem.eql(u8, qualified, "segmentation::segmentation_optimize")) { return spec10_SegmentationSegmentationOptimize(); }
    if (std.mem.eql(u8, qualified, "segmentation::select_segment")) { return spec10_SegmentationSelectSegment(); }
    if (std.mem.eql(u8, qualified, "stats::EncoderStats")) { return spec10_StatsEncoderStats(); }
    if (std.mem.eql(u8, qualified, "api.color::ChromaSamplePosition")) { return spec10_ApiColorChromaSamplePosition(); }
    if (std.mem.eql(u8, qualified, "api.color::ColorPrimaries")) { return spec10_ApiColorColorPrimaries(); }
    if (std.mem.eql(u8, qualified, "api.color::TransferCharacteristics")) { return spec10_ApiColorTransferCharacteristics(); }
    if (std.mem.eql(u8, qualified, "api.color::MatrixCoefficients")) { return spec10_ApiColorMatrixCoefficients(); }
    if (std.mem.eql(u8, qualified, "api.color::ColorDescription")) { return spec10_ApiColorColorDescription(); }
    if (std.mem.eql(u8, qualified, "api.color::is_srgb_triple")) { return spec10_ApiColorIsSrgbTriple(); }
    if (std.mem.eql(u8, qualified, "api.color::PixelRange")) { return spec10_ApiColorPixelRange(); }
    if (std.mem.eql(u8, qualified, "api.color::ContentLight")) { return spec10_ApiColorContentLight(); }
    if (std.mem.eql(u8, qualified, "api.color::ChromaticityPoint")) { return spec10_ApiColorChromaticityPoint(); }
    if (std.mem.eql(u8, qualified, "api.color::MasteringDisplay")) { return spec10_ApiColorMasteringDisplay(); }
    if (std.mem.eql(u8, qualified, "api.context::Context")) { return spec10_ApiContextContext(); }
    if (std.mem.eql(u8, qualified, "api.context::new_frame")) { return spec10_ApiContextNewFrame(); }
    if (std.mem.eql(u8, qualified, "api.context::send_frame")) { return spec10_ApiContextSendFrame(); }
    if (std.mem.eql(u8, qualified, "api.context::twopass_out")) { return spec10_ApiContextTwopassOut(); }
    if (std.mem.eql(u8, qualified, "api.context::twopass_bytes_needed")) { return spec10_ApiContextTwopassBytesNeeded(); }
    if (std.mem.eql(u8, qualified, "api.context::twopass_in")) { return spec10_ApiContextTwopassIn(); }
    if (std.mem.eql(u8, qualified, "api.context::receive_packet")) { return spec10_ApiContextReceivePacket(); }
    if (std.mem.eql(u8, qualified, "api.context::flush")) { return spec10_ApiContextFlush(); }
    if (std.mem.eql(u8, qualified, "api.context::container_sequence_header")) { return spec10_ApiContextContainerSequenceHeader(); }
    if (std.mem.eql(u8, qualified, "api.context::RcData")) { return spec10_ApiContextRcData(); }
    if (std.mem.eql(u8, qualified, "api.context::rc_summary_size")) { return spec10_ApiContextRcSummarySize(); }
    if (std.mem.eql(u8, qualified, "api.context::rc_receive_pass_data")) { return spec10_ApiContextRcReceivePassData(); }
    if (std.mem.eql(u8, qualified, "api.context::rc_second_pass_data_required")) { return spec10_ApiContextRcSecondPassDataRequired(); }
    if (std.mem.eql(u8, qualified, "api.context::rc_send_pass_data")) { return spec10_ApiContextRcSendPassData(); }
    if (std.mem.eql(u8, qualified, "api.internal::InterConfig")) { return spec10_ApiInternalInterConfig(); }
    return null;
}
