// Source: crates.io/prost (https://github.com/tokio-rs/prost)
// Protobuf encoding and decoding errors (1:1 port of prost/src/error.rs).

/// Feature flag corresponding to Cargo `feature = "std"`.
pub const FEATURE_STD: bool = true;

/// Feature flag corresponding to Cargo `not(feature = "no-recursion-limit")`.
pub const FEATURE_RECURSION_LIMIT: bool = true;

/// Feature flag corresponding to Cargo `feature = "derive"`.
pub const FEATURE_DERIVE: bool = true;

/// Maximum location frames retained in a `DecodeError` stack without heap allocation.
pub const MAX_DECODE_ERROR_STACK: usize = 32;

/// A `(message, field)` location frame identifying where Protobuf decoding failed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecodeLocation {
    /// Name of the enclosing Protobuf message type.
    pub message: string = "";
    /// Name of the field within the message where decoding failed.
    pub field: string = "";

    /// Creates a new `DecodeLocation` pair.
    pub static fn new(message: string, field: string): DecodeLocation {
        return DecodeLocation{ message: message, field: field };
    }

    /// Checks byte-wise equality of two location frames.
    pub fn equals(other: DecodeLocation): bool {
        return str_eql(_.message, other.message) && str_eql(_.field, other.field);
    }
}

/// Common error trait implemented by `DecodeError`, `EncodeError`, and `UnknownEnumValue`.
pub trait ProstError {
    /// Writes a human-readable Display representation into `out`, returning bytes written.
    fn display_to(out: []u8): usize;
    /// Returns the short root-cause description string.
    fn error_message(): string;
}

/// Helper: byte-wise string equality without requiring heap allocation.
pub fn str_eql(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Helper: copies `src` bytes into `out[pos..]`, truncating safely if `out` is full.
pub fn write_str_into(out: []u8, pos: usize, src: string): usize {
    let p: usize = pos;
    let i: usize = 0;
    while (i < src.len && p < out.len) {
        out[p] = src[i];
        p += 1;
        i += 1;
    }
    return p;
}

/// Helper: formats an unsigned `usize` in decimal ASCII into `out[pos..]`.
pub fn write_usize_into(out: []u8, pos: usize, value: usize): usize {
    let digits: [24]u8 = [0; 24];
    let count: usize = 0;
    let v: usize = value;
    if (v == 0) {
        digits[0] = 48;
        count = 1;
    } else {
        while (v > 0 && count < 24) {
            digits[count] = ((v % 10) + 48) as u8;
            v /= 10;
            count += 1;
        }
    }
    let p: usize = pos;
    let i: usize = count;
    while (i > 0 && p < out.len) {
        i -= 1;
        out[p] = digits[i];
        p += 1;
    }
    return p;
}

/// Helper: formats a signed `i32` in decimal ASCII into `out[pos..]`.
pub fn write_i32_into(out: []u8, pos: usize, value: i32): usize {
    let p: usize = pos;
    let mag: usize = 0;
    if (value < 0) {
        if (p < out.len) {
            out[p] = 45; // '-'
            p += 1;
        }
        let v64: i64 = -(value as i64);
        mag = v64 as usize;
    } else {
        mag = value as usize;
    }
    return write_usize_into(out, p, mag);
}

/// A Protobuf message decoding error.
///
/// `DecodeError` indicates that the input buffer does not contain a valid
/// Protobuf message. The error details should be considered 'best effort': in
/// general it is not possible to exactly pinpoint why data is malformed.
@[Copy, Clone, Debug]
pub struct DecodeError {
    /// A 'best effort' root cause description.
    pub description: string = "";
    /// A stack of `(message, field)` name pairs identifying the specific
    /// message type and field where decoding failed, one entry per nesting level.
    pub stack: [32]DecodeLocation = [DecodeLocation{ message: "", field: "" }; 32];
    /// Number of valid entries currently stored in `stack`.
    pub stack_len: usize = 0;

    /// Creates a new `DecodeError` with a 'best effort' root cause description.
    ///
    /// Meant to be used only by `Message` implementations.
    pub static fn new(description: string): DecodeError {
        return DecodeError{
            description: description,
            stack: [DecodeLocation{ message: "", field: "" }; 32],
            stack_len: 0,
        };
    }

    /// Creates a new `DecodeError` pre-populated with a single `(message, field)` frame.
    pub static fn with_location(description: string, message: string, field: string): DecodeError {
        let e = DecodeError.new(description);
        e.push(message, field);
        return e;
    }

    /// Pushes a `(message, field)` name location pair onto the location stack.
    ///
    /// Meant to be used only by `Message` implementations.
    pub fn push(*_, message: string, field: string) {
        if (_.stack_len < MAX_DECODE_ERROR_STACK) {
            _.stack[_.stack_len] = DecodeLocation.new(message, field);
            _.stack_len += 1;
        }
    }

    /// Returns the number of nested `(message, field)` frames recorded.
    pub fn depth(): usize {
        return _.stack_len;
    }

    /// Returns the `index`-th location frame on the stack, if within bounds.
    pub fn frame(index: usize): DecodeLocation? {
        if (index >= _.stack_len) {
            return null;
        }
        return _.stack[index];
    }

    /// Returns the root cause description string.
    pub fn reason(): string {
        return _.description;
    }

    /// Compares two `DecodeError` instances for structural equality (matching `PartialEq`/`Eq`).
    pub fn equals(other: DecodeError): bool {
        if (!str_eql(_.description, other.description)) {
            return false;
        }
        if (_.stack_len != other.stack_len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.stack_len) {
            if (!_.stack[i].equals(other.stack[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Formats this error matching Rust `impl fmt::Display for DecodeError`:
    /// `"failed to decode Protobuf message: <msg>.<field>: <description>"`.
    pub fn format_display(out: []u8): usize {
        let pos: usize = write_str_into(out, 0, "failed to decode Protobuf message: ");
        let i: usize = 0;
        while (i < _.stack_len) {
            pos = write_str_into(out, pos, _.stack[i].message);
            pos = write_str_into(out, pos, ".");
            pos = write_str_into(out, pos, _.stack[i].field);
            pos = write_str_into(out, pos, ": ");
            i += 1;
        }
        pos = write_str_into(out, pos, _.description);
        return pos;
    }

    /// Formats this error matching Rust `impl fmt::Debug for DecodeError`.
    pub fn format_debug(out: []u8): usize {
        let pos: usize = write_str_into(out, 0, "DecodeError { description: \"");
        pos = write_str_into(out, pos, _.description);
        pos = write_str_into(out, pos, "\", stack: [");
        let i: usize = 0;
        while (i < _.stack_len) {
            if (i > 0) {
                pos = write_str_into(out, pos, ", ");
            }
            pos = write_str_into(out, pos, "(\"");
            pos = write_str_into(out, pos, _.stack[i].message);
            pos = write_str_into(out, pos, "\", \"");
            pos = write_str_into(out, pos, _.stack[i].field);
            pos = write_str_into(out, pos, "\")");
            i += 1;
        }
        pos = write_str_into(out, pos, "] }");
        return pos;
    }
}

impl ProstError for DecodeError {
    fn display_to(out: []u8): usize {
        return _.format_display(out);
    }

    fn error_message(): string {
        return _.description;
    }
}

/// A Protobuf message encoding error.
///
/// `EncodeError` always indicates that a message failed to encode because the
/// provided buffer had insufficient capacity. Message encoding is otherwise
/// infallible.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct EncodeError {
    /// Required buffer capacity in bytes.
    pub required: usize = 0;
    /// Remaining buffer capacity at the time of encoding.
    pub remaining: usize = 0;

    /// Creates a new `EncodeError`.
    pub static fn new(required: usize, remaining: usize): EncodeError {
        return EncodeError{ required: required, remaining: remaining };
    }

    /// Returns the required buffer capacity to encode the message.
    pub fn required_capacity(): usize {
        return _.required;
    }

    /// Returns the remaining length in the provided buffer at the time of encoding.
    pub fn remaining_capacity(): usize {
        return _.remaining;
    }

    /// Compares two `EncodeError` values for equality.
    pub fn equals(other: EncodeError): bool {
        return _.required == other.required && _.remaining == other.remaining;
    }

    /// Formats this error matching Rust `impl fmt::Display for EncodeError`.
    pub fn format_display(out: []u8): usize {
        let pos: usize = write_str_into(
            out,
            0,
            "failed to encode Protobuf message; insufficient buffer capacity (required: ",
        );
        pos = write_usize_into(out, pos, _.required);
        pos = write_str_into(out, pos, ", remaining: ");
        pos = write_usize_into(out, pos, _.remaining);
        pos = write_str_into(out, pos, ")");
        return pos;
    }
}

impl ProstError for EncodeError {
    fn display_to(out: []u8): usize {
        return _.format_display(out);
    }

    fn error_message(): string {
        return "insufficient buffer capacity";
    }
}

/// An error indicating that an unknown enumeration value was encountered.
///
/// The Protobuf spec mandates that enumeration value sets are 'open', so this
/// error's value represents an integer value unrecognized by the
/// presently used enum definition.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct UnknownEnumValue {
    /// The unrecognized raw integer value.
    pub value: i32 = 0;

    /// Creates a new `UnknownEnumValue` wrapping `value`.
    pub static fn new(value: i32): UnknownEnumValue {
        return UnknownEnumValue{ value: value };
    }

    /// Returns the underlying integer value.
    pub fn raw(): i32 {
        return _.value;
    }

    /// Compares two `UnknownEnumValue` errors for equality.
    pub fn equals(other: UnknownEnumValue): bool {
        return _.value == other.value;
    }

    /// Formats this error matching Rust `impl fmt::Display for UnknownEnumValue`.
    pub fn format_display(out: []u8): usize {
        let pos: usize = write_str_into(out, 0, "unknown enumeration value ");
        pos = write_i32_into(out, pos, _.value);
        return pos;
    }
}

impl ProstError for UnknownEnumValue {
    fn display_to(out: []u8): usize {
        return _.format_display(out);
    }

    fn error_message(): string {
        return "unknown enumeration value";
    }
}

/// Standard I/O error classification mirroring `std::io::ErrorKind`.
@cfg(FEATURE_STD)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ProstIoErrorKind {
    InvalidData,
    InvalidInput,
    UnexpectedEof,
    Other,
}

/// Lightweight I/O error wrapper mirroring `std::io::Error` conversions under `feature = "std"`.
@cfg(FEATURE_STD)
@[Copy, Clone, Debug]
pub struct ProstIoError {
    pub kind: ProstIoErrorKind = .Other;
    pub message: string = "";

    /// Converts a `DecodeError` into a `ProstIoError` with `InvalidData` kind
    /// (1:1 port of `impl From<DecodeError> for std::io::Error`).
    pub static fn from_decode_error(error: DecodeError): ProstIoError {
        return ProstIoError{ kind: .InvalidData, message: error.description };
    }

    /// Converts an `EncodeError` into a `ProstIoError` with `InvalidInput` kind
    /// (1:1 port of `impl From<EncodeError> for std::io::Error`).
    pub static fn from_encode_error(error: EncodeError): ProstIoError {
        * = error.required;
        return ProstIoError{
            kind: .InvalidInput,
            message: "failed to encode Protobuf message; insufficient buffer capacity",
        };
    }
}

/// Generic result carrying either a decoded value `T` or a `DecodeError`.
pub struct DecodeResult<T> {
    pub is_ok: bool;
    pub value: T;
    pub err: DecodeError;

    /// Constructs a successful `DecodeResult`.
    pub static fn ok(value: T): DecodeResult<T> {
        return DecodeResult<T>{
            is_ok: true,
            value: value,
            err: DecodeError.new(""),
        };
    }

    /// Constructs a failed `DecodeResult`.
    pub static fn fail(error: DecodeError, fallback: T): DecodeResult<T> {
        return DecodeResult<T>{
            is_ok: false,
            value: fallback,
            err: error,
        };
    }

    /// Returns true if this result holds an error.
    pub fn is_err(): bool {
        return !_.is_ok;
    }

    /// Returns the inner value or `default_val` when failed.
    pub fn unwrap_or(default_val: T): T {
        if (_.is_ok) {
            return _.value;
        }
        return default_val;
    }
}

/// Unit decode outcome (`Result<(), DecodeError>`).
@[Copy, Clone, Debug]
pub struct DecodeStatus {
    pub is_ok: bool = true;
    pub err: DecodeError = DecodeError.new("");

    /// Constructs an `Ok(())` decode status.
    pub static fn ok(): DecodeStatus {
        return DecodeStatus{ is_ok: true, err: DecodeError.new("") };
    }

    /// Constructs an `Err(DecodeError)` decode status.
    pub static fn fail(error: DecodeError): DecodeStatus {
        return DecodeStatus{ is_ok: false, err: error };
    }

    /// Constructs an `Err(DecodeError::new(msg))` decode status.
    pub static fn fail_msg(msg: string): DecodeStatus {
        return DecodeStatus{ is_ok: false, err: DecodeError.new(msg) };
    }

    /// Returns true if decoding failed.
    pub fn is_err(): bool {
        return !_.is_ok;
    }

    /// Pushes a `(message, field)` location frame onto the error if failed.
    pub fn push_context(*_, message: string, field: string) {
        if (!_.is_ok) {
            _.err.push(message, field);
        }
    }
}

/// Unit encode outcome (`Result<(), EncodeError>`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct EncodeStatus {
    pub is_ok: bool = true;
    pub err: EncodeError = EncodeError.new(0, 0);

    /// Constructs an `Ok(())` encode status.
    pub static fn ok(): EncodeStatus {
        return EncodeStatus{ is_ok: true, err: EncodeError.new(0, 0) };
    }

    /// Constructs an `Err(EncodeError)` encode status.
    pub static fn fail(error: EncodeError): EncodeStatus {
        return EncodeStatus{ is_ok: false, err: error };
    }

    /// Returns true if encoding failed.
    pub fn is_err(): bool {
        return !_.is_ok;
    }
}
