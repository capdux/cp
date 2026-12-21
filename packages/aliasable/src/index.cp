// Source: crates.io/aliasable@0.1.3 (https://github.com/avitex/rust-aliasable, MIT) | Upstream LOC: 552 -> CP LOC: 600 (108.7%)
//
// Basic aliasable (non-`core::ptr::Unique`) types.
//
// Used for escaping `noalias` assumptions when multiple raw pointers may refer
// to the same allocation (e.g., self-referential structs and intrusive graphs).
//
// Ported 1:1 from `aliasable` v0.1.3:
// - `src/lib.rs` (re-exports, `prelude`, `StableDeref`/`AliasableDeref` markers)
// - `src/mut_ref.rs` (`AliasableMut`)
// - `src/boxed.rs` (`UniqueBox`, `AliasableBox`)
// - `src/vec.rs` (`UniqueVec`, `AliasableVec`)
// - `src/string.rs` (`UniqueString`, `AliasableString`)

const std = @import("std");

// ============================================================================
// Pin Wrapper (mirrors `core::pin::Pin<P>`)
// ============================================================================

/// Lightweight pinning wrapper preserving pointer stability across conversions
/// (`fromUniquePin` / `intoUniquePin`).
pub fn Pin(comptime P: type): type {
    return struct {
        const Self = @This();

        pointer: P,

        /// Construct a `Pin(P)` without additional runtime checks (`Pin::new_unchecked`).
        pub static fn newUnchecked(pointer: P): Self {
            return Self { pointer: pointer };
        }

        /// Unwrap the inner pointer (`Pin::into_inner_unchecked`).
        pub fn intoInnerUnchecked(): P {
            return _.pointer;
        }

        /// Borrow the inner pointer immutably.
        pub fn asRef(): *const P {
            return &_.pointer;
        }

        /// Borrow the inner pointer mutably.
        pub fn asMut(*_): *P {
            return &_.pointer;
        }
    };
}

// ============================================================================
// AliasableMut (mirrors `src/mut_ref.rs`)
// ============================================================================

/// Basic aliasable alternative to `*T` (`&mut T`).
///
/// Wraps a non-null mutable pointer so multiple aliasable handles can coexist
/// without asserting exclusive `noalias` semantics while dereferencing is
/// explicitly mediated by the caller.
pub fn AliasableMut(comptime T: type): type {
    return struct {
        const Self = @This();

        pub const IS_STABLE_DEREF: bool = true;
        pub const IS_ALIASABLE_DEREF: bool = true;

        inner: *T,

        /// Construct an `AliasableMut` from a unique mutable pointer (`from_unique`).
        pub static fn fromUnique(ptr: *T): Self {
            return Self { inner: ptr };
        }

        /// Convert back into a non-aliasable mutable pointer (`into_unique`).
        pub static fn intoUnique(aliasable: Self): *T {
            return aliasable.inner;
        }

        /// Convert a pinned `AliasableMut` to a pinned `*T` (`into_unique_pin`).
        pub static fn intoUniquePin(pin: Pin(Self)): Pin(*T) {
            const aliasable = pin.intoInnerUnchecked();
            return Pin(*T).newUnchecked(Self.intoUnique(aliasable));
        }

        /// Convert a pinned `*T` to a pinned `AliasableMut` (`from_unique_pin`).
        pub static fn fromUniquePin(pin: Pin(*T)): Pin(Self) {
            const unique = pin.intoInnerUnchecked();
            return Pin(Self).newUnchecked(Self.fromUnique(unique));
        }

        /// Alias for `fromUnique` (`From<&mut T>`).
        pub static fn from(ptr: *T): Self {
            return Self.fromUnique(ptr);
        }

        /// Shared dereference (`Deref::deref`).
        pub fn deref(): *const T {
            return _.inner;
        }

        /// Mutable dereference (`DerefMut::deref_mut`).
        pub fn derefMut(*_): *T {
            return _.inner;
        }

        /// Shared reference (`AsRef<T>::as_ref`).
        pub fn asRef(): *const T {
            return _.inner;
        }

        /// Mutable reference (`AsMut<T>::as_mut`).
        pub fn asMut(*_): *T {
            return _.inner;
        }

        /// Return the underlying raw pointer address as `usize`.
        pub fn addr(): usize {
            return @intFromPtr(_.inner);
        }

        /// Format the pointed-to value for debugging (`fmt::Debug`).
        pub fn fmtAlloc(alloc: std.mem.Allocator): ![]u8 {
            return try std.fmt.allocPrint(alloc, "{any}", .{ _.inner.* });
        }
    };
}

// ============================================================================
// UniqueBox & AliasableBox (mirrors `src/boxed.rs`)
// ============================================================================

/// Owned heap-allocated single value (mirrors `alloc::boxed::Box<T>`).
pub fn UniqueBox(comptime T: type): type {
    return struct {
        const Self = @This();

        ptr: *T,
        alloc: std.mem.Allocator,

        /// Allocate and initialize a new `UniqueBox` (`Box::new`).
        pub static fn init(alloc: std.mem.Allocator, value: T): !Self {
            let p = try unsafe { alloc.create(T) };
            p.* = value;
            return Self { ptr: p, alloc: alloc };
        }

        /// Allocate and pin a new `UniqueBox` (`Box::pin`).
        pub static fn pin(alloc: std.mem.Allocator, value: T): !Pin(Self) {
            const b = try Self.init(alloc, value);
            return Pin(Self).newUnchecked(b);
        }

        /// Reconstruct from raw pointer and allocator (`Box::from_raw`).
        pub static fn fromRaw(alloc: std.mem.Allocator, ptr: *T): Self {
            return Self { ptr: ptr, alloc: alloc };
        }

        /// Release ownership of the raw pointer without freeing (`Box::into_raw`).
        pub fn intoRaw(): *T {
            return _.ptr;
        }

        /// Shared dereference.
        pub fn deref(): *const T {
            return _.ptr;
        }

        /// Mutable dereference.
        pub fn derefMut(*_): *T {
            return _.ptr;
        }

        /// Free the heap allocation (`Drop`).
        pub fn deinit(*_) {
            unsafe { _.alloc.destroy(_.ptr); }
        }
    };
}

/// Basic aliasable (non-Unique) alternative to `UniqueBox(T)`.
pub fn AliasableBox(comptime T: type): type {
    return struct {
        const Self = @This();

        pub const IS_STABLE_DEREF: bool = true;
        pub const IS_ALIASABLE_DEREF: bool = true;

        ptr: *T,
        alloc: std.mem.Allocator,

        /// Construct an `AliasableBox` from a `UniqueBox` (`from_unique`).
        pub static fn fromUnique(unique: UniqueBox(T)): Self {
            return Self { ptr: unique.ptr, alloc: unique.alloc };
        }

        /// Consume `self` and convert back into a non-aliasable `UniqueBox` (`into_unique`).
        pub static fn intoUnique(aliasable: Self): UniqueBox(T) {
            return UniqueBox(T).fromRaw(aliasable.alloc, aliasable.ptr);
        }

        /// Convert a pinned `AliasableBox` to a pinned `UniqueBox` (`into_unique_pin`).
        pub static fn intoUniquePin(pin: Pin(Self)): Pin(UniqueBox(T)) {
            const aliasable = pin.intoInnerUnchecked();
            return Pin(UniqueBox(T)).newUnchecked(Self.intoUnique(aliasable));
        }

        /// Convert a pinned `UniqueBox` to a pinned `AliasableBox` (`from_unique_pin`).
        pub static fn fromUniquePin(pin: Pin(UniqueBox(T))): Pin(Self) {
            const unique = pin.intoInnerUnchecked();
            return Pin(Self).newUnchecked(Self.fromUnique(unique));
        }

        /// Alias for `fromUnique` (`From<UniqueBox<T>>`).
        pub static fn from(unique: UniqueBox(T)): Self {
            return Self.fromUnique(unique);
        }

        /// Shared dereference (`Deref::deref`).
        pub fn deref(): *const T {
            return _.ptr;
        }

        /// Mutable dereference (`DerefMut::deref_mut`).
        pub fn derefMut(*_): *T {
            return _.ptr;
        }

        /// Shared reference (`AsRef<T>::as_ref`).
        pub fn asRef(): *const T {
            return _.ptr;
        }

        /// Mutable reference (`AsMut<T>::as_mut`).
        pub fn asMut(*_): *T {
            return _.ptr;
        }

        /// Return the underlying raw pointer address as `usize`.
        pub fn addr(): usize {
            return @intFromPtr(_.ptr);
        }

        /// Format the boxed value for debugging (`fmt::Debug`).
        pub fn fmtAlloc(alloc: std.mem.Allocator): ![]u8 {
            return try std.fmt.allocPrint(alloc, "{any}", .{ _.ptr.* });
        }

        /// Reclaim as `UniqueBox` and free the heap allocation (`Drop`).
        pub fn deinit(*_) {
            let unique = UniqueBox(T).fromRaw(_.alloc, _.ptr);
            unique.deinit();
        }
    };
}

// ============================================================================
// UniqueVec & AliasableVec (mirrors `src/vec.rs`)
// ============================================================================

/// Owned growable heap array (mirrors `alloc::vec::Vec<T>`).
pub fn UniqueVec(comptime T: type): type {
    return struct {
        const Self = @This();

        items_ptr: [*]T,
        len_val: usize,
        cap_val: usize,
        alloc: std.mem.Allocator,

        /// Create an empty `UniqueVec`.
        pub static fn init(alloc: std.mem.Allocator): Self {
            return Self {
                items_ptr: undefined,
                len_val: 0,
                cap_val: 0,
                alloc: alloc,
            };
        }

        /// Create a `UniqueVec` by copying `slice`.
        pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const T): !Self {
            if (slice.len == 0) {
                return Self.init(alloc);
            }
            const buf = try unsafe { alloc.alloc(T, slice.len) };
            @memcpy(buf, slice);
            return Self {
                items_ptr: buf.ptr,
                len_val: slice.len,
                cap_val: slice.len,
                alloc: alloc,
            };
        }

        /// Reconstruct from raw parts (`Vec::from_raw_parts`).
        pub static fn fromRawParts(alloc: std.mem.Allocator, ptr: [*]T, length: usize, cap: usize): Self {
            return Self {
                items_ptr: ptr,
                len_val: length,
                cap_val: cap,
                alloc: alloc,
            };
        }

        /// Append one element, growing capacity geometrically when needed.
        pub fn push(*_, value: T): !void {
            if (_.len_val == _.cap_val) {
                const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
                const new_buf = try unsafe { _.alloc.alloc(T, new_cap) };
                if (_.cap_val > 0) {
                    @memcpy(new_buf[0.._.len_val], _.items_ptr[0.._.len_val]);
                    unsafe { _.alloc.free(_.items_ptr[0.._.cap_val]); }
                }
                _.items_ptr = new_buf.ptr;
                _.cap_val = new_cap;
            }
            _.items_ptr[_.len_val] = value;
            _.len_val += 1;
        }

        pub fn len(): usize { return _.len_val; }
        pub fn capacity(): usize { return _.cap_val; }
        pub fn isEmpty(): bool { return _.len_val == 0; }

        pub fn asSlice(): []const T {
            if (_.len_val == 0) {
                return &.{};
            }
            return _.items_ptr[0.._.len_val];
        }

        pub fn asMutSlice(*_): []T {
            if (_.len_val == 0) {
                return &.{};
            }
            return _.items_ptr[0.._.len_val];
        }

        /// Free the backing buffer (`Drop`).
        pub fn deinit(*_) {
            if (_.cap_val > 0) {
                unsafe { _.alloc.free(_.items_ptr[0.._.cap_val]); }
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    };
}

/// Basic aliasable (non-Unique) alternative to `UniqueVec(T)`.
pub fn AliasableVec(comptime T: type): type {
    return struct {
        const Self = @This();

        pub const IS_STABLE_DEREF: bool = true;
        pub const IS_ALIASABLE_DEREF: bool = true;

        ptr: [*]T,
        len_val: usize,
        cap_val: usize,
        alloc: std.mem.Allocator,

        /// Construct an `AliasableVec` from a `UniqueVec` (`from_unique`).
        pub static fn fromUnique(vec: UniqueVec(T)): Self {
            return Self {
                ptr: vec.items_ptr,
                len_val: vec.len_val,
                cap_val: vec.cap_val,
                alloc: vec.alloc,
            };
        }

        /// Consume and convert back into a non-aliasable `UniqueVec` (`into_unique`).
        pub static fn intoUnique(vec: Self): UniqueVec(T) {
            return UniqueVec(T).fromRawParts(vec.alloc, vec.ptr, vec.len_val, vec.cap_val);
        }

        /// Convert a pinned `AliasableVec` to a pinned `UniqueVec` (`into_unique_pin`).
        pub static fn intoUniquePin(pin: Pin(Self)): Pin(UniqueVec(T)) {
            const aliasable = pin.intoInnerUnchecked();
            return Pin(UniqueVec(T)).newUnchecked(Self.intoUnique(aliasable));
        }

        /// Convert a pinned `UniqueVec` to a pinned `AliasableVec` (`from_unique_pin`).
        pub static fn fromUniquePin(pin: Pin(UniqueVec(T))): Pin(Self) {
            const unique = pin.intoInnerUnchecked();
            return Pin(Self).newUnchecked(Self.fromUnique(unique));
        }

        /// Alias for `fromUnique` (`From<UniqueVec<T>>`).
        pub static fn from(vec: UniqueVec(T)): Self {
            return Self.fromUnique(vec);
        }

        pub fn len(): usize { return _.len_val; }
        pub fn capacity(): usize { return _.cap_val; }
        pub fn isEmpty(): bool { return _.len_val == 0; }

        /// Shared slice dereference (`Deref<Target = [T]>`).
        pub fn deref(): []const T {
            if (_.len_val == 0) {
                return &.{};
            }
            return _.ptr[0.._.len_val];
        }

        /// Mutable slice dereference (`DerefMut`).
        pub fn derefMut(*_): []T {
            if (_.len_val == 0) {
                return &.{};
            }
            return _.ptr[0.._.len_val];
        }

        /// Shared reference (`AsRef<[T]>`).
        pub fn asRef(): []const T {
            return _.deref();
        }

        /// Mutable reference (`AsMut<[T]>`).
        pub fn asMut(*_): []T {
            return _.derefMut();
        }

        /// Return the data pointer address as `usize`.
        pub fn addr(): usize {
            if (_.cap_val == 0) {
                return 0;
            }
            return @intFromPtr(_.ptr);
        }

        /// Format elements for debugging (`fmt::Debug`).
        pub fn fmtAlloc(alloc: std.mem.Allocator): ![]u8 {
            return try std.fmt.allocPrint(alloc, "{any}", .{ _.deref() });
        }

        /// Reclaim as `UniqueVec` and free the backing buffer (`Drop`).
        pub fn deinit(*_) {
            let unique = UniqueVec(T).fromRawParts(_.alloc, _.ptr, _.len_val, _.cap_val);
            unique.deinit();
            _.len_val = 0;
            _.cap_val = 0;
        }
    };
}

// ============================================================================
// UniqueString & AliasableString (mirrors `src/string.rs`)
// ============================================================================

/// Owned UTF-8 heap string (mirrors `alloc::string::String`).
pub struct UniqueString {
    bytes: UniqueVec(u8),

    /// Construct from a UTF-8 byte slice.
    pub static fn from(alloc: std.mem.Allocator, s: []const u8): !UniqueString {
        const v = try UniqueVec(u8).fromSlice(alloc, s);
        return UniqueString { bytes: v };
    }

    /// Construct from raw UTF-8 bytes without re-validating (`from_utf8_unchecked`).
    pub static fn fromUtf8Unchecked(vec: UniqueVec(u8)): UniqueString {
        return UniqueString { bytes: vec };
    }

    /// Consume into underlying `UniqueVec(u8)` (`into_bytes`).
    pub fn intoBytes(): UniqueVec(u8) {
        return _.bytes;
    }

    pub fn asStr(): []const u8 { return _.bytes.asSlice(); }
    pub fn asMutStr(*_): []u8 { return _.bytes.asMutSlice(); }
    pub fn len(): usize { return _.bytes.len(); }
    pub fn capacity(): usize { return _.bytes.capacity(); }
    pub fn isEmpty(): bool { return _.bytes.isEmpty(); }

    pub fn deinit(*_) {
        _.bytes.deinit();
    }
}

/// Basic aliasable (non-Unique) alternative to `UniqueString`.
pub struct AliasableString {
    pub const IS_STABLE_DEREF: bool = true;
    pub const IS_ALIASABLE_DEREF: bool = true;

    inner: AliasableVec(u8),

    /// Consume into an `AliasableVec(u8)` of UTF-8 bytes (`into_bytes`).
    pub fn intoBytes(): AliasableVec(u8) {
        return _.inner;
    }

    /// Construct an `AliasableString` from a `UniqueString` (`from_unique`).
    pub static fn fromUnique(s: UniqueString): AliasableString {
        return AliasableString {
            inner: AliasableVec(u8).fromUnique(s.intoBytes()),
        };
    }

    /// Consume and convert back into a non-aliasable `UniqueString` (`into_unique`).
    pub static fn intoUnique(s: AliasableString): UniqueString {
        const unique_bytes = AliasableVec(u8).intoUnique(s.intoBytes());
        return UniqueString.fromUtf8Unchecked(unique_bytes);
    }

    /// Convert a pinned `AliasableString` to a pinned `UniqueString` (`into_unique_pin`).
    pub static fn intoUniquePin(pin: Pin(AliasableString)): Pin(UniqueString) {
        const aliasable = pin.intoInnerUnchecked();
        return Pin(UniqueString).newUnchecked(AliasableString.intoUnique(aliasable));
    }

    /// Convert a pinned `UniqueString` to a pinned `AliasableString` (`from_unique_pin`).
    pub static fn fromUniquePin(pin: Pin(UniqueString)): Pin(AliasableString) {
        const unique = pin.intoInnerUnchecked();
        return Pin(AliasableString).newUnchecked(AliasableString.fromUnique(unique));
    }

    /// Alias for `fromUnique` (`From<UniqueString>`).
    pub static fn from(s: UniqueString): AliasableString {
        return AliasableString.fromUnique(s);
    }

    /// Shared string slice dereference (`Deref<Target = str>`).
    pub fn deref(): []const u8 {
        return _.inner.deref();
    }

    /// Mutable string slice dereference (`DerefMut`).
    pub fn derefMut(*_): []u8 {
        return _.inner.derefMut();
    }

    /// Shared reference (`AsRef<str>`).
    pub fn asRef(): []const u8 {
        return _.deref();
    }

    /// Mutable reference (`AsMut<str>`).
    pub fn asMut(*_): []u8 {
        return _.derefMut();
    }

    pub fn len(): usize { return _.inner.len(); }
    pub fn capacity(): usize { return _.inner.capacity(); }
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    pub fn addr(): usize { return _.inner.addr(); }

    /// Format as quoted string for debugging (`fmt::Debug`).
    pub fn fmtAlloc(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "\"{s}\"", .{ _.deref() });
    }

    /// Free the backing UTF-8 buffer (`Drop`).
    pub fn deinit(*_) {
        _.inner.deinit();
    }
}

// ============================================================================
// Trait Markers & Module Namespaces (mirrors `src/lib.rs`)
// ============================================================================

/// Comptime check for `StableDeref` marker trait.
pub fn isStableDeref(comptime T: type): bool {
    return @hasDecl(T, "IS_STABLE_DEREF") && T.IS_STABLE_DEREF;
}

/// Comptime check for `AliasableDeref` marker trait.
pub fn isAliasableDeref(comptime T: type): bool {
    return @hasDecl(T, "IS_ALIASABLE_DEREF") && T.IS_ALIASABLE_DEREF;
}

const _ThisMod = @This();

pub const boxed = struct {
    pub const UniqueBox = _ThisMod.UniqueBox;
    pub const AliasableBox = _ThisMod.AliasableBox;
};

pub const vec = struct {
    pub const UniqueVec = _ThisMod.UniqueVec;
    pub const AliasableVec = _ThisMod.AliasableVec;
};

pub const string_mod = struct {
    pub const UniqueString = _ThisMod.UniqueString;
    pub const AliasableString = _ThisMod.AliasableString;
};

pub const prelude = struct {
    pub const AliasableMut = _ThisMod.AliasableMut;
    pub const UniqueBox = _ThisMod.UniqueBox;
    pub const AliasableBox = _ThisMod.AliasableBox;
    pub const UniqueVec = _ThisMod.UniqueVec;
    pub const AliasableVec = _ThisMod.AliasableVec;
    pub const UniqueString = _ThisMod.UniqueString;
    pub const AliasableString = _ThisMod.AliasableString;
};
