// Ramda 0.32.0 — Curried Operator Builders & Fluent Pipeline (`RPipe`) Module
// Provides zero-closure, first-class curried callable structs for Ramda's auto-curried API
// (predicates, accessors, list/object/string transformers) plus fluent `RPipe` chaining.

import {
    RValue,
    ObjEntry,
    PathSegment,
    equals,
    compareValues,
    defaultTo,
} from "./value.cp";
import {
    gtV,
    gteV,
    ltV,
    lteV,
    clampV,
    propEq,
    pathEq,
    countByV,
} from "./relation.cp";
import {
    startsWithStr,
    endsWithStr,
    includesStr,
    testPattern,
    split,
    joinStr,
    replace,
    replaceAll,
} from "./string.cp";
import {
    takeV,
    takeLastV,
    dropV,
    dropLastV,
    sliceV,
    nthV,
    appendV,
    prependV,
    concatV,
    reverseV,
    repeatV,
    startsWithV,
    endsWithV,
    includesV,
    findV,
} from "./list_core.cp";
import {
    mapV,
    filterV,
    rejectV,
    reduceV,
    flatten,
    unnestV,
    pluck,
    project,
    uniqV,
    uniqByV,
    withoutV,
    intersperseV,
    sortByV,
    groupByV,
} from "./list_ops.cp";
import {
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
    pick,
    pickAll,
    omit,
} from "./object_core.cp";
import {
    mergeLeft,
    mergeRight,
    mergeDeepLeft,
    mergeDeepRight,
    evolve,
    EvolveRule,
    where,
    whereAny,
    whereEq,
    WhereRule,
    renameKeys,
    KeyMapEntry,
} from "./object_ops.cp";
import { Lens, view, set, over } from "./lens.cp";
const std = @import("std");

// ============================================================================
// Curried Predicate Builders
// ============================================================================

/// Curried `R.equals(expected)` predicate.
pub struct EqualsOp {
    expected: RValue,

    pub fn call(actual: RValue): bool {
        return equals(_.expected, actual);
    }
}

pub fn equalsWith(expected: RValue): EqualsOp {
    return EqualsOp{ expected: expected };
}

/// Curried `R.gt(bound)` (Ramda semantics: `R.gt(2)(1)` -> `2 > 1`, or `gtThan(bound).call(x)` -> `x > bound`).
pub struct GtOp {
    bound: RValue,

    pub fn call(x: RValue): bool {
        return gtV(x, _.bound);
    }
}

pub fn gtThan(bound: RValue): GtOp {
    return GtOp{ bound: bound };
}

/// Curried `x >= bound` predicate.
pub struct GteOp {
    bound: RValue,

    pub fn call(x: RValue): bool {
        return gteV(x, _.bound);
    }
}

pub fn gteThan(bound: RValue): GteOp {
    return GteOp{ bound: bound };
}

/// Curried `x < bound` predicate.
pub struct LtOp {
    bound: RValue,

    pub fn call(x: RValue): bool {
        return ltV(x, _.bound);
    }
}

pub fn ltThan(bound: RValue): LtOp {
    return LtOp{ bound: bound };
}

/// Curried `x <= bound` predicate.
pub struct LteOp {
    bound: RValue,

    pub fn call(x: RValue): bool {
        return lteV(x, _.bound);
    }
}

pub fn lteThan(bound: RValue): LteOp {
    return LteOp{ bound: bound };
}

/// Curried `R.propEq(val, key)` predicate.
pub struct PropEqOp {
    key: []const u8,
    expected: RValue,

    pub fn call(obj: RValue): bool {
        return propEq(_.expected, _.key, obj);
    }
}

pub fn propEqWith(expected: RValue, key: []const u8): PropEqOp {
    return PropEqOp{ key: key, expected: expected };
}

/// Curried `R.pathEq(val, path)` predicate.
pub struct PathEqOp {
    segments: []const PathSegment,
    expected: RValue,

    pub fn call(obj: RValue): bool {
        return pathEq(_.expected, _.segments, obj);
    }
}

pub fn pathEqWith(expected: RValue, segments: []const PathSegment): PathEqOp {
    return PathEqOp{ segments: segments, expected: expected };
}

/// Curried `R.has(key)` predicate.
pub struct HasOp {
    key: []const u8,

    pub fn call(obj: RValue): bool {
        return has(_.key, obj);
    }
}

pub fn hasKey(key: []const u8): HasOp {
    return HasOp{ key: key };
}

/// Curried `R.hasPath(segments)` predicate.
pub struct HasPathOp {
    segments: []const PathSegment,

    pub fn call(obj: RValue): bool {
        return hasPath(_.segments, obj);
    }
}

pub fn hasPathOf(segments: []const PathSegment): HasPathOp {
    return HasPathOp{ segments: segments };
}

/// Curried `R.includes(target)` predicate for `RValue` lists or strings.
pub struct IncludesOp {
    target: RValue,

    pub fn call(container: RValue): bool {
        if (container.tag == .List) return includesV(_.target, container.list_v);
        if (container.tag == .Str && _.target.tag == .Str) {
            return includesStr(_.target.str_v, container.str_v);
        }
        return false;
    }
}

pub fn includesOf(target: RValue): IncludesOp {
    return IncludesOp{ target: target };
}

/// Curried `R.startsWith(prefix)` predicate for strings or lists.
pub struct StartsWithOp {
    prefix_str: []const u8 = "",
    prefix_list: []const RValue = [],
    is_str: bool = true,

    pub fn call(target: RValue): bool {
        if (_.is_str && target.tag == .Str) return startsWithStr(_.prefix_str, target.str_v);
        if (!_.is_str && target.tag == .List) return startsWithV(_.prefix_list, target.list_v);
        return false;
    }
}

pub fn startsWithStrOp(prefix: []const u8): StartsWithOp {
    return StartsWithOp{ prefix_str: prefix, is_str: true };
}

pub fn startsWithListOp(prefix: []const RValue): StartsWithOp {
    return StartsWithOp{ prefix_list: prefix, is_str: false };
}

/// Curried `R.endsWith(suffix)` predicate for strings or lists.
pub struct EndsWithOp {
    suffix_str: []const u8 = "",
    suffix_list: []const RValue = [],
    is_str: bool = true,

    pub fn call(target: RValue): bool {
        if (_.is_str && target.tag == .Str) return endsWithStr(_.suffix_str, target.str_v);
        if (!_.is_str && target.tag == .List) return endsWithV(_.suffix_list, target.list_v);
        return false;
    }
}

pub fn endsWithStrOp(suffix: []const u8): EndsWithOp {
    return EndsWithOp{ suffix_str: suffix, is_str: true };
}

pub fn endsWithListOp(suffix: []const RValue): EndsWithOp {
    return EndsWithOp{ suffix_list: suffix, is_str: false };
}

/// Curried `R.test(pattern)` regex predicate.
pub struct TestPatternOp {
    pattern: []const u8,

    pub fn call(text: []const u8): bool {
        return testPattern(_.pattern, text);
    }

    pub fn callV(v: RValue): bool {
        if (v.tag != .Str) return false;
        return testPattern(_.pattern, v.str_v);
    }
}

pub fn testWith(pattern: []const u8): TestPatternOp {
    return TestPatternOp{ pattern: pattern };
}

/// Curried `R.where(spec)` predicate.
pub struct WhereOp {
    spec: []const WhereRule,

    pub fn call(obj: RValue): bool {
        return where(_.spec, obj);
    }
}

pub fn whereWith(spec: []const WhereRule): WhereOp {
    return WhereOp{ spec: spec };
}

/// Curried `R.whereAny(spec)` predicate.
pub struct WhereAnyOp {
    spec: []const WhereRule,

    pub fn call(obj: RValue): bool {
        return whereAny(_.spec, obj);
    }
}

pub fn whereAnyWith(spec: []const WhereRule): WhereAnyOp {
    return WhereAnyOp{ spec: spec };
}

/// Curried `R.whereEq(spec)` predicate.
pub struct WhereEqOp {
    spec: RValue,

    pub fn call(obj: RValue): bool {
        return whereEq(_.spec, obj);
    }
}

pub fn whereEqWith(spec: RValue): WhereEqOp {
    return WhereEqOp{ spec: spec };
}

// ============================================================================
// Curried Accessors & Object/List/String Transformers
// ============================================================================

/// Curried `R.prop(key)`.
pub struct PropOp {
    key: []const u8,

    pub fn call(obj: RValue): RValue {
        return prop(_.key, obj) ?? RValue.nil();
    }
}

pub fn propOf(key: []const u8): PropOp {
    return PropOp{ key: key };
}

/// Curried `R.propOr(fallback, key)`.
pub struct PropOrOp {
    fallback: RValue,
    key: []const u8,

    pub fn call(obj: RValue): RValue {
        return propOr(_.fallback, _.key, obj);
    }
}

pub fn propOrOf(fallback: RValue, key: []const u8): PropOrOp {
    return PropOrOp{ fallback: fallback, key: key };
}

/// Curried `R.path(segments)`.
pub struct PathOp {
    segments: []const PathSegment,

    pub fn call(obj: RValue): RValue {
        return path(_.segments, obj) ?? RValue.nil();
    }
}

pub fn pathOf(segments: []const PathSegment): PathOp {
    return PathOp{ segments: segments };
}

/// Curried `R.pathOr(fallback, segments)`.
pub struct PathOrOp {
    fallback: RValue,
    segments: []const PathSegment,

    pub fn call(obj: RValue): RValue {
        return pathOr(_.fallback, _.segments, obj);
    }
}

pub fn pathOrOf(fallback: RValue, segments: []const PathSegment): PathOrOp {
    return PathOrOp{ fallback: fallback, segments: segments };
}

/// Curried `R.defaultTo(fallback)`.
pub struct DefaultToOp {
    fallback: RValue,

    pub fn call(v: RValue): RValue {
        return defaultTo(_.fallback, v);
    }
}

pub fn defaultToWith(fallback: RValue): DefaultToOp {
    return DefaultToOp{ fallback: fallback };
}

/// Curried `R.clamp(min_v, max_v)`.
pub struct ClampOp {
    min_v: RValue,
    max_v: RValue,

    pub fn call(v: RValue): RValue {
        return clampV(_.min_v, _.max_v, v);
    }
}

pub fn clampWith(min_v: RValue, max_v: RValue): ClampOp {
    return ClampOp{ min_v: min_v, max_v: max_v };
}

/// Curried `R.pick(names)`.
pub struct PickOp {
    names: []const []const u8,

    pub fn call(alloc: std.mem.Allocator, obj: RValue): RValue! {
        return pick(alloc, _.names, obj);
    }
}

pub fn pickWith(names: []const []const u8): PickOp {
    return PickOp{ names: names };
}

/// Curried `R.pickAll(names)`.
pub struct PickAllOp {
    names: []const []const u8,

    pub fn call(alloc: std.mem.Allocator, obj: RValue): RValue! {
        return pickAll(alloc, _.names, obj);
    }
}

pub fn pickAllWith(names: []const []const u8): PickAllOp {
    return PickAllOp{ names: names };
}

/// Curried `R.omit(names)`.
pub struct OmitOp {
    names: []const []const u8,

    pub fn call(alloc: std.mem.Allocator, obj: RValue): RValue! {
        return omit(alloc, _.names, obj);
    }
}

pub fn omitWith(names: []const []const u8): OmitOp {
    return OmitOp{ names: names };
}

/// Curried `R.assoc(key, val)`.
pub struct AssocOp {
    key: []const u8,
    val: RValue,

    pub fn call(alloc: std.mem.Allocator, obj: RValue): RValue! {
        return assoc(alloc, _.key, _.val, obj);
    }
}

pub fn assocWith(key: []const u8, val: RValue): AssocOp {
    return AssocOp{ key: key, val: val };
}

/// Curried `R.assocPath(segments, val)`.
pub struct AssocPathOp {
    segments: []const PathSegment,
    val: RValue,

    pub fn call(alloc: std.mem.Allocator, obj: RValue): RValue! {
        return assocPath(alloc, _.segments, _.val, obj);
    }
}

pub fn assocPathWith(segments: []const PathSegment, val: RValue): AssocPathOp {
    return AssocPathOp{ segments: segments, val: val };
}

/// Curried `R.dissoc(key)`.
pub struct DissocOp {
    key: []const u8,

    pub fn call(alloc: std.mem.Allocator, obj: RValue): RValue! {
        return dissoc(alloc, _.key, obj);
    }
}

pub fn dissocWith(key: []const u8): DissocOp {
    return DissocOp{ key: key };
}

/// Curried `R.dissocPath(segments)`.
pub struct DissocPathOp {
    segments: []const PathSegment,

    pub fn call(alloc: std.mem.Allocator, obj: RValue): RValue! {
        return dissocPath(alloc, _.segments, obj);
    }
}

pub fn dissocPathWith(segments: []const PathSegment): DissocPathOp {
    return DissocPathOp{ segments: segments };
}

/// Curried `R.evolve(rules)`.
pub struct EvolveOp {
    rules: []const EvolveRule,

    pub fn call(alloc: std.mem.Allocator, obj: RValue): RValue! {
        return evolve(alloc, _.rules, obj);
    }
}

pub fn evolveWith(rules: []const EvolveRule): EvolveOp {
    return EvolveOp{ rules: rules };
}

/// Curried `R.renameKeys(key_map)`.
pub struct RenameKeysOp {
    key_map: []const KeyMapEntry,

    pub fn call(alloc: std.mem.Allocator, obj: RValue): RValue! {
        return renameKeys(alloc, _.key_map, obj);
    }
}

pub fn renameKeysWith(key_map: []const KeyMapEntry): RenameKeysOp {
    return RenameKeysOp{ key_map: key_map };
}

/// Curried `R.mergeLeft(left)`.
pub struct MergeLeftOp {
    left: RValue,

    pub fn call(alloc: std.mem.Allocator, right: RValue): RValue! {
        return mergeLeft(alloc, _.left, right);
    }
}

pub fn mergeLeftWith(left: RValue): MergeLeftOp {
    return MergeLeftOp{ left: left };
}

/// Curried `R.mergeRight(left)` -> merges right over left.
pub struct MergeRightOp {
    left: RValue,

    pub fn call(alloc: std.mem.Allocator, right: RValue): RValue! {
        return mergeRight(alloc, _.left, right);
    }
}

pub fn mergeRightWith(left: RValue): MergeRightOp {
    return MergeRightOp{ left: left };
}

/// Curried `R.mergeDeepLeft(left)`.
pub struct MergeDeepLeftOp {
    left: RValue,

    pub fn call(alloc: std.mem.Allocator, right: RValue): RValue! {
        return mergeDeepLeft(alloc, _.left, right);
    }
}

pub fn mergeDeepLeftWith(left: RValue): MergeDeepLeftOp {
    return MergeDeepLeftOp{ left: left };
}

/// Curried `R.mergeDeepRight(left)`.
pub struct MergeDeepRightOp {
    left: RValue,

    pub fn call(alloc: std.mem.Allocator, right: RValue): RValue! {
        return mergeDeepRight(alloc, _.left, right);
    }
}

pub fn mergeDeepRightWith(left: RValue): MergeDeepRightOp {
    return MergeDeepRightOp{ left: left };
}

/// Curried `R.slice(start, end)`.
pub struct SliceOp {
    start_idx: i64,
    end_idx: i64,

    pub fn call(list: []const RValue): []const RValue {
        return sliceV(_.start_idx, _.end_idx, list);
    }
}

pub fn sliceWith(start_idx: i64, end_idx: i64): SliceOp {
    return SliceOp{ start_idx: start_idx, end_idx: end_idx };
}

/// Curried `R.take(n)`.
pub struct TakeOp {
    n: i64,

    pub fn call(list: []const RValue): []const RValue {
        return takeV(_.n, list);
    }
}

pub fn takeWith(n: i64): TakeOp {
    return TakeOp{ n: n };
}

/// Curried `R.takeLast(n)`.
pub struct TakeLastOp {
    n: i64,

    pub fn call(list: []const RValue): []const RValue {
        return takeLastV(_.n, list);
    }
}

pub fn takeLastWith(n: i64): TakeLastOp {
    return TakeLastOp{ n: n };
}

/// Curried `R.drop(n)`.
pub struct DropOp {
    n: i64,

    pub fn call(list: []const RValue): []const RValue {
        return dropV(_.n, list);
    }
}

pub fn dropWith(n: i64): DropOp {
    return DropOp{ n: n };
}

/// Curried `R.dropLast(n)`.
pub struct DropLastOp {
    n: i64,

    pub fn call(list: []const RValue): []const RValue {
        return dropLastV(_.n, list);
    }
}

pub fn dropLastWith(n: i64): DropLastOp {
    return DropLastOp{ n: n };
}

/// Curried `R.nth(idx)`.
pub struct NthOp {
    idx: i64,

    pub fn call(list: []const RValue): RValue {
        return nthV(_.idx, list);
    }
}

pub fn nthWith(idx: i64): NthOp {
    return NthOp{ idx: idx };
}

/// Curried `R.pluck(key)`.
pub struct PluckOp {
    key: []const u8,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return pluck(alloc, _.key, list);
    }
}

pub fn pluckWith(key: []const u8): PluckOp {
    return PluckOp{ key: key };
}

/// Curried `R.project(props_list)`.
pub struct ProjectOp {
    props_list: []const []const u8,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return project(alloc, _.props_list, list);
    }
}

pub fn projectWith(props_list: []const []const u8): ProjectOp {
    return ProjectOp{ props_list: props_list };
}

/// Curried `R.append(el)`.
pub struct AppendOp {
    el: RValue,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return appendV(alloc, _.el, list);
    }
}

pub fn appendWith(el: RValue): AppendOp {
    return AppendOp{ el: el };
}

/// Curried `R.prepend(el)`.
pub struct PrependOp {
    el: RValue,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return prependV(alloc, _.el, list);
    }
}

pub fn prependWith(el: RValue): PrependOp {
    return PrependOp{ el: el };
}

/// Curried `R.split(sep)`.
pub struct SplitOp {
    sep: []const u8,

    pub fn call(alloc: std.mem.Allocator, s: []const u8): ([][]const u8)! {
        return split(alloc, _.sep, s);
    }
}

pub fn splitWith(sep: []const u8): SplitOp {
    return SplitOp{ sep: sep };
}

/// Curried `R.join(sep)`.
pub struct JoinOp {
    sep: []const u8,

    pub fn call(alloc: std.mem.Allocator, parts: []const []const u8): ([]u8)! {
        return joinStr(alloc, _.sep, parts);
    }
}

pub fn joinWith(sep: []const u8): JoinOp {
    return JoinOp{ sep: sep };
}

/// Curried `R.replace(pattern, replacement)`.
pub struct ReplaceOp {
    pattern: []const u8,
    replacement: []const u8,
    global: bool = false,

    pub fn call(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
        if (_.global) return replaceAll(alloc, _.pattern, _.replacement, s);
        return replace(alloc, _.pattern, _.replacement, s);
    }
}

pub fn replaceWith(pattern: []const u8, replacement: []const u8): ReplaceOp {
    return ReplaceOp{ pattern: pattern, replacement: replacement, global: false };
}

pub fn replaceAllWith(pattern: []const u8, replacement: []const u8): ReplaceOp {
    return ReplaceOp{ pattern: pattern, replacement: replacement, global: true };
}

/// Curried `R.intersperse(sep)`.
pub struct IntersperseOp {
    sep: RValue,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return intersperseV(alloc, _.sep, list);
    }
}

pub fn intersperseWith(sep: RValue): IntersperseOp {
    return IntersperseOp{ sep: sep };
}

/// Curried `R.without(exclude)`.
pub struct WithoutOp {
    exclude: []const RValue,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return withoutV(alloc, _.exclude, list);
    }
}

pub fn withoutWith(exclude: []const RValue): WithoutOp {
    return WithoutOp{ exclude: exclude };
}

/// Curried `R.map(func)`.
pub struct MapOp {
    func: fn (RValue) RValue,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return mapV(alloc, _.func, list);
    }
}

pub fn mapWith(func: fn (RValue) RValue): MapOp {
    return MapOp{ func: func };
}

/// Curried `R.filter(pred)`.
pub struct FilterOp {
    pred: fn (RValue) bool,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return filterV(alloc, _.pred, list);
    }
}

pub fn filterWith(pred: fn (RValue) bool): FilterOp {
    return FilterOp{ pred: pred };
}

/// Curried `R.reject(pred)`.
pub struct RejectOp {
    pred: fn (RValue) bool,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return rejectV(alloc, _.pred, list);
    }
}

pub fn rejectWith(pred: fn (RValue) bool): RejectOp {
    return RejectOp{ pred: pred };
}

/// Curried `R.find(pred)`.
pub struct FindOp {
    pred: fn (RValue) bool,

    pub fn call(list: []const RValue): RValue? {
        return findV(_.pred, list);
    }
}

pub fn findWith(pred: fn (RValue) bool): FindOp {
    return FindOp{ pred: pred };
}

/// Curried `R.sortBy(key_fn)`.
pub struct SortByOp {
    key_fn: fn (RValue) RValue,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return sortByV(alloc, _.key_fn, list);
    }
}

pub fn sortByWith(key_fn: fn (RValue) RValue): SortByOp {
    return SortByOp{ key_fn: key_fn };
}

/// Curried `R.groupBy(key_fn)`.
pub struct GroupByOp {
    key_fn: fn (RValue) []const u8,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): RValue! {
        return groupByV(alloc, _.key_fn, list);
    }
}

pub fn groupByWith(key_fn: fn (RValue) []const u8): GroupByOp {
    return GroupByOp{ key_fn: key_fn };
}

/// Curried `R.countBy(key_fn)`.
pub struct CountByOp {
    key_fn: fn (RValue) []const u8,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): RValue! {
        return countByV(alloc, _.key_fn, list);
    }
}

pub fn countByWith(key_fn: fn (RValue) []const u8): CountByOp {
    return CountByOp{ key_fn: key_fn };
}

/// Curried `R.uniqBy(key_fn)`.
pub struct UniqByOp {
    key_fn: fn (RValue) RValue,

    pub fn call(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
        return uniqByV(alloc, _.key_fn, list);
    }
}

pub fn uniqByWith(key_fn: fn (RValue) RValue): UniqByOp {
    return UniqByOp{ key_fn: key_fn };
}

/// Curried `R.reduce(reducer, init_acc)`.
pub struct ReduceOp {
    reducer: fn (RValue, RValue) RValue,
    init_acc: RValue,

    pub fn call(list: []const RValue): RValue {
        return reduceV(_.reducer, _.init_acc, list);
    }
}

pub fn reduceWith(reducer: fn (RValue, RValue) RValue, init_acc: RValue): ReduceOp {
    return ReduceOp{ reducer: reducer, init_acc: init_acc };
}

// ============================================================================
// Fluent Chainable Value Pipeline (`RPipe`)
// ============================================================================

/// Ergonomic chainable wrapper around an `RValue` enabling Ramda-style pipelines.
pub struct RPipe {
    alloc: std.mem.Allocator,
    val: RValue,

    pub static fn start(alloc: std.mem.Allocator, initial: RValue): RPipe {
        return RPipe{ alloc: alloc, val: initial };
    }

    pub fn value(): RValue {
        return _.val;
    }

    pub fn pipeProp(key: []const u8): RPipe {
        return RPipe{ alloc: _.alloc, val: prop(key, _.val) ?? RValue.nil() };
    }

    pub fn pipePath(segments: []const PathSegment): RPipe {
        return RPipe{ alloc: _.alloc, val: path(segments, _.val) ?? RValue.nil() };
    }

    pub fn pipeDefaultTo(fallback: RValue): RPipe {
        return RPipe{ alloc: _.alloc, val: defaultTo(fallback, _.val) };
    }

    pub fn pipeAssoc(key: []const u8, v: RValue): RPipe! {
        return RPipe{ alloc: _.alloc, val: try assoc(_.alloc, key, v, _.val) };
    }

    pub fn pipeDissoc(key: []const u8): RPipe! {
        return RPipe{ alloc: _.alloc, val: try dissoc(_.alloc, key, _.val) };
    }

    pub fn pipePick(names: []const []const u8): RPipe! {
        return RPipe{ alloc: _.alloc, val: try pick(_.alloc, names, _.val) };
    }

    pub fn pipeOmit(names: []const []const u8): RPipe! {
        return RPipe{ alloc: _.alloc, val: try omit(_.alloc, names, _.val) };
    }

    pub fn pipeMergeRight(other: RValue): RPipe! {
        return RPipe{ alloc: _.alloc, val: try mergeRight(_.alloc, _.val, other) };
    }

    pub fn pipeMergeDeepRight(other: RValue): RPipe! {
        return RPipe{ alloc: _.alloc, val: try mergeDeepRight(_.alloc, _.val, other) };
    }

    pub fn pipeEvolve(rules: []const EvolveRule): RPipe! {
        return RPipe{ alloc: _.alloc, val: try evolve(_.alloc, rules, _.val) };
    }

    pub fn pipeView(l: Lens): RPipe {
        return RPipe{ alloc: _.alloc, val: view(l, _.val) };
    }

    pub fn pipeSet(l: Lens, v: RValue): RPipe! {
        return RPipe{ alloc: _.alloc, val: try set(_.alloc, l, v, _.val) };
    }

    pub fn pipeOver(l: Lens, func: fn (RValue) RValue): RPipe! {
        return RPipe{ alloc: _.alloc, val: try over(_.alloc, l, func, _.val) };
    }

    pub fn pipeMap(func: fn (RValue) RValue): RPipe! {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(try mapV(_.alloc, func, _.val.list_v)) };
    }

    pub fn pipeFilter(pred: fn (RValue) bool): RPipe! {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(try filterV(_.alloc, pred, _.val.list_v)) };
    }

    pub fn pipeReject(pred: fn (RValue) bool): RPipe! {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(try rejectV(_.alloc, pred, _.val.list_v)) };
    }

    pub fn pipeTake(n: i64): RPipe {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(takeV(n, _.val.list_v)) };
    }

    pub fn pipeDrop(n: i64): RPipe {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(dropV(n, _.val.list_v)) };
    }

    pub fn pipeSlice(start_idx: i64, end_idx: i64): RPipe {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(sliceV(start_idx, end_idx, _.val.list_v)) };
    }

    pub fn pipeReverse(): RPipe! {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(try reverseV(_.alloc, _.val.list_v)) };
    }

    pub fn pipeUniq(): RPipe! {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(try uniqV(_.alloc, _.val.list_v)) };
    }

    pub fn pipeFlatten(): RPipe! {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(try flatten(_.alloc, _.val.list_v)) };
    }

    pub fn pipeUnnest(): RPipe! {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(try unnestV(_.alloc, _.val.list_v)) };
    }

    pub fn pipePluck(key: []const u8): RPipe! {
        if (_.val.tag != .List) return _.*;
        return RPipe{ alloc: _.alloc, val: RValue.fromList(try pluck(_.alloc, key, _.val.list_v)) };
    }

    pub fn pipeConcat(other: RValue): RPipe! {
        return RPipe{ alloc: _.alloc, val: try concatV(_.alloc, _.val, other) };
    }

    pub fn pipeRepeat(n: usize): RPipe! {
        return RPipe{ alloc: _.alloc, val: RValue.fromList(try repeatV(_.alloc, _.val, n)) };
    }

    pub fn pipeApply(func: fn (RValue) RValue): RPipe {
        return RPipe{ alloc: _.alloc, val: func(_.val) };
    }
}

/// Helper to compare two `RValue` values inside curried comparator pipelines.
pub fn cmpOp(a: RValue, b: RValue): i32 {
    return compareValues(a, b);
}
