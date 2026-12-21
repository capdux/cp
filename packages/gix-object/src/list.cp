// Growable heap-backed list for gix-object internal collections (crates.io/gix-object@0.67.0)
const std = @import("std");

/// Generic growable list with `.push()`, `.clear()`, `.asSlice()`, and `.deinit()`.
pub struct ObjList<T> {
    pub ptr: []T,
    pub len: usize,
    pub cap: usize,

    pub static fn new(): ObjList<T> {
        let empty: [0]T = [];
        return ObjList<T>{ ptr: empty[0..0], len: 0, cap: 0 };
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
            let i: usize = 0;
            while (i < _.len) {
                new_buf[i] = _.ptr[i];
                i += 1;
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

    pub fn pushSlice(*_, items: []const T) {
        let i: usize = 0;
        while (i < items.len) {
            _.push(items[i]);
            i += 1;
        }
    }

    pub fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        return _.ptr[_.len];
    }
}
