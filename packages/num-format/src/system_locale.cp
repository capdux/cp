// `SystemLocale` and OS grouping parser, ported 1:1 from
// `num-format/src/system_locale.rs` and `system_locale/nix.rs`.

import { Grouping } from "./grouping.cp";
import { NumFormatError } from "./error.cp";
import { SmallFmtString, NanFmtString, InfFmtString } from "./strings.cp";
import { Format, FormatSpec } from "./format.cp";
import { Locale, AVAILABLE_NAMES, localeName, localeGrouping } from "./locale_enum.cp";
import { localeDecimal, localeInfinity, localeMinusSign, localeNan } from "./locale_symbols.cp";
import { localePlusSign, localeSeparator } from "./locale_signs.cp";
import { localeFromName } from "./locale_lookup.cp";

/// Result of constructing a `SystemLocale`.
pub struct SystemLocaleResult {
    pub locale: SystemLocale;
    pub err: NumFormatError;

    pub static fn ok(loc: SystemLocale): SystemLocaleResult {
        return SystemLocaleResult { locale: loc, err: NumFormatError.none() };
    }

    pub static fn fail(err: NumFormatError): SystemLocaleResult {
        return SystemLocaleResult { locale: SystemLocale.fromLocale(Locale.en), err: err };
    }

    pub fn isOk(): bool { return !_.err.isErr(); }
    pub fn isErr(): bool { return _.err.isErr(); }
}

/// Result of parsing a POSIX `lconv.grouping` byte sequence into `Grouping`.
pub struct GroupingParseResult {
    pub grouping: Grouping;
    pub err: NumFormatError;

    pub static fn ok(g: Grouping): GroupingParseResult {
        return GroupingParseResult { grouping: g, err: NumFormatError.none() };
    }

    pub static fn fail(err: NumFormatError): GroupingParseResult {
        return GroupingParseResult { grouping: Grouping.Standard, err: err };
    }

    pub fn isOk(): bool { return !_.err.isErr(); }
    pub fn isErr(): bool { return _.err.isErr(); }
}

/// Parses a POSIX `lconv.grouping` byte sequence (e.g. `[3]`, `[3, 3]`, `[3, 2]`, `[]`)
/// into a `num-format` `Grouping` (mirrors `system_locale::nix::parse_grouping`).
pub fn parsePosixGrouping(bytes: []const u8): GroupingParseResult {
    if (bytes.len == 0) {
        return GroupingParseResult.ok(Grouping.Posix);
    }
    if (bytes[0] == 0 || bytes[0] == 127) {
        return GroupingParseResult.ok(Grouping.Posix);
    }
    if (bytes.len == 1 && bytes[0] == 3) {
        return GroupingParseResult.ok(Grouping.Standard);
    }
    if (bytes.len == 2 && bytes[0] == 3 && bytes[1] == 3) {
        return GroupingParseResult.ok(Grouping.Standard);
    }
    if (bytes.len == 2 && bytes[0] == 3 && bytes[1] == 2) {
        return GroupingParseResult.ok(Grouping.Indian);
    }
    if (bytes.len == 3 && bytes[0] == 3 && bytes[1] == 2 && bytes[2] == 2) {
        return GroupingParseResult.ok(Grouping.Indian);
    }
    return GroupingParseResult.fail(NumFormatError.systemUnsupportedGrouping("unsupported POSIX grouping"));
}

/// Representation of an OS / system locale (mirrors `num_format::SystemLocale`).
pub struct SystemLocale {
    pub dec_str: SmallFmtString;
    pub grp: Grouping;
    pub inf: InfFmtString;
    pub min: SmallFmtString;
    pub name_buf: [64]u8;
    pub name_len: usize;
    pub nan_str: NanFmtString;
    pub plus: SmallFmtString;
    pub sep: SmallFmtString;

    /// Constructs a `SystemLocale` from a CLDR `Locale`.
    pub static fn fromLocale(loc: Locale): SystemLocale {
        let sl = SystemLocale {
            dec_str: SmallFmtString.fromSlice(localeDecimal(loc)),
            grp: localeGrouping(loc),
            inf: InfFmtString.fromSlice(localeInfinity(loc)),
            min: SmallFmtString.fromSlice(localeMinusSign(loc)),
            name_buf: [0; 64],
            name_len: 0,
            nan_str: NanFmtString.fromSlice(localeNan(loc)),
            plus: SmallFmtString.fromSlice(localePlusSign(loc)),
            sep: SmallFmtString.fromSlice(localeSeparator(loc)),
        };
        let nm = localeName(loc);
        let n = nm.len;
        if (n > 64) { n = 64; }
        let i: usize = 0;
        while (i < n) {
            sl.name_buf[i] = nm[i];
            i += 1;
        }
        sl.name_len = n;
        return sl;
    }

    /// Returns the default POSIX / `"C"` system locale (no thousands separator).
    pub static fn posixDefault(): SystemLocale {
        let sl = SystemLocale {
            dec_str: SmallFmtString.fromSlice("."),
            grp: Grouping.Posix,
            inf: InfFmtString.fromSlice("\xE2\x88\x9E"),
            min: SmallFmtString.fromSlice("-"),
            name_buf: [0; 64],
            name_len: 1,
            nan_str: NanFmtString.fromSlice("NaN"),
            plus: SmallFmtString.fromSlice("+"),
            sep: SmallFmtString.fromSlice(""),
        };
        sl.name_buf[0] = 'C';
        return sl;
    }

    /// Constructs a `SystemLocale` by name (supports `"C"`, `"POSIX"`, and all 542 CLDR locales,
    /// stripping optional `.UTF-8` encoding suffix and rejecting interior NUL bytes).
    pub static fn fromName(raw_name: []const u8): SystemLocaleResult {
        // Reject interior NUL bytes (mirrors Rust InteriorNulByte check)
        let i: usize = 0;
        let dot_pos: usize = raw_name.len;
        while (i < raw_name.len) {
            if (raw_name[i] == 0) {
                return SystemLocaleResult.fail(NumFormatError.interiorNulByte(raw_name));
            }
            if (raw_name[i] == '.' && dot_pos == raw_name.len) {
                dot_pos = i;
            }
            i += 1;
        }
        let base = raw_name[0..dot_pos];
        if (base.len == 1 && base[0] == 'C') {
            return SystemLocaleResult.ok(SystemLocale.posixDefault());
        }
        if (base.len == 5 && base[0] == 'P' && base[1] == 'O' && base[2] == 'S' && base[3] == 'I' && base[4] == 'X') {
            return SystemLocaleResult.ok(SystemLocale.posixDefault());
        }
        let lr = localeFromName(base);
        if (lr.isErr()) {
            return SystemLocaleResult.fail(lr.err);
        }
        return SystemLocaleResult.ok(SystemLocale.fromLocale(lr.locale));
    }

    /// Returns the canonical name of this system locale.
    pub fn name(): []const u8 {
        return _.name_buf[0.._.name_len];
    }

    pub fn decimal(): []const u8 { return _.dec_str.asBytes(); }
    pub fn grouping(): Grouping { return _.grp; }
    pub fn infinity(): []const u8 { return _.inf.asBytes(); }
    pub fn minusSign(): []const u8 { return _.min.asBytes(); }
    pub fn nan(): []const u8 { return _.nan_str.asBytes(); }
    pub fn plusSign(): []const u8 { return _.plus.asBytes(); }
    pub fn separator(): []const u8 { return _.sep.asBytes(); }

    pub fn toFormatSpec(): FormatSpec {
        return FormatSpec {
            dec_str: _.dec_str,
            grp: _.grp,
            inf: _.inf,
            min: _.min,
            nan_str: _.nan_str,
            plus: _.plus,
            sep: _.sep,
        };
    }
}

impl Format for SystemLocale {
    pub fn decimal(): []const u8 { return _.dec_str.asBytes(); }
    pub fn grouping(): Grouping { return _.grp; }
    pub fn infinity(): []const u8 { return _.inf.asBytes(); }
    pub fn minusSign(): []const u8 { return _.min.asBytes(); }
    pub fn nan(): []const u8 { return _.nan_str.asBytes(); }
    pub fn plusSign(): []const u8 { return _.plus.asBytes(); }
    pub fn separator(): []const u8 { return _.sep.asBytes(); }
    pub fn toFormatSpec(): FormatSpec {
        return FormatSpec {
            dec_str: _.dec_str,
            grp: _.grp,
            inf: _.inf,
            min: _.min,
            nan_str: _.nan_str,
            plus: _.plus,
            sep: _.sep,
        };
    }
}
