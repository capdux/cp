// Localized strings, `StringId`, and BCP-47 language matching.
//
// Ported from `skrifa::string` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    NameId,
    PREDEFINED_NAME_IDS,
} from "../../font-types/src/index.cp";
import {
    FontRef,
    FontData,
    Name,
    NameRecord,
    NameString,
    NameCharIter,
    PlatformId,
    windowsLcidToBcp47,
    macLangToBcp47,
} from "../../read-fonts/src/index.cp";

// ============================================================================
// StringId
// ============================================================================

/// Identifier for an informational string (or name) in a font's `name` table.
///
/// Alias for `font_types::NameId` with `skrifa` convenience constants.
pub const StringId = NameId;

/// Copyright notice (ID 0).
pub const STRING_ID_COPYRIGHT_NOTICE: StringId = NameId.new(0);
/// Font family name (ID 1).
pub const STRING_ID_FAMILY_NAME: StringId = NameId.new(1);
/// Font subfamily name (ID 2).
pub const STRING_ID_SUBFAMILY_NAME: StringId = NameId.new(2);
/// Unique font identifier (ID 3).
pub const STRING_ID_UNIQUE_ID: StringId = NameId.new(3);
/// Full font name (ID 4).
pub const STRING_ID_FULL_NAME: StringId = NameId.new(4);
/// Version string (ID 5).
pub const STRING_ID_VERSION_STRING: StringId = NameId.new(5);
/// PostScript name (ID 6).
pub const STRING_ID_POSTSCRIPT_NAME: StringId = NameId.new(6);
/// Trademark (ID 7).
pub const STRING_ID_TRADEMARK: StringId = NameId.new(7);
/// Manufacturer name (ID 8).
pub const STRING_ID_MANUFACTURER: StringId = NameId.new(8);
/// Designer name (ID 9).
pub const STRING_ID_DESIGNER: StringId = NameId.new(9);
/// Description (ID 10).
pub const STRING_ID_DESCRIPTION: StringId = NameId.new(10);
/// Vendor URL (ID 11).
pub const STRING_ID_VENDOR_URL: StringId = NameId.new(11);
/// Designer URL (ID 12).
pub const STRING_ID_DESIGNER_URL: StringId = NameId.new(12);
/// License description (ID 13).
pub const STRING_ID_LICENSE_DESCRIPTION: StringId = NameId.new(13);
/// License info URL (ID 14).
pub const STRING_ID_LICENSE_URL: StringId = NameId.new(14);
/// Typographic family name (ID 16).
pub const STRING_ID_TYPOGRAPHIC_FAMILY_NAME: StringId = NameId.new(16);
/// Typographic subfamily name (ID 17).
pub const STRING_ID_TYPOGRAPHIC_SUBFAMILY_NAME: StringId = NameId.new(17);
/// Compatible full name (Macintosh only, ID 18).
pub const STRING_ID_COMPATIBLE_FULL_NAME: StringId = NameId.new(18);
/// Sample text (ID 19).
pub const STRING_ID_SAMPLE_TEXT: StringId = NameId.new(19);
/// PostScript CID findfont name (ID 20).
pub const STRING_ID_POSTSCRIPT_CID_NAME: StringId = NameId.new(20);
/// WWS family name (ID 21).
pub const STRING_ID_WWS_FAMILY_NAME: StringId = NameId.new(21);
/// WWS subfamily name (ID 22).
pub const STRING_ID_WWS_SUBFAMILY_NAME: StringId = NameId.new(22);
/// Light background palette (ID 23).
pub const STRING_ID_LIGHT_BACKGROUND_PALETTE: StringId = NameId.new(23);
/// Dark background palette (ID 24).
pub const STRING_ID_DARK_BACKGROUND_PALETTE: StringId = NameId.new(24);
/// Variations PostScript name prefix (ID 25).
pub const STRING_ID_VARIATIONS_POSTSCRIPT_NAME_PREFIX: StringId = NameId.new(25);

// ============================================================================
// Internal ASCII / BCP-47 Helpers
// ============================================================================

fn toLowerAscii(b: u8): u8 {
    if (b >= 'A' and b <= 'Z') return b + 32;
    return b;
}

fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

/// Returns the primary language subtag (before the first `-` or `_`) of a BCP-47 tag.
pub fn primaryLanguageSubtag(tag: []const u8): []const u8 {
    let i: usize = 0;
    while (i < tag.len) : (i += 1) {
        if (tag[i] == '-' or tag[i] == '_') {
            return tag[0..i];
        }
    }
    return tag;
}

/// Scores how well a candidate BCP-47 language tag matches a requested locale.
/// Returns:
/// - 3: exact case-insensitive match (e.g. "en-US" == "en-us")
/// - 2: primary language subtag match (e.g. "en-GB" vs "en-US")
/// - 1: candidate is English ("en" / "en-*") fallback
/// - 0: no match
pub fn scoreBcp47Match(candidate: []const u8, requested: []const u8): u8 {
    if (candidate.len == 0) return 0;
    if (requested.len > 0) {
        if (eqlIgnoreCaseAscii(candidate, requested)) return 3;
        const candPrimary = primaryLanguageSubtag(candidate);
        const reqPrimary = primaryLanguageSubtag(requested);
        if (candPrimary.len > 0 and eqlIgnoreCaseAscii(candPrimary, reqPrimary)) {
            return 2;
        }
    }
    const candPrimary = primaryLanguageSubtag(candidate);
    if (eqlIgnoreCaseAscii(candPrimary, "en")) return 1;
    return 0;
}

// ============================================================================
// Chars — Character Iterator for LocalizedString
// ============================================================================

/// Iterator over the Unicode scalar values of a `LocalizedString`.
pub struct Chars {
    inner: NameCharIter,

    /// Returns the next Unicode scalar value (`u21`), or `null` at end.
    pub fn next(*_): u21? {
        if (cp := _.inner.next()) {
            if (cp <= 0x10FFFF) {
                return @intCast(cp);
            }
            return 0xFFFD;
        }
        return null;
    }

    /// Counts remaining Unicode scalar values.
    pub fn count(*_): usize {
        let n: usize = 0;
        while (_.next() != null) {
            n += 1;
        }
        return n;
    }
}

// ============================================================================
// LocalizedString
// ============================================================================

/// A string from the `name` table associated with a language tag and string ID.
pub struct LocalizedString {
    nameTable: Name,
    record: NameRecord,
    /// Optional BCP-47 language tag resolved from language ID or format-1 langTag.
    langBuf: [32]u8,
    langLen: usize,
    hasLang: bool,

    /// Constructs a `LocalizedString` from a `Name` table and `NameRecord`.
    pub static fn fromRecord(nameTable: Name, record: NameRecord): LocalizedString {
        let res = LocalizedString {
            .nameTable = nameTable,
            .record = record,
            .langBuf = std.mem.zeroes([32]u8),
            .langLen = 0,
            .hasLang = false,
        };
        res.resolveLanguage();
        return res;
    }

    fn resolveLanguage(*_) {
        if (_.record.usesLangTag()) {
            if (idx := _.record.langTagIndex()) {
                if (ltr := _.nameTable.langTagRecord(idx)) {
                    const nsOpt: NameString? = ltr.langTag(_.nameTable.stringData()) catch null;
                    if (ns := nsOpt) {
                        let it = ns.chars();
                        let pos: usize = 0;
                        while (cp := it.next()) {
                            if (pos >= _.langBuf.len) break;
                            if (cp < 0x80) {
                                _.langBuf[pos] = @intCast(cp);
                                pos += 1;
                            }
                        }
                        if (pos > 0) {
                            _.langLen = pos;
                            _.hasLang = true;
                            return;
                        }
                    }
                }
            }
        }
        const pid = _.record.platformId();
        const langId = _.record.languageId;
        let mapped: ([]const u8)? = null;
        if (pid == .Windows) {
            mapped = windowsLcidToBcp47(langId);
        } else if (pid == .Macintosh) {
            mapped = macLangToBcp47(langId);
        } else if (pid == .Unicode) {
            mapped = "en";
        }
        if (tag := mapped) {
            const copyLen = @min(tag.len, _.langBuf.len);
            @memcpy(_.langBuf[0..copyLen], tag[0..copyLen]);
            _.langLen = copyLen;
            _.hasLang = true;
        }
    }

    /// Returns the `StringId` of this localized string.
    pub fn id(): StringId {
        return _.record.nameId;
    }

    /// Returns the BCP-47 language tag for this string, if known.
    pub fn language(): ([]const u8)? {
        if (!_.hasLang) return null;
        return _.langBuf[0.._.langLen];
    }

    /// Returns the platform ID of the underlying `NameRecord`.
    pub fn platformId(): PlatformId {
        return _.record.platformId();
    }

    /// Returns the raw encoding ID of the underlying `NameRecord`.
    pub fn encodingId(): u16 {
        return _.record.encodingId;
    }

    /// Returns the raw language ID of the underlying `NameRecord`.
    pub fn languageId(): u16 {
        return _.record.languageId;
    }

    /// Returns the underlying `NameString` from `read-fonts`.
    pub fn nameString(): NameString? {
        return _.record.string(_.nameTable.stringData()) catch null;
    }

    /// Returns an iterator over the Unicode scalar values of this string.
    pub fn chars(): Chars {
        if (ns := _.nameString()) {
            return Chars { .inner = ns.chars() };
        }
        const emptyNs = NameString.init("", .Unsupported);
        return Chars { .inner = emptyNs.chars() };
    }

    /// Decodes this localized string into a newly allocated UTF-8 byte slice.
    pub fn toUtf8(allocator: std.mem.Allocator): ([]u8)! {
        if (ns := _.nameString()) {
            return ns.toUtf8(allocator);
        }
        return unsafe { allocator.alloc(u8, 0) };
    }

    /// Returns true if the decoded characters match the given ASCII string.
    pub fn eqlAscii(expected: []const u8): bool {
        if (ns := _.nameString()) {
            return ns.eqlAscii(expected);
        }
        return expected.len == 0;
    }

    /// Writes the UTF-8 representation into a caller-supplied fixed buffer and
    /// returns the written slice (truncating safely on UTF-8 codepoint boundaries).
    pub fn copyToBuf(buf: *[]u8): []const u8 {
        let it = _.chars();
        let pos: usize = 0;
        let tmp: [4]u8 = undefined;
        while (cp := it.next()) {
            const len = std.unicode.utf8Encode(cp, &tmp) catch continue;
            if (pos + len > buf.*.len) break;
            @memcpy(buf.*[pos .. pos + len], tmp[0..len]);
            pos += len;
        }
        return buf.*[0..pos];
    }
}

// ============================================================================
// LocalizedStrings — Collection / Iterator for a Specific StringId
// ============================================================================

/// Collection of localized strings for a single `StringId` in a font.
pub struct LocalizedStrings {
    nameOpt: Name?,
    targetId: StringId,
    index: usize,
    totalCount: usize,

    /// Creates a `LocalizedStrings` collection for `targetId` in `font`.
    pub static fn new(font: FontRef, targetId: StringId): LocalizedStrings {
        const nameOpt: Name? = font.name() catch null;
        let total: usize = 0;
        if (n := nameOpt) {
            total = n.count();
        }
        return LocalizedStrings {
            .nameOpt = nameOpt,
            .targetId = targetId,
            .index = 0,
            .totalCount = total,
        };
    }

    /// Creates a `LocalizedStrings` collection directly from a `Name` table.
    pub static fn fromName(nameTable: Name, targetId: StringId): LocalizedStrings {
        return LocalizedStrings {
            .nameOpt = nameTable,
            .targetId = targetId,
            .index = 0,
            .totalCount = nameTable.count(),
        };
    }

    /// Returns the `StringId` being queried.
    pub fn id(): StringId {
        return _.targetId;
    }

    /// Advances the iterator and returns the next matching `LocalizedString`.
    pub fn next(*_): LocalizedString? {
        const nameTable = _.nameOpt orelse return null;
        while (_.index < _.totalCount) {
            const idx = _.index;
            _.index += 1;
            const rec = nameTable.nameRecord(idx) orelse continue;
            if (!rec.nameId.eql(_.targetId)) continue;
            const nsOpt: NameString? = rec.string(nameTable.stringData()) catch null;
            if (ns := nsOpt) {
                if (!ns.isSupportedEncoding()) continue;
                return LocalizedString.fromRecord(nameTable, rec);
            }
        }
        return null;
    }

    /// Resets the iterator to the beginning.
    pub fn reset(*_) {
        _.index = 0;
    }

    /// Returns the first English string (preferring US English / Unicode), or
    /// the first available string if no English string is present.
    pub fn englishOrFirst(): LocalizedString? {
        return _.bestMatch("en-US");
    }

    /// Finds the best matching `LocalizedString` for the requested BCP-47 locale
    /// (e.g. `"en-US"`, `"fr"`, `"zh-Hans"`), falling back to English and then
    /// the first decodable record.
    pub fn bestMatch(requestedLocale: []const u8): LocalizedString? {
        const nameTable = _.nameOpt orelse return null;
        let best: LocalizedString? = null;
        let bestScore: u16 = 0;
        let i: usize = 0;
        while (i < _.totalCount) : (i += 1) {
            const rec = nameTable.nameRecord(i) orelse continue;
            if (!rec.nameId.eql(_.targetId)) continue;
            const nsOpt: NameString? = rec.string(nameTable.stringData()) catch null;
            if (ns := nsOpt) {
                if (!ns.isSupportedEncoding()) continue;
            } else {
                continue;
            }
            const ls = LocalizedString.fromRecord(nameTable, rec);
            let score: u16 = 1;
            if (lang := ls.language()) {
                score += @as(u16, scoreBcp47Match(lang, requestedLocale)) * 10;
            }
            // Prefer Unicode/Windows UTF-16BE over legacy Mac Roman
            if (rec.isUnicode()) {
                score += 4;
            }
            if (rec.platformId() == .Windows) {
                score += 2;
            }
            if (best == null or score > bestScore) {
                best = ls;
                bestScore = score;
            }
        }
        return best;
    }

    /// Counts how many decodable localized strings exist for `targetId`.
    pub fn count(): usize {
        let copy = LocalizedStrings {
            .nameOpt = _.nameOpt,
            .targetId = _.targetId,
            .index = 0,
            .totalCount = _.totalCount,
        };
        let n: usize = 0;
        while (copy.next() != null) {
            n += 1;
        }
        return n;
    }
}
