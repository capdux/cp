import {
    RValue,
    ValueKind,
    ObjEntry,
    PathSegment,
    __,
    typeOf,
    is,
    isNil,
    isNotNil,
    isEmpty,
    isNotEmpty,
    empty,
    defaultTo,
    identical,
    equals,
    clone,
    toString,
    makeEntry,
    reduced,
    isReduced,
    unreduced,
    listFromI64,
    // Math
    add,
    addI64,
    subtract,
    multiply,
    divide,
    modulo,
    mathMod,
    negate,
    inc,
    decVal,
    sum,
    product,
    mean,
    median,
    range,
    // Logic
    alwaysTrue,
    alwaysFalse,
    andOp,
    orOp,
    not,
    xor,
    both,
    either,
    complement,
    allPass,
    anyPass,
    CondBranchI64,
    condI64,
    ifElse,
    when,
    unless,
    until,
    propSatisfies,
    pathSatisfies,
    // Relation
    gt,
    lt,
    min,
    max,
    clamp,
    eqBy,
    ascend,
    descend,
    compareNatural,
    sortWith,
    innerJoin,
    difference,
    symmetricDifference,
    intersection,
    unionList,
    propEq,
    pathEq,
    countIf,
    countBy,
    // String
    trimStr,
    toLowerStr,
    toUpperStr,
    split,
    joinStr,
    replace,
    replaceAll,
    testPattern,
    matchStr,
    matchAll,
    reverseStr,
    sliceStr,
    // List Core & Ops
    head,
    tail,
    initList,
    lastItem,
    nth,
    append,
    prepend,
    slice,
    take,
    takeLast,
    drop,
    dropLast,
    dropRepeats,
    reverse,
    adjust,
    update,
    moveItem,
    swap,
    mapList,
    filter,
    reject,
    reduce,
    reduceRight,
    reduceWhile,
    scan,
    flatten,
    unnest,
    zip,
    zipWith,
    zipObj,
    transpose,
    aperture,
    splitAt,
    splitEvery,
    groupBy,
    partition,
    pluck,
    sortBy,
    uniq,
    without,
    intersperse,
    // Object Core & Ops
    prop,
    propOr,
    path,
    pathOr,
    has,
    hasPath,
    assoc,
    assocPath,
    dissoc,
    dissocPath,
    keys,
    values,
    fromPairs,
    pick,
    omit,
    mergeDeepRight,
    EvolveRule,
    evolve,
    WhereRule,
    where,
    whereEq,
    invert,
    KeyMapEntry,
    renameKeys,
    // Lenses
    lensProp,
    lensIndex,
    lensPath,
    view,
    set,
    over,
    composeLens,
    // Function
    identity,
    always,
    flip,
    pipe,
    pipe3,
    compose,
    converge,
    converge2,
    juxt,
    once,
    memoizeWith,
    curry2,
    curryN,
    // Transducers
    TransducerOp,
    mapXf,
    filterXf,
    takeXf,
    dropXf,
    dropRepeatsXf,
    catXf,
    transduce,
    transduceV,
    into,
    intoList,
    intoStr,
    intoObj,
    // Curried & Fantasy
    RPipe,
    Maybe,
    mapMaybe,
    Either,
    mapEither,
    RSet,
    uniqFastV,
    naturalSortAsc,
} from "../../packages/ramda/src/index.cp";
const std = @import("std");

fn isEven(x: i64): bool { return @mod(x, 2) == 0; }
fn isPositive(x: i64): bool { return x > 0; }
fn isLt10(x: i64): bool { return x < 10; }
fn isGt100(x: i64): bool { return x > 100; }
fn doubleI64(x: i64): i64 { return x * 2; }
fn incI64Fn(x: i64): i64 { return x + 1; }
fn squareI64(x: i64): i64 { return x * x; }
fn subI64(a: i64, b: i64): i64 { return a - b; }
fn sumAccI64(acc: i64, x: i64): i64 { return acc + x; }
fn sumAccBelow10(acc: i64, x: i64): bool { return acc + x < 10; }
fn parityKey(x: i64): []const u8 { return if (@mod(x, 2) == 0) "even" else "odd"; }
fn absKey(x: i64): i64 { return if (x < 0) -x else x; }
fn divF64(a: f64, b: f64): f64 { return a / b; }
fn sumSliceF64(xs: []const f64): f64 { return sum(xs); }
fn lenSliceF64(xs: []const f64): f64 { return @floatFromInt(xs.len); }
fn sumSliceI64(xs: []const i64): i64 {
    let total: i64 = 0;
    let i: usize = 0;
    while (i < xs.len) : (i += 1) { total += xs[i]; }
    return total;
}

fn keyFromI64(x: i64): []const u8 {
    if (x == 1) return "1";
    if (x == 2) return "2";
    if (x == 3) return "3";
    return "other";
}

struct Person {
    name: []const u8,
    age: i64,
}

fn cmpPersonAgeAsc(a: Person, b: Person): i32 {
    return ascend(Person, i64, personAge, a, b);
}

fn cmpPersonNameAsc(a: Person, b: Person): i32 {
    const ord = std.mem.order(u8, a.name, b.name);
    return switch (ord) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

fn personAge(p: Person): i64 { return p.age; }
fn personMatchesId(p: Person, age_id: i64): bool { return p.age == age_id; }

fn isPosV(v: RValue): bool {
    if (n := v.asInt()) return n > 0;
    return false;
}

fn isEvenV(v: RValue): bool {
    if (n := v.asInt()) return @mod(n, 2) == 0;
    return false;
}

fn incVFn(v: RValue): RValue {
    if (n := v.asInt()) return RValue.fromInt(n + 1);
    return v;
}

fn doubleVFn(v: RValue): RValue {
    if (n := v.asInt()) return RValue.fromInt(n * 2);
    return v;
}

fn addVFn(a: RValue, b: RValue): RValue {
    return RValue.fromInt((a.asInt() ?? 0) + (b.asInt() ?? 0));
}

fn sumArgsV(args: []const RValue): RValue {
    let total: i64 = 0;
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        total += args[i].asInt() ?? 0;
    }
    return RValue.fromInt(total);
}

fn sumAccRV(acc: i64, v: RValue): i64 {
    return acc + (v.asInt() ?? 0);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    // 1. Math
    try std.testing.expectEqual(@as(f64, 7.5), add(2.5, 5.0));
    try std.testing.expectEqual(@as(i64, 15), addI64(10, 5));
    try std.testing.expectEqual(@as(f64, 6.0), subtract(10.0, 4.0));
    try std.testing.expectEqual(@as(f64, 12.0), multiply(3.0, 4.0));
    try std.testing.expectEqual(@as(f64, 2.5), divide(5.0, 2.0));
    try std.testing.expectEqual(@as(i64, -1), modulo(-7, 3).?);
    try std.testing.expectEqual(@as(i64, 2), mathMod(-7, 3).?);
    try std.testing.expectEqual(@as(f64, -5.0), negate(5.0));
    try std.testing.expectEqual(@as(f64, 11.0), inc(10.0));
    try std.testing.expectEqual(@as(f64, 9.0), decVal(10.0));
    const fnums: [4]f64 = [ 2.0, 4.0, 6.0, 8.0 ];
    try std.testing.expectEqual(@as(f64, 20.0), sum(&fnums));
    try std.testing.expectEqual(@as(f64, 384.0), product(&fnums));
    try std.testing.expectEqual(@as(f64, 5.0), mean(&fnums));
    try std.testing.expectEqual(@as(f64, 5.0), try median(alloc, &fnums));
    const rng = try range(alloc, 1, 5);
    try std.testing.expectEqual(@as(usize, 4), rng.len);
    try std.testing.expectEqual(@as(i64, 1), rng[0]);
    try std.testing.expectEqual(@as(i64, 4), rng[3]);

    // 2. Logic & Type
    try std.testing.expect(alwaysTrue());
    try std.testing.expect(!alwaysFalse());
    try std.testing.expect(andOp(true, true));
    try std.testing.expect(!andOp(true, false));
    try std.testing.expect(orOp(false, true));
    try std.testing.expect(not(false));
    try std.testing.expect(xor(true, false));
    try std.testing.expect(!xor(true, true));
    try std.testing.expect(both(i64, isEven, isPositive, 4));
    try std.testing.expect(!both(i64, isEven, isPositive, -4));
    try std.testing.expect(either(i64, isEven, isPositive, 3));
    try std.testing.expect(complement(i64, isEven, 3));
    const preds_all: [2](fn (i64) bool) = [ isPositive, isLt10 ];
    try std.testing.expect(allPass(i64, &preds_all, 5));
    try std.testing.expect(!allPass(i64, &preds_all, 12));
    try std.testing.expect(anyPass(i64, &preds_all, -3));
    const branches: [2]CondBranchI64 = [
        CondBranchI64{ pred: isEven, transform: doubleI64 },
        CondBranchI64{ pred: isPositive, transform: incI64Fn },
    ];
    try std.testing.expectEqual(@as(i64, 8), condI64(&branches, 4).?);
    try std.testing.expectEqual(@as(i64, 6), condI64(&branches, 5).?);
    try std.testing.expectEqual(@as(i64, 10), ifElse(i64, i64, isEven, doubleI64, incI64Fn, 5) - 0 + 4);
    try std.testing.expectEqual(@as(i64, 8), when(i64, isEven, doubleI64, 4));
    try std.testing.expectEqual(@as(i64, 5), when(i64, isEven, doubleI64, 5));
    try std.testing.expectEqual(@as(i64, 10), unless(i64, isEven, doubleI64, 5));
    try std.testing.expectEqual(@as(i64, 128), until(i64, isGt100, doubleI64, 1));
    try std.testing.expectEqualStrings("Number", typeOf(RValue.fromInt(42)));
    try std.testing.expect(is(.Int, RValue.fromFloat(3.5)));
    try std.testing.expect(isNil(RValue.nil()));
    try std.testing.expect(isNotNil(RValue.fromInt(0)));
    try std.testing.expect(isEmpty(RValue.fromStr("")));
    try std.testing.expect(isNotEmpty(RValue.fromStr("x")));
    try std.testing.expect(equals(RValue.fromInt(99), defaultTo(RValue.fromInt(99), RValue.nil())));

    // 3. Relation
    const obj_a_entries: [2]ObjEntry = [ makeEntry("a", RValue.fromInt(1)), makeEntry("b", RValue.fromStr("hi")) ];
    const obj_b_entries: [2]ObjEntry = [ makeEntry("b", RValue.fromStr("hi")), makeEntry("a", RValue.fromInt(1)) ];
    try std.testing.expect(equals(RValue.fromObj(&obj_a_entries), RValue.fromObj(&obj_b_entries)));
    try std.testing.expect(!identical(RValue.fromObj(&obj_a_entries), RValue.fromObj(&obj_b_entries)));
    try std.testing.expectEqual(@as(i64, 10), clamp(i64, 0, 10, 42));
    try std.testing.expectEqual(@as(i64, 0), clamp(i64, 0, 10, -5));
    try std.testing.expect(eqBy(i64, i64, absKey, -5, 5));
    try std.testing.expect(gt(i64, 5, 3));
    try std.testing.expect(lt(i64, 2, 7));
    try std.testing.expectEqual(@as(i64, 2), min(i64, 2, 7));
    try std.testing.expectEqual(@as(i64, 7), max(i64, 2, 7));
    try std.testing.expect(compareNatural("item2", "item10") < 0);

    const people: [3]Person = [
        Person{ name: "clara", age: 40 },
        Person{ name: "bob", age: 30 },
        Person{ name: "alice", age: 30 },
    ];
    const cmps: [2](fn (Person, Person) i32) = [ cmpPersonAgeAsc, cmpPersonNameAsc ];
    const sorted_people = try sortWith(Person, alloc, &cmps, &people);
    try std.testing.expectEqualStrings("alice", sorted_people[0].name);
    try std.testing.expectEqualStrings("bob", sorted_people[1].name);
    try std.testing.expectEqualStrings("clara", sorted_people[2].name);

    const target_ages: [1]i64 = [ 30 ];
    const joined_people = try innerJoin(Person, i64, alloc, personMatchesId, &people, &target_ages);
    try std.testing.expectEqual(@as(usize, 2), joined_people.len);

    const s1: [4]i64 = [ 1, 2, 3, 4 ];
    const s2: [4]i64 = [ 3, 4, 5, 6 ];
    const diff = try difference(i64, alloc, &s1, &s2);
    try std.testing.expectEqual(@as(usize, 2), diff.len);
    try std.testing.expectEqual(@as(i64, 1), diff[0]);
    const sym = try symmetricDifference(i64, alloc, &s1, &s2);
    try std.testing.expectEqual(@as(usize, 4), sym.len);
    const inter = try intersection(i64, alloc, &s1, &s2);
    try std.testing.expectEqual(@as(usize, 2), inter.len);
    try std.testing.expectEqual(@as(i64, 3), inter[0]);
    const uni = try unionList(i64, alloc, &s1, &s2);
    try std.testing.expectEqual(@as(usize, 6), uni.len);
    try std.testing.expectEqual(@as(usize, 2), countIf(i64, isEven, &s1));
    const cnts = try countBy(i64, alloc, parityKey, &s1);
    try std.testing.expectEqual(@as(usize, 2), cnts.len);

    // 4. String
    try std.testing.expectEqualStrings("hello", trimStr("  \t hello \n "));
    try std.testing.expectEqualStrings("abc", try toLowerStr(alloc, "AbC"));
    try std.testing.expectEqualStrings("ABC", try toUpperStr(alloc, "aBc"));
    const sp = try split(alloc, "/", "a/b/c");
    try std.testing.expectEqual(@as(usize, 3), sp.len);
    try std.testing.expectEqualStrings("a-b-c", try joinStr(alloc, "-", sp));
    try std.testing.expectEqualStrings("bar foo foo", try replace(alloc, "foo", "bar", "foo foo foo"));
    try std.testing.expectEqualStrings("bar bar bar", try replaceAll(alloc, "foo", "bar", "foo foo foo"));
    try std.testing.expect(testPattern("^hello\\s+\\d+$", "hello   42"));
    try std.testing.expect(!testPattern("^hello\\s+\\d+$", "hello world"));
    try std.testing.expectEqualStrings("42", matchStr("\\d+", "id=42, ok=7").?);
    const all_nums = try matchAll(alloc, "\\d+", "a1 b22 c333");
    try std.testing.expectEqual(@as(usize, 3), all_nums.len);
    try std.testing.expectEqualStrings("cba", try reverseStr(alloc, "abc"));
    try std.testing.expectEqualStrings("bc", sliceStr(1, -1, "abcd"));

    // 5. List Core & Ops
    const nums: [6]i64 = [ 1, 2, 3, 4, 5, 6 ];
    try std.testing.expectEqual(@as(i64, 1), head(i64, &nums).?);
    try std.testing.expectEqual(@as(usize, 5), tail(i64, &nums).len);
    try std.testing.expectEqual(@as(usize, 5), initList(i64, &nums).len);
    try std.testing.expectEqual(@as(i64, 6), lastItem(i64, &nums).?);
    try std.testing.expectEqual(@as(i64, 5), nth(i64, -2, &nums).?);
    try std.testing.expectEqual(@as(usize, 3), take(i64, 3, &nums).len);
    try std.testing.expectEqual(@as(usize, 2), takeLast(i64, 2, &nums).len);
    try std.testing.expectEqual(@as(usize, 4), drop(i64, 2, &nums).len);
    try std.testing.expectEqual(@as(usize, 4), dropLast(i64, 2, &nums).len);
    try std.testing.expectEqual(@as(usize, 3), slice(i64, 1, 4, &nums).len);

    const mapped = try mapList(i64, i64, alloc, doubleI64, &nums);
    try std.testing.expectEqual(@as(i64, 12), mapped[5]);
    const evens = try filter(i64, alloc, isEven, &nums);
    try std.testing.expectEqual(@as(usize, 3), evens.len);
    const odds = try reject(i64, alloc, isEven, &nums);
    try std.testing.expectEqual(@as(usize, 3), odds.len);
    try std.testing.expectEqual(@as(i64, 21), reduce(i64, i64, sumAccI64, 0, &nums));
    try std.testing.expectEqual(@as(i64, -3), reduceRight(i64, i64, subI64, 0, &nums));
    try std.testing.expectEqual(@as(i64, 6), reduceWhile(i64, i64, sumAccBelow10, sumAccI64, 0, &nums));
    const scanned = try scan(i64, i64, alloc, sumAccI64, 0, &s1);
    try std.testing.expectEqual(@as(usize, 5), scanned.len);
    try std.testing.expectEqual(@as(i64, 10), scanned[4]);

    const grps = try groupBy(i64, alloc, parityKey, &nums);
    try std.testing.expectEqual(@as(usize, 2), grps.len);
    const part = try partition(i64, alloc, isEven, &nums);
    try std.testing.expectEqual(@as(usize, 3), part.matched.len);
    try std.testing.expectEqual(@as(usize, 3), part.rest.len);

    const inner_l: [2]RValue = [ RValue.fromInt(2), RValue.fromInt(3) ];
    const nested_v: [3]RValue = [ RValue.fromInt(1), RValue.fromList(&inner_l), RValue.fromInt(4) ];
    const flat_v = try flatten(alloc, &nested_v);
    try std.testing.expectEqual(@as(usize, 4), flat_v.len);
    const r1: [2]i64 = [ 1, 2 ];
    const r2: [2]i64 = [ 3, 4 ];
    const mat: [2][]const i64 = [ &r1, &r2 ];
    const unnested = try unnest(i64, alloc, &mat);
    try std.testing.expectEqual(@as(usize, 4), unnested.len);
    const trans = try transpose(i64, alloc, &mat);
    try std.testing.expectEqual(@as(usize, 2), trans.len);
    try std.testing.expectEqual(@as(i64, 3), trans[0][1]);

    const zipped = try zip(i64, i64, alloc, &r1, &r2);
    try std.testing.expectEqual(@as(usize, 2), zipped.len);
    try std.testing.expectEqual(@as(i64, 4), zipped[1].second);
    const dups: [6]i64 = [ 1, 1, 2, 3, 2, 1 ];
    const uniq_res = try uniq(i64, alloc, &dups);
    try std.testing.expectEqual(@as(usize, 3), uniq_res.len);
    const dr_res = try dropRepeats(i64, alloc, &dups);
    try std.testing.expectEqual(@as(usize, 5), dr_res.len);
    const wins = try aperture(i64, alloc, 3, &nums);
    try std.testing.expectEqual(@as(usize, 4), wins.len);
    const chunks = try splitEvery(i64, alloc, 2, &nums);
    try std.testing.expectEqual(@as(usize, 3), chunks.len);
    const sp_at = splitAt(i64, 2, &nums);
    try std.testing.expectEqual(@as(usize, 2), sp_at.first.len);
    const adj_res = try adjust(i64, alloc, 1, doubleI64, &r1);
    try std.testing.expectEqual(@as(i64, 4), adj_res[1]);
    const upd_res = try update(i64, alloc, 0, 99, &r1);
    try std.testing.expectEqual(@as(i64, 99), upd_res[0]);
    const mov_res = try moveItem(i64, alloc, 0, -1, &nums);
    try std.testing.expectEqual(@as(i64, 1), mov_res[5]);
    const swp_res = try swap(i64, alloc, 0, 5, &nums);
    try std.testing.expectEqual(@as(i64, 6), swp_res[0]);
    const sorted_by = try sortBy(Person, i64, alloc, personAge, &people);
    try std.testing.expectEqual(@as(i64, 30), sorted_by[0].age);
    const intersp = try intersperse(i64, alloc, 0, &r1);
    try std.testing.expectEqual(@as(usize, 3), intersp.len);
    const wo = try without(i64, alloc, &r1, &nums);
    try std.testing.expectEqual(@as(usize, 4), wo.len);

    // Pluck
    const o1_e: [1]ObjEntry = [ makeEntry("x", RValue.fromInt(10)) ];
    const o2_e: [1]ObjEntry = [ makeEntry("x", RValue.fromInt(20)) ];
    const obj_list: [2]RValue = [ RValue.fromObj(&o1_e), RValue.fromObj(&o2_e) ];
    const plucked = try pluck(alloc, "x", &obj_list);
    try std.testing.expectEqual(@as(i64, 20), plucked[1].asInt().?);

    // 6. Object & Lenses
    const inner_e: [1]ObjEntry = [ makeEntry("score", RValue.fromInt(50)) ];
    const root_e: [2]ObjEntry = [
        makeEntry("name", RValue.fromStr("ramda")),
        makeEntry("stats", RValue.fromObj(&inner_e)),
    ];
    const root = RValue.fromObj(&root_e);
    try std.testing.expectEqualStrings("ramda", prop("name", root).?.asStr().?);
    try std.testing.expectEqual(@as(i64, 0), propOr(RValue.fromInt(0), "missing", root).asInt().?);
    try std.testing.expect(has("name", root));
    const score_path: [2]PathSegment = [ PathSegment.fromKey("stats"), PathSegment.fromKey("score") ];
    try std.testing.expectEqual(@as(i64, 50), path(&score_path, root).?.asInt().?);
    try std.testing.expect(hasPath(&score_path, root));
    try std.testing.expect(pathEq(RValue.fromInt(50), &score_path, root));
    try std.testing.expect(propEq(RValue.fromStr("ramda"), "name", root));
    try std.testing.expect(propSatisfies(isPosV, "score", RValue.fromObj(&inner_e)));
    try std.testing.expect(pathSatisfies(isPosV, &score_path, root));

    const updated_root = try assoc(alloc, "version", RValue.fromInt(32), root);
    try std.testing.expectEqual(@as(i64, 32), prop("version", updated_root).?.asInt().?);
    const updated_deep = try assocPath(alloc, &score_path, RValue.fromInt(99), root);
    try std.testing.expectEqual(@as(i64, 99), path(&score_path, updated_deep).?.asInt().?);
    const dissoced = try dissoc(alloc, "name", updated_root);
    try std.testing.expect(!has("name", dissoced));
    const dissoced_deep = try dissocPath(alloc, &score_path, root);
    try std.testing.expect(!hasPath(&score_path, dissoced_deep));

    const pick_keys: [1][]const u8 = [ "name" ];
    const picked = try pick(alloc, &pick_keys, root);
    try std.testing.expect(has("name", picked));
    try std.testing.expect(!has("stats", picked));
    const omitted = try omit(alloc, &pick_keys, root);
    try std.testing.expect(!has("name", omitted));
    try std.testing.expect(has("stats", omitted));

    const patch_inner: [1]ObjEntry = [ makeEntry("level", RValue.fromInt(7)) ];
    const patch_root_e: [1]ObjEntry = [ makeEntry("stats", RValue.fromObj(&patch_inner)) ];
    const merged_deep = try mergeDeepRight(alloc, root, RValue.fromObj(&patch_root_e));
    const level_path: [2]PathSegment = [ PathSegment.fromKey("stats"), PathSegment.fromKey("level") ];
    try std.testing.expectEqual(@as(i64, 50), path(&score_path, merged_deep).?.asInt().?);
    try std.testing.expectEqual(@as(i64, 7), path(&level_path, merged_deep).?.asInt().?);

    const inner_rules: [1]EvolveRule = [ EvolveRule.leaf("score", doubleVFn) ];
    const root_rules: [1]EvolveRule = [ EvolveRule.sub("stats", &inner_rules) ];
    const evolved = try evolve(alloc, &root_rules, root);
    try std.testing.expectEqual(@as(i64, 100), path(&score_path, evolved).?.asInt().?);

    const w_rules: [1]WhereRule = [ WhereRule{ key: "score", pred: isPosV } ];
    try std.testing.expect(where(&w_rules, RValue.fromObj(&inner_e)));
    try std.testing.expect(whereEq(RValue.fromObj(&inner_e), RValue.fromObj(&inner_e)));

    const ren_map: [1]KeyMapEntry = [ KeyMapEntry{ old_key: "name", new_key: "title" } ];
    const renamed = try renameKeys(alloc, &ren_map, root);
    try std.testing.expect(has("title", renamed));

    // Lenses
    const name_lens = lensProp("name");
    try std.testing.expectEqualStrings("ramda", view(name_lens, root).asStr().?);
    const set_name = try set(alloc, name_lens, RValue.fromStr("cp-ramda"), root);
    try std.testing.expectEqualStrings("cp-ramda", view(name_lens, set_name).asStr().?);
    const score_lens = lensPath(&score_path);
    const over_score = try over(alloc, score_lens, incVFn, root);
    try std.testing.expectEqual(@as(i64, 51), view(score_lens, over_score).asInt().?);
    const composed_lens = composeLens(lensProp("stats"), lensProp("score"));
    try std.testing.expectEqual(@as(i64, 50), composed_lens.get(root).asInt().?);
    const idx_lens = lensIndex(1);
    const list_v = try listFromI64(alloc, &s1);
    const over_idx = try over(alloc, idx_lens, doubleVFn, list_v);
    try std.testing.expectEqual(@as(i64, 4), view(idx_lens, over_idx).asInt().?);

    // 7. Function
    try std.testing.expectEqual(@as(i64, 42), identity(i64, 42));
    const always7 = always(i64, 7);
    try std.testing.expectEqual(@as(i64, 7), always7.call());
    try std.testing.expectEqual(@as(i64, 7), flip(i64, i64, i64, subI64, 3, 10));
    const pipe_fns: [2](fn (i64) i64) = [ incI64Fn, doubleI64 ];
    try std.testing.expectEqual(@as(i64, 12), pipe(i64, &pipe_fns, 5));
    try std.testing.expectEqual(@as(i64, 11), compose(i64, &pipe_fns, 5));
    try std.testing.expectEqual(@as(i64, 22), pipe3(i64, i64, i64, i64, 5, doubleI64, incI64Fn, doubleI64));
    try std.testing.expectEqual(@as(f64, 5.0), converge2([]const f64, f64, f64, f64, divF64, sumSliceF64, lenSliceF64, &fnums));
    const juxt_fns: [2](fn (i64) i64) = [ doubleI64, squareI64 ];
    const juxt_res = try juxt(i64, i64, alloc, &juxt_fns, 4);
    try std.testing.expectEqual(@as(i64, 8), juxt_res[0]);
    try std.testing.expectEqual(@as(i64, 16), juxt_res[1]);
    let memo = memoizeWith(i64, i64, keyFromI64, squareI64);
    defer memo.deinit(alloc);
    try std.testing.expectEqual(@as(i64, 4), try memo.call(alloc, 2));
    try std.testing.expectEqual(@as(i64, 4), try memo.call(alloc, 2));
    try std.testing.expectEqual(@as(usize, 1), memo.hits);
    try std.testing.expectEqual(@as(usize, 1), memo.misses);
    const c2 = curry2(addVFn).apply1(RValue.fromInt(10));
    try std.testing.expectEqual(@as(i64, 15), c2.eval1(RValue.fromInt(5)).asInt().?);
    const c3_args1: [3]RValue = [ RValue.fromInt(1), __, RValue.fromInt(3) ];
    const c3 = try curryN(3, sumArgsV).applyArgs(alloc, &c3_args1);
    const c3_args2: [1]RValue = [ RValue.fromInt(2) ];
    const c3_done = try c3.applyArgs(alloc, &c3_args2);
    try std.testing.expectEqual(@as(i64, 6), c3_done.eval().?.asInt().?);

    // 8. Transducers
    const xf_ops: [3]TransducerOp = [
        mapXf(incVFn),
        filterXf(isEvenV),
        takeXf(2),
    ];
    const src_rv = try listFromI64(alloc, &nums);
    const trans_sum = try transduce(i64, alloc, &xf_ops, sumAccRV, 0, src_rv.list_v);
    try std.testing.expectEqual(@as(i64, 6), trans_sum); // [2, 4] -> 6
    const into_res = try into(alloc, RValue.fromList([]), &xf_ops, src_rv.list_v);
    try std.testing.expectEqual(@as(usize, 2), into_res.list_v.len);
    try std.testing.expectEqual(@as(i64, 2), into_res.list_v[0].asInt().?);
    try std.testing.expectEqual(@as(i64, 4), into_res.list_v[1].asInt().?);

    // 9. RPipe, Maybe, Either, RSet, Natural Sort
    const piped = try RPipe.start(alloc, root).pipeOver(score_lens, doubleVFn);
    try std.testing.expectEqual(@as(i64, 100), view(score_lens, piped.value()).asInt().?);
    const mb = mapMaybe(i64, i64, doubleI64, Maybe(i64).just(21));
    try std.testing.expectEqual(@as(i64, 42), mb.getOrElse(0));
    const ei = mapEither([]const u8, i64, i64, incI64Fn, Either([]const u8, i64).right(9));
    try std.testing.expectEqual(@as(i64, 10), ei.getOrElse(0));
    const nat_in: [3][]const u8 = [ "a10", "a2", "a1" ];
    const nat_out = try naturalSortAsc(alloc, &nat_in);
    try std.testing.expectEqualStrings("a1", nat_out[0]);
    try std.testing.expectEqualStrings("a2", nat_out[1]);
    try std.testing.expectEqualStrings("a10", nat_out[2]);
    const uniq_fast = try uniqFastV(alloc, src_rv.list_v);
    try std.testing.expectEqual(@as(usize, 6), uniq_fast.len);
    const str_repr = try toString(alloc, RValue.fromInt(123));
    try std.testing.expectEqualStrings("123", str_repr);
    const cloned_root = try clone(alloc, root);
    try std.testing.expect(equals(root, cloned_root));
    const red_val = try reduced(alloc, RValue.fromInt(77));
    try std.testing.expect(isReduced(red_val));
    try std.testing.expectEqual(@as(i64, 77), unreduced(red_val).asInt().?);
}
