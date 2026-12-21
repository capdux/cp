// packages/gix-config/src/key.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/key.rs` and `src/parse/section/unvalidated.rs`.

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { isValidUtf8 } from "cap:utf8";

/// Find the first index of `needle` in `haystack`, or `null`.
fn indexOfByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == needle) return i;
    }
    return null;
}

/// Find the last index of `needle` in `haystack`, or `null`.
fn lastIndexOfByte(haystack: []const u8, needle: u8): usize? {
    let i = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) return i;
    }
    return null;
}

/// An unvalidated parse result of parsing input like `remote.origin.url` or `core.bare`.
pub struct KeyRef {
    /// The name of the section, like `core` in `core.bare`.
    pub section_name: []const u8 = "";
    /// The name of the subsection, like `origin` in `remote.origin.url`.
    pub subsection_name: ([]const u8)? = null;
    /// The name of the section key, like `url` in `remote.origin.url`.
    pub value_name: []const u8 = "";

    /// Construct a `KeyRef` directly from its components.
    pub static fn init(section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): KeyRef {
        return KeyRef {
            section_name: section_name,
            subsection_name: subsection_name,
            value_name: value_name,
        };
    }

    /// Parse `input` like `core.bare` or `remote.origin.url` as a `KeyRef` to make its fields available,
    /// or `null` if there were not at least 2 tokens separated by `.` or if section/value names are not valid UTF-8.
    ///
    /// Note that `input` is not validated for git-config identifier rules.
    /// Multi-dot subsections like `url.https://example.com.insteadOf` are split at the first `.` and last `.`:
    /// - `section_name` = `"url"`
    /// - `subsection_name` = `"https://example.com"`
    /// - `value_name` = `"insteadOf"`
    pub static fn parseUnvalidated(input: []const u8): KeyRef? {
        const first_dot = indexOfByte(input, '.') ?? return null;
        const section_name = input[0..first_dot];
        const rest = input[first_dot + 1 ..];

        let subsection_name: ([]const u8)? = null;
        let value_name: []const u8 = rest;
        if (last_dot := lastIndexOfByte(rest, '.')) {
            subsection_name = rest[0..last_dot];
            value_name = rest[last_dot + 1 ..];
        }

        if (!isValidUtf8(section_name) || !isValidUtf8(value_name)) {
            return null;
        }

        return KeyRef {
            section_name: section_name,
            subsection_name: subsection_name,
            value_name: value_name,
        };
    }

    /// Parse `input` or return an empty invalid `KeyRef` checkable via `isEmpty()`.
    pub static fn tryFromBytes(input: []const u8): KeyRef? {
        return KeyRef.parseUnvalidated(input);
    }

    /// Return true if two `KeyRef` instances are byte-for-byte equal.
    pub fn eql(other: KeyRef): bool {
        if (!strEq(_.section_name, other.section_name)) return false;
        if (!strEq(_.value_name, other.value_name)) return false;
        if (a := _.subsection_name) {
            if (b := other.subsection_name) {
                return strEq(a, b);
            }
            return false;
        }
        return other.subsection_name == null;
    }

    /// Return true if two `KeyRef` instances match semantically according to git-config rules:
    /// section name and value name are ASCII case-insensitive, while subsection name is case-sensitive.
    pub fn eqlSemantic(other: KeyRef): bool {
        if (!eqIgnoreCase(_.section_name, other.section_name)) return false;
        if (!eqIgnoreCase(_.value_name, other.value_name)) return false;
        if (a := _.subsection_name) {
            if (b := other.subsection_name) {
                return strEq(a, b);
            }
            return false;
        }
        return other.subsection_name == null;
    }

    /// Format this key back into `section[.subsection].value` using `alloc`.
    pub fn toOwnedString(alloc: std.mem.Allocator): ([]u8)? {
        if (sub := _.subsection_name) {
            return std.fmt.allocPrint(alloc, "{s}.{s}.{s}", .{ _.section_name, sub, _.value_name }) catch null;
        }
        return std.fmt.allocPrint(alloc, "{s}.{s}", .{ _.section_name, _.value_name }) catch null;
    }

    /// Clone this `KeyRef` into an owned `Key`.
    pub fn toOwned(alloc: std.mem.Allocator): Key? {
        const sec = unsafe { alloc.dupe(u8, _.section_name) } catch return null;
        errdefer { unsafe { alloc.free(sec); } }
        let sub_owned: ([]u8)? = null;
        if (sub := _.subsection_name) {
            sub_owned = unsafe { alloc.dupe(u8, sub) } catch return null;
        }
        errdefer if (s := sub_owned) unsafe { alloc.free(s); }
        const val = unsafe { alloc.dupe(u8, _.value_name) } catch return null;
        return Key {
            section_name: sec,
            subsection_name: sub_owned,
            value_name: val,
        };
    }
}

/// An owned Git configuration key with heap-allocated section, optional subsection, and value names.
pub struct Key {
    pub section_name: []u8 = "",
    pub subsection_name: ([]u8)? = null;
    pub value_name: []u8 = "",

    /// Parse `input` into an owned `Key`, or `null` if invalid or out of memory.
    pub static fn parseOwned(alloc: std.mem.Allocator, input: []const u8): Key? {
        const kr = KeyRef.parseUnvalidated(input) ?? return null;
        return kr.toOwned(alloc);
    }

    /// Borrow this owned `Key` as a `KeyRef`.
    pub fn asRef(): KeyRef {
        let sub_ref: ([]const u8)? = null;
        if (s := _.subsection_name) {
            sub_ref = s;
        }
        return KeyRef {
            section_name: _.section_name,
            subsection_name: sub_ref,
            value_name: _.value_name,
        };
    }

    /// Free all owned buffers in this `Key`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.section_name.len > 0) unsafe { alloc.free(_.section_name); }
        if (s := _.subsection_name) {
            unsafe { alloc.free(s); }
        }
        if (_.value_name.len > 0) unsafe { alloc.free(_.value_name); }
        _.section_name = "";
        _.subsection_name = null;
        _.value_name = "";
    }
}

/// An unvalidated parse result of a key for a section, parsing input like `remote.origin` or `core`.
/// Mirrors `gix_config::parse::section::unvalidated::KeyRef`.
pub struct SectionKeyRef {
    /// The name of the section, like `remote` in `remote.origin`.
    pub section_name: []const u8 = "";
    /// The name of the sub-section, like `origin` in `remote.origin`.
    pub subsection_name: ([]const u8)? = null;

    /// Construct a `SectionKeyRef` directly.
    pub static fn init(section_name: []const u8, subsection_name: ([]const u8)?): SectionKeyRef {
        return SectionKeyRef {
            section_name: section_name,
            subsection_name: subsection_name,
        };
    }

    /// Parse `input` like `remote.origin` or `core` into a `SectionKeyRef`.
    /// Splits on the first `.` if present; validates UTF-8 for `section_name`.
    pub static fn parse(input: []const u8): SectionKeyRef? {
        if (dot := indexOfByte(input, '.')) {
            const sec = input[0..dot];
            if (!isValidUtf8(sec)) return null;
            return SectionKeyRef {
                section_name: sec,
                subsection_name: input[dot + 1 ..],
            };
        }
        if (!isValidUtf8(input)) return null;
        return SectionKeyRef {
            section_name: input,
            subsection_name: null,
        };
    }

    /// Return true if two `SectionKeyRef` values are byte-for-byte equal.
    pub fn eql(other: SectionKeyRef): bool {
        if (!strEq(_.section_name, other.section_name)) return false;
        if (a := _.subsection_name) {
            if (b := other.subsection_name) {
                return strEq(a, b);
            }
            return false;
        }
        return other.subsection_name == null;
    }

    /// Return true if two `SectionKeyRef` values match semantically (section ASCII-case-insensitive, subsection exact).
    pub fn eqlSemantic(other: SectionKeyRef): bool {
        if (!eqIgnoreCase(_.section_name, other.section_name)) return false;
        if (a := _.subsection_name) {
            if (b := other.subsection_name) {
                return strEq(a, b);
            }
            return false;
        }
        return other.subsection_name == null;
    }
}
