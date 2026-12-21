// lib/col/cpVec.cp — Heap-backed growable vector with .data/.len/.cap fields
// Provides a standard owned vector container for packages migrating from legacy Vec<T>.
const std = @import("std");

pub struct CpVec<T> {
    pub data: []T = &.{},
    pub len: usize = 0,
    pub cap: usize = 0,

    pub static fn new(): CpVec<T> {
        return CpVec<T> {
            data: &.{},
            len: 0,
            cap: 0,
        };
    }

    pub static fn withCapacity(capacity: usize): CpVec<T> {
        if (capacity == 0) {
            return CpVec<T>.new();
        }
        const buf = unsafe { std.heap.smp_allocator.alloc(T, capacity) } catch return CpVec<T>.new();
        return CpVec<T> {
            data: buf,
            len: 0,
            cap: capacity,
        };
    }

    pub static fn fromSlice(slice: []const T): CpVec<T> {
        let v = CpVec<T>.withCapacity(slice.len);
        if (slice.len > 0 && v.cap >= slice.len) {
            @memcpy(v.data[0..slice.len], slice);
            v.len = slice.len;
        }
        return v;
    }

    pub fn deinit(*_) {
        if (_.cap > 0) {
            unsafe { std.heap.smp_allocator.free(_.data); }
            _.data = &.{};
            _.len = 0;
            _.cap = 0;
        }
    }

    pub fn reserve(*_, additional: usize) {
        const needed = _.len + additional;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const new_buf = unsafe { std.heap.smp_allocator.alloc(T, new_cap) } catch return;
        if (_.len > 0) {
            @memcpy(new_buf[0.._.len], _.data[0.._.len]);
        }
        if (_.cap > 0) {
            unsafe { std.heap.smp_allocator.free(_.data); }
        }
        _.data = new_buf;
        _.cap = new_cap;
    }

    pub fn push(*_, item: T) {
        if (_.len >= _.cap) {
            _.reserve(1);
        }
        if (_.len < _.cap) {
            _.data[_.len] = item;
            _.len += 1;
        }
    }

    pub fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        return _.data[_.len];
    }

    pub fn get(index: usize): T? {
        if (index >= _.len) return null;
        return _.data[index];
    }

    pub fn at(index: usize): T {
        return _.data[index];
    }

    pub fn getMut(*_, index: usize): (*T)? {
        if (index >= _.len) return null;
        return &_.data[index];
    }

    pub fn set(*_, index: usize, value: T) {
        if (index < _.len) {
            _.data[index] = value;
        }
    }

    pub fn first(): T? {
        if (_.len == 0) return null;
        return _.data[0];
    }

    pub fn last(): T? {
        if (_.len == 0) return null;
        return _.data[_.len - 1];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.len) {
            _.len = new_len;
        }
    }

    pub fn extendFromSlice(*_, slice: []const T) {
        if (slice.len == 0) return;
        _.reserve(slice.len);
        if (_.len + slice.len <= _.cap) {
            @memcpy(_.data[_.len .. _.len + slice.len], slice);
            _.len += slice.len;
        }
    }

    pub fn appendSlice(*_, slice: []const T) {
        _.extendFromSlice(slice);
    }

    pub fn asSlice(): []const T {
        if (_.len == 0) return &.{};
        return _.data[0.._.len];
    }

    pub fn asMutSlice(*_): []T {
        if (_.len == 0) return &.{};
        return _.data[0.._.len];
    }

    pub fn clone(): CpVec<T> {
        return CpVec<T>.fromSlice(_.asSlice());
    }

    pub fn remove(*_, index: usize): T? {
        if (index >= _.len) return null;
        const item = _.data[index];
        let i = index;
        while (i + 1 < _.len) {
            _.data[i] = _.data[i + 1];
            i += 1;
        }
        _.len -= 1;
        return item;
    }

    pub fn insert(*_, index: usize, value: T) {
        const pos = if (index > _.len) _.len else index;
        if (_.len >= _.cap) {
            _.reserve(1);
        }
        if (_.len < _.cap) {
            let i = _.len;
            while (i > pos) {
                _.data[i] = _.data[i - 1];
                i -= 1;
            }
            _.data[pos] = value;
            _.len += 1;
        }
    }

    pub fn swapRemove(*_, index: usize): T? {
        if (index >= _.len) return null;
        const item = _.data[index];
        _.len -= 1;
        if (index < _.len) {
            _.data[index] = _.data[_.len];
        }
        return item;
    }
}
