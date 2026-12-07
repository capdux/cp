// Type definitions for CP

import { JSON, JsonValue, JsonField, JsonTag } from "cap:json";
import { Path, PathKind, OwnedPath, OwnedSegment, IgnoredCallback, IgnoredCollector } from "./path";
import { DeserializeError, CaptureKey, SeqAccess, SeqElement, MapAccess, MapEntry, Deserializer } from "./deserializer";
export class DeserializeOptions {
    duplicate_strings: bool,
    strict_required_fields: bool,
    emit_some_segment: bool,
}

export fn deserializeFromDeserializer(comptime T: type, de: &mut Deserializer, alloc: std.mem.Allocator): T ! DeserializeError;
export fn deserialize(comptime T: type, val: JsonValue, alloc: std.mem.Allocator, cb: IgnoredCallback): T ! DeserializeError;
export fn deserializeCollecting(comptime T: type, val: JsonValue, alloc: std.mem.Allocator, collector: &mut IgnoredCollector): T ! DeserializeError;
export fn deserializeJson(comptime T: type, json_src: &[]u8, alloc: std.mem.Allocator, cb: IgnoredCallback): T ! DeserializeError;
export fn deserializeJsonCollecting(comptime T: type, json_src: &[]u8, alloc: std.mem.Allocator, collector: &mut IgnoredCollector): T ! DeserializeError;
export fn deserializeWithOptions(comptime T: type, de: &mut Deserializer, alloc: std.mem.Allocator, opts: DeserializeOptions): T ! DeserializeError;
export fn auditObjectKeys(val: JsonValue, allowed_keys: &[]&[]u8, collector: &mut IgnoredCollector): usize ! DeserializeError;
export fn isStrictMatch(comptime T: type, val: JsonValue, alloc: std.mem.Allocator): bool ! DeserializeError;
