// Type definitions for CP

import { escapeJsonContent, validateJsonStrict } from "cap:json";
export error SerializeError { OutOfMemory, InvalidJson, BufferTooSmall, UnsupportedType }

export class RawValue {
    raw_json: &[]u8,
    fn fromRaw(raw_json: &[]u8): RawValue;
    fn fromValidated(raw_json: &[]u8): RawValue ! SerializeError;
    fn get(): &[]u8;
}

export class Options {
    freeze: bool,
    buf: usize,
    fn default(): Options;
    fn withFreeze(freeze: bool): Options;
    fn withBuf(buf: usize): Options;
}

export class Serialized {
    data: []u8,
    fn new(alloc: std.mem.Allocator, json_val: RawValue, options: Options): Serialized ! SerializeError;
    fn fromStringUnchecked(buf: []u8): Serialized;
    fn asStr(): &[]u8;
    fn intoString(): []u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn estimatedCapacity(json_val: RawValue, options: Options): usize;
export fn escapeJsonParse(alloc: std.mem.Allocator, json_val: RawValue, options: Options): Serialized ! SerializeError;
export fn jsonEscape(alloc: std.mem.Allocator, input: &[]u8): []u8 ! SerializeError;
export fn raw(alloc: std.mem.Allocator, js_code: &[]u8): Serialized ! SerializeError;
export fn serialize(alloc: std.mem.Allocator, value: auto, options: Options): Serialized ! SerializeError;
export fn toJsonString(alloc: std.mem.Allocator, value: auto): []u8 ! SerializeError;
export fn quoteToOwnedJson(alloc: std.mem.Allocator, s: &[]u8): []u8 ! SerializeError;
export class TemplateField {
    name: &[]u8,
    value: &[]u8,
    is_raw: bool,
    fn jsonField(name: &[]u8, raw_json: &[]u8): TemplateField;
    fn rawField(name: &[]u8, raw_js: &[]u8): TemplateField;
}

export fn renderTemplate(alloc: std.mem.Allocator, template: &[]u8, fields: &[]TemplateField, options: Options): Serialized ! SerializeError;
export fn replaceAllAlloc(alloc: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, repl: &[]u8): []u8 ! SerializeError;
export class SerializedOnce {
    json_buf: []u8,
    fn fromValue(alloc: std.mem.Allocator, value: auto): SerializedOnce ! SerializeError;
    fn intoJavascriptStringLiteral(alloc: std.mem.Allocator, options: Options): Serialized ! SerializeError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

