// `CustomFormat` and `CustomFormatBuilder`, ported 1:1 from
// `num-format/src/custom_format.rs` and `num-format/src/custom_format_builder.rs`.

import { Grouping } from "./grouping.cp";
import { NumFormatError } from "./error.cp";
import {
    SmallFmtString,
    NanFmtString,
    InfFmtString,
    validateDecimal,
    validateInfinity,
    validateMinusSign,
    validateNan,
    validatePlusSign,
    validateSeparator,
} from "./strings.cp";
import { Format, FormatSpec } from "./format.cp";
import { Locale, localeGrouping } from "./locale_enum.cp";
import { localeDecimal, localeInfinity, localeMinusSign, localeNan } from "./locale_symbols.cp";
import { localePlusSign, localeSeparator } from "./locale_signs.cp";

/// Type for representing user-defined custom number formats (mirrors `num_format::CustomFormat`).
pub struct CustomFormat {
    pub dec_str: SmallFmtString;
    pub grp: Grouping;
    pub inf: InfFmtString;
    pub min: SmallFmtString;
    pub nan_str: NanFmtString;
    pub plus: SmallFmtString;
    pub sep: SmallFmtString;

    /// Returns a `CustomFormat` with settings equal to `Locale.en`.
    pub static fn defaultFormat(): CustomFormat {
        return CustomFormat.fromLocale(Locale.en);
    }

    /// Constructs a `CustomFormat` initialized from a `Locale`.
    pub static fn fromLocale(loc: Locale): CustomFormat {
        return CustomFormat {
            dec_str: SmallFmtString.fromSlice(localeDecimal(loc)),
            grp: localeGrouping(loc),
            inf: InfFmtString.fromSlice(localeInfinity(loc)),
            min: SmallFmtString.fromSlice(localeMinusSign(loc)),
            nan_str: NanFmtString.fromSlice(localeNan(loc)),
            plus: SmallFmtString.fromSlice(localePlusSign(loc)),
            sep: SmallFmtString.fromSlice(localeSeparator(loc)),
        };
    }

    /// Constructs a `CustomFormatBuilder` starting from `Locale.en` defaults.
    pub static fn builder(): CustomFormatBuilder {
        return CustomFormatBuilder.init();
    }

    /// Turns this `CustomFormat` into a `CustomFormatBuilder` for modification.
    pub fn intoBuilder(): CustomFormatBuilder {
        return CustomFormatBuilder {
            dec_str: _.dec_str,
            grp: _.grp,
            inf: _.inf,
            min: _.min,
            nan_str: _.nan_str,
            plus: _.plus,
            sep: _.sep,
            err: NumFormatError.none(),
        };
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

    pub fn eq(other: CustomFormat): bool {
        return _.grp == other.grp
            && _.dec_str.eq(other.dec_str)
            && _.inf.eq(other.inf)
            && _.min.eq(other.min)
            && _.nan_str.eq(other.nan_str)
            && _.plus.eq(other.plus)
            && _.sep.eq(other.sep);
    }
}

impl Format for CustomFormat {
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

/// Result of `CustomFormatBuilder.build()`.
pub struct CustomFormatResult {
    pub format: CustomFormat;
    pub err: NumFormatError;

    pub static fn ok(fmt: CustomFormat): CustomFormatResult {
        return CustomFormatResult { format: fmt, err: NumFormatError.none() };
    }

    pub static fn fail(err: NumFormatError): CustomFormatResult {
        return CustomFormatResult { format: CustomFormat.defaultFormat(), err: err };
    }

    pub fn isOk(): bool { return !_.err.isErr(); }
    pub fn isErr(): bool { return _.err.isErr(); }
}

/// Builder for constructing validated `CustomFormat` instances
/// (mirrors `num_format::CustomFormatBuilder`).
pub struct CustomFormatBuilder {
    pub dec_str: SmallFmtString;
    pub grp: Grouping;
    pub inf: InfFmtString;
    pub min: SmallFmtString;
    pub nan_str: NanFmtString;
    pub plus: SmallFmtString;
    pub sep: SmallFmtString;
    pub err: NumFormatError;

    /// Constructs a new `CustomFormatBuilder` with `Locale.en` defaults.
    pub static fn init(): CustomFormatBuilder {
        let base = CustomFormat.defaultFormat();
        return CustomFormatBuilder {
            dec_str: base.dec_str,
            grp: base.grp,
            inf: base.inf,
            min: base.min,
            nan_str: base.nan_str,
            plus: base.plus,
            sep: base.sep,
            err: NumFormatError.none(),
        };
    }

    /// Sets the decimal point representation (max 8 bytes).
    pub fn decimal(*_, s: []const u8): bool {
        let e = validateDecimal(s);
        if (e.isErr()) {
            if (!_.err.isErr()) { _.err = e; }
            return false;
        }
        _.dec_str = SmallFmtString.fromSlice(s);
        return true;
    }

    /// Sets the digit grouping rule (`Standard`, `Indian`, or `Posix`).
    pub fn grouping(*_, g: Grouping) {
        _.grp = g;
    }

    /// Sets the infinity representation (max 128 bytes).
    pub fn infinity(*_, s: []const u8): bool {
        let e = validateInfinity(s);
        if (e.isErr()) {
            if (!_.err.isErr()) { _.err = e; }
            return false;
        }
        _.inf = InfFmtString.fromSlice(s);
        return true;
    }

    /// Sets the minus sign representation (max 8 bytes).
    pub fn minusSign(*_, s: []const u8): bool {
        let e = validateMinusSign(s);
        if (e.isErr()) {
            if (!_.err.isErr()) { _.err = e; }
            return false;
        }
        _.min = SmallFmtString.fromSlice(s);
        return true;
    }

    /// Sets the NaN representation (max 64 bytes).
    pub fn nan(*_, s: []const u8): bool {
        let e = validateNan(s);
        if (e.isErr()) {
            if (!_.err.isErr()) { _.err = e; }
            return false;
        }
        _.nan_str = NanFmtString.fromSlice(s);
        return true;
    }

    /// Sets the plus sign representation (max 8 bytes).
    pub fn plusSign(*_, s: []const u8): bool {
        let e = validatePlusSign(s);
        if (e.isErr()) {
            if (!_.err.isErr()) { _.err = e; }
            return false;
        }
        _.plus = SmallFmtString.fromSlice(s);
        return true;
    }

    /// Sets the thousands separator representation (max 8 bytes).
    pub fn separator(*_, s: []const u8): bool {
        let e = validateSeparator(s);
        if (e.isErr()) {
            if (!_.err.isErr()) { _.err = e; }
            return false;
        }
        _.sep = SmallFmtString.fromSlice(s);
        return true;
    }

    /// Finalizes and returns the validated `CustomFormatResult`.
    pub fn build(): CustomFormatResult {
        if (_.err.isErr()) {
            return CustomFormatResult.fail(_.err);
        }
        return CustomFormatResult.ok(CustomFormat {
            dec_str: _.dec_str,
            grp: _.grp,
            inf: _.inf,
            min: _.min,
            nan_str: _.nan_str,
            plus: _.plus,
            sep: _.sep,
        });
    }
}
