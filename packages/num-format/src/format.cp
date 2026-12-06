// `Format` trait and concrete `FormatSpec` value, ported 1:1 from `num-format/src/format.rs`.

import { Grouping } from "./grouping.cp";
import { SmallFmtString, NanFmtString, InfFmtString } from "./strings.cp";

/// Concrete snapshot of all formatting parameters extracted from a `Locale` or `CustomFormat`.
pub struct FormatSpec {
    pub dec_str: SmallFmtString;
    pub grp: Grouping;
    pub inf: InfFmtString;
    pub min: SmallFmtString;
    pub nan_str: NanFmtString;
    pub plus: SmallFmtString;
    pub sep: SmallFmtString;

    pub static fn init(
        dec_in: []const u8,
        grp: Grouping,
        inf: []const u8,
        min: []const u8,
        nan_s: []const u8,
        plus: []const u8,
        sep: []const u8
    ): FormatSpec {
        return FormatSpec {
            dec_str: SmallFmtString.fromSlice(dec_in),
            grp: grp,
            inf: InfFmtString.fromSlice(inf),
            min: SmallFmtString.fromSlice(min),
            nan_str: NanFmtString.fromSlice(nan_s),
            plus: SmallFmtString.fromSlice(plus),
            sep: SmallFmtString.fromSlice(sep),
        };
    }

    pub fn decimal(): []const u8 { return _.dec_str.asBytes(); }
    pub fn grouping(): Grouping { return _.grp; }
    pub fn infinity(): []const u8 { return _.inf.asBytes(); }
    pub fn minusSign(): []const u8 { return _.min.asBytes(); }
    pub fn nan(): []const u8 { return _.nan_str.asBytes(); }
    pub fn plusSign(): []const u8 { return _.plus.asBytes(); }
    pub fn separator(): []const u8 { return _.sep.asBytes(); }
}

/// Trait that abstracts over `CustomFormat`, `Locale`, and `FormatSpec`
/// (mirrors `num_format::Format`).
pub trait Format {
    /// Returns the string representation of a decimal point.
    pub fn decimal(): []const u8;
    /// Returns the `Grouping` to use for separating digits.
    pub fn grouping(): Grouping;
    /// Returns the string representation of an infinity symbol.
    pub fn infinity(): []const u8;
    /// Returns the string representation of a minus sign.
    pub fn minusSign(): []const u8;
    /// Returns the string representation of NaN.
    pub fn nan(): []const u8;
    /// Returns the string representation of a plus sign.
    pub fn plusSign(): []const u8;
    /// Returns the string representation of a thousands separator.
    pub fn separator(): []const u8;
    /// Converts this format into a `FormatSpec` value.
    pub fn toFormatSpec(): FormatSpec;
}

impl Format for FormatSpec {
    pub fn decimal(): []const u8 { return _.dec_str.asBytes(); }
    pub fn grouping(): Grouping { return _.grp; }
    pub fn infinity(): []const u8 { return _.inf.asBytes(); }
    pub fn minusSign(): []const u8 { return _.min.asBytes(); }
    pub fn nan(): []const u8 { return _.nan_str.asBytes(); }
    pub fn plusSign(): []const u8 { return _.plus.asBytes(); }
    pub fn separator(): []const u8 { return _.sep.asBytes(); }
    pub fn toFormatSpec(): FormatSpec { return _; }
}
