// String validators (Part 3): finance, ISO standards, phone, postal, passport, identity, and tax IDs.
import {
    isAlpha,
    isAlnum,
    isDigit,
    toUpperByte,
    strEq,
    eqIgnoreCase,
    trim,
} from "cap:ascii";
import { Value } from "./value.cp";
import { ValidationOptions, ValidationArguments, registerRule } from "./metadata.cp";
const std = @import("std");

pub const IS_CREDIT_CARD: string = "isCreditCard";
pub const IS_CURRENCY: string = "isCurrency";
pub const IS_IBAN: string = "isIban";
pub const IS_BIC: string = "isBic";
pub const IS_EAN: string = "isEan";
pub const IS_ISBN: string = "isIsbn";
pub const IS_ISIN: string = "isIsin";
pub const IS_ISSN: string = "isIssn";
pub const IS_ISRC: string = "isIsrc";
pub const IS_ISO31661_ALPHA_2: string = "isIso31661Alpha2";
pub const IS_ISO31661_ALPHA_3: string = "isIso31661Alpha3";
pub const IS_ISO31661_NUMERIC: string = "isIso31661Numeric";
pub const IS_ISO4217_CURRENCY_CODE: string = "isIso4217CurrencyCode";
pub const IS_ISO6391: string = "isISO6391";
pub const IS_LOCALE: string = "isLocale";
pub const IS_MOBILE_PHONE: string = "isMobilePhone";
pub const IS_PHONE_NUMBER: string = "isPhoneNumber";
pub const IS_POSTAL_CODE: string = "isPostalCode";
pub const IS_PASSPORT_NUMBER: string = "isPassportNumber";
pub const IS_IDENTITY_CARD: string = "isIdentityCard";
pub const IS_TAX_ID: string = "isTaxId";

fn luhnCheck(digits: []const u8): bool {
    if (digits.len == 0) return false;
    let sum: u32 = 0;
    let dbl = false;
    let i = digits.len;
    while (i > 0) {
        i -= 1;
        let d: u32 = @as(u32, digits[i] - '0');
        if (dbl) {
            d *= 2;
            if (d > 9) d -= 9;
        }
        sum += d;
        dbl = !dbl;
    }
    return (sum % 10) == 0;
}

pub fn isCreditCard(value: Value): bool {
    if (value.kind != .String) return false;
    let digits: [32]u8 = [0; 32];
    let n: usize = 0;
    for (c of value.str_val) {
        if (c == '-' || c == ' ') continue;
        if (!isDigit(c)) return false;
        if (n >= 32) return false;
        digits[n] = c;
        n += 1;
    }
    if (n < 13 || n > 19) return false;
    return luhnCheck(digits[0..n]);
}

pub fn isCurrency(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = trim(value.str_val);
    if (s.len == 0) return false;
    let i: usize = 0;
    if (s[i] == '-' || s[i] == '+') i += 1;
    if (i < s.len && (s[i] == '$' || s[i] == '€' || s[i] == '£' || s[i] == '¥')) i += 1;
    if (i < s.len && s[i] == ' ') i += 1;
    if (i >= s.len) return false;
    let saw_digit = false;
    let saw_dot = false;
    let frac_count: usize = 0;
    while (i < s.len) : (i += 1) {
        let c = s[i];
        if (isDigit(c)) {
            saw_digit = true;
            if (saw_dot) frac_count += 1;
        } else if (c == ',' && !saw_dot && saw_digit) {
            continue;
        } else if (c == '.' && !saw_dot) {
            saw_dot = true;
        } else {
            return false;
        }
    }
    if (!saw_digit) return false;
    if (saw_dot && (frac_count == 0 || frac_count > 2)) return false;
    return true;
}

fn ibanExpectedLength(c0: u8, c1: u8): usize {
    let code: [2]u8 = [c0, c1];
    let cs: string = code[0..2];
    if (strEq(cs, "NO")) return 15;
    if (strEq(cs, "BE")) return 16;
    if (strEq(cs, "DK") || strEq(cs, "FI") || strEq(cs, "NL")) return 18;
    if (strEq(cs, "AT") || strEq(cs, "EE") || strEq(cs, "LU")) return 20;
    if (strEq(cs, "CH") || strEq(cs, "LI")) return 21;
    if (strEq(cs, "DE") || strEq(cs, "GB") || strEq(cs, "IE") || strEq(cs, "BG") || strEq(cs, "HR")) return 22;
    if (strEq(cs, "ES") || strEq(cs, "CZ") || strEq(cs, "SE") || strEq(cs, "RO") || strEq(cs, "SA")) return 24;
    if (strEq(cs, "PT")) return 25;
    if (strEq(cs, "FR") || strEq(cs, "IT") || strEq(cs, "GR") || strEq(cs, "MC")) return 27;
    if (strEq(cs, "PL") || strEq(cs, "HU") || strEq(cs, "CY")) return 28;
    if (strEq(cs, "BR")) return 29;
    return 0;
}

pub fn isIBAN(value: Value): bool {
    if (value.kind != .String) return false;
    let clean: [64]u8 = [0; 64];
    let n: usize = 0;
    for (c of value.str_val) {
        if (c == ' ' || c == '-') continue;
        if (!isAlnum(c) || n >= 64) return false;
        clean[n] = toUpperByte(c);
        n += 1;
    }
    if (n < 15 || n > 34) return false;
    if (!isAlpha(clean[0]) || !isAlpha(clean[1]) || !isDigit(clean[2]) || !isDigit(clean[3])) return false;
    let expected = ibanExpectedLength(clean[0], clean[1]);
    if (expected > 0 && n != expected) return false;

    let rem: u32 = 0;
    let k: usize = 0;
    while (k < n) : (k += 1) {
        let ch = clean[(k + 4) % n];
        if (isDigit(ch)) {
            rem = (rem * 10 + @as(u32, ch - '0')) % 97;
        } else {
            let v: u32 = @as(u32, ch - 'A') + 10;
            rem = (rem * 100 + v) % 97;
        }
    }
    return rem == 1;
}

pub fn isBIC(value: Value): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (s.len != 8 && s.len != 11) return false;
    let i: usize = 0;
    while (i < 6) : (i += 1) {
        if (!isAlpha(s[i])) return false;
    }
    if (!isAlnum(s[6]) || !isAlnum(s[7])) return false;
    if (s.len == 11) {
        if (!isAlnum(s[8]) || !isAlnum(s[9]) || !isAlnum(s[10])) return false;
    }
    return true;
}

pub fn isEAN(value: Value): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (s.len != 8 && s.len != 13 && s.len != 14) return false;
    for (c of s) {
        if (!isDigit(c)) return false;
    }
    let sum: u32 = 0;
    let len = s.len;
    let i: usize = 0;
    while (i < len - 1) : (i += 1) {
        let d: u32 = @as(u32, s[i] - '0');
        let weight: u32 = if ((len - 1 - i) % 2 == 1) 3 else 1;
        sum += d * weight;
    }
    let check = (10 - (sum % 10)) % 10;
    return check == @as(u32, s[len - 1] - '0');
}

pub fn isISBN(value: Value, version: u8): bool {
    if (value.kind != .String) return false;
    let clean: [20]u8 = [0; 20];
    let n: usize = 0;
    for (c of value.str_val) {
        if (c == '-' || c == ' ') continue;
        if (n >= 20) return false;
        clean[n] = toUpperByte(c);
        n += 1;
    }
    let check10 = version == 0 || version == 10;
    let check13 = version == 0 || version == 13;
    if (check10 && n == 10) {
        let sum: u32 = 0;
        let i: usize = 0;
        while (i < 9) : (i += 1) {
            if (!isDigit(clean[i])) return false;
            sum += @as(u32, clean[i] - '0') * @as(u32, @intCast(10 - i));
        }
        if (clean[9] == 'X') {
            sum += 10;
        } else if (isDigit(clean[9])) {
            sum += @as(u32, clean[9] - '0');
        } else {
            return false;
        }
        return (sum % 11) == 0;
    }
    if (check13 && n == 13) {
        if (!(clean[0] == '9' && clean[1] == '7' && (clean[2] == '8' || clean[2] == '9'))) return false;
        let sum: u32 = 0;
        let i: usize = 0;
        while (i < 13) : (i += 1) {
            if (!isDigit(clean[i])) return false;
            let weight: u32 = if (i % 2 == 0) 1 else 3;
            sum += @as(u32, clean[i] - '0') * weight;
        }
        return (sum % 10) == 0;
    }
    return false;
}

pub fn isISIN(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 12) return false;
    let s = value.str_val;
    if (!isAlpha(s[0]) || !isAlpha(s[1])) return false;
    if (!isDigit(s[11])) return false;
    let expanded: [24]u8 = [0; 24];
    let n: usize = 0;
    let i: usize = 0;
    while (i < 12) : (i += 1) {
        let c = toUpperByte(s[i]);
        if (isDigit(c)) {
            expanded[n] = c;
            n += 1;
        } else if (c >= 'A' && c <= 'Z') {
            let v: u8 = (c - 'A') + 10;
            expanded[n] = '0' + (v / 10);
            expanded[n + 1] = '0' + (v % 10);
            n += 2;
        } else {
            return false;
        }
    }
    return luhnCheck(expanded[0..n]);
}

pub fn isISSN(value: Value, requireHyphen: bool): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (requireHyphen && (s.len != 9 || s[4] != '-')) return false;
    let clean: [8]u8 = [0; 8];
    let n: usize = 0;
    for (c of s) {
        if (c == '-') continue;
        if (n >= 8) return false;
        clean[n] = toUpperByte(c);
        n += 1;
    }
    if (n != 8) return false;
    let sum: u32 = 0;
    let i: usize = 0;
    while (i < 7) : (i += 1) {
        if (!isDigit(clean[i])) return false;
        sum += @as(u32, clean[i] - '0') * @as(u32, @intCast(8 - i));
    }
    if (clean[7] == 'X') sum += 10;
    else if (isDigit(clean[7])) sum += @as(u32, clean[7] - '0');
    else return false;
    return (sum % 11) == 0;
}

pub fn isISRC(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 12) return false;
    let s = value.str_val;
    if (!isAlpha(s[0]) || !isAlpha(s[1])) return false;
    if (!isAlnum(s[2]) || !isAlnum(s[3]) || !isAlnum(s[4])) return false;
    let i: usize = 5;
    while (i < 12) : (i += 1) {
        if (!isDigit(s[i])) return false;
    }
    return true;
}

const ISO31661_A2: [60]string = [
    "US", "GB", "CA", "AU", "NZ", "CN", "JP", "KR", "IN", "DE",
    "FR", "IT", "ES", "PT", "NL", "BE", "CH", "AT", "SE", "NO",
    "DK", "FI", "IE", "PL", "CZ", "HU", "RO", "BG", "GR", "TR",
    "RU", "UA", "BR", "MX", "AR", "CL", "CO", "PE", "ZA", "EG",
    "NG", "KE", "IL", "SA", "AE", "SG", "MY", "TH", "VN", "PH",
    "ID", "TW", "HK", "MO", "PK", "BD", "HR", "SK", "SI", "EE",
];

const ISO31661_A3: [40]string = [
    "USA", "GBR", "CAN", "AUS", "NZL", "CHN", "JPN", "KOR", "IND", "DEU",
    "FRA", "ITA", "ESP", "PRT", "NLD", "BEL", "CHE", "AUT", "SWE", "NOR",
    "DNK", "FIN", "IRL", "POL", "CZE", "HUN", "ROU", "BGR", "GRC", "TUR",
    "RUS", "UKR", "BRA", "MEX", "ARG", "ZAF", "SGP", "TWN", "HKG", "ISR",
];

const ISO31661_NUM: [30]string = [
    "840", "826", "124", "036", "554", "156", "392", "410", "356", "276",
    "250", "380", "724", "620", "528", "056", "756", "040", "752", "578",
    "208", "246", "372", "616", "203", "076", "484", "702", "158", "344",
];

const ISO4217_CODES: [40]string = [
    "USD", "EUR", "GBP", "JPY", "CNY", "AUD", "CAD", "CHF", "HKD", "SGD",
    "SEK", "KRW", "NOK", "NZD", "INR", "MXN", "TWD", "ZAR", "BRL", "DKK",
    "PLN", "THB", "ILS", "IDR", "CZK", "AED", "TRY", "HUF", "CLP", "SAR",
    "PHP", "MYR", "COP", "RUB", "RON", "PEN", "BGN", "ARS", "VND", "UAH",
];

const ISO6391_CODES: [40]string = [
    "en", "zh", "es", "fr", "de", "ja", "ko", "pt", "ru", "ar",
    "hi", "it", "nl", "pl", "tr", "vi", "th", "sv", "da", "fi",
    "no", "cs", "el", "he", "hu", "id", "ms", "ro", "sk", "uk",
    "bg", "hr", "sr", "sl", "et", "lv", "lt", "fa", "ur", "bn",
];

pub fn isISO31661Alpha2(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 2) return false;
    for (code of ISO31661_A2) {
        if (eqIgnoreCase(value.str_val, code)) return true;
    }
    return false;
}

pub fn isISO31661Alpha3(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 3) return false;
    for (code of ISO31661_A3) {
        if (eqIgnoreCase(value.str_val, code)) return true;
    }
    return false;
}

pub fn isISO31661Numeric(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 3) return false;
    for (code of ISO31661_NUM) {
        if (strEq(value.str_val, code)) return true;
    }
    return false;
}

pub fn isISO4217CurrencyCode(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 3) return false;
    for (code of ISO4217_CODES) {
        if (eqIgnoreCase(value.str_val, code)) return true;
    }
    return false;
}

pub fn isISO6391(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 2) return false;
    for (code of ISO6391_CODES) {
        if (eqIgnoreCase(value.str_val, code)) return true;
    }
    return false;
}

pub fn isLocale(value: Value): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (strEq(s, "en_US_POSIX") || strEq(s, "ca_ES_VALENCIA")) return true;
    if (s.len == 2) {
        return isAlpha(s[0]) && isAlpha(s[1]);
    }
    if (s.len == 5 && (s[2] == '_' || s[2] == '-')) {
        return isAlpha(s[0]) && isAlpha(s[1]) && isAlpha(s[3]) && isAlpha(s[4]);
    }
    if (s.len == 10 && (s[2] == '_' || s[2] == '-') && (s[7] == '_' || s[7] == '-')) {
        return isAlpha(s[0]) && isAlpha(s[1]) &&
            isAlpha(s[3]) && isAlpha(s[4]) && isAlpha(s[5]) && isAlpha(s[6]) &&
            isAlpha(s[8]) && isAlpha(s[9]);
    }
    return false;
}

pub fn isMobilePhone(value: Value, locale: string): bool {
    * = locale;
    if (value.kind != .String || value.str_val.len < 7 || value.str_val.len > 20) return false;
    let s = value.str_val;
    let i: usize = 0;
    if (s[0] == '+') i = 1;
    let digits: usize = 0;
    while (i < s.len) : (i += 1) {
        let c = s[i];
        if (isDigit(c)) {
            digits += 1;
        } else if (c == '-' || c == ' ' || c == '(' || c == ')') {
            continue;
        } else {
            return false;
        }
    }
    return digits >= 7 && digits <= 15;
}

pub fn isPhoneNumber(value: Value, region: string): bool {
    return isMobilePhone(value, region);
}

pub fn isPostalCode(value: Value, locale: string): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    if (eqIgnoreCase(locale, "US")) {
        if (s.len == 5) {
            for (c of s) { if (!isDigit(c)) return false; }
            return true;
        }
        if (s.len == 10 && s[5] == '-') {
            let i: usize = 0;
            while (i < 10) : (i += 1) {
                if (i == 5) continue;
                if (!isDigit(s[i])) return false;
            }
            return true;
        }
        return false;
    }
    if (eqIgnoreCase(locale, "CN") || eqIgnoreCase(locale, "IN") || eqIgnoreCase(locale, "SG")) {
        if (s.len != 6) return false;
        for (c of s) { if (!isDigit(c)) return false; }
        return true;
    }
    if (eqIgnoreCase(locale, "DE") || eqIgnoreCase(locale, "FR") || eqIgnoreCase(locale, "IT") || eqIgnoreCase(locale, "ES")) {
        if (s.len != 5) return false;
        for (c of s) { if (!isDigit(c)) return false; }
        return true;
    }
    if (eqIgnoreCase(locale, "CA")) {
        if (s.len == 6) {
            return isAlpha(s[0]) && isDigit(s[1]) && isAlpha(s[2]) && isDigit(s[3]) && isAlpha(s[4]) && isDigit(s[5]);
        }
        if (s.len == 7 && s[3] == ' ') {
            return isAlpha(s[0]) && isDigit(s[1]) && isAlpha(s[2]) && isDigit(s[4]) && isAlpha(s[5]) && isDigit(s[6]);
        }
        return false;
    }
    if (s.len < 3 || s.len > 10) return false;
    for (c of s) {
        if (!(isAlnum(c) || c == '-' || c == ' ')) return false;
    }
    return true;
}

pub fn isPassportNumber(value: Value, countryCode: string): bool {
    if (value.kind != .String || value.str_val.len < 6 || value.str_val.len > 12) return false;
    let s = value.str_val;
    if (eqIgnoreCase(countryCode, "US") || eqIgnoreCase(countryCode, "GB")) {
        if (s.len != 9) return false;
        for (c of s) { if (!isDigit(c)) return false; }
        return true;
    }
    if (eqIgnoreCase(countryCode, "CN")) {
        if (s.len != 9) return false;
        if (!isAlpha(s[0])) return false;
        let i: usize = 1;
        while (i < 9) : (i += 1) {
            if (!isDigit(s[i])) return false;
        }
        return true;
    }
    for (c of s) {
        if (!isAlnum(c)) return false;
    }
    return true;
}

pub fn isIdentityCard(value: Value, locale: string): bool {
    if (value.kind != .String || value.str_val.len < 6 || value.str_val.len > 20) return false;
    let s = value.str_val;
    if (eqIgnoreCase(locale, "zh-CN") || eqIgnoreCase(locale, "CN")) {
        if (s.len != 18) return false;
        let i: usize = 0;
        while (i < 17) : (i += 1) {
            if (!isDigit(s[i])) return false;
        }
        return isDigit(s[17]) || s[17] == 'X' || s[17] == 'x';
    }
    for (c of s) {
        if (!(isAlnum(c) || c == '-')) return false;
    }
    return true;
}

pub fn isTaxId(value: Value, locale: string): bool {
    if (value.kind != .String || value.str_val.len < 5 || value.str_val.len > 20) return false;
    let s = value.str_val;
    if (eqIgnoreCase(locale, "en-US") || eqIgnoreCase(locale, "US")) {
        if (s.len == 11 && s[3] == '-' && s[6] == '-') {
            let i: usize = 0;
            while (i < 11) : (i += 1) {
                if (i == 3 || i == 6) continue;
                if (!isDigit(s[i])) return false;
            }
            return true;
        }
        if (s.len == 9) {
            for (c of s) { if (!isDigit(c)) return false; }
            return true;
        }
        return false;
    }
    for (c of s) {
        if (!(isAlnum(c) || c == '-')) return false;
    }
    return true;
}

// ===========================================================================
// Decorator Registrars (String Part 3)
// ===========================================================================

fn isCcVal(v: Value, args: ValidationArguments): bool { * = args; return isCreditCard(v); }
pub fn IsCreditCard(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_CREDIT_CARD, isCcVal, "$property must be a credit card", [], opts); }
fn isCurVal(v: Value, args: ValidationArguments): bool { * = args; return isCurrency(v); }
pub fn IsCurrency(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_CURRENCY, isCurVal, "$property must be a currency", [], opts); }
fn isIbanVal(v: Value, args: ValidationArguments): bool { * = args; return isIBAN(v); }
pub fn IsIBAN(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_IBAN, isIbanVal, "$property must be an IBAN", [], opts); }
fn isBicVal(v: Value, args: ValidationArguments): bool { * = args; return isBIC(v); }
pub fn IsBIC(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_BIC, isBicVal, "$property must be a BIC or SWIFT code", [], opts); }
fn isEanVal(v: Value, args: ValidationArguments): bool { * = args; return isEAN(v); }
pub fn IsEAN(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_EAN, isEanVal, "$property must be an EAN (European Article Number)", [], opts); }
fn isIsbnVal(v: Value, args: ValidationArguments): bool { return isISBN(v, if (args.constraints.len > 0 && args.constraints[0].isNumber()) @intFromFloat(args.constraints[0].num_val) else 0); }
pub fn IsISBN(allocator: std.mem.Allocator, target: string, property: string, version: u8, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromInt(@intCast(version)); try registerRule(allocator, target, property, IS_ISBN, isIsbnVal, "$property must be an ISBN", cs, opts); }
fn isIsinVal(v: Value, args: ValidationArguments): bool { * = args; return isISIN(v); }
pub fn IsISIN(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ISIN, isIsinVal, "$property must be an ISIN (stock/security identifier)", [], opts); }
fn isIssnVal(v: Value, args: ValidationArguments): bool { return isISSN(v, args.constraints.len > 0 && args.constraints[0].bool_val); }
pub fn IsISSN(allocator: std.mem.Allocator, target: string, property: string, requireHyphen: bool, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(requireHyphen); try registerRule(allocator, target, property, IS_ISSN, isIssnVal, "$property must be a ISSN", cs, opts); }
fn isIsrcVal(v: Value, args: ValidationArguments): bool { * = args; return isISRC(v); }
pub fn IsISRC(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ISRC, isIsrcVal, "$property must be an ISRC", [], opts); }
fn isIsoA2Val(v: Value, args: ValidationArguments): bool { * = args; return isISO31661Alpha2(v); }
pub fn IsISO31661Alpha2(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ISO31661_ALPHA_2, isIsoA2Val, "$property must be a valid ISO31661 Alpha2 code", [], opts); }
fn isIsoA3Val(v: Value, args: ValidationArguments): bool { * = args; return isISO31661Alpha3(v); }
pub fn IsISO31661Alpha3(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ISO31661_ALPHA_3, isIsoA3Val, "$property must be a valid ISO31661 Alpha3 code", [], opts); }
fn isIsoNumVal(v: Value, args: ValidationArguments): bool { * = args; return isISO31661Numeric(v); }
pub fn IsISO31661Numeric(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ISO31661_NUMERIC, isIsoNumVal, "$property must be a valid ISO31661 Numeric code", [], opts); }
fn isIso4217Val(v: Value, args: ValidationArguments): bool { * = args; return isISO4217CurrencyCode(v); }
pub fn IsISO4217CurrencyCode(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ISO4217_CURRENCY_CODE, isIso4217Val, "$property must be a valid ISO4217 currency code", [], opts); }
fn isIso6391Val(v: Value, args: ValidationArguments): bool { * = args; return isISO6391(v); }
pub fn IsISO6391(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ISO6391, isIso6391Val, "$property must be a valid ISO 639-1 language code", [], opts); }
fn isLocaleVal(v: Value, args: ValidationArguments): bool { * = args; return isLocale(v); }
pub fn IsLocale(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_LOCALE, isLocaleVal, "$property must be locale", [], opts); }
fn isMobileVal(v: Value, args: ValidationArguments): bool { return isMobilePhone(v, if (args.constraints.len > 0 && args.constraints[0].isString()) args.constraints[0].str_val else "any"); }
pub fn IsMobilePhone(allocator: std.mem.Allocator, target: string, property: string, locale: string, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(locale); try registerRule(allocator, target, property, IS_MOBILE_PHONE, isMobileVal, "$property must be a phone number", cs, opts); }
fn isPhoneVal(v: Value, args: ValidationArguments): bool { return isPhoneNumber(v, if (args.constraints.len > 0 && args.constraints[0].isString()) args.constraints[0].str_val else "any"); }
pub fn IsPhoneNumber(allocator: std.mem.Allocator, target: string, property: string, region: string, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(region); try registerRule(allocator, target, property, IS_PHONE_NUMBER, isPhoneVal, "$property must be a valid phone number", cs, opts); }
fn isPostalVal(v: Value, args: ValidationArguments): bool { return isPostalCode(v, if (args.constraints.len > 0 && args.constraints[0].isString()) args.constraints[0].str_val else "any"); }
pub fn IsPostalCode(allocator: std.mem.Allocator, target: string, property: string, locale: string, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(locale); try registerRule(allocator, target, property, IS_POSTAL_CODE, isPostalVal, "$property must be a postal code", cs, opts); }
fn isPassportVal(v: Value, args: ValidationArguments): bool { return isPassportNumber(v, if (args.constraints.len > 0 && args.constraints[0].isString()) args.constraints[0].str_val else "any"); }
pub fn IsPassportNumber(allocator: std.mem.Allocator, target: string, property: string, countryCode: string, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(countryCode); try registerRule(allocator, target, property, IS_PASSPORT_NUMBER, isPassportVal, "$property must be valid passport number", cs, opts); }
fn isIdCardVal(v: Value, args: ValidationArguments): bool { return isIdentityCard(v, if (args.constraints.len > 0 && args.constraints[0].isString()) args.constraints[0].str_val else "any"); }
pub fn IsIdentityCard(allocator: std.mem.Allocator, target: string, property: string, locale: string, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(locale); try registerRule(allocator, target, property, IS_IDENTITY_CARD, isIdCardVal, "$property must be a identity card number", cs, opts); }
fn isTaxIdVal(v: Value, args: ValidationArguments): bool { return isTaxId(v, if (args.constraints.len > 0 && args.constraints[0].isString()) args.constraints[0].str_val else "en-US"); }
pub fn IsTaxId(allocator: std.mem.Allocator, target: string, property: string, locale: string, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(locale); try registerRule(allocator, target, property, IS_TAX_ID, isTaxIdVal, "$property must be a Tax Identification Number", cs, opts); }
