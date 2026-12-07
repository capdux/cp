// StreamWithState iterators for RawFst, FstSet, and FstMap (exposing automaton state alongside each match).
// Mirrors StreamWithState & StreamWithStateBuilder in fst/src/raw/mod.rs, set.rs, and map.rs.
const std = @import("std");
import { Output, Bound } from "./types.cp";
import { Node } from "./node.cp";
import { Automaton } from "./automaton.cp";
import { RawFst } from "./raw_fst.cp";
import { FstSet } from "./set.cp";
import { FstMap } from "./map.cp";

/// Item yielded by `RawStreamWithState`: `(key, output, automaton_state)`.
pub struct StateStreamItem {
    pub key: []const u8,
    pub output: Output,
    pub state: usize,

    pub fn value(): u64 {
        return _.output.val;
    }
}

/// Item yielded by `SetStreamWithState`: `(key, automaton_state)`.
pub struct SetStateItem {
    pub key: []const u8,
    pub state: usize,
}

/// Item yielded by `MapStreamWithState`: `(key, value, automaton_state)`.
pub struct MapStateItem {
    pub key: []const u8,
    pub value: u64,
    pub state: usize,
}

struct StateFrame {
    node: Node,
    trans_idx: usize,
    out: Output,
    aut_state: usize,
}

/// Lexicographical FST stream that yields `(key, output, aut_state)` for every match.
/// Useful when the caller's automaton encodes metadata (e.g. which branch of a union matched
/// or the exact Levenshtein edit distance state).
pub struct RawStreamWithState {
    pub alloc: std.mem.Allocator,
    pub fst: RawFst,
    pub aut: Automaton,
    pub stack: std.ArrayListUnmanaged(StateFrame),
    pub inp: std.ArrayListUnmanaged(u8),
    pub end_at: Bound,
    pub empty_output: Output?,
    pub empty_state: usize,
    pub done: bool,

    pub static fn init(
        alloc: std.mem.Allocator,
        fst: RawFst,
        aut: Automaton,
        min_bound: Bound,
        max_bound: Bound,
    ): !RawStreamWithState {
        let s = RawStreamWithState {
            alloc: alloc,
            fst: fst,
            aut: aut,
            stack: .empty,
            inp: .empty,
            end_at: max_bound,
            empty_output: null,
            empty_state: 0,
            done: false,
        };
        errdefer s.deinit();
        if (fst.isEmpty()) {
            s.done = true;
            return s;
        }
        try s.seekMin(min_bound);
        return s;
    }

    pub fn deinit(*_) {
        _.stack.deinit(_.alloc);
        _.inp.deinit(_.alloc);
    }

    fn seekMin(*_, min_bound: Bound): !void {
        const root_node = _.fst.root();
        const start_state = _.aut.start();
        if (!_.aut.canMatch(start_state)) {
            _.done = true;
            return;
        }

        if (min_bound.isUnbounded() || min_bound.isEmpty()) {
            if (min_bound.isUnbounded() || min_bound.isIncluded()) {
                if (root_node.isFinal() && _.aut.isMatch(start_state)) {
                    _.empty_output = root_node.finalOutput();
                    _.empty_state = start_state;
                }
            }
            try _.stack.append(_.alloc, StateFrame {
                node: root_node,
                trans_idx: 0,
                out: Output.zero(),
                aut_state: start_state,
            });
            return;
        }

        let cur_node = root_node;
        let cur_out = Output.zero();
        let cur_state = start_state;

        for (i of 0..min_bound.key.len) {
            const b = min_bound.key[i];
            let idx: usize = 0;
            while (idx < cur_node.len() && cur_node.transitionInput(idx) < b) {
                idx += 1;
            }
            if (idx < cur_node.len() && cur_node.transitionInput(idx) == b) {
                const t = cur_node.transition(idx);
                try _.stack.append(_.alloc, StateFrame {
                    node: cur_node,
                    trans_idx: idx + 1,
                    out: cur_out,
                    aut_state: cur_state,
                });
                try _.inp.append(_.alloc, b);
                cur_out = cur_out.cat(t.out);
                cur_state = _.aut.accept(cur_state, b);
                cur_node = _.fst.node(t.addr);
                if (!_.aut.canMatch(cur_state)) {
                    * = _.inp.pop();
                    return;
                }
            } else {
                try _.stack.append(_.alloc, StateFrame {
                    node: cur_node,
                    trans_idx: idx,
                    out: cur_out,
                    aut_state: cur_state,
                });
                return;
            }
        }

        if (min_bound.isIncluded() && cur_node.isFinal() && _.aut.isMatch(cur_state)) {
            _.empty_output = cur_out.cat(cur_node.finalOutput());
            _.empty_state = cur_state;
        }
        try _.stack.append(_.alloc, StateFrame {
            node: cur_node,
            trans_idx: 0,
            out: cur_out,
            aut_state: cur_state,
        });
    }

    pub fn next(*_): !StateStreamItem? {
        if (_.done) return null;

        if (eo := _.empty_output) {
            _.empty_output = null;
            if (_.end_at.exceededBy(_.inp.items)) {
                _.done = true;
                return null;
            }
            return StateStreamItem {
                key: _.inp.items,
                output: eo,
                state: _.empty_state,
            };
        }

        while (_.stack.items.len > 0) {
            const top_idx = _.stack.items.len - 1;
            const frame = _.stack.items[top_idx];

            if (frame.trans_idx >= frame.node.len()) {
                * = _.stack.pop();
                if (_.inp.items.len > 0) {
                    * = _.inp.pop();
                }
                continue;
            }

            const t = frame.node.transition(frame.trans_idx);
            _.stack.items[top_idx].trans_idx += 1;

            const next_state = _.aut.accept(frame.aut_state, t.inp);
            if (!_.aut.canMatch(next_state)) {
                continue;
            }

            try _.inp.append(_.alloc, t.inp);
            if (_.end_at.exceededBy(_.inp.items)) {
                * = _.inp.pop();
                _.stack.items[top_idx].trans_idx = frame.node.len();
                continue;
            }

            const next_out = frame.out.cat(t.out);
            const next_node = _.fst.node(t.addr);
            try _.stack.append(_.alloc, StateFrame {
                node: next_node,
                trans_idx: 0,
                out: next_out,
                aut_state: next_state,
            });

            if (next_node.isFinal() && _.aut.isMatch(next_state)) {
                return StateStreamItem {
                    key: _.inp.items,
                    output: next_out.cat(next_node.finalOutput()),
                    state: next_state,
                };
            }
        }

        _.done = true;
        return null;
    }
}

/// Builder for `RawStreamWithState` with `ge`/`gt`/`le`/`lt` range bounds.
pub struct RawStreamWithStateBuilder {
    pub fst: RawFst,
    pub aut: Automaton,
    pub min_bound: Bound,
    pub max_bound: Bound,

    pub static fn init(fst: RawFst, aut: Automaton): RawStreamWithStateBuilder {
        return RawStreamWithStateBuilder {
            fst: fst,
            aut: aut,
            min_bound: Bound.unbounded(),
            max_bound: Bound.unbounded(),
        };
    }

    pub fn ge(key: []const u8): RawStreamWithStateBuilder {
        return RawStreamWithStateBuilder {
            fst: _.fst,
            aut: _.aut,
            min_bound: Bound.included(key),
            max_bound: _.max_bound,
        };
    }

    pub fn gt(key: []const u8): RawStreamWithStateBuilder {
        return RawStreamWithStateBuilder {
            fst: _.fst,
            aut: _.aut,
            min_bound: Bound.excluded(key),
            max_bound: _.max_bound,
        };
    }

    pub fn le(key: []const u8): RawStreamWithStateBuilder {
        return RawStreamWithStateBuilder {
            fst: _.fst,
            aut: _.aut,
            min_bound: _.min_bound,
            max_bound: Bound.included(key),
        };
    }

    pub fn lt(key: []const u8): RawStreamWithStateBuilder {
        return RawStreamWithStateBuilder {
            fst: _.fst,
            aut: _.aut,
            min_bound: _.min_bound,
            max_bound: Bound.excluded(key),
        };
    }

    pub fn intoStream(alloc: std.mem.Allocator): !RawStreamWithState {
        return RawStreamWithState.init(alloc, _.fst, _.aut, _.min_bound, _.max_bound);
    }
}

/// FstSet stream exposing the matching automaton state alongside each key.
pub struct SetStreamWithState {
    pub inner: RawStreamWithState,

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn next(*_): !SetStateItem? {
        const item = (try _.inner.next()) orelse return null;
        return SetStateItem { key: item.key, state: item.state };
    }
}

/// Builder for `SetStreamWithState`.
pub struct SetStreamWithStateBuilder {
    pub inner: RawStreamWithStateBuilder,

    pub static fn init(s: FstSet, aut: Automaton): SetStreamWithStateBuilder {
        return SetStreamWithStateBuilder {
            inner: RawStreamWithStateBuilder.init(s.raw, aut),
        };
    }

    pub fn ge(key: []const u8): SetStreamWithStateBuilder {
        return SetStreamWithStateBuilder { inner: _.inner.ge(key) };
    }

    pub fn gt(key: []const u8): SetStreamWithStateBuilder {
        return SetStreamWithStateBuilder { inner: _.inner.gt(key) };
    }

    pub fn le(key: []const u8): SetStreamWithStateBuilder {
        return SetStreamWithStateBuilder { inner: _.inner.le(key) };
    }

    pub fn lt(key: []const u8): SetStreamWithStateBuilder {
        return SetStreamWithStateBuilder { inner: _.inner.lt(key) };
    }

    pub fn intoStream(alloc: std.mem.Allocator): !SetStreamWithState {
        return SetStreamWithState { inner: try _.inner.intoStream(alloc) };
    }
}

/// FstMap stream exposing the matching automaton state alongside each `(key, value)` pair.
pub struct MapStreamWithState {
    pub inner: RawStreamWithState,

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn next(*_): !MapStateItem? {
        const item = (try _.inner.next()) orelse return null;
        return MapStateItem { key: item.key, value: item.output.val, state: item.state };
    }
}

/// Builder for `MapStreamWithState`.
pub struct MapStreamWithStateBuilder {
    pub inner: RawStreamWithStateBuilder,

    pub static fn init(m: FstMap, aut: Automaton): MapStreamWithStateBuilder {
        return MapStreamWithStateBuilder {
            inner: RawStreamWithStateBuilder.init(m.raw, aut),
        };
    }

    pub fn ge(key: []const u8): MapStreamWithStateBuilder {
        return MapStreamWithStateBuilder { inner: _.inner.ge(key) };
    }

    pub fn gt(key: []const u8): MapStreamWithStateBuilder {
        return MapStreamWithStateBuilder { inner: _.inner.gt(key) };
    }

    pub fn le(key: []const u8): MapStreamWithStateBuilder {
        return MapStreamWithStateBuilder { inner: _.inner.le(key) };
    }

    pub fn lt(key: []const u8): MapStreamWithStateBuilder {
        return MapStreamWithStateBuilder { inner: _.inner.lt(key) };
    }

    pub fn intoStream(alloc: std.mem.Allocator): !MapStreamWithState {
        return MapStreamWithState { inner: try _.inner.intoStream(alloc) };
    }
}
