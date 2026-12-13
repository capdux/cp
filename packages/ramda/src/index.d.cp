// Type definitions for CP

export enum ValueKind {
    Nil,
    Bool,
    Int,
    Float,
    Str,
    List,
    Obj,
    Reduced,
    Placeholder
}

export class ObjEntry {
    key: &[]u8,
    value: RValue,
}

export enum PathSegKind {
    Key,
    Index
}

export class PathSegment {
    kind: PathSegKind,
    key: &[]u8,
    index: i64,
    fn fromKey(k: &[]u8): PathSegment;
    fn fromIndex(idx: i64): PathSegment;
}

export class RValue {
    tag: ValueKind,
    bool_v: bool,
    int_v: i64,
    float_v: f64,
    str_v: &[]u8,
    list_v: &[]RValue,
    obj_v: &[]ObjEntry,
    inner_v: (&RValue)?,
    fn nil(): RValue;
    fn placeholder(): RValue;
    fn fromBool(v: bool): RValue;
    fn fromInt(v: i64): RValue;
    fn fromFloat(v: f64): RValue;
    fn fromStr(v: &[]u8): RValue;
    fn fromList(v: &[]RValue): RValue;
    fn fromObj(v: &[]ObjEntry): RValue;
    fn makeReduced(alloc: std.mem.Allocator, val: RValue): !RValue;
    fn isNilVal(): bool;
    fn isPlaceholderVal(): bool;
    fn isReducedVal(): bool;
    fn isBool(): bool;
    fn isInt(): bool;
    fn isFloat(): bool;
    fn isNumber(): bool;
    fn isStr(): bool;
    fn isList(): bool;
    fn isObj(): bool;
    fn asNumber(): f64?;
    fn asInt(): i64?;
    fn asBool(): bool;
    fn asStr(): (&[]u8)?;
    fn asList(): (&[]RValue)?;
    fn asObj(): (&[]ObjEntry)?;
    fn unwrapReduced(): RValue;
}

export fn isPlaceholder(v: RValue): bool;
export fn reduced(alloc: std.mem.Allocator, v: RValue): !RValue;
export fn isReduced(v: RValue): bool;
export fn unreduced(v: RValue): RValue;
export fn typeOf(v: RValue): &[]u8;
export fn typeName(v: RValue): &[]u8;
export fn is(expected: ValueKind, v: RValue): bool;
export fn isType(expected_name: &[]u8, v: RValue): bool;
export fn isNil(v: RValue): bool;
export fn isNotNil(v: RValue): bool;
export fn isEmpty(v: RValue): bool;
export fn isNotEmpty(v: RValue): bool;
export fn empty(v: RValue): RValue;
export fn defaultTo(d: RValue, v: RValue): RValue;
export fn defaultToOpt(comptime T: type, fallback: T, v: T?): T;
export fn defaultToF64(fallback: f64, v: f64?): f64;
export fn identicalF64(a: f64, b: f64): bool;
export fn identical(a: RValue, b: RValue): bool;
export fn equals(a: RValue, b: RValue): bool;
export fn equalsSlice(comptime T: type, a: &[]T, b: &[]T): bool;
export fn compareValues(a: RValue, b: RValue): i32;
export fn clone(alloc: std.mem.Allocator, v: RValue): !RValue;
export fn cloneSlice(comptime T: type, alloc: std.mem.Allocator, slice: &[]T): ![]T;
export fn toString(alloc: std.mem.Allocator, v: RValue): ![]u8;
export fn hashValue(v: RValue): u64;
export fn makeEntry(key: &[]u8, value: RValue): ObjEntry;
export fn hasEntry(entries: &[]ObjEntry, key: &[]u8): bool;
export fn hasEntryIgnoreCase(entries: &[]ObjEntry, key: &[]u8): bool;
export fn getEntry(entries: &[]ObjEntry, key: &[]u8): RValue?;
export fn normalizeIndex(idx: i64, len: usize): usize?;
export fn clampSliceIndex(idx: i64, len: usize): usize;
export fn listFromI64(alloc: std.mem.Allocator, nums: &[]i64): !RValue;
export fn listFromF64(alloc: std.mem.Allocator, nums: &[]f64): !RValue;
export fn listFromStrings(alloc: std.mem.Allocator, strs: &[]&[]u8): !RValue;
export fn add(a: f64, b: f64): f64;
export fn addI64(a: i64, b: i64): i64;
export fn subtract(a: f64, b: f64): f64;
export fn subtractI64(a: i64, b: i64): i64;
export fn multiply(a: f64, b: f64): f64;
export fn multiplyI64(a: i64, b: i64): i64;
export fn divide(a: f64, b: f64): f64;
export fn divideI64(a: i64, b: i64): i64?;
export fn modulo(a: i64, b: i64): i64?;
export fn moduloF64(a: f64, b: f64): f64;
export fn mathMod(m: i64, p: i64): i64?;
export fn mathModF64(m: f64, p: f64): f64;
export fn negate(n: f64): f64;
export fn negateI64(n: i64): i64;
export fn inc(n: f64): f64;
export fn incI64(n: i64): i64;
export fn decVal(n: f64): f64;
export fn decI64(n: i64): i64;
export fn sum(list: &[]f64): f64;
export fn sumI64(list: &[]i64): i64;
export fn product(list: &[]f64): f64;
export fn productI64(list: &[]i64): i64;
export fn mean(list: &[]f64): f64;
export fn meanI64(list: &[]i64): f64?;
export fn median(alloc: std.mem.Allocator, list: &[]f64): !f64;
export fn medianI64(alloc: std.mem.Allocator, list: &[]i64): !f64?;
export fn range(alloc: std.mem.Allocator, start_val: i64, end_val: i64): ![]i64;
export fn rangeStep(alloc: std.mem.Allocator, start_val: i64, end_val: i64, step: i64): ![]i64;
export class Adder {
    lhs: f64,
    fn call(rhs: f64): f64;
}

export class Subtractor {
    lhs: f64,
    fn call(rhs: f64): f64;
}

export class Multiplier {
    lhs: f64,
    fn call(rhs: f64): f64;
}

export class Divider {
    lhs: f64,
    fn call(rhs: f64): f64;
}

export class AdderI64 {
    lhs: i64,
    fn call(rhs: i64): i64;
}

export class MultiplierI64 {
    lhs: i64,
    fn call(rhs: i64): i64;
}

export fn addWith(lhs: f64): Adder;
export fn subtractWith(lhs: f64): Subtractor;
export fn multiplyWith(lhs: f64): Multiplier;
export fn divideWith(lhs: f64): Divider;
export fn addV(a: RValue, b: RValue): RValue;
export fn subtractV(a: RValue, b: RValue): RValue;
export fn multiplyV(a: RValue, b: RValue): RValue;
export fn divideV(a: RValue, b: RValue): RValue;
export fn moduloV(a: RValue, b: RValue): RValue;
export fn mathModV(a: RValue, b: RValue): RValue;
export fn negateV(v: RValue): RValue;
export fn incV(v: RValue): RValue;
export fn decV(v: RValue): RValue;
export fn sumV(list: &[]RValue): RValue;
export fn productV(list: &[]RValue): RValue;
export fn meanV(list: &[]RValue): RValue;
export fn medianV(alloc: std.mem.Allocator, list: &[]RValue): !RValue;
export fn rangeV(alloc: std.mem.Allocator, start_val: i64, end_val: i64): !RValue;
export fn sumBy(comptime T: type, list: &[]T, proj: (T) => f64): f64;
export fn productBy(comptime T: type, list: &[]T, proj: (T) => f64): f64;
export fn meanBy(comptime T: type, list: &[]T, proj: (T) => f64): f64;
export fn isFiniteNumber(v: RValue): bool;
export fn compareNumV(a: RValue, b: RValue): i32;
export fn alwaysTrue(): bool;
export fn alwaysFalse(): bool;
export fn T1(comptime A: type, x: A): bool;
export fn F1(comptime A: type, x: A): bool;
export fn andOp(a: bool, b: bool): bool;
export fn andV(a: RValue, b: RValue): RValue;
export fn orOp(a: bool, b: bool): bool;
export fn orV(a: RValue, b: RValue): RValue;
export fn not(a: bool): bool;
export fn notV(a: RValue): bool;
export fn xor(a: bool, b: bool): bool;
export fn xorV(a: RValue, b: RValue): bool;
export fn both(comptime A: type, f: (A) => bool, g: (A) => bool, x: A): bool;
export fn bothV(f: (RValue) => bool, g: (RValue) => bool, x: RValue): bool;
export class BothPred {
    first: (RValue) => bool,
    second: (RValue) => bool,
    fn testVal(x: RValue): bool;
}

export fn makeBoth(f: (RValue) => bool, g: (RValue) => bool): BothPred;
export fn either(comptime A: type, f: (A) => bool, g: (A) => bool, x: A): bool;
export fn eitherV(f: (RValue) => bool, g: (RValue) => bool, x: RValue): bool;
export class EitherPred {
    first: (RValue) => bool,
    second: (RValue) => bool,
    fn testVal(x: RValue): bool;
}

export fn makeEither(f: (RValue) => bool, g: (RValue) => bool): EitherPred;
export fn complement(comptime A: type, f: (A) => bool, x: A): bool;
export fn complementV(f: (RValue) => bool, x: RValue): bool;
export class ComplementPred {
    pred: (RValue) => bool,
    fn testVal(x: RValue): bool;
}

export fn makeComplement(f: (RValue) => bool): ComplementPred;
export fn allPass(comptime A: type, preds: &[](A) => bool, x: A): bool;
export fn allPassV(preds: &[](RValue) => bool, x: RValue): bool;
export fn anyPass(comptime A: type, preds: &[](A) => bool, x: A): bool;
export fn anyPassV(preds: &[](RValue) => bool, x: RValue): bool;
export class CondBranchV {
    pred: (RValue) => bool,
    transform: (RValue) => RValue,
}

export fn condV(branches: &[]CondBranchV, x: RValue): RValue;
export class CondBranchI64 {
    pred: (i64) => bool,
    transform: (i64) => i64,
}

export fn condI64(branches: &[]CondBranchI64, x: i64): i64?;
export class CondBranchStr {
    pred: (f64) => bool,
    transform: (f64) => &[]u8,
}

export fn condStr(branches: &[]CondBranchStr, x: f64): (&[]u8)?;
export fn ifElse(comptime A: type, comptime B: type, pred: (A) => bool, on_true: (A) => B, on_false: (A) => B, x: A): B;
export fn ifElseV(pred: (RValue) => bool, on_true: (RValue) => RValue, on_false: (RValue) => RValue, x: RValue): RValue;
export fn when(comptime A: type, pred: (A) => bool, when_true: (A) => A, x: A): A;
export fn whenV(pred: (RValue) => bool, when_true: (RValue) => RValue, x: RValue): RValue;
export fn unless(comptime A: type, pred: (A) => bool, when_false: (A) => A, x: A): A;
export fn unlessV(pred: (RValue) => bool, when_false: (RValue) => RValue, x: RValue): RValue;
export fn until(comptime A: type, pred: (A) => bool, step: (A) => A, init_val: A): A;
export fn untilV(pred: (RValue) => bool, step: (RValue) => RValue, init_val: RValue): RValue;
export fn untilBounded(comptime A: type, pred: (A) => bool, step: (A) => A, init_val: A, max_iters: usize): A;
export fn propSatisfies(pred: (RValue) => bool, name: &[]u8, obj: RValue): bool;
export fn pathSatisfies(pred: (RValue) => bool, segments: &[]PathSegment, obj: RValue): bool;
export fn pathSatisfiesKeys(pred: (RValue) => bool, keys: &[]&[]u8, obj: RValue): bool;
export fn propSatisfiesEntries(pred: (RValue) => bool, name: &[]u8, entries: &[]ObjEntry): bool;
export fn gt(comptime T: type, a: T, b: T): bool;
export fn gte(comptime T: type, a: T, b: T): bool;
export fn lt(comptime T: type, a: T, b: T): bool;
export fn lte(comptime T: type, a: T, b: T): bool;
export fn gtV(a: RValue, b: RValue): bool;
export fn gteV(a: RValue, b: RValue): bool;
export fn ltV(a: RValue, b: RValue): bool;
export fn lteV(a: RValue, b: RValue): bool;
export fn min(comptime T: type, a: T, b: T): T;
export fn max(comptime T: type, a: T, b: T): T;
export fn minV(a: RValue, b: RValue): RValue;
export fn maxV(a: RValue, b: RValue): RValue;
export fn minBy(comptime T: type, comptime K: type, key_fn: (T) => K, a: T, b: T): T;
export fn maxBy(comptime T: type, comptime K: type, key_fn: (T) => K, a: T, b: T): T;
export fn minByV(key_fn: (RValue) => RValue, a: RValue, b: RValue): RValue;
export fn maxByV(key_fn: (RValue) => RValue, a: RValue, b: RValue): RValue;
export fn clampChecked(comptime T: type, min_v: T, max_v: T, value: T): T?;
export fn clamp(comptime T: type, min_v: T, max_v: T, value: T): T;
export fn clampV(min_v: RValue, max_v: RValue, value: RValue): RValue;
export fn eqBy(comptime T: type, comptime K: type, f: (T) => K, a: T, b: T): bool;
export fn eqByV(f: (RValue) => RValue, a: RValue, b: RValue): bool;
export fn ascend(comptime T: type, comptime K: type, proj: (T) => K, a: T, b: T): i32;
export fn descend(comptime T: type, comptime K: type, proj: (T) => K, a: T, b: T): i32;
export fn ascendV(proj: (RValue) => RValue, a: RValue, b: RValue): i32;
export fn descendV(proj: (RValue) => RValue, a: RValue, b: RValue): i32;
export fn compareNatural(a: &[]u8, b: &[]u8): i32;
export fn ascendNatural(comptime T: type, proj: (T) => &[]u8, a: T, b: T): i32;
export fn descendNatural(comptime T: type, proj: (T) => &[]u8, a: T, b: T): i32;
export fn comparator(comptime T: type, less_fn: (T, T) => bool, a: T, b: T): i32;
export fn sortWith(comptime T: type, alloc: std.mem.Allocator, comparators: &[](T, T) => i32, list: &[]T): ![]T;
export fn sortWithV(alloc: std.mem.Allocator, comparators: &[](RValue, RValue) => i32, list: &[]RValue): ![]RValue;
export fn innerJoin(comptime A: type, comptime B: type, alloc: std.mem.Allocator, pred: (A, B) => bool, xs: &[]A, ys: &[]B): ![]A;
export fn innerJoinV(alloc: std.mem.Allocator, pred: (RValue, RValue) => bool, xs: &[]RValue, ys: &[]RValue): ![]RValue;
export fn difference(comptime T: type, alloc: std.mem.Allocator, first: &[]T, second: &[]T): ![]T;
export fn differenceV(alloc: std.mem.Allocator, first: &[]RValue, second: &[]RValue): ![]RValue;
export fn differenceWith(comptime T: type, alloc: std.mem.Allocator, eq_fn: (T, T) => bool, first: &[]T, second: &[]T): ![]T;
export fn symmetricDifference(comptime T: type, alloc: std.mem.Allocator, first: &[]T, second: &[]T): ![]T;
export fn symmetricDifferenceV(alloc: std.mem.Allocator, first: &[]RValue, second: &[]RValue): ![]RValue;
export fn symmetricDifferenceWith(comptime T: type, alloc: std.mem.Allocator, eq_fn: (T, T) => bool, first: &[]T, second: &[]T): ![]T;
export fn intersection(comptime T: type, alloc: std.mem.Allocator, first: &[]T, second: &[]T): ![]T;
export fn intersectionV(alloc: std.mem.Allocator, first: &[]RValue, second: &[]RValue): ![]RValue;
export fn unionList(comptime T: type, alloc: std.mem.Allocator, first: &[]T, second: &[]T): ![]T;
export fn unionV(alloc: std.mem.Allocator, first: &[]RValue, second: &[]RValue): ![]RValue;
export fn unionWith(comptime T: type, alloc: std.mem.Allocator, eq_fn: (T, T) => bool, first: &[]T, second: &[]T): ![]T;
export fn propEq(val: RValue, name: &[]u8, obj: RValue): bool;
export fn pathEq(val: RValue, segments: &[]PathSegment, obj: RValue): bool;
export fn countIf(comptime T: type, pred: (T) => bool, list: &[]T): usize;
export fn countV(pred: (RValue) => bool, list: &[]RValue): usize;
export class CountEntry {
    key: &[]u8,
    count: usize,
}

export fn countBy(comptime T: type, alloc: std.mem.Allocator, key_fn: (T) => &[]u8, list: &[]T): ![]CountEntry;
export fn countByV(alloc: std.mem.Allocator, key_fn: (RValue) => &[]u8, list: &[]RValue): !RValue;
export fn isIdentical(a: RValue, b: RValue): bool;
export fn trimStr(s: &[]u8): &[]u8;
export fn trimStartStr(s: &[]u8): &[]u8;
export fn trimEndStr(s: &[]u8): &[]u8;
export fn trimAscii(s: &[]u8): &[]u8;
export fn toLowerStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toUpperStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn split(alloc: std.mem.Allocator, sep: &[]u8, s: &[]u8): ![]&[]u8;
export fn splitLimit(alloc: std.mem.Allocator, sep: &[]u8, s: &[]u8, limit: usize): ![]&[]u8;
export fn joinStr(alloc: std.mem.Allocator, sep: &[]u8, parts: &[]&[]u8): ![]u8;
export fn indexOfStrFrom(haystack: &[]u8, needle: &[]u8, start_pos: usize): usize?;
export fn indexOfStr(needle: &[]u8, haystack: &[]u8): i64;
export fn lastIndexOfStr(needle: &[]u8, haystack: &[]u8): i64;
export fn includesStr(needle: &[]u8, haystack: &[]u8): bool;
export fn startsWithStr(prefix: &[]u8, s: &[]u8): bool;
export fn endsWithStr(suffix: &[]u8, s: &[]u8): bool;
export fn replace(alloc: std.mem.Allocator, pattern: &[]u8, replacement: &[]u8, s: &[]u8): ![]u8;
export fn replaceAll(alloc: std.mem.Allocator, pattern: &[]u8, replacement: &[]u8, s: &[]u8): ![]u8;
export class MatchSpan {
    start: usize,
    end: usize,
}

export fn findPatternSpan(pattern: &[]u8, text: &[]u8, start_pos: usize, case_insensitive: bool): MatchSpan?;
export fn testPattern(pattern: &[]u8, text: &[]u8): bool;
export fn testPatternIgnoreCase(pattern: &[]u8, text: &[]u8): bool;
export fn testRegex(pattern: &[]u8, text: &[]u8): bool;
export fn matchStr(pattern: &[]u8, text: &[]u8): (&[]u8)?;
export fn matchAll(alloc: std.mem.Allocator, pattern: &[]u8, text: &[]u8): ![]&[]u8;
export fn replaceRegex(alloc: std.mem.Allocator, pattern: &[]u8, replacement: &[]u8, text: &[]u8): ![]u8;
export fn sliceStr(start_idx: i64, end_idx: i64, s: &[]u8): &[]u8;
export fn concatStr(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn repeatStr(alloc: std.mem.Allocator, s: &[]u8, n: usize): ![]u8;
export fn reverseStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn headStr(s: &[]u8): &[]u8;
export fn tailStr(s: &[]u8): &[]u8;
export fn initStr(s: &[]u8): &[]u8;
export fn lastStr(s: &[]u8): &[]u8;
export fn nthStr(idx: i64, s: &[]u8): &[]u8;
export fn takeStr(n: i64, s: &[]u8): &[]u8;
export fn takeLastStr(n: i64, s: &[]u8): &[]u8;
export fn dropStr(n: i64, s: &[]u8): &[]u8;
export fn dropLastStr(n: i64, s: &[]u8): &[]u8;
export class StrPair {
    first: &[]u8,
    second: &[]u8,
}

export fn splitAtStr(idx: i64, s: &[]u8): StrPair;
export fn lengthStr(s: &[]u8): usize;
export fn head(comptime T: type, list: &[]T): T?;
export fn headV(list: &[]RValue): RValue;
export fn tail(comptime T: type, list: &[]T): &[]T;
export fn tailV(list: &[]RValue): &[]RValue;
export fn initList(comptime T: type, list: &[]T): &[]T;
export fn initListV(list: &[]RValue): &[]RValue;
export fn lastItem(comptime T: type, list: &[]T): T?;
export fn lastV(list: &[]RValue): RValue;
export fn nth(comptime T: type, idx: i64, list: &[]T): T?;
export fn nthV(idx: i64, list: &[]RValue): RValue;
export fn length(comptime T: type, list: &[]T): usize;
export fn lengthV(v: RValue): usize;
export fn ofList(comptime T: type, alloc: std.mem.Allocator, x: T): ![]T;
export fn ofVal(alloc: std.mem.Allocator, x: RValue): !RValue;
export fn PairOf(comptime A: type, comptime B: type): type;
export fn pair(comptime T: type, alloc: std.mem.Allocator, fst: T, snd: T): ![]T;
export fn pairV(alloc: std.mem.Allocator, fst: RValue, snd: RValue): !RValue;
export fn append(comptime T: type, alloc: std.mem.Allocator, el: T, list: &[]T): ![]T;
export fn appendV(alloc: std.mem.Allocator, el: RValue, list: &[]RValue): ![]RValue;
export fn prepend(comptime T: type, alloc: std.mem.Allocator, el: T, list: &[]T): ![]T;
export fn prependV(alloc: std.mem.Allocator, el: RValue, list: &[]RValue): ![]RValue;
export fn concat(comptime T: type, alloc: std.mem.Allocator, first: &[]T, second: &[]T): ![]T;
export fn concatV(alloc: std.mem.Allocator, first: RValue, second: RValue): !RValue;
export fn repeat(comptime T: type, alloc: std.mem.Allocator, value: T, n: usize): ![]T;
export fn repeatV(alloc: std.mem.Allocator, value: RValue, n: usize): ![]RValue;
export fn times(comptime T: type, alloc: std.mem.Allocator, fn_idx: (usize) => T, n: usize): ![]T;
export fn timesV(alloc: std.mem.Allocator, fn_idx: (usize) => RValue, n: usize): ![]RValue;
export fn slice(comptime T: type, start_idx: i64, end_idx: i64, list: &[]T): &[]T;
export fn sliceV(start_idx: i64, end_idx: i64, list: &[]RValue): &[]RValue;
export fn take(comptime T: type, n: i64, list: &[]T): &[]T;
export fn takeV(n: i64, list: &[]RValue): &[]RValue;
export fn takeLast(comptime T: type, n: i64, list: &[]T): &[]T;
export fn takeLastV(n: i64, list: &[]RValue): &[]RValue;
export fn takeWhile(comptime T: type, pred: (T) => bool, list: &[]T): &[]T;
export fn takeWhileV(pred: (RValue) => bool, list: &[]RValue): &[]RValue;
export fn takeLastWhile(comptime T: type, pred: (T) => bool, list: &[]T): &[]T;
export fn takeLastWhileV(pred: (RValue) => bool, list: &[]RValue): &[]RValue;
export fn drop(comptime T: type, n: i64, list: &[]T): &[]T;
export fn dropV(n: i64, list: &[]RValue): &[]RValue;
export fn dropLast(comptime T: type, n: i64, list: &[]T): &[]T;
export fn dropLastV(n: i64, list: &[]RValue): &[]RValue;
export fn dropWhile(comptime T: type, pred: (T) => bool, list: &[]T): &[]T;
export fn dropWhileV(pred: (RValue) => bool, list: &[]RValue): &[]RValue;
export fn dropLastWhile(comptime T: type, pred: (T) => bool, list: &[]T): &[]T;
export fn dropLastWhileV(pred: (RValue) => bool, list: &[]RValue): &[]RValue;
export fn dropRepeats(comptime T: type, alloc: std.mem.Allocator, list: &[]T): ![]T;
export fn dropRepeatsV(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
export fn dropRepeatsWith(comptime T: type, alloc: std.mem.Allocator, eq_fn: (T, T) => bool, list: &[]T): ![]T;
export fn dropRepeatsBy(comptime T: type, comptime K: type, alloc: std.mem.Allocator, key_fn: (T) => K, list: &[]T): ![]T;
export fn dropRepeatsByV(alloc: std.mem.Allocator, key_fn: (RValue) => RValue, list: &[]RValue): ![]RValue;
export fn reverse(comptime T: type, alloc: std.mem.Allocator, list: &[]T): ![]T;
export fn reverseV(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
export fn insert(comptime T: type, alloc: std.mem.Allocator, idx: usize, elt: T, list: &[]T): ![]T;
export fn insertV(alloc: std.mem.Allocator, idx: usize, elt: RValue, list: &[]RValue): ![]RValue;
export fn insertAll(comptime T: type, alloc: std.mem.Allocator, idx: usize, elts: &[]T, list: &[]T): ![]T;
export fn insertAllV(alloc: std.mem.Allocator, idx: usize, elts: &[]RValue, list: &[]RValue): ![]RValue;
export fn remove(comptime T: type, alloc: std.mem.Allocator, start_idx: usize, elem_cnt: usize, list: &[]T): ![]T;
export fn removeV(alloc: std.mem.Allocator, start_idx: usize, elem_cnt: usize, list: &[]RValue): ![]RValue;
export fn update(comptime T: type, alloc: std.mem.Allocator, idx: i64, x: T, list: &[]T): ![]T;
export fn updateV(alloc: std.mem.Allocator, idx: i64, x: RValue, list: &[]RValue): ![]RValue;
export fn adjust(comptime T: type, alloc: std.mem.Allocator, idx: i64, func: (T) => T, list: &[]T): ![]T;
export fn adjustV(alloc: std.mem.Allocator, idx: i64, func: (RValue) => RValue, list: &[]RValue): ![]RValue;
export fn moveItem(comptime T: type, alloc: std.mem.Allocator, from_idx: i64, to_idx: i64, list: &[]T): ![]T;
export fn moveItemV(alloc: std.mem.Allocator, from_idx: i64, to_idx: i64, list: &[]RValue): ![]RValue;
export fn swap(comptime T: type, alloc: std.mem.Allocator, idx_a: i64, idx_b: i64, list: &[]T): ![]T;
export fn swapV(alloc: std.mem.Allocator, idx_a: i64, idx_b: i64, list: &[]RValue): ![]RValue;
export fn startsWithList(comptime T: type, prefix: &[]T, list: &[]T): bool;
export fn startsWithV(prefix: &[]RValue, list: &[]RValue): bool;
export fn endsWithList(comptime T: type, suffix: &[]T, list: &[]T): bool;
export fn endsWithV(suffix: &[]RValue, list: &[]RValue): bool;
export fn indexOf(comptime T: type, target: T, list: &[]T): i64;
export fn indexOfV(target: RValue, list: &[]RValue): i64;
export fn lastIndexOf(comptime T: type, target: T, list: &[]T): i64;
export fn lastIndexOfV(target: RValue, list: &[]RValue): i64;
export fn includes(comptime T: type, target: T, list: &[]T): bool;
export fn includesV(target: RValue, list: &[]RValue): bool;
export fn all(comptime T: type, pred: (T) => bool, list: &[]T): bool;
export fn allV(pred: (RValue) => bool, list: &[]RValue): bool;
export fn anyMatch(comptime T: type, pred: (T) => bool, list: &[]T): bool;
export fn anyV(pred: (RValue) => bool, list: &[]RValue): bool;
export fn none(comptime T: type, pred: (T) => bool, list: &[]T): bool;
export fn noneV(pred: (RValue) => bool, list: &[]RValue): bool;
export fn find(comptime T: type, pred: (T) => bool, list: &[]T): T?;
export fn findV(pred: (RValue) => bool, list: &[]RValue): RValue?;
export fn findIndex(comptime T: type, pred: (T) => bool, list: &[]T): i64;
export fn findIndexV(pred: (RValue) => bool, list: &[]RValue): i64;
export fn findLast(comptime T: type, pred: (T) => bool, list: &[]T): T?;
export fn findLastV(pred: (RValue) => bool, list: &[]RValue): RValue?;
export fn findLastIndex(comptime T: type, pred: (T) => bool, list: &[]T): i64;
export fn findLastIndexV(pred: (RValue) => bool, list: &[]RValue): i64;
export fn forEach(comptime T: type, func: (T) => void, list: &[]T): &[]T;
export fn forEachV(func: (RValue) => void, list: &[]RValue): &[]RValue;
export fn mapList(comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: (A) => B, list: &[]A): ![]B;
export fn mapV(alloc: std.mem.Allocator, func: (RValue) => RValue, list: &[]RValue): ![]RValue;
export fn mapIndexed(comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: (A, usize) => B, list: &[]A): ![]B;
export fn filter(comptime T: type, alloc: std.mem.Allocator, pred: (T) => bool, list: &[]T): ![]T;
export fn filterV(alloc: std.mem.Allocator, pred: (RValue) => bool, list: &[]RValue): ![]RValue;
export fn reject(comptime T: type, alloc: std.mem.Allocator, pred: (T) => bool, list: &[]T): ![]T;
export fn rejectV(alloc: std.mem.Allocator, pred: (RValue) => bool, list: &[]RValue): ![]RValue;
export fn reduce(comptime Acc: type, comptime T: type, reducer: (Acc, T) => Acc, init_acc: Acc, list: &[]T): Acc;
export fn reduceV(reducer: (RValue, RValue) => RValue, init_acc: RValue, list: &[]RValue): RValue;
export fn reduceRight(comptime T: type, comptime Acc: type, reducer: (T, Acc) => Acc, init_acc: Acc, list: &[]T): Acc;
export fn reduceRightV(reducer: (RValue, RValue) => RValue, init_acc: RValue, list: &[]RValue): RValue;
export fn reduceWhile(comptime Acc: type, comptime T: type, pred: (Acc, T) => bool, reducer: (Acc, T) => Acc, init_acc: Acc, list: &[]T): Acc;
export fn reduceWhileV(pred: (RValue, RValue) => bool, reducer: (RValue, RValue) => RValue, init_acc: RValue, list: &[]RValue): RValue;
export fn KeyedAcc(comptime Acc: type): type;
export fn reduceBy(comptime T: type, comptime Acc: type, alloc: std.mem.Allocator, value_fn: (Acc, T) => Acc, init_acc: Acc, key_fn: (T) => &[]u8, list: &[]T): ![]KeyedAcc(Acc);
export fn scan(comptime Acc: type, comptime T: type, alloc: std.mem.Allocator, reducer: (Acc, T) => Acc, init_acc: Acc, list: &[]T): ![]Acc;
export fn scanV(alloc: std.mem.Allocator, reducer: (RValue, RValue) => RValue, init_acc: RValue, list: &[]RValue): ![]RValue;
export fn AccumStep(comptime Acc: type, comptime B: type): type;
export fn MapAccumResult(comptime Acc: type, comptime B: type): type;
export fn mapAccum(comptime Acc: type, comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: (Acc, A) => AccumStep(Acc, B), init_acc: Acc, list: &[]A): !MapAccumResult(Acc, B);
export fn mapAccumRight(comptime Acc: type, comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: (A, Acc) => AccumStep(Acc, B), init_acc: Acc, list: &[]A): !MapAccumResult(Acc, B);
export fn UnfoldStep(comptime T: type, comptime Seed: type): type;
export fn unfold(comptime T: type, comptime Seed: type, alloc: std.mem.Allocator, func: (Seed) => UnfoldStep(T, Seed)?, seed: Seed): ![]T;
export fn flatten(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
export fn unnest(comptime T: type, alloc: std.mem.Allocator, nested: &[]&[]T): ![]T;
export fn unnestV(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
export fn chain(comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: (A) => &[]B, list: &[]A): ![]B;
export fn ap(comptime A: type, comptime B: type, alloc: std.mem.Allocator, fns: &[](A) => B, values: &[]A): ![]B;
export fn apV(alloc: std.mem.Allocator, fns: &[](RValue) => RValue, values: &[]RValue): ![]RValue;
export fn ZipPair(comptime A: type, comptime B: type): type;
export fn zip(comptime A: type, comptime B: type, alloc: std.mem.Allocator, xs: &[]A, ys: &[]B): ![]ZipPair(A, B);
export fn zipWith(comptime A: type, comptime B: type, comptime C: type, alloc: std.mem.Allocator, func: (A, B) => C, xs: &[]A, ys: &[]B): ![]C;
export fn zipObj(alloc: std.mem.Allocator, keys: &[]&[]u8, vals: &[]RValue): !RValue;
export fn xprod(comptime A: type, comptime B: type, alloc: std.mem.Allocator, xs: &[]A, ys: &[]B): ![]ZipPair(A, B);
export fn transpose(comptime T: type, alloc: std.mem.Allocator, outer: &[]&[]T): ![][]T;
export fn aperture(comptime T: type, alloc: std.mem.Allocator, n: usize, list: &[]T): ![]&[]T;
export fn SplitPair(comptime T: type): type;
export fn splitAt(comptime T: type, idx: i64, list: &[]T): SplitPair(T);
export fn splitEvery(comptime T: type, alloc: std.mem.Allocator, n: usize, list: &[]T): ![]&[]T;
export fn splitWhen(comptime T: type, pred: (T) => bool, list: &[]T): SplitPair(T);
export fn splitWhenever(comptime T: type, alloc: std.mem.Allocator, pred: (T) => bool, list: &[]T): ![]&[]T;
export fn GroupBucket(comptime T: type): type;
export fn groupBy(comptime T: type, alloc: std.mem.Allocator, key_fn: (T) => &[]u8, list: &[]T): ![]GroupBucket(T);
export fn groupByV(alloc: std.mem.Allocator, key_fn: (RValue) => &[]u8, list: &[]RValue): !RValue;
export fn collectBy(comptime T: type, alloc: std.mem.Allocator, key_fn: (T) => &[]u8, list: &[]T): ![][]T;
export fn groupWith(comptime T: type, alloc: std.mem.Allocator, pred: (T, T) => bool, list: &[]T): ![]&[]T;
export fn IndexedEntry(comptime T: type): type;
export fn indexBy(comptime T: type, alloc: std.mem.Allocator, key_fn: (T) => &[]u8, list: &[]T): ![]IndexedEntry(T);
export fn PartitionPair(comptime T: type): type;
export fn partition(comptime T: type, alloc: std.mem.Allocator, pred: (T) => bool, list: &[]T): !PartitionPair(T);
export fn partitionV(alloc: std.mem.Allocator, pred: (RValue) => bool, list: &[]RValue): !PartitionPair(RValue);
export fn pluck(alloc: std.mem.Allocator, key: &[]u8, list: &[]RValue): ![]RValue;
export fn project(alloc: std.mem.Allocator, props_list: &[]&[]u8, list: &[]RValue): ![]RValue;
export fn sort(comptime T: type, alloc: std.mem.Allocator, cmp: (T, T) => i32, list: &[]T): ![]T;
export fn sortBy(comptime T: type, comptime K: type, alloc: std.mem.Allocator, key_fn: (T) => K, list: &[]T): ![]T;
export fn sortByV(alloc: std.mem.Allocator, key_fn: (RValue) => RValue, list: &[]RValue): ![]RValue;
export fn uniq(comptime T: type, alloc: std.mem.Allocator, list: &[]T): ![]T;
export fn uniqV(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
export fn uniqBy(comptime T: type, comptime K: type, alloc: std.mem.Allocator, key_fn: (T) => K, list: &[]T): ![]T;
export fn uniqByV(alloc: std.mem.Allocator, key_fn: (RValue) => RValue, list: &[]RValue): ![]RValue;
export fn uniqWith(comptime T: type, alloc: std.mem.Allocator, eq_fn: (T, T) => bool, list: &[]T): ![]T;
export fn without(comptime T: type, alloc: std.mem.Allocator, exclude: &[]T, list: &[]T): ![]T;
export fn withoutV(alloc: std.mem.Allocator, exclude: &[]RValue, list: &[]RValue): ![]RValue;
export fn intersperse(comptime T: type, alloc: std.mem.Allocator, sep: T, list: &[]T): ![]T;
export fn intersperseV(alloc: std.mem.Allocator, sep: RValue, list: &[]RValue): ![]RValue;
export fn sequenceOpt(comptime T: type, alloc: std.mem.Allocator, list: &[]T?): !([]T)?;
export fn traverseOpt(comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: (A) => B?, list: &[]A): !([]B)?;
export fn unwind(alloc: std.mem.Allocator, key: &[]u8, obj: RValue): ![]RValue;
export fn prop(name: &[]u8, obj: RValue): RValue?;
export fn propEntries(name: &[]u8, entries: &[]ObjEntry): RValue?;
export fn propOr(fallback: RValue, name: &[]u8, obj: RValue): RValue;
export fn propIs(expected_type: ValueKind, name: &[]u8, obj: RValue): bool;
export fn propIsName(expected_name: &[]u8, name: &[]u8, obj: RValue): bool;
export fn props(alloc: std.mem.Allocator, names: &[]&[]u8, obj: RValue): ![]RValue;
export fn path(segments: &[]PathSegment, obj: RValue): RValue?;
export fn pathKeys(keys_list: &[]&[]u8, obj: RValue): RValue?;
export fn pathOr(fallback: RValue, segments: &[]PathSegment, obj: RValue): RValue;
export fn pathOrKeys(fallback: RValue, keys_list: &[]&[]u8, obj: RValue): RValue;
export fn paths(alloc: std.mem.Allocator, path_list: &[]&[]PathSegment, obj: RValue): ![]RValue;
export fn has(name: &[]u8, obj: RValue): bool;
export fn hasIn(name: &[]u8, obj: RValue): bool;
export fn hasPath(segments: &[]PathSegment, obj: RValue): bool;
export fn hasPathKeys(keys_list: &[]&[]u8, obj: RValue): bool;
export fn assoc(alloc: std.mem.Allocator, name: &[]u8, val: RValue, obj: RValue): !RValue;
export fn assocPath(alloc: std.mem.Allocator, segments: &[]PathSegment, val: RValue, obj: RValue): !RValue;
export fn assocPathKeys(alloc: std.mem.Allocator, keys_list: &[]&[]u8, val: RValue, obj: RValue): !RValue;
export fn dissoc(alloc: std.mem.Allocator, name: &[]u8, obj: RValue): !RValue;
export fn dissocPath(alloc: std.mem.Allocator, segments: &[]PathSegment, obj: RValue): !RValue;
export fn dissocPathKeys(alloc: std.mem.Allocator, keys_list: &[]&[]u8, obj: RValue): !RValue;
export fn modify(alloc: std.mem.Allocator, name: &[]u8, func: (RValue) => RValue, obj: RValue): !RValue;
export fn modifyPath(alloc: std.mem.Allocator, segments: &[]PathSegment, func: (RValue) => RValue, obj: RValue): !RValue;
export fn keys(alloc: std.mem.Allocator, obj: RValue): ![]&[]u8;
export fn keysIn(alloc: std.mem.Allocator, obj: RValue): ![]&[]u8;
export fn values(alloc: std.mem.Allocator, obj: RValue): ![]RValue;
export fn valuesIn(alloc: std.mem.Allocator, obj: RValue): ![]RValue;
export fn toPairs(alloc: std.mem.Allocator, obj: RValue): ![]ObjEntry;
export fn toPairsIn(alloc: std.mem.Allocator, obj: RValue): ![]ObjEntry;
export fn fromPairs(alloc: std.mem.Allocator, pairs: &[]ObjEntry): !RValue;
export fn objOf(alloc: std.mem.Allocator, key: &[]u8, val: RValue): !RValue;
export fn pick(alloc: std.mem.Allocator, names: &[]&[]u8, obj: RValue): !RValue;
export fn pickAll(alloc: std.mem.Allocator, names: &[]&[]u8, obj: RValue): !RValue;
export fn pickBy(alloc: std.mem.Allocator, pred: (RValue, &[]u8) => bool, obj: RValue): !RValue;
export fn omit(alloc: std.mem.Allocator, names: &[]&[]u8, obj: RValue): !RValue;
export fn eqProps(name: &[]u8, obj1: RValue, obj2: RValue): bool;
export fn mergeLeft(alloc: std.mem.Allocator, left: RValue, right: RValue): !RValue;
export fn mergeRight(alloc: std.mem.Allocator, left: RValue, right: RValue): !RValue;
export fn mergeAll(alloc: std.mem.Allocator, list: &[]RValue): !RValue;
export fn mergeWith(alloc: std.mem.Allocator, func: (RValue, RValue) => RValue, left: RValue, right: RValue): !RValue;
export fn mergeWithKey(alloc: std.mem.Allocator, func: (&[]u8, RValue, RValue) => RValue, left: RValue, right: RValue): !RValue;
export fn mergeDeepLeft(alloc: std.mem.Allocator, left: RValue, right: RValue): !RValue;
export fn mergeDeepRight(alloc: std.mem.Allocator, left: RValue, right: RValue): !RValue;
export fn mergeDeepWith(alloc: std.mem.Allocator, func: (RValue, RValue) => RValue, left: RValue, right: RValue): !RValue;
export fn mergeDeepWithKey(alloc: std.mem.Allocator, func: (&[]u8, RValue, RValue) => RValue, left: RValue, right: RValue): !RValue;
export enum EvolveKind {
    Fn,
    Nested
}

export class EvolveRule {
    key: &[]u8,
    kind: EvolveKind,
    func: ((RValue) => RValue)?,
    nested: &[]EvolveRule,
    fn leaf(key: &[]u8, func: (RValue) => RValue): EvolveRule;
    fn sub(key: &[]u8, nested: &[]EvolveRule): EvolveRule;
}

export fn evolve(alloc: std.mem.Allocator, rules: &[]EvolveRule, obj: RValue): !RValue;
export class WhereRule {
    key: &[]u8,
    pred: (RValue) => bool,
}

export fn where(spec: &[]WhereRule, obj: RValue): bool;
export fn whereAny(spec: &[]WhereRule, obj: RValue): bool;
export fn whereEq(spec: RValue, obj: RValue): bool;
export enum SpecKind {
    Fn,
    Nested
}

export class SpecRule {
    key: &[]u8,
    kind: SpecKind,
    func: ((RValue) => RValue)?,
    nested: &[]SpecRule,
    fn leaf(key: &[]u8, func: (RValue) => RValue): SpecRule;
    fn sub(key: &[]u8, nested: &[]SpecRule): SpecRule;
}

export fn applySpec(alloc: std.mem.Allocator, spec: &[]SpecRule, input: RValue): !RValue;
export fn invert(alloc: std.mem.Allocator, obj: RValue): !RValue;
export fn invertObj(alloc: std.mem.Allocator, obj: RValue): !RValue;
export fn mapObjIndexed(alloc: std.mem.Allocator, func: (RValue, &[]u8, RValue) => RValue, obj: RValue): !RValue;
export fn forEachObjIndexed(func: (RValue, &[]u8, RValue) => void, obj: RValue): RValue;
export fn mapKeys(alloc: std.mem.Allocator, func: (std.mem.Allocator, &[]u8) => &[]u8, obj: RValue): !RValue;
export class KeyMapEntry {
    old_key: &[]u8,
    new_key: &[]u8,
}

export fn renameKeys(alloc: std.mem.Allocator, key_map: &[]KeyMapEntry, obj: RValue): !RValue;
export fn filterObj(alloc: std.mem.Allocator, pred: (RValue) => bool, obj: RValue): !RValue;
export fn rejectObj(alloc: std.mem.Allocator, pred: (RValue) => bool, obj: RValue): !RValue;
export fn reduceObj(comptime Acc: type, reducer: (Acc, RValue, &[]u8) => Acc, init_acc: Acc, obj: RValue): Acc;
export fn rebuild(alloc: std.mem.Allocator, func: (std.mem.Allocator, &[]u8, RValue) => &[]ObjEntry, obj: RValue): !RValue;
export class PartialObjectFn {
    func: (RValue) => RValue,
    defaults: RValue,
    fn call(alloc: std.mem.Allocator, overrides: RValue): !RValue;
}

export fn partialObject(func: (RValue) => RValue, defaults: RValue): PartialObjectFn;
export fn identity(comptime T: type, x: T): T;
export fn identityV(x: RValue): RValue;
export fn AlwaysFn(comptime T: type): type;
export fn always(comptime T: type, value: T): AlwaysFn(T);
export class AlwaysV {
    value: RValue,
    fn call(): RValue;
    fn callWith(ignored: RValue): RValue;
}

export fn alwaysV(value: RValue): AlwaysV;
export fn applyTo(comptime A: type, comptime B: type, val: A, func: (A) => B): B;
export fn applyToV(val: RValue, func: (RValue) => RValue): RValue;
export fn call1(comptime A: type, comptime R: type, func: (A) => R, a: A): R;
export fn call2(comptime A: type, comptime B: type, comptime R: type, func: (A, B) => R, a: A, b: B): R;
export fn call3(comptime A: type, comptime B: type, comptime C: type, comptime R: type, func: (A, B, C) => R, a: A, b: B, c: C): R;
export fn apply(comptime A: type, comptime R: type, func: (&[]A) => R, args: &[]A): R;
export fn applyV(func: (&[]RValue) => RValue, args: &[]RValue): RValue;
export fn flip(comptime A: type, comptime B: type, comptime R: type, func: (A, B) => R, b: B, a: A): R;
export fn flipV(func: (RValue, RValue) => RValue, b: RValue, a: RValue): RValue;
export class FlippedV {
    func: (RValue, RValue) => RValue,
    fn call(a: RValue, b: RValue): RValue;
}

export fn makeFlipV(func: (RValue, RValue) => RValue): FlippedV;
export fn on(comptime A: type, comptime B: type, comptime R: type, binary_fn: (B, B) => R, unary_fn: (A) => B, a: A, b: A): R;
export fn onV(binary_fn: (RValue, RValue) => RValue, unary_fn: (RValue) => RValue, a: RValue, b: RValue): RValue;
export fn tap(comptime T: type, func: (T) => void, x: T): T;
export fn tapV(func: (RValue) => void, x: RValue): RValue;
export fn o(comptime A: type, comptime B: type, comptime C: type, f: (B) => C, g: (A) => B, x: A): C;
export fn oV(f: (RValue) => RValue, g: (RValue) => RValue, x: RValue): RValue;
export fn promap(comptime A: type, comptime B: type, comptime C: type, comptime D: type, pre: (A) => B, post: (C) => D, func: (B) => C, x: A): D;
export fn nAry(comptime A: type, comptime R: type, n: usize, func: (&[]A) => R, args: &[]A): R;
export fn unary(comptime A: type, comptime R: type, func: (&[]A) => R, args: &[]A): R;
export fn binary(comptime A: type, comptime R: type, func: (&[]A) => R, args: &[]A): R;
export fn nthArg(comptime T: type, n: i64, args: &[]T): T?;
export fn nthArgV(n: i64, args: &[]RValue): RValue;
export fn unapply2(comptime T: type, comptime R: type, func: (&[]T) => R, a: T, b: T): R;
export fn unapply3(comptime T: type, comptime R: type, func: (&[]T) => R, a: T, b: T, c: T): R;
export class PartialFnV {
    func: (&[]RValue) => RValue,
    bound: &[]RValue,
    fn call(alloc: std.mem.Allocator, rest: &[]RValue): !RValue;
}

export fn partial(func: (&[]RValue) => RValue, bound: &[]RValue): PartialFnV;
export class PartialRightFnV {
    func: (&[]RValue) => RValue,
    bound: &[]RValue,
    fn call(alloc: std.mem.Allocator, leading: &[]RValue): !RValue;
}

export fn partialRight(func: (&[]RValue) => RValue, bound: &[]RValue): PartialRightFnV;
export class Curried2V {
    func: (RValue, RValue) => RValue,
    arg1: RValue,
    arg2: RValue,
    fn apply1(v: RValue): Curried2V;
    fn eval1(v: RValue): RValue;
    fn call2(a: RValue, b: RValue): RValue;
}

export fn curry2(func: (RValue, RValue) => RValue): Curried2V;
export class CurriedNV {
    arity: usize,
    func: (&[]RValue) => RValue,
    collected: &[]RValue,
    fn applyArgs(alloc: std.mem.Allocator, new_args: &[]RValue): !CurriedNV;
    fn isReady(): bool;
    fn eval(): RValue?;
}

export fn curryN(arity: usize, func: (&[]RValue) => RValue): CurriedNV;
export fn curry(arity: usize, func: (&[]RValue) => RValue): CurriedNV;
export fn uncurryN(c: CurriedNV, args: &[]RValue): RValue;
export class ThunkV {
    func: (&[]RValue) => RValue,
    args: &[]RValue,
    fn run(): RValue;
}

export fn thunkify(func: (&[]RValue) => RValue, args: &[]RValue): ThunkV;
export class BoundFnV {
    ctx: RValue,
    func: (RValue, RValue) => RValue,
    fn call(arg: RValue): RValue;
}

export fn bind(func: (RValue, RValue) => RValue, ctx: RValue): BoundFnV;
export fn pipe(comptime T: type, fns: &[](T) => T, init_val: T): T;
export fn pipeV(fns: &[](RValue) => RValue, init_val: RValue): RValue;
export fn flow(comptime T: type, seed: T, fns: &[](T) => T): T;
export fn pipe2(comptime A: type, comptime B: type, comptime C: type, x: A, f1: (A) => B, f2: (B) => C): C;
export fn pipe3(comptime A: type, comptime B: type, comptime C: type, comptime D: type, x: A, f1: (A) => B, f2: (B) => C, f3: (C) => D): D;
export fn pipe4(comptime A: type, comptime B: type, comptime C: type, comptime D: type, comptime E: type, x: A, f1: (A) => B, f2: (B) => C, f3: (C) => D, f4: (D) => E): E;
export fn pipeWith(comptime T: type, xf: ((T) => T, T) => T, fns: &[](T) => T, init_val: T): T;
export fn compose(comptime T: type, fns: &[](T) => T, init_val: T): T;
export fn composeV(fns: &[](RValue) => RValue, init_val: RValue): RValue;
export fn compose2(comptime A: type, comptime B: type, comptime C: type, f1: (B) => C, f2: (A) => B, x: A): C;
export fn compose3(comptime A: type, comptime B: type, comptime C: type, comptime D: type, f1: (C) => D, f2: (B) => C, f3: (A) => B, x: A): D;
export fn composeWith(comptime T: type, xf: ((T) => T, T) => T, fns: &[](T) => T, init_val: T): T;
export fn converge(comptime In: type, comptime BranchOut: type, comptime Out: type, alloc: std.mem.Allocator, after: (&[]BranchOut) => Out, branches: &[](In) => BranchOut, input: In): !Out;
export fn converge2(comptime In: type, comptime B1: type, comptime B2: type, comptime Out: type, after: (B1, B2) => Out, b1: (In) => B1, b2: (In) => B2, input: In): Out;
export fn converge3(comptime In: type, comptime B1: type, comptime B2: type, comptime B3: type, comptime Out: type, after: (B1, B2, B3) => Out, b1: (In) => B1, b2: (In) => B2, b3: (In) => B3, input: In): Out;
export fn juxt(comptime In: type, comptime Out: type, alloc: std.mem.Allocator, fns: &[](In) => Out, input: In): ![]Out;
export fn juxtV(alloc: std.mem.Allocator, fns: &[](RValue) => RValue, input: RValue): ![]RValue;
export fn useWith2(comptime A: type, comptime B: type, comptime A2: type, comptime B2: type, comptime R: type, func: (A2, B2) => R, t1: (A) => A2, t2: (B) => B2, a: A, b: B): R;
export fn useWith3(comptime A: type, comptime B: type, comptime C: type, comptime A2: type, comptime B2: type, comptime C2: type, comptime R: type, func: (A2, B2, C2) => R, t1: (A) => A2, t2: (B) => B2, t3: (C) => C2, a: A, b: B, c: C): R;
export fn OnceFn(comptime In: type, comptime Out: type): type;
export fn once(comptime In: type, comptime Out: type, func: (In) => Out): OnceFn(In, Out);
export fn MemoEntry(comptime Out: type): type;
export fn MemoizedFn(comptime In: type, comptime Out: type): type;
export fn memoizeWith(comptime In: type, comptime Out: type, key_fn: (In) => &[]u8, func: (In) => Out): MemoizedFn(In, Out);
export fn tryCatch(comptime A: type, comptime R: type, tryer: (A) => R ! AnyErr, catcher: (A) => R, x: A): R;
export fn lift2(comptime A: type, comptime B: type, comptime R: type, alloc: std.mem.Allocator, func: (A, B) => R, xs: &[]A, ys: &[]B): ![]R;
export fn lift3(comptime A: type, comptime B: type, comptime C: type, comptime R: type, alloc: std.mem.Allocator, func: (A, B, C) => R, xs: &[]A, ys: &[]B, zs: &[]C): ![]R;
export fn addIndexMap(comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: (A, usize, &[]A) => B, list: &[]A): ![]B;
export fn addIndexRightReduce(comptime A: type, comptime Acc: type, func: (A, Acc, usize, &[]A) => Acc, init_acc: Acc, list: &[]A): Acc;
export fn andThenOpt(comptime A: type, comptime B: type, func: (A) => B?, opt: A?): B?;
export fn otherwiseOpt(comptime T: type, fallback_fn: () => T, opt: T?): T;
export fn eqResult(a: RValue, b: RValue): bool;
export enum LensKind {
    Prop,
    Index,
    Path,
    Custom
}

export class Lens {
    kind: LensKind,
    prop_key: &[]u8,
    index_pos: i64,
    path_segs: &[]PathSegment,
    custom_get: ((RValue) => RValue)?,
    custom_set: ((std.mem.Allocator, RValue, RValue) => RValue ! AnyErr)?,
    fn get(target: RValue): RValue;
    fn put(alloc: std.mem.Allocator, val: RValue, target: RValue): !RValue;
    fn modifyWith(alloc: std.mem.Allocator, func: (RValue) => RValue, target: RValue): !RValue;
}

export fn lens(getter: (RValue) => RValue, setter: (std.mem.Allocator, RValue, RValue) => RValue ! AnyErr): Lens;
export fn lensProp(key: &[]u8): Lens;
export fn lensIndex(idx: i64): Lens;
export fn lensPath(segments: &[]PathSegment): Lens;
export fn lensPathKeys(alloc: std.mem.Allocator, keys_list: &[]&[]u8): !Lens;
export fn view(l: Lens, target: RValue): RValue;
export fn viewOr(fallback: RValue, l: Lens, target: RValue): RValue;
export fn set(alloc: std.mem.Allocator, l: Lens, val: RValue, target: RValue): !RValue;
export fn over(alloc: std.mem.Allocator, l: Lens, func: (RValue) => RValue, target: RValue): !RValue;
export fn isLensDefined(l: Lens, target: RValue): bool;
export class ComposedLens {
    outer: Lens,
    inner: Lens,
    fn get(target: RValue): RValue;
    fn put(alloc: std.mem.Allocator, val: RValue, target: RValue): !RValue;
    fn modifyWith(alloc: std.mem.Allocator, func: (RValue) => RValue, target: RValue): !RValue;
}

export fn composeLens(outer: Lens, inner: Lens): ComposedLens;
export fn viewComposed(cl: ComposedLens, target: RValue): RValue;
export fn setComposed(alloc: std.mem.Allocator, cl: ComposedLens, val: RValue, target: RValue): !RValue;
export fn overComposed(alloc: std.mem.Allocator, cl: ComposedLens, func: (RValue) => RValue, target: RValue): !RValue;
export fn viewLensChain(lenses: &[]Lens, target: RValue): RValue;
export fn setLensChain(alloc: std.mem.Allocator, lenses: &[]Lens, val: RValue, target: RValue): !RValue;
export fn overLensChain(alloc: std.mem.Allocator, lenses: &[]Lens, func: (RValue) => RValue, target: RValue): !RValue;
export fn TypedLens(comptime S: type, comptime A: type): type;
export fn makeTypedLens(comptime S: type, comptime A: type, getter: (S) => A, setter: (A, S) => S): TypedLens(S, A);
export fn viewTyped(comptime S: type, comptime A: type, l: TypedLens(S, A), target: S): A;
export fn setTyped(comptime S: type, comptime A: type, l: TypedLens(S, A), val: A, target: S): S;
export fn overTyped(comptime S: type, comptime A: type, l: TypedLens(S, A), func: (A) => A, target: S): S;
export fn viewEntryProp(key: &[]u8, entries: &[]ObjEntry): RValue;
export enum XfKind {
    Map,
    Filter,
    Reject,
    Take,
    TakeWhile,
    Drop,
    DropWhile,
    DropRepeats,
    DropRepeatsWith,
    Cat,
    MapCat
}

export class TransducerOp {
    kind: XfKind,
    map_fn: ((RValue) => RValue)?,
    pred_fn: ((RValue) => bool)?,
    eq_fn: ((RValue, RValue) => bool)?,
    count_limit: usize,
}

export fn mapXf(func: (RValue) => RValue): TransducerOp;
export fn filterXf(pred: (RValue) => bool): TransducerOp;
export fn rejectXf(pred: (RValue) => bool): TransducerOp;
export fn takeXf(n: usize): TransducerOp;
export fn takeWhileXf(pred: (RValue) => bool): TransducerOp;
export fn dropXf(n: usize): TransducerOp;
export fn dropWhileXf(pred: (RValue) => bool): TransducerOp;
export fn dropRepeatsXf(): TransducerOp;
export fn dropRepeatsWithXf(eq_fn: (RValue, RValue) => bool): TransducerOp;
export fn catXf(): TransducerOp;
export fn mapcatXf(func: (RValue) => RValue): TransducerOp;
export fn transduce(comptime Acc: type, alloc: std.mem.Allocator, ops: &[]TransducerOp, reducer: (Acc, RValue) => Acc, init_acc: Acc, list: &[]RValue): !Acc;
export fn transduceV(alloc: std.mem.Allocator, ops: &[]TransducerOp, reducer: (RValue, RValue) => RValue, init_acc: RValue, list: &[]RValue): !RValue;
export fn intoList(alloc: std.mem.Allocator, ops: &[]TransducerOp, list: &[]RValue): ![]RValue;
export fn intoStr(alloc: std.mem.Allocator, ops: &[]TransducerOp, list: &[]RValue): ![]u8;
export fn intoObj(alloc: std.mem.Allocator, ops: &[]TransducerOp, list: &[]RValue): !RValue;
export fn into(alloc: std.mem.Allocator, accumulator: RValue, ops: &[]TransducerOp, list: &[]RValue): !RValue;
export fn composeXf(alloc: std.mem.Allocator, first: &[]TransducerOp, second: &[]TransducerOp): ![]TransducerOp;
export class EqualsOp {
    expected: RValue,
    fn call(actual: RValue): bool;
}

export fn equalsWith(expected: RValue): EqualsOp;
export class GtOp {
    bound: RValue,
    fn call(x: RValue): bool;
}

export fn gtThan(bound: RValue): GtOp;
export class GteOp {
    bound: RValue,
    fn call(x: RValue): bool;
}

export fn gteThan(bound: RValue): GteOp;
export class LtOp {
    bound: RValue,
    fn call(x: RValue): bool;
}

export fn ltThan(bound: RValue): LtOp;
export class LteOp {
    bound: RValue,
    fn call(x: RValue): bool;
}

export fn lteThan(bound: RValue): LteOp;
export class PropEqOp {
    key: &[]u8,
    expected: RValue,
    fn call(obj: RValue): bool;
}

export fn propEqWith(expected: RValue, key: &[]u8): PropEqOp;
export class PathEqOp {
    segments: &[]PathSegment,
    expected: RValue,
    fn call(obj: RValue): bool;
}

export fn pathEqWith(expected: RValue, segments: &[]PathSegment): PathEqOp;
export class HasOp {
    key: &[]u8,
    fn call(obj: RValue): bool;
}

export fn hasKey(key: &[]u8): HasOp;
export class HasPathOp {
    segments: &[]PathSegment,
    fn call(obj: RValue): bool;
}

export fn hasPathOf(segments: &[]PathSegment): HasPathOp;
export class IncludesOp {
    target: RValue,
    fn call(container: RValue): bool;
}

export fn includesOf(target: RValue): IncludesOp;
export class StartsWithOp {
    prefix_str: &[]u8,
    prefix_list: &[]RValue,
    is_str: bool,
    fn call(target: RValue): bool;
}

export fn startsWithStrOp(prefix: &[]u8): StartsWithOp;
export fn startsWithListOp(prefix: &[]RValue): StartsWithOp;
export class EndsWithOp {
    suffix_str: &[]u8,
    suffix_list: &[]RValue,
    is_str: bool,
    fn call(target: RValue): bool;
}

export fn endsWithStrOp(suffix: &[]u8): EndsWithOp;
export fn endsWithListOp(suffix: &[]RValue): EndsWithOp;
export class TestPatternOp {
    pattern: &[]u8,
    fn call(text: &[]u8): bool;
    fn callV(v: RValue): bool;
}

export fn testWith(pattern: &[]u8): TestPatternOp;
export class WhereOp {
    spec: &[]WhereRule,
    fn call(obj: RValue): bool;
}

export fn whereWith(spec: &[]WhereRule): WhereOp;
export class WhereAnyOp {
    spec: &[]WhereRule,
    fn call(obj: RValue): bool;
}

export fn whereAnyWith(spec: &[]WhereRule): WhereAnyOp;
export class WhereEqOp {
    spec: RValue,
    fn call(obj: RValue): bool;
}

export fn whereEqWith(spec: RValue): WhereEqOp;
export class PropOp {
    key: &[]u8,
    fn call(obj: RValue): RValue;
}

export fn propOf(key: &[]u8): PropOp;
export class PropOrOp {
    fallback: RValue,
    key: &[]u8,
    fn call(obj: RValue): RValue;
}

export fn propOrOf(fallback: RValue, key: &[]u8): PropOrOp;
export class PathOp {
    segments: &[]PathSegment,
    fn call(obj: RValue): RValue;
}

export fn pathOf(segments: &[]PathSegment): PathOp;
export class PathOrOp {
    fallback: RValue,
    segments: &[]PathSegment,
    fn call(obj: RValue): RValue;
}

export fn pathOrOf(fallback: RValue, segments: &[]PathSegment): PathOrOp;
export class DefaultToOp {
    fallback: RValue,
    fn call(v: RValue): RValue;
}

export fn defaultToWith(fallback: RValue): DefaultToOp;
export class ClampOp {
    min_v: RValue,
    max_v: RValue,
    fn call(v: RValue): RValue;
}

export fn clampWith(min_v: RValue, max_v: RValue): ClampOp;
export class PickOp {
    names: &[]&[]u8,
    fn call(alloc: std.mem.Allocator, obj: RValue): !RValue;
}

export fn pickWith(names: &[]&[]u8): PickOp;
export class PickAllOp {
    names: &[]&[]u8,
    fn call(alloc: std.mem.Allocator, obj: RValue): !RValue;
}

export fn pickAllWith(names: &[]&[]u8): PickAllOp;
export class OmitOp {
    names: &[]&[]u8,
    fn call(alloc: std.mem.Allocator, obj: RValue): !RValue;
}

export fn omitWith(names: &[]&[]u8): OmitOp;
export class AssocOp {
    key: &[]u8,
    val: RValue,
    fn call(alloc: std.mem.Allocator, obj: RValue): !RValue;
}

export fn assocWith(key: &[]u8, val: RValue): AssocOp;
export class AssocPathOp {
    segments: &[]PathSegment,
    val: RValue,
    fn call(alloc: std.mem.Allocator, obj: RValue): !RValue;
}

export fn assocPathWith(segments: &[]PathSegment, val: RValue): AssocPathOp;
export class DissocOp {
    key: &[]u8,
    fn call(alloc: std.mem.Allocator, obj: RValue): !RValue;
}

export fn dissocWith(key: &[]u8): DissocOp;
export class DissocPathOp {
    segments: &[]PathSegment,
    fn call(alloc: std.mem.Allocator, obj: RValue): !RValue;
}

export fn dissocPathWith(segments: &[]PathSegment): DissocPathOp;
export class EvolveOp {
    rules: &[]EvolveRule,
    fn call(alloc: std.mem.Allocator, obj: RValue): !RValue;
}

export fn evolveWith(rules: &[]EvolveRule): EvolveOp;
export class RenameKeysOp {
    key_map: &[]KeyMapEntry,
    fn call(alloc: std.mem.Allocator, obj: RValue): !RValue;
}

export fn renameKeysWith(key_map: &[]KeyMapEntry): RenameKeysOp;
export class MergeLeftOp {
    left: RValue,
    fn call(alloc: std.mem.Allocator, right: RValue): !RValue;
}

export fn mergeLeftWith(left: RValue): MergeLeftOp;
export class MergeRightOp {
    left: RValue,
    fn call(alloc: std.mem.Allocator, right: RValue): !RValue;
}

export fn mergeRightWith(left: RValue): MergeRightOp;
export class MergeDeepLeftOp {
    left: RValue,
    fn call(alloc: std.mem.Allocator, right: RValue): !RValue;
}

export fn mergeDeepLeftWith(left: RValue): MergeDeepLeftOp;
export class MergeDeepRightOp {
    left: RValue,
    fn call(alloc: std.mem.Allocator, right: RValue): !RValue;
}

export fn mergeDeepRightWith(left: RValue): MergeDeepRightOp;
export class SliceOp {
    start_idx: i64,
    end_idx: i64,
    fn call(list: &[]RValue): &[]RValue;
}

export fn sliceWith(start_idx: i64, end_idx: i64): SliceOp;
export class TakeOp {
    n: i64,
    fn call(list: &[]RValue): &[]RValue;
}

export fn takeWith(n: i64): TakeOp;
export class TakeLastOp {
    n: i64,
    fn call(list: &[]RValue): &[]RValue;
}

export fn takeLastWith(n: i64): TakeLastOp;
export class DropOp {
    n: i64,
    fn call(list: &[]RValue): &[]RValue;
}

export fn dropWith(n: i64): DropOp;
export class DropLastOp {
    n: i64,
    fn call(list: &[]RValue): &[]RValue;
}

export fn dropLastWith(n: i64): DropLastOp;
export class NthOp {
    idx: i64,
    fn call(list: &[]RValue): RValue;
}

export fn nthWith(idx: i64): NthOp;
export class PluckOp {
    key: &[]u8,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn pluckWith(key: &[]u8): PluckOp;
export class ProjectOp {
    props_list: &[]&[]u8,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn projectWith(props_list: &[]&[]u8): ProjectOp;
export class AppendOp {
    el: RValue,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn appendWith(el: RValue): AppendOp;
export class PrependOp {
    el: RValue,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn prependWith(el: RValue): PrependOp;
export class SplitOp {
    sep: &[]u8,
    fn call(alloc: std.mem.Allocator, s: &[]u8): ![]&[]u8;
}

export fn splitWith(sep: &[]u8): SplitOp;
export class JoinOp {
    sep: &[]u8,
    fn call(alloc: std.mem.Allocator, parts: &[]&[]u8): ![]u8;
}

export fn joinWith(sep: &[]u8): JoinOp;
export class ReplaceOp {
    pattern: &[]u8,
    replacement: &[]u8,
    global: bool,
    fn call(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
}

export fn replaceWith(pattern: &[]u8, replacement: &[]u8): ReplaceOp;
export fn replaceAllWith(pattern: &[]u8, replacement: &[]u8): ReplaceOp;
export class IntersperseOp {
    sep: RValue,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn intersperseWith(sep: RValue): IntersperseOp;
export class WithoutOp {
    exclude: &[]RValue,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn withoutWith(exclude: &[]RValue): WithoutOp;
export class MapOp {
    func: (RValue) => RValue,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn mapWith(func: (RValue) => RValue): MapOp;
export class FilterOp {
    pred: (RValue) => bool,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn filterWith(pred: (RValue) => bool): FilterOp;
export class RejectOp {
    pred: (RValue) => bool,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn rejectWith(pred: (RValue) => bool): RejectOp;
export class FindOp {
    pred: (RValue) => bool,
    fn call(list: &[]RValue): RValue?;
}

export fn findWith(pred: (RValue) => bool): FindOp;
export class SortByOp {
    key_fn: (RValue) => RValue,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn sortByWith(key_fn: (RValue) => RValue): SortByOp;
export class GroupByOp {
    key_fn: (RValue) => &[]u8,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): !RValue;
}

export fn groupByWith(key_fn: (RValue) => &[]u8): GroupByOp;
export class CountByOp {
    key_fn: (RValue) => &[]u8,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): !RValue;
}

export fn countByWith(key_fn: (RValue) => &[]u8): CountByOp;
export class UniqByOp {
    key_fn: (RValue) => RValue,
    fn call(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
}

export fn uniqByWith(key_fn: (RValue) => RValue): UniqByOp;
export class ReduceOp {
    reducer: (RValue, RValue) => RValue,
    init_acc: RValue,
    fn call(list: &[]RValue): RValue;
}

export fn reduceWith(reducer: (RValue, RValue) => RValue, init_acc: RValue): ReduceOp;
export class RPipe {
    alloc: std.mem.Allocator,
    val: RValue,
    fn start(alloc: std.mem.Allocator, initial: RValue): RPipe;
    fn value(): RValue;
    fn pipeProp(key: &[]u8): RPipe;
    fn pipePath(segments: &[]PathSegment): RPipe;
    fn pipeDefaultTo(fallback: RValue): RPipe;
    fn pipeAssoc(key: &[]u8, v: RValue): !RPipe;
    fn pipeDissoc(key: &[]u8): !RPipe;
    fn pipePick(names: &[]&[]u8): !RPipe;
    fn pipeOmit(names: &[]&[]u8): !RPipe;
    fn pipeMergeRight(other: RValue): !RPipe;
    fn pipeMergeDeepRight(other: RValue): !RPipe;
    fn pipeEvolve(rules: &[]EvolveRule): !RPipe;
    fn pipeView(l: Lens): RPipe;
    fn pipeSet(l: Lens, v: RValue): !RPipe;
    fn pipeOver(l: Lens, func: (RValue) => RValue): !RPipe;
    fn pipeMap(func: (RValue) => RValue): !RPipe;
    fn pipeFilter(pred: (RValue) => bool): !RPipe;
    fn pipeReject(pred: (RValue) => bool): !RPipe;
    fn pipeTake(n: i64): RPipe;
    fn pipeDrop(n: i64): RPipe;
    fn pipeSlice(start_idx: i64, end_idx: i64): RPipe;
    fn pipeReverse(): !RPipe;
    fn pipeUniq(): !RPipe;
    fn pipeFlatten(): !RPipe;
    fn pipeUnnest(): !RPipe;
    fn pipePluck(key: &[]u8): !RPipe;
    fn pipeConcat(other: RValue): !RPipe;
    fn pipeRepeat(n: usize): !RPipe;
    fn pipeApply(func: (RValue) => RValue): RPipe;
}

export fn cmpOp(a: RValue, b: RValue): i32;
export fn Maybe(comptime T: type): type;
export fn mapMaybe(comptime A: type, comptime B: type, func: (A) => B, m: Maybe(A)): Maybe(B);
export fn chainMaybe(comptime A: type, comptime B: type, func: (A) => Maybe(B), m: Maybe(A)): Maybe(B);
export fn foldMaybe(comptime A: type, comptime R: type, on_nothing: () => R, on_just: (A) => R, m: Maybe(A)): R;
export fn sequenceMaybe(comptime T: type, alloc: std.mem.Allocator, list: &[]Maybe(T)): !Maybe([]T);
export fn traverseMaybe(comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: (A) => Maybe(B), list: &[]A): !Maybe([]B);
export fn Either(comptime L: type, comptime R: type): type;
export fn mapEither(comptime L: type, comptime A: type, comptime B: type, func: (A) => B, e: Either(L, A)): Either(L, B);
export fn bimapEither(comptime L1: type, comptime R1: type, comptime L2: type, comptime R2: type, f_left: (L1) => L2, f_right: (R1) => R2, e: Either(L1, R1)): Either(L2, R2);
export fn chainEither(comptime L: type, comptime A: type, comptime B: type, func: (A) => Either(L, B), e: Either(L, A)): Either(L, B);
export fn foldEither(comptime L: type, comptime R: type, comptime Out: type, on_left: (L) => Out, on_right: (R) => Out, e: Either(L, R)): Out;
export fn sequenceEither(comptime L: type, comptime R: type, alloc: std.mem.Allocator, list: &[]Either(L, R)): !Either(L, []R);
export fn traverseEither(comptime L: type, comptime A: type, comptime B: type, alloc: std.mem.Allocator, func: (A) => Either(L, B), list: &[]A): !Either(L, []B);
export class RSet {
    entries: std.ArrayList(SetBucketEntry),
    fn init(): RSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn has(item: RValue): bool;
    fn add(_: auto, alloc: std.mem.Allocator, item: RValue): !bool;
    fn toSlice(alloc: std.mem.Allocator): ![]RValue;
}

export fn uniqFastV(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
export fn differenceFastV(alloc: std.mem.Allocator, first: &[]RValue, second: &[]RValue): ![]RValue;
export fn intersectionFastV(alloc: std.mem.Allocator, first: &[]RValue, second: &[]RValue): ![]RValue;
export fn unionFastV(alloc: std.mem.Allocator, first: &[]RValue, second: &[]RValue): ![]RValue;
export class MethodHandler {
    name: &[]u8,
    arity: usize,
    handler: (RValue, &[]RValue) => RValue,
}

export fn invoker(registry: &[]MethodHandler, arity: usize, method_name: &[]u8, args: &[]RValue, target: RValue): RValue;
export fn ConstructorN(comptime Out: type): type;
export fn constructN(comptime Out: type, arity: usize, ctor: (&[]RValue) => Out): ConstructorN(Out);
export fn construct(comptime Out: type, arity: usize, ctor: (&[]RValue) => Out): ConstructorN(Out);
export fn naturalSortAsc(alloc: std.mem.Allocator, list: &[]&[]u8): ![]&[]u8;
export fn naturalSortDesc(alloc: std.mem.Allocator, list: &[]&[]u8): ![]&[]u8;
export fn sortObjectKeys(alloc: std.mem.Allocator, obj: RValue): !RValue;
export fn sortValuesAsc(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
export fn sortValuesDesc(alloc: std.mem.Allocator, list: &[]RValue): ![]RValue;
export fn apertureV(alloc: std.mem.Allocator, n: usize, list: &[]RValue): ![]RValue;
export fn splitEveryV(alloc: std.mem.Allocator, n: usize, list: &[]RValue): ![]RValue;
