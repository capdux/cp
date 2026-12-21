// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_edit::key` (`Key`, `KeyMut`, `DottedKey`, `parseKeySegments`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlSpan } from "./spanned.cp";
import { Source, SourceSpan } from "./source.cp";
import { VecErrorSink, TomlError } from "./error.cp";
import { BufferTomlWriter, ToTomlKey, WriteTomlKey, writeTomlKeyStr, isBareKey } from "./writer.cp";
import { RawString, Decor } from "./edit_repr.cp";
import { VecEventReceiver, Parser } from "./parser.cp";
import { BufferStringBuilder, decodeKey } from "./decoder_string.cp";

/// Compile-time feature gate for `toml_edit::Key` and `KeyMut`.
const FEATURE_TOML_EDIT_KEY: bool = true;

/// Default leading decor for a table key.
pub const DEFAULT_KEY_PREFIX: []const u8 = "";

/// Default trailing decor for a table key before `=`.
pub const DEFAULT_KEY_SUFFIX: []const u8 = " ";

/// Lossless TOML key carrying its decoded string, optional raw source repr, and leaf/dotted decor (`toml_edit::Key`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Key {
    /// Decoded UTF-8 key text.
    pub key: []const u8 = "",
    /// Optional preserved raw representation (e.g. `"quoted"` or `'literal'` or bare).
    pub repr: RawString? = null,
    /// Decor around the leaf key segment (`key = value`).
    pub leaf_decor: Decor = Decor{},
    /// Decor around an intermediate dotted key segment (`a.b.c`).
    pub dotted_decor: Decor = Decor{},

    /// Creates a new `Key` from a decoded UTF-8 key string with default formatting.
    pub static fn new(key: []const u8): Key {
        return Key{
            key: key,
            repr: null,
            leaf_decor: Decor.empty(),
            dotted_decor: Decor.empty(),
        };
    }

    /// Creates a `Key` with preserved raw repr and leaf decor.
    pub static fn withRepr(key: []const u8, repr: RawString, leaf_decor: Decor): Key {
        return Key{
            key: key,
            repr: repr,
            leaf_decor: leaf_decor,
            dotted_decor: Decor.empty(),
        };
    }

    /// Parses a single or dotted TOML key string (e.g. `a."b.c".d`) into a list of `Key` segments.
    pub static fn parseSegments(
        allocator: std.mem.Allocator,
        input: []const u8,
        out: *ManagedVec<Key>,
    ): !TomlError? {
        let source = Source.new(input);
        let events = VecEventReceiver.init(allocator);
        defer events.deinit();
        let errors = VecErrorSink.init(allocator);
        defer errors.deinit();

        try Parser.parseKeyOnly(allocator, source, &events, &errors);
        if (first_err := errors.first()) {
            return TomlError.fromParseError(first_err, source);
        }

        let sb = BufferStringBuilder.init(allocator);
        defer sb.deinit();

        let pending_prefix: RawString? = null;
        let evs = events.items();
        let i: usize = 0;
        while (i < evs.len) {
            let ev = evs[i];
            if (ev.kind == .Whitespace) {
                if (out.items.len > 0 and pending_prefix == null) {
                    // Attach trailing ws to previous key if followed by KeySep or end
                    let last_idx = out.items.len - 1;
                    out.items[last_idx].leaf_decor.suffix = RawString.spanned(ev.span.toTomlSpan());
                } else {
                    pending_prefix = RawString.spanned(ev.span.toTomlSpan());
                }
            } else if (ev.kind == .SimpleKey) {
                if (raw := source.getEncoded(ev.span, ev.encoding)) {
                    decodeKey(raw, ev.span.start, &sb, &errors);
                    if (first_err := errors.first()) {
                        return TomlError.fromParseError(first_err, source);
                    }
                    let owned = try unsafe { allocator.dupe(u8, sb.asStr()) };
                    let k = Key{
                        key: owned,
                        repr: RawString.spanned(ev.span.toTomlSpan()),
                        leaf_decor: Decor.fromRaw(pending_prefix, null),
                        dotted_decor: Decor.fromRaw(pending_prefix, null),
                    };
                    pending_prefix = null;
                    try out.push(k);
                }
            } else if (ev.kind == .KeySep) {
                pending_prefix = null;
            }
            i += 1;
        }
        return null;
    }

    /// Returns the decoded UTF-8 key text.
    pub fn get(): []const u8 {
        return _.key;
    }

    /// Returns `true` if this key can be represented as an unquoted bare key.
    pub fn isBare(): bool {
        return isBareKey(_.key);
    }

    /// Returns the preserved raw repr if present.
    pub fn asRepr(): RawString? {
        return _.repr;
    }

    /// Returns the byte span of this key in the original source, if known.
    pub fn span(): TomlSpan? {
        if (r := _.repr) {
            return r.getSpan();
        }
        return null;
    }

    /// Returns a copy of `self` with a new leaf decor.
    pub fn withLeafDecor(decor: Decor): Key {
        return Key{
            key: _.key,
            repr: _.repr,
            leaf_decor: decor,
            dotted_decor: _.dotted_decor,
        };
    }

    /// Returns a copy of `self` with a new dotted decor.
    pub fn withDottedDecor(decor: Decor): Key {
        return Key{
            key: _.key,
            repr: _.repr,
            leaf_decor: _.leaf_decor,
            dotted_decor: decor,
        };
    }

    /// Resets formatting and raw repr to canonical defaults.
    pub fn fmt(*_) {
        _.repr = null;
        _.leaf_decor.clear();
        _.dotted_decor.clear();
    }

    /// Materializes spans against `input`.
    pub fn despan(*_, input: ([]const u8)?) {
        if (r := _.repr) {
            let mut_r = r;
            mut_r.despan(input);
            _.repr = mut_r;
        }
        _.leaf_decor.despan(input);
        _.dotted_decor.despan(input);
    }

    /// Returns `true` if `self` and `other` have equal decoded key strings.
    pub fn eql(other: Key): bool {
        return std.mem.eql(u8, _.key, other.key);
    }

    /// Returns `true` if `self`'s decoded key equals `name`.
    pub fn eqlStr(name: []const u8): bool {
        return std.mem.eql(u8, _.key, name);
    }

    /// Encodes the key text (without decor) into `writer`.
    pub fn encodeRepr(writer: *BufferTomlWriter, input: ([]const u8)?): !void {
        if (r := _.repr) {
            try writer.writeStr(r.asStrWithInput(input));
        } else {
            try writeTomlKeyStr(writer, _.key);
        }
    }

    /// Encodes the key with its leaf decor into `writer`.
    pub fn encodeLeaf(writer: *BufferTomlWriter, input: ([]const u8)?, default_prefix: []const u8, default_suffix: []const u8): !void {
        try _.leaf_decor.writePrefix(writer, input, default_prefix);
        try _.encodeRepr(writer, input);
        try _.leaf_decor.writeSuffix(writer, input, default_suffix);
    }

    /// Encodes the key with its dotted decor into `writer`.
    pub fn encodeDotted(writer: *BufferTomlWriter, input: ([]const u8)?, default_prefix: []const u8, default_suffix: []const u8): !void {
        try _.dotted_decor.writePrefix(writer, input, default_prefix);
        try _.encodeRepr(writer, input);
        try _.dotted_decor.writeSuffix(writer, input, default_suffix);
    }
}

impl WriteTomlKey for Key {
    pub fn writeTomlKey(writer: *BufferTomlWriter): !void {
        try writeTomlKeyStr(writer, _.key);
    }
}

impl ToTomlKey for Key {
    pub fn toTomlKey(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        try writeTomlKeyStr(&w, _.key);
        return try w.toOwnedSlice();
    }
}

/// Mutable view into a `Key` stored inside an `EditTable` or `EditInlineTable` (`toml_edit::KeyMut`).
///
/// Permits modifying formatting/decor without mutating the underlying key identity string.
pub struct KeyMut {
    /// Pointer to the underlying `Key`.
    pub target: *Key,

    /// Wraps a mutable pointer to a `Key`.
    pub static fn fromPtr(target: *Key): KeyMut {
        return KeyMut{ target: target };
    }

    /// Returns the immutable decoded key text.
    pub fn get(): []const u8 {
        return _.target.key;
    }

    /// Returns a mutable pointer to the leaf decor.
    pub fn leafDecorMut(*_): *Decor {
        return &_.target.leaf_decor;
    }

    /// Returns a mutable pointer to the dotted decor.
    pub fn dottedDecorMut(*_): *Decor {
        return &_.target.dotted_decor;
    }

    /// Resets formatting and raw repr on the underlying key.
    pub fn fmt(*_) {
        _.target.fmt();
    }
}

/// Helper to encode a dotted key path (`[a, b, c]` -> `a.b.c`) into `writer`.
pub fn encodeDottedPath(writer: *BufferTomlWriter, path: []const Key, input: ([]const u8)?): !void {
    let i: usize = 0;
    while (i < path.len) {
        if (i > 0) {
            try writer.keySep();
        }
        try path[i].encodeDotted(writer, input, "", "");
        i += 1;
    }
}
