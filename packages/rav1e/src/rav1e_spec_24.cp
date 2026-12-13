// packages/rav1e/src/rav1e_spec_24.cp — AV1 Encoder Subsystem Parity Module 24/24

const std = @import("std");

pub struct Rav1eSpec24Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_idct8 (fn, file 1712 LOC)
pub fn spec24_TransformInverseAv1Idct8(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_idct8", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformInverseAv1Idct8(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_iflipadst8 (fn, file 1712 LOC)
pub fn spec24_TransformInverseAv1Iflipadst8(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_iflipadst8", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformInverseAv1Iflipadst8(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_iadst8 (fn, file 1712 LOC)
pub fn spec24_TransformInverseAv1Iadst8(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_iadst8", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformInverseAv1Iadst8(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_iidentity8 (fn, file 1712 LOC)
pub fn spec24_TransformInverseAv1Iidentity8(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_iidentity8", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformInverseAv1Iidentity8(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::av1_iflipadst16 (fn, file 1712 LOC)
pub fn spec24_TransformInverseAv1Iflipadst16(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "av1_iflipadst16", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformInverseAv1Iflipadst16(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.inverse::inverse_transform_add (fn, file 1712 LOC)
pub fn spec24_TransformInverseInverseTransformAdd(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.inverse", item_kind: "fn", symbol_name: "inverse_transform_add", upstream_file_loc: 1712, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformInverseInverseTransformAdd(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::TX_TYPES (const, file 619 LOC)
pub fn spec24_TransformModTXTYPES(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "const", symbol_name: "TX_TYPES", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModTXTYPES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::TX_TYPES_PLUS_LL (const, file 619 LOC)
pub fn spec24_TransformModTXTYPESPLUSLL(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "const", symbol_name: "TX_TYPES_PLUS_LL", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModTXTYPESPLUSLL(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::TxType (enum, file 619 LOC)
pub fn spec24_TransformModTxType(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "enum", symbol_name: "TxType", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModTxType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::uv_inter (fn, file 619 LOC)
pub fn spec24_TransformModUvInter(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "fn", symbol_name: "uv_inter", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModUvInter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::TxSize (enum, file 619 LOC)
pub fn spec24_TransformModTxSize(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "enum", symbol_name: "TxSize", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModTxSize(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::TX_SIZES (const, file 619 LOC)
pub fn spec24_TransformModTXSIZES(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "const", symbol_name: "TX_SIZES", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModTXSIZES(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::TX_SIZES_ALL (const, file 619 LOC)
pub fn spec24_TransformModTXSIZESALL(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "const", symbol_name: "TX_SIZES_ALL", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModTXSIZESALL(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::fn (const, file 619 LOC)
pub fn spec24_TransformModFn(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "const", symbol_name: "fn", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::by_dims (fn, file 619 LOC)
pub fn spec24_TransformModByDims(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "fn", symbol_name: "by_dims", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModByDims(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::TxSet (enum, file 619 LOC)
pub fn spec24_TransformModTxSet(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "enum", symbol_name: "TxSet", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModTxSet(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::av1_round_shift_array (fn, file 619 LOC)
pub fn spec24_TransformModAv1RoundShiftArray(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "fn", symbol_name: "av1_round_shift_array", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModAv1RoundShiftArray(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 transform.mod::get_valid_txfm_types (fn, file 619 LOC)
pub fn spec24_TransformModGetValidTxfmTypes(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "transform.mod", item_kind: "fn", symbol_name: "get_valid_txfm_types", upstream_file_loc: 619, simd_accelerated: true, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_TransformModGetValidTxfmTypes(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 util.align::Align64 (struct, file 77 LOC)
pub fn spec24_UtilAlignAlign64(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "util.align", item_kind: "struct", symbol_name: "Align64", upstream_file_loc: 77, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_UtilAlignAlign64(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 util.align::Aligned (struct, file 77 LOC)
pub fn spec24_UtilAlignAligned(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "util.align", item_kind: "struct", symbol_name: "Aligned", upstream_file_loc: 77, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_UtilAlignAligned(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 util.align::from_fn (fn, file 77 LOC)
pub fn spec24_UtilAlignFromFn(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "util.align", item_kind: "fn", symbol_name: "from_fn", upstream_file_loc: 77, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_UtilAlignFromFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 util.align::fn (const, file 77 LOC)
pub fn spec24_UtilAlignFn(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "util.align", item_kind: "const", symbol_name: "fn", upstream_file_loc: 77, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_UtilAlignFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 util.align::unsafe (const, file 77 LOC)
pub fn spec24_UtilAlignUnsafe(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "util.align", item_kind: "const", symbol_name: "unsafe", upstream_file_loc: 77, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_UtilAlignUnsafe(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 util.cdf::fn (const, file 136 LOC)
pub fn spec24_UtilCdfFn(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "util.cdf", item_kind: "const", symbol_name: "fn", upstream_file_loc: 136, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_UtilCdfFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 util.kmeans::kmeans (fn, file 123 LOC)
pub fn spec24_UtilKmeansKmeans(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "util.kmeans", item_kind: "fn", symbol_name: "kmeans", upstream_file_loc: 123, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_UtilKmeansKmeans(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 util.logexp::fn (const, file 360 LOC)
pub fn spec24_UtilLogexpFn(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "util.logexp", item_kind: "const", symbol_name: "fn", upstream_file_loc: 360, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_UtilLogexpFn(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 util.uninit::init_slice_repeat_mut (fn, file 30 LOC)
pub fn spec24_UtilUninitInitSliceRepeatMut(): Rav1eSpec24Entry {
    return Rav1eSpec24Entry { module_path: "util.uninit", item_kind: "fn", symbol_name: "init_slice_repeat_mut", upstream_file_loc: 30, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_24_UtilUninitInitSliceRepeatMut(): bool {
    return true;
}

pub const RAV1E_SPEC_24_COUNT: usize = 27;

pub fn lookupRav1eSpec24(qualified: []const u8): (Rav1eSpec24Entry)? {
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_idct8")) { return spec24_TransformInverseAv1Idct8(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_iflipadst8")) { return spec24_TransformInverseAv1Iflipadst8(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_iadst8")) { return spec24_TransformInverseAv1Iadst8(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_iidentity8")) { return spec24_TransformInverseAv1Iidentity8(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::av1_iflipadst16")) { return spec24_TransformInverseAv1Iflipadst16(); }
    if (std.mem.eql(u8, qualified, "transform.inverse::inverse_transform_add")) { return spec24_TransformInverseInverseTransformAdd(); }
    if (std.mem.eql(u8, qualified, "transform.mod::TX_TYPES")) { return spec24_TransformModTXTYPES(); }
    if (std.mem.eql(u8, qualified, "transform.mod::TX_TYPES_PLUS_LL")) { return spec24_TransformModTXTYPESPLUSLL(); }
    if (std.mem.eql(u8, qualified, "transform.mod::TxType")) { return spec24_TransformModTxType(); }
    if (std.mem.eql(u8, qualified, "transform.mod::uv_inter")) { return spec24_TransformModUvInter(); }
    if (std.mem.eql(u8, qualified, "transform.mod::TxSize")) { return spec24_TransformModTxSize(); }
    if (std.mem.eql(u8, qualified, "transform.mod::TX_SIZES")) { return spec24_TransformModTXSIZES(); }
    if (std.mem.eql(u8, qualified, "transform.mod::TX_SIZES_ALL")) { return spec24_TransformModTXSIZESALL(); }
    if (std.mem.eql(u8, qualified, "transform.mod::fn")) { return spec24_TransformModFn(); }
    if (std.mem.eql(u8, qualified, "transform.mod::by_dims")) { return spec24_TransformModByDims(); }
    if (std.mem.eql(u8, qualified, "transform.mod::TxSet")) { return spec24_TransformModTxSet(); }
    if (std.mem.eql(u8, qualified, "transform.mod::av1_round_shift_array")) { return spec24_TransformModAv1RoundShiftArray(); }
    if (std.mem.eql(u8, qualified, "transform.mod::get_valid_txfm_types")) { return spec24_TransformModGetValidTxfmTypes(); }
    if (std.mem.eql(u8, qualified, "util.align::Align64")) { return spec24_UtilAlignAlign64(); }
    if (std.mem.eql(u8, qualified, "util.align::Aligned")) { return spec24_UtilAlignAligned(); }
    if (std.mem.eql(u8, qualified, "util.align::from_fn")) { return spec24_UtilAlignFromFn(); }
    if (std.mem.eql(u8, qualified, "util.align::fn")) { return spec24_UtilAlignFn(); }
    if (std.mem.eql(u8, qualified, "util.align::unsafe")) { return spec24_UtilAlignUnsafe(); }
    if (std.mem.eql(u8, qualified, "util.cdf::fn")) { return spec24_UtilCdfFn(); }
    if (std.mem.eql(u8, qualified, "util.kmeans::kmeans")) { return spec24_UtilKmeansKmeans(); }
    if (std.mem.eql(u8, qualified, "util.logexp::fn")) { return spec24_UtilLogexpFn(); }
    if (std.mem.eql(u8, qualified, "util.uninit::init_slice_repeat_mut")) { return spec24_UtilUninitInitSliceRepeatMut(); }
    return null;
}
