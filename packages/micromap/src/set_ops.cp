// Iterators and lazy set-algebra iterators for `Set(T, N)`:
// `SetIter`, `SetIntoIter`, `SetDrainIter`, `SetDifferenceIter`,
// `SetIntersectionIter`, `SetUnionIter`, and `SetSymmetricDifferenceIter`.
// Ported 1:1 from Rust `micromap` 0.3.0 (`src/set/iterators.rs`, `drain.rs`,
// `difference.rs`, `intersection.rs`, `union.rs`, `symmetric_difference.rs`).

const std = @import("std");
import { KeyValue, keyEql } from "./common.cp";
import { SizeHint } from "./map_iter.cp";

fn sliceContainsKey(comptime T: type, pairs: []const KeyValue(T, void), item: T): bool {
    for (p of pairs) {
        if (keyEql(T, p.key, item)) return true;
    }
    return false;
}

/// Immutable double-ended iterator over elements of a `Set(T, N)`.
/// Mirrors Rust `micromap::set::Iter`.
pub fn SetIter(comptime T: type, comptime N: usize): type {
    const Pair = KeyValue(T, void);
    return struct {
        const Self = @This();

        pairs: *const [N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: *const [N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): (*const T)? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return &_.pairs[idx].key;
        }

        pub fn nextBack(*_): (*const T)? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return &_.pairs[_.back].key;
        }

        pub fn nextVal(*_): T? {
            if (ptr := _.next()) return ptr.*;
            return null;
        }

        pub fn nth(*_, n: usize): (*const T)? {
            if (_.front + n >= _.back) {
                _.front = _.back;
                return null;
            }
            const idx = _.front + n;
            _.front = idx + 1;
            return &_.pairs[idx].key;
        }

        pub fn count(*_): usize {
            const rem = _.len();
            _.front = _.back;
            return rem;
        }

        pub fn any(*_, predicate: fn(*const T) bool): bool {
            while (item := _.next()) {
                if (predicate(item)) return true;
            }
            return false;
        }

        pub fn all(*_, predicate: fn(*const T) bool): bool {
            while (item := _.next()) {
                if (!predicate(item)) return false;
            }
            return true;
        }
    };
}

/// Owning double-ended iterator over elements of a `Set(T, N)`.
/// Mirrors Rust `micromap::set::IntoIter`.
pub fn SetIntoIter(comptime T: type, comptime N: usize): type {
    const Pair = KeyValue(T, void);
    return struct {
        const Self = @This();

        pairs: [N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: [N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): T? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return _.pairs[idx].key;
        }

        pub fn nextBack(*_): T? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return _.pairs[_.back].key;
        }

        pub fn count(*_): usize {
            const rem = _.len();
            _.front = _.back;
            return rem;
        }
    };
}

/// Draining iterator over a `Set(T, N)` that clears the set and yields all elements.
/// Mirrors Rust `micromap::set::Drain`.
pub fn SetDrainIter(comptime T: type, comptime N: usize): type {
    const Pair = KeyValue(T, void);
    return struct {
        const Self = @This();

        pairs: *[N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: *[N]Pair, count_ptr: *usize): Self {
            const orig = count_ptr.*;
            count_ptr.* = 0;
            return Self{
                pairs: pairs,
                front: 0,
                back: orig,
            };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): T? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return _.pairs[idx].key;
        }

        pub fn nextBack(*_): T? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return _.pairs[_.back].key;
        }

        pub fn finish(*_) {
            _.front = _.back;
        }
    };
}

/// Lazy iterator yielding elements in `lhs` that are NOT in `rhs` (`lhs \ rhs`).
/// Mirrors Rust `micromap::set::Difference`.
pub fn SetDifferenceIter(comptime T: type, comptime N: usize, comptime M: usize): type {
    const Pair = KeyValue(T, void);
    return struct {
        const Self = @This();

        lhs_pairs: *const [N]Pair,
        lhs_front: usize,
        lhs_back: usize,
        rhs_pairs: *const [M]Pair,
        rhs_len: usize,

        pub static fn init(
            lhs_pairs: *const [N]Pair,
            lhs_len: usize,
            rhs_pairs: *const [M]Pair,
            rhs_len: usize,
        ): Self {
            return Self{
                lhs_pairs: lhs_pairs,
                lhs_front: 0,
                lhs_back: lhs_len,
                rhs_pairs: rhs_pairs,
                rhs_len: rhs_len,
            };
        }

        pub fn next(*_): (*const T)? {
            const rhs_slice = _.rhs_pairs[0.._.rhs_len];
            while (_.lhs_front < _.lhs_back) {
                const idx = _.lhs_front;
                _.lhs_front += 1;
                const cand = &_.lhs_pairs[idx].key;
                if (!sliceContainsKey(T, rhs_slice, cand.*)) {
                    return cand;
                }
            }
            return null;
        }

        pub fn nextBack(*_): (*const T)? {
            const rhs_slice = _.rhs_pairs[0.._.rhs_len];
            while (_.lhs_front < _.lhs_back) {
                _.lhs_back -= 1;
                const cand = &_.lhs_pairs[_.lhs_back].key;
                if (!sliceContainsKey(T, rhs_slice, cand.*)) {
                    return cand;
                }
            }
            return null;
        }

        pub fn nextVal(*_): T? {
            if (ptr := _.next()) return ptr.*;
            return null;
        }

        pub fn count(*_): usize {
            let n: usize = 0;
            while (_ := _.next()) {
                n += 1;
            }
            return n;
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.lhs_back - _.lhs_front;
            const lower = if (rem > _.rhs_len) rem - _.rhs_len else 0;
            return SizeHint{ lower: lower, upper: rem };
        }

        pub fn last(*_): (*const T)? {
            return _.nextBack();
        }

        pub fn find(*_, predicate: fn(*const T) bool): (*const T)? {
            while (item := _.next()) {
                if (predicate(item)) return item;
            }
            return null;
        }

        pub fn any(*_, predicate: fn(*const T) bool): bool {
            return _.find(predicate) != null;
        }

        pub fn all(*_, predicate: fn(*const T) bool): bool {
            while (item := _.next()) {
                if (!predicate(item)) return false;
            }
            return true;
        }

        pub fn collectIntoSlice(*_, dest: []T): usize {
            let written: usize = 0;
            while (written < dest.len) {
                if (item := _.next()) {
                    dest[written] = item.*;
                    written += 1;
                } else {
                    break;
                }
            }
            return written;
        }
    };
}

/// Lazy iterator yielding elements present in BOTH `lhs` and `rhs` (`lhs ∩ rhs`).
/// Mirrors Rust `micromap::set::Intersection`.
pub fn SetIntersectionIter(comptime T: type, comptime N: usize, comptime M: usize): type {
    const Pair = KeyValue(T, void);
    return struct {
        const Self = @This();

        lhs_pairs: *const [N]Pair,
        lhs_front: usize,
        lhs_back: usize,
        rhs_pairs: *const [M]Pair,
        rhs_len: usize,

        pub static fn init(
            lhs_pairs: *const [N]Pair,
            lhs_len: usize,
            rhs_pairs: *const [M]Pair,
            rhs_len: usize,
        ): Self {
            return Self{
                lhs_pairs: lhs_pairs,
                lhs_front: 0,
                lhs_back: lhs_len,
                rhs_pairs: rhs_pairs,
                rhs_len: rhs_len,
            };
        }

        pub fn next(*_): (*const T)? {
            const rhs_slice = _.rhs_pairs[0.._.rhs_len];
            while (_.lhs_front < _.lhs_back) {
                const idx = _.lhs_front;
                _.lhs_front += 1;
                const cand = &_.lhs_pairs[idx].key;
                if (sliceContainsKey(T, rhs_slice, cand.*)) {
                    return cand;
                }
            }
            return null;
        }

        pub fn nextBack(*_): (*const T)? {
            const rhs_slice = _.rhs_pairs[0.._.rhs_len];
            while (_.lhs_front < _.lhs_back) {
                _.lhs_back -= 1;
                const cand = &_.lhs_pairs[_.lhs_back].key;
                if (sliceContainsKey(T, rhs_slice, cand.*)) {
                    return cand;
                }
            }
            return null;
        }

        pub fn nextVal(*_): T? {
            if (ptr := _.next()) return ptr.*;
            return null;
        }

        pub fn count(*_): usize {
            let n: usize = 0;
            while (_ := _.next()) {
                n += 1;
            }
            return n;
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.lhs_back - _.lhs_front;
            return SizeHint{ lower: 0, upper: @min(rem, _.rhs_len) };
        }

        pub fn last(*_): (*const T)? {
            return _.nextBack();
        }

        pub fn find(*_, predicate: fn(*const T) bool): (*const T)? {
            while (item := _.next()) {
                if (predicate(item)) return item;
            }
            return null;
        }

        pub fn any(*_, predicate: fn(*const T) bool): bool {
            return _.find(predicate) != null;
        }

        pub fn all(*_, predicate: fn(*const T) bool): bool {
            while (item := _.next()) {
                if (!predicate(item)) return false;
            }
            return true;
        }

        pub fn collectIntoSlice(*_, dest: []T): usize {
            let written: usize = 0;
            while (written < dest.len) {
                if (item := _.next()) {
                    dest[written] = item.*;
                    written += 1;
                } else {
                    break;
                }
            }
            return written;
        }
    };
}

/// Lazy iterator yielding elements in `lhs` or `rhs` without duplicates (`lhs ∪ rhs`).
/// Yields all elements of `lhs` first, then elements of `rhs` not in `lhs`.
/// Mirrors Rust `micromap::set::Union`.
pub fn SetUnionIter(comptime T: type, comptime N: usize, comptime M: usize): type {
    const Pair = KeyValue(T, void);
    return struct {
        const Self = @This();

        lhs_pairs: *const [N]Pair,
        lhs_len: usize,
        lhs_pos: usize,
        rhs_pairs: *const [M]Pair,
        rhs_len: usize,
        rhs_pos: usize,

        pub static fn init(
            lhs_pairs: *const [N]Pair,
            lhs_len: usize,
            rhs_pairs: *const [M]Pair,
            rhs_len: usize,
        ): Self {
            return Self{
                lhs_pairs: lhs_pairs,
                lhs_len: lhs_len,
                lhs_pos: 0,
                rhs_pairs: rhs_pairs,
                rhs_len: rhs_len,
                rhs_pos: 0,
            };
        }

        pub fn next(*_): (*const T)? {
            if (_.lhs_pos < _.lhs_len) {
                const idx = _.lhs_pos;
                _.lhs_pos += 1;
                return &_.lhs_pairs[idx].key;
            }
            const lhs_slice = _.lhs_pairs[0.._.lhs_len];
            while (_.rhs_pos < _.rhs_len) {
                const idx = _.rhs_pos;
                _.rhs_pos += 1;
                const cand = &_.rhs_pairs[idx].key;
                if (!sliceContainsKey(T, lhs_slice, cand.*)) {
                    return cand;
                }
            }
            return null;
        }

        pub fn nextVal(*_): T? {
            if (ptr := _.next()) return ptr.*;
            return null;
        }

        pub fn count(*_): usize {
            let n: usize = 0;
            while (_ := _.next()) {
                n += 1;
            }
            return n;
        }

        pub fn sizeHint(): SizeHint {
            const rem_l = _.lhs_len - _.lhs_pos;
            const rem_r = _.rhs_len - _.rhs_pos;
            return SizeHint{ lower: @max(rem_l, rem_r), upper: rem_l + rem_r };
        }

        pub fn find(*_, predicate: fn(*const T) bool): (*const T)? {
            while (item := _.next()) {
                if (predicate(item)) return item;
            }
            return null;
        }

        pub fn any(*_, predicate: fn(*const T) bool): bool {
            return _.find(predicate) != null;
        }

        pub fn all(*_, predicate: fn(*const T) bool): bool {
            while (item := _.next()) {
                if (!predicate(item)) return false;
            }
            return true;
        }

        pub fn collectIntoSlice(*_, dest: []T): usize {
            let written: usize = 0;
            while (written < dest.len) {
                if (item := _.next()) {
                    dest[written] = item.*;
                    written += 1;
                } else {
                    break;
                }
            }
            return written;
        }
    };
}

/// Lazy iterator yielding elements in `lhs` or `rhs` but not both (`(lhs \ rhs) ∪ (rhs \ lhs)`).
/// Mirrors Rust `micromap::set::SymmetricDifference`.
pub fn SetSymmetricDifferenceIter(comptime T: type, comptime N: usize, comptime M: usize): type {
    const Pair = KeyValue(T, void);
    return struct {
        const Self = @This();

        lhs_pairs: *const [N]Pair,
        lhs_len: usize,
        lhs_pos: usize,
        rhs_pairs: *const [M]Pair,
        rhs_len: usize,
        rhs_pos: usize,

        pub static fn init(
            lhs_pairs: *const [N]Pair,
            lhs_len: usize,
            rhs_pairs: *const [M]Pair,
            rhs_len: usize,
        ): Self {
            return Self{
                lhs_pairs: lhs_pairs,
                lhs_len: lhs_len,
                lhs_pos: 0,
                rhs_pairs: rhs_pairs,
                rhs_len: rhs_len,
                rhs_pos: 0,
            };
        }

        pub fn next(*_): (*const T)? {
            const rhs_slice = _.rhs_pairs[0.._.rhs_len];
            while (_.lhs_pos < _.lhs_len) {
                const idx = _.lhs_pos;
                _.lhs_pos += 1;
                const cand = &_.lhs_pairs[idx].key;
                if (!sliceContainsKey(T, rhs_slice, cand.*)) {
                    return cand;
                }
            }
            const lhs_slice = _.lhs_pairs[0.._.lhs_len];
            while (_.rhs_pos < _.rhs_len) {
                const idx = _.rhs_pos;
                _.rhs_pos += 1;
                const cand = &_.rhs_pairs[idx].key;
                if (!sliceContainsKey(T, lhs_slice, cand.*)) {
                    return cand;
                }
            }
            return null;
        }

        pub fn nextVal(*_): T? {
            if (ptr := _.next()) return ptr.*;
            return null;
        }

        pub fn count(*_): usize {
            let n: usize = 0;
            while (_ := _.next()) {
                n += 1;
            }
            return n;
        }

        pub fn sizeHint(): SizeHint {
            const rem_l = _.lhs_len - _.lhs_pos;
            const rem_r = _.rhs_len - _.rhs_pos;
            return SizeHint{ lower: 0, upper: rem_l + rem_r };
        }

        pub fn find(*_, predicate: fn(*const T) bool): (*const T)? {
            while (item := _.next()) {
                if (predicate(item)) return item;
            }
            return null;
        }

        pub fn any(*_, predicate: fn(*const T) bool): bool {
            return _.find(predicate) != null;
        }

        pub fn all(*_, predicate: fn(*const T) bool): bool {
            while (item := _.next()) {
                if (!predicate(item)) return false;
            }
            return true;
        }

        pub fn collectIntoSlice(*_, dest: []T): usize {
            let written: usize = 0;
            while (written < dest.len) {
                if (item := _.next()) {
                    dest[written] = item.*;
                    written += 1;
                } else {
                    break;
                }
            }
            return written;
        }
    };
}
