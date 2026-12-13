// finl-unicode/src/categories.cp — O(1) Unicode General Categories (MajorCategory, MinorCategory, and all predicates).
// Ported 1:1 from crates.io/finl_unicode@1.5.1 (`src/categories.rs`).

import { lookupCatValue } from "./cat_data.cp";

pub enum MajorCategory {
    L,
    M,
    N,
    P,
    S,
    Z,
    C,
}

pub enum MinorCategory {
    Lu,
    Ll,
    Lt,
    Lm,
    Lo,
    Mn,
    Mc,
    Me,
    Nd,
    Nl,
    No,
    Pc,
    Pd,
    Ps,
    Pe,
    Pi,
    Pf,
    Po,
    Sm,
    Sc,
    Sk,
    So,
    Zs,
    Zl,
    Zp,
    Cc,
    Cf,
    Co,
    Cn,
}

pub const CAT_LU: u8 = 0x90;
pub const CAT_LL: u8 = 0x91;
pub const CAT_LT: u8 = 0x92;
pub const CAT_LC: u8 = 0x90;
pub const CAT_LM: u8 = 0x83;
pub const CAT_LO: u8 = 0x84;
pub const CAT_L: u8 = 0x80;

pub const CAT_MN: u8 = 0x10;
pub const CAT_MC: u8 = 0x11;
pub const CAT_ME: u8 = 0x12;
pub const CAT_M: u8 = 0x10;

pub const CAT_ND: u8 = 0x20;
pub const CAT_NL: u8 = 0x21;
pub const CAT_NO: u8 = 0x22;
pub const CAT_N: u8 = 0x20;

pub const CAT_PC: u8 = 0x30;
pub const CAT_PD: u8 = 0x31;
pub const CAT_PS: u8 = 0x32;
pub const CAT_PE: u8 = 0x33;
pub const CAT_PI: u8 = 0x34;
pub const CAT_PF: u8 = 0x35;
pub const CAT_PO: u8 = 0x36;
pub const CAT_P: u8 = 0x30;

pub const CAT_SM: u8 = 0x40;
pub const CAT_SC: u8 = 0x41;
pub const CAT_SK: u8 = 0x42;
pub const CAT_SO: u8 = 0x43;
pub const CAT_S: u8 = 0x40;

pub const CAT_ZS: u8 = 0x50;
pub const CAT_ZL: u8 = 0x51;
pub const CAT_ZP: u8 = 0x52;
pub const CAT_Z: u8 = 0x50;

pub const CAT_CC: u8 = 0x61;
pub const CAT_CF: u8 = 0x62;
pub const CAT_CO: u8 = 0x64;
pub const CAT_CN: u8 = 0x60;
pub const CAT_C: u8 = 0x60;

pub fn getCategoryCode(cp: u32): u8 {
    return lookupCatValue(cp);
}

pub fn getMajorCategory(cp: u32): MajorCategory {
    const major = getCategoryCode(cp) & 0xF0;
    if (major == CAT_L || major == CAT_LC) {
        return MajorCategory.L;
    }
    if (major == CAT_M) {
        return MajorCategory.M;
    }
    if (major == CAT_N) {
        return MajorCategory.N;
    }
    if (major == CAT_P) {
        return MajorCategory.P;
    }
    if (major == CAT_S) {
        return MajorCategory.S;
    }
    if (major == CAT_Z) {
        return MajorCategory.Z;
    }
    return MajorCategory.C;
}

pub fn getMinorCategory(cp: u32): MinorCategory {
    const code = getCategoryCode(cp);
    match (code) {
        CAT_LU => return MinorCategory.Lu,
        CAT_LL => return MinorCategory.Ll,
        CAT_LT => return MinorCategory.Lt,
        CAT_LM => return MinorCategory.Lm,
        CAT_LO => return MinorCategory.Lo,
        CAT_MN => return MinorCategory.Mn,
        CAT_MC => return MinorCategory.Mc,
        CAT_ME => return MinorCategory.Me,
        CAT_ND => return MinorCategory.Nd,
        CAT_NL => return MinorCategory.Nl,
        CAT_NO => return MinorCategory.No,
        CAT_PC => return MinorCategory.Pc,
        CAT_PD => return MinorCategory.Pd,
        CAT_PS => return MinorCategory.Ps,
        CAT_PE => return MinorCategory.Pe,
        CAT_PI => return MinorCategory.Pi,
        CAT_PF => return MinorCategory.Pf,
        CAT_PO => return MinorCategory.Po,
        CAT_SM => return MinorCategory.Sm,
        CAT_SC => return MinorCategory.Sc,
        CAT_SK => return MinorCategory.Sk,
        CAT_SO => return MinorCategory.So,
        CAT_ZS => return MinorCategory.Zs,
        CAT_ZL => return MinorCategory.Zl,
        CAT_ZP => return MinorCategory.Zp,
        CAT_CC => return MinorCategory.Cc,
        CAT_CF => return MinorCategory.Cf,
        CAT_CO => return MinorCategory.Co,
        _ => return MinorCategory.Cn,
    }
}

// --- Letter (L) predicates ---
pub fn isLetter(cp: u32): bool { return (getCategoryCode(cp) & 0x80) != 0; }
pub fn isLetterCased(cp: u32): bool { return (getCategoryCode(cp) & 0xF0) == CAT_LC; }
pub fn isLetterUppercase(cp: u32): bool { return getCategoryCode(cp) == CAT_LU; }
pub fn isLetterLowercase(cp: u32): bool { return getCategoryCode(cp) == CAT_LL; }
pub fn isLetterTitlecase(cp: u32): bool { return getCategoryCode(cp) == CAT_LT; }
pub fn isLetterModifier(cp: u32): bool { return getCategoryCode(cp) == CAT_LM; }
pub fn isLetterOther(cp: u32): bool { return getCategoryCode(cp) == CAT_LO; }

// --- Mark (M) predicates ---
pub fn isMark(cp: u32): bool { return (getCategoryCode(cp) & 0xF0) == CAT_M; }
pub fn isMarkNonspacing(cp: u32): bool { return getCategoryCode(cp) == CAT_MN; }
pub fn isMarkSpacing(cp: u32): bool { return getCategoryCode(cp) == CAT_MC; }
pub fn isMarkEnclosing(cp: u32): bool { return getCategoryCode(cp) == CAT_ME; }
pub fn isLetterOrMark(cp: u32): bool {
    const code = getCategoryCode(cp);
    return (code & 0x80) != 0 || (code & 0xF0) == CAT_M;
}

// --- Number (N) predicates ---
pub fn isNumber(cp: u32): bool { return (getCategoryCode(cp) & 0xF0) == CAT_N; }
pub fn isNumberDecimal(cp: u32): bool { return getCategoryCode(cp) == CAT_ND; }
pub fn isNumberLetter(cp: u32): bool { return getCategoryCode(cp) == CAT_NL; }
pub fn isNumberOther(cp: u32): bool { return getCategoryCode(cp) == CAT_NO; }

// --- Punctuation (P) predicates ---
pub fn isPunctuation(cp: u32): bool { return (getCategoryCode(cp) & 0xF0) == CAT_P; }
pub fn isPunctuationConnector(cp: u32): bool { return getCategoryCode(cp) == CAT_PC; }
pub fn isPunctuationDash(cp: u32): bool { return getCategoryCode(cp) == CAT_PD; }
pub fn isPunctuationOpen(cp: u32): bool { return getCategoryCode(cp) == CAT_PS; }
pub fn isPunctuationClose(cp: u32): bool { return getCategoryCode(cp) == CAT_PE; }
pub fn isPunctuationInitialQuote(cp: u32): bool { return getCategoryCode(cp) == CAT_PI; }
pub fn isPunctuationFinalQuote(cp: u32): bool { return getCategoryCode(cp) == CAT_PF; }
pub fn isPunctuationOther(cp: u32): bool { return getCategoryCode(cp) == CAT_PO; }

// --- Symbol (S) predicates ---
pub fn isSymbol(cp: u32): bool { return (getCategoryCode(cp) & 0xF0) == CAT_S; }
pub fn isSymbolMath(cp: u32): bool { return getCategoryCode(cp) == CAT_SM; }
pub fn isSymbolCurrency(cp: u32): bool { return getCategoryCode(cp) == CAT_SC; }
pub fn isSymbolModifier(cp: u32): bool { return getCategoryCode(cp) == CAT_SK; }
pub fn isSymbolOther(cp: u32): bool { return getCategoryCode(cp) == CAT_SO; }

// --- Separator (Z) predicates ---
pub fn isSeparator(cp: u32): bool { return (getCategoryCode(cp) & 0xF0) == CAT_Z; }
pub fn isSeparatorSpace(cp: u32): bool { return getCategoryCode(cp) == CAT_ZS; }
pub fn isSeparatorLine(cp: u32): bool { return getCategoryCode(cp) == CAT_ZL; }
pub fn isSeparatorParagraph(cp: u32): bool { return getCategoryCode(cp) == CAT_ZP; }

// --- Other (C) predicates ---
pub fn isOther(cp: u32): bool { return (getCategoryCode(cp) & 0xF0) == CAT_C; }
pub fn isOtherControl(cp: u32): bool { return getCategoryCode(cp) == CAT_CC; }
pub fn isOtherFormat(cp: u32): bool { return getCategoryCode(cp) == CAT_CF; }
pub fn isOtherPrivateUse(cp: u32): bool { return getCategoryCode(cp) == CAT_CO; }
pub fn isOtherNotAssigned(cp: u32): bool { return getCategoryCode(cp) == CAT_CN; }
