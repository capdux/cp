// failure/src/causes.cp — Causes iterator and cause-chain traversal helpers
// Mirrors `Causes`, `find_root_cause`, `iter_chain`, and `iter_causes` from failure@0.1.8.
const std = @import("std");
import { BufWriter } from "cap:fmt";
import { FailNode } from "./fail.cp";

/// Iterator over a chain of `FailNode` causes.
pub struct Causes {
    current: (*const FailNode)?,
    initial: (*const FailNode)?,

    /// Creates a `Causes` iterator starting at `start` (inclusive).
    pub static fn init(start: (*const FailNode)?): Causes {
        return Causes {
            current: start,
            initial: start,
        };
    }

    /// Returns the next `FailNode` in the chain and advances the iterator.
    pub fn next(*_): (*const FailNode)? {
        if (node := _.current) {
            _.current = node.cause();
            return node;
        }
        return null;
    }

    /// Peeks at the next `FailNode` without advancing.
    pub fn peek(): (*const FailNode)? {
        return _.current;
    }

    /// Returns true if no more causes remain.
    pub fn isEmpty(): bool {
        return _.current == null;
    }

    /// Resets the iterator back to its initial starting node.
    pub fn reset(*_) {
        _.current = _.initial;
    }

    /// Counts the remaining causes in the chain (consumes the iterator).
    pub fn count(*_): usize {
        let n: usize = 0;
        while (_.next() != null) {
            n += 1;
        }
        return n;
    }

    /// Consumes the iterator and returns the final (root) cause, or `null` if empty.
    pub fn last(*_): (*const FailNode)? {
        let prev: (*const FailNode)? = null;
        while (node := _.next()) {
            prev = node;
        }
        return prev;
    }

    /// Collects all remaining nodes in the chain into an owned slice.
    pub fn collect(*_, alloc: std.mem.Allocator): ![]*const FailNode {
        let list = std.ArrayListUnmanaged(*const FailNode).empty;
        errdefer list.deinit(alloc);
        while (node := _.next()) {
            try list.append(alloc, node);
        }
        return try list.toOwnedSlice(alloc);
    }
}

/// Returns the root cause of `fail` — the deepest node in the cause chain.
/// If `fail` has no cause, returns `fail` itself.
pub fn findRootCause(fail: *const FailNode): *const FailNode {
    let cur = fail;
    while (c := cur.cause()) {
        cur = c;
    }
    return cur;
}

/// Returns a `Causes` iterator starting at `fail` itself down to the root cause.
pub fn iterChain(fail: *const FailNode): Causes {
    return Causes.init(fail);
}

/// Returns a `Causes` iterator starting at `fail.cause()` (excluding `fail` itself).
pub fn iterCauses(fail: *const FailNode): Causes {
    return Causes.init(fail.cause());
}

/// Formats the full cause chain of `fail` into a human-readable multi-line string.
pub fn formatCauseChain(alloc: std.mem.Allocator, fail: *const FailNode): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let it = iterChain(fail);
    let idx: usize = 0;
    while (node := it.next()) {
        if (idx == 0) {
            try out.appendSlice(alloc, node.display());
        } else {
            try out.appendSlice(alloc, "\nCaused by: ");
            try out.appendSlice(alloc, node.display());
        }
        idx += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Formats the full cause chain into a zero-heap `cap:fmt` `BufWriter`.
pub fn formatCauseChainToBuf(writer: *BufWriter, fail: *const FailNode) {
    let it = iterChain(fail);
    let idx: usize = 0;
    while (node := it.next()) {
        if (idx > 0) {
            writer.writeStr("\nCaused by: ");
        }
        writer.writeStr(node.display());
        idx += 1;
    }
}
