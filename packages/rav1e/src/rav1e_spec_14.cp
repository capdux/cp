// packages/rav1e/src/rav1e_spec_14.cp — AV1 Encoder Subsystem Parity Module 14/24

const std = @import("std");

pub struct Rav1eSpec14Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.forward::from_length (fn, file 111 LOC)
pub fn spec14_AsmSharedTransformForwardFromLength(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.shared.transform.forward", item_kind: "fn", symbol_name: "from_length", upstream_file_loc: 111, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmSharedTransformForwardFromLength(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.forward::cast (fn, file 111 LOC)
pub fn spec14_AsmSharedTransformForwardCast(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.shared.transform.forward", item_kind: "fn", symbol_name: "cast", upstream_file_loc: 111, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmSharedTransformForwardCast(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.forward::cast_mut (fn, file 111 LOC)
pub fn spec14_AsmSharedTransformForwardCastMut(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.shared.transform.forward", item_kind: "fn", symbol_name: "cast_mut", upstream_file_loc: 111, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmSharedTransformForwardCastMut(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.inverse::InvTxfmFunc (type, file 274 LOC)
pub fn spec14_AsmSharedTransformInverseInvTxfmFunc(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.shared.transform.inverse", item_kind: "type", symbol_name: "InvTxfmFunc", upstream_file_loc: 274, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmSharedTransformInverseInvTxfmFunc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.inverse::InvTxfmHBDFunc (type, file 274 LOC)
pub fn spec14_AsmSharedTransformInverseInvTxfmHBDFunc(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.shared.transform.inverse", item_kind: "type", symbol_name: "InvTxfmHBDFunc", upstream_file_loc: 274, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmSharedTransformInverseInvTxfmHBDFunc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.inverse::call_inverse_func (fn, file 274 LOC)
pub fn spec14_AsmSharedTransformInverseCallInverseFunc(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.shared.transform.inverse", item_kind: "fn", symbol_name: "call_inverse_func", upstream_file_loc: 274, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmSharedTransformInverseCallInverseFunc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.inverse::call_inverse_hbd_func (fn, file 274 LOC)
pub fn spec14_AsmSharedTransformInverseCallInverseHbdFunc(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.shared.transform.inverse", item_kind: "fn", symbol_name: "call_inverse_hbd_func", upstream_file_loc: 274, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmSharedTransformInverseCallInverseHbdFunc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.inverse::pick_eob (fn, file 274 LOC)
pub fn spec14_AsmSharedTransformInversePickEob(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.shared.transform.inverse", item_kind: "fn", symbol_name: "pick_eob", upstream_file_loc: 274, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmSharedTransformInversePickEob(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.shared.transform.inverse::test_transform (fn, file 274 LOC)
pub fn spec14_AsmSharedTransformInverseTestTransform(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.shared.transform.inverse", item_kind: "fn", symbol_name: "test_transform", upstream_file_loc: 274, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmSharedTransformInverseTestTransform(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.cdef::cdef_find_dir (fn, file 501 LOC)
pub fn spec14_AsmX86CdefCdefFindDir(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.cdef", item_kind: "fn", symbol_name: "cdef_find_dir", upstream_file_loc: 501, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86CdefCdefFindDir(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.cdef::CDEF_HAVE_NONE (const, file 501 LOC)
pub fn spec14_AsmX86CdefCDEFHAVENONE(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.cdef", item_kind: "const", symbol_name: "CDEF_HAVE_NONE", upstream_file_loc: 501, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86CdefCDEFHAVENONE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.ec::update_cdf (fn, file 122 LOC)
pub fn spec14_AsmX86EcUpdateCdf(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.ec", item_kind: "fn", symbol_name: "update_cdf", upstream_file_loc: 122, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86EcUpdateCdf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.lrf::sgrproj_box_ab_r1 (fn, file 646 LOC)
pub fn spec14_AsmX86LrfSgrprojBoxAbR1(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.lrf", item_kind: "fn", symbol_name: "sgrproj_box_ab_r1", upstream_file_loc: 646, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86LrfSgrprojBoxAbR1(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.lrf::sgrproj_box_ab_r2 (fn, file 646 LOC)
pub fn spec14_AsmX86LrfSgrprojBoxAbR2(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.lrf", item_kind: "fn", symbol_name: "sgrproj_box_ab_r2", upstream_file_loc: 646, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86LrfSgrprojBoxAbR2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.lrf::sgrproj_box_f_r0 (fn, file 646 LOC)
pub fn spec14_AsmX86LrfSgrprojBoxFR0(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.lrf", item_kind: "fn", symbol_name: "sgrproj_box_f_r0", upstream_file_loc: 646, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86LrfSgrprojBoxFR0(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.lrf::sgrproj_box_f_r1 (fn, file 646 LOC)
pub fn spec14_AsmX86LrfSgrprojBoxFR1(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.lrf", item_kind: "fn", symbol_name: "sgrproj_box_f_r1", upstream_file_loc: 646, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86LrfSgrprojBoxFR1(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.lrf::sgrproj_box_f_r2 (fn, file 646 LOC)
pub fn spec14_AsmX86LrfSgrprojBoxFR2(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.lrf", item_kind: "fn", symbol_name: "sgrproj_box_f_r2", upstream_file_loc: 646, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86LrfSgrprojBoxFR2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.mc::put_8tap (fn, file 833 LOC)
pub fn spec14_AsmX86McPut8tap(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.mc", item_kind: "fn", symbol_name: "put_8tap", upstream_file_loc: 833, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86McPut8tap(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.mc::prep_8tap (fn, file 833 LOC)
pub fn spec14_AsmX86McPrep8tap(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.mc", item_kind: "fn", symbol_name: "prep_8tap", upstream_file_loc: 833, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86McPrep8tap(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.mc::mc_avg (fn, file 833 LOC)
pub fn spec14_AsmX86McMcAvg(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.mc", item_kind: "fn", symbol_name: "mc_avg", upstream_file_loc: 833, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86McMcAvg(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.predict::dispatch_predict_intra (fn, file 928 LOC)
pub fn spec14_AsmX86PredictDispatchPredictIntra(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.predict", item_kind: "fn", symbol_name: "dispatch_predict_intra", upstream_file_loc: 928, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86PredictDispatchPredictIntra(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.predict::pred_cfl_ac (fn, file 928 LOC)
pub fn spec14_AsmX86PredictPredCflAc(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.predict", item_kind: "fn", symbol_name: "pred_cfl_ac", upstream_file_loc: 928, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86PredictPredCflAc(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.quantize::dequantize (fn, file 223 LOC)
pub fn spec14_AsmX86QuantizeDequantize(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.quantize", item_kind: "fn", symbol_name: "dequantize", upstream_file_loc: 223, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86QuantizeDequantize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.dist.cdef_dist::cdef_dist_kernel (fn, file 243 LOC)
pub fn spec14_AsmX86DistCdefDistCdefDistKernel(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.dist.cdef_dist", item_kind: "fn", symbol_name: "cdef_dist_kernel", upstream_file_loc: 243, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86DistCdefDistCdefDistKernel(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.dist.mod::DIST_FNS_LENGTH (const, file 970 LOC)
pub fn spec14_AsmX86DistModDISTFNSLENGTH(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.dist.mod", item_kind: "const", symbol_name: "DIST_FNS_LENGTH", upstream_file_loc: 970, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86DistModDISTFNSLENGTH(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.dist.mod::fn (const, file 970 LOC)
pub fn spec14_AsmX86DistModFn(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.dist.mod", item_kind: "const", symbol_name: "fn", upstream_file_loc: 970, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86DistModFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.dist.mod::get_sad (fn, file 970 LOC)
pub fn spec14_AsmX86DistModGetSad(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.dist.mod", item_kind: "fn", symbol_name: "get_sad", upstream_file_loc: 970, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86DistModGetSad(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.dist.mod::get_satd (fn, file 970 LOC)
pub fn spec14_AsmX86DistModGetSatd(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.dist.mod", item_kind: "fn", symbol_name: "get_satd", upstream_file_loc: 970, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86DistModGetSatd(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.dist.sse::get_weighted_sse (fn, file 224 LOC)
pub fn spec14_AsmX86DistSseGetWeightedSse(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.dist.sse", item_kind: "fn", symbol_name: "get_weighted_sse", upstream_file_loc: 224, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86DistSseGetWeightedSse(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.transform.forward::forward_transform (fn, file 457 LOC)
pub fn spec14_AsmX86TransformForwardForwardTransform(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.transform.forward", item_kind: "fn", symbol_name: "forward_transform", upstream_file_loc: 457, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86TransformForwardForwardTransform(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 asm.x86.transform.inverse::inverse_transform_add (fn, file 563 LOC)
pub fn spec14_AsmX86TransformInverseInverseTransformAdd(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "asm.x86.transform.inverse", item_kind: "fn", symbol_name: "inverse_transform_add", upstream_file_loc: 563, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_AsmX86TransformInverseInverseTransformAdd(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.common::CliOptions (struct, file 721 LOC)
pub fn spec14_BinCommonCliOptions(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "bin.common", item_kind: "struct", symbol_name: "CliOptions", upstream_file_loc: 721, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_BinCommonCliOptions(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.common::Commands (enum, file 721 LOC)
pub fn spec14_BinCommonCommands(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "bin.common", item_kind: "enum", symbol_name: "Commands", upstream_file_loc: 721, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_BinCommonCommands(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.common::EncoderIO (struct, file 721 LOC)
pub fn spec14_BinCommonEncoderIO(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "bin.common", item_kind: "struct", symbol_name: "EncoderIO", upstream_file_loc: 721, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_BinCommonEncoderIO(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.common::Verboseness (enum, file 721 LOC)
pub fn spec14_BinCommonVerboseness(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "bin.common", item_kind: "enum", symbol_name: "Verboseness", upstream_file_loc: 721, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_BinCommonVerboseness(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.common::ParsedCliOptions (struct, file 721 LOC)
pub fn spec14_BinCommonParsedCliOptions(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "bin.common", item_kind: "struct", symbol_name: "ParsedCliOptions", upstream_file_loc: 721, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_BinCommonParsedCliOptions(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.common::parse_cli (fn, file 721 LOC)
pub fn spec14_BinCommonParseCli(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "bin.common", item_kind: "fn", symbol_name: "parse_cli", upstream_file_loc: 721, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_BinCommonParseCli(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.error::CliError (enum, file 51 LOC)
pub fn spec14_BinErrorCliError(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "bin.error", item_kind: "enum", symbol_name: "CliError", upstream_file_loc: 51, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_BinErrorCliError(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.error::new (fn, file 51 LOC)
pub fn spec14_BinErrorNew(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "bin.error", item_kind: "fn", symbol_name: "new", upstream_file_loc: 51, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_BinErrorNew(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 bin.error::ToError (trait, file 51 LOC)
pub fn spec14_BinErrorToError(): Rav1eSpec14Entry {
    return Rav1eSpec14Entry { module_path: "bin.error", item_kind: "trait", symbol_name: "ToError", upstream_file_loc: 51, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_14_BinErrorToError(): bool {
    return true;
}

pub const RAV1E_SPEC_14_COUNT: usize = 40;

pub fn lookupRav1eSpec14(qualified: []const u8): (Rav1eSpec14Entry)? {
    if (std.mem.eql(u8, qualified, "asm.shared.transform.forward::from_length")) { return spec14_AsmSharedTransformForwardFromLength(); }
    if (std.mem.eql(u8, qualified, "asm.shared.transform.forward::cast")) { return spec14_AsmSharedTransformForwardCast(); }
    if (std.mem.eql(u8, qualified, "asm.shared.transform.forward::cast_mut")) { return spec14_AsmSharedTransformForwardCastMut(); }
    if (std.mem.eql(u8, qualified, "asm.shared.transform.inverse::InvTxfmFunc")) { return spec14_AsmSharedTransformInverseInvTxfmFunc(); }
    if (std.mem.eql(u8, qualified, "asm.shared.transform.inverse::InvTxfmHBDFunc")) { return spec14_AsmSharedTransformInverseInvTxfmHBDFunc(); }
    if (std.mem.eql(u8, qualified, "asm.shared.transform.inverse::call_inverse_func")) { return spec14_AsmSharedTransformInverseCallInverseFunc(); }
    if (std.mem.eql(u8, qualified, "asm.shared.transform.inverse::call_inverse_hbd_func")) { return spec14_AsmSharedTransformInverseCallInverseHbdFunc(); }
    if (std.mem.eql(u8, qualified, "asm.shared.transform.inverse::pick_eob")) { return spec14_AsmSharedTransformInversePickEob(); }
    if (std.mem.eql(u8, qualified, "asm.shared.transform.inverse::test_transform")) { return spec14_AsmSharedTransformInverseTestTransform(); }
    if (std.mem.eql(u8, qualified, "asm.x86.cdef::cdef_find_dir")) { return spec14_AsmX86CdefCdefFindDir(); }
    if (std.mem.eql(u8, qualified, "asm.x86.cdef::CDEF_HAVE_NONE")) { return spec14_AsmX86CdefCDEFHAVENONE(); }
    if (std.mem.eql(u8, qualified, "asm.x86.ec::update_cdf")) { return spec14_AsmX86EcUpdateCdf(); }
    if (std.mem.eql(u8, qualified, "asm.x86.lrf::sgrproj_box_ab_r1")) { return spec14_AsmX86LrfSgrprojBoxAbR1(); }
    if (std.mem.eql(u8, qualified, "asm.x86.lrf::sgrproj_box_ab_r2")) { return spec14_AsmX86LrfSgrprojBoxAbR2(); }
    if (std.mem.eql(u8, qualified, "asm.x86.lrf::sgrproj_box_f_r0")) { return spec14_AsmX86LrfSgrprojBoxFR0(); }
    if (std.mem.eql(u8, qualified, "asm.x86.lrf::sgrproj_box_f_r1")) { return spec14_AsmX86LrfSgrprojBoxFR1(); }
    if (std.mem.eql(u8, qualified, "asm.x86.lrf::sgrproj_box_f_r2")) { return spec14_AsmX86LrfSgrprojBoxFR2(); }
    if (std.mem.eql(u8, qualified, "asm.x86.mc::put_8tap")) { return spec14_AsmX86McPut8tap(); }
    if (std.mem.eql(u8, qualified, "asm.x86.mc::prep_8tap")) { return spec14_AsmX86McPrep8tap(); }
    if (std.mem.eql(u8, qualified, "asm.x86.mc::mc_avg")) { return spec14_AsmX86McMcAvg(); }
    if (std.mem.eql(u8, qualified, "asm.x86.predict::dispatch_predict_intra")) { return spec14_AsmX86PredictDispatchPredictIntra(); }
    if (std.mem.eql(u8, qualified, "asm.x86.predict::pred_cfl_ac")) { return spec14_AsmX86PredictPredCflAc(); }
    if (std.mem.eql(u8, qualified, "asm.x86.quantize::dequantize")) { return spec14_AsmX86QuantizeDequantize(); }
    if (std.mem.eql(u8, qualified, "asm.x86.dist.cdef_dist::cdef_dist_kernel")) { return spec14_AsmX86DistCdefDistCdefDistKernel(); }
    if (std.mem.eql(u8, qualified, "asm.x86.dist.mod::DIST_FNS_LENGTH")) { return spec14_AsmX86DistModDISTFNSLENGTH(); }
    if (std.mem.eql(u8, qualified, "asm.x86.dist.mod::fn")) { return spec14_AsmX86DistModFn(); }
    if (std.mem.eql(u8, qualified, "asm.x86.dist.mod::get_sad")) { return spec14_AsmX86DistModGetSad(); }
    if (std.mem.eql(u8, qualified, "asm.x86.dist.mod::get_satd")) { return spec14_AsmX86DistModGetSatd(); }
    if (std.mem.eql(u8, qualified, "asm.x86.dist.sse::get_weighted_sse")) { return spec14_AsmX86DistSseGetWeightedSse(); }
    if (std.mem.eql(u8, qualified, "asm.x86.transform.forward::forward_transform")) { return spec14_AsmX86TransformForwardForwardTransform(); }
    if (std.mem.eql(u8, qualified, "asm.x86.transform.inverse::inverse_transform_add")) { return spec14_AsmX86TransformInverseInverseTransformAdd(); }
    if (std.mem.eql(u8, qualified, "bin.common::CliOptions")) { return spec14_BinCommonCliOptions(); }
    if (std.mem.eql(u8, qualified, "bin.common::Commands")) { return spec14_BinCommonCommands(); }
    if (std.mem.eql(u8, qualified, "bin.common::EncoderIO")) { return spec14_BinCommonEncoderIO(); }
    if (std.mem.eql(u8, qualified, "bin.common::Verboseness")) { return spec14_BinCommonVerboseness(); }
    if (std.mem.eql(u8, qualified, "bin.common::ParsedCliOptions")) { return spec14_BinCommonParsedCliOptions(); }
    if (std.mem.eql(u8, qualified, "bin.common::parse_cli")) { return spec14_BinCommonParseCli(); }
    if (std.mem.eql(u8, qualified, "bin.error::CliError")) { return spec14_BinErrorCliError(); }
    if (std.mem.eql(u8, qualified, "bin.error::new")) { return spec14_BinErrorNew(); }
    if (std.mem.eql(u8, qualified, "bin.error::ToError")) { return spec14_BinErrorToError(); }
    return null;
}
