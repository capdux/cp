// keyboard-types/src/key.cp — Logical `Key` value (`Named(NamedKey)` or `Character([]const u8)`).
// 1:1 port of crates.io/keyboard-types@0.8.3/src/key.rs.

import { NamedKey } from "./named_key.cp";

const std = @import("std");

/// Discriminant for `Key`.
pub enum KeyKind: u8 {
    Named = 0,
    Character = 1,
}

/// Logical key value representing either a W3C `NamedKey` or a Unicode character string.
pub struct Key {
    kind: KeyKind = KeyKind.Named,
    named_key: NamedKey = NamedKey.Unidentified,
    char_str: []const u8 = "",

    /// Default key value (`NamedKey.Unidentified`).
    pub static fn default(): Key {
        return Key {
            kind: KeyKind.Named,
            named_key: NamedKey.Unidentified,
            char_str: "",
        };
    }

    /// Construct a `Key` from a `NamedKey`.
    pub static fn named(nk: NamedKey): Key {
        return Key {
            kind: KeyKind.Named,
            named_key: nk,
            char_str: "",
        };
    }

    /// Construct a `Key` from a character string (e.g. `"a"`, `"A"`, `"é"`, `"€"`).
    pub static fn character(s: []const u8): Key {
        return Key {
            kind: KeyKind.Character,
            named_key: NamedKey.Unidentified,
            char_str: s,
        };
    }

    /// Parse a W3C `KeyboardEvent.key` string into a `NamedKey` if recognized,
    /// otherwise into a `Key.character(s)`.
    pub static fn fromStr(s: []const u8): Key {
        if (nk := NamedKey.fromStr(s)) {
            return Key.named(nk);
        }
        return Key.character(s);
    }

    /// Return `true` if this key is a `NamedKey`.
    pub fn isNamed(): bool {
        return _.kind == KeyKind.Named;
    }

    /// Return `true` if this key is a character string.
    pub fn isCharacter(): bool {
        return _.kind == KeyKind.Character;
    }

    /// Return the `NamedKey` if `Named`, otherwise `null`.
    pub fn asNamed(): NamedKey? {
        return if (_.kind == KeyKind.Named) _.named_key else null;
    }

    /// Return the character string if `Character`, otherwise `null`.
    pub fn asCharacter(): ([]const u8)? {
        return if (_.kind == KeyKind.Character) _.char_str else null;
    }

    /// Return the W3C string representation for either `Named` or `Character`.
    pub fn toStr(): []const u8 {
        return switch (_.kind) {
            .Named => _.named_key.toStr(),
            .Character => _.char_str,
        };
    }

    /// Exact equality comparison.
    pub fn eql(other: Key): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Named => _.named_key == other.named_key,
            .Character => std.mem.eql(u8, _.char_str, other.char_str),
        };
    }

    /// Equality comparison that matches single ASCII letters case-insensitively (used by `ShortcutMatcher`).
    pub fn eqlIgnoreAsciiCase(other: Key): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Named => _.named_key == other.named_key,
            .Character => std.ascii.eqlIgnoreCase(_.char_str, other.char_str),
        };
    }

    /// Return the first Unicode codepoint if `Character` is non-empty, else `null`.
    pub fn firstChar(): u21? {
        if (_.kind != KeyKind.Character || _.char_str.len == 0) return null;
        const seq_len = std.unicode.utf8ByteSequenceLength(_.char_str[0]) catch return null;
        if (seq_len > _.char_str.len) return null;
        return std.unicode.utf8Decode(_.char_str[0..seq_len]) catch null;
    }

    /// Return `true` if this key represents a Dead key.
    pub fn isDead(): bool {
        return _.kind == KeyKind.Named && _.named_key == NamedKey.Dead;
    }

    /// Return `true` if this key is `NamedKey.Unidentified`.
    pub fn isUnidentified(): bool {
        return _.kind == KeyKind.Named && _.named_key == NamedKey.Unidentified;
    }
}
