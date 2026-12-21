// Error values produced when providing data or extracting configurations.
// Mirrors `figment::error` (`Error`, `Kind`, `Actual`, `OneOf`, `IntoIter`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Profile } from "./profile.cp";
import { Metadata } from "./metadata.cp";
import { Tag, TagMap } from "./value/tag.cp";

/// Discriminant for `Actual`.
pub enum ActualKind {
    Bool,
    Unsigned,
    Signed,
    Float,
    Char,
    Str,
    Bytes,
    Unit,
    Option,
    NewtypeStruct,
    Seq,
    Map,
    Enum,
    UnitVariant,
    NewtypeVariant,
    TupleVariant,
    StructVariant,
    Other,
}

/// Enumerates all serde/figment value types received during extraction.
pub struct Actual {
    kind: ActualKind = .Unit,
    bool_val: bool = false,
    u128_val: u128 = 0,
    i128_val: i128 = 0,
    f64_val: f64 = 0.0,
    char_val: u21 = 0,
    str_val: []const u8 = "",
    bytes_val: []const u8 = "",
    owned: bool = false,

    static fn fromBool(v: bool): Actual {
        return Actual{ kind: .Bool, bool_val: v };
    }

    static fn fromUnsigned(v: u128): Actual {
        return Actual{ kind: .Unsigned, u128_val: v };
    }

    static fn fromSigned(v: i128): Actual {
        return Actual{ kind: .Signed, i128_val: v };
    }

    static fn fromFloat(v: f64): Actual {
        return Actual{ kind: .Float, f64_val: v };
    }

    static fn fromChar(v: u21): Actual {
        return Actual{ kind: .Char, char_val: v };
    }

    static fn fromStr(v: []const u8): Actual {
        return Actual{ kind: .Str, str_val: v, owned: false };
    }

    static fn fromStrOwned(alloc: std.mem.Allocator, v: []const u8): Actual! {
        const dup = unsafe { alloc.dupe(u8, v) }?;
        return Actual{ kind: .Str, str_val: dup, owned: true };
    }

    static fn fromBytes(v: []const u8): Actual {
        return Actual{ kind: .Bytes, bytes_val: v, owned: false };
    }

    static fn unit(): Actual {
        return Actual{ kind: .Unit };
    }

    static fn option(): Actual {
        return Actual{ kind: .Option };
    }

    static fn newtypeStruct(): Actual {
        return Actual{ kind: .NewtypeStruct };
    }

    static fn seq(): Actual {
        return Actual{ kind: .Seq };
    }

    static fn map(): Actual {
        return Actual{ kind: .Map };
    }

    static fn enumKind(): Actual {
        return Actual{ kind: .Enum };
    }

    static fn unitVariant(): Actual {
        return Actual{ kind: .UnitVariant };
    }

    static fn newtypeVariant(): Actual {
        return Actual{ kind: .NewtypeVariant };
    }

    static fn tupleVariant(): Actual {
        return Actual{ kind: .TupleVariant };
    }

    static fn structVariant(): Actual {
        return Actual{ kind: .StructVariant };
    }

    static fn other(name: []const u8): Actual {
        return Actual{ kind: .Other, str_val: name, owned: false };
    }

    /// Structural equality matching upstream `PartialEq for Actual`.
    fn eq(o: Actual): bool {
        if (_.kind != o.kind) return false;
        return switch (_.kind) {
            .Bool => _.bool_val == o.bool_val,
            .Unsigned => _.u128_val == o.u128_val,
            .Signed => _.i128_val == o.i128_val,
            .Float => _.f64_val == o.f64_val,
            .Char => _.char_val == o.char_val,
            .Str => std.mem.eql(u8, _.str_val, o.str_val),
            .Bytes => std.mem.eql(u8, _.bytes_val, o.bytes_val),
            .Other => std.mem.eql(u8, _.str_val, o.str_val),
            else => true,
        };
    }

    /// Formats `Actual` matching upstream `Display for Actual`.
    fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        return switch (_.kind) {
            .Bool => std.fmt.allocPrint(alloc, "bool {s}", .{ if (_.bool_val) "true" else "false" }),
            .Unsigned => std.fmt.allocPrint(alloc, "unsigned int `{d}`", .{ _.u128_val }),
            .Signed => std.fmt.allocPrint(alloc, "signed int `{d}`", .{ _.i128_val }),
            .Float => std.fmt.allocPrint(alloc, "float `{d}`", .{ _.f64_val }),
            .Char => std.fmt.allocPrint(alloc, "char '{c}'", .{ (_.char_val & 0x7F) as u8 }),
            .Str => std.fmt.allocPrint(alloc, "string \"{s}\"", .{ _.str_val }),
            .Bytes => std.fmt.allocPrint(alloc, "bytes ({d} bytes)", .{ _.bytes_val.len }),
            .Unit => unsafe { alloc.dupe(u8, "unit") },
            .Option => unsafe { alloc.dupe(u8, "option") },
            .NewtypeStruct => unsafe { alloc.dupe(u8, "new-type struct") },
            .Seq => unsafe { alloc.dupe(u8, "sequence") },
            .Map => unsafe { alloc.dupe(u8, "map") },
            .Enum => unsafe { alloc.dupe(u8, "enum") },
            .UnitVariant => unsafe { alloc.dupe(u8, "unit variant") },
            .NewtypeVariant => unsafe { alloc.dupe(u8, "new-type variant") },
            .TupleVariant => unsafe { alloc.dupe(u8, "tuple variant") },
            .StructVariant => unsafe { alloc.dupe(u8, "struct variant") },
            .Other => unsafe { alloc.dupe(u8, _.str_val) },
        };
    }

    fn clone(alloc: std.mem.Allocator): Actual! {
        let copy = Actual{
            kind: _.kind,
            bool_val: _.bool_val,
            u128_val: _.u128_val,
            i128_val: _.i128_val,
            f64_val: _.f64_val,
            char_val: _.char_val,
            str_val: _.str_val,
            bytes_val: _.bytes_val,
            owned: _.owned,
        };
        if (_.owned) {
            if ((_.kind == .Str || _.kind == .Other) && _.str_val.len > 0) {
                copy.str_val = unsafe { alloc.dupe(u8, _.str_val) }?;
            } else if (_.kind == .Bytes && _.bytes_val.len > 0) {
                copy.bytes_val = unsafe { alloc.dupe(u8, _.bytes_val) }?;
            }
        }
        return copy;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if ((_.kind == .Str || _.kind == .Other) && _.str_val.len > 0) {
                unsafe { alloc.free(_.str_val); }
            } else if (_.kind == .Bytes && _.bytes_val.len > 0) {
                unsafe { alloc.free(_.bytes_val); }
            }
        }
        _.str_val = "";
        _.bytes_val = "";
        _.owned = false;
    }
}

/// Signals that one of a slice of expected field/variant names was expected.
pub struct OneOf {
    items: []const []const u8 = [],

    static fn init(items: []const []const u8): OneOf {
        return OneOf{ items: items };
    }

    /// Formats `OneOf` matching upstream `Display for OneOf`.
    fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        if (_.items.len == 0) {
            return unsafe { alloc.dupe(u8, "none") };
        }
        if (_.items.len == 1) {
            return std.fmt.allocPrint(alloc, "`{s}`", .{ _.items[0] });
        }
        if (_.items.len == 2) {
            return std.fmt.allocPrint(alloc, "`{s}` or `{s}`", .{ _.items[0], _.items[1] });
        }
        let out = OwnedBytes.init(alloc);
        out.appendSlice("one of ")?;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            out.appendByte('`')?;
            out.appendSlice(_.items[i])?;
            out.appendByte('`')?;
        }
        return out.toOwnedSlice();
    }
}

/// Discriminant for `Kind` (figment error kinds).
pub enum ErrorKindTag {
    Message,
    InvalidType,
    InvalidValue,
    InvalidLength,
    UnknownVariant,
    UnknownField,
    MissingField,
    DuplicateField,
    ISizeOutOfRange,
    USizeOutOfRange,
    Unsupported,
    UnsupportedKey,
}

/// An error kind, encapsulating all serde and figment error categories.
pub struct Kind {
    tag: ErrorKindTag = .Message,
    actual: Actual = Actual.unit(),
    text: []const u8 = "",
    text_owned: bool = false,
    expected: []const u8 = "",
    expected_owned: bool = false,
    expected_list: []const []const u8 = [],
    length_val: usize = 0,
    isize_val: isize = 0,
    usize_val: usize = 0,

    static fn message(msg: []const u8): Kind {
        return Kind{ tag: .Message, text: msg };
    }

    static fn messageOwned(alloc: std.mem.Allocator, msg: []const u8): Kind! {
        const dup = unsafe { alloc.dupe(u8, msg) }?;
        return Kind{ tag: .Message, text: dup, text_owned: true };
    }

    static fn invalidType(actual: Actual, expected: []const u8): Kind {
        return Kind{ tag: .InvalidType, actual: actual, expected: expected };
    }

    static fn invalidValue(actual: Actual, expected: []const u8): Kind {
        return Kind{ tag: .InvalidValue, actual: actual, expected: expected };
    }

    static fn invalidLength(len: usize, expected: []const u8): Kind {
        return Kind{ tag: .InvalidLength, length_val: len, expected: expected };
    }

    static fn unknownVariant(variant: []const u8, expected: []const []const u8): Kind {
        return Kind{ tag: .UnknownVariant, text: variant, expected_list: expected };
    }

    static fn unknownField(field: []const u8, expected: []const []const u8): Kind {
        return Kind{ tag: .UnknownField, text: field, expected_list: expected };
    }

    static fn missingField(field: []const u8): Kind {
        return Kind{ tag: .MissingField, text: field };
    }

    static fn missingFieldOwned(alloc: std.mem.Allocator, field: []const u8): Kind! {
        const dup = unsafe { alloc.dupe(u8, field) }?;
        return Kind{ tag: .MissingField, text: dup, text_owned: true };
    }

    static fn duplicateField(field: []const u8): Kind {
        return Kind{ tag: .DuplicateField, text: field };
    }

    static fn isizeOutOfRange(v: isize): Kind {
        return Kind{ tag: .ISizeOutOfRange, isize_val: v };
    }

    static fn usizeOutOfRange(v: usize): Kind {
        return Kind{ tag: .USizeOutOfRange, usize_val: v };
    }

    static fn unsupported(actual: Actual): Kind {
        return Kind{ tag: .Unsupported, actual: actual };
    }

    static fn unsupportedKey(actual: Actual, expected: []const u8): Kind {
        return Kind{ tag: .UnsupportedKey, actual: actual, expected: expected };
    }

    fn eq(other: Kind): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            .Message, .MissingField, .DuplicateField => std.mem.eql(u8, _.text, other.text),
            .InvalidType, .InvalidValue, .UnsupportedKey => _.actual.eq(other.actual) && std.mem.eql(u8, _.expected, other.expected),
            .InvalidLength => _.length_val == other.length_val && std.mem.eql(u8, _.expected, other.expected),
            .UnknownVariant, .UnknownField => blk: {
                if (!std.mem.eql(u8, _.text, other.text)) break :blk false;
                if (_.expected_list.len != other.expected_list.len) break :blk false;
                let i: usize = 0;
                while (i < _.expected_list.len) : (i += 1) {
                    if (!std.mem.eql(u8, _.expected_list[i], other.expected_list[i])) break :blk false;
                }
                break :blk true;
            },
            .ISizeOutOfRange => _.isize_val == other.isize_val,
            .USizeOutOfRange => _.usize_val == other.usize_val,
            .Unsupported => _.actual.eq(other.actual),
        };
    }

    /// Formats `Kind` matching upstream `Display for Kind`.
    fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        return switch (_.tag) {
            .Message => unsafe { alloc.dupe(u8, _.text) },
            .InvalidType => blk: {
                const act = _.actual.formatAlloc(alloc)?;
                defer { unsafe { alloc.free(act); } }
                break :blk std.fmt.allocPrint(alloc, "invalid type: found {s}, expected {s}", .{ act, _.expected });
            },
            .InvalidValue => blk: {
                const act = _.actual.formatAlloc(alloc)?;
                defer { unsafe { alloc.free(act); } }
                break :blk std.fmt.allocPrint(alloc, "invalid value {s}, expected {s}", .{ act, _.expected });
            },
            .InvalidLength => std.fmt.allocPrint(alloc, "invalid length {d}, expected {s}", .{ _.length_val, _.expected }),
            .UnknownVariant => blk: {
                const one = OneOf.init(_.expected_list).formatAlloc(alloc)?;
                defer { unsafe { alloc.free(one); } }
                break :blk std.fmt.allocPrint(alloc, "unknown variant: found `{s}`, expected `{s}`", .{ _.text, one });
            },
            .UnknownField => blk: {
                const one = OneOf.init(_.expected_list).formatAlloc(alloc)?;
                defer { unsafe { alloc.free(one); } }
                break :blk std.fmt.allocPrint(alloc, "unknown field: found `{s}`, expected `{s}`", .{ _.text, one });
            },
            .MissingField => std.fmt.allocPrint(alloc, "missing field `{s}`", .{ _.text }),
            .DuplicateField => std.fmt.allocPrint(alloc, "duplicate field `{s}`", .{ _.text }),
            .ISizeOutOfRange => std.fmt.allocPrint(alloc, "signed integer `{d}` is out of range", .{ _.isize_val }),
            .USizeOutOfRange => std.fmt.allocPrint(alloc, "unsigned integer `{d}` is out of range", .{ _.usize_val }),
            .Unsupported => blk: {
                const act = _.actual.formatAlloc(alloc)?;
                defer { unsafe { alloc.free(act); } }
                break :blk std.fmt.allocPrint(alloc, "unsupported type `{s}`", .{ act });
            },
            .UnsupportedKey => blk: {
                const act = _.actual.formatAlloc(alloc)?;
                defer { unsafe { alloc.free(act); } }
                break :blk std.fmt.allocPrint(alloc, "unsupported type `{s}` for key: must be `{s}`", .{ act, _.expected });
            },
        };
    }

    fn clone(alloc: std.mem.Allocator): Kind! {
        let copy = Kind{
            tag: _.tag,
            actual: _.actual,
            text: _.text,
            text_owned: _.text_owned,
            expected: _.expected,
            expected_owned: _.expected_owned,
            expected_list: _.expected_list,
            length_val: _.length_val,
            isize_val: _.isize_val,
            usize_val: _.usize_val,
        };
        copy.actual = _.actual.clone(alloc)?;
        if (_.text_owned && _.text.len > 0) {
            copy.text = unsafe { alloc.dupe(u8, _.text) }?;
        }
        if (_.expected_owned && _.expected.len > 0) {
            copy.expected = unsafe { alloc.dupe(u8, _.expected) }?;
        }
        return copy;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.actual.deinit(alloc);
        if (_.text_owned && _.text.len > 0) {
            unsafe { alloc.free(_.text); }
        }
        if (_.expected_owned && _.expected.len > 0) {
            unsafe { alloc.free(_.expected); }
        }
        _.text = "";
        _.expected = "";
        _.text_owned = false;
        _.expected_owned = false;
    }
}

/// An error produced while providing data or extracting a configuration.
/// Supports chaining multiple errors into a singly-linked list via `prev`.
pub struct FigmentDiagnostic {
    /// The tag of the value that errored, used to look up `metadata`.
    tag: Tag = Tag.Default(),
    /// The profile selected when the error occurred, if known.
    profile: Profile? = null,
    /// The metadata for the provider of the value that errored, if known.
    metadata: Metadata? = null,
    /// The path to the configuration key that errored, if known.
    path: std.ArrayList([]const u8) = .empty,
    /// Whether path entries are heap-owned.
    path_owned: bool = false,
    /// The error kind.
    kind: Kind = .{},
    /// Optional previous error in a multi-error chain.
    prev: *FigmentDiagnostic!? = null,

    /// Constructs a `FigmentDiagnostic` from a `Kind`.
    static fn fromKind(kind: Kind): FigmentDiagnostic {
        return FigmentDiagnostic{
            tag: Tag.Default(),
            profile: null,
            metadata: null,
            path: .empty,
            path_owned: false,
            kind: kind,
            prev: null,
        };
    }

    /// Constructs a `FigmentDiagnostic` with a borrowed message string.
    static fn fromMessage(msg: []const u8): FigmentDiagnostic {
        return FigmentDiagnostic.fromKind(Kind.message(msg));
    }

    /// Constructs a `FigmentDiagnostic` with an owned message string.
    static fn fromMessageOwned(alloc: std.mem.Allocator, msg: []const u8): FigmentDiagnostic! {
        const k = Kind.messageOwned(alloc, msg)?;
        return FigmentDiagnostic.fromKind(k);
    }

    /// Convenience constructor for `Kind.MissingField`.
    static fn missingField(field: []const u8): FigmentDiagnostic {
        return FigmentDiagnostic.fromKind(Kind.missingField(field));
    }

    /// Convenience constructor for `Kind.MissingField` with owned string.
    static fn missingFieldOwned(alloc: std.mem.Allocator, field: []const u8): FigmentDiagnostic! {
        const k = Kind.missingFieldOwned(alloc, field)?;
        return FigmentDiagnostic.fromKind(k);
    }

    /// Convenience constructor for `Kind.InvalidType`.
    static fn invalidType(actual: Actual, expected: []const u8): FigmentDiagnostic {
        return FigmentDiagnostic.fromKind(Kind.invalidType(actual, expected));
    }

    /// Convenience constructor for `Kind.InvalidValue`.
    static fn invalidValue(actual: Actual, expected: []const u8): FigmentDiagnostic {
        return FigmentDiagnostic.fromKind(Kind.invalidValue(actual, expected));
    }

    /// Convenience constructor for `Kind.InvalidLength`.
    static fn invalidLength(len: usize, expected: []const u8): FigmentDiagnostic {
        return FigmentDiagnostic.fromKind(Kind.invalidLength(len, expected));
    }

    /// Convenience constructor for `Kind.UnknownField`.
    static fn unknownField(field: []const u8, expected: []const []const u8): FigmentDiagnostic {
        return FigmentDiagnostic.fromKind(Kind.unknownField(field, expected));
    }

    /// Convenience constructor for `Kind.UnknownVariant`.
    static fn unknownVariant(variant: []const u8, expected: []const []const u8): FigmentDiagnostic {
        return FigmentDiagnostic.fromKind(Kind.unknownVariant(variant, expected));
    }

    /// Convenience constructor for `Kind.DuplicateField`.
    static fn duplicateField(field: []const u8): FigmentDiagnostic {
        return FigmentDiagnostic.fromKind(Kind.duplicateField(field));
    }

    /// Returns `true` if `self.kind` is `MissingField`.
    fn missing(): bool {
        return _.kind.tag == .MissingField;
    }

    /// Prepends a key segment to `self.path`.
    fn prefixInPlace(*_, alloc: std.mem.Allocator, key: []const u8): ! {
        const seg = unsafe { alloc.dupe(u8, key) }?;
        _.path_owned = true;
        _.path.insert(alloc, 0, seg)?;
    }

    /// Appends dot-delimited path segments (e.g. `"some.path"`) to `self.path`.
    fn appendPath(*_, alloc: std.mem.Allocator, dot_path: []const u8): ! {
        _.path_owned = true;
        let it = std.mem.splitScalar(u8, dot_path, '.');
        while (seg := it.next()) {
            if (seg.len > 0) {
                const dup = unsafe { alloc.dupe(u8, seg) }?;
                _.path.append(alloc, dup)?;
            }
        }
    }

    /// Sets `self.tag` if it is currently `Tag.Default()`.
    fn retag(*_, tag: Tag) {
        if (_.tag.isDefault()) {
            _.tag = tag;
        }
    }

    /// Resolves `metadata` and `profile` across the entire error chain using
    /// the given metadata map and selected profile.
    fn resolve(*_, alloc: std.mem.Allocator, metadata_map: TagMap<Metadata>, selected_profile: Profile): ! {
        let cur: *FigmentDiagnostic!? = _;
        while (e_ptr := cur) {
            unsafe {
                if (md := metadata_map.get(e_ptr.tag)) {
                    if (old_md := e_ptr.metadata) {
                        let m = old_md;
                        m.deinit(alloc);
                    }
                    e_ptr.metadata = md.clone(alloc)?;
                }
                if (old_prof := e_ptr.profile) {
                    let p = old_prof;
                    p.deinit(alloc);
                }
                if (tag_prof := e_ptr.tag.profile()) {
                    e_ptr.profile = tag_prof.clone(alloc)?;
                } else {
                    e_ptr.profile = selected_profile.clone(alloc)?;
                }
                cur = e_ptr.prev;
            }
        }
    }

    /// Prepends `self` onto `next_err` (setting `next_err.prev = self`) and returns `next_err`.
    /// Matches upstream `Error::chain`: `e1.chain(e2).chain(e3)` yields `e3 -> e2 -> e1`.
    fn chain(alloc: std.mem.Allocator, next_err: FigmentDiagnostic): FigmentDiagnostic! {
        let boxed = unsafe { alloc.create(FigmentDiagnostic) }?;
        unsafe {
            boxed.* = FigmentDiagnostic{
                tag: _.tag,
                profile: _.profile,
                metadata: _.metadata,
                path: _.path,
                path_owned: _.path_owned,
                kind: _.kind,
                prev: _.prev,
            };
        }
        return FigmentDiagnostic{
            tag: next_err.tag,
            profile: next_err.profile,
            metadata: next_err.metadata,
            path: next_err.path,
            kind: next_err.kind,
            prev: boxed,
        };
    }

    /// Returns the total number of errors in this chain.
    fn count(): usize {
        let n: usize = 1;
        let cur = _.prev;
        while (p := cur) {
            n += 1;
            cur = unsafe { p.prev };
        }
        return n;
    }

    /// Returns a non-owning iterator over all errors in this chain.
    fn iter(*_): ErrorIter {
        return ErrorIter{ current: _ };
    }

    /// Formats the entire error chain matching upstream `Display for Error`.
    fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);

        const kind_str = _.kind.formatAlloc(alloc)?;
        defer { unsafe { alloc.free(kind_str); } }
        out.appendSlice(alloc, kind_str)?;

        if (prof := _.profile) {
            if (md := _.metadata) {
                if (_.path.items.len > 0) {
                    const key = md.interpolate(alloc, prof, _.path.items)?;
                    defer { unsafe { alloc.free(key); } }
                    out.appendSlice(alloc, " for key \"")?;
                    out.appendSlice(alloc, key)?;
                    out.append(alloc, '"')?;
                }
            }
        }

        if (md := _.metadata) {
            if (src := md.source) {
                const src_str = src.formatAlloc(alloc)?;
                defer { unsafe { alloc.free(src_str); } }
                out.appendSlice(alloc, " in ")?;
                out.appendSlice(alloc, src_str)?;
                out.append(alloc, ' ')?;
                out.appendSlice(alloc, md.name)?;
            } else {
                out.appendSlice(alloc, " in ")?;
                out.appendSlice(alloc, md.name)?;
            }
        }

        if (prev_ptr := _.prev) {
            out.append(alloc, '\n')?;
            const prev_str = unsafe { prev_ptr.formatAlloc(alloc)? };
            defer { unsafe { alloc.free(prev_str); } }
            out.appendSlice(alloc, prev_str)?;
        }

        return out.toOwnedSlice(alloc);
    }

    /// Deep-clones this error and its entire `prev` chain.
    fn clone(alloc: std.mem.Allocator): FigmentDiagnostic! {
        let copy = FigmentDiagnostic{
            tag: _.tag,
            profile: null,
            metadata: null,
            path: .empty,
            path_owned: true,
            kind: _.kind.clone(alloc)?,
            prev: null,
        };
        errdefer copy.deinit(alloc);

        if (p := _.profile) {
            copy.profile = p.clone(alloc)?;
        }
        if (m := _.metadata) {
            copy.metadata = m.clone(alloc)?;
        }
        for (seg of _.path.items) {
            const dup = unsafe { alloc.dupe(u8, seg) }?;
            copy.path.append(alloc, dup)?;
        }
        if (prev_ptr := _.prev) {
            let boxed = unsafe { alloc.create(FigmentDiagnostic) }?;
            unsafe {
                boxed.* = prev_ptr.clone(alloc)?;
            }
            copy.prev = boxed;
        }
        return copy;
    }

    /// Frees all owned memory in this error and its `prev` chain.
    fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.profile) {
            let mut_p = p;
            mut_p.deinit(alloc);
            _.profile = null;
        }
        if (m := _.metadata) {
            let mut_m = m;
            mut_m.deinit(alloc);
            _.metadata = null;
        }
        if (_.path_owned) {
            for (seg of _.path.items) {
                if (seg.len > 0) unsafe { alloc.free(seg); }
            }
        }
        _.path.deinit(alloc);
        _.kind.deinit(alloc);
        if (prev_ptr := _.prev) {
            unsafe {
                prev_ptr.deinit(alloc);
                unsafe { alloc.destroy(prev_ptr); }
            }
            _.prev = null;
        }
    }
}

/// Non-owning iterator over a `FigmentDiagnostic` chain.
pub struct ErrorIter {
    current: *const FigmentDiagnostic!? = null,

    fn next(*_): (*const FigmentDiagnostic!)? {
        const ptr = _.current orelse return null;
        _.current = unsafe { ptr.prev };
        return ptr;
    }
}

/// Alias matching upstream `figment::Error`.
pub type FigmentError = FigmentDiagnostic;
pub type Error = FigmentDiagnostic;
