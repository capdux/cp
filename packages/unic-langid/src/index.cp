// Source: crates.io/unic-langid@0.9.6 (https://github.com/zbraniecki/unic-locale, MIT OR Apache-2.0) | Upstream LOC: 1013 -> CP LOC: 987 (97.4%)
//
// Core API for parsing, manipulating, matching, canonicalizing, and serializing
// Unicode Language Identifiers per BCP 47 / UTS #35 (LDML 3.1).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import * as subtags_mod from "./subtags.cp";
import * as layout_mod from "./layout_table.cp";

pub const ParserError = subtags_mod.ParserError;
pub const LanguageIdentifierError = subtags_mod.LanguageIdentifierError;
pub const Language = subtags_mod.Language;
pub const Script = subtags_mod.Script;
pub const Region = subtags_mod.Region;
pub const Variant = subtags_mod.Variant;
pub const CharacterDirection = layout_mod.CharacterDirection;

pub const SCRIPTS_CHARACTER_DIRECTION_LTR = layout_mod.SCRIPTS_CHARACTER_DIRECTION_LTR;
pub const SCRIPTS_CHARACTER_DIRECTION_RTL = layout_mod.SCRIPTS_CHARACTER_DIRECTION_RTL;
pub const SCRIPTS_CHARACTER_DIRECTION_TTB = layout_mod.SCRIPTS_CHARACTER_DIRECTION_TTB;
pub const LANGS_CHARACTER_DIRECTION_RTL = layout_mod.LANGS_CHARACTER_DIRECTION_RTL;

// ---------------------------------------------------------------------------
// Peekable Subtag Separator Iterator (splits on '-' or '_')
// ---------------------------------------------------------------------------

/// Peekable iterator splitting a byte slice on BCP 47 / POSIX separators (`-` and `_`).
pub struct SubtagIter {
    data: []const u8,
    pos: usize,
    done: bool,

    pub static fn init(input: []const u8): SubtagIter {
        return SubtagIter{
            data: input,
            pos: 0,
            done: false,
        };
    }

    pub fn peek(): ([]const u8)? {
        if (_.done) {
            return null;
        }
        let end = _.pos;
        while (end < _.data.len && _.data[end] != '-' && _.data[end] != '_') {
            end += 1;
        }
        return _.data[_.pos..end];
    }

    pub fn next(*_): ([]const u8)? {
        if (_.done) {
            return null;
        }
        let end = _.pos;
        while (end < _.data.len && _.data[end] != '-' && _.data[end] != '_') {
            end += 1;
        }
        const slice = _.data[_.pos..end];
        if (end >= _.data.len) {
            _.done = true;
            _.pos = _.data.len;
        } else {
            _.pos = end + 1;
        }
        return slice;
    }
}

// ---------------------------------------------------------------------------
// Variant Sorting & Deduplication Helper
// ---------------------------------------------------------------------------

/// Sorts variants in-place lexicographically and deduplicates adjacent equals.
/// Returns the new deduplicated length.
fn sortAndDedupVariants(items: []Variant): usize {
    if (items.len <= 1) {
        return items.len;
    }
    // Insertion sort (variants arrays are tiny, typically 1..4 items)
    for (i of 1..items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].order(key) == .gt) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
    // Deduplicate in-place
    let write_idx: usize = 1;
    for (read_idx of 1..items.len) {
        if (!items[read_idx].eql(items[write_idx - 1])) {
            items[write_idx] = items[read_idx];
            write_idx += 1;
        }
    }
    return write_idx;
}

// ---------------------------------------------------------------------------
// LanguageIdentifier Core Struct (UTS #35 / BCP 47)
// ---------------------------------------------------------------------------

/// Owned parts tuple returned by `LanguageIdentifier.intoParts`.
pub struct Parts {
    pub language: Language,
    pub script: Script?,
    pub region: Region?,
    pub variants: []Variant,
}

const EMPTY_VARIANTS: [0]Variant = [];

/// Core struct representing a canonicalized Unicode Language Identifier.
/// Supports inline storage for zero-allocation common identifiers and optional
/// heap-backed variant slices (call `deinit(alloc)` when owned).
pub struct LanguageIdentifier {
    pub language: Language,
    pub script: Script?,
    pub region: Region?,
    variants_buf: ([]Variant)?,

    /// Default undetermined language identifier (`"und"`).
    pub static fn default(): LanguageIdentifier {
        return LanguageIdentifier{
            language: Language.default(),
            script: null,
            region: null,
            variants_buf: null,
        };
    }

    /// Releases any heap-allocated variant slice.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.variants_buf) {
            unsafe { alloc.free(v); }
            _.variants_buf = null;
        }
    }

    /// Clones this `LanguageIdentifier` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): LanguageIdentifierError!LanguageIdentifier {
        let cloned_variants: ([]Variant)? = null;
        if (v := _.variants_buf) {
            if (v.len > 0) {
                const duped = try unsafe { alloc.dupe(Variant, v) };
                cloned_variants = duped;
            }
        }
        return LanguageIdentifier{
            language: _.language,
            script: _.script,
            region: _.region,
            variants_buf: cloned_variants,
        };
    }

    /// Parses a UTF-8 byte slice into a well-formed, canonicalized `LanguageIdentifier`.
    pub static fn fromBytes(alloc: std.mem.Allocator, v: []const u8): LanguageIdentifierError!LanguageIdentifier {
        return try parseLanguageIdentifier(alloc, v);
    }

    /// Parses a string slice into a `LanguageIdentifier`.
    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): LanguageIdentifierError!LanguageIdentifier {
        return try parseLanguageIdentifier(alloc, s);
    }

    /// Constructs a `LanguageIdentifier` from pre-parsed subtags.
    /// Variants are automatically sorted and deduplicated.
    pub static fn fromParts(
        alloc: std.mem.Allocator,
        language_in: Language,
        script_in: Script?,
        region_in: Region?,
        variants_in: []const Variant,
    ): LanguageIdentifierError!LanguageIdentifier {
        let owned_variants: ([]Variant)? = null;
        if (variants_in.len > 0) {
            let tmp = try unsafe { alloc.dupe(Variant, variants_in) };
            const new_len = sortAndDedupVariants(tmp);
            if (new_len < tmp.len) {
                const shrunk = try unsafe { alloc.dupe(Variant, tmp[0..new_len]) };
                unsafe { alloc.free(tmp); }
                owned_variants = shrunk;
            } else {
                owned_variants = tmp;
            }
        }
        return LanguageIdentifier{
            language: language_in,
            script: script_in,
            region: region_in,
            variants_buf: owned_variants,
        };
    }

    /// Constructs a `LanguageIdentifier` from raw pre-sorted, deduplicated parts.
    pub static fn fromRawPartsUnchecked(
        language_in: Language,
        script_in: Script?,
        region_in: Region?,
        variants_in: ([]Variant)?,
    ): LanguageIdentifier {
        return LanguageIdentifier{
            language: language_in,
            script: script_in,
            region: region_in,
            variants_buf: variants_in,
        };
    }

    /// Parses a `LanguageIdentifier` from a peekable subtag iterator, optionally
    /// stopping before extension subtags when `allow_extension` is true.
    pub static fn tryFromIter(
        alloc: std.mem.Allocator,
        iter: *SubtagIter,
        allow_extension: bool,
    ): LanguageIdentifierError!LanguageIdentifier {
        return try parseLanguageIdentifierFromIter(alloc, iter, allow_extension);
    }

    /// Extracts all subtags into a `Parts` struct (cloning variants if present).
    pub fn intoParts(alloc: std.mem.Allocator): LanguageIdentifierError!Parts {
        let v_out: []Variant = try unsafe { alloc.alloc(Variant, 0) };
        if (v := _.variants_buf) {
            if (v.len > 0) {
                unsafe { alloc.free(v_out); }
                v_out = try unsafe { alloc.dupe(Variant, v) };
            }
        }
        return Parts{
            language: _.language,
            script: _.script,
            region: _.region,
            variants: v_out,
        };
    }

    /// Returns a read-only slice of variant subtags.
    pub fn variants(): []const Variant {
        if (v := _.variants_buf) {
            return v;
        }
        return EMPTY_VARIANTS[0..0];
    }

    /// Replaces the variant subtags (automatically sorted and deduplicated).
    pub fn setVariants(*_, alloc: std.mem.Allocator, variants_in: []const Variant): LanguageIdentifierError!void {
        if (old := _.variants_buf) {
            unsafe { alloc.free(old); }
            _.variants_buf = null;
        }
        if (variants_in.len == 0) {
            return;
        }
        let tmp = try unsafe { alloc.dupe(Variant, variants_in) };
        const new_len = sortAndDedupVariants(tmp);
        if (new_len < tmp.len) {
            const shrunk = try unsafe { alloc.dupe(Variant, tmp[0..new_len]) };
            unsafe { alloc.free(tmp); }
            _.variants_buf = shrunk;
        } else {
            _.variants_buf = tmp;
        }
    }

    /// Tests whether a given variant subtag is present.
    pub fn hasVariant(v: Variant): bool {
        const list = _.variants();
        for (i of 0..list.len) {
            if (list[i].eql(v)) {
                return true;
            }
        }
        return false;
    }

    /// Clears all variant subtags and frees their memory.
    pub fn clearVariants(*_, alloc: std.mem.Allocator) {
        if (old := _.variants_buf) {
            unsafe { alloc.free(old); }
            _.variants_buf = null;
        }
    }

    /// Exact structural equality against another `LanguageIdentifier`.
    pub fn eql(other: LanguageIdentifier): bool {
        if (!_.language.eql(other.language)) return false;
        if (!optScriptEql(_.script, other.script)) return false;
        if (!optRegionEql(_.region, other.region)) return false;
        return variantSlicesEql(_.variants(), other.variants());
    }

    /// Compares this `LanguageIdentifier` to another, allowing either side to
    /// treat missing fields (including `"und"`) as wildcards.
    pub fn matches(other: LanguageIdentifier, self_as_range: bool, other_as_range: bool): bool {
        if (!_.language.matches(other.language, self_as_range, other_as_range)) {
            return false;
        }
        if (!optScriptMatches(_.script, other.script, self_as_range, other_as_range)) {
            return false;
        }
        if (!optRegionMatches(_.region, other.region, self_as_range, other_as_range)) {
            return false;
        }
        return variantSlicesMatch(_.variants(), other.variants(), self_as_range, other_as_range);
    }

    /// Returns the character direction (`LTR`, `RTL`, or `TTB`) of this identifier.
    pub fn characterDirection(): CharacterDirection {
        if (s := _.script) {
            const raw_s = s.toRaw();
            if (layout_mod.isLtrScript(raw_s)) return CharacterDirection.LTR;
            if (layout_mod.isRtlScript(raw_s)) return CharacterDirection.RTL;
            if (layout_mod.isTtbScript(raw_s)) return CharacterDirection.TTB;
        }
        if (raw_l := _.language.toRaw()) {
            if (layout_mod.isRtlLanguage(raw_l)) {
                return CharacterDirection.RTL;
            }
        }
        return CharacterDirection.LTR;
    }

    /// Formats the `LanguageIdentifier` into its canonical BCP 47 string representation.
    pub fn toString(alloc: std.mem.Allocator): LanguageIdentifierError![]u8 {
        let out = OwnedBytes.init(alloc);

        try out.appendSlice(_.language.asStr());
        if (s := _.script) {
            try out.appendByte('-');
            try out.appendSlice(s.asStr());
        }
        if (r := _.region) {
            try out.appendByte('-');
            try out.appendSlice(r.asStr());
        }
        const vars = _.variants();
        for (i of 0..vars.len) {
            try out.appendByte('-');
            try out.appendSlice(vars[i].asStr());
        }
        return try out.toOwnedSlice();
    }

    /// Compares the canonical formatted string of this identifier against `expected`.
    pub fn eqlStr(alloc: std.mem.Allocator, expected: []const u8): !bool {
        const s = try _.toString(alloc);
        defer { unsafe { alloc.free(s); } }
        return std.mem.eql(u8, s, expected);
    }
}

// ---------------------------------------------------------------------------
// Matching Helpers
// ---------------------------------------------------------------------------

fn optScriptEql(a: Script?, b: Script?): bool {
    if (sa := a) {
        if (sb := b) {
            return sa.eql(sb);
        }
        return false;
    }
    return b == null;
}

fn optRegionEql(a: Region?, b: Region?): bool {
    if (ra := a) {
        if (rb := b) {
            return ra.eql(rb);
        }
        return false;
    }
    return b == null;
}

fn variantSlicesEql(a: []const Variant, b: []const Variant): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (!a[i].eql(b[i])) return false;
    }
    return true;
}

fn optScriptMatches(a: Script?, b: Script?, as_range1: bool, as_range2: bool): bool {
    return (as_range1 && a == null) || (as_range2 && b == null) || optScriptEql(a, b);
}

fn optRegionMatches(a: Region?, b: Region?, as_range1: bool, as_range2: bool): bool {
    return (as_range1 && a == null) || (as_range2 && b == null) || optRegionEql(a, b);
}

fn variantSlicesMatch(a: []const Variant, b: []const Variant, as_range1: bool, as_range2: bool): bool {
    return (as_range1 && a.len == 0) || (as_range2 && b.len == 0) || variantSlicesEql(a, b);
}

// ---------------------------------------------------------------------------
// Parser Implementation (mirrors unic-langid-impl/src/parser/mod.rs)
// ---------------------------------------------------------------------------

/// Parses a `LanguageIdentifier` from a peekable subtag iterator.
pub fn parseLanguageIdentifierFromIter(
    alloc: std.mem.Allocator,
    iter: *SubtagIter,
    allow_extension: bool,
): LanguageIdentifierError!LanguageIdentifier {
    let parsed_lang = Language.default();
    if (first := iter.next()) {
        parsed_lang = Language.fromBytes(first) catch return LanguageIdentifierError.InvalidLanguage;
    }

    let parsed_script: Script? = null;
    let parsed_region: Region? = null;
    let parsed_variants = std.ArrayList(Variant).empty;
    errdefer parsed_variants.deinit(alloc);

    let position: u8 = 1;

    while (subtag := iter.peek()) {
        if (position == 1) {
            if (s := Script.fromBytes(subtag) catch null) {
                parsed_script = s;
                position = 2;
            } else if (r := Region.fromBytes(subtag) catch null) {
                parsed_region = r;
                position = 3;
            } else if (v := Variant.fromBytes(subtag) catch null) {
                try parsed_variants.append(alloc, v);
                position = 3;
            } else {
                break;
            }
        } else if (position == 2) {
            if (r := Region.fromBytes(subtag) catch null) {
                parsed_region = r;
                position = 3;
            } else if (v := Variant.fromBytes(subtag) catch null) {
                try parsed_variants.append(alloc, v);
                position = 3;
            } else {
                break;
            }
        } else {
            if (v := Variant.fromBytes(subtag) catch null) {
                try parsed_variants.append(alloc, v);
            } else {
                break;
            }
        }
        * = iter.next();
    }

    if (!allow_extension && iter.peek() != null) {
        return LanguageIdentifierError.InvalidSubtag;
    }

    let owned_variants: ([]Variant)? = null;
    if (parsed_variants.items.len > 0) {
        const raw = try parsed_variants.toOwnedSlice(alloc);
        const new_len = sortAndDedupVariants(raw);
        if (new_len < raw.len) {
            const shrunk = try unsafe { alloc.dupe(Variant, raw[0..new_len]) };
            unsafe { alloc.free(raw); }
            owned_variants = shrunk;
        } else {
            owned_variants = raw;
        }
    } else {
        parsed_variants.deinit(alloc);
    }

    return LanguageIdentifier{
        language: parsed_lang,
        script: parsed_script,
        region: parsed_region,
        variants_buf: owned_variants,
    };
}

/// Parses a BCP 47 / UTS #35 language identifier from raw bytes.
pub fn parseLanguageIdentifier(alloc: std.mem.Allocator, input: []const u8): LanguageIdentifierError!LanguageIdentifier {
    let it = SubtagIter.init(input);
    return try parseLanguageIdentifierFromIter(alloc, &it, false);
}

/// Best-effort canonicalization of a language identifier string
/// (normalizes `_` separators to `-` and applies UTS #35 subtag casing).
pub fn canonicalize(alloc: std.mem.Allocator, input: []const u8): LanguageIdentifierError![]u8 {
    let li = try LanguageIdentifier.fromBytes(alloc, input);
    defer li.deinit(alloc);
    return try li.toString(alloc);
}

// ---------------------------------------------------------------------------
// Convenience Constructor Helpers (mirror `unic-langid` macro ergonomics)
// ---------------------------------------------------------------------------

/// Parses a `LanguageIdentifier` from a string (mirrors `langid!`).
pub fn langid(alloc: std.mem.Allocator, s: []const u8): LanguageIdentifierError!LanguageIdentifier {
    return try LanguageIdentifier.fromStr(alloc, s);
}

/// Parses a `Language` subtag (mirrors `lang!`).
pub fn lang(s: []const u8): ParserError!Language {
    return try Language.fromStr(s);
}

/// Parses a `Script` subtag (mirrors `script!`).
pub fn script(s: []const u8): ParserError!Script {
    return try Script.fromStr(s);
}

/// Parses a `Region` subtag (mirrors `region!`).
pub fn region(s: []const u8): ParserError!Region {
    return try Region.fromStr(s);
}

/// Parses a `Variant` subtag (mirrors `variant!`).
pub fn variant(s: []const u8): ParserError!Variant {
    return try Variant.fromStr(s);
}
