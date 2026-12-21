// packages/chumsky/src/either.cp — Either<L, R> and Maybe<T> ownership wrappers (chumsky::either + util)
// Faithful port of chumsky@0.14.2 src/either.rs and src/util.rs.

const std = @import("std");

/// Tag indicating whether an `Either` holds a left or right value.
pub enum EitherSide {
    Left,
    Right,
}

/// Sum type with two variants: `Left(L)` and `Right(R)`.
/// Mirrors `chumsky::either::Either<L, R>`.
pub struct Either<L, R> {
    side: EitherSide = .Left,
    left_val: L? = null,
    right_val: R? = null,

    static fn left(val: L): Either<L, R> {
        return Either<L, R>{
            side: .Left,
            left_val: val,
            right_val: null,
        };
    }

    static fn right(val: R): Either<L, R> {
        return Either<L, R>{
            side: .Right,
            left_val: null,
            right_val: val,
        };
    }

    fn isLeft(): bool {
        return _.side == .Left;
    }

    fn isRight(): bool {
        return _.side == .Right;
    }

    fn asLeft(): L? {
        if (_.side == .Left) return _.left_val;
        return null;
    }

    fn asRight(): R? {
        if (_.side == .Right) return _.right_val;
        return null;
    }

    fn unwrapLeft(): L {
        if (_.side == .Left) {
            if (v := _.left_val) return v;
        }
        @panic("Either.unwrapLeft called on Right");
    }

    fn unwrapRight(): R {
        if (_.side == .Right) {
            if (v := _.right_val) return v;
        }
        @panic("Either.unwrapRight called on Left");
    }

    fn leftOr(default_val: L): L {
        if (_.side == .Left) {
            if (v := _.left_val) return v;
        }
        return default_val;
    }

    fn rightOr(default_val: R): R {
        if (_.side == .Right) {
            if (v := _.right_val) return v;
        }
        return default_val;
    }

    fn flip(): Either<R, L> {
        if (_.side == .Left) {
            return Either<R, L>.right(_.left_val.?);
        }
        return Either<R, L>.left(_.right_val.?);
    }
}

/// Ownership wrapper representing either an owned value (`Val`) or a borrowed reference (`Ref`).
/// Mirrors `chumsky::util::Maybe<T, R>` / `MaybeRef`.
pub struct MaybeRef<T> {
    is_owned: bool = true,
    val: T? = null,
    ptr: *const T!? = null,

    static fn fromVal(v: T): MaybeRef<T> {
        return MaybeRef<T>{
            is_owned: true,
            val: v,
            ptr: null,
        };
    }

    static fn fromRef(p: *const T!): MaybeRef<T> {
        return MaybeRef<T>{
            is_owned: false,
            val: null,
            ptr: p,
        };
    }

    fn isVal(): bool {
        return _.is_owned;
    }

    fn isRef(): bool {
        return !_.is_owned;
    }

    fn get(): T {
        if (_.is_owned) {
            return _.val.?;
        }
        return unsafe { _.ptr.?.* };
    }

    fn intoInner(): T {
        return _.get();
    }
}

/// Mutable ownership wrapper representing either an owned value (`Val`) or a mutable pointer (`Ref`).
/// Mirrors `chumsky::util::MaybeMut<'a, T>`.
pub struct MaybeMut<T> {
    is_owned: bool = true,
    val: T? = null,
    ptr: *T!? = null,

    static fn fromVal(v: T): MaybeMut<T> {
        return MaybeMut<T>{
            is_owned: true,
            val: v,
            ptr: null,
        };
    }

    static fn fromRef(p: *T!): MaybeMut<T> {
        return MaybeMut<T>{
            is_owned: false,
            val: null,
            ptr: p,
        };
    }

    fn isVal(): bool {
        return _.is_owned;
    }

    fn isRef(): bool {
        return !_.is_owned;
    }

    fn get(): T {
        if (_.is_owned) {
            return _.val.?;
        }
        return unsafe { _.ptr.?.* };
    }

    fn set(*_, value: T) {
        if (_.is_owned) {
            _.val = value;
        } else {
            unsafe {
                _.ptr.?.* = value;
            }
        }
    }
}

/// Copy-on-write string slice or owned buffer, commonly used for error labels & tokens.
pub struct CowStr {
    data: string = "",
    owned: bool = false,

    static fn borrowed(s: string): CowStr {
        return CowStr{ data: s, owned: false };
    }

    static fn fromOwned(s: []u8): CowStr {
        return CowStr{ data: s, owned: true };
    }

    static fn cloneInto(alloc: std.mem.Allocator, s: string): CowStr! {
        const dup = try unsafe { alloc.dupe(u8, s) };
        return CowStr{ data: dup, owned: true };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.data.len > 0) {
            unsafe { alloc.free(_.data); }
            _.data = "";
            _.owned = false;
        }
    }

    fn asStr(): string {
        return _.data;
    }

    fn len(): usize {
        return _.data.len;
    }

    fn isEmpty(): bool {
        return _.data.len == 0;
    }

    fn isOwned(): bool {
        return _.owned;
    }

    fn eq(other: CowStr): bool {
        return std.mem.eql(u8, _.data, other.data);
    }

    fn eqStr(other: string): bool {
        return std.mem.eql(u8, _.data, other);
    }

    fn clone(alloc: std.mem.Allocator): CowStr! {
        if (!_.owned) {
            return CowStr.borrowed(_.data);
        }
        return CowStr.cloneInto(alloc, _.data);
    }

    fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < _.data.len) : (i += 1) {
            h = (h ^ u64(_.data[i])) *% 1099511628211;
        }
        return h;
    }
}
