// Ergonomic fluent builders (`ContextBuilder`, `SeqBuilder`, `ContextOverlay`)
// providing CP equivalents of MiniJinja's `context!{}` and `value!()` macros.
// Ported from `minijinja@3.1.0/src/macros.rs` concepts.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "./error.cp";
import { Value, ValueKind, SeqData, MapData } from "./value/value_core.cp";
import { valueFromJson } from "./value/value_serde.cp";
import { deepMergeValues } from "./value/value_tuple.cp";

/// Fluent builder for constructing a MiniJinja map `Value` (equivalent to `context!{ ... }`).
pub struct ContextBuilder {
    alloc: std.mem.Allocator,
    map_ptr: *MapData!,
    consumed: bool = false,

    /// Initializes a new empty `ContextBuilder`.
    pub static fn init(alloc: std.mem.Allocator): ContextBuilder! {
        const ptr = MapData.create(alloc)?;
        return ContextBuilder{
            alloc: alloc,
            map_ptr: ptr,
            consumed: false,
        };
    }

    /// Sets key `k` to an owned `Value`.
    pub fn set(*_, k: []const u8, val: Value)! {
        unsafe {
            _.map_ptr.setStr(_.alloc, k, val)?;
        }
    }

    /// Sets key `k` to a string value.
    pub fn str(*_, k: []const u8, s: []const u8)! {
        const v = Value.fromStrOwned(_.alloc, s)?;
        _.set(k, v)?;
    }

    /// Sets key `k` to a `safe` (auto-escape-exempt) string value.
    pub fn safeStr(*_, k: []const u8, s: []const u8)! {
        const v = Value.fromSafeStrOwned(_.alloc, s)?;
        _.set(k, v)?;
    }

    /// Sets key `k` to a signed 64-bit integer.
    pub fn int(*_, k: []const u8, n: i64)! {
        _.set(k, Value.fromI64(n))?;
    }

    /// Sets key `k` to an unsigned 64-bit integer.
    pub fn uint(*_, k: []const u8, n: u64)! {
        _.set(k, Value.fromU64(n))?;
    }

    /// Sets key `k` to a 64-bit float.
    pub fn float(*_, k: []const u8, f: f64)! {
        _.set(k, Value.fromF64(f))?;
    }

    /// Sets key `k` to a boolean.
    pub fn boolean(*_, k: []const u8, b: bool)! {
        _.set(k, Value.fromBool(b))?;
    }

    /// Sets key `k` to `none`.
    pub fn noneVal(*_, k: []const u8)! {
        _.set(k, Value.none())?;
    }

    /// Sets key `k` to a string slice converted into a `ValueKind.Seq` of strings.
    pub fn strList(*_, k: []const u8, items: []const []const u8)! {
        let sb = SeqBuilder.init(_.alloc)?;
        errdefer sb.deinit();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            sb.str(items[i])?;
        }
        _.set(k, sb.build())?;
    }

    /// Sets key `k` to an integer slice converted into a `ValueKind.Seq` of `i64`.
    pub fn intList(*_, k: []const u8, items: []const i64)! {
        let sb = SeqBuilder.init(_.alloc)?;
        errdefer sb.deinit();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            sb.int(items[i])?;
        }
        _.set(k, sb.build())?;
    }

    /// Parses `json_src` and binds the parsed `Value` under key `k`.
    pub fn jsonField(*_, k: []const u8, json_src: []const u8): MjError? {
        const res = valueFromJson(_.alloc, json_src);
        if (res.isErr()) return res.unwrapErr();
        _.set(k, res.unwrap()) catch {
            return MjError.new(ErrorKind.InternalError, "out of memory");
        };
        return null;
    }

    /// Merges all entries from another map `Value` (cloning keys and values).
    pub fn mergeMap(*_, other: Value)! {
        if (ents := other.asMapEntries()) {
            let i: usize = 0;
            while (i < ents.len) : (i += 1) {
                let ck = ents[i].key.clone(_.alloc)?;
                const cv = ents[i].val.clone(_.alloc)?;
                unsafe {
                    _.map_ptr.set(_.alloc, ck, cv)?;
                }
            }
        }
    }

    /// Returns the number of entries currently in the builder.
    pub fn len(): usize {
        unsafe {
            return _.map_ptr.entries.items.len;
        }
    }

    /// Finalizes and returns the built `Value` (transfers ownership; `deinit` becomes a no-op).
    pub fn build(*_): Value {
        _.consumed = true;
        return Value.fromMapPtr(_.map_ptr);
    }

    /// Frees memory if `build()` was not called.
    pub fn deinit(*_) {
        if (_.consumed) return;
        unsafe {
            _.map_ptr.deinit(_.alloc);
            _.alloc.destroy(_.map_ptr);
        }
        _.consumed = true;
    }
}

/// Fluent builder for constructing a MiniJinja sequence `Value`.
pub struct SeqBuilder {
    alloc: std.mem.Allocator,
    seq_ptr: *SeqData!,
    consumed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): SeqBuilder! {
        const ptr = SeqData.create(alloc)?;
        return SeqBuilder{
            alloc: alloc,
            seq_ptr: ptr,
            consumed: false,
        };
    }

    pub fn push(*_, val: Value)! {
        unsafe {
            _.seq_ptr.push(_.alloc, val)?;
        }
    }

    pub fn str(*_, s: []const u8)! {
        _.push(Value.fromStrOwned(_.alloc, s)?)?;
    }

    pub fn safeStr(*_, s: []const u8)! {
        _.push(Value.fromSafeStrOwned(_.alloc, s)?)?;
    }

    pub fn int(*_, n: i64)! {
        _.push(Value.fromI64(n))?;
    }

    pub fn float(*_, f: f64)! {
        _.push(Value.fromF64(f))?;
    }

    pub fn boolean(*_, b: bool)! {
        _.push(Value.fromBool(b))?;
    }

    pub fn noneVal(*_)! {
        _.push(Value.none())?;
    }

    pub fn intRange(*_, start: i64, stop: i64)! {
        let cur = start;
        while (cur < stop) : (cur += 1) {
            _.int(cur)?;
        }
    }

    pub fn len(): usize {
        unsafe {
            return _.seq_ptr.items.items.len;
        }
    }

    pub fn build(*_): Value {
        _.consumed = true;
        return Value.fromSeqPtr(_.seq_ptr);
    }

    pub fn deinit(*_) {
        if (_.consumed) return;
        unsafe {
            _.seq_ptr.deinit(_.alloc);
            _.alloc.destroy(_.seq_ptr);
        }
        _.consumed = true;
    }
}

/// A single key-value string pair for quick context construction.
pub struct KvPair {
    key: []const u8 = "",
    val: []const u8 = "",
}

/// Builds a map `Value` from a slice of string `KvPair`s.
pub fn contextFromKvPairs(alloc: std.mem.Allocator, pairs: []const KvPair): Value! {
    let cb = ContextBuilder.init(alloc)?;
    errdefer cb.deinit();
    let i: usize = 0;
    while (i < pairs.len) : (i += 1) {
        cb.str(pairs[i].key, pairs[i].val)?;
    }
    return cb.build();
}

/// Layered context combiner that deep-merges an ordered list of context maps
/// (later layers override earlier layers).
pub struct ContextOverlay {
    layers: ManagedVec<Value>,

    pub static fn init(): ContextOverlay {
        return ContextOverlay{ layers: ManagedVec<Value>.init(std.heap.page_allocator) };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): ContextOverlay {
        return ContextOverlay{ layers: ManagedVec<Value>.init(alloc) };
    }

    pub fn addLayer(*_, alloc: std.mem.Allocator, layer: Value)! {
        if (_.layers.buf.len == 0) _.layers.alloc = alloc;
        _.layers.push(layer)?;
    }

    pub fn layerCount(): usize {
        return _.layers.items.len;
    }

    /// Deep-merges all layers into a single owned `ValueKind.Map`.
    pub fn materialize(alloc: std.mem.Allocator): Value! {
        let acc = Value.emptyMap(alloc)?;
        errdefer acc.deinit(alloc);
        let i: usize = 0;
        while (i < _.layers.items.len) : (i += 1) {
            const next = deepMergeValues(alloc, acc, _.layers.items[i])?;
            acc.deinit(alloc);
            acc = next;
        }
        return acc;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.layers.items.len) : (i += 1) {
            _.layers.items[i].deinit(alloc);
        }
        _.layers.deinit();
    }
}
