// Source: crates.io/unit-prefix@0.5.2 (https://codeberg.org/commons-rs/unit-prefix, MIT) | Upstream LOC: 557 -> CP LOC: 585 (105.0%)
/// A numeric prefix, either binary or decimal.
pub enum Prefix: u8 {
    Kilo = 0,
    Mega = 1,
    Giga = 2,
    Tera = 3,
    Peta = 4,
    Exa = 5,
    Zetta = 6,
    Yotta = 7,
    Kibi = 8,
    Mebi = 9,
    Gibi = 10,
    Tebi = 11,
    Pebi = 12,
    Exbi = 13,
    Zebi = 14,
    Yobi = 15,
}
/// Returns the prefix name in uppercase, such as `"KILO"`, `"GIGA"`, or `"GIBI"`.
pub fn prefixUpper(p: Prefix): string {
    return match (p) {
        Prefix.Kilo => "KILO",
        Prefix.Mega => "MEGA",
        Prefix.Giga => "GIGA",
        Prefix.Tera => "TERA",
        Prefix.Peta => "PETA",
        Prefix.Exa => "EXA",
        Prefix.Zetta => "ZETTA",
        Prefix.Yotta => "YOTTA",
        Prefix.Kibi => "KIBI",
        Prefix.Mebi => "MEBI",
        Prefix.Gibi => "GIBI",
        Prefix.Tebi => "TEBI",
        Prefix.Pebi => "PEBI",
        Prefix.Exbi => "EXBI",
        Prefix.Zebi => "ZEBI",
        Prefix.Yobi => "YOBI",
    };
}
/// Returns the prefix name with the first letter capitalised, such as `"Mega"` or `"Gibi"`.
pub fn prefixCaps(p: Prefix): string {
    return match (p) {
        Prefix.Kilo => "Kilo",
        Prefix.Mega => "Mega",
        Prefix.Giga => "Giga",
        Prefix.Tera => "Tera",
        Prefix.Peta => "Peta",
        Prefix.Exa => "Exa",
        Prefix.Zetta => "Zetta",
        Prefix.Yotta => "Yotta",
        Prefix.Kibi => "Kibi",
        Prefix.Mebi => "Mebi",
        Prefix.Gibi => "Gibi",
        Prefix.Tebi => "Tebi",
        Prefix.Pebi => "Pebi",
        Prefix.Exbi => "Exbi",
        Prefix.Zebi => "Zebi",
        Prefix.Yobi => "Yobi",
    };
}
/// Returns the prefix name in lowercase, such as `"giga"` or `"gibi"`.
pub fn prefixLower(p: Prefix): string {
    return match (p) {
        Prefix.Kilo => "kilo",
        Prefix.Mega => "mega",
        Prefix.Giga => "giga",
        Prefix.Tera => "tera",
        Prefix.Peta => "peta",
        Prefix.Exa => "exa",
        Prefix.Zetta => "zetta",
        Prefix.Yotta => "yotta",
        Prefix.Kibi => "kibi",
        Prefix.Mebi => "mebi",
        Prefix.Gibi => "gibi",
        Prefix.Tebi => "tebi",
        Prefix.Pebi => "pebi",
        Prefix.Exbi => "exbi",
        Prefix.Zebi => "zebi",
        Prefix.Yobi => "yobi",
    };
}
/// Returns the short-hand symbol, such as `"T"` (for `"tera"`) or `"Gi"` (for `"gibi"`).
/// Matches `fmt::Display` for `Prefix` in upstream `unit-prefix`.
pub fn prefixSymbol(p: Prefix): string {
    return match (p) {
        Prefix.Kilo => "k",
        Prefix.Mega => "M",
        Prefix.Giga => "G",
        Prefix.Tera => "T",
        Prefix.Peta => "P",
        Prefix.Exa => "E",
        Prefix.Zetta => "Z",
        Prefix.Yotta => "Y",
        Prefix.Kibi => "Ki",
        Prefix.Mebi => "Mi",
        Prefix.Gibi => "Gi",
        Prefix.Tebi => "Ti",
        Prefix.Pebi => "Pi",
        Prefix.Exbi => "Ei",
        Prefix.Zebi => "Zi",
        Prefix.Yobi => "Yi",
    };
}
/// Returns true if `p` is an IEC binary prefix (`Kibi..Yobi`).
pub fn prefixIsBinary(p: Prefix): bool {
    return (p as u8) >= (Prefix.Kibi as u8);
}
/// Returns true if `p` is an SI decimal prefix (`Kilo..Yotta`).
pub fn prefixIsDecimal(p: Prefix): bool {
    return (p as u8) < (Prefix.Kibi as u8);
}
/// Returns the numeric multiplier corresponding to `p` as `f64`.
pub fn prefixMultiplier(p: Prefix): f64 {
    return match (p) {
        Prefix.Kilo => 1e3,
        Prefix.Mega => 1e6,
        Prefix.Giga => 1e9,
        Prefix.Tera => 1e12,
        Prefix.Peta => 1e15,
        Prefix.Exa => 1e18,
        Prefix.Zetta => 1e21,
        Prefix.Yotta => 1e24,
        Prefix.Kibi => 1024.0,
        Prefix.Mebi => 1048576.0,
        Prefix.Gibi => 1073741824.0,
        Prefix.Tebi => 1099511627776.0,
        Prefix.Pebi => 1125899906842624.0,
        Prefix.Exbi => 1152921504606846976.0,
        Prefix.Zebi => 1180591620717411303424.0,
        Prefix.Yobi => 1208925819614629174706176.0,
    };
}
/// Trait for floating-point values supporting both decimal (1000) and binary
/// (1024) multipliers, matching upstream `unit_prefix::Amounts`.
pub trait Amounts {
    fn num1000(): f64;
    fn num1024(): f64;
    fn isNegative(): bool;
}
/// Helper struct implementing `Amounts` for `f64`.
pub struct AmountF64 {
    pub value: f64 = 0.0;
    pub fn num1000(): f64 {
        return 1000.0;
    }
    pub fn num1024(): f64 {
        return 1024.0;
    }
    pub fn isNegative(): bool {
        return isSignNegativeF64(_.value);
    }
}
/// Helper struct implementing `Amounts` for `f32`.
pub struct AmountF32 {
    pub value: f32 = 0.0;
    pub fn num1000(): f64 {
        return 1000.0;
    }
    pub fn num1024(): f64 {
        return 1024.0;
    }
    pub fn isNegative(): bool {
        return isSignNegativeF32(_.value);
    }
}
/// Checks IEEE-754 sign bit of an `f64` (matches Rust `f64::is_sign_negative`).
pub fn isSignNegativeF64(x: f64): bool {
    const bits: u64 = @bitCast(x);
    return (bits >> 63) != 0;
}
/// Checks IEEE-754 sign bit of an `f32` (matches Rust `f32::is_sign_negative`).
pub fn isSignNegativeF32(x: f32): bool {
    const bits: u32 = @bitCast(x);
    return (bits >> 31) != 0;
}
const DECIMAL_PREFIXES: [8]Prefix = [
    Prefix.Kilo,
    Prefix.Mega,
    Prefix.Giga,
    Prefix.Tera,
    Prefix.Peta,
    Prefix.Exa,
    Prefix.Zetta,
    Prefix.Yotta,
];
const BINARY_PREFIXES: [8]Prefix = [
    Prefix.Kibi,
    Prefix.Mebi,
    Prefix.Gibi,
    Prefix.Tebi,
    Prefix.Pebi,
    Prefix.Exbi,
    Prefix.Zebi,
    Prefix.Yobi,
];
/// Discriminant for `NumberPrefix`.
pub enum NumberPrefixKind: u8 {
    Standalone = 0,
    Prefixed = 1,
}
/// The result of trying to apply a prefix to an `f64` floating-point value.
///
/// - When `kind == NumberPrefixKind.Standalone`, `prefix` is `null` and `value`
///   holds the original unscaled amount.
/// - When `kind == NumberPrefixKind.Prefixed`, `prefix` holds the chosen `Prefix`
///   and `value` holds the scaled amount.
pub struct NumberPrefix {
    pub kind: NumberPrefixKind = NumberPrefixKind.Standalone;
    pub prefix: Prefix? = null;
    pub value: f64 = 0.0;
    pub static fn standalone(amount: f64): NumberPrefix {
        return NumberPrefix {
            kind: NumberPrefixKind.Standalone,
            prefix: null,
            value: amount,
        };
    }
    pub static fn prefixed(p: Prefix, amount: f64): NumberPrefix {
        return NumberPrefix {
            kind: NumberPrefixKind.Prefixed,
            prefix: p,
            value: amount,
        };
    }
    pub static fn decimal(amount: f64): NumberPrefix {
        return formatNumberF64(amount, 1000.0, DECIMAL_PREFIXES);
    }
    pub static fn binary(amount: f64): NumberPrefix {
        return formatNumberF64(amount, 1024.0, BINARY_PREFIXES);
    }
    pub static fn fromStr(s: string): NumberPrefixParseResult {
        return parseNumberPrefix(s);
    }
    pub fn isStandalone(): bool {
        return _.kind == NumberPrefixKind.Standalone;
    }
    pub fn isPrefixed(): bool {
        return _.kind == NumberPrefixKind.Prefixed;
    }
    pub fn symbol(): string {
        if (_.prefix != null) {
            return prefixSymbol(_.prefix ?? Prefix.Kilo);
        }
        return "";
    }
    pub fn lower(): string {
        if (_.prefix != null) {
            return prefixLower(_.prefix ?? Prefix.Kilo);
        }
        return "";
    }
    pub fn caps(): string {
        if (_.prefix != null) {
            return prefixCaps(_.prefix ?? Prefix.Kilo);
        }
        return "";
    }
    pub fn upper(): string {
        if (_.prefix != null) {
            return prefixUpper(_.prefix ?? Prefix.Kilo);
        }
        return "";
    }
    pub fn rawValue(): f64 {
        if (_.prefix != null) {
            return _.value * prefixMultiplier(_.prefix ?? Prefix.Kilo);
        }
        return _.value;
    }
    pub fn eq(other: NumberPrefix): bool {
        if (_.kind != other.kind) {
            return false;
        }
        if (_.value != other.value) {
            return false;
        }
        if (_.prefix == null && other.prefix == null) {
            return true;
        }
        if (_.prefix != null && other.prefix != null) {
            const p1: Prefix = _.prefix ?? Prefix.Kilo;
            const p2: Prefix = other.prefix ?? Prefix.Kilo;
            return p1 == p2;
        }
        return false;
    }
}
/// The result of trying to apply a prefix to an `f32` floating-point value.
pub struct NumberPrefixF32 {
    pub kind: NumberPrefixKind = NumberPrefixKind.Standalone;
    pub prefix: Prefix? = null;
    pub value: f32 = 0.0;
    pub static fn standalone(amount: f32): NumberPrefixF32 {
        return NumberPrefixF32 {
            kind: NumberPrefixKind.Standalone,
            prefix: null,
            value: amount,
        };
    }
    pub static fn prefixed(p: Prefix, amount: f32): NumberPrefixF32 {
        return NumberPrefixF32 {
            kind: NumberPrefixKind.Prefixed,
            prefix: p,
            value: amount,
        };
    }
    pub static fn decimal(amount: f32): NumberPrefixF32 {
        return formatNumberF32(amount, 1000.0, DECIMAL_PREFIXES);
    }
    pub static fn binary(amount: f32): NumberPrefixF32 {
        return formatNumberF32(amount, 1024.0, BINARY_PREFIXES);
    }
    pub fn isStandalone(): bool {
        return _.kind == NumberPrefixKind.Standalone;
    }
    pub fn isPrefixed(): bool {
        return _.kind == NumberPrefixKind.Prefixed;
    }
}
fn formatNumberF64(raw_amount: f64, kilo: f64, prefixes: [8]Prefix): NumberPrefix {
    let amount = raw_amount;
    let was_negative = false;
    if (isSignNegativeF64(amount)) {
        amount = -amount;
        was_negative = true;
    }
    let idx: usize = 0;
    while (amount >= kilo && idx < 8) {
        amount = amount / kilo;
        idx += 1;
    }
    if (was_negative) {
        amount = -amount;
    }
    if (idx == 0) {
        return NumberPrefix.standalone(amount);
    }
    return NumberPrefix.prefixed(prefixes[idx - 1], amount);
}
fn formatNumberF32(raw_amount: f32, kilo: f32, prefixes: [8]Prefix): NumberPrefixF32 {
    let amount = raw_amount;
    let was_negative = false;
    if (isSignNegativeF32(amount)) {
        amount = -amount;
        was_negative = true;
    }
    let idx: usize = 0;
    while (amount >= kilo && idx < 8) {
        amount = amount / kilo;
        idx += 1;
    }
    if (was_negative) {
        amount = -amount;
    }
    if (idx == 0) {
        return NumberPrefixF32.standalone(amount);
    }
    return NumberPrefixF32.prefixed(prefixes[idx - 1], amount);
}
/// The error returned when a `NumberPrefix` fails to be parsed.
pub struct NumberPrefixParseError {
    pub code: u8 = 1;
    pub fn message(): string {
        return "invalid prefix syntax";
    }
    pub fn toString(): string {
        return "invalid prefix syntax";
    }
}
/// Result of parsing a string into a `NumberPrefix`.
pub struct NumberPrefixParseResult {
    pub ok: bool = false;
    pub value: NumberPrefix = NumberPrefix {};
    pub err: NumberPrefixParseError? = null;
    pub fn isOk(): bool {
        return _.ok;
    }
    pub fn isErr(): bool {
        return !_.ok;
    }
}
fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C;
}
fn isPrefixStartChar(b: u8): bool {
    return b == 'k' || b == 'K' || b == 'M' || b == 'G' || b == 'T' || b == 'P' || b == 'E' || b == 'Z' || b == 'Y';
}
fn isUnitChar(b: u8): bool {
    return b == 'b' || b == 'B' || b == 'm';
}
fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isAsciiSpace(s[start])) {
        start += 1;
    }
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}
fn trimUnits(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isUnitChar(s[start])) {
        start += 1;
    }
    while (end > start && isUnitChar(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}
fn sliceEq(a: []const u8, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}
/// Parses a decimal floating-point string into `f64?` (Rust `f64::from_str` subset).
fn parseFloatF64(raw: []const u8): f64? {
    if (raw.len == 0) {
        return null;
    }
    let i: usize = 0;
    let neg = false;
    if (raw[i] == '-') {
        neg = true;
        i += 1;
    } else if (raw[i] == '+') {
        i += 1;
    }
    if (i >= raw.len) {
        return null;
    }
    let int_part: f64 = 0.0;
    let has_digits = false;
    while (i < raw.len && raw[i] >= '0' && raw[i] <= '9') {
        int_part = int_part * 10.0 + ((raw[i] - '0') as f64);
        has_digits = true;
        i += 1;
    }
    let frac_part: f64 = 0.0;
    let frac_scale: f64 = 1.0;
    if (i < raw.len && raw[i] == '.') {
        i += 1;
        while (i < raw.len && raw[i] >= '0' && raw[i] <= '9') {
            frac_part = frac_part * 10.0 + ((raw[i] - '0') as f64);
            frac_scale = frac_scale * 10.0;
            has_digits = true;
            i += 1;
        }
    }
    if (!has_digits) {
        return null;
    }
    let val: f64 = int_part + (frac_part / frac_scale);
    if (i < raw.len && raw[i] == 'e') {
        i += 1;
        let exp_neg = false;
        if (i < raw.len && raw[i] == '-') {
            exp_neg = true;
            i += 1;
        } else if (i < raw.len && raw[i] == '+') {
            i += 1;
        }
        let exp_val: i32 = 0;
        let has_exp = false;
        while (i < raw.len && raw[i] >= '0' && raw[i] <= '9') {
            exp_val = exp_val * 10 + ((raw[i] - '0') as i32);
            has_exp = true;
            i += 1;
        }
        if (!has_exp) {
            return null;
        }
        let mult: f64 = 1.0;
        let e: i32 = 0;
        while (e < exp_val) {
            mult = mult * 10.0;
            e += 1;
        }
        if (exp_neg) {
            val = val / mult;
        } else {
            val = val * mult;
        }
    }
    if (i != raw.len) {
        return null;
    }
    if (neg) {
        val = -val;
    }
    return val;
}
/// Parses a string containing a number and optional trailing prefix/unit into
/// `NumberPrefixParseResult`, matching `impl FromStr for NumberPrefix<f64>`.
///
/// Supported trailing unit suffixes are `'b'`, `'B'`, and `'m'`.
/// Whitespace is allowed between the number and the prefix.
pub fn parseNumberPrefix(s: string): NumberPrefixParseResult {
    const bytes: []const u8 = s;
    let split_idx: usize = bytes.len;
    let i: usize = 0;
    while (i < bytes.len) {
        if (isPrefixStartChar(bytes[i])) {
            split_idx = i;
            break;
        }
        i += 1;
    }
    const num_slice = trimAscii(bytes[0..split_idx]);
    const parsed = parseFloatF64(num_slice);
    if (parsed == null) {
        return NumberPrefixParseResult {
            ok: false,
            value: NumberPrefix {},
            err: NumberPrefixParseError {},
        };
    }
    const num: f64 = parsed ?? 0.0;
    const prefix_unit = trimUnits(bytes[split_idx..bytes.len]);
    if (prefix_unit.len == 0) {
        return NumberPrefixParseResult {
            ok: true,
            value: NumberPrefix.standalone(num),
            err: null,
        };
    }
    let matched: Prefix? = null;
    if (sliceEq(prefix_unit, "k") || sliceEq(prefix_unit, "K")) {
        matched = Prefix.Kilo;
    } else if (sliceEq(prefix_unit, "M")) {
        matched = Prefix.Mega;
    } else if (sliceEq(prefix_unit, "G")) {
        matched = Prefix.Giga;
    } else if (sliceEq(prefix_unit, "T")) {
        matched = Prefix.Tera;
    } else if (sliceEq(prefix_unit, "P")) {
        matched = Prefix.Peta;
    } else if (sliceEq(prefix_unit, "E")) {
        matched = Prefix.Exa;
    } else if (sliceEq(prefix_unit, "Z")) {
        matched = Prefix.Zetta;
    } else if (sliceEq(prefix_unit, "Y")) {
        matched = Prefix.Yotta;
    } else if (sliceEq(prefix_unit, "Ki")) {
        matched = Prefix.Kibi;
    } else if (sliceEq(prefix_unit, "Mi")) {
        matched = Prefix.Mebi;
    } else if (sliceEq(prefix_unit, "Gi")) {
        matched = Prefix.Gibi;
    } else if (sliceEq(prefix_unit, "Ti")) {
        matched = Prefix.Tebi;
    } else if (sliceEq(prefix_unit, "Pi")) {
        matched = Prefix.Pebi;
    } else if (sliceEq(prefix_unit, "Ei")) {
        matched = Prefix.Exbi;
    } else if (sliceEq(prefix_unit, "Zi")) {
        matched = Prefix.Zebi;
    } else if (sliceEq(prefix_unit, "Yi")) {
        matched = Prefix.Yobi;
    }
    if (matched == null) {
        return NumberPrefixParseResult {
            ok: false,
            value: NumberPrefix {},
            err: NumberPrefixParseError {},
        };
    }
    return NumberPrefixParseResult {
        ok: true,
        value: NumberPrefix.prefixed(matched ?? Prefix.Kilo, num),
        err: null,
    };
}
