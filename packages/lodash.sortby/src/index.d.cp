// Type definitions for CP

export enum JsTag {
    undefined_tag,
    null_tag,
    args_tag,
    array_tag,
    bool_tag,
    date_tag,
    error_tag,
    func_tag,
    map_tag,
    number_tag,
    object_tag,
    regexp_tag,
    set_tag,
    string_tag,
    symbol_tag,
    array_buffer_tag,
    data_view_tag,
    float32_tag,
    float64_tag,
    int8_tag,
    int16_tag,
    int32_tag,
    uint8_tag,
    uint8_clamped_tag,
    uint16_tag,
    uint32_tag
}

export fn getTagString(tag: JsTag): &[]u8;
export fn isTypedArrayTag(tag: JsTag): bool;
export class JsRegExp {
    source: &[]u8,
    flags: &[]u8,
    global: bool,
    ignore_case: bool,
    multiline: bool,
    fn init(source: &[]u8, flags: &[]u8): JsRegExp;
    fn eql(other: JsRegExp): bool;
}

export class JsErrorObj {
    name: &[]u8,
    msg: &[]u8,
    fn init(name: &[]u8, msg: &[]u8): JsErrorObj;
    fn eql(other: JsErrorObj): bool;
}

export class JsTypedArray {
    tag: JsTag,
    bytes: &[]u8,
    byte_offset: usize,
    byte_length: usize,
    fn init(tag: JsTag, bytes: &[]u8): JsTypedArray;
    fn view(tag: JsTag, bytes: &[]u8, offset: usize, length: usize): JsTypedArray;
    fn activeSlice(): &[]u8;
    fn eql(other: JsTypedArray): bool;
}

export class JsProp {
    key: &[]u8,
    val: &JsValue,
    is_symbol: bool,
    symbol_id: u64,
    enumerable: bool,
    fn named(key: &[]u8, val: &JsValue): JsProp;
    fn sym(symbol_id: u64, val: &JsValue): JsProp;
    fn hidden(key: &[]u8, val: &JsValue): JsProp;
    fn sameKey(other: JsProp): bool;
}

export class JsMapEntry {
    key: &JsValue,
    val: &JsValue,
}

export class JsObject {
    id: u64,
    ctor_id: u64,
    is_plain: bool,
    is_proto: bool,
    props: &[]JsProp,
    fn plain(props: &[]JsProp): JsObject;
    fn withCtor(ctor_id: u64, props: &[]JsProp): JsObject;
    fn findProp(key: &[]u8): JsProp?;
    fn findSymbol(symbol_id: u64): JsProp?;
    fn enumerableCount(): usize;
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
    err_val: JsErrorObj,
    func_id: u64,
    array_val: &[]&JsValue,
    args_val: &[]&JsValue,
    object_val: JsObject,
    map_val: &[]JsMapEntry,
    set_val: &[]&JsValue,
    buffer_val: &[]u8,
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
    fn fromErr(name: &[]u8, msg: &[]u8): JsValue;
    fn fromFunc(id: u64): JsValue;
    fn fromArray(items: &[]&JsValue): JsValue;
    fn fromArgs(items: &[]&JsValue): JsValue;
    fn fromObject(obj: JsObject): JsValue;
    fn fromMap(entries: &[]JsMapEntry): JsValue;
    fn fromSet(items: &[]&JsValue): JsValue;
    fn fromBuffer(bytes: &[]u8): JsValue;
    fn fromTypedArray(ta: JsTypedArray): JsValue;
    fn asFloat(): f64?;
    fn isNaN(): bool;
    fn isUndefined(): bool;
    fn isNull(): bool;
}

export fn baseGetTag(value: &JsValue): JsTag;
export fn isObject(value: &JsValue): bool;
export fn isObjectLike(value: &JsValue): bool;
export fn isFunction(value: &JsValue): bool;
export fn isArguments(value: &JsValue): bool;
export fn isSymbol(value: &JsValue): bool;
export fn isTypedArray(value: &JsValue): bool;
export fn isPrototype(value: &JsValue): bool;
export fn isLength(value: u64): bool;
export fn isArrayLike(value: &JsValue): bool;
export fn isArrayLikeObject(value: &JsValue): bool;
export fn isIndex(key: &[]u8, max_len: usize): bool;
export fn eq(value: &JsValue, other: &JsValue): bool;
export fn isStrictComparable(value: &JsValue): bool;
export fn isKeyable(value: &JsValue): bool;
export fn ptrKey(p: &JsValue): usize;
export fn identity(value: &JsValue): &JsValue;
export class PtrAssoc {
    key: usize,
    val: usize,
}

export class ValAssoc {
    key: &JsValue,
    val: &JsValue,
}

export fn ptrAssocIndexOf(entries: &[]PtrAssoc, key: usize): isize;
export fn assocIndexOf(entries: &[]ValAssoc, key: &JsValue): isize;
export fn hashPrimitive(value: &JsValue): u64;
export class Hash {
    alloc: std.mem.Allocator,
    data: std.StringHashMapUnmanaged(*const JsValue),
    size: usize,
    fn init(alloc: std.mem.Allocator): Hash;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn get(key: &[]u8): (&JsValue)?;
    fn has(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: &JsValue): !void;
    fn delete(_: auto, key: &[]u8): bool;
}

export class ListCache {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ValAssoc),
    size: usize,
    fn init(alloc: std.mem.Allocator): ListCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn get(key: &JsValue): (&JsValue)?;
    fn has(key: &JsValue): bool;
    fn set(_: auto, key: &JsValue, value: &JsValue): !void;
    fn delete(_: auto, key: &JsValue): bool;
}

export class MapCache {
    alloc: std.mem.Allocator,
    string_data: Hash,
    hash_data: std.AutoHashMapUnmanaged(u64, *const JsValue),
    map_data: std.AutoHashMapUnmanaged(usize, *const JsValue),
    size: usize,
    fn init(alloc: std.mem.Allocator): MapCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn get(key: &JsValue): (&JsValue)?;
    fn has(key: &JsValue): bool;
    fn set(_: auto, key: &JsValue, value: &JsValue): !void;
    fn delete(_: auto, key: &JsValue): bool;
}

export class SetCache {
    alloc: std.mem.Allocator,
    data: MapCache,
    fn init(alloc: std.mem.Allocator): SetCache;
    fn deinit(_: auto);
    fn add(_: auto, value: &JsValue): !void;
    fn has(value: &JsValue): bool;
}

export class IndexSetCache {
    alloc: std.mem.Allocator,
    set: std.AutoHashMapUnmanaged(usize, bool),
    fn init(alloc: std.mem.Allocator): IndexSetCache;
    fn deinit(_: auto);
    fn add(_: auto, index: usize): !void;
    fn has(index: usize): bool;
}

export class Stack {
    alloc: std.mem.Allocator,
    use_map: bool,
    list: std.ArrayListUnmanaged(PtrAssoc),
    map: std.AutoHashMapUnmanaged(usize, usize),
    size: usize,
    fn init(alloc: std.mem.Allocator): Stack;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn get(key: &JsValue): usize?;
    fn has(key: &JsValue): bool;
    fn set(_: auto, key: &JsValue, value: &JsValue): !void;
    fn delete(_: auto, key: &JsValue): bool;
    fn upgradeToMap(_: auto): !void;
}

export class PathMemoCache {
    alloc: std.mem.Allocator,
    entries: std.StringHashMapUnmanaged([][]const u8),
    fn init(alloc: std.mem.Allocator): PathMemoCache;
    fn deinit(_: auto);
    fn get(key: &[]u8): ([]&[]u8)?;
    fn put(_: auto, key: &[]u8, val: []&[]u8): !void;
}

export class MatchItem {
    key: &[]u8,
    val: &JsValue,
    strict_comparable: bool,
}

export fn getMatchData(alloc: std.mem.Allocator, obj: JsObject): ![]MatchItem;
export fn matchesStrictComparable(obj: &JsValue, key: &[]u8, src_val: &JsValue): bool;
export fn baseIsEqual(alloc: std.mem.Allocator, value: &JsValue, other: &JsValue, bitmask: u8, stack: &mut Stack): !bool;
export fn baseIsEqualDeep(alloc: std.mem.Allocator, object: &JsValue, other: &JsValue, bitmask: u8, stack: &mut Stack): !bool;
export fn equalArrays(alloc: std.mem.Allocator, arr_val: &JsValue, oth_val: &JsValue, bitmask: u8, stack: &mut Stack): !bool;
export fn equalByTag(alloc: std.mem.Allocator, object: &JsValue, other: &JsValue, tag: JsTag, bitmask: u8, stack: &mut Stack): !bool;
export fn equalObjects(alloc: std.mem.Allocator, obj_val: &JsValue, oth_val: &JsValue, bitmask: u8, stack: &mut Stack): !bool;
export fn baseIsMatch(alloc: std.mem.Allocator, object: &JsValue, match_data: &[]MatchItem): !bool;
export fn matchesObject(alloc: std.mem.Allocator, object: &JsValue, source: &JsValue): !bool;
export fn baseToString(alloc: std.mem.Allocator, value: &JsValue): ![]u8;
export fn toString(alloc: std.mem.Allocator, value: &JsValue): ![]u8;
export fn toKey(alloc: std.mem.Allocator, value: &JsValue): ![]u8;
export fn isKey(path: &[]u8, object: (&JsValue)?): bool;
export fn stringToPath(alloc: std.mem.Allocator, path: &[]u8): ![]&[]u8;
export fn castPath(alloc: std.mem.Allocator, path: &[]u8, object: (&JsValue)?): ![]&[]u8;
export fn getSingleProp(value: &JsValue, seg: &[]u8, length_buf: &mut JsValue): (&JsValue)?;
export fn baseGet(alloc: std.mem.Allocator, object: &JsValue, path: &[]u8, length_buf: &mut JsValue): !(&JsValue)?;
export fn get(alloc: std.mem.Allocator, object: &JsValue, path: &[]u8, default_val: &JsValue, length_buf: &mut JsValue): !&JsValue;
export fn baseHasIn(object: &JsValue, key: &[]u8): bool;
export fn hasPath(alloc: std.mem.Allocator, object: &JsValue, path: &[]u8, has_func: HasKeyFn): !bool;
export fn hasIn(alloc: std.mem.Allocator, object: &JsValue, path: &[]u8): !bool;
export fn arraySome(items: &[]&JsValue, predicate: ValuePredicateFn): bool;
export fn arrayPush(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(*const JsValue), values: &[]&JsValue): !void;
export fn isFlattenable(value: &JsValue): bool;
export fn baseFlatten(alloc: std.mem.Allocator, items: &[]&JsValue, depth: usize, is_strict: bool, result: &mut std.ArrayListUnmanaged(*const JsValue)): !void;
export fn isIterateeCall(alloc: std.mem.Allocator, value: &JsValue, index: &JsValue, object: &JsValue): !bool;
export fn arrayLikeKeys(alloc: std.mem.Allocator, value: &JsValue): ![]&[]u8;
export fn baseKeys(alloc: std.mem.Allocator, value: &JsValue): ![]&[]u8;
export fn keys(alloc: std.mem.Allocator, value: &JsValue): ![]&[]u8;
export fn baseForOwn(object: &JsValue, cb: EachCallbackFn, ctx: &mut anyopaque);
export fn baseForOwnRight(object: &JsValue, cb: EachCallbackFn, ctx: &mut anyopaque);
export fn baseEach(collection: &JsValue, cb: EachCallbackFn, ctx: &mut anyopaque);
export fn matchesProperty(alloc: std.mem.Allocator, object: &JsValue, path: &[]u8, src_val: &JsValue): !bool;
export class MatchesPropSpec {
    path: &[]u8,
    val: &JsValue,
}

export union SortIteratee {
    identity: void,
    func: SortKeyFn,
    property: &[]u8,
    matches_property: MatchesPropSpec,
    matches: &JsValue,
    fn id(): SortIteratee;
    fn fromFn(f: SortKeyFn): SortIteratee;
    fn fromProp(path: &[]u8): SortIteratee;
    fn fromMatchesProp(path: &[]u8, val: &JsValue): SortIteratee;
    fn fromMatches(src: &JsValue): SortIteratee;
}

export fn evalSortIteratee(alloc: std.mem.Allocator, iter: SortIteratee, item: &JsValue): !JsValue;
export enum SortOrder {
    asc,
    desc
}

export class SortEntry {
    criteria: []JsValue,
    index: usize,
    value: &JsValue,
}

export class SortResult {
    alloc: std.mem.Allocator,
    items: []&JsValue,
    fn empty(alloc: std.mem.Allocator): SortResult;
    fn deinit(_: auto);
    fn len(): usize;
    fn get(idx: usize): (&JsValue)?;
    fn slice(): &[]&JsValue;
}

export fn compareAscending(value: &JsValue, other: &JsValue): i32;
export fn compareMultiple(object: &SortEntry, other: &SortEntry, orders: &[]SortOrder): i32;
export fn baseSortBy(alloc: std.mem.Allocator, entries: []SortEntry, orders: &[]SortOrder): !SortResult;
export fn collectValues(alloc: std.mem.Allocator, collection: &JsValue): ![]&JsValue;
export fn baseOrderBy(alloc: std.mem.Allocator, collection: &JsValue, iteratees: &[]SortIteratee, orders: &[]SortOrder): !SortResult;
export fn sortBy(alloc: std.mem.Allocator, collection: &JsValue, iteratees: &[]SortIteratee): !SortResult;
export fn orderBy(alloc: std.mem.Allocator, collection: &JsValue, iteratees: &[]SortIteratee, orders: &[]SortOrder): !SortResult;
export fn sortByIdentity(alloc: std.mem.Allocator, collection: &JsValue): !SortResult;
export fn sortByFn(alloc: std.mem.Allocator, collection: &JsValue, f: SortKeyFn): !SortResult;
export fn sortByProp(alloc: std.mem.Allocator, collection: &JsValue, path: &[]u8): !SortResult;
export fn sortByProps(alloc: std.mem.Allocator, collection: &JsValue, paths: &[]&[]u8): !SortResult;
export fn sortByMatches(alloc: std.mem.Allocator, collection: &JsValue, source: &JsValue): !SortResult;
export fn sortByMatchesProperty(alloc: std.mem.Allocator, collection: &JsValue, path: &[]u8, src_val: &JsValue): !SortResult;
export fn baseTimes(alloc: std.mem.Allocator, n: usize, f: TimesCallbackFn): ![]JsValue;
export class SortArena {
    arena: std.heap.ArenaAllocator,
    fn init(child_allocator: std.mem.Allocator): SortArena;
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

