// packages/sized-chunks/src/ring_buffer_index.cp
// Wrapping modular index and double-ended index iterator for `RingBuffer`.
// Ported 1:1 from `sized-chunks/src/ring_buffer/index.rs`.
const std = @import("std");
import { SizeHint } from "./common.cp";

/// Modular wrapping index in `[0, cap)` used internally by `RingBuffer` and `RingBufferSlice`.
pub struct RawIndex {
    pub value: usize,
    pub cap: usize,

    /// Construct a `RawIndex` from `index` and capacity `cap`.
    /// Requires `cap > 0` and `index < cap`.
    pub static fn from(index: usize, cap: usize): RawIndex {
        return RawIndex {
            value: index % cap,
            cap: cap,
        };
    }

    /// Construct a zero `RawIndex` for capacity `cap`.
    pub static fn zero(cap: usize): RawIndex {
        return RawIndex {
            value: 0,
            cap: cap,
        };
    }

    /// Convert this `RawIndex` to its underlying `usize`.
    pub fn toUsize(): usize {
        return _.value;
    }

    /// Clone this `RawIndex`.
    pub fn clone(): RawIndex {
        return RawIndex {
            value: _.value,
            cap: _.cap,
        };
    }

    /// Equality comparison.
    pub fn eql(other: RawIndex): bool {
        return _.value == other.value && _.cap == other.cap;
    }

    /// Increment the index (wrapping around `cap`) and return a copy of the index *before* incrementing.
    pub fn inc(*_): RawIndex {
        const old = RawIndex { value: _.value, cap: _.cap };
        if (_.value + 1 >= _.cap) {
            _.value = 0;
        } else {
            _.value += 1;
        }
        return old;
    }

    /// Decrement the index (wrapping around `cap`) and return a copy of the *new* value.
    /// (Named `decrement` instead of `dec` to avoid reserved identifier conflicts.)
    pub fn decrement(*_): RawIndex {
        if (_.value == 0) {
            _.value = _.cap - 1;
        } else {
            _.value -= 1;
        }
        return RawIndex { value: _.value, cap: _.cap };
    }

    /// Return a new `RawIndex` advanced by `offset` modulo `cap`.
    pub fn add(offset: usize): RawIndex {
        let result = _.value + offset;
        while (result >= _.cap) {
            result -= _.cap;
        }
        return RawIndex { value: result, cap: _.cap };
    }

    /// Advance this `RawIndex` in place by `offset` modulo `cap`.
    pub fn addAssign(*_, offset: usize) {
        _.value += offset;
        while (_.value >= _.cap) {
            _.value -= _.cap;
        }
    }

    /// Return a new `RawIndex` stepped backwards by `offset` modulo `cap`.
    pub fn sub(offset: usize): RawIndex {
        let start = _.value;
        while (offset > start) {
            start += _.cap;
        }
        return RawIndex { value: start - offset, cap: _.cap };
    }

    /// Step this `RawIndex` backwards in place by `offset` modulo `cap`.
    pub fn subAssign(*_, offset: usize) {
        while (offset > _.value) {
            _.value += _.cap;
        }
        _.value -= offset;
    }

    /// Add another `RawIndex` modulo `cap`.
    pub fn addIndex(other: RawIndex): RawIndex {
        return _.add(other.value);
    }

    /// Subtract another `RawIndex` modulo `cap`.
    pub fn subIndex(other: RawIndex): RawIndex {
        return _.sub(other.value);
    }

    /// Compute the forward modular distance from `self` to `end`.
    pub fn distanceTo(end: RawIndex): usize {
        if (end.value >= _.value) {
            return end.value - _.value;
        }
        return (_.cap - _.value) + end.value;
    }
}

/// Double-ended exact-size fused iterator over modular `RawIndex` positions in a ring buffer.
pub struct IndexIter {
    pub remaining: usize,
    pub left_index: RawIndex,
    pub right_index: RawIndex,

    /// Construct a new `IndexIter` spanning `remaining` slots starting at `left_index`
    /// and ending at `right_index` (exclusive).
    pub static fn new(remaining: usize, left_index: RawIndex, right_index: RawIndex): IndexIter {
        return IndexIter {
            remaining: remaining,
            left_index: left_index,
            right_index: right_index,
        };
    }

    /// Clone this iterator at its current position.
    pub fn clone(): IndexIter {
        return IndexIter {
            remaining: _.remaining,
            left_index: _.left_index.clone(),
            right_index: _.right_index.clone(),
        };
    }

    /// Advance from the front and return the next `RawIndex`, or `null` if exhausted.
    pub fn next(*_): RawIndex? {
        if (_.remaining > 0) {
            _.remaining -= 1;
            return _.left_index.inc();
        }
        return null;
    }

    /// Advance from the back and return the last `RawIndex`, or `null` if exhausted.
    pub fn nextBack(*_): RawIndex? {
        if (_.remaining > 0) {
            _.remaining -= 1;
            return _.right_index.decrement();
        }
        return null;
    }

    /// Return the exact remaining count of indices.
    pub fn len(): usize {
        return _.remaining;
    }

    /// Return whether no indices remain.
    pub fn isEmpty(): bool {
        return _.remaining == 0;
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.remaining);
    }
}
