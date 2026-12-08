// Type definitions for CP

import { isSpace, isDigit, trim, strEq, startsWith } from "cap:ascii";
export enum ErrorCode {
    MISSING_VALUE,
    INVALID_VALUE,
    MISSING_INTL_API
}

export enum PartType {
    literal,
    object
}

export enum PluralType {
    cardinal,
    ordinal
}

export enum ElementKind {
    literal,
    argument,
    number,
    date,
    time,
    select,
    plural,
    pound,
    tag
}

export enum ValueKind {
    str_val,
    num_val,
    int_val,
    bool_val,
    null_val,
    obj_val
}

export class FormatErrorInfo {
    code: ErrorCode,
    msg: &[]u8,
    original_message: &[]u8,
}

export class MessagePart {
    kind: PartType,
    value: &[]u8,
}

export class FormatValue {
    name: &[]u8,
    kind: ValueKind,
    str_v: &[]u8,
    num_v: f64,
    int_v: i64,
    bool_v: bool,
    tag_prefix: &[]u8,
    tag_suffix: &[]u8,
    fn str(name: &[]u8, v: &[]u8): FormatValue;
    fn num(name: &[]u8, v: f64): FormatValue;
    fn int(name: &[]u8, v: i64): FormatValue;
    fn tag(name: &[]u8, prefix: &[]u8, suffix: &[]u8): FormatValue;
    fn asNumber(): f64;
}

export class SelectOption {
    key: &[]u8,
    children: []AstElement,
}

export class AstElement {
    kind: ElementKind,
    value: &[]u8,
    style: &[]u8,
    offset: i64,
    plural_type: PluralType,
    options: []SelectOption,
    children: []AstElement,
}

export class FormatsConfig {
    currency: &[]u8,
    default_date_style: &[]u8,
    default_time_style: &[]u8,
}

export class ResolvedOptions {
    locale: &[]u8,
}

export fn selectPluralRule(locale: &[]u8, n: f64, ptype: PluralType): &[]u8;
export fn findBalancedBrace(src: &[]u8, start: usize): usize?;
export fn parsePluralOrSelectOptions(alloc: std.mem.Allocator, body: &[]u8, allow_offset: bool, out_offset: &mut i64): ![]SelectOption;
export fn parseIcuMessage(alloc: std.mem.Allocator, src: &[]u8, in_plural: bool): ![]AstElement;
export fn formatNumberStyled(alloc: std.mem.Allocator, val: f64, style: &[]u8, cfg: FormatsConfig): ![]u8;
export fn lookupValue(values: &[]FormatValue, name: &[]u8): FormatValue?;
export fn mergeLiteral(alloc: std.mem.Allocator, parts: &[]MessagePart): ![]MessagePart;
export fn formatElementsToParts(alloc: std.mem.Allocator, els: &[]AstElement, locale: &[]u8, cfg: FormatsConfig, values: &[]FormatValue, current_plural: f64?): ![]MessagePart;
export class IntlMessageFormat {
    locale: &[]u8,
    message: &[]u8,
    ast: []AstElement,
    formats: FormatsConfig,
    fn defaultLocale(): &[]u8;
    fn init(alloc: std.mem.Allocator, message: &[]u8, locale: &[]u8, cfg: FormatsConfig): !IntlMessageFormat;
    fn resolvedOptions(): ResolvedOptions;
    fn getAst(): &[]AstElement;
    fn formatToParts(alloc: std.mem.Allocator, values: &[]FormatValue): ![]MessagePart;
    fn format(alloc: std.mem.Allocator, values: &[]FormatValue): ![]u8;
}

