// Source: crates.io/ciborium v0.2.2 (https://github.com/enarx/ciborium)
// 1:1 CP port of `ciborium::tag` (`Captured`, `Required`, `Accepted`, `TagAccess`).

const std = @import("std");
import { CborValue, CborTag } from "./value.cp";

/// Compile-time feature gate for CBOR tag helpers.
const FEATURE_CBOR_TAG: bool = true;

/// Internal serde sentinel name used by `ciborium::tag` to wrap tagged values.
pub const TAG_SENTINEL_ROOT: []const u8 = "@@TAG@@";

/// Internal serde sentinel name for untagged values inside `TagAccess`.
pub const TAG_SENTINEL_UNTAGGED: []const u8 = "@@UNTAGGED@@";

/// Internal serde sentinel name for tagged values inside `TagAccess`.
pub const TAG_SENTINEL_TAGGED: []const u8 = "@@TAGGED@@";

/// Error set returned by CBOR tag validation and extraction helpers.
pub enum TagError {
    /// A required CBOR tag was missing or did not match the expected tag number.
    RequiredTagNotFound,
    /// An unexpected CBOR tag was encountered when only a specific tag is accepted.
    UnexpectedTag,
    /// Expected a tag envelope during deserialization.
    ExpectedTag,
    /// Allocation failure while boxing a tagged inner `CborValue`.
    OutOfMemory,
}

/// Discriminant representing whether a tag wrapper holds an untagged or tagged item.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TagInternalKind: u8 {
    /// Value had no enclosing CBOR tag.
    Untagged = 0,
    /// Value was enclosed in a CBOR tag.
    Tagged = 1,
}

/// Trait describing a CBOR tag acceptance policy during deserialization.
pub trait CborTagPolicy {
    /// Returns the expected tag number, or `null` if any tag is accepted.
    fn expectedTag(): u64?;

    /// Returns `true` if a matching tag is strictly required.
    fn isRequired(): bool;

    /// Returns `true` if the given observed tag (or `null` when untagged) is accepted.
    fn acceptsTag(observed: u64?): bool;
}

/// Tag policy that captures any optional CBOR tag without semantic validation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CapturedTagPolicy {
    _unused: u8 = 0,

    /// Construct a new `CapturedTagPolicy`.
    pub static fn new(): CapturedTagPolicy {
        return CapturedTagPolicy{};
    }
}

impl CborTagPolicy for CapturedTagPolicy {
    pub fn expectedTag(): u64? {
        return null;
    }

    pub fn isRequired(): bool {
        return false;
    }

    pub fn acceptsTag(observed: u64?): bool {
        * = observed;
        return true;
    }
}

/// Tag policy that strictly requires a specific CBOR tag number.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RequiredTagPolicy {
    /// Required CBOR tag number.
    pub tag: u64 = 0,

    /// Construct a `RequiredTagPolicy` for `tag`.
    pub static fn new(tag: u64): RequiredTagPolicy {
        return RequiredTagPolicy{ tag: tag };
    }
}

impl CborTagPolicy for RequiredTagPolicy {
    pub fn expectedTag(): u64? {
        return _.tag;
    }

    pub fn isRequired(): bool {
        return true;
    }

    pub fn acceptsTag(observed: u64?): bool {
        if (t := observed) {
            return t == _.tag;
        }
        return false;
    }
}

/// Tag policy that accepts either the specified tag number or an untagged value.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AcceptedTagPolicy {
    /// Optional expected CBOR tag number.
    pub tag: u64 = 0,

    /// Construct an `AcceptedTagPolicy` for `tag`.
    pub static fn new(tag: u64): AcceptedTagPolicy {
        return AcceptedTagPolicy{ tag: tag };
    }
}

impl CborTagPolicy for AcceptedTagPolicy {
    pub fn expectedTag(): u64? {
        return _.tag;
    }

    pub fn isRequired(): bool {
        return false;
    }

    pub fn acceptsTag(observed: u64?): bool {
        if (t := observed) {
            return t == _.tag;
        }
        return true;
    }
}

/// An optional CBOR tag and its data item (`ciborium::tag::Captured<V>`).
///
/// No semantic evaluation of the tag is made. During deserialization, if the
/// CBOR item is tagged, `tag` is populated with the tag number; otherwise `tag`
/// is `null`. During serialization, a tag is emitted if and only if `tag` is
/// non-null.
@cfg(FEATURE_CBOR_TAG)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Captured<T> {
    /// Optional CBOR tag number.
    pub tag: u64? = null,
    /// Wrapped inner value.
    pub value: T,

    /// Construct a `Captured` wrapper with an optional tag and inner value.
    pub static fn new(tag: u64?, value: T): Captured<T> {
        return Captured<T>{ tag: tag, value: value };
    }

    /// Construct an untagged `Captured` wrapper.
    pub static fn untagged(value: T): Captured<T> {
        return Captured<T>{ tag: null, value: value };
    }

    /// Construct a tagged `Captured` wrapper.
    pub static fn tagged(tag: u64, value: T): Captured<T> {
        return Captured<T>{ tag: tag, value: value };
    }

    /// Returns `true` if a CBOR tag was captured.
    pub fn hasTag(): bool {
        return _.tag != null;
    }

    /// Returns the captured tag number, if present.
    pub fn tagNumber(): u64? {
        return _.tag;
    }

    /// Consumes the wrapper and returns the inner value.
    pub fn intoInner(): T {
        return _.value;
    }

    /// Returns the internal tag discriminant.
    pub fn kind(): TagInternalKind {
        if (_.tag != null) {
            return .Tagged;
        }
        return .Untagged;
    }
}

/// A required CBOR tag (`ciborium::tag::Required<V, const TAG: u64>`).
///
/// Indicates that the specified tag, and **only** that tag, is required during
/// deserialization. If the tag is missing or has a different number,
/// deserialization fails with `TagError.RequiredTagNotFound`. The tag is always
/// emitted during serialization.
@cfg(FEATURE_CBOR_TAG)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Required<T, const TAG: u64> {
    /// Wrapped inner value.
    pub value: T,

    /// Construct a `Required` tag wrapper around `value`.
    pub static fn new(value: T): Required<T, TAG> {
        return Required<T, TAG>{ value: value };
    }

    /// Returns the compile-time required tag number `TAG`.
    pub static fn expectedTag(): u64 {
        return TAG;
    }

    /// Returns `true` if `observed` matches `TAG`.
    pub static fn matchesTag(observed: u64?): bool {
        if (t := observed) {
            return t == TAG;
        }
        return false;
    }

    /// Validates an observed tag and constructs `Required<T, TAG>`, or returns
    /// `TagError.RequiredTagNotFound` if the tag is missing or mismatched.
    pub static fn fromObserved(observed: u64?, value: T): TagError!Required<T, TAG> {
        if (t := observed) {
            if (t == TAG) {
                return Required<T, TAG>{ value: value };
            }
        }
        return TagError.RequiredTagNotFound;
    }

    /// Consumes the wrapper and returns the inner value.
    pub fn intoInner(): T {
        return _.value;
    }
}

/// An optional CBOR tag (`ciborium::tag::Accepted<V, const TAG: u64>`).
///
/// Indicates that the specified tag, and **only** that tag, is accepted (but
/// not required) during deserialization. An untagged value is also accepted.
/// Any other tag number fails with `TagError.UnexpectedTag`. The tag is always
/// emitted during serialization.
@cfg(FEATURE_CBOR_TAG)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Accepted<T, const TAG: u64> {
    /// Wrapped inner value.
    pub value: T,

    /// Construct an `Accepted` tag wrapper around `value`.
    pub static fn new(value: T): Accepted<T, TAG> {
        return Accepted<T, TAG>{ value: value };
    }

    /// Returns the compile-time accepted tag number `TAG`.
    pub static fn expectedTag(): u64 {
        return TAG;
    }

    /// Returns `true` if `observed` is either `null` or equal to `TAG`.
    pub static fn matchesTag(observed: u64?): bool {
        if (t := observed) {
            return t == TAG;
        }
        return true;
    }

    /// Validates an observed tag and constructs `Accepted<T, TAG>`, or returns
    /// `TagError.UnexpectedTag` when a different tag number is present.
    pub static fn fromObserved(observed: u64?, value: T): TagError!Accepted<T, TAG> {
        if (t := observed) {
            if (t != TAG) {
                return TagError.UnexpectedTag;
            }
        }
        return Accepted<T, TAG>{ value: value };
    }

    /// Consumes the wrapper and returns the inner value.
    pub fn intoInner(): T {
        return _.value;
    }
}

/// State token emitted by `TagAccess` while driving a tagged enum deserializer.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TagAccessToken: u8 {
    /// Initial state before any token has been consumed.
    Initial = 0,
    /// Variant name token (`@@TAGGED@@` or `@@UNTAGGED@@`).
    VariantName = 1,
    /// Tag number token (`u64`) for tagged values.
    TagNumber = 2,
    /// Inner payload token delegated to the parent deserializer.
    Payload = 3,
    /// State machine completed.
    Finished = 4,
}

/// Deserializer state machine for CBOR tag envelopes (`ciborium::tag::TagAccess`).
///
/// Mirrors the `EnumAccess` / `VariantAccess` / `SeqAccess` state transitions
/// used by `ciborium` to expose CBOR tags transparently through serde.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TagAccess {
    /// Current step counter (`0` = initial, `1` = variant name, `2` = tag, `3` = payload).
    pub state: usize = 0,
    /// Observed CBOR tag number, or `null` if untagged.
    pub tag: u64? = null,
    /// Whether the inner payload has already been consumed.
    pub payload_consumed: bool = false,

    /// Construct a new `TagAccess` for an optional tag number.
    pub static fn new(tag: u64?): TagAccess {
        return TagAccess{
            state: 0,
            tag: tag,
            payload_consumed: false,
        };
    }

    /// Returns `true` if this access represents a tagged CBOR item.
    pub fn isTagged(): bool {
        return _.tag != null;
    }

    /// Returns the sentinel variant name (`@@TAGGED@@` or `@@UNTAGGED@@`).
    pub fn variantName(): []const u8 {
        if (_.tag != null) {
            return TAG_SENTINEL_TAGGED;
        }
        return TAG_SENTINEL_UNTAGGED;
    }

    /// Advances the `TagAccess` state machine and returns the next `TagAccessToken`.
    pub fn nextToken(*_): TagAccessToken {
        _.state += 1;
        if (_.state == 1) {
            return .VariantName;
        }
        if (_.tag != null) {
            if (_.state == 2) {
                return .TagNumber;
            }
            if (_.state == 3) {
                _.payload_consumed = true;
                return .Payload;
            }
            return .Finished;
        }
        if (_.state == 2) {
            _.payload_consumed = true;
            return .Payload;
        }
        return .Finished;
    }

    /// Returns the tag number, or `TagError.ExpectedTag` if untagged.
    pub fn requireTagNumber(): TagError!u64 {
        if (t := _.tag) {
            return t;
        }
        return TagError.ExpectedTag;
    }

    /// Resets the state machine back to the initial state.
    pub fn reset(*_) {
        _.state = 0;
        _.payload_consumed = false;
    }
}

/// Extracts an optional CBOR tag from a `CborValue`, returning `Captured<CborValue>`.
pub fn captureCborTag(val: CborValue): Captured<CborValue> {
    switch (val) {
        .tag => |t| {
            return Captured<CborValue>.tagged(t.tag, t.value.*);
        },
        else => {
            return Captured<CborValue>.untagged(val);
        },
    }
}

/// Wraps a `CborValue` in a `CborValue.tag` if `tag` is non-null, allocating the
/// inner box on `allocator`.
pub fn wrapCborTag(allocator: std.mem.Allocator, tag: u64?, inner: CborValue): TagError!CborValue {
    if (t := tag) {
        let ptr = unsafe { allocator.create(CborValue) } catch {
            return TagError.OutOfMemory;
        };
        ptr.* = inner;
        return CborValue{ .tag = CborTag{ tag: t, value: ptr } };
    }
    return inner;
}

/// Validates that `val` is tagged with `expected_tag` and returns the inner `CborValue`.
pub fn unwrapRequiredCborTag(val: CborValue, expected_tag: u64): TagError!CborValue {
    switch (val) {
        .tag => |t| {
            if (t.tag == expected_tag) {
                return t.value.*;
            }
            return TagError.RequiredTagNotFound;
        },
        else => {
            return TagError.RequiredTagNotFound;
        },
    }
}

/// Accepts either a `CborValue.tag` matching `expected_tag` or an untagged `CborValue`,
/// returning the inner value or `TagError.UnexpectedTag` on mismatch.
pub fn unwrapAcceptedCborTag(val: CborValue, expected_tag: u64): TagError!CborValue {
    switch (val) {
        .tag => |t| {
            if (t.tag == expected_tag) {
                return t.value.*;
            }
            return TagError.UnexpectedTag;
        },
        else => {
            return val;
        },
    }
}
