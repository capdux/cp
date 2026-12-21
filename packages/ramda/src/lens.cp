// Ramda 0.32.0 — Lenses Module
// Covers: lens, lensProp, lensIndex, lensPath, view, set, over, composeLens,
// viewOr, isLensDefined, plus typed Lens<S, A> variants.

import {
    RValue,
    ObjEntry,
    PathSegment,
    getEntry,
    normalizeIndex,
} from "./value.cp";
import { prop, path, assoc, assocPath } from "./object_core.cp";
const std = @import("std");

// ============================================================================
// Dynamic RValue Lens Representation
// Supports: Custom (getter + setter), Prop, Index, Path, and Composed lenses.
// ============================================================================

pub enum LensKind {
    Prop,
    Index,
    Path,
    Custom,
}

/// First-class functional lens focusing on a subpart of an `RValue` data structure.
pub struct Lens {
    kind: LensKind,
    prop_key: []const u8 = "",
    index_pos: i64 = 0,
    path_segs: []const PathSegment = [],
    custom_get: (fn (RValue) RValue)? = null,
    custom_set: (fn (std.mem.Allocator, RValue, RValue) anyerror!RValue)? = null,

    /// Reads the focused value from `target` (`R.view`).
    pub fn get(target: RValue): RValue {
        return switch (_.kind) {
            .Prop => prop(_.prop_key, target) ?? RValue.nil(),
            .Index => {
                if (target.tag != .List) return RValue.nil();
                if (i := normalizeIndex(_.index_pos, target.list_v.len)) {
                    return target.list_v[i];
                }
                return RValue.nil();
            },
            .Path => path(_.path_segs, target) ?? RValue.nil(),
            .Custom => {
                if (g := _.custom_get) return g(target);
                return RValue.nil();
            },
        };
    }

    /// Immutably replaces the focused value in `target` with `val` (`R.set`).
    pub fn put(alloc: std.mem.Allocator, val: RValue, target: RValue): RValue! {
        return switch (_.kind) {
            .Prop => assoc(alloc, _.prop_key, val, target),
            .Index => {
                if (target.tag != .List) return target;
                let out = try unsafe { alloc.dupe(RValue, target.list_v) };
                if (i := normalizeIndex(_.index_pos, out.len)) {
                    out[i] = val;
                }
                return RValue.fromList(out);
            },
            .Path => assocPath(alloc, _.path_segs, val, target),
            .Custom => {
                if (s := _.custom_set) return s(alloc, val, target);
                return target;
            },
        };
    }

    /// Immutably transforms the focused value in `target` by applying `func` (`R.over`).
    pub fn modifyWith(alloc: std.mem.Allocator, func: fn (RValue) RValue, target: RValue): RValue! {
        const current = _.get(target);
        const updated = func(current);
        return _.put(alloc, updated, target);
    }
}

/// Constructs a custom `Lens` from a getter and an immutable setter (`R.lens`).
pub fn lens(
    getter: fn (RValue) RValue,
    setter: fn (std.mem.Allocator, RValue, RValue) anyerror!RValue,
): Lens {
    return Lens{
        kind: .Custom,
        custom_get: getter,
        custom_set: setter,
    };
}

/// Returns a lens whose focus is the specified object property `key` (`R.lensProp`).
pub fn lensProp(key: []const u8): Lens {
    return Lens{
        kind: .Prop,
        prop_key: key,
    };
}

/// Returns a lens whose focus is the specified list index `idx` (supports negative indices) (`R.lensIndex`).
pub fn lensIndex(idx: i64): Lens {
    return Lens{
        kind: .Index,
        index_pos: idx,
    };
}

/// Returns a lens whose focus is the specified nested path of `PathSegment`s (`R.lensPath`).
pub fn lensPath(segments: []const PathSegment): Lens {
    return Lens{
        kind: .Path,
        path_segs: segments,
    };
}

/// Convenience `R.lensPath` from string keys (allocates the `PathSegment` slice).
pub fn lensPathKeys(alloc: std.mem.Allocator, keys_list: []const []const u8): Lens! {
    let segs = try unsafe { alloc.alloc(PathSegment, keys_list.len) };
    let i: usize = 0;
    while (i < keys_list.len) : (i += 1) {
        segs[i] = PathSegment.fromKey(keys_list[i]);
    }
    return Lens{
        kind: .Path,
        path_segs: segs,
    };
}

/// Returns the part of `target` focused by `l` (`R.view`).
pub fn view(l: Lens, target: RValue): RValue {
    return l.get(target);
}

/// Returns the part of `target` focused by `l`, or `fallback` if it is `Nil`.
pub fn viewOr(fallback: RValue, l: Lens, target: RValue): RValue {
    const v = l.get(target);
    if (v.tag == .Nil) return fallback;
    return v;
}

/// Returns a copy of `target` with the focused part replaced by `val` (`R.set`).
pub fn set(alloc: std.mem.Allocator, l: Lens, val: RValue, target: RValue): RValue! {
    return l.put(alloc, val, target);
}

/// Returns a copy of `target` with `func` applied to the focused part (`R.over`).
pub fn over(alloc: std.mem.Allocator, l: Lens, func: fn (RValue) RValue, target: RValue): RValue! {
    return l.modifyWith(alloc, func, target);
}

/// Checks whether the focused part of `target` is non-Nil.
pub fn isLensDefined(l: Lens, target: RValue): bool {
    return l.get(target).tag != .Nil;
}

// ============================================================================
// Composed Lenses: composeLens (outer -> inner)
// ============================================================================

/// Composes two lenses (`outer` focuses on a container inside `target`, `inner` focuses inside that container).
/// Mirrors `R.compose(outer, inner)` for Ramda lenses!
pub struct ComposedLens {
    outer: Lens,
    inner: Lens,

    pub fn get(target: RValue): RValue {
        const mid = _.outer.get(target);
        return _.inner.get(mid);
    }

    pub fn put(alloc: std.mem.Allocator, val: RValue, target: RValue): RValue! {
        const mid = _.outer.get(target);
        const new_mid = try _.inner.put(alloc, val, mid);
        return _.outer.put(alloc, new_mid, target);
    }

    pub fn modifyWith(alloc: std.mem.Allocator, func: fn (RValue) RValue, target: RValue): RValue! {
        const mid = _.outer.get(target);
        const cur = _.inner.get(mid);
        const new_mid = try _.inner.put(alloc, func(cur), mid);
        return _.outer.put(alloc, new_mid, target);
    }
}

/// Composes two `Lens` instances (`outer` then `inner`).
pub fn composeLens(outer: Lens, inner: Lens): ComposedLens {
    return ComposedLens{ outer: outer, inner: inner };
}

/// Views through a `ComposedLens`.
pub fn viewComposed(cl: ComposedLens, target: RValue): RValue {
    return cl.get(target);
}

/// Sets through a `ComposedLens`.
pub fn setComposed(alloc: std.mem.Allocator, cl: ComposedLens, val: RValue, target: RValue): RValue! {
    return cl.put(alloc, val, target);
}

/// Transforms through a `ComposedLens`.
pub fn overComposed(alloc: std.mem.Allocator, cl: ComposedLens, func: fn (RValue) RValue, target: RValue): RValue! {
    return cl.modifyWith(alloc, func, target);
}

/// Composes a slice of lenses sequentially left-to-right (outermost first) to view a deeply nested focus.
pub fn viewLensChain(lenses: []const Lens, target: RValue): RValue {
    let cur = target;
    let i: usize = 0;
    while (i < lenses.len) : (i += 1) {
        cur = lenses[i].get(cur);
    }
    return cur;
}

/// Composes a slice of lenses sequentially left-to-right (outermost first) to immutably set a deeply nested focus.
pub fn setLensChain(alloc: std.mem.Allocator, lenses: []const Lens, val: RValue, target: RValue): RValue! {
    if (lenses.len == 0) return val;
    if (lenses.len == 1) return lenses[0].put(alloc, val, target);
    const mid = lenses[0].get(target);
    const updated_mid = try setLensChain(alloc, lenses[1..], val, mid);
    return lenses[0].put(alloc, updated_mid, target);
}

/// Composes a slice of lenses sequentially left-to-right to immutably transform a deeply nested focus.
pub fn overLensChain(alloc: std.mem.Allocator, lenses: []const Lens, func: fn (RValue) RValue, target: RValue): RValue! {
    const current = viewLensChain(lenses, target);
    return setLensChain(alloc, lenses, func(current), target);
}

// ============================================================================
// Strongly-Typed Generic Lens<S, A>
// ============================================================================

/// Strongly-typed pure functional lens focusing from structure `S` onto field `A`.
pub fn TypedLens(comptime S: type, comptime A: type): type {
    return struct {
        getter: fn (S) A,
        setter: fn (A, S) S,

        pub fn viewOf(target: S): A {
            return _.getter(target);
        }

        pub fn setOf(val: A, target: S): S {
            return _.setter(val, target);
        }

        pub fn overOf(func: fn (A) A, target: S): S {
            return _.setter(func(_.getter(target)), target);
        }
    };
}

/// Constructs a strongly-typed `TypedLens(S, A)`.
pub fn makeTypedLens(comptime S: type, comptime A: type, getter: fn (S) A, setter: fn (A, S) S): TypedLens(S, A) {
    const LensT = TypedLens(S, A);
    return LensT{ getter: getter, setter: setter };
}

/// Reads through a `TypedLens(S, A)`.
pub fn viewTyped(comptime S: type, comptime A: type, l: TypedLens(S, A), target: S): A {
    return l.viewOf(target);
}

/// Sets through a `TypedLens(S, A)`.
pub fn setTyped(comptime S: type, comptime A: type, l: TypedLens(S, A), val: A, target: S): S {
    return l.setOf(val, target);
}

/// Transforms through a `TypedLens(S, A)`.
pub fn overTyped(comptime S: type, comptime A: type, l: TypedLens(S, A), func: fn (A) A, target: S): S {
    return l.overOf(func, target);
}

/// Helper to read a property from an `ObjEntry` slice via `getEntry`.
pub fn viewEntryProp(key: []const u8, entries: []const ObjEntry): RValue {
    return getEntry(entries, key) ?? RValue.nil();
}
