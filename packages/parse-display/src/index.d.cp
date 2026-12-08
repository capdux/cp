// Type definitions for CP

import {  } from "./from_str_regex.cp";
import {  } from "./style.cp";
import {  } from "./helpers.cp";
export class ParseError {
    message: &[]u8,
    fn init(): ParseError;
    fn withMessage(msg: &[]u8): ParseError;
    fn eql(other: ParseError): bool;
    fn description(): &[]u8;
}

export enum SegmentKind {
    Literal,
    Placeholder
}

export class TemplateSegment {
    kind: SegmentKind,
    text: &[]u8,
    format_spec: &[]u8,
    fn literal(s: &[]u8): TemplateSegment;
    fn placeholder(name: &[]u8, spec: &[]u8): TemplateSegment;
    fn isLiteral(): bool;
    fn isPlaceholder(): bool;
}

export class FieldBinding {
    name: &[]u8,
    value: &[]u8,
    fn init(name: &[]u8, value: &[]u8): FieldBinding;
}

export class DisplayTemplate {
    segments: std.ArrayListUnmanaged(TemplateSegment),
    literal_storage: std.ArrayListUnmanaged([]u8),
    fn parse(allocator: std.mem.Allocator, fmt_str: &[]u8): !DisplayTemplate;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn placeholderCount(): usize;
    fn render(allocator: std.mem.Allocator, bindings: &[]FieldBinding): ![]u8;
    fn parseInput(allocator: std.mem.Allocator, input: &[]u8): !std.ArrayListUnmanaged(FieldBinding);
    fn toRegex(allocator: std.mem.Allocator, type_hints: &[]FieldBinding): ![]u8;
}

export fn formatTemplate(allocator: std.mem.Allocator, fmt_str: &[]u8, bindings: &[]FieldBinding): ![]u8;
export fn parseTemplate(allocator: std.mem.Allocator, fmt_str: &[]u8, input: &[]u8): !std.ArrayListUnmanaged(FieldBinding);
export fn parseBindingInt(comptime T: type, bindings: &[]FieldBinding, field_name: &[]u8): !T;
export fn parseBindingFloat(comptime T: type, bindings: &[]FieldBinding, field_name: &[]u8): !T;
export fn parseBindingBool(bindings: &[]FieldBinding, field_name: &[]u8): !bool;
export fn lookupBindingByName(bindings: &[]FieldBinding, name: &[]u8): (&[]u8)?;
export fn lookupBinding(bindings: &[]FieldBinding, key: &[]u8, pos_idx: usize): (&[]u8)?;
