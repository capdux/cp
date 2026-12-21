// Source: crates.io/borrow-or-share@0.2.4 (https://github.com/yescallop/borrow-or-share, MIT-0) | Upstream LOC: 312 -> CP LOC: 337 (108.0%)
//
// Traits and generic containers for either borrowing or sharing data.
// Ports `borrow-or-share`'s `Ref`, `Bos`, and `BorrowOrShare` abstractions
// and standard container adapters into pure CP.

const std = @import("std");

/// Indicates whether a `Bos` projection borrows from the container itself
/// or shares an underlying reference with a potentially longer lifetime.
export enum BorrowMode {
    Borrowed,
    Shared,
}

/// Internal reference wrapper mirroring `internal::Ref<T>` in upstream.
/// Carries the projected slice alongside its `BorrowMode`.
export fn Ref(comptime T: type) -> type {
    return struct {
        data: []const T,
        mode: BorrowMode,

        pub static fn borrowed(slice: []const T) -> @This() {
            return @This() { data: slice, mode: BorrowMode.Borrowed };
        }

        pub static fn shared(slice: []const T) -> @This() {
            return @This() { data: slice, mode: BorrowMode.Shared };
        }

        pub fn cast() -> []const T { return _.data; }
        pub fn asSlice() -> []const T { return _.data; }
        pub fn len() -> usize { return _.data.len; }
        pub fn isEmpty() -> bool { return _.data.len == 0; }
        pub fn isShared() -> bool { return _.mode == BorrowMode.Shared; }
        pub fn isBorrowed() -> bool { return _.mode == BorrowMode.Borrowed; }
    };
}

/// Owned heap-allocated UTF-8 string buffer (corresponds to Rust `String`).
export struct OwnedString {
    alloc: std.mem.Allocator,
    buf: []u8,

    pub static fn init(alloc: std.mem.Allocator, s: []const u8) -> !OwnedString {
        const copy = try unsafe { alloc.dupe(u8, s) };
        return OwnedString { alloc: alloc, buf: copy };
    }

    pub fn deinit() {
        unsafe { _.alloc.free(_.buf); }
    }

    pub fn asStr() -> []const u8 {
        return _.buf;
    }

    pub fn borrowOrShare() -> Ref(u8) {
        return Ref(u8).borrowed(_.buf);
    }
}

/// Owned null-terminated C string buffer (corresponds to Rust `CString` -> `CStr`).
export struct CStringBuf {
    alloc: std.mem.Allocator,
    buf: [:0]u8,

    pub static fn init(alloc: std.mem.Allocator, s: []const u8) -> !CStringBuf {
        const copy = try alloc.dupeSentinel(u8, s, 0);
        return CStringBuf { alloc: alloc, buf: copy };
    }

    pub fn deinit() {
        unsafe { _.alloc.free(_.buf); }
    }

    pub fn asCStr() -> [:0]const u8 {
        return _.buf;
    }

    pub fn borrowOrShare() -> Ref(u8) {
        return Ref(u8).borrowed(_.buf[0.._.buf.len]);
    }
}

/// Owned OS path buffer (corresponds to Rust `PathBuf` -> `Path` / `OsString` -> `OsStr`).
export struct PathBuf {
    alloc: std.mem.Allocator,
    buf: []u8,

    pub static fn init(alloc: std.mem.Allocator, path: []const u8) -> !PathBuf {
        const copy = try unsafe { alloc.dupe(u8, path) };
        return PathBuf { alloc: alloc, buf: copy };
    }

    pub fn deinit() {
        unsafe { _.alloc.free(_.buf); }
    }

    pub fn asPath() -> []const u8 {
        return _.buf;
    }

    pub fn borrowOrShare() -> Ref(u8) {
        return Ref(u8).borrowed(_.buf);
    }
}

/// Borrowed-or-owned copy-on-write slice (corresponds to Rust `Cow<'_, [T]>`).
export fn CowSlice(comptime T: type) -> type {
    return union(enum) {
        borrowed: []const T,
        owned: struct {
            alloc: std.mem.Allocator,
            buf: []T,
        },

        pub static fn fromBorrowed(s: []const T) -> @This() {
            return @This() { borrowed: s };
        }

        pub static fn fromOwned(alloc: std.mem.Allocator, s: []const T) -> !@This() {
            const copy = try unsafe { alloc.dupe(T, s) };
            return @This() { owned: .{ .alloc = alloc, .buf = copy } };
        }

        pub fn deinit() {
            switch (_) {
                .borrowed => {},
                .owned => |o| unsafe { o.alloc.free(o.buf) },
            }
        }

        pub fn asSlice() -> []const T {
            return switch (_) {
                .borrowed => |b| b,
                .owned => |o| o.buf,
            };
        }

        pub fn borrowOrShare() -> Ref(T) {
            return switch (_) {
                .borrowed => |b| Ref(T).borrowed(b),
                .owned => |o| Ref(T).borrowed(o.buf),
            };
        }
    };
}

/// Heap-boxed slice (corresponds to Rust `Box<[T]>`).
export fn BoxedSlice(comptime T: type) -> type {
    return struct {
        alloc: std.mem.Allocator,
        buf: []T,

        pub static fn init(alloc: std.mem.Allocator, s: []const T) -> !@This() {
            const copy = try unsafe { alloc.dupe(T, s) };
            return @This() { alloc: alloc, buf: copy };
        }

        pub fn deinit() {
            unsafe { _.alloc.free(_.buf); }
        }

        pub fn borrowOrShare() -> Ref(T) {
            return Ref(T).borrowed(_.buf);
        }
    };
}

/// Reference-counted slice (corresponds to Rust `Rc<[T]>`).
export fn RcSlice(comptime T: type) -> type {
    return struct {
        const Inner = struct {
            alloc: std.mem.Allocator,
            count: usize,
            buf: []T,
        };
        ptr: *Inner,

        pub static fn init(alloc: std.mem.Allocator, s: []const T) -> !@This() {
            const copy = try unsafe { alloc.dupe(T, s) };
            errdefer { unsafe { alloc.free(copy); } }
            let inner = try unsafe { alloc.create(Inner) };
            inner.* = Inner { alloc: alloc, count: 1, buf: copy };
            return @This() { ptr: inner };
        }

        pub fn clone() -> @This() {
            let p = _.ptr;
            p.count += 1;
            return @This() { ptr: p };
        }

        pub fn deinit() {
            let p = _.ptr;
            p.count -= 1;
            if (p.count == 0) {
                const a = p.alloc;
                a.free(p.buf);
                a.destroy(p);
            }
        }

        pub fn strongCount() -> usize {
            return _.ptr.count;
        }

        pub fn borrowOrShare() -> Ref(T) {
            return Ref(T).borrowed(_.ptr.buf);
        }
    };
}

/// Atomically reference-counted slice (corresponds to Rust `Arc<[T]>`).
export fn ArcSlice(comptime T: type) -> type {
    return struct {
        const Inner = struct {
            alloc: std.mem.Allocator,
            count: std.atomic.Value(usize),
            buf: []T,
        };
        ptr: *Inner,

        pub static fn init(alloc: std.mem.Allocator, s: []const T) -> !@This() {
            const copy = try unsafe { alloc.dupe(T, s) };
            errdefer { unsafe { alloc.free(copy); } }
            let inner = try unsafe { alloc.create(Inner) };
            inner.* = Inner {
                alloc: alloc,
                count: std.atomic.Value(usize).init(1),
                buf: copy,
            };
            return @This() { ptr: inner };
        }

        pub fn clone() -> @This() {
            let p = _.ptr;
            * = p.count.fetchAdd(1, .monotonic);
            return @This() { ptr: p };
        }

        pub fn deinit() {
            let p = _.ptr;
            if (p.count.fetchSub(1, .acq_rel) == 1) {
                const a = p.alloc;
                a.free(p.buf);
                a.destroy(p);
            }
        }

        pub fn strongCount() -> usize {
            return _.ptr.count.load(.acquire);
        }

        pub fn borrowOrShare() -> Ref(T) {
            return Ref(T).borrowed(_.ptr.buf);
        }
    };
}

/// Comptime `Bos` trait dispatch: projects any supported container or reference
/// (`[]const T`, `[]T`, `*[N]const T`, `*[N]T`, `[N]T`, `OwnedString`,
/// `CStringBuf`, `PathBuf`, `CowSlice(T)`, `BoxedSlice(T)`, `RcSlice(T)`,
/// `ArcSlice(T)`, or any custom type implementing `borrowOrShare() -> Ref(T)`)
/// into `Ref(T)`.
export fn bos(comptime T: type, value: anytype) -> Ref(T) {
    const V = @TypeOf(value);
    const info = @typeInfo(V);
    switch (info) {
        .pointer => |ptr| {
            if (ptr.size == .slice) {
                if (ptr.attrs.@"const") {
                    return Ref(T).shared(value);
                } else {
                    return Ref(T).borrowed(value);
                }
            }
            if (ptr.size == .one) {
                const child_info = @typeInfo(ptr.child);
                if (child_info == .array) {
                    if (ptr.attrs.@"const") {
                        return Ref(T).shared(value[0..]);
                    } else {
                        return Ref(T).borrowed(value[0..]);
                    }
                }
                if (child_info == .@"struct" or child_info == .@"union") {
                    if (@hasDecl(ptr.child, "borrowOrShare")) {
                        return value.borrowOrShare();
                    }
                }
            }
            @compileError("Unsupported pointer type for borrow-or-share::bos");
        },
        .array => {
            return Ref(T).borrowed(value[0..]);
        },
        .@"struct", .@"union" => {
            if (@hasDecl(V, "borrowOrShare")) {
                return value.borrowOrShare();
            }
            if (@hasField(V, "items")) {
                return Ref(T).borrowed(value.items);
            }
            @compileError("Type must implement borrowOrShare() for borrow-or-share::bos");
        },
        else => @compileError("Unsupported type for borrow-or-share::bos"),
    }
}

/// Convenience `BorrowOrShare` projection returning `[]const T` directly.
export fn borrowOrShare(comptime T: type, value: anytype) -> []const T {
    return bos(T, value).cast();
}

/// Convenience `BorrowOrShare` projection for UTF-8 strings (`[]const u8`).
export fn borrowOrShareStr(value: anytype) -> []const u8 {
    return bos(u8, value).cast();
}

/// Generic `Text(T)` container from the `borrow-or-share` crate walkthrough.
/// Works uniformly over `[]const u8` (sharing), `OwnedString` (borrowing),
/// `CowSlice(u8)`, `BoxedSlice(u8)`, `RcSlice(u8)`, `ArcSlice(u8)`, `PathBuf`,
/// `CStringBuf`, and custom `Bos` types.
export fn Text(comptime T: type) -> type {
    return struct {
        inner: T,

        pub static fn init(inner: T) -> @This() { return @This() { inner: inner }; }
        pub fn asRef() -> Ref(u8) { return bos(u8, _.inner); }
        pub fn asStr() -> []const u8 { return bos(u8, _.inner).cast(); }
        pub fn len() -> usize { return _.asStr().len; }
        pub fn isEmpty() -> bool { return _.asStr().len == 0; }
        pub fn mode() -> BorrowMode { return _.asRef().mode; }
    };
}
