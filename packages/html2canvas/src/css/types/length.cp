// CSS Length & Length-Percentage types (port of css/types/length.ts & length-percentage.ts)
const std = @import("std");
import { CSSValue, isDimensionToken, isNumberToken, isPercentageToken } from "../syntax/parser.cp";
import { asciiEqualsIgnoreCase } from "../syntax/tokenizer.cp";

pub enum LengthUnit {
    Px,
    Percent,
    Em,
    Rem,
    Pt,
    Pc,
    In,
    Cm,
    Mm,
    Vw,
    Vh,
    Unitless,
}

pub struct LengthPercentage {
    pub number: f64,
    pub unit: LengthUnit,

    pub static fn px(n: f64): LengthPercentage {
        return LengthPercentage { number: n, unit: LengthUnit.Px };
    }

    pub static fn percent(n: f64): LengthPercentage {
        return LengthPercentage { number: n, unit: LengthUnit.Percent };
    }

    pub static fn zero(): LengthPercentage {
        return LengthPercentage { number: 0.0, unit: LengthUnit.Px };
    }

    pub fn isPercentage(): bool {
        return _.unit == LengthUnit.Percent;
    }

    pub fn isZero(): bool {
        return _.number == 0.0;
    }
}

pub const ZERO_LENGTH: LengthPercentage = LengthPercentage {
    number: 0.0,
    unit: LengthUnit.Px,
};

pub const FIFTY_PERCENT: LengthPercentage = LengthPercentage {
    number: 50.0,
    unit: LengthUnit.Percent,
};

pub const HUNDRED_PERCENT: LengthPercentage = LengthPercentage {
    number: 100.0,
    unit: LengthUnit.Percent,
};

pub struct LengthPercentageTuple {
    pub first: LengthPercentage,
    pub second: LengthPercentage,
}

pub fn isLength(val: CSSValue): bool {
    return isNumberToken(val) || isDimensionToken(val);
}

pub fn isLengthPercentage(val: CSSValue): bool {
    return isPercentageToken(val) || isLength(val);
}

pub fn isDimensionPercentage(val: CSSValue): bool {
    return isPercentageToken(val) || isDimensionToken(val);
}

pub fn parseLengthUnit(unit: []const u8): LengthUnit {
    if (asciiEqualsIgnoreCase(unit, "px")) return LengthUnit.Px;
    if (asciiEqualsIgnoreCase(unit, "em")) return LengthUnit.Em;
    if (asciiEqualsIgnoreCase(unit, "rem")) return LengthUnit.Rem;
    if (asciiEqualsIgnoreCase(unit, "pt")) return LengthUnit.Pt;
    if (asciiEqualsIgnoreCase(unit, "pc")) return LengthUnit.Pc;
    if (asciiEqualsIgnoreCase(unit, "in")) return LengthUnit.In;
    if (asciiEqualsIgnoreCase(unit, "cm")) return LengthUnit.Cm;
    if (asciiEqualsIgnoreCase(unit, "mm")) return LengthUnit.Mm;
    if (asciiEqualsIgnoreCase(unit, "vw")) return LengthUnit.Vw;
    if (asciiEqualsIgnoreCase(unit, "vh")) return LengthUnit.Vh;
    return LengthUnit.Px;
}

pub fn parseLengthPercentage(val: CSSValue): LengthPercentage {
    if (isPercentageToken(val)) {
        return LengthPercentage { number: val.token.number, unit: LengthUnit.Percent };
    }
    if (isDimensionToken(val)) {
        return LengthPercentage { number: val.token.number, unit: parseLengthUnit(val.token.unit) };
    }
    if (isNumberToken(val)) {
        return LengthPercentage { number: val.token.number, unit: LengthUnit.Unitless };
    }
    return ZERO_LENGTH;
}

pub fn getAbsoluteValue(token: LengthPercentage, parent: f64): f64 {
    if (token.unit == LengthUnit.Percent) {
        return (token.number / 100.0) * parent;
    }
    if (token.unit == LengthUnit.Pt) {
        return token.number * (96.0 / 72.0);
    }
    if (token.unit == LengthUnit.Pc) {
        return token.number * 16.0;
    }
    if (token.unit == LengthUnit.In) {
        return token.number * 96.0;
    }
    if (token.unit == LengthUnit.Cm) {
        return token.number * (96.0 / 2.54);
    }
    if (token.unit == LengthUnit.Mm) {
        return token.number * (96.0 / 25.4);
    }
    if (token.unit == LengthUnit.Em || token.unit == LengthUnit.Rem) {
        return token.number * 16.0;
    }
    return token.number;
}

pub fn getAbsoluteValueForTuple(tuple: LengthPercentageTuple, width: f64, height: f64): [2]f64 {
    const x = getAbsoluteValue(tuple.first, width);
    const y = getAbsoluteValue(tuple.second, height);
    return [x, y];
}

pub fn parseLengthPercentageTuple(tokens: []const CSSValue): LengthPercentageTuple {
    if (tokens.len == 0) {
        return LengthPercentageTuple { first: ZERO_LENGTH, second: ZERO_LENGTH };
    }
    const first = parseLengthPercentage(tokens[0]);
    const second = if (tokens.len > 1) parseLengthPercentage(tokens[1]) else first;
    return LengthPercentageTuple { first: first, second: second };
}
