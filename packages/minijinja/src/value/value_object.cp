// Dynamic objects (`RangeObject`, `NamespaceObject`, `CyclerObject`, `JoinerObject`,
// `MergeObject`) and `ObjectStore` registry for MiniJinja.
// Ported from `minijinja@3.1.0/src/value/{object.rs, merge_object.rs, namespace_object.rs}`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "../error.cp";
import { Value, ValueKind, ObjectKind, SeqData, MapData, MapEntry } from "./value_core.cp";

/// Describes how a dynamic object is represented for iteration, rendering, and formatting.
/// Mirrors `minijinja::value::ObjectRepr`.
pub enum ObjectRepr {
    Plain,
    Map,
    Seq,
    Iterable,
}

/// Lazy integer range object created by `range(stop)` or `range(start, stop, step)`.
pub struct RangeObject {
    start: i64 = 0,
    stop: i64 = 0,
    step: i64 = 1,

    pub static fn new(start: i64, stop: i64, step: i64): Result(RangeObject) {
        if (step == 0) {
            return Result(RangeObject){ .Err = MjError.invalidOperation("range() step argument must not be zero") };
        }
        return Result(RangeObject){ .Ok = RangeObject{ start: start, stop: stop, step: step } };
    }

    /// Returns the number of integers yielded by this range.
    pub fn len(): usize {
        if (_.step > 0) {
            if (_.start >= _.stop) return 0;
            const diff: u64 = (_.stop - _.start) as u64;
            const st: u64 = _.step as u64;
            return usize((diff + st - 1) / st);
        } else {
            if (_.start <= _.stop) return 0;
            const diff: u64 = (_.start - _.stop) as u64;
            const st: u64 = (-_.step) as u64;
            return usize((diff + st - 1) / st);
        }
    }

    /// Returns the `idx`-th element in the range, or `null` if out of bounds.
    pub fn getAt(idx: usize): i64? {
        if (idx >= _.len()) return null;
        return _.start + (idx as i64) * _.step;
    }

    /// Checks if `val` is contained in this range in O(1) time.
    pub fn containsInt(val: i64): bool {
        if (_.step > 0) {
            if (val < _.start || val >= _.stop) return false;
            return @mod(val - _.start, _.step) == 0;
        } else {
            if (val > _.start || val <= _.stop) return false;
            return @mod(_.start - val, -_.step) == 0;
        }
    }

    /// Materializes this range into a `ValueKind.Seq` (capped at 100,000 elements for safety).
    pub fn toSeqValue(alloc: std.mem.Allocator): Result(Value) {
        const count = _.len();
        if (count > 100000) {
            return Result(Value){ .Err = MjError.invalidOperation("range has too many elements (> 100000)") };
        }
        const seq = SeqData.create(alloc) catch {
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const elem = _.start + (i as i64) * _.step;
            unsafe {
                seq.push(alloc, Value.fromI64(elem)) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
        return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
    }
}

/// Mutable key-value namespace created by `namespace(...)` allowing `{% set ns.x = val %}`.
/// Mirrors `minijinja::value::namespace_object::Namespace`.
pub struct NamespaceObject {
    entries: ManagedVec<MapEntry>,

    pub static fn init(): NamespaceObject {
        return NamespaceObject{ entries: ManagedVec<MapEntry>.init(std.heap.page_allocator) };
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, val: Value)! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (ks := _.entries.items[i].key.asStr()) {
                if (bytesEq(ks, key)) {
                    _.entries.items[i].val.deinit(alloc);
                    _.entries.items[i].val = val;
                    return;
                }
            }
        }
        if (_.entries.len == 0 && _.entries.buf.len == 0) _.entries.alloc = alloc;
        const kv = Value.fromStrOwned(alloc, key)?;
        _.entries.push(MapEntry{ key: kv, val: val })?;
    }

    pub fn get(key: []const u8): Value? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (ks := _.entries.items[i].key.asStr()) {
                if (bytesEq(ks, key)) return _.entries.items[i].val;
            }
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].key.deinit(alloc);
            _.entries.items[i].val.deinit(alloc);
        }
        _.entries.deinit();
    }
}

/// Stateful cycler object created by `cycler(a, b, c)` supporting `.next()`, `.reset()`, `.current`.
pub struct CyclerObject {
    items: ManagedVec<Value>,
    idx: usize = 0,

    pub static fn init(): CyclerObject {
        return CyclerObject{ items: ManagedVec<Value>.init(std.heap.page_allocator), idx: 0 };
    }

    pub fn push(*_, alloc: std.mem.Allocator, val: Value)! {
        if (_.items.len == 0 && _.items.buf.len == 0) _.items.alloc = alloc;
        _.items.push(val)?;
    }

    /// Returns the current item (without advancing) or `Undefined` if empty.
    pub fn current(alloc: std.mem.Allocator): Value! {
        if (_.items.items.len == 0) return Value.undefinedVal();
        return _.items.items[_.idx % _.items.items.len].clone(alloc);
    }

    /// Returns the current item and advances the index cyclically.
    pub fn next(*_, alloc: std.mem.Allocator): Value! {
        if (_.items.items.len == 0) return Value.undefinedVal();
        const cur = _.items.items[_.idx % _.items.items.len].clone(alloc)?;
        _.idx = (_.idx + 1) % _.items.items.len;
        return cur;
    }

    /// Resets the cycler index back to 0.
    pub fn reset(*_) {
        _.idx = 0;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit();
    }
}

/// Stateful joiner object created by `joiner(sep=", ")` returning `""` on first call and `sep` afterwards.
pub struct JoinerObject {
    sep: []const u8 = ", ",
    sep_owned: bool = false,
    used: bool = false,

    pub static fn initOwned(alloc: std.mem.Allocator, sep: []const u8): JoinerObject! {
        const copy = unsafe { alloc.dupe(u8, sep) }?;
        return JoinerObject{
            sep: copy,
            sep_owned: true,
            used: false,
        };
    }

    /// Invokes the joiner: returns `""` on first call, `sep` on subsequent calls.
    pub fn call(*_, alloc: std.mem.Allocator): Value! {
        if (!_.used) {
            _.used = true;
            return Value.fromStrOwned(alloc, "");
        }
        return Value.fromStrOwned(alloc, _.sep);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.sep_owned && _.sep.len > 0) {
            unsafe { alloc.free(_.sep); }
        }
        _.sep = "";
        _.sep_owned = false;
    }
}

/// Lazily merges multiple map `Value`s with earlier maps taking precedence (or last-wins).
/// Mirrors `minijinja::value::merge_object::MergeMaps`.
pub struct MergeObject {
    maps: ManagedVec<Value>,

    pub static fn init(): MergeObject {
        return MergeObject{ maps: ManagedVec<Value>.init(std.heap.page_allocator) };
    }

    pub fn addMap(*_, alloc: std.mem.Allocator, m: Value)! {
        if (_.maps.len == 0 && _.maps.buf.len == 0) _.maps.alloc = alloc;
        _.maps.push(m)?;
    }

    /// Looks up `key` across merged maps (earlier maps take priority, matching MiniJinja).
    pub fn get(key: []const u8): Value? {
        let i: usize = 0;
        while (i < _.maps.items.len) : (i += 1) {
            const m = _.maps.items[i];
            if (m.kind_val == ValueKind.Map && m.map_ptr != null) {
                unsafe {
                    if (v := m.map_ptr.?.getStr(key)) {
                        return v;
                    }
                }
            }
        }
        return null;
    }

    /// Materializes merged maps into a flat `ValueKind.Map`.
    pub fn materialize(alloc: std.mem.Allocator): Value! {
        const out = MapData.create(alloc)?;
        errdefer {
            unsafe {
                out.deinit(alloc);
                unsafe { alloc.destroy(out); }
            }
        }
        // Iterate in reverse so earlier maps overwrite later maps
        let i = _.maps.items.len;
        while (i > 0) {
            i -= 1;
            if (entries := _.maps.items[i].asMapEntries()) {
                let j: usize = 0;
                while (j < entries.len) : (j += 1) {
                    const ck = entries[j].key.clone(alloc)?;
                    const cv = entries[j].val.clone(alloc)?;
                    unsafe {
                        out.set(alloc, ck, cv)?;
                    }
                }
            }
        }
        return Value.fromMapPtr(out);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.maps.items.len) : (i += 1) {
            _.maps.items[i].deinit(alloc);
        }
        _.maps.deinit();
    }
}

/// Module object exported by `{% import "foo.html" as foo %}`.
pub struct ModuleObject {
    name: []const u8 = "",
    name_owned: bool = false,
    exports: ManagedVec<MapEntry>,

    pub static fn initOwned(alloc: std.mem.Allocator, mod_name: []const u8): ModuleObject! {
        return ModuleObject{
            name: unsafe { alloc.dupe(u8, mod_name) }?,
            name_owned: true,
            exports: ManagedVec<MapEntry>.init(alloc),
        };
    }

    pub fn setExport(*_, alloc: std.mem.Allocator, key: []const u8, val: Value)! {
        let i: usize = 0;
        while (i < _.exports.items.len) : (i += 1) {
            if (ks := _.exports.items[i].key.asStr()) {
                if (bytesEq(ks, key)) {
                    _.exports.items[i].val.deinit(alloc);
                    _.exports.items[i].val = val;
                    return;
                }
            }
        }
        const kv = Value.fromStrOwned(alloc, key)?;
        _.exports.push(MapEntry{ key: kv, val: val })?;
    }

    pub fn getExport(key: []const u8): Value? {
        let i: usize = 0;
        while (i < _.exports.items.len) : (i += 1) {
            if (ks := _.exports.items[i].key.asStr()) {
                if (bytesEq(ks, key)) return _.exports.items[i].val;
            }
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name_owned && _.name.len > 0) {
            unsafe { alloc.free(_.name); }
        }
        let i: usize = 0;
        while (i < _.exports.items.len) : (i += 1) {
            _.exports.items[i].key.deinit(alloc);
            _.exports.items[i].val.deinit(alloc);
        }
        _.exports.deinit();
    }
}

/// Tagged slot inside `ObjectStore`.
pub const StoredObject = union(enum) {
    Range: RangeObject,
    Namespace: NamespaceObject,
    Cycler: CyclerObject,
    Joiner: JoinerObject,
    Merge: MergeObject,
    Module: ModuleObject,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_) {
            .Range => {},
            .Namespace => |*ns| ns.deinit(alloc),
            .Cycler => |*cy| cy.deinit(alloc),
            .Joiner => |*jn| jn.deinit(alloc),
            .Merge => |*mg| mg.deinit(alloc),
            .Module => |*md| md.deinit(alloc),
        }
    }
};

/// Arena-like registry owning all dynamic MiniJinja objects allocated during a render session.
/// Objects are referenced by `Value.fromObject(kind, id)` with zero raw `anyopaque` pointers.
pub struct ObjectStore {
    slots: ManagedVec<StoredObject>,

    pub static fn init(): ObjectStore {
        return ObjectStore{ slots: ManagedVec<StoredObject>.init(std.heap.page_allocator) };
    }

    pub fn addRange(*_, alloc: std.mem.Allocator, r: RangeObject): Value! {
        if (_.slots.len == 0 && _.slots.buf.len == 0) _.slots.alloc = alloc;
        const id = _.slots.items.len;
        _.slots.push(StoredObject{ .Range = r })?;
        return Value.fromObject(ObjectKind.Range, id);
    }

    pub fn addNamespace(*_, alloc: std.mem.Allocator, ns: NamespaceObject): Value! {
        if (_.slots.len == 0 && _.slots.buf.len == 0) _.slots.alloc = alloc;
        const id = _.slots.items.len;
        _.slots.push(StoredObject{ .Namespace = ns })?;
        return Value.fromObject(ObjectKind.Namespace, id);
    }

    pub fn addCycler(*_, alloc: std.mem.Allocator, cy: CyclerObject): Value! {
        if (_.slots.len == 0 && _.slots.buf.len == 0) _.slots.alloc = alloc;
        const id = _.slots.items.len;
        _.slots.push(StoredObject{ .Cycler = cy })?;
        return Value.fromObject(ObjectKind.Cycler, id);
    }

    pub fn addJoiner(*_, alloc: std.mem.Allocator, jn: JoinerObject): Value! {
        if (_.slots.len == 0 && _.slots.buf.len == 0) _.slots.alloc = alloc;
        const id = _.slots.items.len;
        _.slots.push(StoredObject{ .Joiner = jn })?;
        return Value.fromObject(ObjectKind.Joiner, id);
    }

    pub fn addMerge(*_, alloc: std.mem.Allocator, mg: MergeObject): Value! {
        if (_.slots.len == 0 && _.slots.buf.len == 0) _.slots.alloc = alloc;
        const id = _.slots.items.len;
        _.slots.push(StoredObject{ .Merge = mg })?;
        return Value.fromObject(ObjectKind.Merge, id);
    }

    pub fn addModule(*_, alloc: std.mem.Allocator, md: ModuleObject): Value! {
        if (_.slots.len == 0 && _.slots.buf.len == 0) _.slots.alloc = alloc;
        const id = _.slots.items.len;
        _.slots.push(StoredObject{ .Module = md })?;
        return Value.fromObject(ObjectKind.Module, id);
    }

    /// Looks up an attribute on a dynamic object handle.
    pub fn getAttr(*_, alloc: std.mem.Allocator, obj_id: usize, attr: []const u8): Result(Value) {
        if (obj_id >= _.slots.items.len) {
            return Result(Value){ .Ok = Value.undefinedVal() };
        }
        switch (_.slots.items[obj_id]) {
            .Namespace => |ns| {
                if (v := ns.get(attr)) {
                    const c = v.clone(alloc) catch {
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    return Result(Value){ .Ok = c };
                }
                return Result(Value){ .Ok = Value.undefinedVal() };
            },
            .Cycler => |cy| {
                if (bytesEq(attr, "current")) {
                    const c = cy.current(alloc) catch {
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    return Result(Value){ .Ok = c };
                }
                return Result(Value){ .Ok = Value.undefinedVal() };
            },
            .Merge => |mg| {
                if (v := mg.get(attr)) {
                    const c = v.clone(alloc) catch {
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    return Result(Value){ .Ok = c };
                }
                return Result(Value){ .Ok = Value.undefinedVal() };
            },
            .Module => |md| {
                if (v := md.getExport(attr)) {
                    const c = v.clone(alloc) catch {
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    return Result(Value){ .Ok = c };
                }
                return Result(Value){ .Ok = Value.undefinedVal() };
            },
            else => return Result(Value){ .Ok = Value.undefinedVal() },
        }
    }

    /// Sets an attribute on a mutable `Namespace` object (`{% set ns.attr = val %}`).
    pub fn setAttr(*_, alloc: std.mem.Allocator, obj_id: usize, attr: []const u8, val: Value): MjError? {
        if (obj_id >= _.slots.items.len) {
            return MjError.invalidOperation("invalid object handle");
        }
        switch (_.slots.items[obj_id]) {
            .Namespace => |*ns| {
                ns.set(alloc, attr, val) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            },
            else => return MjError.invalidOperation("cannot assign attribute on non-namespace object"),
        }
    }

    /// Invokes a callable dynamic object (`joiner()`).
    pub fn callObject(*_, alloc: std.mem.Allocator, obj_id: usize): Result(Value) {
        if (obj_id >= _.slots.items.len) {
            return Result(Value){ .Err = MjError.invalidOperation("invalid callable object") };
        }
        switch (_.slots.items[obj_id]) {
            .Joiner => |*jn| {
                const res = jn.call(alloc) catch {
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                return Result(Value){ .Ok = res };
            },
            else => return Result(Value){ .Err = MjError.invalidOperation("object is not callable") },
        }
    }

    /// Calls a named method on a dynamic object (e.g. `cycler.next()`, `cycler.reset()`).
    pub fn callMethod(*_, alloc: std.mem.Allocator, obj_id: usize, method: []const u8): Result(Value) {
        if (obj_id >= _.slots.items.len) {
            return Result(Value){ .Err = MjError.invalidOperation("invalid object handle") };
        }
        switch (_.slots.items[obj_id]) {
            .Cycler => |*cy| {
                if (bytesEq(method, "next")) {
                    const res = cy.next(alloc) catch {
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    return Result(Value){ .Ok = res };
                }
                if (bytesEq(method, "reset")) {
                    cy.reset();
                    return Result(Value){ .Ok = Value.none() };
                }
                const err = MjError.unknownMethod(alloc, "cycler", method) catch
                    MjError.new(ErrorKind.UnknownMethod, "unknown cycler method");
                return Result(Value){ .Err = err };
            },
            else => {
                const err = MjError.unknownMethod(alloc, "object", method) catch
                    MjError.new(ErrorKind.UnknownMethod, "unknown method");
                return Result(Value){ .Err = err };
            },
        }
    }

    /// Materializes an iterable object (like `Range` or `Merge`) into a sequence or map `Value`.
    pub fn toIterableSeq(alloc: std.mem.Allocator, obj_id: usize): Result(Value) {
        if (obj_id >= _.slots.items.len) {
            return Result(Value){ .Err = MjError.invalidOperation("invalid object handle") };
        }
        switch (_.slots.items[obj_id]) {
            .Range => |r| return r.toSeqValue(alloc),
            .Merge => |mg| {
                const m = mg.materialize(alloc) catch {
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                return Result(Value){ .Ok = m };
            },
            else => return Result(Value){ .Err = MjError.invalidOperation("object is not iterable") },
        }
    }

    /// Returns the length of a stored object, if applicable.
    pub fn objectLen(obj_id: usize): usize? {
        if (obj_id >= _.slots.items.len) return null;
        switch (_.slots.items[obj_id]) {
            .Range => |r| return r.len(),
            .Namespace => |ns| return ns.len(),
            .Cycler => |cy| return cy.items.items.len,
            else => return null,
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            _.slots.items[i].deinit(alloc);
        }
        _.slots.deinit();
    }
}
