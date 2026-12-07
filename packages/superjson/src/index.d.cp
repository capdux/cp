// Type definitions for CP

import { PathError, escapeKey, stringifyPath, parsePath, freePath, isForbiddenKey, validatePath, isArrayIndex, toISOString, parseISOString } from "./path.cp";
import { TypedArrayKind, RegExpValue, ErrorValue, TypedArrayValue, MapEntry, ObjectEntry, CustomValue, ClassInstance, SuperValue, superFromJson, writeJsonValue, writeJsonString } from "./value.cp";
export class DoubleIndexedKV {
    key_to_val: std.StringHashMapUnmanaged([]const u8),
    val_to_key: std.StringHashMapUnmanaged([]const u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn set(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn getByKey(key: &[]u8): (&[]u8)?;
    fn getByValue(val: &[]u8): (&[]u8)?;
    fn clear(_: auto);
    fn count(): usize;
}

export class ClassRegistration {
    identifier: &[]u8,
    allowed_props: (&[]&[]u8)?,
}

export class CustomTransformer {
    name: &[]u8,
    serialize_fn: &(std.mem.Allocator, SuperValue) => std.json.Value ! AnyErr,
    deserialize_fn: &(std.mem.Allocator, std.json.Value) => SuperValue ! AnyErr,
}

export class ParsedSuperValue {
    value: SuperValue,
    arena: std.heap.ArenaAllocator,
    fn deinit(_: auto);
}

export class SerializedPayload {
    json: std.json.Value,
    meta: std.json.Value?,
    arena: std.heap.ArenaAllocator,
    fn deinit(_: auto);
    fn toJsonString(alloc: std.mem.Allocator): ![]u8;
}

export fn materializePending(arena: std.mem.Allocator, pending: PendingAnnotations, prefix: &[]u8, out: &mut std.json.ObjectMap): !void;
export fn makeJsonArray1(arena: std.mem.Allocator, a: std.json.Value): !std.json.Value;
export fn makeJsonArray2(arena: std.mem.Allocator, a: std.json.Value, b: std.json.Value): !std.json.Value;
export fn makeCompositeTag(arena: std.mem.Allocator, kind: &[]u8, name: &[]u8): !std.json.Value;
export fn setSimpleLeaf(arena: std.mem.Allocator, out_ann: &mut (&mut PendingNode)?, tag: &[]u8): !void;
export fn setCompositeLeaf(arena: std.mem.Allocator, out_ann: &mut (&mut PendingNode)?, kind: &[]u8, name: &[]u8): !void;
export fn setContainerAnn(arena: std.mem.Allocator, out_ann: &mut (&mut PendingNode)?, tag: std.json.Value, inner: PendingAnnotations, has_inner: bool): !void;
export fn formatFloatForJson(arena: std.mem.Allocator, f: f64): !std.json.Value;
export fn parseSpecialFloat(jv: std.json.Value): f64;
export class SuperJSONOptions {
    dedupe: bool,
    fn default(): SuperJSONOptions;
}

export class SuperJSON {
    allocator: std.mem.Allocator,
    dedupe: bool,
    symbol_registry: DoubleIndexedKV,
    class_registry: std.StringHashMapUnmanaged(ClassRegistration),
    custom_transformers: std.ArrayListUnmanaged(CustomTransformer),
    allowed_error_props: std.ArrayListUnmanaged([]const u8),
    fn init(allocator: std.mem.Allocator, options: SuperJSONOptions): SuperJSON;
    fn deinit(_: auto);
    fn registerSymbol(_: auto, symbol_desc: &[]u8, identifier: (&[]u8)?): !void;
    fn registerClass(_: auto, class_name: &[]u8, identifier: (&[]u8)?, allowed_props: (&[]&[]u8)?): !void;
    fn registerCustom(_: auto, transformer: CustomTransformer): !void;
    fn allowErrorProps(_: auto, props: &[]&[]u8): !void;
    fn findCustomByName(name: &[]u8): CustomTransformer?;
    fn findClassByIdentifier(id: &[]u8): (&[]u8)?;
    fn isErrorPropAllowed(prop: &[]u8): bool;
    fn walkValue(arena: std.mem.Allocator, val: SuperValue, out_ann: &mut (&mut PendingNode)?): !std.json.Value;
    fn appendPending(arena: std.mem.Allocator, inner: &mut PendingAnnotations, raw_key: &[]u8, child: &mut PendingNode): !void;
    fn serialize(val: SuperValue): !SerializedPayload;
    fn stringify(val: SuperValue): ![]u8;
    fn untransformValue(arena: std.mem.Allocator, val: SuperValue, ann_type: std.json.Value): !SuperValue;
    fn applyAnnotationsAt(arena: std.mem.Allocator, root: &mut SuperValue, path: &[]&[]u8, tree: std.json.Value, legacy_paths: bool): !void;
    fn transformAtPath(arena: std.mem.Allocator, node: &mut SuperValue, path: &[]&[]u8, ann_type: std.json.Value): !void;
    fn deserialize(payload: std.json.Value): !ParsedSuperValue;
    fn parse(input: &[]u8): !ParsedSuperValue;
}

export fn superToSimpleJson(arena: std.mem.Allocator, val: SuperValue): !std.json.Value;
export fn stringify(allocator: std.mem.Allocator, val: SuperValue): ![]u8;
export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedSuperValue;
