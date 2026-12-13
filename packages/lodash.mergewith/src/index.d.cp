// Type definitions for CP

export enum JsTag {
    undefined_tag,
    null_tag,
    bool_tag,
    number_tag,
    string_tag,
    symbol_tag,
    date_tag,
    regexp_tag,
    error_tag,
    func_tag,
    gen_tag,
    array_tag,
    args_tag,
    object_tag,
    map_tag,
    set_tag,
    buffer_tag,
    array_buffer_tag,
    data_view_tag,
    int8_array_tag,
    uint8_array_tag,
    uint8_clamped_array_tag,
    int16_array_tag,
    uint16_array_tag,
    int32_array_tag,
    uint32_array_tag,
    float32_array_tag,
    float64_array_tag
}

export fn getTagString(tag: JsTag): &[]u8;
export fn isTypedArrayTag(tag: JsTag): bool;
export class JsRegExp {
    source: &[]u8,
    flags: &[]u8,
    fn init(source: &[]u8, flags: &[]u8): JsRegExp;
}

export class JsTypedArray {
    tag: JsTag,
    bytes: []u8,
    fn init(tag: JsTag, bytes: []u8): JsTypedArray;
}

export class JsProp {
    key: &[]u8,
    val: &mut JsValue,
    enumerable: bool,
    is_symbol: bool,
    is_inherited: bool,
    fn named(key: &[]u8, val: &mut JsValue): JsProp;
    fn inherited(key: &[]u8, val: &mut JsValue): JsProp;
    fn hidden(key: &[]u8, val: &mut JsValue): JsProp;
}

export class JsObject {
    props: std.ArrayListUnmanaged(JsProp),
    proto_id: u64,
    is_plain: bool,
    is_prototype_obj: bool,
    fn emptyPlain(): JsObject;
    fn withProto(proto_id: u64, is_plain: bool): JsObject;
    fn findProp(key: &[]u8): JsProp?;
    fn findPropMut(_: auto, key: &[]u8): (&mut JsProp)?;
    fn get(key: &[]u8): (&mut JsValue)?;
    fn set(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &mut JsValue): !void;
    fn len(): usize;
}

export class JsArray {
    items: std.ArrayListUnmanaged(*JsValue),
    fn empty(): JsArray;
    fn len(): usize;
    fn get(idx: usize): (&mut JsValue)?;
    fn set(_: auto, alloc: std.mem.Allocator, idx: usize, val: &mut JsValue, undef_val: &mut JsValue): !void;
}

export union JsValue {
    undefined_val: void,
    null_val: void,
    bool_val: bool,
    num_val: f64,
    int_val: i64,
    str_val: &[]u8,
    sym_val: u64,
    date_ms: f64,
    regexp_val: JsRegExp,
    func_id: u64,
    array_val: JsArray,
    args_val: JsArray,
    object_val: JsObject,
    buffer_val: []u8,
    array_buffer_val: []u8,
    typed_array_val: JsTypedArray,
    fn undef(): JsValue;
    fn nullVal(): JsValue;
    fn fromBool(b: bool): JsValue;
    fn fromNum(n: f64): JsValue;
    fn fromInt(n: i64): JsValue;
    fn fromStr(s: &[]u8): JsValue;
    fn fromSym(id: u64): JsValue;
    fn fromDate(ms: f64): JsValue;
    fn fromRegExp(source: &[]u8, flags: &[]u8): JsValue;
    fn fromFunc(id: u64): JsValue;
    fn fromArray(arr: JsArray): JsValue;
    fn fromArgs(arr: JsArray): JsValue;
    fn fromObject(obj: JsObject): JsValue;
    fn fromBuffer(bytes: []u8): JsValue;
    fn fromArrayBuffer(bytes: []u8): JsValue;
    fn fromTypedArray(ta: JsTypedArray): JsValue;
    fn isUndefined(): bool;
    fn isNull(): bool;
    fn asFloat(): f64?;
}

export fn baseGetTag(value: &JsValue): JsTag;
export fn isObject(value: &JsValue): bool;
export fn isObjectLike(value: &JsValue): bool;
export fn isPlainObject(value: &JsValue): bool;
export fn isArray(value: &JsValue): bool;
export fn isBuffer(value: &JsValue): bool;
export fn isFunction(value: &JsValue): bool;
export fn isArguments(value: &JsValue): bool;
export fn isTypedArray(value: &JsValue): bool;
export fn isPrototype(value: &JsValue): bool;
export fn isLength(n: u64): bool;
export fn isArrayLike(value: &JsValue): bool;
export fn isArrayLikeObject(value: &JsValue): bool;
export fn isIndex(key: &[]u8, length: u64): bool;
export fn eq(value: &JsValue, other: &JsValue): bool;
export fn isKeyable(value: &JsValue): bool;
export fn ptrKey(ptr: &JsValue): usize;
export fn identity(val: &mut JsValue): &mut JsValue;
export fn stubFalse(): bool;
export class MergeArena {
    arena: std.heap.ArenaAllocator,
    fn init(child_allocator: std.mem.Allocator): MergeArena;
    fn deinit(_: auto);
    fn allocator(_: auto): std.mem.Allocator;
    fn allocValue(_: auto, val: JsValue): !&mut JsValue;
    fn undef(_: auto): !&mut JsValue;
    fn nullVal(_: auto): !&mut JsValue;
    fn boolean(_: auto, b: bool): !&mut JsValue;
    fn number(_: auto, n: f64): !&mut JsValue;
    fn intVal(_: auto, n: i64): !&mut JsValue;
    fn str(_: auto, s: &[]u8): !&mut JsValue;
    fn func(_: auto, id: u64): !&mut JsValue;
    fn array(_: auto, items: &[]&mut JsValue): !&mut JsValue;
    fn argsObj(_: auto, items: &[]&mut JsValue): !&mut JsValue;
    fn object(_: auto, props: &[]JsProp): !&mut JsValue;
    fn buffer(_: auto, bytes: &[]u8): !&mut JsValue;
    fn typedArray(_: auto, tag: JsTag, bytes: &[]u8): !&mut JsValue;
}

export class PtrAssoc {
    key: usize,
    val: &mut JsValue,
}

export fn ptrAssocIndexOf(entries: &[]PtrAssoc, key: usize): usize?;
export class Hash {
    alloc: std.mem.Allocator,
    map: std.StringHashMapUnmanaged(*JsValue),
    size: usize,
    fn init(alloc: std.mem.Allocator): Hash;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn delete(_: auto, key: &[]u8): bool;
    fn get(key: &[]u8): (&mut JsValue)?;
    fn has(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, val: &mut JsValue): !void;
}

export class ListCache {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(PtrAssoc),
    size: usize,
    fn init(alloc: std.mem.Allocator): ListCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn delete(_: auto, key: usize): bool;
    fn get(key: usize): (&mut JsValue)?;
    fn has(key: usize): bool;
    fn set(_: auto, key: usize, val: &mut JsValue): !void;
}

export class MapCache {
    alloc: std.mem.Allocator,
    ptr_map: std.AutoHashMapUnmanaged(usize, *JsValue),
    str_hash: Hash,
    size: usize,
    fn init(alloc: std.mem.Allocator): MapCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn deletePtr(_: auto, key: usize): bool;
    fn getPtr(key: usize): (&mut JsValue)?;
    fn hasPtr(key: usize): bool;
    fn setPtr(_: auto, key: usize, val: &mut JsValue): !void;
    fn getStr(key: &[]u8): (&mut JsValue)?;
    fn setStr(_: auto, key: &[]u8, val: &mut JsValue): !void;
}

export class Stack {
    alloc: std.mem.Allocator,
    list: ListCache,
    map: MapCache,
    using_map: bool,
    size: usize,
    fn init(alloc: std.mem.Allocator): Stack;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn delete(_: auto, key: &JsValue): bool;
    fn get(key: &JsValue): (&mut JsValue)?;
    fn has(key: &JsValue): bool;
    fn set(_: auto, key: &JsValue, val: &mut JsValue): !void;
}

export fn safeGet(object: &JsValue, key: &[]u8): (&mut JsValue)?;
export fn hasOwnProperty(object: &JsValue, key: &[]u8): bool;
export fn baseAssignValue(alloc: std.mem.Allocator, object: &mut JsValue, key: &[]u8, value: &mut JsValue, undef_val: &mut JsValue): !void;
export fn assignValue(alloc: std.mem.Allocator, object: &mut JsValue, key: &[]u8, value: &mut JsValue, undef_val: &mut JsValue): !void;
export fn assignMergeValue(alloc: std.mem.Allocator, object: &mut JsValue, key: &[]u8, value: &mut JsValue, undef_val: &mut JsValue): !void;
export fn cloneBuffer(alloc: std.mem.Allocator, src: &JsValue, is_deep: bool): !&mut JsValue;
export fn cloneArrayBuffer(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn cloneTypedArray(alloc: std.mem.Allocator, src: &JsValue, is_deep: bool): !&mut JsValue;
export fn copyArray(alloc: std.mem.Allocator, src: &JsValue): !&mut JsValue;
export fn initCloneObject(alloc: std.mem.Allocator, src: &JsValue): !&mut JsValue;
export fn copyObject(alloc: std.mem.Allocator, source: &JsValue, prop_keys: &[]&[]u8, dest: &mut JsValue, undef_val: &mut JsValue): !&mut JsValue;
export fn toPlainObject(alloc: std.mem.Allocator, value: &JsValue, undef_val: &mut JsValue): !&mut JsValue;
export fn arrayLikeKeys(alloc: std.mem.Allocator, value: &JsValue, inherited: bool): ![]&[]u8;
export fn baseKeysIn(alloc: std.mem.Allocator, value: &JsValue): ![]&[]u8;
export fn keysIn(alloc: std.mem.Allocator, value: &JsValue): ![]&[]u8;
export fn arrayLikeLength(value: &JsValue): usize;
export class MergeOptions {
    customizer: MergeCustomizerFn?,
    max_depth: usize,
    fn defaults(): MergeOptions;
    fn withCustomizer(cb: MergeCustomizerFn): MergeOptions;
}

export fn isIterateeCall(value: &JsValue, index: &JsValue, object: &JsValue): bool;
export fn baseMergeDeep(alloc: std.mem.Allocator, object: &mut JsValue, source: &mut JsValue, key: &[]u8, src_index: usize, customizer: MergeCustomizerFn?, stack: &mut Stack, undef_val: &mut JsValue, depth: usize): !void;
export fn baseMerge(alloc: std.mem.Allocator, object: &mut JsValue, source: &mut JsValue, src_index: usize, customizer: MergeCustomizerFn?, stack: &mut Stack, undef_val: &mut JsValue, depth: usize): !void;
export fn mergeWith(alloc: std.mem.Allocator, object: &mut JsValue, source: &mut JsValue, customizer: MergeCustomizerFn?): !&mut JsValue;
export fn mergeWithMany(alloc: std.mem.Allocator, object: &mut JsValue, sources: &[]&mut JsValue, customizer: MergeCustomizerFn?): !&mut JsValue;
export fn merge(alloc: std.mem.Allocator, object: &mut JsValue, source: &mut JsValue): !&mut JsValue;
export fn mergeMany(alloc: std.mem.Allocator, object: &mut JsValue, sources: &[]&mut JsValue): !&mut JsValue;
export fn concatArraysCustomizer(alloc: std.mem.Allocator, obj_value: (&mut JsValue)?, src_value: &mut JsValue, _: &[]u8, _: &mut JsValue, _: &mut JsValue, _: &mut Stack): !(&mut JsValue)?;
export fn replaceArraysCustomizer(alloc: std.mem.Allocator, obj_value: (&mut JsValue)?, src_value: &mut JsValue, _: &[]u8, _: &mut JsValue, _: &mut JsValue, _: &mut Stack): !(&mut JsValue)?;
export fn preserveDestinationCustomizer(_: std.mem.Allocator, obj_value: (&mut JsValue)?, src_value: &mut JsValue, _: &[]u8, _: &mut JsValue, _: &mut JsValue, _: &mut Stack): !(&mut JsValue)?;
export fn sumNumbersCustomizer(alloc: std.mem.Allocator, obj_value: (&mut JsValue)?, src_value: &mut JsValue, _: &[]u8, _: &mut JsValue, _: &mut JsValue, _: &mut Stack): !(&mut JsValue)?;
export fn baseFor(alloc: std.mem.Allocator, object: &JsValue, iteratee: ForPropFn, ctx: &mut anyopaque): !void;
export fn baseForRight(alloc: std.mem.Allocator, object: &JsValue, iteratee: ForPropFn, ctx: &mut anyopaque): !void;
export class ConstantValue {
    value: &mut JsValue,
    fn init(val: &mut JsValue): ConstantValue;
    fn get(): &mut JsValue;
}

export class ShortOutGuard {
    hot_count: usize,
    hot_limit: usize,
    last_called_ms: i64,
    hot_span_ms: i64,
    fn init(): ShortOutGuard;
    fn shouldShortOut(_: auto, now_ms: i64): bool;
}

export fn mergeWithOptions(alloc: std.mem.Allocator, object: &mut JsValue, sources: &[]&mut JsValue, opts: MergeOptions): !&mut JsValue;
export fn mergeImmutable(alloc: std.mem.Allocator, object: &mut JsValue, source: &mut JsValue, customizer: MergeCustomizerFn?): !&mut JsValue;
