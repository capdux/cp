// packages/parity-scale-codec/src/error.cp
// 1:1 port of parity-scale-codec@3.7.5 `error.rs`, `decode_all.rs`, `depth_limit.rs`,
// `mem_tracking.rs` error constants and chained error formatting.

const std = @import("std");

/// Error message returned when `decodeAll` finds unconsumed trailing bytes.
pub const DECODE_ALL_ERR_MSG: []const u8 = "Input buffer has still data left after decoding!";

/// Error message returned when `DepthTrackingInput` exceeds its maximum recursion depth.
pub const DECODE_MAX_DEPTH_MSG: []const u8 = "Maximum recursion depth reached when decoding";

/// Error message returned when `MemTrackingInput` exceeds its heap memory limit.
pub const DECODE_OOM_MSG: []const u8 = "Heap memory limit exceeded while decoding";

/// Error message returned when an `Input` runs out of bytes before filling the target buffer.
pub const NOT_ENOUGH_DATA_MSG: []const u8 = "Not enough data to fill buffer";

/// Error message returned when decoding an invalid `bool` byte (neither 0 nor 1).
pub const INVALID_BOOL_MSG: []const u8 = "Invalid bool representation";

/// Error message returned when decoding an invalid `OptionBool` byte (not 0, 1, or 2).
pub const INVALID_OPTION_BOOL_MSG: []const u8 = "Invalid OptionBool representation";

/// Error message returned when decoding an invalid `Option` discriminant (neither 0 nor 1).
pub const INVALID_OPTION_MSG: []const u8 = "Invalid Option";

/// Error message returned when decoding an invalid `Result` discriminant (neither 0 nor 1).
pub const INVALID_RESULT_MSG: []const u8 = "Invalid Result";

/// Error message returned when decoding invalid UTF-8 bytes into a string.
pub const INVALID_UTF8_MSG: []const u8 = "Invalid UTF-8 sequence";

/// Error message returned when decoding a zero value into a `NonZero*` type.
pub const ZERO_VALUE_MSG: []const u8 = "cannot create non-zero number from 0";

/// Compact out-of-range error messages matching `parity-scale-codec/src/compact.rs`.
pub const U8_OUT_OF_RANGE: []const u8 = "out of range decoding Compact<u8>";
pub const U16_OUT_OF_RANGE: []const u8 = "out of range decoding Compact<u16>";
pub const U32_OUT_OF_RANGE: []const u8 = "out of range decoding Compact<u32>";
pub const U64_OUT_OF_RANGE: []const u8 = "out of range decoding Compact<u64>";
pub const U128_OUT_OF_RANGE: []const u8 = "out of range decoding Compact<u128>";

/// Maximum chained error depth stored inline without requiring heap allocation.
pub const MAX_ERROR_CHAIN_DEPTH: usize = 8;

/// Codec error type with support for chained causal descriptions, matching
/// `parity_scale_codec::Error` with the `chain-error` feature enabled.
pub struct ScaleError {
    /// Descriptions from root cause (index 0) to outermost wrapper (index `depth - 1`).
    pub chain_descs: [MAX_ERROR_CHAIN_DEPTH][]const u8,
    /// Number of valid entries in `chain_descs` (1..=MAX_ERROR_CHAIN_DEPTH).
    pub depth: usize,

    /// Create a new `ScaleError` from a static description string (`Error::from(&'static str)`).
    pub static fn fromStr(desc: []const u8): ScaleError {
        let descs: [MAX_ERROR_CHAIN_DEPTH][]const u8 = std.mem.zeroes([MAX_ERROR_CHAIN_DEPTH][]const u8);
        descs[0] = desc;
        return ScaleError {
            chain_descs: descs,
            depth: 1,
        };
    }

    /// Returns the outermost error description.
    pub fn description(): []const u8 {
        if (_.depth == 0) return "Codec error";
        return _.chain_descs[_.depth - 1];
    }

    /// Returns the root cause description (bottom of the error chain).
    pub fn rootCause(): []const u8 {
        if (_.depth == 0) return "Codec error";
        return _.chain_descs[0];
    }

    /// Chain a new outer error description on top of the existing error (`Error::chain`).
    pub fn chain(desc: []const u8): ScaleError {
        let descs: [MAX_ERROR_CHAIN_DEPTH][]const u8 = std.mem.zeroes([MAX_ERROR_CHAIN_DEPTH][]const u8);
        let copy_len = _.depth;
        if (copy_len >= MAX_ERROR_CHAIN_DEPTH) {
            copy_len = MAX_ERROR_CHAIN_DEPTH - 1;
        }
        let i: usize = 0;
        while (i < copy_len) {
            descs[i] = _.chain_descs[i];
            i += 1;
        }
        descs[copy_len] = desc;
        return ScaleError {
            chain_descs: descs,
            depth: copy_len + 1,
        };
    }

    /// Returns the immediate underlying cause (`std::error::Error::source`), or `null` if none.
    pub fn source(): ScaleError? {
        if (_.depth <= 1) return null;
        let descs: [MAX_ERROR_CHAIN_DEPTH][]const u8 = std.mem.zeroes([MAX_ERROR_CHAIN_DEPTH][]const u8);
        let i: usize = 0;
        while (i < _.depth - 1) {
            descs[i] = _.chain_descs[i];
            i += 1;
        }
        return ScaleError {
            chain_descs: descs,
            depth: _.depth - 1,
        };
    }

    /// Equality check comparing the full error chain.
    pub fn eql(other: ScaleError): bool {
        if (_.depth != other.depth) return false;
        let i: usize = 0;
        while (i < _.depth) {
            if (!std.mem.eql(u8, _.chain_descs[i], other.chain_descs[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Format this error with tab-indented causal chain, matching Parity's `Display` impl:
    /// `"final type:\n\twrap cause:\n\t\troot cause\n"`.
    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        if (_.depth == 0) {
            try out.appendSlice(allocator, "Codec error");
            return out.toOwnedSlice(allocator);
        }

        let indent: usize = 0;
        while (indent < _.depth) {
            let t: usize = 0;
            while (t < indent) {
                try out.append(allocator, '\t');
                t += 1;
            }
            const idx = _.depth - 1 - indent;
            try out.appendSlice(allocator, _.chain_descs[idx]);
            if (idx > 0) {
                try out.appendSlice(allocator, ":\n");
            } else if (indent != 0) {
                try out.append(allocator, '\n');
            }
            indent += 1;
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Convenience result container for `u8` decode results.
pub struct DecodeU8Result {
    pub value: u8?,
    pub err: ScaleError?,

    pub static fn ok(v: u8): DecodeU8Result {
        return DecodeU8Result { value: v, err: null };
    }

    pub static fn fail(e: ScaleError): DecodeU8Result {
        return DecodeU8Result { value: null, err: e };
    }

    pub fn isOk(): bool {
        return _.value != null;
    }
}

/// Convenience result container for `u16` decode results.
pub struct DecodeU16Result {
    pub value: u16?,
    pub err: ScaleError?,

    pub static fn ok(v: u16): DecodeU16Result {
        return DecodeU16Result { value: v, err: null };
    }

    pub static fn fail(e: ScaleError): DecodeU16Result {
        return DecodeU16Result { value: null, err: e };
    }

    pub fn isOk(): bool {
        return _.value != null;
    }
}

/// Convenience result container for `u32` decode results.
pub struct DecodeU32Result {
    pub value: u32?,
    pub err: ScaleError?,

    pub static fn ok(v: u32): DecodeU32Result {
        return DecodeU32Result { value: v, err: null };
    }

    pub static fn fail(e: ScaleError): DecodeU32Result {
        return DecodeU32Result { value: null, err: e };
    }

    pub fn isOk(): bool {
        return _.value != null;
    }
}

/// Convenience result container for `u64` decode results.
pub struct DecodeU64Result {
    pub value: u64?,
    pub err: ScaleError?,

    pub static fn ok(v: u64): DecodeU64Result {
        return DecodeU64Result { value: v, err: null };
    }

    pub static fn fail(e: ScaleError): DecodeU64Result {
        return DecodeU64Result { value: null, err: e };
    }

    pub fn isOk(): bool {
        return _.value != null;
    }
}

/// Convenience result container for `u128` decode results.
pub struct DecodeU128Result {
    pub value: u128?,
    pub err: ScaleError?,

    pub static fn ok(v: u128): DecodeU128Result {
        return DecodeU128Result { value: v, err: null };
    }

    pub static fn fail(e: ScaleError): DecodeU128Result {
        return DecodeU128Result { value: null, err: e };
    }

    pub fn isOk(): bool {
        return _.value != null;
    }
}

/// Convenience result container for `usize` decode results.
pub struct DecodeUsizeResult {
    pub value: usize?,
    pub err: ScaleError?,

    pub static fn ok(v: usize): DecodeUsizeResult {
        return DecodeUsizeResult { value: v, err: null };
    }

    pub static fn fail(e: ScaleError): DecodeUsizeResult {
        return DecodeUsizeResult { value: null, err: e };
    }

    pub fn isOk(): bool {
        return _.value != null;
    }
}

/// Convenience result container for `bool` decode results.
pub struct DecodeBoolResult {
    pub value: bool?,
    pub err: ScaleError?,

    pub static fn ok(v: bool): DecodeBoolResult {
        return DecodeBoolResult { value: v, err: null };
    }

    pub static fn fail(e: ScaleError): DecodeBoolResult {
        return DecodeBoolResult { value: null, err: e };
    }

    pub fn isOk(): bool {
        return _.value != null;
    }
}

/// Convenience result container for allocated byte-slice / string decode results.
pub struct DecodeBytesResult {
    pub value: ([]u8)?,
    pub err: ScaleError?,

    pub static fn ok(v: []u8): DecodeBytesResult {
        return DecodeBytesResult { value: v, err: null };
    }

    pub static fn fail(e: ScaleError): DecodeBytesResult {
        return DecodeBytesResult { value: null, err: e };
    }

    pub fn isOk(): bool {
        return _.value != null;
    }
}
