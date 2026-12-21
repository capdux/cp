// Core types (`Name`, `State`, `Value`, `Assignment`, `Source`) for `gix-attributes`.
// 1:1 port of `src/name.rs`, `src/state.rs`, `src/assignment.rs`, `src/source.rs`.
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Error set for `gix-attributes` validation and parsing operations.
pub error AttrError {
    /// Attribute name contains invalid bytes or starts with `-`.
    InvalidAttributeName,
    /// Attribute name uses the reserved `builtin_` prefix.
    ReservedBuiltinPrefix,
    /// Macro declaration has an invalid name.
    InvalidMacroName,
    /// Pattern is negated (`!pattern`), which is disallowed in `.gitattributes`.
    NegativePatternNotAllowed,
    /// Quoted pattern has malformed ANSI-C escape or missing closing quote.
    InvalidQuotedPattern,
    /// Outcome was used before `initialize` / `initializeWithSelection`.
    OutcomeNotInitialized,
    OutOfMemory,
}

/// Validate whether `attr` is a legal Git attribute name:
/// non-empty, does not start with `-`, and all bytes are in `[-._A-Za-z0-9]`.
pub fn isValidAttrName(attr: []const u8): bool {
    if (attr.len == 0 || attr[0] == '-') return false;
    for (b of attr) {
        const ok = (b == '-' || b == '.' || b == '_' ||
            (b >= 'A' && b <= 'Z') ||
            (b >= 'a' && b <= 'z') ||
            (b >= '0' && b <= '9'));
        if (!ok) return false;
    }
    return true;
}

/// Holds a validated attribute name as a borrowed byte/UTF-8 slice.
pub struct NameRef {
    raw: []const u8,

    /// Validate `attr` and construct a `NameRef`.
    pub static fn tryFrom(attr: []const u8): !NameRef {
        if (!isValidAttrName(attr)) {
            return AttrError.InvalidAttributeName;
        }
        return NameRef{ .raw = attr };
    }

    /// Construct a `NameRef` from an already-validated slice (internal use).
    pub static fn fromValidatedUnchecked(s: []const u8): NameRef {
        return NameRef{ .raw = s };
    }

    /// Return the inner string slice.
    pub fn asStr(): []const u8 {
        return _.raw;
    }

    /// Convert to an owned `Name` allocated with `alloc`.
    pub fn toOwned(alloc: std.mem.Allocator): !Name {
        const dup = unsafe { alloc.dupe(u8, _.raw) }?;
        return Name{ .raw = dup };
    }

    /// Byte-wise equality comparison.
    pub fn eql(other: NameRef): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }
}

/// Represents an owned validated attribute name.
pub struct Name {
    raw: []u8,

    /// Validate and allocate a new owned `Name`.
    pub static fn tryFrom(alloc: std.mem.Allocator, attr: []const u8): !Name {
        const nr = NameRef.tryFrom(attr)?;
        return nr.toOwned(alloc);
    }

    /// Free the owned name buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.raw); }
        _.raw = &.{};
    }

    /// Deep-clone this `Name`.
    pub fn clone(alloc: std.mem.Allocator): !Name {
        const dup = unsafe { alloc.dupe(u8, _.raw) }?;
        return Name{ .raw = dup };
    }

    /// Borrow as `NameRef`.
    pub fn asRef(): NameRef {
        return NameRef{ .raw = _.raw };
    }

    /// Return the inner string slice.
    pub fn asStr(): []const u8 {
        return _.raw;
    }

    pub fn eql(other: Name): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }
}

/// A borrowed byte value associated with an attribute (`attr=value`).
pub struct ValueRef {
    raw: []const u8,

    /// Construct from a byte slice.
    pub static fn fromBytes(input: []const u8): ValueRef {
        return ValueRef{ .raw = input };
    }

    /// Access as byte slice.
    pub fn asBytes(): []const u8 {
        return _.raw;
    }

    /// Convert to an owned `Value`.
    pub fn toOwned(alloc: std.mem.Allocator): !Value {
        const dup = unsafe { alloc.dupe(u8, _.raw) }?;
        return Value{ .raw = dup };
    }

    pub fn eql(other: ValueRef): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }
}

/// An owned byte value associated with an attribute (`attr=value`).
pub struct Value {
    raw: []u8,

    pub static fn fromBytes(alloc: std.mem.Allocator, input: []const u8): !Value {
        const dup = unsafe { alloc.dupe(u8, input) }?;
        return Value{ .raw = dup };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.raw); }
        _.raw = &.{};
    }

    pub fn clone(alloc: std.mem.Allocator): !Value {
        const dup = unsafe { alloc.dupe(u8, _.raw) }?;
        return Value{ .raw = dup };
    }

    pub fn asRef(): ValueRef {
        return ValueRef{ .raw = _.raw };
    }

    pub fn asBytes(): []const u8 {
        return _.raw;
    }

    pub fn eql(other: Value): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }
}

/// The state an attribute can be in, referencing any string value.
pub union(enum) StateRef {
    /// The attribute is listed (`attr`), or has the special value `true`.
    set: void,
    /// The attribute is prefixed with `-` (`-attr`).
    unset: void,
    /// The attribute is set to the given value (`attr=value`).
    value: ValueRef,
    /// The attribute is explicitly `!attr` or not mentioned for the path.
    unspecified: void,

    /// Construct a `StateRef.value` from raw bytes.
    pub static fn fromBytes(input: []const u8): StateRef {
        return .{ .value = ValueRef.fromBytes(input) };
    }

    /// Returns `true` if `unspecified`.
    pub fn isUnspecified(): bool {
        return switch (_) {
            .unspecified => true,
            else => false,
        };
    }

    /// Returns `true` if `set` or `value` (matching Git and `gix-attributes`).
    pub fn isSet(): bool {
        return switch (_) {
            .set, .value => true,
            else => false,
        };
    }

    /// Returns `true` if `unset`.
    pub fn isUnset(): bool {
        return switch (_) {
            .unset => true,
            else => false,
        };
    }

    /// Return the value bytes if `.value`, otherwise `null`.
    pub fn asBytes(): ([]const u8)? {
        return switch (_) {
            .value => |v| v.asBytes(),
            else => null,
        };
    }

    /// Convert into an owned `State`.
    pub fn toOwned(alloc: std.mem.Allocator): !State {
        return switch (_) {
            .set => .set,
            .unset => .unset,
            .unspecified => .unspecified,
            .value => |v| .{ .value = v.toOwned(alloc)? },
        };
    }

    pub fn eql(other: StateRef): bool {
        return switch (_) {
            .set => other == .set,
            .unset => other == .unset,
            .unspecified => other == .unspecified,
            .value => |v| switch (other) {
                .value => |ov| v.eql(ov),
                else => false,
            },
        };
    }
}

/// The state an attribute can be in, owning any string value.
pub union(enum) State {
    set: void,
    unset: void,
    value: Value,
    unspecified: void,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .value => |*v| v.deinit(alloc),
            else => {},
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !State {
        return switch (_) {
            .set => .set,
            .unset => .unset,
            .unspecified => .unspecified,
            .value => |v| .{ .value = v.clone(alloc)? },
        };
    }

    pub fn asRef(): StateRef {
        return switch (_) {
            .set => .set,
            .unset => .unset,
            .unspecified => .unspecified,
            .value => |v| .{ .value = v.asRef() },
        };
    }

    pub fn isSet(): bool {
        return _.asRef().isSet();
    }

    pub fn isUnset(): bool {
        return _.asRef().isUnset();
    }

    pub fn isUnspecified(): bool {
        return _.asRef().isUnspecified();
    }

    pub fn asBytes(): ([]const u8)? {
        return _.asRef().asBytes();
    }
}

/// Holds validated attribute name + state as a borrowed reference.
pub struct AssignmentRef {
    pub name: NameRef,
    pub state: StateRef,

    pub static fn new(name: NameRef, state: StateRef): AssignmentRef {
        return AssignmentRef{ .name = name, .state = state };
    }

    pub fn toOwned(alloc: std.mem.Allocator): !Assignment {
        let owned_name = _.name.toOwned(alloc)?;
        errdefer owned_name.deinit(alloc);
        const owned_state = _.state.toOwned(alloc)?;
        return Assignment{ .name = owned_name, .state = owned_state };
    }

    /// Format as Git attribute assignment syntax: `attr`, `-attr`, `attr=val`, or `!attr`.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        switch (_.state) {
            .set => out.appendSlice(_.name.asStr())?,
            .unset => {
                out.appendByte('-')?;
                out.appendSlice(_.name.asStr())?;
            },
            .value => |v| {
                out.appendSlice(_.name.asStr())?;
                out.appendByte('=')?;
                out.appendSlice(v.asBytes())?;
            },
            .unspecified => {
                out.appendByte('!')?;
                out.appendSlice(_.name.asStr())?;
            },
        }
        return out.toOwnedSlice();
    }

    pub fn eql(other: AssignmentRef): bool {
        return _.name.eql(other.name) && _.state.eql(other.state);
    }
}

/// Owned attribute name + assigned state.
pub struct Assignment {
    pub name: Name,
    pub state: State,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.state.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Assignment {
        let n = _.name.clone(alloc)?;
        errdefer n.deinit(alloc);
        const s = _.state.clone(alloc)?;
        return Assignment{ .name = n, .state = s };
    }

    pub fn asRef(): AssignmentRef {
        return AssignmentRef.new(_.name.asRef(), _.state.asRef());
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return _.asRef().toString(alloc);
    }
}

/// Known global sources for git attribute files in ascending precedence order.
pub enum Source {
    /// Attribute file shipped with the Git installation itself.
    GitInstallation,
    /// System-wide attributes file (`$(prefix)/etc/gitattributes`).
    System,
    /// Per-user XDG attributes file (`<xdg-config-home>/git/attributes`).
    Git,
    /// Repository-local attributes file (`$GIT_DIR/info/attributes`).
    Local,

    /// Resolve a default storage location for this source given optional environment overrides.
    pub fn storageLocation(
        alloc: std.mem.Allocator,
        git_attr_nosystem: bool,
        xdg_config_home: ([]const u8)?,
        home_dir: ([]const u8)?,
        system_prefix: ([]const u8)?,
    ): !([]u8)? {
        return switch (_) {
            Source.GitInstallation => {
                if (pfx := system_prefix) {
                    return std.fs.path.join(alloc, &.{ pfx, "gitattributes" })?;
                }
                return null;
            },
            Source.System => {
                if (git_attr_nosystem) return null;
                const pfx = system_prefix orelse "/etc";
                if (std.mem.eql(u8, pfx, "/etc")) {
                    return unsafe { alloc.dupe(u8, "/etc/gitattributes") }?;
                }
                return std.fs.path.join(alloc, &.{ pfx, "etc/gitattributes" })?;
            },
            Source.Git => {
                if (xdg := xdg_config_home) {
                    if (xdg.len > 0) {
                        return std.fs.path.join(alloc, &.{ xdg, "git/attributes" })?;
                    }
                }
                if (home := home_dir) {
                    if (home.len > 0) {
                        return std.fs.path.join(alloc, &.{ home, ".config/git/attributes" })?;
                    }
                }
                return null;
            },
            Source.Local => unsafe { alloc.dupe(u8, "info/attributes") }?,
        };
    }
}
