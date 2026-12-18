// Source: crates.io/unic-ucd-ident@0.9.0 (https://github.com/open-i18n/rust-unic/, MIT/Apache-2.0) | Upstream LOC: 203 -> CP LOC: 224 (110.3%)
//
// UNIC — UCD — Identifier Properties (UAX #31)
//
// Accessor to the UCD properties used widely by UAX #31 Unicode Identifier and Pattern Syntax:
// - `XidStart` / `XidContinue` (`isXidStart`, `isXidContinue`)
// - `IdStart` / `IdContinue` (`isIdStart`, `isIdContinue`)
// - `PatternSyntax` / `PatternWhitespace` (`isPatternSyntax`, `isPatternWhitespace`)

import {
    BinaryProperty,
    BinaryPropertyConfig,
    CharSetRangeEntry,
    CharSetTable,
    binaryAbbrName,
    binaryHumanName,
    binaryLongName,
    parseBinaryStr,
} from "unic-char-property";
import { UnicodeVersion, UNICODE_VERSION as UCD_VERSION } from "unic-ucd-version";
import { isIdStart as uidIsIdStart, isIdContinue as uidIsIdContinue } from "unicode-id";
import { isXidStart as uxidIsXidStart, isXidContinue as uxidIsXidContinue } from "unicode-xid";

pub { UnicodeVersion };

// ============================================================================
// Package Metadata (mirrors `src/pkg_info.rs` and `src/lib.rs`)
// ============================================================================

/// UNIC component version.
pub const PKG_VERSION: string = "0.9.0";

/// UNIC component name.
pub const PKG_NAME: string = "unic-ucd-ident";

/// UNIC component description.
pub const PKG_DESCRIPTION: string = "UNIC — UCD — Identifier Properties";

/// The Unicode version of UCD identifier property data.
pub const UNICODE_VERSION: UnicodeVersion = UCD_VERSION;

// ============================================================================
// Comptime Binary Property Builder (delegating to predicate function)
// ============================================================================

fn PredicateBinaryProperty(
    comptime abbr: []const u8,
    comptime long: []const u8,
    comptime human: []const u8,
    comptime pred: fn (u32) bool,
): type {
    return struct {
        const Self = @This();

        pub value: bool,

        pub static fn init(val: bool): Self {
            return Self { value: val };
        }

        pub static fn default(): Self {
            return Self { value: false };
        }

        pub static fn of(ch: u32): Self {
            return Self { value: pred(ch) };
        }

        pub static fn ofPartial(ch: u32): Self? {
            return Self.of(ch);
        }

        pub static fn isProp(ch: u32): bool {
            return pred(ch);
        }

        pub static fn propAbbrName(): []const u8 { return abbr; }
        pub static fn propLongName(): []const u8 { return long; }
        pub static fn propHumanName(): []const u8 { return human; }

        pub fn asBool(): bool { return _.value; }
        pub fn abbrName(): []const u8 { return binaryAbbrName(_.value); }
        pub fn longName(): []const u8 { return binaryLongName(_.value); }
        pub fn humanName(): []const u8 { return binaryHumanName(_.value); }
        pub fn display(): []const u8 { return _.humanName(); }
        pub fn eql(other: Self): bool { return _.value == other.value; }

        pub fn hash(): u64 {
            return if (_.value) 1 else 0;
        }

        pub static fn fromStr(s: []const u8): !Self {
            const b = try parseBinaryStr(s);
            return Self { value: b };
        }
    };
}

// ============================================================================
// XID Properties (mirrors `src/xid.rs`)
// ============================================================================

fn xidStartPred(ch: u32): bool {
    return uxidIsXidStart(ch);
}

fn xidContinuePred(ch: u32): bool {
    return uxidIsXidContinue(ch);
}

/// A character that can start an identifier, stable under NFKC.
pub const XidStart = PredicateBinaryProperty("XIDS", "XID_Start", "XID Start", xidStartPred);

/// A character that can continue an identifier, stable under NFKC.
pub const XidContinue = PredicateBinaryProperty("XIDC", "XID_Continue", "XID Continue", xidContinuePred);

/// Is this an NFKC-safe identifier starting character?
pub fn isXidStart(ch: u32): bool {
    return XidStart.isProp(ch);
}

/// Is this an NFKC-safe identifier continuing character?
pub fn isXidContinue(ch: u32): bool {
    return XidContinue.isProp(ch);
}

// ============================================================================
// ID Properties (mirrors `src/id.rs`)
// ============================================================================

fn idStartPred(ch: u32): bool {
    if (ch > 0x10FFFF) { return false; }
    return uidIsIdStart(@intCast(ch));
}

fn idContinuePred(ch: u32): bool {
    if (ch > 0x10FFFF) { return false; }
    return uidIsIdContinue(@intCast(ch));
}

/// A character that can start an identifier.
pub const IdStart = PredicateBinaryProperty("IDS", "ID_Start", "ID Start", idStartPred);

/// A character that can continue an identifier.
pub const IdContinue = PredicateBinaryProperty("IDC", "ID_Continue", "ID Continue", idContinuePred);

/// Is this an identifier starting character?
pub fn isIdStart(ch: u32): bool {
    return IdStart.isProp(ch);
}

/// Is this an identifier continuing character?
pub fn isIdContinue(ch: u32): bool {
    return IdContinue.isProp(ch);
}

// ============================================================================
// Pattern Properties (mirrors `src/pattern.rs` + `tables/pattern_*.rsv`)
// ============================================================================

const PATTERN_SYNTAX_RANGES: [28]CharSetRangeEntry = [
    CharSetRangeEntry.closed(0x0021, 0x002F, undefined),
    CharSetRangeEntry.closed(0x003A, 0x0040, undefined),
    CharSetRangeEntry.closed(0x005B, 0x005E, undefined),
    CharSetRangeEntry.closed(0x0060, 0x0060, undefined),
    CharSetRangeEntry.closed(0x007B, 0x007E, undefined),
    CharSetRangeEntry.closed(0x00A1, 0x00A7, undefined),
    CharSetRangeEntry.closed(0x00A9, 0x00A9, undefined),
    CharSetRangeEntry.closed(0x00AB, 0x00AC, undefined),
    CharSetRangeEntry.closed(0x00AE, 0x00AE, undefined),
    CharSetRangeEntry.closed(0x00B0, 0x00B1, undefined),
    CharSetRangeEntry.closed(0x00B6, 0x00B6, undefined),
    CharSetRangeEntry.closed(0x00BB, 0x00BB, undefined),
    CharSetRangeEntry.closed(0x00BF, 0x00BF, undefined),
    CharSetRangeEntry.closed(0x00D7, 0x00D7, undefined),
    CharSetRangeEntry.closed(0x00F7, 0x00F7, undefined),
    CharSetRangeEntry.closed(0x2010, 0x2027, undefined),
    CharSetRangeEntry.closed(0x2030, 0x203E, undefined),
    CharSetRangeEntry.closed(0x2041, 0x2053, undefined),
    CharSetRangeEntry.closed(0x2055, 0x205E, undefined),
    CharSetRangeEntry.closed(0x2190, 0x245F, undefined),
    CharSetRangeEntry.closed(0x2500, 0x2775, undefined),
    CharSetRangeEntry.closed(0x2794, 0x2BFF, undefined),
    CharSetRangeEntry.closed(0x2E00, 0x2E7F, undefined),
    CharSetRangeEntry.closed(0x3001, 0x3003, undefined),
    CharSetRangeEntry.closed(0x3008, 0x3020, undefined),
    CharSetRangeEntry.closed(0x3030, 0x3030, undefined),
    CharSetRangeEntry.closed(0xFD3E, 0xFD3F, undefined),
    CharSetRangeEntry.closed(0xFE45, 0xFE46, undefined),
];

const PATTERN_WHITESPACE_RANGES: [5]CharSetRangeEntry = [
    CharSetRangeEntry.closed(0x0009, 0x000D, undefined),
    CharSetRangeEntry.closed(0x0020, 0x0020, undefined),
    CharSetRangeEntry.closed(0x0085, 0x0085, undefined),
    CharSetRangeEntry.closed(0x200E, 0x200F, undefined),
    CharSetRangeEntry.closed(0x2028, 0x2029, undefined),
];

/// A character that should be treated as a syntax character in patterns.
pub const PatternSyntax = BinaryProperty(BinaryPropertyConfig {
    abbr: "Pat_Syn",
    long: "Pattern_Syntax",
    human: "Pattern Syntax",
    table: CharSetTable.fromRange(&PATTERN_SYNTAX_RANGES),
});

/// A character that should be treated as whitespace in patterns.
pub const PatternWhitespace = BinaryProperty(BinaryPropertyConfig {
    abbr: "Pat_WS",
    long: "Pattern_White_Space",
    human: "Pattern Whitespace",
    table: CharSetTable.fromRange(&PATTERN_WHITESPACE_RANGES),
});

/// Is this a character that should be treated as syntax in patterns?
pub fn isPatternSyntax(ch: u32): bool {
    return PatternSyntax.isProp(ch);
}

/// Is this a character that should be treated as whitespace in patterns?
pub fn isPatternWhitespace(ch: u32): bool {
    return PatternWhitespace.isProp(ch);
}
