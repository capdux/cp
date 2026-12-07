// Type definitions for CP

import { JsTag, JsRegExp, JsErrorObj, JsTypedArray, JsProp, JsMapEntry, JsObject, JsValue } from "./types.cp";
import { GroupKeyFn, Iteratee, evalIterateeKey } from "./iteratee.cp";
export class GroupEntry {
    key: &[]u8,
    items: std.ArrayListUnmanaged(*const JsValue),
}

export class GroupResult {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(GroupEntry),
    index_map: std.StringHashMapUnmanaged(usize),
    fn init(alloc: std.mem.Allocator): GroupResult;
    fn deinit(_: auto);
    fn append(_: auto, key: &[]u8, val: &JsValue): !void;
    fn get(key: &[]u8): (&[]&JsValue)?;
    fn has(key: &[]u8): bool;
    fn groupCount(): usize;
    fn totalItems(): usize;
}

export fn arrayAggregator(alloc: std.mem.Allocator, items: &[]&JsValue, iter: Iteratee): !GroupResult;
export fn baseAggregator(alloc: std.mem.Allocator, collection: &JsValue, iter: Iteratee): !GroupResult;
export fn groupBy(alloc: std.mem.Allocator, collection: &JsValue, iter: Iteratee): !GroupResult;
export fn groupByFn(alloc: std.mem.Allocator, collection: &JsValue, f: GroupKeyFn): !GroupResult;
export fn groupByProp(alloc: std.mem.Allocator, collection: &JsValue, path: &[]u8): !GroupResult;
export fn groupByMatches(alloc: std.mem.Allocator, collection: &JsValue, source: &JsValue): !GroupResult;
export fn groupByMatchesProperty(alloc: std.mem.Allocator, collection: &JsValue, path: &[]u8, src_val: &JsValue): !GroupResult;
export class GroupArena {
    arena: std.heap.ArenaAllocator,
    fn init(child_allocator: std.mem.Allocator): GroupArena;
    fn deinit(_: auto);
    fn allocValue(_: auto, val: JsValue): !&mut JsValue;
    fn undef(_: auto): !&mut JsValue;
    fn nullVal(_: auto): !&mut JsValue;
    fn boolean(_: auto, b: bool): !&mut JsValue;
    fn number(_: auto, n: f64): !&mut JsValue;
    fn intVal(_: auto, n: i64): !&mut JsValue;
    fn str(_: auto, s: &[]u8): !&mut JsValue;
    fn symbol(_: auto, id: u64): !&mut JsValue;
    fn date(_: auto, ms: f64): !&mut JsValue;
    fn regexp(_: auto, source: &[]u8, flags: &[]u8): !&mut JsValue;
    fn errObj(_: auto, name: &[]u8, msg: &[]u8): !&mut JsValue;
    fn array(_: auto, items: &[]&JsValue): !&mut JsValue;
    fn object(_: auto, props: &[]JsProp): !&mut JsValue;
    fn map(_: auto, entries: &[]JsMapEntry): !&mut JsValue;
    fn set(_: auto, items: &[]&JsValue): !&mut JsValue;
    fn typedArray(_: auto, tag: JsTag, bytes: &[]u8): !&mut JsValue;
}

