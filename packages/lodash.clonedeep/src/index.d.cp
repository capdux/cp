// Type definitions for CP

import { CLONE_DEEP_FLAG, CLONE_SYMBOLS_FLAG, CloneError, JsTag, JsRegExp, JsErrorObj, JsDataView, JsTypedArray, JsProp, JsMapEntry, JsObject, JsValue, eq } from "./types.cp";
import { Stack } from "./cache.cp";
import { CloneCustomizer, CloneArena, baseClone } from "./clone.cp";
export fn cloneDeep(arena: &mut CloneArena, value: &JsValue): !&mut JsValue;
export fn cloneDeepWith(arena: &mut CloneArena, value: &JsValue, customizer: CloneCustomizer): !&mut JsValue;
export fn clone(arena: &mut CloneArena, value: &JsValue): !&mut JsValue;
export fn cloneWithFlags(arena: &mut CloneArena, value: &JsValue, bitmask: u8, customizer: CloneCustomizer?): !&mut JsValue;
export fn mapToArray(arena: &mut CloneArena, entries: &[]JsMapEntry): ![]&JsValue;
export fn setToArray(arena: &mut CloneArena, items: &[]&JsValue): ![]&JsValue;
export fn arrayPush(allocator: std.mem.Allocator, target: &mut std.ArrayListUnmanaged(*const JsValue), values: &[]&JsValue): !void;
export fn getValue(value: &JsValue, key: &[]u8): (&JsValue)?;
export class JsBuilder {
    arena: &mut CloneArena,
    fn init(arena: &mut CloneArena): JsBuilder;
    fn undef(): !&mut JsValue;
    fn nullVal(): !&mut JsValue;
    fn boolean(b: bool): !&mut JsValue;
    fn number(n: f64): !&mut JsValue;
    fn intVal(n: i64): !&mut JsValue;
    fn str(s: &[]u8): !&mut JsValue;
    fn symbol(id: u64): !&mut JsValue;
    fn date(ms: f64): !&mut JsValue;
    fn regexp(source: &[]u8, flags: &[]u8, last_index: usize): !&mut JsValue;
    fn errObj(name: &[]u8, msg: &[]u8): !&mut JsValue;
    fn func(id: u64): !&mut JsValue;
    fn array(items: &[]&JsValue): !&mut JsValue;
    fn object(props: &[]JsProp): !&mut JsValue;
    fn objectWithCtor(ctor_id: u64, props: &[]JsProp): !&mut JsValue;
    fn map(entries: &[]JsMapEntry): !&mut JsValue;
    fn set(items: &[]&JsValue): !&mut JsValue;
    fn buffer(bytes: &[]u8): !&mut JsValue;
    fn arrayBuffer(bytes: &[]u8): !&mut JsValue;
    fn dataView(bytes: &[]u8, offset: usize, length: usize): !&mut JsValue;
    fn typedArray(tag: JsTag, bytes: &[]u8): !&mut JsValue;
}

export fn isDeepEqualSimple(a: &JsValue, b: &JsValue): bool;
