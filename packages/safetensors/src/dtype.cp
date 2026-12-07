// Dtype definitions (all 22 variants in increasing alignment order) and errors.
// Ported 1:1 from Rust `safetensors` 0.8.0 (`src/tensor.rs`).

const std = @import("std");

/// Maximum permitted JSON header size in bytes (100 MB).
pub const MAX_HEADER_SIZE: usize = 100_000_000;

/// Byte length of the leading 64-bit little-endian header size prefix.
pub const N_LEN: usize = 8;

/// Possible errors that can occur while reading, validating, or writing a safetensors buffer.
pub const SafeTensorError = error {
    InvalidHeader,
    InvalidHeaderDeserialization,
    HeaderTooLarge,
    HeaderTooSmall,
    InvalidHeaderLength,
    TensorNotFound,
    TensorInvalidInfo,
    InvalidOffset,
    IoError,
    JsonError,
    InvalidTensorView,
    MetadataIncompleteBuffer,
    ValidationOverflow,
    MisalignedSlice,
    OutOfMemory,
};

/// The available tensor dtypes, ordered in increasing alignment order.
pub enum Dtype {
    BOOL,
    F4,
    F6_E2M3,
    F6_E3M2,
    U8,
    I8,
    F8_E5M2,
    F8_E4M3,
    F8_E8M0,
    F8_E4M3FNUZ,
    F8_E5M2FNUZ,
    I16,
    U16,
    F16,
    BF16,
    I32,
    U32,
    F32,
    C64,
    F64,
    I64,
    U64,
}

/// Return the size in bits of a single element of `dtype`.
pub fn dtypeBitsize(dtype: Dtype): usize {
    return switch (dtype) {
        .F4 => 4,
        .F6_E3M2 => 6,
        .F6_E2M3 => 6,
        .BOOL => 8,
        .U8 => 8,
        .I8 => 8,
        .F8_E5M2 => 8,
        .F8_E4M3 => 8,
        .F8_E8M0 => 8,
        .F8_E4M3FNUZ => 8,
        .F8_E5M2FNUZ => 8,
        .I16 => 16,
        .U16 => 16,
        .F16 => 16,
        .BF16 => 16,
        .I32 => 32,
        .U32 => 32,
        .F32 => 32,
        .C64 => 64,
        .F64 => 64,
        .I64 => 64,
        .U64 => 64,
    };
}

/// Return the size in whole bytes of a single element of `dtype` (`bitsize / 8`).
pub fn dtypeSize(dtype: Dtype): usize {
    return dtypeBitsize(dtype) / 8;
}

/// Return the canonical safetensors JSON string representation of `dtype`.
pub fn dtypeName(dtype: Dtype): []const u8 {
    return switch (dtype) {
        .F4 => "F4",
        .F6_E2M3 => "F6_E2M3",
        .F6_E3M2 => "F6_E3M2",
        .BOOL => "BOOL",
        .I8 => "I8",
        .U8 => "U8",
        .F8_E5M2 => "F8_E5M2",
        .F8_E4M3 => "F8_E4M3",
        .F8_E8M0 => "F8_E8M0",
        .F8_E4M3FNUZ => "F8_E4M3FNUZ",
        .F8_E5M2FNUZ => "F8_E5M2FNUZ",
        .I16 => "I16",
        .U16 => "U16",
        .I32 => "I32",
        .U32 => "U32",
        .I64 => "I64",
        .U64 => "U64",
        .F16 => "F16",
        .BF16 => "BF16",
        .F32 => "F32",
        .F64 => "F64",
        .C64 => "C64",
    };
}

/// Parse a safetensors dtype string into a `Dtype`, or `null` if unknown.
pub fn parseDtype(s: []const u8): Dtype? {
    if (std.mem.eql(u8, s, "BOOL")) return Dtype.BOOL;
    if (std.mem.eql(u8, s, "F4")) return Dtype.F4;
    if (std.mem.eql(u8, s, "F6_E2M3")) return Dtype.F6_E2M3;
    if (std.mem.eql(u8, s, "F6_E3M2")) return Dtype.F6_E3M2;
    if (std.mem.eql(u8, s, "U8")) return Dtype.U8;
    if (std.mem.eql(u8, s, "I8")) return Dtype.I8;
    if (std.mem.eql(u8, s, "F8_E5M2")) return Dtype.F8_E5M2;
    if (std.mem.eql(u8, s, "F8_E4M3")) return Dtype.F8_E4M3;
    if (std.mem.eql(u8, s, "F8_E8M0")) return Dtype.F8_E8M0;
    if (std.mem.eql(u8, s, "F8_E4M3FNUZ")) return Dtype.F8_E4M3FNUZ;
    if (std.mem.eql(u8, s, "F8_E5M2FNUZ")) return Dtype.F8_E5M2FNUZ;
    if (std.mem.eql(u8, s, "I16")) return Dtype.I16;
    if (std.mem.eql(u8, s, "U16")) return Dtype.U16;
    if (std.mem.eql(u8, s, "F16")) return Dtype.F16;
    if (std.mem.eql(u8, s, "BF16")) return Dtype.BF16;
    if (std.mem.eql(u8, s, "I32")) return Dtype.I32;
    if (std.mem.eql(u8, s, "U32")) return Dtype.U32;
    if (std.mem.eql(u8, s, "F32")) return Dtype.F32;
    if (std.mem.eql(u8, s, "C64")) return Dtype.C64;
    if (std.mem.eql(u8, s, "F64")) return Dtype.F64;
    if (std.mem.eql(u8, s, "I64")) return Dtype.I64;
    if (std.mem.eql(u8, s, "U64")) return Dtype.U64;
    return null;
}

/// Return the ordinal alignment rank of `dtype` matching Rust `Dtype`'s `Ord` derivation.
pub fn dtypeAlignmentRank(dtype: Dtype): u8 {
    return switch (dtype) {
        .BOOL => 0,
        .F4 => 1,
        .F6_E2M3 => 2,
        .F6_E3M2 => 3,
        .U8 => 4,
        .I8 => 5,
        .F8_E5M2 => 6,
        .F8_E4M3 => 7,
        .F8_E8M0 => 8,
        .F8_E4M3FNUZ => 9,
        .F8_E5M2FNUZ => 10,
        .I16 => 11,
        .U16 => 12,
        .F16 => 13,
        .BF16 => 14,
        .I32 => 15,
        .U32 => 16,
        .F32 => 17,
        .C64 => 18,
        .F64 => 19,
        .I64 => 20,
        .U64 => 21,
    };
}
