// `loop` variable state and iteration stack for Jinja2 `{% for %}` loops.
// Supports all Jinja2/MiniJinja loop properties and methods:
// `index`, `index0`, `revindex`, `revindex0`, `first`, `last`, `length`,
// `depth`, `depth0`, `previtem`, `nextitem`, `cycle(...)`, `changed(...)`.
// Ported from `minijinja@3.1.0/src/vm/loop_object.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "../error.cp";
import { Value, ValueKind, ObjectKind } from "../value/value_core.cp";

/// Runtime state of a single active `{% for %}` loop.
/// Mirrors `minijinja::vm::loop_object::LoopState`.
pub struct LoopState {
    /// Materialized items being iterated over.
    items: ManagedVec<Value>,
    /// Next index to yield (0 before first `Iterate`, `current_idx + 1` during body).
    next_idx: usize = 0,
    /// Whether the loop has yielded at least one item.
    has_iterated: bool = false,
    /// Nesting depth (1-based: outermost loop has `depth == 1`, `depth0 == 0`).
    depth: usize = 1,
    /// Last value seen by `loop.changed(...)`.
    last_changed: Value? = null,
    /// Whether `recursive` flag was set on this loop.
    recursive: bool = false,

    pub static fn init(depth: usize, recursive: bool): LoopState {
        return LoopState{
            items: ManagedVec<Value>.init(std.heap.page_allocator),
            next_idx: 0,
            has_iterated: false,
            depth: depth,
            last_changed: null,
            recursive: recursive,
        };
    }

    /// Populates `items` from a materialized sequence, map keys, or string characters.
    pub fn loadIterable(*_, alloc: std.mem.Allocator, iterable: Value)! {
        if (_.items.len == 0 && _.items.buf.len == 0) _.items.alloc = alloc;
        switch (iterable.kind_val) {
            .Seq => {
                if (src := iterable.asSeqSlice()) {
                    let i: usize = 0;
                    while (i < src.len) : (i += 1) {
                        _.items.push(src[i].clone(alloc)?)?;
                    }
                }
            },
            .Map => {
                if (ents := iterable.asMapEntries()) {
                    let i: usize = 0;
                    while (i < ents.len) : (i += 1) {
                        _.items.push(ents[i].key.clone(alloc)?)?;
                    }
                }
            },
            .String => {
                let i: usize = 0;
                while (i < iterable.str_val.len) : (i += 1) {
                    _.items.push(Value.fromStrOwned(alloc, iterable.str_val[i .. i + 1])?)?;
                }
            },
            else => {},
        }
    }

    /// Advances the loop by one iteration. Returns cloned next item or `null` if exhausted.
    pub fn advance(*_, alloc: std.mem.Allocator): Value?! {
        if (_.next_idx >= _.items.items.len) return null;
        const item = _.items.items[_.next_idx].clone(alloc)?;
        _.next_idx += 1;
        _.has_iterated = true;
        return item;
    }

    /// Current 0-based iteration index during the loop body.
    pub fn currentIndex0(): usize {
        if (_.next_idx == 0) return 0;
        return _.next_idx - 1;
    }

    /// Total number of items in the loop.
    pub fn totalLen(): usize {
        return _.items.items.len;
    }

    /// Looks up a Jinja2 `loop.*` attribute (`index`, `index0`, `revindex`, `revindex0`,
    /// `first`, `last`, `length`, `depth`, `depth0`, `previtem`, `nextitem`).
    pub fn getAttr(alloc: std.mem.Allocator, attr: []const u8): Result(Value) {
        const idx0 = _.currentIndex0();
        const total = _.totalLen();

        if (bytesEq(attr, "index0")) return Result(Value){ .Ok = Value.fromUsize(idx0) };
        if (bytesEq(attr, "index")) return Result(Value){ .Ok = Value.fromUsize(idx0 + 1) };
        if (bytesEq(attr, "length")) return Result(Value){ .Ok = Value.fromUsize(total) };
        if (bytesEq(attr, "revindex")) {
            const rev = if (total > idx0) total - idx0 else 0;
            return Result(Value){ .Ok = Value.fromUsize(rev) };
        }
        if (bytesEq(attr, "revindex0")) {
            const rev0 = if (total > idx0 + 1) total - idx0 - 1 else 0;
            return Result(Value){ .Ok = Value.fromUsize(rev0) };
        }
        if (bytesEq(attr, "first")) return Result(Value){ .Ok = Value.fromBool(idx0 == 0) };
        if (bytesEq(attr, "last")) return Result(Value){ .Ok = Value.fromBool(total == 0 || idx0 + 1 >= total) };
        if (bytesEq(attr, "depth")) return Result(Value){ .Ok = Value.fromUsize(_.depth) };
        if (bytesEq(attr, "depth0")) return Result(Value){ .Ok = Value.fromUsize(if (_.depth > 0) _.depth - 1 else 0) };
        if (bytesEq(attr, "previtem")) {
            if (idx0 == 0 || idx0 - 1 >= total) return Result(Value){ .Ok = Value.undefinedVal() };
            const c = _.items.items[idx0 - 1].clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            return Result(Value){ .Ok = c };
        }
        if (bytesEq(attr, "nextitem")) {
            if (idx0 + 1 >= total) return Result(Value){ .Ok = Value.undefinedVal() };
            const c = _.items.items[idx0 + 1].clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            return Result(Value){ .Ok = c };
        }
        return Result(Value){ .Ok = Value.undefinedVal() };
    }

    /// Calls a `loop` method (`cycle(...)` or `changed(...)`).
    pub fn callMethod(*_, alloc: std.mem.Allocator, method: []const u8, args: []const Value): Result(Value) {
        if (bytesEq(method, "cycle")) {
            if (args.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };
            const idx0 = _.currentIndex0();
            const chosen = args[idx0 % args.len];
            const c = chosen.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            return Result(Value){ .Ok = c };
        }
        if (bytesEq(method, "changed")) {
            if (args.len == 0) return Result(Value){ .Err = MjError.missingArgument("loop.changed() requires at least 1 argument") };
            const cur_val = args[0];
            if (prev := _.last_changed) {
                if (prev.basicEql(cur_val)) {
                    return Result(Value){ .Ok = Value.fromBool(false) };
                }
                let old = prev;
                old.deinit(alloc);
            }
            _.last_changed = cur_val.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            return Result(Value){ .Ok = Value.fromBool(true) };
        }
        const err = MjError.unknownMethod(alloc, "loop", method) catch MjError.new(ErrorKind.UnknownMethod, "unknown loop method");
        return Result(Value){ .Err = err };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit();
        if (_.last_changed != null) {
            let prev = _.last_changed.?;
            prev.deinit(alloc);
            _.last_changed = null;
        }
    }
}

/// Stack of active `LoopState` frames during template evaluation.
pub struct LoopStack {
    loops: ManagedVec<LoopState>,

    pub static fn init(): LoopStack {
        return LoopStack{ loops: ManagedVec<LoopState>.init(std.heap.page_allocator) };
    }

    pub fn push(*_, alloc: std.mem.Allocator, ls: LoopState): usize! {
        if (_.loops.len == 0 && _.loops.buf.len == 0) _.loops.alloc = alloc;
        const idx = _.loops.items.len;
        _.loops.push(ls)?;
        return idx;
    }

    pub fn pop(*_, alloc: std.mem.Allocator): bool {
        if (_.loops.items.len == 0) return false;
        let top = _.loops.pop().?;
        const did_not_iterate = !top.has_iterated;
        top.deinit(alloc);
        return did_not_iterate;
    }

    pub fn depth(): usize {
        return _.loops.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        while (_.loops.items.len > 0) {
            * = _.pop(alloc);
        }
        _.loops.deinit();
    }
}
