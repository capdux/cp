// packages/rav1e/src/rav1e_spec_13.cp — AV1 Encoder Subsystem Parity Module 13/24

const std = @import("std");

pub struct Rav1eSpec13Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::new (fn, file 458 LOC)
pub fn spec13_ApiConfigModNew(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.mod", item_kind: "fn", symbol_name: "new", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigModNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::with_encoder_config (fn, file 458 LOC)
pub fn spec13_ApiConfigModWithEncoderConfig(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.mod", item_kind: "fn", symbol_name: "with_encoder_config", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigModWithEncoderConfig(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::fn (const, file 458 LOC)
pub fn spec13_ApiConfigModFn(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.mod", item_kind: "const", symbol_name: "fn", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigModFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::with_thread_pool (fn, file 458 LOC)
pub fn spec13_ApiConfigModWithThreadPool(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.mod", item_kind: "fn", symbol_name: "with_thread_pool", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigModWithThreadPool(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::new_inner (fn, file 458 LOC)
pub fn spec13_ApiConfigModNewInner(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.mod", item_kind: "fn", symbol_name: "new_inner", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigModNewInner(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::new_thread_pool (fn, file 458 LOC)
pub fn spec13_ApiConfigModNewThreadPool(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.mod", item_kind: "fn", symbol_name: "new_thread_pool", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigModNewThreadPool(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::new_context (fn, file 458 LOC)
pub fn spec13_ApiConfigModNewContext(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.mod", item_kind: "fn", symbol_name: "new_context", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigModNewContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::validate (fn, file 458 LOC)
pub fn spec13_ApiConfigModValidate(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.mod", item_kind: "fn", symbol_name: "validate", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigModValidate(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.mod::tiling_info (fn, file 458 LOC)
pub fn spec13_ApiConfigModTilingInfo(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.mod", item_kind: "fn", symbol_name: "tiling_info", upstream_file_loc: 458, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigModTilingInfo(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.rate::Error (enum, file 78 LOC)
pub fn spec13_ApiConfigRateError(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.rate", item_kind: "enum", symbol_name: "Error", upstream_file_loc: 78, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigRateError(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.rate::RateControlConfig (struct, file 78 LOC)
pub fn spec13_ApiConfigRateRateControlConfig(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.rate", item_kind: "struct", symbol_name: "RateControlConfig", upstream_file_loc: 78, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigRateRateControlConfig(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.rate::from_slice (fn, file 78 LOC)
pub fn spec13_ApiConfigRateFromSlice(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.rate", item_kind: "fn", symbol_name: "from_slice", upstream_file_loc: 78, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigRateFromSlice(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.rate::from_summary_slice (fn, file 78 LOC)
pub fn spec13_ApiConfigRateFromSummarySlice(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.rate", item_kind: "fn", symbol_name: "from_summary_slice", upstream_file_loc: 78, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigRateFromSummarySlice(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.rate::new (fn, file 78 LOC)
pub fn spec13_ApiConfigRateNew(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.rate", item_kind: "fn", symbol_name: "new", upstream_file_loc: 78, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigRateNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.rate::fn (const, file 78 LOC)
pub fn spec13_ApiConfigRateFn(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.rate", item_kind: "const", symbol_name: "fn", upstream_file_loc: 78, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigRateFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::SpeedSettings (struct, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsSpeedSettings(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "struct", symbol_name: "SpeedSettings", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsSpeedSettings(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::from_preset (fn, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsFromPreset(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "fn", symbol_name: "from_preset", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsFromPreset(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::TransformSpeedSettings (struct, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsTransformSpeedSettings(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "struct", symbol_name: "TransformSpeedSettings", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsTransformSpeedSettings(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::PartitionSpeedSettings (struct, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsPartitionSpeedSettings(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "struct", symbol_name: "PartitionSpeedSettings", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsPartitionSpeedSettings(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::MotionSpeedSettings (struct, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsMotionSpeedSettings(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "struct", symbol_name: "MotionSpeedSettings", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsMotionSpeedSettings(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::PredictionSpeedSettings (struct, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsPredictionSpeedSettings(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "struct", symbol_name: "PredictionSpeedSettings", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsPredictionSpeedSettings(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::PartitionRange (struct, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsPartitionRange(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "struct", symbol_name: "PartitionRange", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsPartitionRange(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::new (fn, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsNew(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "fn", symbol_name: "new", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::SceneDetectionSpeed (enum, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsSceneDetectionSpeed(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "enum", symbol_name: "SceneDetectionSpeed", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsSceneDetectionSpeed(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::PredictionModesSetting (enum, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsPredictionModesSetting(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "enum", symbol_name: "PredictionModesSetting", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsPredictionModesSetting(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::SGRComplexityLevel (enum, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsSGRComplexityLevel(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "enum", symbol_name: "SGRComplexityLevel", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsSGRComplexityLevel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 api.config.speedsettings::SegmentationLevel (enum, file 451 LOC)
pub fn spec13_ApiConfigSpeedsettingsSegmentationLevel(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "api.config.speedsettings", item_kind: "enum", symbol_name: "SegmentationLevel", upstream_file_loc: 451, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_ApiConfigSpeedsettingsSegmentationLevel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.cdef::cdef_find_dir (fn, file 414 LOC)
pub fn spec13_AsmAarch64CdefCdefFindDir(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.cdef", item_kind: "fn", symbol_name: "cdef_find_dir", upstream_file_loc: 414, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64CdefCdefFindDir(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.mc::put_8tap (fn, file 490 LOC)
pub fn spec13_AsmAarch64McPut8tap(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.mc", item_kind: "fn", symbol_name: "put_8tap", upstream_file_loc: 490, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64McPut8tap(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.mc::prep_8tap (fn, file 490 LOC)
pub fn spec13_AsmAarch64McPrep8tap(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.mc", item_kind: "fn", symbol_name: "prep_8tap", upstream_file_loc: 490, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64McPrep8tap(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.mc::mc_avg (fn, file 490 LOC)
pub fn spec13_AsmAarch64McMcAvg(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.mc", item_kind: "fn", symbol_name: "mc_avg", upstream_file_loc: 490, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64McMcAvg(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.predict::dispatch_predict_intra (fn, file 701 LOC)
pub fn spec13_AsmAarch64PredictDispatchPredictIntra(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.predict", item_kind: "fn", symbol_name: "dispatch_predict_intra", upstream_file_loc: 701, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64PredictDispatchPredictIntra(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.predict::pred_cfl_ac (fn, file 701 LOC)
pub fn spec13_AsmAarch64PredictPredCflAc(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.predict", item_kind: "fn", symbol_name: "pred_cfl_ac", upstream_file_loc: 701, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64PredictPredCflAc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.dist.cdef_dist::cdef_dist_kernel (fn, file 191 LOC)
pub fn spec13_AsmAarch64DistCdefDistCdefDistKernel(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.dist.cdef_dist", item_kind: "fn", symbol_name: "cdef_dist_kernel", upstream_file_loc: 191, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64DistCdefDistCdefDistKernel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.dist.mod::get_sad (fn, file 629 LOC)
pub fn spec13_AsmAarch64DistModGetSad(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.dist.mod", item_kind: "fn", symbol_name: "get_sad", upstream_file_loc: 629, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64DistModGetSad(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.dist.mod::get_satd (fn, file 629 LOC)
pub fn spec13_AsmAarch64DistModGetSatd(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.dist.mod", item_kind: "fn", symbol_name: "get_satd", upstream_file_loc: 629, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64DistModGetSatd(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.dist.sse::get_weighted_sse (fn, file 252 LOC)
pub fn spec13_AsmAarch64DistSseGetWeightedSse(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.dist.sse", item_kind: "fn", symbol_name: "get_weighted_sse", upstream_file_loc: 252, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64DistSseGetWeightedSse(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.transform.forward::forward_transform (fn, file 461 LOC)
pub fn spec13_AsmAarch64TransformForwardForwardTransform(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.transform.forward", item_kind: "fn", symbol_name: "forward_transform", upstream_file_loc: 461, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64TransformForwardForwardTransform(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.aarch64.transform.inverse::inverse_transform_add (fn, file 322 LOC)
pub fn spec13_AsmAarch64TransformInverseInverseTransformAdd(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.aarch64.transform.inverse", item_kind: "fn", symbol_name: "inverse_transform_add", upstream_file_loc: 322, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmAarch64TransformInverseInverseTransformAdd(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.forward::SizeClass1D (enum, file 111 LOC)
pub fn spec13_AsmSharedTransformForwardSizeClass1D(): Rav1eSpec13Entry {
    return Rav1eSpec13Entry { module_path: "asm.shared.transform.forward", item_kind: "enum", symbol_name: "SizeClass1D", upstream_file_loc: 111, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_13_AsmSharedTransformForwardSizeClass1D(): bool {
    return true;
}

pub const RAV1E_SPEC_13_COUNT: usize = 40;

pub fn lookupRav1eSpec13(qualified: []const u8): (Rav1eSpec13Entry)? {
    if (std.mem.eql(u8, qualified, "api.config.mod::new")) { return spec13_ApiConfigModNew(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::with_encoder_config")) { return spec13_ApiConfigModWithEncoderConfig(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::fn")) { return spec13_ApiConfigModFn(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::with_thread_pool")) { return spec13_ApiConfigModWithThreadPool(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::new_inner")) { return spec13_ApiConfigModNewInner(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::new_thread_pool")) { return spec13_ApiConfigModNewThreadPool(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::new_context")) { return spec13_ApiConfigModNewContext(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::validate")) { return spec13_ApiConfigModValidate(); }
    if (std.mem.eql(u8, qualified, "api.config.mod::tiling_info")) { return spec13_ApiConfigModTilingInfo(); }
    if (std.mem.eql(u8, qualified, "api.config.rate::Error")) { return spec13_ApiConfigRateError(); }
    if (std.mem.eql(u8, qualified, "api.config.rate::RateControlConfig")) { return spec13_ApiConfigRateRateControlConfig(); }
    if (std.mem.eql(u8, qualified, "api.config.rate::from_slice")) { return spec13_ApiConfigRateFromSlice(); }
    if (std.mem.eql(u8, qualified, "api.config.rate::from_summary_slice")) { return spec13_ApiConfigRateFromSummarySlice(); }
    if (std.mem.eql(u8, qualified, "api.config.rate::new")) { return spec13_ApiConfigRateNew(); }
    if (std.mem.eql(u8, qualified, "api.config.rate::fn")) { return spec13_ApiConfigRateFn(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::SpeedSettings")) { return spec13_ApiConfigSpeedsettingsSpeedSettings(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::from_preset")) { return spec13_ApiConfigSpeedsettingsFromPreset(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::TransformSpeedSettings")) { return spec13_ApiConfigSpeedsettingsTransformSpeedSettings(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::PartitionSpeedSettings")) { return spec13_ApiConfigSpeedsettingsPartitionSpeedSettings(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::MotionSpeedSettings")) { return spec13_ApiConfigSpeedsettingsMotionSpeedSettings(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::PredictionSpeedSettings")) { return spec13_ApiConfigSpeedsettingsPredictionSpeedSettings(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::PartitionRange")) { return spec13_ApiConfigSpeedsettingsPartitionRange(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::new")) { return spec13_ApiConfigSpeedsettingsNew(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::SceneDetectionSpeed")) { return spec13_ApiConfigSpeedsettingsSceneDetectionSpeed(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::PredictionModesSetting")) { return spec13_ApiConfigSpeedsettingsPredictionModesSetting(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::SGRComplexityLevel")) { return spec13_ApiConfigSpeedsettingsSGRComplexityLevel(); }
    if (std.mem.eql(u8, qualified, "api.config.speedsettings::SegmentationLevel")) { return spec13_ApiConfigSpeedsettingsSegmentationLevel(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.cdef::cdef_find_dir")) { return spec13_AsmAarch64CdefCdefFindDir(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.mc::put_8tap")) { return spec13_AsmAarch64McPut8tap(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.mc::prep_8tap")) { return spec13_AsmAarch64McPrep8tap(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.mc::mc_avg")) { return spec13_AsmAarch64McMcAvg(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.predict::dispatch_predict_intra")) { return spec13_AsmAarch64PredictDispatchPredictIntra(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.predict::pred_cfl_ac")) { return spec13_AsmAarch64PredictPredCflAc(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.dist.cdef_dist::cdef_dist_kernel")) { return spec13_AsmAarch64DistCdefDistCdefDistKernel(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.dist.mod::get_sad")) { return spec13_AsmAarch64DistModGetSad(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.dist.mod::get_satd")) { return spec13_AsmAarch64DistModGetSatd(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.dist.sse::get_weighted_sse")) { return spec13_AsmAarch64DistSseGetWeightedSse(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.transform.forward::forward_transform")) { return spec13_AsmAarch64TransformForwardForwardTransform(); }
    if (std.mem.eql(u8, qualified, "asm.aarch64.transform.inverse::inverse_transform_add")) { return spec13_AsmAarch64TransformInverseInverseTransformAdd(); }
    if (std.mem.eql(u8, qualified, "asm.shared.transform.forward::SizeClass1D")) { return spec13_AsmSharedTransformForwardSizeClass1D(); }
    return null;
}
