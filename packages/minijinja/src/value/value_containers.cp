// High-level container wrappers (`ValueList`, `ValueMap`, `Kwargs`) for MiniJinja.
// Ported from `minijinja@3.1.0/src/value/mod.rs` and `minijinja@3.1.0/src/value/argtypes.rs` (Kwargs).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "../error.cp";
import { Value, ValueKind, SeqData, MapData, MapEntry } from "./value_core.cp";

/// Convenient builder/wrapper around a heap-backed MiniJinja sequence (`ValueKind.Seq`).
pub struct ValueList {
    ptr: *SeqData!,

    /// Allocates a new empty `ValueList`.
    pub static fn init(alloc: std.mem.Allocator): ValueList! {
        const p = SeqData.create(alloc)?;
        return ValueList{ ptr: p };
    }

    /// Appends a `Value` (taking ownership).
    pub fn push(*_, alloc: std.mem.Allocator, val: Value)! {
        unsafe {
            _.ptr.push(alloc, val)?;
        }
    }

    /// Appends a string copy.
    pub fn pushStr(*_, alloc: std.mem.Allocator, s: []const u8)! {
        const v = Value.fromStrOwned(alloc, s)?;
        _.push(alloc, v)?;
    }

    /// Appends a signed integer.
    pub fn pushI64(*_, alloc: std.mem.Allocator, n: i64)! {
        _.push(alloc, Value.fromI64(n))?;
    }

    /// Appends a boolean.
    pub fn pushBool(*_, alloc: std.mem.Allocator, b: bool)! {
        _.push(alloc, Value.fromBool(b))?;
    }

    /// Appends a float.
    pub fn pushF64(*_, alloc: std.mem.Allocator, f: f64)! {
        _.push(alloc, Value.fromF64(f))?;
    }

    /// Returns the number of elements.
    pub fn len(): usize {
        unsafe {
            return _.ptr.items.items.len;
        }
    }

    /// Returns the element at `idx`, or `null` if out of bounds.
    pub fn get(idx: usize): Value? {
        unsafe {
            if (idx >= _.ptr.items.items.len) return null;
            return _.ptr.items.items[idx];
        }
    }

    /// Returns a slice of the contained items.
    pub fn items(): []const Value {
        unsafe {
            return _.ptr.items.items;
        }
    }

    /// Reverses elements in place.
    pub fn reverse(*_) {
        unsafe {
            let slice = _.ptr.items.items;
            let lo: usize = 0;
            let hi = slice.len;
            while (lo + 1 < hi) {
                hi -= 1;
                const tmp = slice[lo];
                slice[lo] = slice[hi];
                slice[hi] = tmp;
                lo += 1;
            }
        }
    }

    /// Converts this `ValueList` into a `Value` (transferring ownership; do not call `deinit` afterwards).
    pub fn intoValue(): Value {
        return Value.fromSeqPtr(_.ptr);
    }

    /// Frees the underlying `SeqData` if not converted via `intoValue()`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            _.ptr.deinit(alloc);
            alloc.destroy(_.ptr);
        }
    }
}

/// Convenient builder/wrapper around a heap-backed MiniJinja map (`ValueKind.Map`).
pub struct ValueMap {
    ptr: *MapData!,

    /// Allocates a new empty `ValueMap`.
    pub static fn init(alloc: std.mem.Allocator): ValueMap! {
        const p = MapData.create(alloc)?;
        return ValueMap{ ptr: p };
    }

    /// Allocates a new empty `ValueMap` flagged as keyword arguments (`Kwargs`).
    pub static fn initKwargs(alloc: std.mem.Allocator): ValueMap! {
        const p = MapData.createKwargs(alloc)?;
        return ValueMap{ ptr: p };
    }

    /// Sets a string key to `val` (takes ownership of `val`).
    pub fn set(*_, alloc: std.mem.Allocator, k: []const u8, val: Value)! {
        unsafe {
            _.ptr.setStr(alloc, k, val)?;
        }
    }

    /// Sets a string key to an owned string copy.
    pub fn setStr(*_, alloc: std.mem.Allocator, k: []const u8, s: []const u8)! {
        const v = Value.fromStrOwned(alloc, s)?;
        _.set(alloc, k, v)?;
    }

    /// Sets a string key to a `safe` string copy.
    pub fn setSafeStr(*_, alloc: std.mem.Allocator, k: []const u8, s: []const u8)! {
        const v = Value.fromSafeStrOwned(alloc, s)?;
        _.set(alloc, k, v)?;
    }

    /// Sets a string key to an `i64`.
    pub fn setI64(*_, alloc: std.mem.Allocator, k: []const u8, n: i64)! {
        _.set(alloc, k, Value.fromI64(n))?;
    }

    /// Sets a string key to an `f64`.
    pub fn setF64(*_, alloc: std.mem.Allocator, k: []const u8, f: f64)! {
        _.set(alloc, k, Value.fromF64(f))?;
    }

    /// Sets a string key to a `bool`.
    pub fn setBool(*_, alloc: std.mem.Allocator, k: []const u8, b: bool)! {
        _.set(alloc, k, Value.fromBool(b))?;
    }

    /// Sets a string key to `none`.
    pub fn setNone(*_, alloc: std.mem.Allocator, k: []const u8)! {
        _.set(alloc, k, Value.none())?;
    }

    /// Looks up a string key.
    pub fn get(k: []const u8): Value? {
        unsafe {
            return _.ptr.getStr(k);
        }
    }

    /// Returns `true` if `k` exists in this map.
    pub fn contains(k: []const u8): bool {
        unsafe {
            return _.ptr.findStrIndex(k) != null;
        }
    }

    /// Removes a string key. Returns `true` if removed.
    pub fn remove(*_, alloc: std.mem.Allocator, k: []const u8): bool {
        unsafe {
            return _.ptr.removeStr(alloc, k);
        }
    }

    /// Returns the number of entries.
    pub fn len(): usize {
        unsafe {
            return _.ptr.entries.items.len;
        }
    }

    /// Returns a read-only slice of entries.
    pub fn entries(): []const MapEntry {
        unsafe {
            return _.ptr.entries.items;
        }
    }

    /// Merges all entries from `other` into this map (cloning keys and values).
    pub fn mergeFrom(*_, alloc: std.mem.Allocator, other: Value)! {
        if (other_entries := other.asMapEntries()) {
            let i: usize = 0;
            while (i < other_entries.len) : (i += 1) {
                const ck = other_entries[i].key.clone(alloc)?;
                const cv = other_entries[i].val.clone(alloc)?;
                unsafe {
                    _.ptr.set(alloc, ck, cv)?;
                }
            }
        }
    }

    /// Converts this `ValueMap` into a `Value` (transferring ownership).
    pub fn intoValue(): Value {
        return Value.fromMapPtr(_.ptr);
    }

    /// Frees the underlying `MapData` if not converted via `intoValue()`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            _.ptr.deinit(alloc);
            alloc.destroy(_.ptr);
        }
    }
}

/// Keyword arguments container passed to filters, tests, functions, and macros.
/// Tracks which keys have been consumed so `assertAllUsed` can detect unknown keyword arguments.
/// Mirrors `minijinja::value::Kwargs`.
pub struct Kwargs {
    entries: []const MapEntry = &.{},
    used_mask: u64 = 0,
    extra_used: ManagedVec<bool> = ManagedVec<bool>.init(std.heap.page_allocator),

    /// Creates an empty `Kwargs`.
    pub static fn empty(): Kwargs {
        return Kwargs{
            entries: &.{},
            used_mask: 0,
            extra_used: ManagedVec<bool>.init(std.heap.page_allocator),
        };
    }

    /// Creates a `Kwargs` view over a `Value` (if it is a kwargs map).
    pub static fn fromValue(val: Value): Kwargs {
        if (val.isKwargs()) {
            if (ents := val.asMapEntries()) {
                return Kwargs{
                    entries: ents,
                    used_mask: 0,
                    extra_used: ManagedVec<bool>.init(std.heap.page_allocator),
                };
            }
        }
        return Kwargs.empty();
    }

    /// Returns `true` if no keyword arguments were provided.
    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    /// Returns the number of keyword arguments.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Marks index `idx` as consumed.
    fn markUsed(*_, idx: usize) {
        if (idx < 64) {
            _.used_mask |= (@as(u64, 1) << (idx as u6));
        } else if (idx - 64 < _.extra_used.items.len) {
            _.extra_used.items[idx - 64] = true;
        }
    }

    /// Checks whether index `idx` has been consumed.
    fn isUsed(idx: usize): bool {
        if (idx < 64) {
            return (_.used_mask & (@as(u64, 1) << (idx as u6))) != 0;
        }
        if (idx - 64 < _.extra_used.items.len) {
            return _.extra_used.items[idx - 64];
        }
        return false;
    }

    /// Checks if a keyword argument named `key` exists (without marking it used).
    pub fn has(key: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (ks := _.entries[i].key.asStr()) {
                if (bytesEq(ks, key)) return true;
            }
        }
        return false;
    }

    /// Looks up a keyword argument named `key` and marks it used.
    pub fn get(*_, key: []const u8): Value? {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (ks := _.entries[i].key.asStr()) {
                if (bytesEq(ks, key)) {
                    _.markUsed(i);
                    return _.entries[i].val;
                }
            }
        }
        return null;
    }

    /// Looks up a required keyword argument; returns `MissingArgument` if absent.
    pub fn getRequired(*_, alloc: std.mem.Allocator, key: []const u8): Result(Value) {
        if (v := _.get(key)) {
            return Result(Value){ .Ok = v };
        }
        const err = MjError.newFmt(alloc, ErrorKind.MissingArgument, "missing keyword argument '{s}'", .{key}) catch
            MjError.missingArgument("missing keyword argument");
        return Result(Value){ .Err = err };
    }

    /// Looks up an optional boolean keyword argument.
    pub fn getBool(*_, key: []const u8): bool? {
        if (v := _.get(key)) {
            if (b := v.asBool()) return b;
            return v.isTrue();
        }
        return null;
    }

    /// Looks up an optional string keyword argument.
    pub fn getStr(*_, key: []const u8): ([]const u8)? {
        if (v := _.get(key)) {
            return v.asStr();
        }
        return null;
    }

    /// Looks up an optional signed integer keyword argument.
    pub fn getI64(*_, key: []const u8): i64? {
        if (v := _.get(key)) {
            return v.asI64();
        }
        return null;
    }

    /// Looks up an optional `usize` keyword argument.
    pub fn getUsize(*_, key: []const u8): usize? {
        if (v := _.get(key)) {
            return v.asUsize();
        }
        return null;
    }

    /// Checks that all keyword arguments were consumed; returns `TooManyArguments` if any remain unused.
    pub fn assertAllUsed(alloc: std.mem.Allocator): MjError? {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (!_.isUsed(i)) {
                const kname = _.entries[i].key.asStr() ?? "<key>";
                return MjError.newFmt(alloc, ErrorKind.TooManyArguments, "unknown keyword argument '{s}'", .{kname}) catch
                    MjError.tooManyArguments("unknown keyword argument");
            }
        }
        return null;
    }

    /// Frees optional overflow tracking buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.extra_used.deinit();
    }
}
