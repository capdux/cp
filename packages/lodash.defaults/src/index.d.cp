// Type definitions for CP

import { MAX_SAFE_INTEGER, MAX_ARRAY_INDEX, DefaultsError, ObjKind, ValTag, JsVal, PropEntry, JsObject, eq, isObject, isObjectLike, isFunction, isLength, isArguments, isArrayLike, isArrayLikeObject, isIndex, isPrototype, isIterateeCall, baseTimesIndices, freeKeyList, arrayLikeKeys, nativeKeysIn, baseKeysIn, keysIn } from "./object.cp";
export fn assignValue(object: &mut JsObject, key: &[]u8, value: JsVal): !void;
export fn assignInDefaults(obj_value: JsVal, src_value: JsVal, key: &[]u8, object: &JsObject, object_proto: (&JsObject)?): JsVal;
export fn copyObject(source: &JsObject, props: &[]&[]u8, object: &mut JsObject, customizer: CustomizerFn?, object_proto: (&JsObject)?): !void;
export fn defaultsAssigner(alloc: std.mem.Allocator, object: &mut JsObject, source: &JsObject, src_index: usize, customizer: CustomizerFn?, object_proto: (&JsObject)?): !void;
export fn findKeySlice(obj: &JsObject, key: &[]u8): (&[]u8)?;
export fn applyAssigner(alloc: std.mem.Allocator, assigner: AssignerFn, object: &mut JsObject, sources: &[](&JsObject)?, customizer: CustomizerFn?, object_proto: (&JsObject)?): !&mut JsObject;
export fn defaults(alloc: std.mem.Allocator, object: &mut JsObject, sources: &[](&JsObject)?): !&mut JsObject;
export fn defaultsWithProto(alloc: std.mem.Allocator, object: &mut JsObject, sources: &[](&JsObject)?, object_proto: (&JsObject)?): !&mut JsObject;
export fn defaultsOne(alloc: std.mem.Allocator, object: &mut JsObject, source: &JsObject): !&mut JsObject;
export fn defaultsStringMap(alloc: std.mem.Allocator, target: &mut std.StringHashMapUnmanaged([]const u8), sources: &[]&std.StringHashMapUnmanaged([]const u8)): !void;
export fn defaultsI64Map(alloc: std.mem.Allocator, target: &mut std.StringHashMapUnmanaged(i64), sources: &[]&std.StringHashMapUnmanaged(i64)): !void;
export fn defaultsOptSlice(comptime T: type, target: []T?, source: &[]T?);
