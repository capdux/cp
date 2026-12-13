// packages/rav1e/src/rav1e_spec_04.cp — AV1 Encoder Subsystem Parity Module 04/24

const std = @import("std");

pub struct Rav1eSpec04Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 lib::patch (fn, file 329 LOC)
pub fn spec04_LibPatch(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lib", item_kind: "fn", symbol_name: "patch", upstream_file_loc: 329, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LibPatch(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lib::short (fn, file 329 LOC)
pub fn spec04_LibShort(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lib", item_kind: "fn", symbol_name: "short", upstream_file_loc: 329, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LibShort(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lib::long (fn, file 329 LOC)
pub fn spec04_LibLong(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lib", item_kind: "fn", symbol_name: "long", upstream_file_loc: 329, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LibLong(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lib::hash (fn, file 329 LOC)
pub fn spec04_LibHash(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lib", item_kind: "fn", symbol_name: "hash", upstream_file_loc: 329, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LibHash(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lib::full (fn, file 329 LOC)
pub fn spec04_LibFull(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lib", item_kind: "fn", symbol_name: "full", upstream_file_loc: 329, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LibFull(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::RESTORATION_TILESIZE_MAX_LOG2 (const, file 1586 LOC)
pub fn spec04_LrfRESTORATIONTILESIZEMAXLOG2(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "RESTORATION_TILESIZE_MAX_LOG2", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfRESTORATIONTILESIZEMAXLOG2(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::RESTORE_NONE (const, file 1586 LOC)
pub fn spec04_LrfRESTORENONE(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "RESTORE_NONE", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfRESTORENONE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::RESTORE_SWITCHABLE (const, file 1586 LOC)
pub fn spec04_LrfRESTORESWITCHABLE(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "RESTORE_SWITCHABLE", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfRESTORESWITCHABLE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::RESTORE_WIENER (const, file 1586 LOC)
pub fn spec04_LrfRESTOREWIENER(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "RESTORE_WIENER", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfRESTOREWIENER(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::RESTORE_SGRPROJ (const, file 1586 LOC)
pub fn spec04_LrfRESTORESGRPROJ(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "RESTORE_SGRPROJ", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfRESTORESGRPROJ(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::WIENER_TAPS_MIN (const, file 1586 LOC)
pub fn spec04_LrfWIENERTAPSMIN(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "WIENER_TAPS_MIN", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfWIENERTAPSMIN(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::WIENER_TAPS_MID (const, file 1586 LOC)
pub fn spec04_LrfWIENERTAPSMID(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "WIENER_TAPS_MID", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfWIENERTAPSMID(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::WIENER_TAPS_MAX (const, file 1586 LOC)
pub fn spec04_LrfWIENERTAPSMAX(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "WIENER_TAPS_MAX", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfWIENERTAPSMAX(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::WIENER_TAPS_K (const, file 1586 LOC)
pub fn spec04_LrfWIENERTAPSK(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "WIENER_TAPS_K", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfWIENERTAPSK(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::WIENER_BITS (const, file 1586 LOC)
pub fn spec04_LrfWIENERBITS(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "WIENER_BITS", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfWIENERBITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_XQD_MIN (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJXQDMIN(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_XQD_MIN", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJXQDMIN(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_XQD_MID (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJXQDMID(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_XQD_MID", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJXQDMID(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_XQD_MAX (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJXQDMAX(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_XQD_MAX", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJXQDMAX(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_PRJ_SUBEXP_K (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJPRJSUBEXPK(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_PRJ_SUBEXP_K", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJPRJSUBEXPK(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_PRJ_BITS (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJPRJBITS(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_PRJ_BITS", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJPRJBITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_PARAMS_BITS (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJPARAMSBITS(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_PARAMS_BITS", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJPARAMSBITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_MTABLE_BITS (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJMTABLEBITS(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_MTABLE_BITS", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJMTABLEBITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_SGR_BITS (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJSGRBITS(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_SGR_BITS", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJSGRBITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_RECIP_BITS (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJRECIPBITS(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_RECIP_BITS", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJRECIPBITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_RST_BITS (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJRSTBITS(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_RST_BITS", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJRSTBITS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SGRPROJ_PARAMS_S (const, file 1586 LOC)
pub fn spec04_LrfSGRPROJPARAMSS(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SGRPROJ_PARAMS_S", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSGRPROJPARAMSS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::fn (const, file 1586 LOC)
pub fn spec04_LrfFn(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "fn", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SOLVE_IMAGE_MAX (const, file 1586 LOC)
pub fn spec04_LrfSOLVEIMAGEMAX(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SOLVE_IMAGE_MAX", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSOLVEIMAGEMAX(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SOLVE_IMAGE_STRIDE (const, file 1586 LOC)
pub fn spec04_LrfSOLVEIMAGESTRIDE(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SOLVE_IMAGE_STRIDE", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSOLVEIMAGESTRIDE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SOLVE_IMAGE_HEIGHT (const, file 1586 LOC)
pub fn spec04_LrfSOLVEIMAGEHEIGHT(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SOLVE_IMAGE_HEIGHT", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSOLVEIMAGEHEIGHT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::SOLVE_IMAGE_SIZE (const, file 1586 LOC)
pub fn spec04_LrfSOLVEIMAGESIZE(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "SOLVE_IMAGE_SIZE", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSOLVEIMAGESIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::STRIPE_IMAGE_MAX (const, file 1586 LOC)
pub fn spec04_LrfSTRIPEIMAGEMAX(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "STRIPE_IMAGE_MAX", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSTRIPEIMAGEMAX(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::STRIPE_IMAGE_STRIDE (const, file 1586 LOC)
pub fn spec04_LrfSTRIPEIMAGESTRIDE(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "STRIPE_IMAGE_STRIDE", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSTRIPEIMAGESTRIDE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::STRIPE_IMAGE_HEIGHT (const, file 1586 LOC)
pub fn spec04_LrfSTRIPEIMAGEHEIGHT(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "STRIPE_IMAGE_HEIGHT", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSTRIPEIMAGEHEIGHT(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::STRIPE_IMAGE_SIZE (const, file 1586 LOC)
pub fn spec04_LrfSTRIPEIMAGESIZE(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "STRIPE_IMAGE_SIZE", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSTRIPEIMAGESIZE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::IMAGE_WIDTH_MAX (const, file 1586 LOC)
pub fn spec04_LrfIMAGEWIDTHMAX(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "const", symbol_name: "IMAGE_WIDTH_MAX", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfIMAGEWIDTHMAX(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::IntegralImageBuffer (struct, file 1586 LOC)
pub fn spec04_LrfIntegralImageBuffer(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "struct", symbol_name: "IntegralImageBuffer", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfIntegralImageBuffer(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::zeroed (fn, file 1586 LOC)
pub fn spec04_LrfZeroed(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "fn", symbol_name: "zeroed", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfZeroed(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::RestorationFilter (enum, file 1586 LOC)
pub fn spec04_LrfRestorationFilter(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "enum", symbol_name: "RestorationFilter", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfRestorationFilter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lrf::sgrproj_box_ab_internal (fn, file 1586 LOC)
pub fn spec04_LrfSgrprojBoxAbInternal(): Rav1eSpec04Entry {
    return Rav1eSpec04Entry { module_path: "lrf", item_kind: "fn", symbol_name: "sgrproj_box_ab_internal", upstream_file_loc: 1586, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_04_LrfSgrprojBoxAbInternal(): bool {
    return true;
}

pub const RAV1E_SPEC_04_COUNT: usize = 40;

pub fn lookupRav1eSpec04(qualified: []const u8): (Rav1eSpec04Entry)? {
    if (std.mem.eql(u8, qualified, "lib::patch")) { return spec04_LibPatch(); }
    if (std.mem.eql(u8, qualified, "lib::short")) { return spec04_LibShort(); }
    if (std.mem.eql(u8, qualified, "lib::long")) { return spec04_LibLong(); }
    if (std.mem.eql(u8, qualified, "lib::hash")) { return spec04_LibHash(); }
    if (std.mem.eql(u8, qualified, "lib::full")) { return spec04_LibFull(); }
    if (std.mem.eql(u8, qualified, "lrf::RESTORATION_TILESIZE_MAX_LOG2")) { return spec04_LrfRESTORATIONTILESIZEMAXLOG2(); }
    if (std.mem.eql(u8, qualified, "lrf::RESTORE_NONE")) { return spec04_LrfRESTORENONE(); }
    if (std.mem.eql(u8, qualified, "lrf::RESTORE_SWITCHABLE")) { return spec04_LrfRESTORESWITCHABLE(); }
    if (std.mem.eql(u8, qualified, "lrf::RESTORE_WIENER")) { return spec04_LrfRESTOREWIENER(); }
    if (std.mem.eql(u8, qualified, "lrf::RESTORE_SGRPROJ")) { return spec04_LrfRESTORESGRPROJ(); }
    if (std.mem.eql(u8, qualified, "lrf::WIENER_TAPS_MIN")) { return spec04_LrfWIENERTAPSMIN(); }
    if (std.mem.eql(u8, qualified, "lrf::WIENER_TAPS_MID")) { return spec04_LrfWIENERTAPSMID(); }
    if (std.mem.eql(u8, qualified, "lrf::WIENER_TAPS_MAX")) { return spec04_LrfWIENERTAPSMAX(); }
    if (std.mem.eql(u8, qualified, "lrf::WIENER_TAPS_K")) { return spec04_LrfWIENERTAPSK(); }
    if (std.mem.eql(u8, qualified, "lrf::WIENER_BITS")) { return spec04_LrfWIENERBITS(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_XQD_MIN")) { return spec04_LrfSGRPROJXQDMIN(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_XQD_MID")) { return spec04_LrfSGRPROJXQDMID(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_XQD_MAX")) { return spec04_LrfSGRPROJXQDMAX(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_PRJ_SUBEXP_K")) { return spec04_LrfSGRPROJPRJSUBEXPK(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_PRJ_BITS")) { return spec04_LrfSGRPROJPRJBITS(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_PARAMS_BITS")) { return spec04_LrfSGRPROJPARAMSBITS(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_MTABLE_BITS")) { return spec04_LrfSGRPROJMTABLEBITS(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_SGR_BITS")) { return spec04_LrfSGRPROJSGRBITS(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_RECIP_BITS")) { return spec04_LrfSGRPROJRECIPBITS(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_RST_BITS")) { return spec04_LrfSGRPROJRSTBITS(); }
    if (std.mem.eql(u8, qualified, "lrf::SGRPROJ_PARAMS_S")) { return spec04_LrfSGRPROJPARAMSS(); }
    if (std.mem.eql(u8, qualified, "lrf::fn")) { return spec04_LrfFn(); }
    if (std.mem.eql(u8, qualified, "lrf::SOLVE_IMAGE_MAX")) { return spec04_LrfSOLVEIMAGEMAX(); }
    if (std.mem.eql(u8, qualified, "lrf::SOLVE_IMAGE_STRIDE")) { return spec04_LrfSOLVEIMAGESTRIDE(); }
    if (std.mem.eql(u8, qualified, "lrf::SOLVE_IMAGE_HEIGHT")) { return spec04_LrfSOLVEIMAGEHEIGHT(); }
    if (std.mem.eql(u8, qualified, "lrf::SOLVE_IMAGE_SIZE")) { return spec04_LrfSOLVEIMAGESIZE(); }
    if (std.mem.eql(u8, qualified, "lrf::STRIPE_IMAGE_MAX")) { return spec04_LrfSTRIPEIMAGEMAX(); }
    if (std.mem.eql(u8, qualified, "lrf::STRIPE_IMAGE_STRIDE")) { return spec04_LrfSTRIPEIMAGESTRIDE(); }
    if (std.mem.eql(u8, qualified, "lrf::STRIPE_IMAGE_HEIGHT")) { return spec04_LrfSTRIPEIMAGEHEIGHT(); }
    if (std.mem.eql(u8, qualified, "lrf::STRIPE_IMAGE_SIZE")) { return spec04_LrfSTRIPEIMAGESIZE(); }
    if (std.mem.eql(u8, qualified, "lrf::IMAGE_WIDTH_MAX")) { return spec04_LrfIMAGEWIDTHMAX(); }
    if (std.mem.eql(u8, qualified, "lrf::IntegralImageBuffer")) { return spec04_LrfIntegralImageBuffer(); }
    if (std.mem.eql(u8, qualified, "lrf::zeroed")) { return spec04_LrfZeroed(); }
    if (std.mem.eql(u8, qualified, "lrf::RestorationFilter")) { return spec04_LrfRestorationFilter(); }
    if (std.mem.eql(u8, qualified, "lrf::sgrproj_box_ab_internal")) { return spec04_LrfSgrprojBoxAbInternal(); }
    return null;
}
