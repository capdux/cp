import std from "std";

pub struct RemoteAlloc {
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): RemoteAlloc {
        return RemoteAlloc{ alloc: alloc };
    }

    pub static fn createObj(comptime T: type, alloc: std.mem.Allocator): (*T)! {
        return unsafe { alloc.create(T) };
    }

    pub static fn destroyObj(alloc: std.mem.Allocator, ptr: anytype) {
        unsafe { alloc.destroy(ptr); }
    }

    pub static fn allocTyped(comptime T: type, alloc: std.mem.Allocator, n: usize): std.mem.Allocator.Error![]T {
        if (n == 0) return &.{};
        return unsafe { alloc.alloc(T, n) };
    }

    pub static fn freeTyped(comptime T: type, alloc: std.mem.Allocator, s: []const T) {
        if (s.len > 0) {
            unsafe { alloc.free(s); }
        }
    }

    pub fn createViaInst(*_, comptime T: type): (*T)! {
        return unsafe { _.alloc.create(T) };
    }

    pub static fn maybeDefault(comptime T: type, ok: bool, val: T): T? {
        if (ok) return val;
        return null;
    }
}

pub fn remoteMakeObj(comptime T: type, alloc: std.mem.Allocator): (*T)! {
    return unsafe { alloc.create(T) };
}
