// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Error types for zerocopy conversions, casts, alignment, size, validity, and allocation.

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Zero-sized uninhabited-style marker representing an infallible conversion error.
///
/// Mirrors `core::convert::Infallible` used in `CastError`, `TryReadError`,
/// and `AlignedTryCastError` to represent impossible error variants.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Infallible {
    pub _marker: u8,

    /// Constructs a sentinel `Infallible` tag for static type-level proofs.
    pub static fn marker(): Infallible {
        return Infallible { _marker: 0 };
    }

    /// Returns a human-readable diagnostic label.
    pub fn description(): string {
        return "infallible";
    }
}

/// Discriminant tag identifying which phase of a `ConvertError` failed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ConvertErrorKind {
    Alignment,
    Size,
    Validity,
}

/// Discriminant tag identifying which phase of a `CastError` failed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CastErrorKind {
    Alignment,
    Size,
}

/// Trait implemented by all zerocopy error types to expose unified diagnostics
/// and source-preserving error mapping.
pub trait ErrorSource {
    /// Returns a concise static error code string.
    fn errorCode(): string;

    /// Returns a human-readable diagnostic summary.
    fn errorMessage(): string;

    /// Returns `true` if this error represents an alignment violation.
    fn isAlignmentError(): bool;

    /// Returns `true` if this error represents a size violation.
    fn isSizeError(): bool;

    /// Returns `true` if this error represents a bit-validity violation.
    fn isValidityError(): bool;
}

/// The error type of a failed alignment check.
///
/// An `AlignmentError` is returned when the address of a source byte slice or
/// pointer is not a multiple of the destination type's required alignment.
/// Mirrors `zerocopy::AlignmentError<Src, Dst>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AlignmentError {
    /// Source byte address that failed alignment validation.
    pub src_addr: usize,
    /// Source byte length (preserved for diagnostics and recovery).
    pub src_len: usize,
    /// Required alignment in bytes (always a power of two).
    pub required_align: usize,
    /// Destination type size in bytes (0 for ZSTs or dynamic DSTs).
    pub dst_size: usize,
    /// Optional symbolic name of the destination type.
    pub dst_name: string,

    /// Creates a new `AlignmentError` from address, length, and required alignment.
    pub static fn new(src_addr: usize, src_len: usize, required_align: usize): AlignmentError {
        return AlignmentError {
            src_addr: src_addr,
            src_len: src_len,
            required_align: required_align,
            dst_size: 0,
            dst_name: "",
        };
    }

    /// Creates a new `AlignmentError` with full destination type metadata.
    pub static fn withDst(
        src_addr: usize,
        src_len: usize,
        required_align: usize,
        dst_size: usize,
        dst_name: string,
    ): AlignmentError {
        return AlignmentError {
            src_addr: src_addr,
            src_len: src_len,
            required_align: required_align,
            dst_size: dst_size,
            dst_name: dst_name,
        };
    }

    /// Creates an `AlignmentError` carrying only a source length and alignment requirement.
    pub static fn fromAlign(required_align: usize): AlignmentError {
        return AlignmentError {
            src_addr: 1,
            src_len: 0,
            required_align: required_align,
            dst_size: 0,
            dst_name: "",
        };
    }

    /// Returns the misaligned source address.
    pub fn addr(): usize {
        return _.src_addr;
    }

    /// Returns the source byte length.
    pub fn srcLen(): usize {
        return _.src_len;
    }

    /// Returns the required alignment in bytes.
    pub fn requiredAlign(): usize {
        return _.required_align;
    }

    /// Computes how many bytes past the previous aligned boundary `src_addr` lies.
    pub fn misalignmentOffset(): usize {
        if (_.required_align == 0) {
            return 0;
        }
        return _.src_addr % _.required_align;
    }

    /// Computes how many bytes must be skipped forward to reach the next aligned boundary.
    pub fn bytesToNextAligned(): usize {
        if (_.required_align <= 1) {
            return 0;
        }
        const rem = _.src_addr % _.required_align;
        if (rem == 0) {
            return 0;
        }
        return _.required_align - rem;
    }

    /// Returns a copy of this error with the destination metadata replaced.
    pub fn withDstInfo(dst_size: usize, dst_name: string): AlignmentError {
        return AlignmentError {
            src_addr: _.src_addr,
            src_len: _.src_len,
            required_align: _.required_align,
            dst_size: dst_size,
            dst_name: dst_name,
        };
    }

    /// Replaces the recorded source address and length (`map_src`).
    pub fn mapSrc(new_addr: usize, new_len: usize): AlignmentError {
        return AlignmentError {
            src_addr: new_addr,
            src_len: new_len,
            required_align: _.required_align,
            dst_size: _.dst_size,
            dst_name: _.dst_name,
        };
    }

    /// Discards the source address/length payload (`with_src(())`).
    pub fn withoutSrc(): AlignmentError {
        return AlignmentError {
            src_addr: 0,
            src_len: 0,
            required_align: _.required_align,
            dst_size: _.dst_size,
            dst_name: _.dst_name,
        };
    }

    /// Converts this `AlignmentError` into a `CastError`.
    pub fn intoCastError(): CastError {
        return CastError.Alignment { err: _ };
    }

    /// Converts this `AlignmentError` into a `ConvertError`.
    pub fn intoConvertError(): ConvertError {
        return ConvertError.Alignment { err: _ };
    }
}

impl ErrorSource for AlignmentError {
    fn errorCode(): string {
        return "E_ZEROCOPY_ALIGNMENT";
    }

    fn errorMessage(): string {
        return "source pointer or byte slice is not properly aligned for destination type";
    }

    fn isAlignmentError(): bool {
        return true;
    }

    fn isSizeError(): bool {
        return false;
    }

    fn isValidityError(): bool {
        return false;
    }
}

/// The error type of a failed size check.
///
/// A `SizeError` is returned when the source byte slice has too few bytes,
/// too many bytes (for exact casts), or a length whose trailing portion is not
/// a multiple of the destination slice element size.
/// Mirrors `zerocopy::SizeError<Src, Dst>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeError {
    /// Actual byte length of the source buffer.
    pub actual_len: usize,
    /// Minimum or exact expected byte length.
    pub expected_len: usize,
    /// Element size for slice/DST casts (0 for sized types).
    pub elem_size: usize,
    /// Whether this error came from a prefix/suffix cast vs an exact cast.
    pub is_exact: bool,
    /// Optional symbolic name of the destination type.
    pub dst_name: string,

    /// Creates a `SizeError` for an exact-size mismatch.
    pub static fn new(actual_len: usize, expected_len: usize): SizeError {
        return SizeError {
            actual_len: actual_len,
            expected_len: expected_len,
            elem_size: 0,
            is_exact: true,
            dst_name: "",
        };
    }

    /// Creates a `SizeError` for a prefix/suffix insufficient-length mismatch.
    pub static fn tooShort(actual_len: usize, min_len: usize): SizeError {
        return SizeError {
            actual_len: actual_len,
            expected_len: min_len,
            elem_size: 0,
            is_exact: false,
            dst_name: "",
        };
    }

    /// Creates a `SizeError` for a slice/DST trailing element size mismatch.
    pub static fn forDst(
        actual_len: usize,
        min_len: usize,
        elem_size: usize,
        is_exact: bool,
        dst_name: string,
    ): SizeError {
        return SizeError {
            actual_len: actual_len,
            expected_len: min_len,
            elem_size: elem_size,
            is_exact: is_exact,
            dst_name: dst_name,
        };
    }

    /// Returns `true` if the source was strictly shorter than required.
    pub fn isTooShort(): bool {
        return _.actual_len < _.expected_len;
    }

    /// Returns `true` if the source was strictly longer than allowed for an exact cast.
    pub fn isTooLong(): bool {
        return _.is_exact && _.actual_len > _.expected_len && _.elem_size == 0;
    }

    /// Returns `true` if the trailing byte count is not a multiple of `elem_size`.
    pub fn hasTrailingRemainder(): bool {
        if (_.elem_size == 0 || _.actual_len < _.expected_len) {
            return false;
        }
        return (_.actual_len - _.expected_len) % _.elem_size != 0;
    }

    /// Returns the number of missing bytes if `actual_len < expected_len`, else 0.
    pub fn missingBytes(): usize {
        if (_.actual_len >= _.expected_len) {
            return 0;
        }
        return _.expected_len - _.actual_len;
    }

    /// Returns the number of excess bytes if `actual_len > expected_len`, else 0.
    pub fn excessBytes(): usize {
        if (_.actual_len <= _.expected_len) {
            return 0;
        }
        return _.actual_len - _.expected_len;
    }

    /// Replaces the source length (`map_src`).
    pub fn mapSrc(new_len: usize): SizeError {
        return SizeError {
            actual_len: new_len,
            expected_len: _.expected_len,
            elem_size: _.elem_size,
            is_exact: _.is_exact,
            dst_name: _.dst_name,
        };
    }

    /// Discards source-specific length details (`with_src(())`).
    pub fn withoutSrc(): SizeError {
        return SizeError {
            actual_len: 0,
            expected_len: _.expected_len,
            elem_size: _.elem_size,
            is_exact: _.is_exact,
            dst_name: _.dst_name,
        };
    }

    /// Attaches destination type name metadata.
    pub fn withDstName(name: string): SizeError {
        return SizeError {
            actual_len: _.actual_len,
            expected_len: _.expected_len,
            elem_size: _.elem_size,
            is_exact: _.is_exact,
            dst_name: name,
        };
    }

    /// Converts this `SizeError` into a `CastError`.
    pub fn intoCastError(): CastError {
        return CastError.Size { err: _ };
    }

    /// Converts this `SizeError` into a `ConvertError`.
    pub fn intoConvertError(): ConvertError {
        return ConvertError.Size { err: _ };
    }

    /// Converts this `SizeError` into a `TryReadError`.
    pub fn intoTryReadError(): TryReadError {
        return TryReadError.Size { err: _ };
    }
}

impl ErrorSource for SizeError {
    fn errorCode(): string {
        return "E_ZEROCOPY_SIZE";
    }

    fn errorMessage(): string {
        return "source byte slice has incompatible size for destination type";
    }

    fn isAlignmentError(): bool {
        return false;
    }

    fn isSizeError(): bool {
        return true;
    }

    fn isValidityError(): bool {
        return false;
    }
}

/// The error type of a failed bit-validity check (`TryFromBytes::is_bit_valid`).
///
/// A `ValidityError` is returned when a source byte pattern is properly aligned
/// and sized, but does not represent a valid bit pattern for the destination
/// type (for example, a byte value `2` for `bool`, `0` for `NonZeroU32`, or an
/// invalid Unicode scalar value for `char`).
/// Mirrors `zerocopy::ValidityError<Src, Dst>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ValidityError {
    /// Byte offset within the source buffer where invalidity was detected.
    pub offset: usize,
    /// Invalid byte value or low 64 bits of the offending value.
    pub offending_bits: u64,
    /// Source byte length.
    pub src_len: usize,
    /// Symbolic name of the destination type or field.
    pub dst_name: string,
    /// Diagnostic reason for bit invalidity.
    pub reason: string,

    /// Creates a new `ValidityError` with default diagnostic fields.
    pub static fn new(offset: usize, offending_bits: u64, dst_name: string): ValidityError {
        return ValidityError {
            offset: offset,
            offending_bits: offending_bits,
            src_len: 0,
            dst_name: dst_name,
            reason: "invalid bit pattern for destination type",
        };
    }

    /// Creates a detailed `ValidityError` with explicit source length and reason.
    pub static fn withReason(
        offset: usize,
        offending_bits: u64,
        src_len: usize,
        dst_name: string,
        reason: string,
    ): ValidityError {
        return ValidityError {
            offset: offset,
            offending_bits: offending_bits,
            src_len: src_len,
            dst_name: dst_name,
            reason: reason,
        };
    }

    /// Creates a `ValidityError` for an invalid `bool` byte (must be 0 or 1).
    pub static fn invalidBool(byte_val: u8, offset: usize): ValidityError {
        return ValidityError {
            offset: offset,
            offending_bits: byte_val as u64,
            src_len: 1,
            dst_name: "bool",
            reason: "bool byte must be 0 or 1",
        };
    }

    /// Creates a `ValidityError` for an invalid `char` Unicode scalar value.
    pub static fn invalidChar(codepoint: u32, offset: usize): ValidityError {
        return ValidityError {
            offset: offset,
            offending_bits: codepoint as u64,
            src_len: 4,
            dst_name: "char",
            reason: "char must be a valid Unicode scalar value (<= 0x10FFFF and not surrogate)",
        };
    }

    /// Creates a `ValidityError` for a zero value where `NonZero*` is required.
    pub static fn unexpectedZero(dst_name: string, offset: usize): ValidityError {
        return ValidityError {
            offset: offset,
            offending_bits: 0,
            src_len: 0,
            dst_name: dst_name,
            reason: "NonZero type cannot be initialized with all-zero bit pattern",
        };
    }

    /// Replaces the source length (`map_src`).
    pub fn mapSrc(new_len: usize): ValidityError {
        return ValidityError {
            offset: _.offset,
            offending_bits: _.offending_bits,
            src_len: new_len,
            dst_name: _.dst_name,
            reason: _.reason,
        };
    }

    /// Discards the source length (`with_src(())`).
    pub fn withoutSrc(): ValidityError {
        return ValidityError {
            offset: _.offset,
            offending_bits: _.offending_bits,
            src_len: 0,
            dst_name: _.dst_name,
            reason: _.reason,
        };
    }

    /// Converts this `ValidityError` into a `ConvertError`.
    pub fn intoConvertError(): ConvertError {
        return ConvertError.Validity { err: _ };
    }

    /// Converts this `ValidityError` into a `TryReadError`.
    pub fn intoTryReadError(): TryReadError {
        return TryReadError.Validity { err: _ };
    }
}

impl ErrorSource for ValidityError {
    fn errorCode(): string {
        return "E_ZEROCOPY_VALIDITY";
    }

    fn errorMessage(): string {
        return _.reason;
    }

    fn isAlignmentError(): bool {
        return false;
    }

    fn isSizeError(): bool {
        return false;
    }

    fn isValidityError(): bool {
        return true;
    }
}

/// The error type of a fallible conversion that checks alignment, size, and validity.
///
/// Mirrors `zerocopy::ConvertError<A, S, V>` and `zerocopy::TryCastError<Src, Dst>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ConvertError {
    /// The source was insufficiently aligned.
    Alignment { err: AlignmentError },
    /// The source was of the wrong size.
    Size { err: SizeError },
    /// The source contained invalid bit patterns for the destination type.
    Validity { err: ValidityError },
}

/// Returns the discriminant `ConvertErrorKind` for a `ConvertError`.
pub fn convertErrorKind(err: ConvertError): ConvertErrorKind {
    return switch (err) {
        ConvertError.Alignment { err: * } => ConvertErrorKind.Alignment,
        ConvertError.Size { err: * } => ConvertErrorKind.Size,
        ConvertError.Validity { err: * } => ConvertErrorKind.Validity,
    };
}

/// Returns `true` if `err` is `ConvertError.Alignment`.
pub fn convertErrorIsAlignment(err: ConvertError): bool {
    return switch (err) {
        ConvertError.Alignment { err: * } => true,
        else => false,
    };
}

/// Returns `true` if `err` is `ConvertError.Size`.
pub fn convertErrorIsSize(err: ConvertError): bool {
    return switch (err) {
        ConvertError.Size { err: * } => true,
        else => false,
    };
}

/// Returns `true` if `err` is `ConvertError.Validity`.
pub fn convertErrorIsValidity(err: ConvertError): bool {
    return switch (err) {
        ConvertError.Validity { err: * } => true,
        else => false,
    };
}

/// Extracts the inner `AlignmentError` if `err` is `ConvertError.Alignment`.
pub fn convertErrorAsAlignment(err: ConvertError): AlignmentError? {
    return switch (err) {
        ConvertError.Alignment { err: e } => e,
        else => null,
    };
}

/// Extracts the inner `SizeError` if `err` is `ConvertError.Size`.
pub fn convertErrorAsSize(err: ConvertError): SizeError? {
    return switch (err) {
        ConvertError.Size { err: e } => e,
        else => null,
    };
}

/// Extracts the inner `ValidityError` if `err` is `ConvertError.Validity`.
pub fn convertErrorAsValidity(err: ConvertError): ValidityError? {
    return switch (err) {
        ConvertError.Validity { err: e } => e,
        else => null,
    };
}

/// Returns a static diagnostic message for any `ConvertError`.
pub fn convertErrorMessage(err: ConvertError): string {
    return switch (err) {
        ConvertError.Alignment { err: * } => "zerocopy conversion failed: alignment error",
        ConvertError.Size { err: * } => "zerocopy conversion failed: size error",
        ConvertError.Validity { err: e } => e.reason,
    };
}

/// Strips source metadata from a `ConvertError` (`with_src(())`).
pub fn convertErrorWithoutSrc(err: ConvertError): ConvertError {
    return switch (err) {
        ConvertError.Alignment { err: e } => ConvertError.Alignment { err: e.withoutSrc() },
        ConvertError.Size { err: e } => ConvertError.Size { err: e.withoutSrc() },
        ConvertError.Validity { err: e } => ConvertError.Validity { err: e.withoutSrc() },
    };
}

/// The error type of a reference cast (`FromBytes::ref_from_bytes`, `Ref::from_bytes`).
///
/// Mirrors `zerocopy::CastError<Src, Dst>` = `ConvertError<AlignmentError, SizeError, Infallible>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CastError {
    /// The source was insufficiently aligned.
    Alignment { err: AlignmentError },
    /// The source was of the wrong size.
    Size { err: SizeError },
}

/// Returns the discriminant `CastErrorKind` for a `CastError`.
pub fn castErrorKind(err: CastError): CastErrorKind {
    return switch (err) {
        CastError.Alignment { err: * } => CastErrorKind.Alignment,
        CastError.Size { err: * } => CastErrorKind.Size,
    };
}

/// Converts a `CastError` into a general `ConvertError`.
pub fn castErrorIntoConvertError(err: CastError): ConvertError {
    return switch (err) {
        CastError.Alignment { err: e } => ConvertError.Alignment { err: e },
        CastError.Size { err: e } => ConvertError.Size { err: e },
    };
}

/// Strips source metadata from a `CastError`.
pub fn castErrorWithoutSrc(err: CastError): CastError {
    return switch (err) {
        CastError.Alignment { err: e } => CastError.Alignment { err: e.withoutSrc() },
        CastError.Size { err: e } => CastError.Size { err: e.withoutSrc() },
    };
}

/// Returns a static diagnostic message for any `CastError`.
pub fn castErrorMessage(err: CastError): string {
    return switch (err) {
        CastError.Alignment { err: * } => "zerocopy cast failed: alignment mismatch",
        CastError.Size { err: * } => "zerocopy cast failed: size mismatch",
    };
}

/// The error type of a fallible unaligned read (`TryFromBytes::try_read_from_bytes`).
///
/// Mirrors `zerocopy::TryReadError<Src, Dst>` = `ConvertError<Infallible, SizeError, ValidityError>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TryReadError {
    /// The source was of the wrong size.
    Size { err: SizeError },
    /// The source contained invalid bit patterns for the destination type.
    Validity { err: ValidityError },
}

/// Converts a `TryReadError` into a general `ConvertError`.
pub fn tryReadErrorIntoConvertError(err: TryReadError): ConvertError {
    return switch (err) {
        TryReadError.Size { err: e } => ConvertError.Size { err: e },
        TryReadError.Validity { err: e } => ConvertError.Validity { err: e },
    };
}

/// Returns `true` if `err` is `TryReadError.Size`.
pub fn tryReadErrorIsSize(err: TryReadError): bool {
    return switch (err) {
        TryReadError.Size { err: * } => true,
        else => false,
    };
}

/// Returns `true` if `err` is `TryReadError.Validity`.
pub fn tryReadErrorIsValidity(err: TryReadError): bool {
    return switch (err) {
        TryReadError.Validity { err: * } => true,
        else => false,
    };
}

/// Returns a static diagnostic message for any `TryReadError`.
pub fn tryReadErrorMessage(err: TryReadError): string {
    return switch (err) {
        TryReadError.Size { err: * } => "zerocopy try_read failed: size mismatch",
        TryReadError.Validity { err: e } => e.reason,
    };
}

/// The error type of a fallible reference cast (`TryFromBytes::try_ref_from_bytes`).
///
/// Mirrors `zerocopy::TryCastError<Src, Dst>` = `ConvertError<AlignmentError, SizeError, ValidityError>`.
pub type TryCastError = ConvertError;

/// The error type of an alignment-guaranteed fallible cast (`Unaligned` destination).
///
/// Mirrors `zerocopy::AlignedTryCastError<Src, Dst>` = `ConvertError<Infallible, SizeError, ValidityError>`.
pub type AlignedTryCastError = TryReadError;

/// The error type returned when a zeroed heap allocation fails (`FromZeros::try_new_box_zeroed`).
///
/// Mirrors `zerocopy::AllocError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AllocError {
    /// Requested allocation size in bytes.
    pub requested_size: usize,
    /// Requested alignment in bytes.
    pub requested_align: usize,

    /// Creates a new `AllocError` with zeroed metadata (matching unit `AllocError`).
    pub static fn new(): AllocError {
        return AllocError { requested_size: 0, requested_align: 1 };
    }

    /// Creates a new `AllocError` recording the requested size and alignment.
    pub static fn withLayout(size: usize, align_val: usize): AllocError {
        return AllocError { requested_size: size, requested_align: align_val };
    }

    /// Returns a human-readable diagnostic message.
    pub fn description(): string {
        return "memory allocation failed";
    }
}

impl ErrorSource for AllocError {
    fn errorCode(): string {
        return "E_ZEROCOPY_ALLOC";
    }

    fn errorMessage(): string {
        return "memory allocation failed";
    }

    fn isAlignmentError(): bool {
        return false;
    }

    fn isSizeError(): bool {
        return false;
    }

    fn isValidityError(): bool {
        return false;
    }
}

/// Feature-gated helper indicating whether heap allocation errors are active.
@cfg(FEATURE_ALLOC)
pub fn allocErrorSupported(): bool {
    return true;
}

/// Feature-gated helper converting a `CastError` into a standard error code integer.
@cfg(FEATURE_STD)
pub fn castErrorToErrno(err: CastError): i32 {
    return switch (err) {
        CastError.Alignment { err: * } => 22,
        CastError.Size { err: * } => 34,
    };
}

/// Feature-gated helper converting a `ConvertError` into a standard error code integer.
@cfg(FEATURE_STD)
pub fn convertErrorToErrno(err: ConvertError): i32 {
    return switch (err) {
        ConvertError.Alignment { err: * } => 22,
        ConvertError.Size { err: * } => 34,
        ConvertError.Validity { err: * } => 84,
    };
}

/// Generic result wrapper for operations returning a value or a `CastError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CastResult<T> {
    pub ok: bool,
    pub value: T,
    pub err: CastError,

    /// Constructs a successful `CastResult`.
    pub static fn fromOk(val: T): CastResult<T> {
        return CastResult<T> {
            ok: true,
            value: val,
            err: CastError.Size { err: SizeError.new(0, 0) },
        };
    }

    /// Constructs a failed `CastResult` carrying `err` and a fallback value.
    pub static fn fromErr(err: CastError, fallback: T): CastResult<T> {
        return CastResult<T> {
            ok: false,
            value: fallback,
            err: err,
        };
    }

    /// Returns `true` if the cast succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if the cast failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Returns the value if successful, or `null` otherwise.
    pub fn unwrapOrNull(): T? {
        if (!_.ok) { return null; }
        return _.value;
    }

    /// Returns the `CastError` if failed, or `null` otherwise.
    pub fn unwrapErrOrNull(): CastError? {
        if (_.ok) { return null; }
        return _.err;
    }
}

/// Generic result wrapper for operations returning a value or a `ConvertError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ConvertResult<T> {
    pub ok: bool,
    pub value: T,
    pub err: ConvertError,

    /// Constructs a successful `ConvertResult`.
    pub static fn fromOk(val: T): ConvertResult<T> {
        return ConvertResult<T> {
            ok: true,
            value: val,
            err: ConvertError.Size { err: SizeError.new(0, 0) },
        };
    }

    /// Constructs a failed `ConvertResult` carrying `err` and a fallback value.
    pub static fn fromErr(err: ConvertError, fallback: T): ConvertResult<T> {
        return ConvertResult<T> {
            ok: false,
            value: fallback,
            err: err,
        };
    }

    /// Returns `true` if the conversion succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if the conversion failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Returns the value if successful, or `null` otherwise.
    pub fn unwrapOrNull(): T? {
        if (!_.ok) { return null; }
        return _.value;
    }

    /// Returns the `ConvertError` if failed, or `null` otherwise.
    pub fn unwrapErrOrNull(): ConvertError? {
        if (_.ok) { return null; }
        return _.err;
    }
}

/// Generic result wrapper for operations returning a value or a `TryReadError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryReadResult<T> {
    pub ok: bool,
    pub value: T,
    pub err: TryReadError,

    /// Constructs a successful `TryReadResult`.
    pub static fn fromOk(val: T): TryReadResult<T> {
        return TryReadResult<T> {
            ok: true,
            value: val,
            err: TryReadError.Size { err: SizeError.new(0, 0) },
        };
    }

    /// Constructs a failed `TryReadResult` carrying `err` and a fallback value.
    pub static fn fromErr(err: TryReadError, fallback: T): TryReadResult<T> {
        return TryReadResult<T> {
            ok: false,
            value: fallback,
            err: err,
        };
    }

    /// Returns `true` if the read succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if the read failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Returns the value if successful, or `null` otherwise.
    pub fn unwrapOrNull(): T? {
        if (!_.ok) { return null; }
        return _.value;
    }

    /// Returns the `TryReadError` if failed, or `null` otherwise.
    pub fn unwrapErrOrNull(): TryReadError? {
        if (_.ok) { return null; }
        return _.err;
    }
}

/// Generic result wrapper for operations returning a value or a `SizeError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeResult<T> {
    pub ok: bool,
    pub value: T,
    pub err: SizeError,

    /// Constructs a successful `SizeResult`.
    pub static fn fromOk(val: T): SizeResult<T> {
        return SizeResult<T> {
            ok: true,
            value: val,
            err: SizeError.new(0, 0),
        };
    }

    /// Constructs a failed `SizeResult`.
    pub static fn fromErr(err: SizeError, fallback: T): SizeResult<T> {
        return SizeResult<T> {
            ok: false,
            value: fallback,
            err: err,
        };
    }

    /// Returns `true` if the operation succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if the operation failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Returns the value if successful, or `null` otherwise.
    pub fn unwrapOrNull(): T? {
        if (!_.ok) { return null; }
        return _.value;
    }

    /// Returns the `SizeError` if failed, or `null` otherwise.
    pub fn unwrapErrOrNull(): SizeError? {
        if (_.ok) { return null; }
        return _.err;
    }
}

/// Generic result wrapper for operations returning a value or an `AllocError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AllocResult<T> {
    pub ok: bool,
    pub value: T,
    pub err: AllocError,

    /// Constructs a successful `AllocResult`.
    pub static fn fromOk(val: T): AllocResult<T> {
        return AllocResult<T> {
            ok: true,
            value: val,
            err: AllocError.new(),
        };
    }

    /// Constructs a failed `AllocResult`.
    pub static fn fromErr(err: AllocError, fallback: T): AllocResult<T> {
        return AllocResult<T> {
            ok: false,
            value: fallback,
            err: err,
        };
    }

    /// Returns `true` if the allocation succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if the allocation failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Returns the value if successful, or `null` otherwise.
    pub fn unwrapOrNull(): T? {
        if (!_.ok) { return null; }
        return _.value;
    }

    /// Returns the `AllocError` if failed, or `null` otherwise.
    pub fn unwrapErrOrNull(): AllocError? {
        if (_.ok) { return null; }
        return _.err;
    }
}

// ============================================================================
// Extended Error Inspection, Mapping, and Diagnostic Counters
// ============================================================================

/// Returns `true` if `err` is `CastError.Alignment`.
pub fn castErrorIsAlignment(err: CastError): bool {
    return switch (err) {
        CastError.Alignment { err: * } => true,
        else => false,
    };
}

/// Returns `true` if `err` is `CastError.Size`.
pub fn castErrorIsSize(err: CastError): bool {
    return switch (err) {
        CastError.Size { err: * } => true,
        else => false,
    };
}

/// Extracts the inner `AlignmentError` from a `CastError`, or returns `null`.
pub fn castErrorAsAlignment(err: CastError): AlignmentError? {
    return switch (err) {
        CastError.Alignment { err: e } => e,
        else => null,
    };
}

/// Extracts the inner `SizeError` from a `CastError`, or returns `null`.
pub fn castErrorAsSize(err: CastError): SizeError? {
    return switch (err) {
        CastError.Size { err: e } => e,
        else => null,
    };
}

/// Extracts the inner `SizeError` from a `TryReadError`, or returns `null`.
pub fn tryReadErrorAsSize(err: TryReadError): SizeError? {
    return switch (err) {
        TryReadError.Size { err: e } => e,
        else => null,
    };
}

/// Extracts the inner `ValidityError` from a `TryReadError`, or returns `null`.
pub fn tryReadErrorAsValidity(err: TryReadError): ValidityError? {
    return switch (err) {
        TryReadError.Validity { err: e } => e,
        else => null,
    };
}

/// Replaces the recorded source metadata inside a `CastError` (`CastError::map_src`).
pub fn castErrorMapSrc(err: CastError, new_addr: usize, new_len: usize): CastError {
    return switch (err) {
        CastError.Alignment { err: e } => CastError.Alignment { err: e.mapSrc(new_addr, new_len) },
        CastError.Size { err: e } => CastError.Size { err: e.mapSrc(new_len) },
    };
}

/// Replaces the recorded source metadata inside a `ConvertError` (`ConvertError::map_src`).
pub fn convertErrorMapSrc(err: ConvertError, new_addr: usize, new_len: usize): ConvertError {
    return switch (err) {
        ConvertError.Alignment { err: e } => ConvertError.Alignment { err: e.mapSrc(new_addr, new_len) },
        ConvertError.Size { err: e } => ConvertError.Size { err: e.mapSrc(new_len) },
        ConvertError.Validity { err: e } => ConvertError.Validity { err: e.mapSrc(new_len) },
    };
}

/// Replaces the recorded source length inside a `TryReadError` (`TryReadError::map_src`).
pub fn tryReadErrorMapSrc(err: TryReadError, new_len: usize): TryReadError {
    return switch (err) {
        TryReadError.Size { err: e } => TryReadError.Size { err: e.mapSrc(new_len) },
        TryReadError.Validity { err: e } => TryReadError.Validity { err: e.mapSrc(new_len) },
    };
}

/// Strips source metadata from a `TryReadError` (`with_src(())`).
pub fn tryReadErrorWithoutSrc(err: TryReadError): TryReadError {
    return switch (err) {
        TryReadError.Size { err: e } => TryReadError.Size { err: e.withoutSrc() },
        TryReadError.Validity { err: e } => TryReadError.Validity { err: e.withoutSrc() },
    };
}

/// Diagnostic error counter tracking alignment, size, validity, and allocation errors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ZerocopyErrorStats {
    pub alignment_errors: usize,
    pub size_errors: usize,
    pub validity_errors: usize,
    pub alloc_errors: usize,

    pub static fn new(): ZerocopyErrorStats {
        return ZerocopyErrorStats {
            alignment_errors: 0,
            size_errors: 0,
            validity_errors: 0,
            alloc_errors: 0,
        };
    }

    pub fn recordConvertError(*_, err: ConvertError) {
        const k = convertErrorKind(err);
        if (k == ConvertErrorKind.Alignment) {
            _.alignment_errors = _.alignment_errors + 1;
        } else if (k == ConvertErrorKind.Size) {
            _.size_errors = _.size_errors + 1;
        } else {
            _.validity_errors = _.validity_errors + 1;
        }
    }

    pub fn recordCastError(*_, err: CastError) {
        const k = castErrorKind(err);
        if (k == CastErrorKind.Alignment) {
            _.alignment_errors = _.alignment_errors + 1;
        } else {
            _.size_errors = _.size_errors + 1;
        }
    }

    pub fn recordTryReadError(*_, err: TryReadError) {
        if (tryReadErrorIsSize(err)) {
            _.size_errors = _.size_errors + 1;
        } else {
            _.validity_errors = _.validity_errors + 1;
        }
    }

    pub fn recordAllocError(*_) {
        _.alloc_errors = _.alloc_errors + 1;
    }

    pub fn totalErrors(): usize {
        return _.alignment_errors + _.size_errors + _.validity_errors + _.alloc_errors;
    }

    pub fn reset(*_) {
        _.alignment_errors = 0;
        _.size_errors = 0;
        _.validity_errors = 0;
        _.alloc_errors = 0;
    }
}
