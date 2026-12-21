// Growable heap-backed list for prodash internal collections (crates.io/prodash@31.0.1)
const std = @import("std");

/// Generic growable list with deterministic `.push()`, `.clear()`, `.asSlice()`, and `.deinit()`.
pub struct List<T> {
    pub ptr: []T,
    pub len: usize,
    pub cap: usize,

    pub static fn new(): List<T> {
        let empty: [0]T = [];
        return List<T>{ ptr: empty[0..0], len: 0, cap: 0 };
    }

    pub fn deinit(*_) {
        if (_.cap > 0) {
            unsafe { std.heap.page_allocator.free(_.ptr); }
        }
        let empty: [0]T = [];
        _.ptr = empty[0..0];
        _.len = 0;
        _.cap = 0;
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn asSlice(): []const T {
        return _.ptr[0.._.len];
    }

    pub fn asMutSlice(*_): []T {
        return _.ptr[0.._.len];
    }

    pub fn push(*_, item: T) {
        if (_.len >= _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            let new_buf = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            for (i of 0.._.len) {
                new_buf[i] = _.ptr[i];
            }
            if (_.cap > 0) {
                unsafe { std.heap.page_allocator.free(_.ptr); }
            }
            _.ptr = new_buf;
            _.cap = new_cap;
        }
        _.ptr[_.len] = item;
        _.len += 1;
    }

    pub fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        return _.ptr[_.len];
    }
}
