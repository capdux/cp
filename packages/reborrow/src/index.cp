// Source: crates.io/reborrow@0.5.5 (https://github.com/sarah-ek/reborrow/, MIT) | Upstream LOC: 291 -> CP LOC: 296 (101.7%)
// Emulate explicit reborrowing for generalized reference types in CP.
// Provides Ref, RefMut, OptRef, OptRefMut, SliceRef, SliceRefMut, and
// Reborrow / ReborrowMut / IntoConst / AsGeneralizedRef / AsGeneralizedMut / Coerce helpers.

/// Generalized immutable reference wrapper (`&'a T`).
pub fn Ref(comptime T: type): type {
    return struct {
        const Self = @This();
        pub const Target = Self;
        pub const MutTarget = Self;
        pub const ConstTarget = Self;

        ptr: *const T,

        pub static fn init(p: *const T): Self {
            return Self{ .ptr = p };
        }

        pub static fn fromMut(p: *T): Self {
            return Self{ .ptr = p };
        }

        /// Immutable reborrow (`Reborrow::rb`).
        pub fn rb(): Self {
            return Self{ .ptr = _.ptr };
        }

        /// Mutable reborrow on an immutable ref yields an immutable ref (`ReborrowMut::rb_mut`).
        pub fn rbMut(*_): Self {
            return Self{ .ptr = _.ptr };
        }

        /// Consume into an immutable reference (`IntoConst::into_const`).
        pub fn intoConst(): Self {
            return _;
        }

        /// Generalized read-only view (`AsGeneralizedRef::as_generalized_ref`).
        pub fn asGeneralizedRef(): *const T {
            return _.ptr;
        }

        /// Dereference by value.
        pub fn get(): T {
            return _.ptr.*;
        }

        /// Raw const pointer access.
        pub fn asPtr(): *const T {
            return _.ptr;
        }

        /// Pointer address equality.
        pub fn ptrEq(other: Self): bool {
            return @intFromPtr(_.ptr) == @intFromPtr(other.ptr);
        }
    };
}

/// Generalized mutable reference wrapper (`&'a mut T`).
pub fn RefMut(comptime T: type): type {
    return struct {
        const Self = @This();
        pub const Target = Ref(T);
        pub const MutTarget = Self;
        pub const ConstTarget = Ref(T);

        ptr: *T,

        pub static fn init(p: *T): Self {
            return Self{ .ptr = p };
        }

        /// Immutable reborrow (`Reborrow::rb` for `&'a mut T` -> `&'short T`).
        pub fn rb(): Ref(T) {
            return Ref(T).init(_.ptr);
        }

        /// Mutable reborrow (`ReborrowMut::rb_mut` for `&'a mut T` -> `&'short mut T`).
        pub fn rbMut(*_): Self {
            return Self{ .ptr = _.ptr };
        }

        /// Downgrade mutable reference into immutable reference (`IntoConst::into_const`).
        pub fn intoConst(): Ref(T) {
            return Ref(T).init(_.ptr);
        }

        /// Generalized read-only view (`AsGeneralizedRef::as_generalized_ref`).
        pub fn asGeneralizedRef(): *const T {
            return _.ptr;
        }

        /// Generalized mutable view (`AsGeneralizedMut::as_generalized_mut`).
        pub fn asGeneralizedMut(*_): *T {
            return _.ptr;
        }

        /// Read underlying value.
        pub fn get(): T {
            return _.ptr.*;
        }

        /// Overwrite underlying value.
        pub fn set(*_, value: T) {
            _.ptr.* = value;
        }

        /// Replace underlying value and return the previous value.
        pub fn replace(*_, value: T): T {
            const old = _.ptr.*;
            _.ptr.* = value;
            return old;
        }

        /// Swap values between two mutable references.
        pub fn swap(*_, other: *Self) {
            const tmp = _.ptr.*;
            _.ptr.* = other.ptr.*;
            other.ptr.* = tmp;
        }

        /// Raw mutable pointer access.
        pub fn asPtr(*_): *T {
            return _.ptr;
        }

        /// Raw const pointer access.
        pub fn asConstPtr(): *const T {
            return _.ptr;
        }
    };
}

/// Generalized optional immutable reference (`Option<&'a T>`).
pub fn OptRef(comptime T: type): type {
    return struct {
        const Self = @This();
        pub const Target = Self;
        pub const MutTarget = Self;
        pub const ConstTarget = Self;

        inner: (*const T)?,

        pub static fn none(): Self { return Self{ .inner = null }; }
        pub static fn some(p: *const T): Self { return Self{ .inner = p }; }
        pub fn isSome(): bool { return _.inner != null; }
        pub fn isNone(): bool { return _.inner == null; }
        pub fn rb(): Self { return Self{ .inner = _.inner }; }
        pub fn rbMut(*_): Self { return Self{ .inner = _.inner }; }
        pub fn intoConst(): Self { return _; }
        pub fn asGeneralizedRef(): (*const T)? { return _.inner; }
        pub fn getOr(fallback: T): T {
            if (p := _.inner) return p.*;
            return fallback;
        }
    };
}

/// Generalized optional mutable reference (`Option<&'a mut T>`).
pub fn OptRefMut(comptime T: type): type {
    return struct {
        const Self = @This();
        pub const Target = OptRef(T);
        pub const MutTarget = Self;
        pub const ConstTarget = OptRef(T);

        inner: (*T)?,

        pub static fn none(): Self { return Self{ .inner = null }; }
        pub static fn some(p: *T): Self { return Self{ .inner = p }; }
        pub fn isSome(): bool { return _.inner != null; }
        pub fn isNone(): bool { return _.inner == null; }

        pub fn rb(): OptRef(T) {
            if (p := _.inner) return OptRef(T).some(p);
            return OptRef(T).none();
        }

        pub fn rbMut(*_): Self { return Self{ .inner = _.inner }; }

        pub fn intoConst(): OptRef(T) {
            if (p := _.inner) return OptRef(T).some(p);
            return OptRef(T).none();
        }

        pub fn asGeneralizedRef(): (*const T)? {
            if (p := _.inner) return p;
            return null;
        }

        pub fn asGeneralizedMut(*_): (*T)? { return _.inner; }

        pub fn setIfSome(*_, value: T): bool {
            if (p := _.inner) {
                let mp = p;
                mp.* = value;
                return true;
            }
            return false;
        }

        pub fn getOr(fallback: T): T {
            if (p := _.inner) return p.*;
            return fallback;
        }
    };
}

/// Generalized immutable slice reference (`&'a [T]`).
pub fn SliceRef(comptime T: type): type {
    return struct {
        const Self = @This();
        slice: []const T,

        pub static fn init(s: []const T): Self { return Self{ .slice = s }; }
        pub fn rb(): Self { return Self{ .slice = _.slice }; }
        pub fn rbMut(*_): Self { return Self{ .slice = _.slice }; }
        pub fn intoConst(): Self { return _; }
        pub fn asGeneralizedRef(): []const T { return _.slice; }
        pub fn len(): usize { return _.slice.len; }
        pub fn isEmpty(): bool { return _.slice.len == 0; }
        pub fn at(idx: usize): T? {
            if (idx >= _.slice.len) return null;
            return _.slice[idx];
        }
        pub fn subslice(start: usize, end: usize): Self {
            const s = if (start > _.slice.len) _.slice.len else start;
            const e = if (end > _.slice.len) _.slice.len else if (end < s) s else end;
            return Self{ .slice = _.slice[s..e] };
        }
    };
}

/// Generalized mutable slice reference (`&'a mut [T]`).
pub fn SliceRefMut(comptime T: type): type {
    return struct {
        const Self = @This();
        slice: []T,

        pub static fn init(s: []T): Self { return Self{ .slice = s }; }
        pub fn rb(): SliceRef(T) { return SliceRef(T).init(_.slice); }
        pub fn rbMut(*_): Self { return Self{ .slice = _.slice }; }
        pub fn intoConst(): SliceRef(T) { return SliceRef(T).init(_.slice); }
        pub fn asGeneralizedRef(): []const T { return _.slice; }
        pub fn asGeneralizedMut(*_): []T { return _.slice; }
        pub fn len(): usize { return _.slice.len; }
        pub fn isEmpty(): bool { return _.slice.len == 0; }
        pub fn at(idx: usize): T? {
            if (idx >= _.slice.len) return null;
            return _.slice[idx];
        }
        pub fn setAt(*_, idx: usize, val: T): bool {
            if (idx >= _.slice.len) return false;
            _.slice[idx] = val;
            return true;
        }
    };
}

/// Generic `Reborrow::rb` free helper for any type implementing `.rb()`.
pub fn reborrow(x: anytype): @TypeOf(x.rb()) {
    return x.rb();
}

/// Generic `ReborrowMut::rb_mut` free helper for any pointer to a type implementing `.rbMut()`.
pub fn reborrowMut(x: anytype): @TypeOf(x.rbMut()) {
    return x.rbMut();
}

/// Generic `IntoConst::into_const` free helper for any type implementing `.intoConst()`.
pub fn intoConst(x: anytype): @TypeOf(x.intoConst()) {
    return x.intoConst();
}

/// Generic `AsGeneralizedRef::as_generalized_ref` helper.
pub fn asGeneralizedRef(x: anytype): @TypeOf(x.asGeneralizedRef()) {
    return x.asGeneralizedRef();
}

/// Generic `AsGeneralizedMut::as_generalized_mut` helper.
pub fn asGeneralizedMut(x: anytype): @TypeOf(x.asGeneralizedMut()) {
    return x.asGeneralizedMut();
}

/// Coercion helpers (`Coerce`) for downgrading mutable pointers/slices to immutable ones.
pub const Coerce = struct {
    pub static fn toConst(comptime T: type, p: *T): *const T { return p; }
    pub static fn toRef(comptime T: type, p: *T): Ref(T) { return Ref(T).init(p); }
    pub static fn sliceToConst(comptime T: type, s: []T): []const T { return s; }
    pub static fn optToConst(comptime T: type, p: (*T)?): (*const T)? {
        if (v := p) return v;
        return null;
    }
};
