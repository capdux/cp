// faster-hex/src/serde.cp — Hex serialization/deserialization wire policy adapters.
// Ported 1:1 from crates.io/faster-hex@2.1.0 `src/serde.rs`.

import { HexError } from "./error.cp";
import { CheckCase } from "./tables.cp";
import { OwnedHexString, hexEncodeCustom } from "./encode.cp";
import {
    DecodeArrayResult,
    hexDecodeWithCase,
    hexDecodeArrayWithCase,
} from "./decode.cp";

/// Discriminant for errors returned by hex Serde adapters.
pub enum SerdeErrorKind {
    /// Required `"0x"` prefix was missing (note: `"0X"` is rejected per upstream contract).
    InvalidPrefix,
    /// Hex payload after prefix has an odd length.
    InvalidLength,
    /// Decoded byte length exceeds `max_bytes` in `deserializeBounded`.
    ExceedsMaxBytes,
    /// Underlying hex codec error (`InvalidChar`, `LengthMismatch`, `Overflow`, etc.).
    CodecError,
}

/// Structured error returned by `faster-hex` Serde policy adapters.
pub struct SerdeError {
    /// Error category.
    pub kind: SerdeErrorKind,
    /// Maximum allowed decoded bytes (`ExceedsMaxBytes`).
    pub max_bytes: usize,
    /// Actual decoded bytes (`ExceedsMaxBytes`).
    pub actual_bytes: usize,
    /// Underlying `HexError` (`CodecError`).
    pub codec: HexError,

    /// Constructs `InvalidPrefix`.
    pub static fn invalidPrefix(): SerdeError {
        return SerdeError {
            kind: SerdeErrorKind.InvalidPrefix,
            max_bytes: 0,
            actual_bytes: 0,
            codec: HexError.oddLength(),
        };
    }

    /// Constructs `InvalidLength`.
    pub static fn invalidLength(): SerdeError {
        return SerdeError {
            kind: SerdeErrorKind.InvalidLength,
            max_bytes: 0,
            actual_bytes: 0,
            codec: HexError.oddLength(),
        };
    }

    /// Constructs `ExceedsMaxBytes`.
    pub static fn exceedsMaxBytes(limit: usize, actual: usize): SerdeError {
        return SerdeError {
            kind: SerdeErrorKind.ExceedsMaxBytes,
            max_bytes: limit,
            actual_bytes: actual,
            codec: HexError.oddLength(),
        };
    }

    /// Wraps a `HexError`.
    pub static fn fromCodec(e: HexError): SerdeError {
        return SerdeError {
            kind: SerdeErrorKind.CodecError,
            max_bytes: 0,
            actual_bytes: 0,
            codec: e,
        };
    }

    /// Formats a human-readable diagnostic message matching upstream `src/serde.rs`.
    pub fn toDisplayString(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .InvalidPrefix => try std.fmt.allocPrint(allocator, "invalid prefix", .{}),
            .InvalidLength => try std.fmt.allocPrint(allocator, "invalid length", .{}),
            .ExceedsMaxBytes => try std.fmt.allocPrint(
                allocator,
                "expected at most {d} decoded bytes, got {d}",
                .{ _.max_bytes, _.actual_bytes },
            ),
            .CodecError => try _.codec.toDisplayString(allocator),
        };
    }
}

/// Wire format policy controlling `0x` prefix and letter-case behavior.
pub struct SerdePolicy {
    /// When `true`, serialization writes `"0x"` and deserialization requires exact `"0x"`.
    pub with_prefix: bool,
    /// Case policy: `Upper` serializes uppercase and requires uppercase; `Lower` serializes
    /// lowercase and requires lowercase; `None` serializes lowercase and accepts either case.
    pub case_policy: CheckCase,
}

/// Default policy: `"0x"` prefix, lowercase serialization, either-case deserialization.
pub const POLICY_WITHPFX_IGNORECASE: SerdePolicy = SerdePolicy {
    with_prefix: true,
    case_policy: CheckCase.None,
};

/// No prefix, lowercase serialization, either-case deserialization.
pub const POLICY_NOPFX_IGNORECASE: SerdePolicy = SerdePolicy {
    with_prefix: false,
    case_policy: CheckCase.None,
};

/// `"0x"` prefix, lowercase serialization, lowercase-only deserialization.
pub const POLICY_WITHPFX_LOWERCASE: SerdePolicy = SerdePolicy {
    with_prefix: true,
    case_policy: CheckCase.Lower,
};

/// No prefix, lowercase serialization, lowercase-only deserialization.
pub const POLICY_NOPFX_LOWERCASE: SerdePolicy = SerdePolicy {
    with_prefix: false,
    case_policy: CheckCase.Lower,
};

/// `"0x"` prefix, uppercase serialization, uppercase-only deserialization.
pub const POLICY_WITHPFX_UPPERCASE: SerdePolicy = SerdePolicy {
    with_prefix: true,
    case_policy: CheckCase.Upper,
};

/// No prefix, uppercase serialization, uppercase-only deserialization.
pub const POLICY_NOPFX_UPPERCASE: SerdePolicy = SerdePolicy {
    with_prefix: false,
    case_policy: CheckCase.Upper,
};

/// Result of deserializing a hex string into an owned byte vector.
pub struct SerdeBytesResult {
    pub ok: bool,
    pub data: std.ArrayList(u8),
    pub allocator: std.mem.Allocator,
    pub err: SerdeError,

    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn asSlice(): []const u8 {
        return _.data.items;
    }
}

/// Result of deserializing an optional hex string (`Option<Vec<u8>>`).
pub struct SerdeOptionBytesResult {
    pub ok: bool,
    pub has_value: bool,
    pub data: std.ArrayList(u8),
    pub allocator: std.mem.Allocator,
    pub err: SerdeError,

    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isSome(): bool {
        return _.ok && _.has_value;
    }

    pub fn isNone(): bool {
        return _.ok && !_.has_value;
    }

    pub fn asSlice(): []const u8 {
        return _.data.items;
    }
}

/// Result of deserializing a fixed-size byte array (`[u8; N]`).
pub fn SerdeArrayResult(comptime N: usize): type {
    return struct {
        pub ok: bool,
        pub bytes: [N]u8,
        pub err: SerdeError,

        pub fn isOk(): bool {
            return _.ok;
        }

        pub fn unwrap(): [N]u8 {
            if (!_.ok) {
                @panic("called unwrap() on failed SerdeArrayResult");
            }
            return _.bytes;
        }
    };
}

/// Result of deserializing an optional fixed-size byte array (`Option<[u8; N]>`).
pub fn SerdeOptionArrayResult(comptime N: usize): type {
    return struct {
        pub ok: bool,
        pub has_value: bool,
        pub bytes: [N]u8,
        pub err: SerdeError,

        pub fn isOk(): bool {
            return _.ok;
        }

        pub fn isSome(): bool {
            return _.ok && _.has_value;
        }

        pub fn isNone(): bool {
            return _.ok && !_.has_value;
        }
    };
}

// ============================================================================
// Core Policy Serialization & Deserialization Engine
// ============================================================================

/// Serializes `src` according to `policy` into an owned UTF-8 hex string.
///
/// Mirrors `serde::internal::serialize`. Uses a 132-byte stack buffer for inputs <= 65 bytes
/// (including H520 + `"0x"`) before writing to the output string.
pub fn serializeWithPolicy(
    allocator: std.mem.Allocator,
    src: []const u8,
    policy: SerdePolicy,
): OwnedHexString {
    const pfx_len: usize = if (policy.with_prefix) 2 else 0;
    const mul_res = @mulWithOverflow(src.len, 2);
    if (mul_res[1] != 0) @panic("encoded length overflow");
    const add_res = @addWithOverflow(mul_res[0], pfx_len);
    if (add_res[1] != 0) @panic("encoded length overflow");
    const total_len = add_res[0];

    let list: std.ArrayList(u8) = .empty;
    list.resize(allocator, total_len) catch @panic("faster-hex out of memory");
    if (policy.with_prefix) {
        list.items[0] = '0';
        list.items[1] = 'x';
    }
    const upper = policy.case_policy == CheckCase.Upper;
    const res = hexEncodeCustom(src, list.items[pfx_len..total_len], upper);
    * = res.unwrap();
    return OwnedHexString {
        buf: list,
        allocator: allocator,
    };
}

/// Serializes an optional byte slice according to `policy`, returning `null` for `null`.
pub fn serializeOptionWithPolicy(
    allocator: std.mem.Allocator,
    maybe_src: ([]const u8)?,
    policy: SerdePolicy,
): OwnedHexString? {
    if (src := maybe_src) {
        return serializeWithPolicy(allocator, src, policy);
    }
    return null;
}

/// Strips optional `"0x"` prefix and validates even payload length (`serde::internal::payload`).
pub struct PayloadSliceResult {
    pub ok: bool,
    pub slice: []const u8,
    pub err: SerdeError,
}

pub fn extractPayload(text: []const u8, with_prefix: bool): PayloadSliceResult {
    let body = text;
    if (with_prefix) {
        if (text.len < 2 || text[0] != '0' || text[1] != 'x') {
            return PayloadSliceResult {
                ok: false,
                slice: text[0..0],
                err: SerdeError.invalidPrefix(),
            };
        }
        body = text[2..];
    }
    if ((body.len & 1) != 0) {
        return PayloadSliceResult {
            ok: false,
            slice: text[0..0],
            err: SerdeError.invalidLength(),
        };
    }
    return PayloadSliceResult {
        ok: true,
        slice: body,
        err: SerdeError.invalidLength(),
    };
}

/// Deserializes `text` according to `policy`, rejecting decoded outputs exceeding `max_bytes`.
pub fn deserializeBoundedWithPolicy(
    allocator: std.mem.Allocator,
    text: []const u8,
    policy: SerdePolicy,
    max_bytes: usize,
): SerdeBytesResult {
    const p = extractPayload(text, policy.with_prefix);
    if (!p.ok) {
        return SerdeBytesResult {
            ok: false,
            data: .empty,
            allocator: allocator,
            err: p.err,
        };
    }
    const decoded_len = p.slice.len / 2;
    if (decoded_len > max_bytes) {
        return SerdeBytesResult {
            ok: false,
            data: .empty,
            allocator: allocator,
            err: SerdeError.exceedsMaxBytes(max_bytes, decoded_len),
        };
    }
    let list: std.ArrayList(u8) = .empty;
    list.resize(allocator, decoded_len) catch @panic("faster-hex out of memory");
    const dec_res = hexDecodeWithCase(p.slice, list.items, policy.case_policy);
    if (!dec_res.ok) {
        list.deinit(allocator);
        return SerdeBytesResult {
            ok: false,
            data: .empty,
            allocator: allocator,
            err: SerdeError.fromCodec(dec_res.err),
        };
    }
    return SerdeBytesResult {
        ok: true,
        data: list,
        allocator: allocator,
        err: SerdeError.invalidLength(),
    };
}

/// Deserializes `text` according to `policy` without a decoded byte limit.
pub fn deserializeWithPolicy(
    allocator: std.mem.Allocator,
    text: []const u8,
    policy: SerdePolicy,
): SerdeBytesResult {
    return deserializeBoundedWithPolicy(allocator, text, policy, std.math.maxInt(usize));
}

/// Deserializes an optional hex string according to `policy` with a `max_bytes` bound.
pub fn deserializeOptionBoundedWithPolicy(
    allocator: std.mem.Allocator,
    maybe_text: ([]const u8)?,
    policy: SerdePolicy,
    max_bytes: usize,
): SerdeOptionBytesResult {
    if (text := maybe_text) {
        const res = deserializeBoundedWithPolicy(allocator, text, policy, max_bytes);
        if (!res.ok) {
            return SerdeOptionBytesResult {
                ok: false,
                has_value: false,
                data: .empty,
                allocator: allocator,
                err: res.err,
            };
        }
        return SerdeOptionBytesResult {
            ok: true,
            has_value: true,
            data: res.data,
            allocator: allocator,
            err: SerdeError.invalidLength(),
        };
    }
    return SerdeOptionBytesResult {
        ok: true,
        has_value: false,
        data: .empty,
        allocator: allocator,
        err: SerdeError.invalidLength(),
    };
}

/// Deserializes an optional hex string according to `policy` without a byte limit.
pub fn deserializeOptionWithPolicy(
    allocator: std.mem.Allocator,
    maybe_text: ([]const u8)?,
    policy: SerdePolicy,
): SerdeOptionBytesResult {
    return deserializeOptionBoundedWithPolicy(allocator, maybe_text, policy, std.math.maxInt(usize));
}

/// Deserializes `text` into an exact-length `[N]u8` array according to `policy`.
pub fn deserializeArrayWithPolicy(
    comptime N: usize,
    text: []const u8,
    policy: SerdePolicy,
): SerdeArrayResult(N) {
    const Res = SerdeArrayResult(N);
    const p = extractPayload(text, policy.with_prefix);
    if (!p.ok) {
        return Res {
            ok: false,
            bytes: std.mem.zeroes([N]u8),
            err: p.err,
        };
    }
    const res = hexDecodeArrayWithCase(N, p.slice, policy.case_policy);
    if (!res.ok) {
        return Res {
            ok: false,
            bytes: std.mem.zeroes([N]u8),
            err: SerdeError.fromCodec(res.err),
        };
    }
    return Res {
        ok: true,
        bytes: res.bytes,
        err: SerdeError.invalidLength(),
    };
}

/// Deserializes an optional hex string into an optional `[N]u8` array according to `policy`.
pub fn deserializeOptionArrayWithPolicy(
    comptime N: usize,
    maybe_text: ([]const u8)?,
    policy: SerdePolicy,
): SerdeOptionArrayResult(N) {
    const Res = SerdeOptionArrayResult(N);
    if (text := maybe_text) {
        const res = deserializeArrayWithPolicy(N, text, policy);
        if (!res.ok) {
            return Res {
                ok: false,
                has_value: false,
                bytes: std.mem.zeroes([N]u8),
                err: res.err,
            };
        }
        return Res {
            ok: true,
            has_value: true,
            bytes: res.bytes,
            err: SerdeError.invalidLength(),
        };
    }
    return Res {
        ok: true,
        has_value: false,
        bytes: std.mem.zeroes([N]u8),
        err: SerdeError.invalidLength(),
    };
}

// ============================================================================
// Top-Level Default Serde Functions (`faster_hex::{serialize, deserialize, deserialize_bounded}`)
// ============================================================================

/// Default serializer (`0x` prefix, lowercase).
pub fn serialize(allocator: std.mem.Allocator, src: []const u8): OwnedHexString {
    return serializeWithPolicy(allocator, src, POLICY_WITHPFX_IGNORECASE);
}

/// Default deserializer (`0x` prefix required, either case accepted).
pub fn deserialize(allocator: std.mem.Allocator, text: []const u8): SerdeBytesResult {
    return deserializeWithPolicy(allocator, text, POLICY_WITHPFX_IGNORECASE);
}

/// Default bounded deserializer (`0x` prefix required, either case accepted, max `max_bytes`).
pub fn deserializeBounded(
    allocator: std.mem.Allocator,
    text: []const u8,
    max_bytes: usize,
): SerdeBytesResult {
    return deserializeBoundedWithPolicy(allocator, text, POLICY_WITHPFX_IGNORECASE, max_bytes);
}

/// Default exact-length array deserializer (`faster_hex::array::deserialize`).
pub fn deserializeArray(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
    return deserializeArrayWithPolicy(N, text, POLICY_WITHPFX_IGNORECASE);
}

// ============================================================================
// Named Policy Adapter Namespaces (6 Required + 6 Option = 12 Upstream Modules)
// ============================================================================

/// Policy adapter: `"0x"` prefix, lowercase serialize, mixed-case deserialize (`withpfx_ignorecase`).
pub struct WithPfxIgnoreCase {
    pub static fn serialize(allocator: std.mem.Allocator, src: []const u8): OwnedHexString {
        return serializeWithPolicy(allocator, src, POLICY_WITHPFX_IGNORECASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, text: []const u8): SerdeBytesResult {
        return deserializeWithPolicy(allocator, text, POLICY_WITHPFX_IGNORECASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        text: []const u8,
        max_bytes: usize,
    ): SerdeBytesResult {
        return deserializeBoundedWithPolicy(allocator, text, POLICY_WITHPFX_IGNORECASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_WITHPFX_IGNORECASE);
    }
}

/// Policy adapter: no prefix, lowercase serialize, mixed-case deserialize (`nopfx_ignorecase`).
pub struct NoPfxIgnoreCase {
    pub static fn serialize(allocator: std.mem.Allocator, src: []const u8): OwnedHexString {
        return serializeWithPolicy(allocator, src, POLICY_NOPFX_IGNORECASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, text: []const u8): SerdeBytesResult {
        return deserializeWithPolicy(allocator, text, POLICY_NOPFX_IGNORECASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        text: []const u8,
        max_bytes: usize,
    ): SerdeBytesResult {
        return deserializeBoundedWithPolicy(allocator, text, POLICY_NOPFX_IGNORECASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_NOPFX_IGNORECASE);
    }
}

/// Policy adapter: `"0x"` prefix, lowercase serialize, lowercase-only deserialize (`withpfx_lowercase`).
pub struct WithPfxLowercase {
    pub static fn serialize(allocator: std.mem.Allocator, src: []const u8): OwnedHexString {
        return serializeWithPolicy(allocator, src, POLICY_WITHPFX_LOWERCASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, text: []const u8): SerdeBytesResult {
        return deserializeWithPolicy(allocator, text, POLICY_WITHPFX_LOWERCASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        text: []const u8,
        max_bytes: usize,
    ): SerdeBytesResult {
        return deserializeBoundedWithPolicy(allocator, text, POLICY_WITHPFX_LOWERCASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_WITHPFX_LOWERCASE);
    }
}

/// Policy adapter: no prefix, lowercase serialize, lowercase-only deserialize (`nopfx_lowercase`).
pub struct NoPfxLowercase {
    pub static fn serialize(allocator: std.mem.Allocator, src: []const u8): OwnedHexString {
        return serializeWithPolicy(allocator, src, POLICY_NOPFX_LOWERCASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, text: []const u8): SerdeBytesResult {
        return deserializeWithPolicy(allocator, text, POLICY_NOPFX_LOWERCASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        text: []const u8,
        max_bytes: usize,
    ): SerdeBytesResult {
        return deserializeBoundedWithPolicy(allocator, text, POLICY_NOPFX_LOWERCASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_NOPFX_LOWERCASE);
    }
}

/// Policy adapter: `"0x"` prefix, uppercase serialize, uppercase-only deserialize (`withpfx_uppercase`).
pub struct WithPfxUppercase {
    pub static fn serialize(allocator: std.mem.Allocator, src: []const u8): OwnedHexString {
        return serializeWithPolicy(allocator, src, POLICY_WITHPFX_UPPERCASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, text: []const u8): SerdeBytesResult {
        return deserializeWithPolicy(allocator, text, POLICY_WITHPFX_UPPERCASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        text: []const u8,
        max_bytes: usize,
    ): SerdeBytesResult {
        return deserializeBoundedWithPolicy(allocator, text, POLICY_WITHPFX_UPPERCASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_WITHPFX_UPPERCASE);
    }
}

/// Policy adapter: no prefix, uppercase serialize, uppercase-only deserialize (`nopfx_uppercase`).
pub struct NoPfxUppercase {
    pub static fn serialize(allocator: std.mem.Allocator, src: []const u8): OwnedHexString {
        return serializeWithPolicy(allocator, src, POLICY_NOPFX_UPPERCASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, text: []const u8): SerdeBytesResult {
        return deserializeWithPolicy(allocator, text, POLICY_NOPFX_UPPERCASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        text: []const u8,
        max_bytes: usize,
    ): SerdeBytesResult {
        return deserializeBoundedWithPolicy(allocator, text, POLICY_NOPFX_UPPERCASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_NOPFX_UPPERCASE);
    }
}

/// Option policy adapter: `"0x"` prefix, lowercase serialize, mixed-case deserialize (`option_withpfx_ignorecase`).
pub struct OptionWithPfxIgnoreCase {
    pub static fn serialize(allocator: std.mem.Allocator, maybe_src: ([]const u8)?): OwnedHexString? {
        return serializeOptionWithPolicy(allocator, maybe_src, POLICY_WITHPFX_IGNORECASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, maybe_text: ([]const u8)?): SerdeOptionBytesResult {
        return deserializeOptionWithPolicy(allocator, maybe_text, POLICY_WITHPFX_IGNORECASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        maybe_text: ([]const u8)?,
        max_bytes: usize,
    ): SerdeOptionBytesResult {
        return deserializeOptionBoundedWithPolicy(allocator, maybe_text, POLICY_WITHPFX_IGNORECASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_WITHPFX_IGNORECASE);
    }
}

/// Option policy adapter: no prefix, lowercase serialize, mixed-case deserialize (`option_nopfx_ignorecase`).
pub struct OptionNoPfxIgnoreCase {
    pub static fn serialize(allocator: std.mem.Allocator, maybe_src: ([]const u8)?): OwnedHexString? {
        return serializeOptionWithPolicy(allocator, maybe_src, POLICY_NOPFX_IGNORECASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, maybe_text: ([]const u8)?): SerdeOptionBytesResult {
        return deserializeOptionWithPolicy(allocator, maybe_text, POLICY_NOPFX_IGNORECASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        maybe_text: ([]const u8)?,
        max_bytes: usize,
    ): SerdeOptionBytesResult {
        return deserializeOptionBoundedWithPolicy(allocator, maybe_text, POLICY_NOPFX_IGNORECASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_NOPFX_IGNORECASE);
    }
}

/// Option policy adapter: `"0x"` prefix, lowercase serialize, lowercase-only deserialize (`option_withpfx_lowercase`).
pub struct OptionWithPfxLowercase {
    pub static fn serialize(allocator: std.mem.Allocator, maybe_src: ([]const u8)?): OwnedHexString? {
        return serializeOptionWithPolicy(allocator, maybe_src, POLICY_WITHPFX_LOWERCASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, maybe_text: ([]const u8)?): SerdeOptionBytesResult {
        return deserializeOptionWithPolicy(allocator, maybe_text, POLICY_WITHPFX_LOWERCASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        maybe_text: ([]const u8)?,
        max_bytes: usize,
    ): SerdeOptionBytesResult {
        return deserializeOptionBoundedWithPolicy(allocator, maybe_text, POLICY_WITHPFX_LOWERCASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_WITHPFX_LOWERCASE);
    }
}

/// Option policy adapter: no prefix, lowercase serialize, lowercase-only deserialize (`option_nopfx_lowercase`).
pub struct OptionNoPfxLowercase {
    pub static fn serialize(allocator: std.mem.Allocator, maybe_src: ([]const u8)?): OwnedHexString? {
        return serializeOptionWithPolicy(allocator, maybe_src, POLICY_NOPFX_LOWERCASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, maybe_text: ([]const u8)?): SerdeOptionBytesResult {
        return deserializeOptionWithPolicy(allocator, maybe_text, POLICY_NOPFX_LOWERCASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        maybe_text: ([]const u8)?,
        max_bytes: usize,
    ): SerdeOptionBytesResult {
        return deserializeOptionBoundedWithPolicy(allocator, maybe_text, POLICY_NOPFX_LOWERCASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_NOPFX_LOWERCASE);
    }
}

/// Option policy adapter: `"0x"` prefix, uppercase serialize, uppercase-only deserialize (`option_withpfx_uppercase`).
pub struct OptionWithPfxUppercase {
    pub static fn serialize(allocator: std.mem.Allocator, maybe_src: ([]const u8)?): OwnedHexString? {
        return serializeOptionWithPolicy(allocator, maybe_src, POLICY_WITHPFX_UPPERCASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, maybe_text: ([]const u8)?): SerdeOptionBytesResult {
        return deserializeOptionWithPolicy(allocator, maybe_text, POLICY_WITHPFX_UPPERCASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        maybe_text: ([]const u8)?,
        max_bytes: usize,
    ): SerdeOptionBytesResult {
        return deserializeOptionBoundedWithPolicy(allocator, maybe_text, POLICY_WITHPFX_UPPERCASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_WITHPFX_UPPERCASE);
    }
}

/// Option policy adapter: no prefix, uppercase serialize, uppercase-only deserialize (`option_nopfx_uppercase`).
pub struct OptionNoPfxUppercase {
    pub static fn serialize(allocator: std.mem.Allocator, maybe_src: ([]const u8)?): OwnedHexString? {
        return serializeOptionWithPolicy(allocator, maybe_src, POLICY_NOPFX_UPPERCASE);
    }
    pub static fn deserialize(allocator: std.mem.Allocator, maybe_text: ([]const u8)?): SerdeOptionBytesResult {
        return deserializeOptionWithPolicy(allocator, maybe_text, POLICY_NOPFX_UPPERCASE);
    }
    pub static fn deserializeBounded(
        allocator: std.mem.Allocator,
        maybe_text: ([]const u8)?,
        max_bytes: usize,
    ): SerdeOptionBytesResult {
        return deserializeOptionBoundedWithPolicy(allocator, maybe_text, POLICY_NOPFX_UPPERCASE, max_bytes);
    }
    pub static fn deserializeArray(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_NOPFX_UPPERCASE);
    }
}

// ============================================================================
// Exact-Length Array Policy Adapters (`<policy>::array` — 12 Upstream Submodules)
// ============================================================================

/// Exact-length array adapter for `withpfx_ignorecase::array` (default `faster_hex::array`).
pub struct WithPfxIgnoreCaseArray {
    /// Serializes a fixed-size `[N]u8` array as lowercase hex with `"0x"` prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString {
        return serializeWithPolicy(allocator, &data, POLICY_WITHPFX_IGNORECASE);
    }
    /// Deserializes a `"0x"`-prefixed mixed-case hex string into an exact `[N]u8` array.
    pub static fn deserialize(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_WITHPFX_IGNORECASE);
    }
}

/// Exact-length array adapter for `nopfx_ignorecase::array`.
pub struct NoPfxIgnoreCaseArray {
    /// Serializes a fixed-size `[N]u8` array as lowercase hex without prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString {
        return serializeWithPolicy(allocator, &data, POLICY_NOPFX_IGNORECASE);
    }
    /// Deserializes an unprefixed mixed-case hex string into an exact `[N]u8` array.
    pub static fn deserialize(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_NOPFX_IGNORECASE);
    }
}

/// Exact-length array adapter for `withpfx_lowercase::array`.
pub struct WithPfxLowercaseArray {
    /// Serializes a fixed-size `[N]u8` array as lowercase hex with `"0x"` prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString {
        return serializeWithPolicy(allocator, &data, POLICY_WITHPFX_LOWERCASE);
    }
    /// Deserializes a `"0x"`-prefixed lowercase hex string into an exact `[N]u8` array.
    pub static fn deserialize(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_WITHPFX_LOWERCASE);
    }
}

/// Exact-length array adapter for `nopfx_lowercase::array`.
pub struct NoPfxLowercaseArray {
    /// Serializes a fixed-size `[N]u8` array as lowercase hex without prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString {
        return serializeWithPolicy(allocator, &data, POLICY_NOPFX_LOWERCASE);
    }
    /// Deserializes an unprefixed lowercase hex string into an exact `[N]u8` array.
    pub static fn deserialize(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_NOPFX_LOWERCASE);
    }
}

/// Exact-length array adapter for `withpfx_uppercase::array`.
pub struct WithPfxUppercaseArray {
    /// Serializes a fixed-size `[N]u8` array as uppercase hex with `"0x"` prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString {
        return serializeWithPolicy(allocator, &data, POLICY_WITHPFX_UPPERCASE);
    }
    /// Deserializes a `"0x"`-prefixed uppercase hex string into an exact `[N]u8` array.
    pub static fn deserialize(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_WITHPFX_UPPERCASE);
    }
}

/// Exact-length array adapter for `nopfx_uppercase::array`.
pub struct NoPfxUppercaseArray {
    /// Serializes a fixed-size `[N]u8` array as uppercase hex without prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, data: [N]u8): OwnedHexString {
        return serializeWithPolicy(allocator, &data, POLICY_NOPFX_UPPERCASE);
    }
    /// Deserializes an unprefixed uppercase hex string into an exact `[N]u8` array.
    pub static fn deserialize(comptime N: usize, text: []const u8): SerdeArrayResult(N) {
        return deserializeArrayWithPolicy(N, text, POLICY_NOPFX_UPPERCASE);
    }
}

/// Exact-length optional array adapter for `option_withpfx_ignorecase::array`.
pub struct OptionWithPfxIgnoreCaseArray {
    /// Serializes an optional `[N]u8` array as lowercase hex with `"0x"` prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: ([N]u8)?): OwnedHexString? {
        if (data := maybe_data) {
            return serializeWithPolicy(allocator, &data, POLICY_WITHPFX_IGNORECASE);
        }
        return null;
    }
    /// Deserializes an optional `"0x"`-prefixed mixed-case hex string into `Option<[N]u8>`.
    pub static fn deserialize(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_WITHPFX_IGNORECASE);
    }
}

/// Exact-length optional array adapter for `option_nopfx_ignorecase::array`.
pub struct OptionNoPfxIgnoreCaseArray {
    /// Serializes an optional `[N]u8` array as lowercase hex without prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: ([N]u8)?): OwnedHexString? {
        if (data := maybe_data) {
            return serializeWithPolicy(allocator, &data, POLICY_NOPFX_IGNORECASE);
        }
        return null;
    }
    /// Deserializes an optional unprefixed mixed-case hex string into `Option<[N]u8>`.
    pub static fn deserialize(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_NOPFX_IGNORECASE);
    }
}

/// Exact-length optional array adapter for `option_withpfx_lowercase::array`.
pub struct OptionWithPfxLowercaseArray {
    /// Serializes an optional `[N]u8` array as lowercase hex with `"0x"` prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: ([N]u8)?): OwnedHexString? {
        if (data := maybe_data) {
            return serializeWithPolicy(allocator, &data, POLICY_WITHPFX_LOWERCASE);
        }
        return null;
    }
    /// Deserializes an optional `"0x"`-prefixed lowercase hex string into `Option<[N]u8>`.
    pub static fn deserialize(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_WITHPFX_LOWERCASE);
    }
}

/// Exact-length optional array adapter for `option_nopfx_lowercase::array`.
pub struct OptionNoPfxLowercaseArray {
    /// Serializes an optional `[N]u8` array as lowercase hex without prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: ([N]u8)?): OwnedHexString? {
        if (data := maybe_data) {
            return serializeWithPolicy(allocator, &data, POLICY_NOPFX_LOWERCASE);
        }
        return null;
    }
    /// Deserializes an optional unprefixed lowercase hex string into `Option<[N]u8>`.
    pub static fn deserialize(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_NOPFX_LOWERCASE);
    }
}

/// Exact-length optional array adapter for `option_withpfx_uppercase::array`.
pub struct OptionWithPfxUppercaseArray {
    /// Serializes an optional `[N]u8` array as uppercase hex with `"0x"` prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: ([N]u8)?): OwnedHexString? {
        if (data := maybe_data) {
            return serializeWithPolicy(allocator, &data, POLICY_WITHPFX_UPPERCASE);
        }
        return null;
    }
    /// Deserializes an optional `"0x"`-prefixed uppercase hex string into `Option<[N]u8>`.
    pub static fn deserialize(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_WITHPFX_UPPERCASE);
    }
}

/// Exact-length optional array adapter for `option_nopfx_uppercase::array`.
pub struct OptionNoPfxUppercaseArray {
    /// Serializes an optional `[N]u8` array as uppercase hex without prefix.
    pub static fn serialize(comptime N: usize, allocator: std.mem.Allocator, maybe_data: ([N]u8)?): OwnedHexString? {
        if (data := maybe_data) {
            return serializeWithPolicy(allocator, &data, POLICY_NOPFX_UPPERCASE);
        }
        return null;
    }
    /// Deserializes an optional unprefixed uppercase hex string into `Option<[N]u8>`.
    pub static fn deserialize(comptime N: usize, maybe_text: ([]const u8)?): SerdeOptionArrayResult(N) {
        return deserializeOptionArrayWithPolicy(N, maybe_text, POLICY_NOPFX_UPPERCASE);
    }
}
