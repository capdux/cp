// Type definitions for CP

import {  } from "./arg_types.cp";
import {  } from "./parser.cp";
export class TokenField {
    tokens: &[]u8,
    open_delim: Delimiter,
    close_delim: Delimiter,
    fn plain(tokens: &[]u8): TokenField;
    fn withOpen(tokens: &[]u8, delim: Delimiter): TokenField;
    fn withClose(tokens: &[]u8, delim: Delimiter): TokenField;
    fn wrapped(tokens: &[]u8, delim: Delimiter): TokenField;
}

export fn renderToTokens(allocator: std.mem.Allocator, fields: &[]TokenField): ![]u8;
export fn needsSpaceBefore(prev: u8): bool;
export fn needsSpaceBetween(prev: u8, next: u8): bool;
export class FieldSchema {
    name: &[]u8,
    kind: ArgKind,
    required: bool,
    default_value: (&[]u8)?,
    fn requiredPositional(name: &[]u8): FieldSchema;
    fn optionalFlag(name: &[]u8): FieldSchema;
    fn requiredNameValue(name: &[]u8): FieldSchema;
    fn optionalNameValue(name: &[]u8, default_val: (&[]u8)?): FieldSchema;
    fn optionalNameArgs(name: &[]u8): FieldSchema;
}

export class StructMetaSchema {
    struct_name: &[]u8,
    fields: &[]FieldSchema,
    allow_unknown: bool,
    fn init(struct_name: &[]u8, fields: &[]FieldSchema): StructMetaSchema;
    fn withAllowUnknown(flag: bool): StructMetaSchema;
    fn validate(args: MetaArgs): !void;
    fn resolveOrDefault(args: MetaArgs, field_name: &[]u8): (&[]u8)?;
}

export fn extractAttributeInner(attr_src: &[]u8): !&[]u8;
export fn formatMetaArgs(allocator: std.mem.Allocator, args: MetaArgs): ![]u8;
export fn countFlags(args: MetaArgs): usize;
export fn countNameValues(args: MetaArgs): usize;
export fn countNameArgs(args: MetaArgs): usize;
export fn parseAttribute(allocator: std.mem.Allocator, attr_src: &[]u8): !MetaArgs;
export fn generateToTokensImpl(allocator: std.mem.Allocator, struct_name: &[]u8, field_names: &[]&[]u8): ![]u8;
export fn generateParseSkeleton(allocator: std.mem.Allocator, struct_name: &[]u8): ![]u8;
export fn parseNestedArgs(allocator: std.mem.Allocator, args: MetaArgs, key: &[]u8): !MetaArgs?;
export fn getRequiredPositionalString(args: MetaArgs, index: usize): !&[]u8;
export fn getRequiredPositionalInt(args: MetaArgs, index: usize): !i64;
export fn hasParameter(args: MetaArgs, key: &[]u8): bool;
export fn isEmptyArgs(args: MetaArgs): bool;
export fn formatError(err_code: StructMetaError): &[]u8;
export fn extractAttributeName(attr_src: &[]u8): !&[]u8;
export fn getNameOrValue(args: MetaArgs, key: &[]u8): !Name([]const u8)?;
export fn formatFullAttribute(allocator: std.mem.Allocator, attr_name: &[]u8, args: MetaArgs): ![]u8;
export fn validateTokenFields(fields: &[]TokenField): bool;
export fn collectPositionals(allocator: std.mem.Allocator, args: MetaArgs): !std.ArrayListUnmanaged(ParsedArg);
export fn collectNamed(allocator: std.mem.Allocator, args: MetaArgs): !std.ArrayListUnmanaged(ParsedArg);
export fn isEnabled(args: MetaArgs, key: &[]u8): bool;
export fn schemaHasField(schema: StructMetaSchema, field_name: &[]u8): bool;
export fn schemaRequiredCount(schema: StructMetaSchema): usize;
export fn schemaDefaultFor(schema: StructMetaSchema, field_name: &[]u8): (&[]u8)?;
export fn parseNameArgsList(allocator: std.mem.Allocator, args: MetaArgs, key: &[]u8): !std.ArrayListUnmanaged([]const u8);
export fn formatSpan(allocator: std.mem.Allocator, sp: Span): ![]u8;
export fn hasPositionals(args: MetaArgs): bool;
export fn namedCount(args: MetaArgs): usize;
export fn getStringOr(args: MetaArgs, key: &[]u8, fallback: &[]u8): !&[]u8;
export fn getIntOr(args: MetaArgs, key: &[]u8, fallback: i64): !i64;
export fn getBoolOr(args: MetaArgs, key: &[]u8, fallback: bool): !bool;
export fn sameArgKey(a: ParsedArg, b: ParsedArg): bool;
export fn countKeyOccurrences(args: MetaArgs, key: &[]u8): usize;
export fn isMarkerAttribute(attr_src: &[]u8): bool;
export fn wrapAttribute(allocator: std.mem.Allocator, name: &[]u8, inner: &[]u8): ![]u8;
export fn getIdentValue(args: MetaArgs, key: &[]u8): !(&[]u8)?;
export fn hasDelimiterGroups(fields: &[]TokenField): bool;
export fn hasNameArgs(args: MetaArgs, key: &[]u8): bool;
export fn hasNameValue(args: MetaArgs, key: &[]u8): bool;
export fn mergeMetaArgs(allocator: std.mem.Allocator, dst: &mut MetaArgs, other: MetaArgs): !void;
export fn nonEmptyTokenFieldCount(fields: &[]TokenField): usize;
