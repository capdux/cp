// packages/derive-where/src/discriminant.cp — Enum #[repr(...)] parsing, discriminant evaluation, and optimized comparison codegen
// Ported 1:1 from crates.io/derive-where@1.7.0 (src/trait_/common_ord.rs discriminant logic & src/util.rs)

import { CpVec } from "cap:collections";
import { DeriveInput, ItemKind, VariantModel } from "./data.cp";
import { trimAscii, splitTopLevel, startsWith } from "./attr.cp";
import { CodeBuffer, writeWildcardPattern } from "./codegen_buf.cp";

/// Supported Rust `#[repr(...)]` integer / ABI representations for enums.
pub enum EnumReprKind {
    RustDefault,
    C,
    U8,
    U16,
    U32,
    U64,
    U128,
    Usize,
    I8,
    I16,
    I32,
    I64,
    I128,
    Isize,
}

/// Metadata for a parsed `#[repr(...)]` specification.
pub struct ReprInfo {
    pub kind: EnumReprKind;
    pub is_c: bool;
    pub is_transparent: bool;
    pub is_packed: bool;
    pub align_bytes: usize;
    pub int_type_name: string;

    pub static fn defaultRepr(): ReprInfo {
        return ReprInfo {
            kind: EnumReprKind.RustDefault,
            is_c: false,
            is_transparent: false,
            is_packed: false,
            align_bytes: 0,
            int_type_name: "isize",
        };
    }

    pub fn hasExplicitIntRepr(): bool {
        return _.kind != EnumReprKind.RustDefault && _.kind != EnumReprKind.C;
    }

    pub fn isSigned(): bool {
        match (_.kind) {
            EnumReprKind.I8 => return true,
            EnumReprKind.I16 => return true,
            EnumReprKind.I32 => return true,
            EnumReprKind.I64 => return true,
            EnumReprKind.I128 => return true,
            EnumReprKind.Isize => return true,
            EnumReprKind.RustDefault => return true,
            _ => return false,
        }
    }

    pub fn bitWidth(): usize {
        match (_.kind) {
            EnumReprKind.U8 => return 8,
            EnumReprKind.I8 => return 8,
            EnumReprKind.U16 => return 16,
            EnumReprKind.I16 => return 16,
            EnumReprKind.U32 => return 32,
            EnumReprKind.I32 => return 32,
            EnumReprKind.U64 => return 64,
            EnumReprKind.I64 => return 64,
            EnumReprKind.U128 => return 128,
            EnumReprKind.I128 => return 128,
            _ => return 64,
        }
    }
}

/// Parses a `#[repr(...)]` argument list (e.g., `"u8"`, `"C, u32"`, `"transparent"`).
pub fn parseReprAttr(raw: string): ReprInfo {
    let info = ReprInfo.defaultRepr();
    const trimmed = trimAscii(raw);
    if (trimmed.len == 0) {
        return info;
    }
    let parts = splitTopLevel(trimmed, 44);
    defer parts.deinit();
    let i: usize = 0;
    while (i < parts.len) {
        if (tok := parts.get(i)) {
            if (tok == "C") {
                info.is_c = true;
                if (info.kind == EnumReprKind.RustDefault) {
                    info.kind = EnumReprKind.C;
                }
            } else if (tok == "transparent") {
                info.is_transparent = true;
            } else if (tok == "packed" || startsWith(tok, "packed(")) {
                info.is_packed = true;
            } else if (tok == "u8") {
                info.kind = EnumReprKind.U8;
                info.int_type_name = "u8";
            } else if (tok == "u16") {
                info.kind = EnumReprKind.U16;
                info.int_type_name = "u16";
            } else if (tok == "u32") {
                info.kind = EnumReprKind.U32;
                info.int_type_name = "u32";
            } else if (tok == "u64") {
                info.kind = EnumReprKind.U64;
                info.int_type_name = "u64";
            } else if (tok == "u128") {
                info.kind = EnumReprKind.U128;
                info.int_type_name = "u128";
            } else if (tok == "usize") {
                info.kind = EnumReprKind.Usize;
                info.int_type_name = "usize";
            } else if (tok == "i8") {
                info.kind = EnumReprKind.I8;
                info.int_type_name = "i8";
            } else if (tok == "i16") {
                info.kind = EnumReprKind.I16;
                info.int_type_name = "i16";
            } else if (tok == "i32") {
                info.kind = EnumReprKind.I32;
                info.int_type_name = "i32";
            } else if (tok == "i64") {
                info.kind = EnumReprKind.I64;
                info.int_type_name = "i64";
            } else if (tok == "i128") {
                info.kind = EnumReprKind.I128;
                info.int_type_name = "i128";
            } else if (tok == "isize") {
                info.kind = EnumReprKind.Isize;
                info.int_type_name = "isize";
            } else if (startsWith(tok, "align(") && tok[tok.len - 1] == 41) {
                const num_str = trimAscii(tok[6..tok.len - 1]);
                if (v := parseIntLiteral(num_str)) {
                    if (v > 0) {
                        info.align_bytes = v as usize;
                    }
                }
            }
        }
        i += 1;
    }
    return info;
}

/// Parses a signed decimal or hexadecimal integer literal (ignoring `_` separators).
pub fn parseIntLiteral(raw: string): i64? {
    const s = trimAscii(raw);
    if (s.len == 0) {
        return null;
    }
    let idx: usize = 0;
    let neg = false;
    if (s[0] == 45) { // '-'
        neg = true;
        idx = 1;
    } else if (s[0] == 43) { // '+'
        idx = 1;
    }
    if (idx >= s.len) {
        return null;
    }

    let radix: i64 = 10;
    if (idx + 2 <= s.len && s[idx] == 48) {
        const next_ch = s[idx + 1];
        if (next_ch == 120 || next_ch == 88) { // 'x' / 'X'
            radix = 16;
            idx += 2;
        } else if (next_ch == 98 || next_ch == 66) { // 'b' / 'B'
            radix = 2;
            idx += 2;
        } else if (next_ch == 111 || next_ch == 79) { // 'o' / 'O'
            radix = 8;
            idx += 2;
        }
    }

    let acc: i64 = 0;
    let digits_seen: usize = 0;
    while (idx < s.len) {
        const c = s[idx];
        if (c == 95) { // '_'
            idx += 1;
            continue;
        }
        let d: i64 = -1;
        if (c >= 48 && c <= 57) {
            d = (c - 48) as i64;
        } else if (c >= 97 && c <= 102) {
            d = (c - 97 + 10) as i64;
        } else if (c >= 65 && c <= 70) {
            d = (c - 65 + 10) as i64;
        } else {
            return null;
        }
        if (d < 0 || d >= radix) {
            return null;
        }
        acc = acc * radix + d;
        digits_seen += 1;
        idx += 1;
    }
    if (digits_seen == 0) {
        return null;
    }
    if (neg) {
        return -acc;
    }
    return acc;
}

/// Resolved discriminant record for one enum variant.
pub struct ResolvedDiscriminant {
    pub variant_index: usize;
    pub variant_name: string;
    pub value: i64;
    pub is_explicit: bool;
    pub is_unit: bool;
}

/// Table of all resolved enum variant discriminants with duplicate and ordering analysis.
pub struct DiscriminantTable {
    pub repr: ReprInfo;
    pub entries: CpVec<ResolvedDiscriminant>;
    pub has_duplicates: bool;
    pub is_contiguous_zero_based: bool;
    pub all_unit: bool;

    pub static fn build(input: DeriveInput): DiscriminantTable {
        const repr = parseReprAttr(input.repr);
        let entries = CpVec<ResolvedDiscriminant>.new();
        let next_val: i64 = 0;
        let has_dup = false;
        let contiguous = true;
        let all_unit = true;

        if (input.kind == ItemKind.Enum) {
            let i: usize = 0;
            while (i < input.variants.len) {
                if (v := input.variants.get(i)) {
                    if (!v.isUnit()) {
                        all_unit = false;
                    }
                    let val: i64 = next_val;
                    let explicit = false;
                    if (v.hasExplicitDiscriminant()) {
                        explicit = true;
                        if (parsed := parseIntLiteral(v.discriminant)) {
                            val = parsed;
                        }
                    }
                    if (val != (i as i64)) {
                        contiguous = false;
                    }
                    // Check duplicate discriminant value
                    let j: usize = 0;
                    while (j < entries.len) {
                        if (prev := entries.get(j)) {
                            if (prev.value == val) {
                                has_dup = true;
                                break;
                            }
                        }
                        j += 1;
                    }
                    entries.push(ResolvedDiscriminant {
                        variant_index: i,
                        variant_name: v.name,
                        value: val,
                        is_explicit: explicit,
                        is_unit: v.isUnit(),
                    });
                    next_val = val + 1;
                }
                i += 1;
            }
        }

        return DiscriminantTable {
            repr: repr,
            entries: entries,
            has_duplicates: has_dup,
            is_contiguous_zero_based: contiguous,
            all_unit: all_unit,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    /// Returns true if the enum can use a direct `as <int>` cast for zero-cost comparison.
    pub fn canUseDirectCast(): bool {
        return _.all_unit && !_.has_duplicates && _.entries.len > 0;
    }

    /// Looks up the resolved discriminant value by variant name.
    pub fn valueOf(variant_name: string): i64? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (e := _.entries.get(i)) {
                if (e.variant_name == variant_name) {
                    return e.value;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Emits an optimized discriminant helper function into `buf`.
    pub fn emitDiscriminantHelper(buf: *CodeBuffer, enum_name: string, input: DeriveInput) {
        buf.writeIndent();
        buf.pushStr("const fn __derive_where_discriminant(__val: &");
        buf.pushStr(enum_name);
        buf.pushStr(") -> ");
        buf.pushStr(_.repr.int_type_name);
        buf.pushStr(" {");
        buf.pushNewline();
        buf.indent();

        if (_.canUseDirectCast()) {
            buf.writeIndent();
            buf.pushStr("*__val as ");
            buf.pushStr(_.repr.int_type_name);
            buf.pushNewline();
        } else {
            buf.pushLine("match __val {");
            buf.indent();
            let i: usize = 0;
            while (i < input.variants.len) {
                if (v := input.variants.get(i)) {
                    buf.writeIndent();
                    buf.pushStr(enum_name);
                    buf.pushStr("::");
                    buf.pushStr(v.name);
                    writeWildcardPattern(buf, v.fields.style);
                    buf.pushStr(" => ");
                    if (e := _.entries.get(i)) {
                        if (e.value < 0) {
                            buf.pushStr("-");
                            buf.pushUsize((-e.value) as usize);
                        } else {
                            buf.pushUsize(e.value as usize);
                        }
                    } else {
                        buf.pushUsize(i);
                    }
                    buf.pushStr(",");
                    buf.pushNewline();
                }
                i += 1;
            }
            buf.dedent();
            buf.pushLine("}");
        }

        buf.dedent();
        buf.pushLine("}");
    }
}
