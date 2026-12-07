// Type definitions for CP

import { COMPARE_PARTIAL_FLAG, COMPARE_UNORDERED_FLAG, LARGE_ARRAY_SIZE, MAX_SAFE_INTEGER, EqualError, JsTag, JsRegExp, JsErrorObj, JsTypedArray, JsProp, JsMapEntry, JsObject, JsValue, getTagString, isTypedArrayTag, baseGetTag, isObject, isObjectLike, isFunction, isArguments, isBuffer, isTypedArray, isLength, isArrayLike, isIndex, eq, isKeyable, ptrKey, stubArray, stubFalse } from "./types.cp";
import { PtrAssoc, ValAssoc, ptrAssocIndexOf, assocIndexOf, hashPrimitive, Hash, ListCache, MapCache, SetCache, IndexSetCache, Stack } from "./cache.cp";
import { CustomizerResult, CustomizerFn, equalArrays, equalByTag, equalObjects, baseIsEqualDeep, baseIsEqual } from "./compare.cp";
export fn isEqual(alloc: std.mem.Allocator, value: &JsValue, other: &JsValue): bool ! EqualError;
export fn isEqualWith(alloc: std.mem.Allocator, value: &JsValue, other: &JsValue, customizer: &(&JsValue, &JsValue, (&[]u8)?, usize?) => CustomizerResult): bool ! EqualError;
export fn isMatch(alloc: std.mem.Allocator, object: &JsValue, source: &JsValue): bool ! EqualError;
export fn isEqualUnordered(alloc: std.mem.Allocator, value: &JsValue, other: &JsValue): bool ! EqualError;
export fn keys(alloc: std.mem.Allocator, value: &JsValue): []&[]u8 ! EqualError;
export fn getSymbols(alloc: std.mem.Allocator, value: &JsValue): []u64 ! EqualError;
export fn mapToArray(alloc: std.mem.Allocator, value: &JsValue): []JsMapEntry ! EqualError;
export fn setToArray(alloc: std.mem.Allocator, value: &JsValue): []&JsValue ! EqualError;
export class JsArena {
    arena: std.heap.ArenaAllocator,
    fn init(child_alloc: std.mem.Allocator): JsArena;
    fn deinit(_: auto);
    fn allocator(_: auto): std.mem.Allocator;
    fn allocVal(_: auto, v: JsValue): &mut JsValue ! EqualError;
    fn undef(_: auto): &mut JsValue ! EqualError;
    fn nullVal(_: auto): &mut JsValue ! EqualError;
    fn boolean(_: auto, b: bool): &mut JsValue ! EqualError;
    fn number(_: auto, n: f64): &mut JsValue ! EqualError;
    fn integer(_: auto, n: i64): &mut JsValue ! EqualError;
    fn str(_: auto, s: &[]u8): &mut JsValue ! EqualError;
    fn symbol(_: auto, id: u64): &mut JsValue ! EqualError;
    fn date(_: auto, ms: f64): &mut JsValue ! EqualError;
    fn regexp(_: auto, src: &[]u8, flags: &[]u8): &mut JsValue ! EqualError;
    fn errObj(_: auto, name: &[]u8, msg: &[]u8): &mut JsValue ! EqualError;
    fn func(_: auto, id: u64): &mut JsValue ! EqualError;
    fn buffer(_: auto, bytes: &[]u8): &mut JsValue ! EqualError;
    fn typedArray(_: auto, tag: JsTag, bytes: &[]u8): &mut JsValue ! EqualError;
    fn array(_: auto, items: &[]&JsValue): &mut JsValue ! EqualError;
    fn object(_: auto, props: &[]JsProp): &mut JsValue ! EqualError;
    fn objectWithCtor(_: auto, ctor_id: u64, props: &[]JsProp): &mut JsValue ! EqualError;
    fn map(_: auto, entries: &[]JsMapEntry): &mut JsValue ! EqualError;
    fn set(_: auto, items: &[]&JsValue): &mut JsValue ! EqualError;
}

