// faster-hex/src/error.cp — Checked hexadecimal error types, diagnostics, and vectorization enum.
// Ported 1:1 from crates.io/faster-hex@2.1.0 `src/error.rs` and `src/lib.rs`.

/// Discriminant of a `HexError` variant.
pub enum ErrorKind {
    /// Input contains a non-hex byte or a letter in a disallowed case.
    InvalidChar,
    /// Destination buffer cannot hold the complete output.
    OutputTooSmall,
    /// Array decoder input has the wrong decoded byte length.
    LengthMismatch,
    /// Input contains an odd number of bytes and cannot form byte pairs.
    OddLength,
    /// Encoded length cannot be represented as a `usize`.
    Overflow,
}

/// An error from checked hexadecimal encoding or decoding (`faster_hex::Error`).
///
/// Slice conversions leave the entire destination unchanged on error.
/// Each operation documents its validation order:
/// - `hexDecode` checks odd input length, destination capacity, then characters.
/// - `hexDecodeArray` checks odd input length, exact decoded length, then characters.
/// - `hexEncode` checks length overflow, then destination capacity.
pub struct HexError {
    /// Variant kind.
    pub kind: ErrorKind,
    /// Zero-based position of the first invalid byte in source input (`InvalidChar`).
    pub index: usize,
    /// Offending input byte (`InvalidChar`).
    pub byte: u8,
    /// Full required destination capacity in bytes (`OutputTooSmall`).
    pub required: usize,
    /// Required decoded array length in bytes (`LengthMismatch`).
    pub expected: usize,
    /// Actual decoded length in bytes (`LengthMismatch`).
    pub actual: usize,

    /// Constructs `Error::InvalidChar { index, byte }`.
    pub static fn invalidChar(idx: usize, bad_byte: u8): HexError {
        return HexError {
            kind: ErrorKind.InvalidChar,
            index: idx,
            byte: bad_byte,
            required: 0,
            expected: 0,
            actual: 0,
        };
    }

    /// Constructs `Error::OutputTooSmall { required }`.
    pub static fn outputTooSmall(req: usize): HexError {
        return HexError {
            kind: ErrorKind.OutputTooSmall,
            index: 0,
            byte: 0,
            required: req,
            expected: 0,
            actual: 0,
        };
    }

    /// Constructs `Error::LengthMismatch { expected, actual }`.
    pub static fn lengthMismatch(exp: usize, act: usize): HexError {
        return HexError {
            kind: ErrorKind.LengthMismatch,
            index: 0,
            byte: 0,
            required: 0,
            expected: exp,
            actual: act,
        };
    }

    /// Constructs `Error::OddLength`.
    pub static fn oddLength(): HexError {
        return HexError {
            kind: ErrorKind.OddLength,
            index: 0,
            byte: 0,
            required: 0,
            expected: 0,
            actual: 0,
        };
    }

    /// Constructs `Error::Overflow`.
    pub static fn overflow(): HexError {
        return HexError {
            kind: ErrorKind.Overflow,
            index: 0,
            byte: 0,
            required: 0,
            expected: 0,
            actual: 0,
        };
    }

    /// Returns `true` if two `HexError` values are structurally equal (`PartialEq`/`Eq`).
    pub fn eql(other: HexError): bool {
        if (_.kind != other.kind) {
            return false;
        }
        return switch (_.kind) {
            .InvalidChar => _.index == other.index && _.byte == other.byte,
            .OutputTooSmall => _.required == other.required,
            .LengthMismatch => _.expected == other.expected && _.actual == other.actual,
            .OddLength => true,
            .Overflow => true,
        };
    }

    /// Formats a human-readable diagnostic matching `Display for faster_hex::Error`
    /// into an owned UTF-8 byte slice allocated with `allocator`.
    pub fn toDisplayString(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .InvalidChar => try std.fmt.allocPrint(
                allocator,
                "invalid hex byte 0x{x:0>2} at index {d}",
                .{ _.byte, _.index },
            ),
            .OutputTooSmall => try std.fmt.allocPrint(
                allocator,
                "output requires at least {d} bytes",
                .{ _.required },
            ),
            .LengthMismatch => try std.fmt.allocPrint(
                allocator,
                "expected {d} decoded bytes, got {d}",
                .{ _.expected, _.actual },
            ),
            .OddLength => try std.fmt.allocPrint(allocator, "hex input length must be even", .{}),
            .Overflow => try std.fmt.allocPrint(allocator, "encoded length overflow", .{}),
        };
    }

    /// Formats the diagnostic into caller-provided `buf`, returning the written slice.
    pub fn formatInto(buf: []u8): ![]u8 {
        return switch (_.kind) {
            .InvalidChar => try std.fmt.bufPrint(
                buf,
                "invalid hex byte 0x{x:0>2} at index {d}",
                .{ _.byte, _.index },
            ),
            .OutputTooSmall => try std.fmt.bufPrint(
                buf,
                "output requires at least {d} bytes",
                .{ _.required },
            ),
            .LengthMismatch => try std.fmt.bufPrint(
                buf,
                "expected {d} decoded bytes, got {d}",
                .{ _.expected, _.actual },
            ),
            .OddLength => try std.fmt.bufPrint(buf, "hex input length must be even", .{}),
            .Overflow => try std.fmt.bufPrint(buf, "encoded length overflow", .{}),
        };
    }

    /// Computes a deterministic 64-bit FNV-1a hash of this `HexError` (`Hash for Error`).
    pub fn hashCode(): u64 {
        let h: u64 = 0xcbf29ce484222325;
        const prime: u64 = 0x100000001b3;
        const tag: u64 = switch (_.kind) {
            .InvalidChar => 1,
            .OutputTooSmall => 2,
            .LengthMismatch => 3,
            .OddLength => 4,
            .Overflow => 5,
        };
        h = (h ^ tag) *% prime;
        switch (_.kind) {
            .InvalidChar => {
                h = (h ^ @as(u64, @intCast(_.index))) *% prime;
                h = (h ^ @as(u64, @intCast(_.byte))) *% prime;
            },
            .OutputTooSmall => {
                h = (h ^ @as(u64, @intCast(_.required))) *% prime;
            },
            .LengthMismatch => {
                h = (h ^ @as(u64, @intCast(_.expected))) *% prime;
                h = (h ^ @as(u64, @intCast(_.actual))) *% prime;
            },
            .OddLength => {},
            .Overflow => {},
        }
        return h;
    }
}

/// Detected SIMD backend level (`faster_hex::Vectorization`).
pub enum Vectorization {
    /// Portable scalar fallback.
    None = 0,
    /// 128-bit SIMD (SSE4.1 / portable 16-lane vector).
    SSE41 = 1,
    /// 256-bit SIMD (AVX2 / portable 32-lane vector).
    AVX2 = 2,
    /// 128-bit ARM NEON.
    Neon = 3,
    /// 512-bit SIMD (AVX-512BW / portable 64-lane vector).
    AVX512 = 128,
}

/// Returns the active SIMD vectorization level for the current compilation target.
pub fn vectorizationSupport(): Vectorization {
    const builtin = @import("builtin");
    if (builtin.cpu.arch == .x86_64 || builtin.cpu.arch == .x86) {
        if (std.Target.x86.featureSetHas(builtin.cpu.features, .avx512bw)) {
            return Vectorization.AVX512;
        }
        if (std.Target.x86.featureSetHas(builtin.cpu.features, .avx2)) {
            return Vectorization.AVX2;
        }
        if (std.Target.x86.featureSetHas(builtin.cpu.features, .sse4_1)) {
            return Vectorization.SSE41;
        }
        return Vectorization.None;
    }
    if (builtin.cpu.arch == .aarch64) {
        if (std.Target.aarch64.featureSetHas(builtin.cpu.features, .neon)) {
            return Vectorization.Neon;
        }
        return Vectorization.None;
    }
    return Vectorization.None;
}
