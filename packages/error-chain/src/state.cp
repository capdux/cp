// error-chain/src/state.cp — ErrorNode, State, and Iter over the cause chain
const std = @import("std");
import { Backtrace, InternalBacktrace } from "./backtrace.cp";
import { ErrorKind } from "./kind.cp";

/// A single error link in a heap-allocated singly-linked cause chain.
pub struct ErrorNode {
    kind: ErrorKind,
    state: State,

    pub static fn create(alloc: std.mem.Allocator, kind: ErrorKind, state: State): !*ErrorNode {
        let node = try unsafe { alloc.create(ErrorNode) };
        node.* = ErrorNode {
            kind: kind,
            state: state,
        };
        return node;
    }

    pub fn description(): []const u8 {
        return _.kind.description();
    }

    pub fn displayText(): []const u8 {
        return _.kind.displayText();
    }

    pub fn cause(): (*const ErrorNode)? {
        return _.state.next_error;
    }

    pub fn destroy(*_, alloc: std.mem.Allocator) {
        _.kind.deinit(alloc);
        _.state.deinit(alloc);
        unsafe { alloc.destroy(_); }
    }
}

/// Common state between chained errors (matching `error_chain::State`).
pub struct State {
    next_error: (*ErrorNode)?,
    internal_backtrace: InternalBacktrace,

    pub static fn defaultState(alloc: std.mem.Allocator): !State {
        return State {
            next_error: null,
            internal_backtrace: try InternalBacktrace.new(alloc),
        };
    }

    pub static fn empty(): State {
        return State {
            next_error: null,
            internal_backtrace: InternalBacktrace.none(),
        };
    }

    /// Create a new `State` chaining `next`, extracting any existing backtrace from `next`
    /// or capturing a fresh one if none is present.
    pub static fn withNext(alloc: std.mem.Allocator, next: *ErrorNode): !State {
        let bt = InternalBacktrace.none();
        if (next.state.internal_backtrace.hasBacktrace()) {
            bt = try next.state.internal_backtrace.clone(alloc);
        } else {
            bt = try InternalBacktrace.new(alloc);
        }
        return State {
            next_error: next,
            internal_backtrace: bt,
        };
    }

    pub fn backtrace(*_, alloc: std.mem.Allocator): !(*const Backtrace)? {
        return _.internal_backtrace.asBacktrace(alloc);
    }

    pub fn hasBacktrace(): bool {
        return _.internal_backtrace.hasBacktrace();
    }

    pub fn nextError(): (*const ErrorNode)? {
        return _.next_error;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.internal_backtrace.deinit(alloc);
        if (next := _.next_error) {
            next.destroy(alloc);
            _.next_error = null;
        }
    }
}

/// Iterator over the error chain using `cause()` (matching `error_chain::Iter`).
pub struct Iter {
    current: (*const ErrorNode)?,

    pub static fn new(start: (*const ErrorNode)?): Iter {
        return Iter { current: start };
    }

    pub fn next(*_): (*const ErrorNode)? {
        const cur = _.current orelse return null;
        _.current = cur.cause();
        return cur;
    }

    pub fn count(*_): usize {
        let n: usize = 0;
        while (_.next() != null) {
            n += 1;
        }
        return n;
    }

    pub fn last(*_): (*const ErrorNode)? {
        let prev: (*const ErrorNode)? = null;
        while (cur := _.next()) {
            prev = cur;
        }
        return prev;
    }

    pub fn collectMessagesAlloc(*_, alloc: std.mem.Allocator): ![][]const u8 {
        let list = std.ArrayListUnmanaged([]const u8).empty;
        errdefer list.deinit(alloc);
        while (cur := _.next()) {
            try list.append(alloc, cur.displayText());
        }
        return list.toOwnedSlice(alloc);
    }
}
