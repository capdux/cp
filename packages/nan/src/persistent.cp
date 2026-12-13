// nan::persistent — Nan::Persistent, Nan::Global, WeakCallbackInfo & PersistentTable
const std = @import("std");
import { NanValue } from "./value.cp";

/// Weak callback invocation mode matching `Nan::WeakCallbackType`.
pub enum NanWeakCallbackType {
    parameter,
    internal_fields,
    finalizer,
}

/// Context passed into weak finalizer callbacks (`Nan::WeakCallbackInfo<T>`).
pub struct NanWeakCallbackInfo {
    pub slot_id: u64,
    pub parameter: usize,
    pub internal_field_0: usize,
    pub internal_field_1: usize,
    pub callback_type: NanWeakCallbackType,
    pub second_pass_scheduled: bool,

    pub static fn init(slot_id: u64, param: usize, kind: NanWeakCallbackType): NanWeakCallbackInfo {
        return NanWeakCallbackInfo{
            slot_id: slot_id,
            parameter: param,
            internal_field_0: 0,
            internal_field_1: 0,
            callback_type: kind,
            second_pass_scheduled: false,
        };
    }

    pub fn getParameter(): usize {
        return _.parameter;
    }

    pub fn getInternalField(idx: usize): usize {
        if (idx == 0) return _.internal_field_0;
        if (idx == 1) return _.internal_field_1;
        return 0;
    }

    pub fn setSecondPassCallback(*_) {
        _.second_pass_scheduled = true;
    }
}

pub const NanWeakCallbackFn = *const fn (*NanWeakCallbackInfo) void;

/// `Nan::Persistent<T>` handle referencing a slot in `NanPersistentTable`.
pub struct NanPersistent {
    pub slot_id: u64,
    pub is_weak: bool,
    pub independent: bool,
    pub value: NanValue,
    pub weak_param: usize,
    pub weak_type: NanWeakCallbackType,

    pub static fn empty(): NanPersistent {
        return NanPersistent{
            slot_id: 0,
            is_weak: false,
            independent: false,
            value: NanValue.undefinedVal(),
            weak_param: 0,
            weak_type: .parameter,
        };
    }

    pub static fn init(slot_id: u64, val: NanValue): NanPersistent {
        return NanPersistent{
            slot_id: slot_id,
            is_weak: false,
            independent: false,
            value: val,
            weak_param: 0,
            weak_type: .parameter,
        };
    }

    pub fn isEmpty(): bool {
        return _.slot_id == 0;
    }

    pub fn isNearDeath(): bool {
        return _.is_weak and _.slot_id != 0;
    }

    pub fn reset(*_) {
        _.slot_id = 0;
        _.is_weak = false;
        _.independent = false;
        _.value = NanValue.undefinedVal();
        _.weak_param = 0;
    }

    pub fn resetWith(*_, slot_id: u64, val: NanValue) {
        _.slot_id = slot_id;
        _.is_weak = false;
        _.value = val;
    }

    pub fn setWeak(*_, param: usize, kind: NanWeakCallbackType) {
        _.is_weak = true;
        _.weak_param = param;
        _.weak_type = kind;
    }

    pub fn clearWeak(*_): usize {
        let prev = _.weak_param;
        _.is_weak = false;
        _.weak_param = 0;
        return prev;
    }

    pub fn markIndependent(*_) {
        _.independent = true;
    }

    pub fn isIndependent(): bool {
        return _.independent;
    }

    pub fn toLocal(): NanValue? {
        if (_.slot_id == 0) return null;
        return _.value;
    }

    pub fn eql(other: NanPersistent): bool {
        return _.slot_id == other.slot_id;
    }
}

/// `Nan::Global<T>` move-only global handle wrapper.
pub struct NanGlobal {
    pub inner: NanPersistent,

    pub static fn empty(): NanGlobal {
        return NanGlobal{ inner: NanPersistent.empty() };
    }

    pub static fn fromPersistent(p: NanPersistent): NanGlobal {
        return NanGlobal{ inner: p };
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn reset(*_) {
        _.inner.reset();
    }

    pub fn pass(*_): NanGlobal {
        let moved = NanGlobal{ inner: _.inner };
        _.inner.reset();
        return moved;
    }

    pub fn toLocal(): NanValue? {
        return _.inner.toLocal();
    }
}

/// Slot entry inside `NanPersistentTable`.
pub struct PersistentSlot {
    pub id: u64,
    pub alive: bool,
    pub is_weak: bool,
    pub value: NanValue,
    pub weak_param: usize,
    pub weak_type: NanWeakCallbackType,
    pub finalizer_invoked: bool,
}

/// Isolate-level table managing persistent & weak handles with GC sweep simulation.
pub struct NanPersistentTable {
    pub slots: std.ArrayList(PersistentSlot),
    pub next_id: u64,
    pub weak_sweeps: u64,

    pub static fn init(): NanPersistentTable {
        return NanPersistentTable{
            slots: .empty,
            next_id: 1,
            weak_sweeps: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.slots.deinit(allocator);
    }

    pub fn create(*_, allocator: std.mem.Allocator, val: NanValue): !NanPersistent {
        let id = _.next_id;
        _.next_id += 1;
        try _.slots.append(allocator, PersistentSlot{
            id: id,
            alive: true,
            is_weak: false,
            value: val,
            weak_param: 0,
            weak_type: .parameter,
            finalizer_invoked: false,
        });
        return NanPersistent.init(id, val);
    }

    pub fn markWeak(*_, handle: *NanPersistent, param: usize, kind: NanWeakCallbackType): bool {
        for (i of 0.._.slots.items.len) {
            if (_.slots.items[i].id == handle.slot_id and _.slots.items[i].alive) {
                _.slots.items[i].is_weak = true;
                _.slots.items[i].weak_param = param;
                _.slots.items[i].weak_type = kind;
                handle.setWeak(param, kind);
                return true;
            }
        }
        return false;
    }

    pub fn dispose(*_, handle: *NanPersistent): bool {
        for (i of 0.._.slots.items.len) {
            if (_.slots.items[i].id == handle.slot_id and _.slots.items[i].alive) {
                _.slots.items[i].alive = false;
                handle.reset();
                return true;
            }
        }
        return false;
    }

    pub fn activeCount(): usize {
        let n: usize = 0;
        for (s of _.slots.items) {
            if (s.alive) n += 1;
        }
        return n;
    }

    pub fn weakCount(): usize {
        let n: usize = 0;
        for (s of _.slots.items) {
            if (s.alive and s.is_weak) n += 1;
        }
        return n;
    }

    /// Simulate a V8 GC weak sweep, invoking `cb` for every live weak handle and reclaiming it.
    pub fn sweepWeak(*_, cb: *const fn (*NanWeakCallbackInfo) void): usize {
        let swept: usize = 0;
        for (i of 0.._.slots.items.len) {
            if (_.slots.items[i].alive and _.slots.items[i].is_weak) {
                let info = NanWeakCallbackInfo.init(_.slots.items[i].id, _.slots.items[i].weak_param, _.slots.items[i].weak_type);
                cb(&info);
                _.slots.items[i].finalizer_invoked = true;
                _.slots.items[i].alive = false;
                swept += 1;
            }
        }
        _.weak_sweeps += 1;
        return swept;
    }
}
