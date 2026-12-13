// Type definitions for CP

export class ClampLimitsF64 {
    min: f64?,
    max: f64?,
}

export class ClampLimitsI64 {
    min: i64?,
    max: i64?,
}

export fn add(a: f64, b: f64): f64;
export fn addI64(a: i64, b: i64): i64;
export fn subtract(a: f64, b: f64): f64;
export fn subtractI64(a: i64, b: i64): i64;
export fn multiply(a: f64, b: f64): f64;
export fn multiplyI64(a: i64, b: i64): i64;
export fn divide(a: f64, b: f64): f64;
export fn clamp(value: f64, limits: ClampLimitsF64): f64;
export fn clampI64(value: i64, limits: ClampLimitsI64): i64;
export fn withPrecision(value: f64, precision: i32, mode: u8): f64;
export fn round(value: f64, precision: i32): f64;
export fn ceil(value: f64, precision: i32): f64;
export fn floor(value: f64, precision: i32): f64;
export fn sum(data: &[]f64): f64;
export fn sumI64(data: &[]i64): i64;
export fn sumBy(comptime T: type, data: &[]T, f: (T) => f64): f64;
export fn sumByI64(comptime T: type, data: &[]T, f: (T) => i64): i64;
export fn product(data: &[]f64): f64;
export fn productI64(data: &[]i64): i64;
export fn mean(data: &[]f64): f64?;
export fn meanBy(comptime T: type, data: &[]T, f: (T) => f64): f64?;
export fn median(alloc: std.mem.Allocator, data: &[]f64): !f64?;
export fn range(alloc: std.mem.Allocator, start: i64, end: i64): ![]i64;
export fn rangeStep(alloc: std.mem.Allocator, start: i64, end: i64, step: i64): ![]i64;
export class RemedaRng {
    state: u64,
    fn init(seed: u64): RemedaRng;
    fn nextU64(_: auto): u64;
    fn nextRange(_: auto, min_val: i64, max_val: i64): i64;
}

export fn randomInteger(rng: &mut RemedaRng, min_val: i64, max_val: i64): i64;
export fn randomBigInt(rng: &mut RemedaRng, min_val: i128, max_val: i128): i128;
export fn minBy(comptime T: type, data: &[]T, score: (T) => f64): T?;
export fn maxBy(comptime T: type, data: &[]T, score: (T) => f64): T?;
export fn toLowerCase(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toUpperCase(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn capitalize(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn uncapitalize(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn words(alloc: std.mem.Allocator, s: &[]u8): ![]&[]u8;
export fn toCamelCase(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toKebabCase(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toSnakeCase(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toTitleCase(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn startsWith(s: &[]u8, prefix: &[]u8): bool;
export fn endsWith(s: &[]u8, suffix: &[]u8): bool;
export fn sliceString(s: &[]u8, start_idx: isize, end_idx: isize?): &[]u8;
export fn split(alloc: std.mem.Allocator, s: &[]u8, sep: &[]u8, limit: usize?): ![]&[]u8;
export fn joinStr(alloc: std.mem.Allocator, parts: &[]&[]u8, glue: &[]u8): ![]u8;
export class TruncateOptions {
    omission: &[]u8,
    separator: &[]u8,
}

export fn truncate(alloc: std.mem.Allocator, s: &[]u8, max_len: usize, opts: TruncateOptions): ![]u8;
export fn randomString(alloc: std.mem.Allocator, rng: &mut RemedaRng, len: usize): ![]u8;
export fn stringToPath(alloc: std.mem.Allocator, path: &[]u8): ![]&[]u8;
export fn isEmptyStr(s: &[]u8): bool;
export fn isBlankStr(s: &[]u8): bool;
export fn first(comptime T: type, data: &[]T): T?;
export fn last(comptime T: type, data: &[]T): T?;
export fn only(comptime T: type, data: &[]T): T?;
export fn length(comptime T: type, data: &[]T): usize;
export fn hasAtLeast(comptime T: type, data: &[]T, minimum: usize): bool;
export fn take(alloc: std.mem.Allocator, comptime T: type, data: &[]T, n: usize): ![]T;
export fn takeLast(alloc: std.mem.Allocator, comptime T: type, data: &[]T, n: usize): ![]T;
export fn takeWhile(alloc: std.mem.Allocator, comptime T: type, data: &[]T, pred: (T) => bool): ![]T;
export fn takeLastWhile(alloc: std.mem.Allocator, comptime T: type, data: &[]T, pred: (T) => bool): ![]T;
export fn drop(alloc: std.mem.Allocator, comptime T: type, data: &[]T, n: usize): ![]T;
export fn dropLast(alloc: std.mem.Allocator, comptime T: type, data: &[]T, n: usize): ![]T;
export fn dropWhile(alloc: std.mem.Allocator, comptime T: type, data: &[]T, pred: (T) => bool): ![]T;
export fn dropLastWhile(alloc: std.mem.Allocator, comptime T: type, data: &[]T, pred: (T) => bool): ![]T;
export fn chunk(alloc: std.mem.Allocator, comptime T: type, data: &[]T, size: usize): ![]&[]T;
export fn concat(alloc: std.mem.Allocator, comptime T: type, a: &[]T, b: &[]T): ![]T;
export fn reverse(alloc: std.mem.Allocator, comptime T: type, data: &[]T): ![]T;
export fn splice(alloc: std.mem.Allocator, comptime T: type, data: &[]T, start_idx: usize, delete_count: usize, replacement: &[]T): ![]T;
export class SplitResult {
    left: []T,
    right: []T,
}

export fn splitAt(alloc: std.mem.Allocator, comptime T: type, data: &[]T, index: isize): !SplitResult<T>;
export fn splitWhen(alloc: std.mem.Allocator, comptime T: type, data: &[]T, pred: (T) => bool): !SplitResult<T>;
export fn swapIndices(alloc: std.mem.Allocator, comptime T: type, data: &[]T, i_raw: isize, j_raw: isize): ![]T;
export fn times(alloc: std.mem.Allocator, comptime T: type, count: usize, f: (usize) => T): ![]T;
export class Pair {
    first: A,
    second: B,
}

export fn zip(alloc: std.mem.Allocator, comptime A: type, comptime B: type, a: &[]A, b: &[]B): ![]Pair<A, B>;
export fn zipWith(alloc: std.mem.Allocator, comptime A: type, comptime B: type, comptime R: type, a: &[]A, b: &[]B, f: (A, B) => R): ![]R;
export fn flat(alloc: std.mem.Allocator, comptime T: type, nested: &[]&[]T): ![]T;
export fn flatMap(alloc: std.mem.Allocator, comptime T: type, comptime R: type, data: &[]T, f: (std.mem.Allocator, T) => ![]R): ![]R;
export fn shuffle(alloc: std.mem.Allocator, comptime T: type, rng: &mut RemedaRng, data: &[]T): ![]T;
export fn sample(alloc: std.mem.Allocator, comptime T: type, rng: &mut RemedaRng, data: &[]T, count: usize): ![]T;
export fn filter(alloc: std.mem.Allocator, comptime T: type, data: &[]T, pred: (T) => bool): ![]T;
export fn filterIndexed(alloc: std.mem.Allocator, comptime T: type, data: &[]T, pred: (T, usize) => bool): ![]T;
export fn map(alloc: std.mem.Allocator, comptime T: type, comptime R: type, data: &[]T, f: (T) => R): ![]R;
export fn mapIndexed(alloc: std.mem.Allocator, comptime T: type, comptime R: type, data: &[]T, f: (T, usize) => R): ![]R;
export fn mapWithFeedback(alloc: std.mem.Allocator, comptime T: type, comptime Acc: type, data: &[]T, f: (Acc, T) => Acc, initial: Acc): ![]Acc;
export fn reduce(comptime T: type, comptime Acc: type, data: &[]T, f: (Acc, T) => Acc, initial: Acc): Acc;
export fn forEach(comptime T: type, data: &[]T, f: (T) => void);
export fn find(comptime T: type, data: &[]T, pred: (T) => bool): T?;
export fn findIndex(comptime T: type, data: &[]T, pred: (T) => bool): isize;
export fn findLast(comptime T: type, data: &[]T, pred: (T) => bool): T?;
export fn findLastIndex(comptime T: type, data: &[]T, pred: (T) => bool): isize;
export class PartitionResult {
    matched: []T,
    rest: []T,
}

export fn partition(alloc: std.mem.Allocator, comptime T: type, data: &[]T, pred: (T) => bool): !PartitionResult<T>;
export fn isIncludedIn(comptime T: type, value: T, container: &[]T): bool;
export fn isIncludedInStr(value: &[]u8, container: &[]&[]u8): bool;
export fn unique(alloc: std.mem.Allocator, comptime T: type, data: &[]T): ![]T;
export fn uniqueStr(alloc: std.mem.Allocator, data: &[]&[]u8): ![]&[]u8;
export fn uniqueBy(alloc: std.mem.Allocator, comptime T: type, comptime K: type, data: &[]T, key_fn: (T) => K): ![]T;
export fn uniqueWith(alloc: std.mem.Allocator, comptime T: type, data: &[]T, eq_fn: (T, T) => bool): ![]T;
export fn difference(alloc: std.mem.Allocator, comptime T: type, data: &[]T, other: &[]T): ![]T;
export fn differenceWith(alloc: std.mem.Allocator, comptime T: type, comptime U: type, data: &[]T, other: &[]U, eq_fn: (T, U) => bool): ![]T;
export fn intersection(alloc: std.mem.Allocator, comptime T: type, data: &[]T, other: &[]T): ![]T;
export fn intersectionWith(alloc: std.mem.Allocator, comptime T: type, comptime U: type, data: &[]T, other: &[]U, eq_fn: (T, U) => bool): ![]T;
export fn countBy(comptime T: type, data: &[]T, pred: (T) => bool): usize;
export class GroupEntry {
    key: &[]u8,
    items: []T,
}

export fn groupBy(alloc: std.mem.Allocator, comptime T: type, data: &[]T, key_fn: (T) => &[]u8): ![]GroupEntry<T>;
export class IndexEntry {
    key: &[]u8,
    value: T,
}

export fn indexBy(alloc: std.mem.Allocator, comptime T: type, data: &[]T, key_fn: (T) => &[]u8): ![]IndexEntry<T>;
export fn pullObject(alloc: std.mem.Allocator, comptime T: type, comptime V: type, data: &[]T, key_fn: (T) => &[]u8, val_fn: (T) => V): ![]IndexEntry<V>;
export enum SortDirection {
    asc,
    desc
}

export fn sort(alloc: std.mem.Allocator, comptime T: type, data: &[]T, cmp: (T, T) => i32): ![]T;
export fn sortByScore(alloc: std.mem.Allocator, comptime T: type, data: &[]T, score: (T) => f64, dir: SortDirection): ![]T;
export fn binarySearchCutoffIndex(comptime T: type, data: &[]T, pred: (T) => bool): usize;
export fn sortedIndex(comptime T: type, data: &[]T, item: T): usize;
export fn sortedLastIndex(comptime T: type, data: &[]T, item: T): usize;
export fn sortedIndexBy(comptime T: type, data: &[]T, item: T, score: (T) => f64): usize;
export fn sortedLastIndexBy(comptime T: type, data: &[]T, item: T, score: (T) => f64): usize;
export fn sortedIndexWith(comptime T: type, data: &[]T, is_less: (T) => bool): usize;
export fn firstBy(comptime T: type, data: &[]T, score: (T) => f64, dir: SortDirection): T?;
export fn takeFirstBy(alloc: std.mem.Allocator, comptime T: type, data: &[]T, n: usize, score: (T) => f64, dir: SortDirection): ![]T;
export fn dropFirstBy(alloc: std.mem.Allocator, comptime T: type, data: &[]T, n: usize, score: (T) => f64, dir: SortDirection): ![]T;
export fn nthBy(alloc: std.mem.Allocator, comptime T: type, data: &[]T, index: isize, score: (T) => f64, dir: SortDirection): !T?;
export fn rankBy(comptime T: type, data: &[]T, item: T, score: (T) => f64, dir: SortDirection): usize;
export class ScoredItem {
    index: usize,
    score: f64,
}

export class BinaryMinHeap {
    alloc: std.mem.Allocator,
    items: std.ArrayList(ScoredItem),
    fn init(alloc: std.mem.Allocator): BinaryMinHeap;
    fn len(): usize;
    fn peek(): ScoredItem?;
    fn push(_: auto, item: ScoredItem): !void;
    fn pop(_: auto): ScoredItem?;
}

export enum ValueTag {
    null_val,
    bool_val,
    int_val,
    float_val,
    str_val,
    arr_val,
    obj_val
}

export class ObjectEntry {
    key: &[]u8,
    value: RemedaValue,
}

export class RemedaValue {
    tag: ValueTag,
    bool_v: bool,
    int_v: i64,
    float_v: f64,
    str_v: &[]u8,
    arr_v: &[]RemedaValue,
    obj_v: &[]ObjectEntry,
    fn nil(): RemedaValue;
    fn fromBool(v: bool): RemedaValue;
    fn fromInt(v: i64): RemedaValue;
    fn fromFloat(v: f64): RemedaValue;
    fn fromStr(v: &[]u8): RemedaValue;
    fn fromArr(v: &[]RemedaValue): RemedaValue;
    fn fromObj(v: &[]ObjectEntry): RemedaValue;
}

export fn keys(alloc: std.mem.Allocator, entries_slice: &[]ObjectEntry): ![]&[]u8;
export fn values(alloc: std.mem.Allocator, entries_slice: &[]ObjectEntry): ![]RemedaValue;
export fn entries(alloc: std.mem.Allocator, entries_slice: &[]ObjectEntry): ![]ObjectEntry;
export fn fromEntries(alloc: std.mem.Allocator, pairs: &[]ObjectEntry): ![]ObjectEntry;
export fn fromKeys(alloc: std.mem.Allocator, key_list: &[]&[]u8, mapper: (&[]u8) => RemedaValue): ![]ObjectEntry;
export fn prop(obj: &[]ObjectEntry, key: &[]u8): RemedaValue?;
export fn hasProp(obj: &[]ObjectEntry, key: &[]u8): bool;
export fn objOf(alloc: std.mem.Allocator, key: &[]u8, val: RemedaValue): ![]ObjectEntry;
export fn addProp(alloc: std.mem.Allocator, obj: &[]ObjectEntry, key: &[]u8, val: RemedaValue): ![]ObjectEntry;
export fn setProp(alloc: std.mem.Allocator, obj: &[]ObjectEntry, key: &[]u8, val: RemedaValue): ![]ObjectEntry;
export fn pick(alloc: std.mem.Allocator, obj: &[]ObjectEntry, keep_keys: &[]&[]u8): ![]ObjectEntry;
export fn pickBy(alloc: std.mem.Allocator, obj: &[]ObjectEntry, pred: (RemedaValue, &[]u8) => bool): ![]ObjectEntry;
export fn omit(alloc: std.mem.Allocator, obj: &[]ObjectEntry, drop_keys: &[]&[]u8): ![]ObjectEntry;
export fn omitBy(alloc: std.mem.Allocator, obj: &[]ObjectEntry, pred: (RemedaValue, &[]u8) => bool): ![]ObjectEntry;
export fn merge(alloc: std.mem.Allocator, dest: &[]ObjectEntry, source: &[]ObjectEntry): ![]ObjectEntry;
export fn mergeAll(alloc: std.mem.Allocator, objects: &[]&[]ObjectEntry): ![]ObjectEntry;
export fn mergeDeep(alloc: std.mem.Allocator, dest: &[]ObjectEntry, source: &[]ObjectEntry): ![]ObjectEntry;
export fn invert(alloc: std.mem.Allocator, obj: &[]ObjectEntry): ![]ObjectEntry;
export fn mapKeys(alloc: std.mem.Allocator, obj: &[]ObjectEntry, key_fn: (std.mem.Allocator, &[]u8) => ![]u8): ![]ObjectEntry;
export fn mapValues(alloc: std.mem.Allocator, obj: &[]ObjectEntry, val_fn: (RemedaValue, &[]u8) => RemedaValue): ![]ObjectEntry;
export fn swapProps(alloc: std.mem.Allocator, obj: &[]ObjectEntry, k1: &[]u8, k2: &[]u8): ![]ObjectEntry;
export fn pathOr(alloc: std.mem.Allocator, root: RemedaValue, path: &[]u8, default_val: RemedaValue): !RemedaValue;
export fn setPath(alloc: std.mem.Allocator, obj: &[]ObjectEntry, segs: &[]&[]u8, new_val: RemedaValue): ![]ObjectEntry;
export fn cloneValue(alloc: std.mem.Allocator, v: RemedaValue): !RemedaValue;
export fn isStrictEqual(a: RemedaValue, b: RemedaValue): bool;
export fn isShallowEqual(a: RemedaValue, b: RemedaValue): bool;
export fn isDeepEqual(a: RemedaValue, b: RemedaValue): bool;
export fn hasSubObject(obj: &[]ObjectEntry, sub: &[]ObjectEntry): bool;
export fn forEachObj(obj: &[]ObjectEntry, f: (RemedaValue, &[]u8) => void);
export fn identity(comptime T: type, x: T): T;
export fn doNothing();
export fn defaultTo(comptime T: type, val: T?, fallback: T): T;
export fn tap(comptime T: type, val: T, side_effect: (T) => void): T;
export fn when(comptime T: type, val: T, pred: (T) => bool, on_true: (T) => T): T;
export fn allPass(comptime T: type, val: T, preds: &[](T) => bool): bool;
export fn anyPass(comptime T: type, val: T, preds: &[](T) => bool): bool;
export fn isDefined(comptime T: type, val: T?): bool;
export fn isNullish(val: RemedaValue): bool;
export fn isNonNullish(val: RemedaValue): bool;
export fn isBoolean(val: RemedaValue): bool;
export fn isNumber(val: RemedaValue): bool;
export fn isString(val: RemedaValue): bool;
export fn isArray(val: RemedaValue): bool;
export fn isPlainObject(val: RemedaValue): bool;
export fn isObjectType(val: RemedaValue): bool;
export fn isTruthy(val: RemedaValue): bool;
export fn isEmpty(val: RemedaValue): bool;
export fn isEmptyish(val: RemedaValue): bool;
export class OnceCell {
    called: bool,
    cached: T,
    fn call(_: auto, producer: () => T): T;
    fn reset(_: auto);
}

export class DebounceTiming {
    wait_ms: u64,
    max_wait_ms: u64?,
    leading: bool,
    trailing: bool,
}

export class FunnelController {
    timing: DebounceTiming,
    has_pending: bool,
    first_call_ms: u64,
    last_call_ms: u64,
    last_invoke_ms: u64,
    invoke_count: u64,
    fn init(timing: DebounceTiming): FunnelController;
    fn call(_: auto, now_ms: u64): bool;
    fn tick(_: auto, now_ms: u64): bool;
    fn flush(_: auto, now_ms: u64): bool;
    fn cancel(_: auto);
    fn isPending(): bool;
}

export class LazyResult {
    done: bool,
    has_next: bool,
    next: T,
}

export fn lazySkip(comptime T: type): LazyResult<T>;
export fn lazyNext(comptime T: type, val: T): LazyResult<T>;
export fn lazyDone(comptime T: type): LazyResult<T>;
export fn lazyDoneWith(comptime T: type, val: T): LazyResult<T>;
export fn pipe2(comptime A: type, comptime B: type, comptime C: type, x: A, f1: (A) => B, f2: (B) => C): C;
export fn pipe3(comptime A: type, comptime B: type, comptime C: type, comptime D: type, x: A, f1: (A) => B, f2: (B) => C, f3: (C) => D): D;
export fn pipe4(comptime A: type, comptime B: type, comptime C: type, comptime D: type, comptime E: type, x: A, f1: (A) => B, f2: (B) => C, f3: (C) => D, f4: (D) => E): E;
export fn pipe5(comptime A: type, comptime B: type, comptime C: type, comptime D: type, comptime E: type, comptime F: type, x: A, f1: (A) => B, f2: (B) => C, f3: (C) => D, f4: (D) => E, f5: (E) => F): F;
export fn pipe6(comptime A: type, comptime B: type, comptime C: type, comptime D: type, comptime E: type, comptime F: type, comptime G: type, x: A, f1: (A) => B, f2: (B) => C, f3: (C) => D, f4: (D) => E, f5: (E) => F, f6: (F) => G): G;
export class CondCase {
    pred: (T) => bool,
    transform: (T) => R,
}

export fn conditional(comptime T: type, comptime R: type, x: T, cases: &[]CondCase<T, R>, default_fn: (T) => R): R;
export enum LazyOpKind {
    filter_op,
    map_op,
    drop_op,
    take_op,
    take_while_op,
    drop_while_op,
    unique_op
}

export class LazyOpI64 {
    kind: LazyOpKind,
    pred: ((i64) => bool)?,
    mapper: ((i64) => i64)?,
    count: usize,
}

export class LazyPipelineI64 {
    alloc: std.mem.Allocator,
    ops: std.ArrayList(LazyOpI64),
    fn init(alloc: std.mem.Allocator): LazyPipelineI64;
    fn filter(_: auto, pred: (i64) => bool): !void;
    fn map(_: auto, mapper: (i64) => i64): !void;
    fn drop(_: auto, n: usize): !void;
    fn take(_: auto, n: usize): !void;
    fn takeWhile(_: auto, pred: (i64) => bool): !void;
    fn dropWhile(_: auto, pred: (i64) => bool): !void;
    fn unique(_: auto): !void;
    fn run(input: &[]i64): ![]i64;
}

export fn runPipelineSum(pipe: LazyPipelineI64, input: &[]i64): !i64;
export class EvolveRule {
    key: &[]u8,
    transform: (RemedaValue) => RemedaValue,
}

export fn evolve(alloc: std.mem.Allocator, obj: &[]ObjectEntry, rules: &[]EvolveRule): ![]ObjectEntry;
export fn mapToObj(alloc: std.mem.Allocator, comptime T: type, data: &[]T, mapper: (T) => ObjectEntry): ![]ObjectEntry;
export class PropGroup {
    key: &[]u8,
    items: []&[]ObjectEntry,
}

export fn groupByProp(alloc: std.mem.Allocator, objs: &[]&[]ObjectEntry, prop_name: &[]u8): ![]PropGroup;
export class OrderRule {
    score: (T) => f64,
    dir: SortDirection,
}

export fn sortByRules(alloc: std.mem.Allocator, comptime T: type, data: &[]T, rules: &[]OrderRule<T>): ![]T;
export fn zipObj(alloc: std.mem.Allocator, key_list: &[]&[]u8, val_list: &[]RemedaValue): ![]ObjectEntry;
export fn intersperse(alloc: std.mem.Allocator, comptime T: type, data: &[]T, separator: T): ![]T;
export fn slidingWindow(alloc: std.mem.Allocator, comptime T: type, data: &[]T, size: usize): ![]&[]T;
export fn transpose(alloc: std.mem.Allocator, comptime T: type, matrix: &[]&[]T): ![][]T;
export class FrequencyEntry {
    key: &[]u8,
    count: usize,
}

export fn frequencies(alloc: std.mem.Allocator, data: &[]&[]u8): ![]FrequencyEntry;
export fn symmetricDifference(alloc: std.mem.Allocator, comptime T: type, a: &[]T, b: &[]T): ![]T;
export fn unionUnique(alloc: std.mem.Allocator, comptime T: type, a: &[]T, b: &[]T): ![]T;
export fn differenceBy(alloc: std.mem.Allocator, comptime T: type, comptime K: type, data: &[]T, other: &[]T, key_fn: (T) => K): ![]T;
export fn intersectionBy(alloc: std.mem.Allocator, comptime T: type, comptime K: type, data: &[]T, other: &[]T, key_fn: (T) => K): ![]T;
export fn groupConsecutive(alloc: std.mem.Allocator, comptime T: type, data: &[]T): ![]&[]T;
export fn compact(alloc: std.mem.Allocator, comptime T: type, data: &[]T?): ![]T;
export fn flattenDeep(alloc: std.mem.Allocator, items: &[]RemedaValue, max_depth: usize): ![]RemedaValue;
export fn isShallowEqualSlice(comptime T: type, a: &[]T, b: &[]T): bool;
export fn clampUsize(value: usize, min_val: usize, max_val: usize): usize;
export fn rangeF64(alloc: std.mem.Allocator, start: f64, end: f64, step: f64): ![]f64;
export class BoundBinary {
    func: (A, B) => R,
    first_arg: A,
    fn call(second_arg: B): R;
}

export fn partialBind(comptime A: type, comptime B: type, comptime R: type, func: (A, B) => R, first_arg: A): BoundBinary<A, B, R>;
export class BoundLastBinary {
    func: (A, B) => R,
    last_arg: B,
    fn call(first_arg: A): R;
}

export fn partialLastBind(comptime A: type, comptime B: type, comptime R: type, func: (A, B) => R, last_arg: B): BoundLastBinary<A, B, R>;
export class ConstantFn {
    val: T,
    fn call(): T;
}

export fn constant(comptime T: type, val: T): ConstantFn<T>;
export class LazyOpF64 {
    kind: LazyOpKind,
    pred: ((f64) => bool)?,
    mapper: ((f64) => f64)?,
    count: usize,
}

export class LazyPipelineF64 {
    alloc: std.mem.Allocator,
    ops: std.ArrayList(LazyOpF64),
    fn init(alloc: std.mem.Allocator): LazyPipelineF64;
    fn filter(_: auto, pred: (f64) => bool): !void;
    fn map(_: auto, mapper: (f64) => f64): !void;
    fn drop(_: auto, n: usize): !void;
    fn take(_: auto, n: usize): !void;
    fn run(input: &[]f64): ![]f64;
}

