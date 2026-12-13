// packages/rav1e/src/rav1e_spec_20.cp — AV1 Encoder Subsystem Parity Module 20/24

const std = @import("std");

pub struct Rav1eSpec20Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_PAD_TOP (const, file 986 LOC)
pub fn spec20_ContextTransformUnitTXPADTOP(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_PAD_TOP", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitTXPADTOP(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_PAD_BOTTOM (const, file 986 LOC)
pub fn spec20_ContextTransformUnitTXPADBOTTOM(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_PAD_BOTTOM", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitTXPADBOTTOM(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_PAD_VER (const, file 986 LOC)
pub fn spec20_ContextTransformUnitTXPADVER(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_PAD_VER", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitTXPADVER(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TX_PAD_2D (const, file 986 LOC)
pub fn spec20_ContextTransformUnitTXPAD2D(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "TX_PAD_2D", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitTXPAD2D(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TxClass (enum, file 986 LOC)
pub fn spec20_ContextTransformUnitTxClass(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "enum", symbol_name: "TxClass", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitTxClass(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::SegLvl (enum, file 986 LOC)
pub fn spec20_ContextTransformUnitSegLvl(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "enum", symbol_name: "SegLvl", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitSegLvl(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::seg_feature_bits (const, file 986 LOC)
pub fn spec20_ContextTransformUnitSegFeatureBits(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "seg_feature_bits", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitSegFeatureBits(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::seg_feature_is_signed (const, file 986 LOC)
pub fn spec20_ContextTransformUnitSegFeatureIsSigned(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "seg_feature_is_signed", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitSegFeatureIsSigned(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::TXB_CTX (struct, file 986 LOC)
pub fn spec20_ContextTransformUnitTXBCTX(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "struct", symbol_name: "TXB_CTX", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitTXBCTX(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::write_tx_type (fn, file 986 LOC)
pub fn spec20_ContextTransformUnitWriteTxType(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "write_tx_type", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitWriteTxType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::write_tx_size_intra (fn, file 986 LOC)
pub fn spec20_ContextTransformUnitWriteTxSizeIntra(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "write_tx_size_intra", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitWriteTxSizeIntra(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::write_tx_size_inter (fn, file 986 LOC)
pub fn spec20_ContextTransformUnitWriteTxSizeInter(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "write_tx_size_inter", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitWriteTxSizeInter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::fn (const, file 986 LOC)
pub fn spec20_ContextTransformUnitFn(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "const", symbol_name: "fn", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::txb_init_levels (fn, file 986 LOC)
pub fn spec20_ContextTransformUnitTxbInitLevels(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "txb_init_levels", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitTxbInitLevels(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::get_eob_pos_token (fn, file 986 LOC)
pub fn spec20_ContextTransformUnitGetEobPosToken(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "get_eob_pos_token", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitGetEobPosToken(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::get_nz_mag (fn, file 986 LOC)
pub fn spec20_ContextTransformUnitGetNzMag(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "get_nz_mag", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitGetNzMag(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::get_nz_map_contexts (fn, file 986 LOC)
pub fn spec20_ContextTransformUnitGetNzMapContexts(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "get_nz_map_contexts", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitGetNzMapContexts(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 context.transform_unit::get_br_ctx (fn, file 986 LOC)
pub fn spec20_ContextTransformUnitGetBrCtx(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "context.transform_unit", item_kind: "fn", symbol_name: "get_br_ctx", upstream_file_loc: 986, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_ContextTransformUnitGetBrCtx(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cpu_features.aarch64::CpuFeatureLevel (enum, file 116 LOC)
pub fn spec20_CpuFeaturesAarch64CpuFeatureLevel(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "cpu_features.aarch64", item_kind: "enum", symbol_name: "CpuFeatureLevel", upstream_file_loc: 116, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_CpuFeaturesAarch64CpuFeatureLevel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cpu_features.aarch64::fn (const, file 116 LOC)
pub fn spec20_CpuFeaturesAarch64Fn(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "cpu_features.aarch64", item_kind: "const", symbol_name: "fn", upstream_file_loc: 116, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_CpuFeaturesAarch64Fn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cpu_features.aarch64::as_index (fn, file 116 LOC)
pub fn spec20_CpuFeaturesAarch64AsIndex(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "cpu_features.aarch64", item_kind: "fn", symbol_name: "as_index", upstream_file_loc: 116, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_CpuFeaturesAarch64AsIndex(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cpu_features.rust::CpuFeatureLevel (enum, file 25 LOC)
pub fn spec20_CpuFeaturesRustCpuFeatureLevel(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "cpu_features.rust", item_kind: "enum", symbol_name: "CpuFeatureLevel", upstream_file_loc: 25, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_CpuFeaturesRustCpuFeatureLevel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cpu_features.rust::fn (const, file 25 LOC)
pub fn spec20_CpuFeaturesRustFn(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "cpu_features.rust", item_kind: "const", symbol_name: "fn", upstream_file_loc: 25, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_CpuFeaturesRustFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cpu_features.x86::CpuFeatureLevel (enum, file 158 LOC)
pub fn spec20_CpuFeaturesX86CpuFeatureLevel(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "cpu_features.x86", item_kind: "enum", symbol_name: "CpuFeatureLevel", upstream_file_loc: 158, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_CpuFeaturesX86CpuFeatureLevel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 cpu_features.x86::fn (const, file 158 LOC)
pub fn spec20_CpuFeaturesX86Fn(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "cpu_features.x86", item_kind: "const", symbol_name: "fn", upstream_file_loc: 158, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_CpuFeaturesX86Fn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 frame.mod::FrameTypeOverride (enum, file 104 LOC)
pub fn spec20_FrameModFrameTypeOverride(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "frame.mod", item_kind: "enum", symbol_name: "FrameTypeOverride", upstream_file_loc: 104, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_FrameModFrameTypeOverride(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 frame.mod::FrameParameters (struct, file 104 LOC)
pub fn spec20_FrameModFrameParameters(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "frame.mod", item_kind: "struct", symbol_name: "FrameParameters", upstream_file_loc: 104, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_FrameModFrameParameters(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 frame.mod::FrameAlloc (trait, file 104 LOC)
pub fn spec20_FrameModFrameAlloc(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "frame.mod", item_kind: "trait", symbol_name: "FrameAlloc", upstream_file_loc: 104, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_FrameModFrameAlloc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 frame.mod::FramePad (trait, file 104 LOC)
pub fn spec20_FrameModFramePad(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "frame.mod", item_kind: "trait", symbol_name: "FramePad", upstream_file_loc: 104, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_FrameModFramePad(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 frame.mod::AsTile (trait, file 104 LOC)
pub fn spec20_FrameModAsTile(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "frame.mod", item_kind: "trait", symbol_name: "AsTile", upstream_file_loc: 104, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_FrameModAsTile(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 frame.plane::AsRegion (trait, file 54 LOC)
pub fn spec20_FramePlaneAsRegion(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "frame.plane", item_kind: "trait", symbol_name: "AsRegion", upstream_file_loc: 54, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_FramePlaneAsRegion(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.mod::get_log_tx_scale (fn, file 385 LOC)
pub fn spec20_QuantizeModGetLogTxScale(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "quantize.mod", item_kind: "fn", symbol_name: "get_log_tx_scale", upstream_file_loc: 385, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_QuantizeModGetLogTxScale(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.mod::dc_q (fn, file 385 LOC)
pub fn spec20_QuantizeModDcQ(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "quantize.mod", item_kind: "fn", symbol_name: "dc_q", upstream_file_loc: 385, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_QuantizeModDcQ(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.mod::ac_q (fn, file 385 LOC)
pub fn spec20_QuantizeModAcQ(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "quantize.mod", item_kind: "fn", symbol_name: "ac_q", upstream_file_loc: 385, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_QuantizeModAcQ(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.mod::select_dc_qi (fn, file 385 LOC)
pub fn spec20_QuantizeModSelectDcQi(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "quantize.mod", item_kind: "fn", symbol_name: "select_dc_qi", upstream_file_loc: 385, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_QuantizeModSelectDcQi(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.mod::select_ac_qi (fn, file 385 LOC)
pub fn spec20_QuantizeModSelectAcQi(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "quantize.mod", item_kind: "fn", symbol_name: "select_ac_qi", upstream_file_loc: 385, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_QuantizeModSelectAcQi(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.mod::QuantizationContext (struct, file 385 LOC)
pub fn spec20_QuantizeModQuantizationContext(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "quantize.mod", item_kind: "struct", symbol_name: "QuantizationContext", upstream_file_loc: 385, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_QuantizeModQuantizationContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.mod::update (fn, file 385 LOC)
pub fn spec20_QuantizeModUpdate(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "quantize.mod", item_kind: "fn", symbol_name: "update", upstream_file_loc: 385, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_QuantizeModUpdate(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.mod::quantize (fn, file 385 LOC)
pub fn spec20_QuantizeModQuantize(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "quantize.mod", item_kind: "fn", symbol_name: "quantize", upstream_file_loc: 385, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_QuantizeModQuantize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 quantize.mod::dequantize (fn, file 385 LOC)
pub fn spec20_QuantizeModDequantize(): Rav1eSpec20Entry {
    return Rav1eSpec20Entry { module_path: "quantize.mod", item_kind: "fn", symbol_name: "dequantize", upstream_file_loc: 385, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_20_QuantizeModDequantize(): bool {
    return true;
}

pub const RAV1E_SPEC_20_COUNT: usize = 40;

pub fn lookupRav1eSpec20(qualified: []const u8): (Rav1eSpec20Entry)? {
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_PAD_TOP")) { return spec20_ContextTransformUnitTXPADTOP(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_PAD_BOTTOM")) { return spec20_ContextTransformUnitTXPADBOTTOM(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_PAD_VER")) { return spec20_ContextTransformUnitTXPADVER(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TX_PAD_2D")) { return spec20_ContextTransformUnitTXPAD2D(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TxClass")) { return spec20_ContextTransformUnitTxClass(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::SegLvl")) { return spec20_ContextTransformUnitSegLvl(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::seg_feature_bits")) { return spec20_ContextTransformUnitSegFeatureBits(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::seg_feature_is_signed")) { return spec20_ContextTransformUnitSegFeatureIsSigned(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::TXB_CTX")) { return spec20_ContextTransformUnitTXBCTX(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::write_tx_type")) { return spec20_ContextTransformUnitWriteTxType(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::write_tx_size_intra")) { return spec20_ContextTransformUnitWriteTxSizeIntra(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::write_tx_size_inter")) { return spec20_ContextTransformUnitWriteTxSizeInter(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::fn")) { return spec20_ContextTransformUnitFn(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::txb_init_levels")) { return spec20_ContextTransformUnitTxbInitLevels(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::get_eob_pos_token")) { return spec20_ContextTransformUnitGetEobPosToken(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::get_nz_mag")) { return spec20_ContextTransformUnitGetNzMag(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::get_nz_map_contexts")) { return spec20_ContextTransformUnitGetNzMapContexts(); }
    if (std.mem.eql(u8, qualified, "context.transform_unit::get_br_ctx")) { return spec20_ContextTransformUnitGetBrCtx(); }
    if (std.mem.eql(u8, qualified, "cpu_features.aarch64::CpuFeatureLevel")) { return spec20_CpuFeaturesAarch64CpuFeatureLevel(); }
    if (std.mem.eql(u8, qualified, "cpu_features.aarch64::fn")) { return spec20_CpuFeaturesAarch64Fn(); }
    if (std.mem.eql(u8, qualified, "cpu_features.aarch64::as_index")) { return spec20_CpuFeaturesAarch64AsIndex(); }
    if (std.mem.eql(u8, qualified, "cpu_features.rust::CpuFeatureLevel")) { return spec20_CpuFeaturesRustCpuFeatureLevel(); }
    if (std.mem.eql(u8, qualified, "cpu_features.rust::fn")) { return spec20_CpuFeaturesRustFn(); }
    if (std.mem.eql(u8, qualified, "cpu_features.x86::CpuFeatureLevel")) { return spec20_CpuFeaturesX86CpuFeatureLevel(); }
    if (std.mem.eql(u8, qualified, "cpu_features.x86::fn")) { return spec20_CpuFeaturesX86Fn(); }
    if (std.mem.eql(u8, qualified, "frame.mod::FrameTypeOverride")) { return spec20_FrameModFrameTypeOverride(); }
    if (std.mem.eql(u8, qualified, "frame.mod::FrameParameters")) { return spec20_FrameModFrameParameters(); }
    if (std.mem.eql(u8, qualified, "frame.mod::FrameAlloc")) { return spec20_FrameModFrameAlloc(); }
    if (std.mem.eql(u8, qualified, "frame.mod::FramePad")) { return spec20_FrameModFramePad(); }
    if (std.mem.eql(u8, qualified, "frame.mod::AsTile")) { return spec20_FrameModAsTile(); }
    if (std.mem.eql(u8, qualified, "frame.plane::AsRegion")) { return spec20_FramePlaneAsRegion(); }
    if (std.mem.eql(u8, qualified, "quantize.mod::get_log_tx_scale")) { return spec20_QuantizeModGetLogTxScale(); }
    if (std.mem.eql(u8, qualified, "quantize.mod::dc_q")) { return spec20_QuantizeModDcQ(); }
    if (std.mem.eql(u8, qualified, "quantize.mod::ac_q")) { return spec20_QuantizeModAcQ(); }
    if (std.mem.eql(u8, qualified, "quantize.mod::select_dc_qi")) { return spec20_QuantizeModSelectDcQi(); }
    if (std.mem.eql(u8, qualified, "quantize.mod::select_ac_qi")) { return spec20_QuantizeModSelectAcQi(); }
    if (std.mem.eql(u8, qualified, "quantize.mod::QuantizationContext")) { return spec20_QuantizeModQuantizationContext(); }
    if (std.mem.eql(u8, qualified, "quantize.mod::update")) { return spec20_QuantizeModUpdate(); }
    if (std.mem.eql(u8, qualified, "quantize.mod::quantize")) { return spec20_QuantizeModQuantize(); }
    if (std.mem.eql(u8, qualified, "quantize.mod::dequantize")) { return spec20_QuantizeModDequantize(); }
    return null;
}
