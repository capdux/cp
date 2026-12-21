// Source: crates.io/rayon-cond@0.4.0 (https://github.com/cuviper/rayon-cond, Apache-2.0/MIT) | Upstream LOC: 854 -> CP LOC: 1004 (117.6%)
//
// Pure-CP port of `rayon-cond`: conditionally parallel or serial iterator wrapper.

const std = @import("std");

export {
    CondError,
    ExecMode,
    Ordering,
    Either,
    EnumerateItem,
    Pair,
    ParallelConfig,
    compareDefault,
} from "./types.cp";

export {
    execForEach,
    execMapInto,
    execUpdateInPlace,
    execReduce,
} from "./ops.cp";

pub fn CondIterator(comptime T: type): type {
    return struct {
        const Self = @This();

        allocator: std.mem.Allocator,
        items: []T,
        mode: ExecMode,
        config: ParallelConfig,

        pub static fn new(allocator: std.mem.Allocator, src: []const T, parallel: bool): !Self {
            let buf = unsafe { allocator.alloc(T, src.len) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < src.len) {
                buf[i] = src[i];
                i += 1;
            }
            return Self{
                allocator: allocator,
                items: buf,
                mode: if (parallel) ExecMode.Parallel else ExecMode.Serial,
                config: ParallelConfig.defaults(),
            };
        }

        pub static fn fromParallel(allocator: std.mem.Allocator, src: []const T): !Self {
            return try Self.new(allocator, src, true);
        }

        pub static fn fromSerial(allocator: std.mem.Allocator, src: []const T): !Self {
            return try Self.new(allocator, src, false);
        }

        pub static fn empty(allocator: std.mem.Allocator, parallel: bool): Self {
            return Self{
                allocator: allocator,
                items: &.{},
                mode: if (parallel) ExecMode.Parallel else ExecMode.Serial,
                config: ParallelConfig.defaults(),
            };
        }

        pub fn deinit(*_) {
            if (_.items.len > 0) unsafe { _.allocator.free(_.items); }
            _.items = &.{};
        }

        pub fn withConfig(*_, cfg: ParallelConfig): Self {
            _.config = cfg;
            return _.*;
        }

        pub fn isParallel(): bool { return _.mode == ExecMode.Parallel; }
        pub fn isSerial(): bool { return _.mode == ExecMode.Serial; }

        pub fn intoParallel(*_): Self {
            _.mode = ExecMode.Parallel;
            return _.*;
        }

        pub fn intoSerial(*_): Self {
            _.mode = ExecMode.Serial;
            return _.*;
        }

        pub fn len(): usize { return _.items.len; }
        pub fn optLen(): usize? { return _.items.len; }
        pub fn isEmpty(): bool { return _.items.len == 0; }
        pub fn asSlice(): []const T { return _.items; }
        pub fn count(): usize { return _.items.len; }

        pub fn forEach(op: *const fn (T) void) {
            execForEach(T, _.items, _.mode, _.config, op);
        }

        pub fn forEachWith(comptime S: type, init_val: S, op: *const fn (*S, T) void) {
            let state: S = init_val;
            let i: usize = 0;
            while (i < _.items.len) {
                op(&state, _.items[i]);
                i += 1;
            }
        }

        pub fn forEachInit(comptime S: type, init_fn: *const fn () S, op: *const fn (*S, T) void) {
            let state: S = init_fn();
            let i: usize = 0;
            while (i < _.items.len) {
                op(&state, _.items[i]);
                i += 1;
            }
        }

        pub fn map(comptime R: type, map_op: *const fn (T) R): !CondIterator(R) {
            const Out = CondIterator(R);
            let out = unsafe { _.allocator.alloc(R, _.items.len) } catch return error.OutOfMemory;
            execMapInto(T, R, _.items, out, _.mode, _.config, map_op);
            return Out{ allocator: _.allocator, items: out, mode: _.mode, config: _.config };
        }

        pub fn mapWith(comptime S: type, comptime R: type, init_val: S, map_op: *const fn (*S, T) R): !CondIterator(R) {
            const Out = CondIterator(R);
            let out = unsafe { _.allocator.alloc(R, _.items.len) } catch return error.OutOfMemory;
            let state: S = init_val;
            let i: usize = 0;
            while (i < _.items.len) {
                out[i] = map_op(&state, _.items[i]);
                i += 1;
            }
            return Out{ allocator: _.allocator, items: out, mode: _.mode, config: _.config };
        }

        pub fn mapInit(comptime S: type, comptime R: type, init_fn: *const fn () S, map_op: *const fn (*S, T) R): !CondIterator(R) {
            const Out = CondIterator(R);
            let out = unsafe { _.allocator.alloc(R, _.items.len) } catch return error.OutOfMemory;
            let state: S = init_fn();
            let i: usize = 0;
            while (i < _.items.len) {
                out[i] = map_op(&state, _.items[i]);
                i += 1;
            }
            return Out{ allocator: _.allocator, items: out, mode: _.mode, config: _.config };
        }

        pub fn cloned(): !Self { return try Self.new(_.allocator, _.items, _.isParallel()); }
        pub fn copied(): !Self { return try Self.new(_.allocator, _.items, _.isParallel()); }

        pub fn inspect(inspect_op: *const fn (*const T) void): !Self {
            let i: usize = 0;
            while (i < _.items.len) {
                inspect_op(&_.items[i]);
                i += 1;
            }
            return try _.cloned();
        }

        pub fn update(update_op: *const fn (*T) void): !Self {
            let next = try _.cloned();
            execUpdateInPlace(T, next.items, _.mode, _.config, update_op);
            return next;
        }

        pub fn filter(pred: *const fn (*const T) bool): !Self {
            let out: std.ArrayListUnmanaged(T) = .empty;
            errdefer out.deinit(_.allocator);
            let i: usize = 0;
            while (i < _.items.len) {
                if (pred(&_.items[i])) {
                    out.append(_.allocator, _.items[i]) catch return error.OutOfMemory;
                }
                i += 1;
            }
            const slice = out.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            return Self{ allocator: _.allocator, items: slice, mode: _.mode, config: _.config };
        }

        pub fn filterMap(comptime R: type, pred: *const fn (T) R?): !CondIterator(R) {
            const Out = CondIterator(R);
            let out: std.ArrayListUnmanaged(R) = .empty;
            errdefer out.deinit(_.allocator);
            let i: usize = 0;
            while (i < _.items.len) {
                if (val := pred(_.items[i])) {
                    out.append(_.allocator, val) catch return error.OutOfMemory;
                }
                i += 1;
            }
            const slice = out.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            return Out{ allocator: _.allocator, items: slice, mode: _.mode, config: _.config };
        }

        pub fn flatMap(comptime R: type, map_op: *const fn (std.mem.Allocator, T) anyerror![]R): !CondIterator(R) {
            const Out = CondIterator(R);
            let out: std.ArrayListUnmanaged(R) = .empty;
            errdefer out.deinit(_.allocator);
            let i: usize = 0;
            while (i < _.items.len) {
                const sub = try map_op(_.allocator, _.items[i]);
                defer { unsafe { _.allocator.free(sub); } }
                out.appendSlice(_.allocator, sub) catch return error.OutOfMemory;
                i += 1;
            }
            const slice = out.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            return Out{ allocator: _.allocator, items: slice, mode: _.mode, config: _.config };
        }

        pub fn reduce(identity: *const fn () T, op: *const fn (T, T) T): T {
            return execReduce(T, _.items, _.mode, _.config, identity, op);
        }

        pub fn reduceWith(op: *const fn (T, T) T): T? {
            if (_.items.len == 0) return null;
            let acc: T = _.items[0];
            let i: usize = 1;
            while (i < _.items.len) {
                acc = op(acc, _.items[i]);
                i += 1;
            }
            return acc;
        }

        pub fn fold(comptime Acc: type, identity: *const fn () Acc, fold_op: *const fn (Acc, T) Acc): Acc {
            let acc: Acc = identity();
            let i: usize = 0;
            while (i < _.items.len) {
                acc = fold_op(acc, _.items[i]);
                i += 1;
            }
            return acc;
        }

        pub fn foldWith(comptime Acc: type, init_val: Acc, fold_op: *const fn (Acc, T) Acc): Acc {
            let acc: Acc = init_val;
            let i: usize = 0;
            while (i < _.items.len) {
                acc = fold_op(acc, _.items[i]);
                i += 1;
            }
            return acc;
        }

        pub fn sum(): T {
            let acc: T = 0;
            let i: usize = 0;
            while (i < _.items.len) {
                acc += _.items[i];
                i += 1;
            }
            return acc;
        }

        pub fn product(): T {
            let acc: T = 1;
            let i: usize = 0;
            while (i < _.items.len) {
                acc *= _.items[i];
                i += 1;
            }
            return acc;
        }

        pub fn min(): T? {
            if (_.items.len == 0) return null;
            let best: T = _.items[0];
            let i: usize = 1;
            while (i < _.items.len) {
                if (_.items[i] < best) best = _.items[i];
                i += 1;
            }
            return best;
        }

        pub fn minBy(cmp_fn: *const fn (*const T, *const T) Ordering): T? {
            if (_.items.len == 0) return null;
            let best: T = _.items[0];
            let i: usize = 1;
            while (i < _.items.len) {
                if (cmp_fn(&_.items[i], &best) == Ordering.Less) best = _.items[i];
                i += 1;
            }
            return best;
        }

        pub fn minByKey(comptime K: type, key_fn: *const fn (*const T) K): T? {
            if (_.items.len == 0) return null;
            let best: T = _.items[0];
            let best_k: K = key_fn(&best);
            let i: usize = 1;
            while (i < _.items.len) {
                const k: K = key_fn(&_.items[i]);
                if (k < best_k) {
                    best = _.items[i];
                    best_k = k;
                }
                i += 1;
            }
            return best;
        }

        pub fn max(): T? {
            if (_.items.len == 0) return null;
            let best: T = _.items[0];
            let i: usize = 1;
            while (i < _.items.len) {
                if (_.items[i] > best) best = _.items[i];
                i += 1;
            }
            return best;
        }

        pub fn maxBy(cmp_fn: *const fn (*const T, *const T) Ordering): T? {
            if (_.items.len == 0) return null;
            let best: T = _.items[0];
            let i: usize = 1;
            while (i < _.items.len) {
                if (cmp_fn(&_.items[i], &best) == Ordering.Greater) best = _.items[i];
                i += 1;
            }
            return best;
        }

        pub fn maxByKey(comptime K: type, key_fn: *const fn (*const T) K): T? {
            if (_.items.len == 0) return null;
            let best: T = _.items[0];
            let best_k: K = key_fn(&best);
            let i: usize = 1;
            while (i < _.items.len) {
                const k: K = key_fn(&_.items[i]);
                if (k > best_k) {
                    best = _.items[i];
                    best_k = k;
                }
                i += 1;
            }
            return best;
        }

        pub fn chain(other: []const T): !Self {
            let out = unsafe { _.allocator.alloc(T, _.items.len + other.len) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < _.items.len) {
                out[i] = _.items[i];
                i += 1;
            }
            let j: usize = 0;
            while (j < other.len) {
                out[_.items.len + j] = other[j];
                j += 1;
            }
            return Self{ allocator: _.allocator, items: out, mode: _.mode, config: _.config };
        }

        pub fn findAny(pred: *const fn (*const T) bool): T? { return _.findFirst(pred); }

        pub fn findFirst(pred: *const fn (*const T) bool): T? {
            let i: usize = 0;
            while (i < _.items.len) {
                if (pred(&_.items[i])) return _.items[i];
                i += 1;
            }
            return null;
        }

        pub fn findLast(pred: *const fn (*const T) bool): T? {
            let i: usize = _.items.len;
            while (i > 0) {
                i -= 1;
                if (pred(&_.items[i])) return _.items[i];
            }
            return null;
        }

        pub fn any(pred: *const fn (T) bool): bool {
            let i: usize = 0;
            while (i < _.items.len) {
                if (pred(_.items[i])) return true;
                i += 1;
            }
            return false;
        }

        pub fn all(pred: *const fn (T) bool): bool {
            let i: usize = 0;
            while (i < _.items.len) {
                if (!pred(_.items[i])) return false;
                i += 1;
            }
            return true;
        }

        pub fn collect(): ![]T {
            let out = unsafe { _.allocator.alloc(T, _.items.len) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < _.items.len) {
                out[i] = _.items[i];
                i += 1;
            }
            return out;
        }

        pub fn collectIntoVec(target: *std.ArrayListUnmanaged(T)): !void {
            target.clearRetainingCapacity();
            target.appendSlice(_.allocator, _.items) catch return error.OutOfMemory;
        }

        pub fn partition(pred: *const fn (*const T) bool): !Pair([]T, []T) {
            const OutPair = Pair([]T, []T);
            let left: std.ArrayListUnmanaged(T) = .empty;
            errdefer left.deinit(_.allocator);
            let right: std.ArrayListUnmanaged(T) = .empty;
            errdefer right.deinit(_.allocator);
            let i: usize = 0;
            while (i < _.items.len) {
                if (pred(&_.items[i])) {
                    left.append(_.allocator, _.items[i]) catch return error.OutOfMemory;
                } else {
                    right.append(_.allocator, _.items[i]) catch return error.OutOfMemory;
                }
                i += 1;
            }
            const l_slice = left.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            errdefer { unsafe { _.allocator.free(l_slice); } }
            const r_slice = right.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            return OutPair{ first: l_slice, second: r_slice };
        }

        pub fn partitionMap(comptime L: type, comptime R: type, pred: *const fn (T) Either(L, R)): !Pair([]L, []R) {
            const OutPair = Pair([]L, []R);
            let left: std.ArrayListUnmanaged(L) = .empty;
            errdefer left.deinit(_.allocator);
            let right: std.ArrayListUnmanaged(R) = .empty;
            errdefer right.deinit(_.allocator);
            let i: usize = 0;
            while (i < _.items.len) {
                match (pred(_.items[i])) {
                    .left(v) => { left.append(_.allocator, v) catch return error.OutOfMemory; },
                    .right(v) => { right.append(_.allocator, v) catch return error.OutOfMemory; },
                }
                i += 1;
            }
            const l_slice = left.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            errdefer { unsafe { _.allocator.free(l_slice); } }
            const r_slice = right.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            return OutPair{ first: l_slice, second: r_slice };
        }

        pub fn intersperse(separator: T): !Self {
            if (_.items.len <= 1) return try _.cloned();
            let out = unsafe { _.allocator.alloc(T, _.items.len * 2 - 1) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < _.items.len) {
                out[i * 2] = _.items[i];
                if (i + 1 < _.items.len) out[i * 2 + 1] = separator;
                i += 1;
            }
            return Self{ allocator: _.allocator, items: out, mode: _.mode, config: _.config };
        }

        pub fn zip(comptime U: type, other: []const U): !CondIterator(Pair(T, U)) {
            const P = Pair(T, U);
            const Out = CondIterator(P);
            const n: usize = if (_.items.len < other.len) _.items.len else other.len;
            let out = unsafe { _.allocator.alloc(P, n) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < n) {
                out[i] = P{ first: _.items[i], second: other[i] };
                i += 1;
            }
            return Out{ allocator: _.allocator, items: out, mode: _.mode, config: _.config };
        }

        pub fn zipEq(comptime U: type, other: []const U): !CondIterator(Pair(T, U)) {
            if (_.items.len != other.len) return error.LengthMismatch;
            return try _.zip(U, other);
        }

        pub fn interleave(other: []const T): !Self {
            let out = unsafe { _.allocator.alloc(T, _.items.len + other.len) } catch return error.OutOfMemory;
            let i: usize = 0;
            let j: usize = 0;
            let k: usize = 0;
            while (i < _.items.len || j < other.len) {
                if (i < _.items.len) { out[k] = _.items[i]; i += 1; k += 1; }
                if (j < other.len) { out[k] = other[j]; j += 1; k += 1; }
            }
            return Self{ allocator: _.allocator, items: out, mode: _.mode, config: _.config };
        }

        pub fn interleaveShortest(other: []const T): !Self {
            let out: std.ArrayListUnmanaged(T) = .empty;
            errdefer out.deinit(_.allocator);
            let i: usize = 0;
            while (true) {
                if (i >= _.items.len) break;
                out.append(_.allocator, _.items[i]) catch return error.OutOfMemory;
                if (i >= other.len) break;
                out.append(_.allocator, other[i]) catch return error.OutOfMemory;
                i += 1;
            }
            const slice = out.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            return Self{ allocator: _.allocator, items: slice, mode: _.mode, config: _.config };
        }

        pub fn cmp(other: []const T): Ordering {
            const n: usize = if (_.items.len < other.len) _.items.len else other.len;
            let i: usize = 0;
            while (i < n) {
                if (_.items[i] < other[i]) return Ordering.Less;
                if (_.items[i] > other[i]) return Ordering.Greater;
                i += 1;
            }
            if (_.items.len < other.len) return Ordering.Less;
            if (_.items.len > other.len) return Ordering.Greater;
            return Ordering.Equal;
        }

        pub fn partialCmp(other: []const T): Ordering? { return _.cmp(other); }
        pub fn eq(other: []const T): bool { return _.cmp(other) == Ordering.Equal; }
        pub fn ne(other: []const T): bool { return !_.eq(other); }
        pub fn lt(other: []const T): bool { return _.cmp(other) == Ordering.Less; }
        pub fn le(other: []const T): bool { const o = _.cmp(other); return o == Ordering.Less || o == Ordering.Equal; }
        pub fn gt(other: []const T): bool { return _.cmp(other) == Ordering.Greater; }
        pub fn ge(other: []const T): bool { const o = _.cmp(other); return o == Ordering.Greater || o == Ordering.Equal; }

        pub fn enumerate(): !CondIterator(EnumerateItem(T)) {
            const Item = EnumerateItem(T);
            const Out = CondIterator(Item);
            let out = unsafe { _.allocator.alloc(Item, _.items.len) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < _.items.len) {
                out[i] = Item{ index: i, value: _.items[i] };
                i += 1;
            }
            return Out{ allocator: _.allocator, items: out, mode: _.mode, config: _.config };
        }

        pub fn skip(n: usize): !Self {
            if (n >= _.items.len) return Self.empty(_.allocator, _.isParallel());
            return try Self.new(_.allocator, _.items[n..], _.isParallel());
        }

        pub fn take(n: usize): !Self {
            const end: usize = if (n < _.items.len) n else _.items.len;
            return try Self.new(_.allocator, _.items[0..end], _.isParallel());
        }

        pub fn positionAny(pred: *const fn (T) bool): usize? { return _.positionFirst(pred); }

        pub fn positionFirst(pred: *const fn (T) bool): usize? {
            let i: usize = 0;
            while (i < _.items.len) {
                if (pred(_.items[i])) return i;
                i += 1;
            }
            return null;
        }

        pub fn positionLast(pred: *const fn (T) bool): usize? {
            let i: usize = _.items.len;
            while (i > 0) {
                i -= 1;
                if (pred(_.items[i])) return i;
            }
            return null;
        }

        pub fn positions(pred: *const fn (T) bool): !CondIterator(usize) {
            const Out = CondIterator(usize);
            let out: std.ArrayListUnmanaged(usize) = .empty;
            errdefer out.deinit(_.allocator);
            let i: usize = 0;
            while (i < _.items.len) {
                if (pred(_.items[i])) out.append(_.allocator, i) catch return error.OutOfMemory;
                i += 1;
            }
            const slice = out.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            return Out{ allocator: _.allocator, items: slice, mode: _.mode, config: _.config };
        }

        pub fn stepBy(step: usize): !Self {
            if (step == 0) return error.InvalidStep;
            let out: std.ArrayListUnmanaged(T) = .empty;
            errdefer out.deinit(_.allocator);
            let i: usize = 0;
            while (i < _.items.len) {
                out.append(_.allocator, _.items[i]) catch return error.OutOfMemory;
                i += step;
            }
            const slice = out.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
            return Self{ allocator: _.allocator, items: slice, mode: _.mode, config: _.config };
        }

        pub fn rev(): !Self {
            const n: usize = _.items.len;
            let out = unsafe { _.allocator.alloc(T, n) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < n) {
                out[i] = _.items[n - 1 - i];
                i += 1;
            }
            return Self{ allocator: _.allocator, items: out, mode: _.mode, config: _.config };
        }
    };
}
