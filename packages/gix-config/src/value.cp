// packages/gix-config/src/value.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/value/normalize.rs`, value escaping,
// subsection escaping/validation, and case-insensitive `SectionName` / `ValueName`.

const std = @import("std");
import { isAlpha, isAlnum, isSpace, eqIgnoreCase, strEq } from "cap:ascii";
import { LookupError } from "./lookup.cp";

/// Git's definition of ASCII whitespace (matching `gix_utils::git_is_space`):
/// space (`' '`), horizontal tab (`'\t'`), newline (`'\n'`), vertical tab (`0x0B`),
/// form feed (`0x0C`), and carriage return (`'\r'`).
pub fn gitIsSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C;
}

/// Return true if `input` contains either `\` or `"`.
fn containsBackslashOrQuote(input: []const u8): bool {
    for (i of 0..input.len) {
        const b = input[i];
        if (b == '\\' || b == '"') return true;
    }
    return false;
}

/// Return true if `input` contains any byte in `set`.
pub fn containsAnyByte(input: []const u8, set: []const u8): bool {
    for (i of 0..input.len) {
        const b = input[i];
        for (j of 0..set.len) {
            if (b == set[j]) return true;
        }
    }
    return false;
}

/// Copy-on-write normalized byte string returned by `normalizeCow()`.
pub struct NormalizedValue {
    pub bytes: []const u8 = "",
    pub owned_buf: ([]u8)? = null;

    pub static fn borrowed(slice: []const u8): NormalizedValue {
        return NormalizedValue { bytes: slice, owned_buf: null };
    }

    pub static fn fromOwned(slice: []u8): NormalizedValue {
        return NormalizedValue { bytes: slice, owned_buf: slice };
    }

    pub fn isOwned(): bool {
        return _.owned_buf != null;
    }

    /// Return an owned copy of the bytes regardless of whether this value is borrowed or owned.
    pub fn toOwned(alloc: std.mem.Allocator): ([]u8)? {
        return alloc.dupe(u8, _.bytes) catch null;
    }

    /// Free the buffer if owned.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (buf := _.owned_buf) {
            alloc.free(buf);
        }
        _.bytes = "";
        _.owned_buf = null;
    }
}

/// Remove quotes, if any, from `input`, and transform escape sequences `\n`, `\t`, and `\b`
/// into newline, tab, and backspace (`0x08`) respectively, matching how `git` interprets them.
///
/// If normalization requires no byte changes (including when it only strips enclosing quotes
/// with no inner quotes or backslashes), the returned `NormalizedValue` borrows directly from `input`.
pub fn normalizeCow(alloc: std.mem.Allocator, input: []const u8): NormalizedValue? {
    // Fast path: strip enclosing quotes without allocation if inner slice has no `\` or `"`.
    if (input.len >= 2 && input[0] == '"' && input[input.len - 1] == '"') {
        const inner = input[1 .. input.len - 1];
        if (!containsBackslashOrQuote(inner)) {
            return NormalizedValue.borrowed(inner);
        }
    }

    if (!containsBackslashOrQuote(input)) {
        return NormalizedValue.borrowed(input);
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    out.ensureTotalCapacity(alloc, input.len) catch return null;

    let i: usize = 0;
    let is_in_quotes = false;
    while (i < input.len) {
        const c = input[i];
        i += 1;
        if (c == '\\') {
            if (i >= input.len) break;
            const esc = input[i];
            i += 1;
            if (esc == 'n') {
                out.append(alloc, '\n') catch return null;
            } else if (esc == 't') {
                out.append(alloc, '\t') catch return null;
            } else if (esc == 'b') {
                out.append(alloc, 0x08) catch return null;
            } else {
                out.append(alloc, esc) catch return null;
            }
        } else if (c == '"') {
            is_in_quotes = !is_in_quotes;
        } else if (!is_in_quotes && out.items.len == 0 && gitIsSpace(c)) {
            // Empty quotes contribute no bytes, so Git keeps ignoring unquoted leading whitespace after them.
            continue;
        } else {
            out.append(alloc, c) catch return null;
        }
    }

    const owned_slice = out.toOwnedSlice(alloc) catch return null;
    return NormalizedValue.fromOwned(owned_slice);
}

/// Normalize `input` and always return an owned slice allocated with `alloc`.
pub fn normalize(alloc: std.mem.Allocator, input: []const u8): ([]u8)? {
    const cow = normalizeCow(alloc, input) ?? return null;
    if (buf := cow.owned_buf) {
        return buf;
    }
    return alloc.dupe(u8, cow.bytes) catch null;
}

/// Return true if `value` requires surrounding double quotes when written to a git-config file
/// (leading/trailing ASCII whitespace or comment markers `;` / `#`).
pub fn needsQuoting(value: []const u8): bool {
    if (value.len == 0) return false;
    if (isSpace(value[0]) || isSpace(value[value.len - 1])) return true;
    return containsAnyByte(value, ";#");
}

/// Escape and quote `value` for serialization into a git-config file, matching `file::mutable::escape_value`.
/// Caller owns the returned slice.
pub fn escapeValue(alloc: std.mem.Allocator, value: []const u8): ([]u8)? {
    const quote = needsQuoting(value);
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);
    const pad: usize = if (quote) 2 else 0;
    buf.ensureTotalCapacity(alloc, value.len + pad) catch return null;

    if (quote) {
        buf.append(alloc, '"') catch return null;
    }

    for (i of 0..value.len) {
        const b = value[i];
        if (b == '\n') {
            buf.appendSlice(alloc, "\\n") catch return null;
        } else if (b == '\t') {
            buf.appendSlice(alloc, "\\t") catch return null;
        } else if (b == '"') {
            buf.appendSlice(alloc, "\\\"") catch return null;
        } else if (b == '\\') {
            buf.appendSlice(alloc, "\\\\") catch return null;
        } else {
            buf.append(alloc, b) catch return null;
        }
    }

    if (quote) {
        buf.append(alloc, '"') catch return null;
    }

    return buf.toOwnedSlice(alloc) catch null;
}

/// Append `name` escaped for a quoted subsection header (`\` -> `\\`, `"` -> `\"`) into `out`.
pub fn writeEscapedSubsection(alloc: std.mem.Allocator, name: []const u8, out: *std.ArrayList(u8)): bool {
    for (i of 0..name.len) {
        const b = name[i];
        if (b == '\\') {
            out.appendSlice(alloc, "\\\\") catch return false;
        } else if (b == '"') {
            out.appendSlice(alloc, "\\\"") catch return false;
        } else {
            out.append(alloc, b) catch return false;
        }
    }
    return true;
}

/// Return true if `name` is valid as a subsection name, like `origin` in `[remote "origin"]`.
/// Subsection names must not contain `\n` or `\0`.
pub fn isValidSubsection(name: []const u8): bool {
    for (i of 0..name.len) {
        const b = name[i];
        if (b == '\n' || b == 0) return false;
    }
    return true;
}

/// Return true if `name` is valid as a section name (non-empty, ASCII alphanumeric or `-`).
pub fn isValidSectionName(name: []const u8): bool {
    if (name.len == 0) return false;
    for (i of 0..name.len) {
        const b = name[i];
        if (!isAlnum(b) && b != '-') return false;
    }
    return true;
}

/// Return true if `name` is valid as a header section name (ASCII alphanumeric or `-`, empty permitted by Git).
pub fn isValidHeaderSectionName(name: []const u8): bool {
    for (i of 0..name.len) {
        const b = name[i];
        if (!isAlnum(b) && b != '-') return false;
    }
    return true;
}

/// Return true if `name` is valid as a value key name (starts with ASCII letter, followed by ASCII alphanumeric or `-`).
pub fn isValidValueName(name: []const u8): bool {
    if (name.len == 0) return false;
    if (!isAlpha(name[0])) return false;
    for (i of 1..name.len) {
        const b = name[i];
        if (!isAlnum(b) && b != '-') return false;
    }
    return true;
}

/// Compare two ASCII strings case-insensitively (`-1`, `0`, `1`).
pub fn cmpIgnoreAsciiCase(a: []const u8, b: []const u8): i8 {
    const min_len = if (a.len < b.len) a.len else b.len;
    for (i of 0..min_len) {
        const ca = std.ascii.toLower(a[i]);
        const cb = std.ascii.toLower(b[i]);
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

/// Compute a case-insensitive 64-bit FNV-1a hash of an ASCII byte slice.
pub fn hashIgnoreAsciiCase(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (i of 0..bytes.len) {
        h ^= @as(u64, std.ascii.toLower(bytes[i]));
        h *%= 0x100000001b3;
    }
    return h;
}

/// Convert `bytes` to an owned lowercase ASCII copy allocated with `alloc`.
pub fn toAsciiLowerOwned(alloc: std.mem.Allocator, bytes: []const u8): ([]u8)? {
    let out = alloc.alloc(u8, bytes.len) catch return null;
    for (i of 0..bytes.len) {
        out[i] = std.ascii.toLower(bytes[i]);
    }
    return out;
}

/// Wrapper struct for section header names, like `remote`, with ASCII case-insensitive comparison.
pub struct SectionName {
    pub bytes: []const u8 = "";
    pub owned: bool = false;

    pub static fn fromStrUnchecked(s: []const u8): SectionName {
        return SectionName { bytes: s, owned: false };
    }

    pub static fn tryFromBorrowed(s: []const u8): SectionNameResult {
        if (!isValidSectionName(s)) {
            return SectionNameResult { err: LookupError.invalidSectionName() };
        }
        return SectionNameResult { value: SectionName { bytes: s, owned: false } };
    }

    pub static fn tryFromOwned(alloc: std.mem.Allocator, s: []const u8): SectionNameResult {
        if (!isValidSectionName(s)) {
            return SectionNameResult { err: LookupError.invalidSectionName() };
        }
        const dup = alloc.dupe(u8, s) catch {
            return SectionNameResult { err: LookupError.outOfMemory() };
        };
        return SectionNameResult { value: SectionName { bytes: dup, owned: true } };
    }

    pub fn asStr(): []const u8 {
        return _.bytes;
    }

    pub fn eql(other: SectionName): bool {
        return eqIgnoreCase(_.bytes, other.bytes);
    }

    pub fn cmp(other: SectionName): i8 {
        return cmpIgnoreAsciiCase(_.bytes, other.bytes);
    }

    pub fn hash(): u64 {
        return hashIgnoreAsciiCase(_.bytes);
    }

    pub fn clone(alloc: std.mem.Allocator): SectionName? {
        const dup = alloc.dupe(u8, _.bytes) catch return null;
        return SectionName { bytes: dup, owned: true };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            alloc.free(_.bytes);
        }
        _.bytes = "";
        _.owned = false;
    }
}

pub struct SectionNameResult {
    pub value: SectionName = SectionName {},
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Wrapper struct for value names, like `path` in `include.path`, with ASCII case-insensitive comparison.
pub struct ValueName {
    pub bytes: []const u8 = "";
    pub owned: bool = false;

    pub static fn fromStrUnchecked(s: []const u8): ValueName {
        return ValueName { bytes: s, owned: false };
    }

    pub static fn tryFromBorrowed(s: []const u8): ValueNameResult {
        if (!isValidValueName(s)) {
            return ValueNameResult { err: LookupError.invalidValueName() };
        }
        return ValueNameResult { value: ValueName { bytes: s, owned: false } };
    }

    pub static fn tryFromOwned(alloc: std.mem.Allocator, s: []const u8): ValueNameResult {
        if (!isValidValueName(s)) {
            return ValueNameResult { err: LookupError.invalidValueName() };
        }
        const dup = alloc.dupe(u8, s) catch {
            return ValueNameResult { err: LookupError.outOfMemory() };
        };
        return ValueNameResult { value: ValueName { bytes: dup, owned: true } };
    }

    pub fn asStr(): []const u8 {
        return _.bytes;
    }

    pub fn eql(other: ValueName): bool {
        return eqIgnoreCase(_.bytes, other.bytes);
    }

    pub fn cmp(other: ValueName): i8 {
        return cmpIgnoreAsciiCase(_.bytes, other.bytes);
    }

    pub fn hash(): u64 {
        return hashIgnoreAsciiCase(_.bytes);
    }

    pub fn clone(alloc: std.mem.Allocator): ValueName? {
        const dup = alloc.dupe(u8, _.bytes) catch return null;
        return ValueName { bytes: dup, owned: true };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            alloc.free(_.bytes);
        }
        _.bytes = "";
        _.owned = false;
    }
}

pub struct ValueNameResult {
    pub value: ValueName = ValueName {},
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}
