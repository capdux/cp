// Put the "sea of nodes" representation of a `RuleSet` into a sequential decision tree
// of `Block`s and `EvalStep`s.
// Ported from `crates.io/cranelift-isle@0.138.1/src/serialize.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Pos } from "./files.cp";
import { DisjointSets } from "./disjointsets.cp";
import {
    Binding,
    BindingKind,
    BindingId,
    Constraint,
    TrieRule,
    RuleSet,
} from "./trie_again.cp";

/// Discriminant for `ControlFlow`.
pub enum ControlFlowKind {
    Match,
    Equal,
    Loop,
    Return,
}

/// One concrete pattern and the block to evaluate if the pattern matches.
pub struct MatchArm {
    /// The pattern constraint to match.
    pub constraint: Constraint = Constraint {},
    /// Bindings brought into scope if this pattern matches (`null` if unused).
    pub bindings: ManagedVec<BindingId?> = ManagedVec<BindingId?>.init(std.heap.page_allocator);
    /// Steps to evaluate if the pattern matched.
    pub body: Block = Block {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.bindings.deinit();
        _.body.deinit(alloc);
    }
}

/// Control-flow structure emitted at an `EvalStep`.
pub struct ControlFlow {
    pub kind: ControlFlowKind = ControlFlowKind.Return;
    /// Binding site examined for `Match`, or first binding site for `Equal`, or iterator result for `Loop`, or return value for `Return`.
    pub primary_id: BindingId = 0;
    /// Second binding site for `Equal` (`secondary_id > primary_id`).
    pub secondary_id: BindingId = 0;
    /// Source position for `Return`.
    pub pos: Pos = Pos.defaultPos();
    /// Match arms for `Match`.
    pub arms: ManagedVec<MatchArm> = ManagedVec<MatchArm>.init(std.heap.page_allocator);
    /// Nested body block for `Equal` or `Loop`.
    pub body: Block = Block {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Match => {
                let i: usize = 0;
                while (i < _.arms.items.len) {
                    _.arms.items[i].deinit(alloc);
                    i += 1;
                }
                _.arms.deinit();
            },
            .Equal, .Loop => _.body.deinit(alloc),
            .Return => {},
        }
    }
}

/// A step to evaluate: let-bind `bind_order`, then execute `check`.
pub struct EvalStep {
    pub bind_order: ManagedVec<BindingId> = ManagedVec<BindingId>.init(std.heap.page_allocator);
    pub check: ControlFlow = ControlFlow {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.bind_order.deinit();
        _.check.deinit(alloc);
    }
}

/// A sequence of steps to evaluate in order.
pub struct Block {
    pub steps: ManagedVec<EvalStep> = ManagedVec<EvalStep>.init(std.heap.page_allocator);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.steps.items.len) {
            _.steps.items[i].deinit(alloc);
            i += 1;
        }
        _.steps.deinit();
    }
}

/// Decompose a `RuleSet` into a sequential control-flow tree (`Block`).
pub fn serialize(alloc: std.mem.Allocator, rules: *const RuleSet): !Block {
    let order = ManagedVec<usize>.init(alloc);
    let i: usize = 0;
    while (i < rules.rules.items.len) {
        try order.push(i);
        i += 1;
    }

    let decomp = try Decomposition.init(alloc, rules);
    defer decomp.deinit(alloc);
    let items = order.items;
    return decomp.sort(alloc, items);
}

/// Move rules from `selected` (`order[0..partition_point]`) to `deferred` if there are
/// higher-priority rules in `deferred`.
fn respectPriority(rules: *const RuleSet, order_in: *[]usize, partition_point: usize): usize {
    let order: []usize = order_in;
    let selected = order[0..partition_point];
    const deferred = order[partition_point..];
    if (deferred.len == 0) return partition_point;

    let max_deferred_prio: i64 = rules.rules.items[deferred[0]].prio;
    let i: usize = 1;
    while (i < deferred.len) {
        const p = rules.rules.items[deferred[i]].prio;
        if (p > max_deferred_prio) max_deferred_prio = p;
        i += 1;
    }

    let left: usize = 0;
    let right: usize = selected.len;
    while (left < right) {
        if (rules.rules.items[selected[left]].prio >= max_deferred_prio) {
            left += 1;
        } else {
            right -= 1;
            const tmp = selected[left];
            selected[left] = selected[right];
            selected[right] = tmp;
        }
    }
    return left;
}

enum HasControlFlowKind {
    Match,
    Equal,
    Loop,
}

struct HasControlFlow {
    kind: HasControlFlowKind = HasControlFlowKind.Match;
    a: BindingId = 0;
    b: BindingId = 0;

    fn cmp(other: HasControlFlow): i32 {
        const ka = @intFromEnum(_.kind);
        const kb = @intFromEnum(other.kind);
        if (ka < kb) return -1;
        if (ka > kb) return 1;
        if (_.a < other.a) return -1;
        if (_.a > other.a) return 1;
        if (_.b < other.b) return -1;
        if (_.b > other.b) return 1;
        return 0;
    }

    fn partition(rules: *const RuleSet, order_in: *[]usize): PartitionResults {
        let order: []usize = order_in;
        let left: usize = 0;
        let right: usize = order.len;
        while (left < right) {
            const rule = &rules.rules.items[order[left]];
            let matches = false;
            switch (_.kind) {
                .Match => matches = rule.getConstraint(_.a) != null,
                .Equal => matches = rule.equals.inSameSet(_.a, _.b),
                .Loop => matches = rule.iterators.contains(_.a),
            }
            if (matches) {
                left += 1;
            } else {
                right -= 1;
                const tmp = order[left];
                order[left] = order[right];
                order[right] = tmp;
            }
        }
        return PartitionResults {
            any_matched: left > 0,
            valid: respectPriority(rules, order, left),
        };
    }
}

struct PartitionResults {
    any_matched: bool = false;
    valid: usize = 0;
}

enum BindingState {
    Unavailable,
    Available,
    Emitted,
    Matched,
}

fn bindingStateOrder(s: BindingState): u8 {
    return @intFromEnum(s);
}

struct Score {
    count: usize = 0;
    state: BindingState = BindingState.Unavailable;

    fn cmp(other: Score): i32 {
        if (_.count < other.count) return -1;
        if (_.count > other.count) return 1;
        const sa = bindingStateOrder(_.state);
        const sb = bindingStateOrder(other.state);
        if (sa < sb) return -1;
        if (sa > sb) return 1;
        return 0;
    }
}

struct Candidate {
    score: Score = Score {},
    kind: HasControlFlow = HasControlFlow {},

    fn cmp(other: Candidate): i32 {
        const sc = _.score.cmp(other.score);
        if (sc != 0) return sc;
        // Reverse tie-breaker: prefer control-flow that sorts earlier.
        return -_.kind.cmp(other.kind);
    }
}

struct EqualCandidate {
    score: Score = Score {},
    source: BindingId = 0;

    fn cmp(other: EqualCandidate): i32 {
        const sc = _.score.cmp(other.score);
        if (sc != 0) return sc;
        // Reverse tie-breaker: prefer earlier binding sites.
        if (_.source < other.source) return 1;
        if (_.source > other.source) return -1;
        return 0;
    }
}

struct ScopedState {
    ready: ManagedVec<BindingState> = ManagedVec<BindingState>.init(std.heap.page_allocator);
    candidates: ManagedVec<Candidate> = ManagedVec<Candidate>.init(std.heap.page_allocator);
    equal_candidates: ManagedVec<EqualCandidate> = ManagedVec<EqualCandidate>.init(std.heap.page_allocator);
    equal: DisjointSets<BindingId> = DisjointSets<BindingId>.empty();

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.ready.deinit();
        _.candidates.deinit();
        _.equal_candidates.deinit();
        _.equal.deinit(alloc);
    }

    fn clone(alloc: std.mem.Allocator): !ScopedState {
        let ready = ManagedVec<BindingState>.init(alloc);
        try ready.appendSlice(_.ready.items);

        let cands = ManagedVec<Candidate>.init(alloc);
        try cands.appendSlice(_.candidates.items);

        let eq_cands = ManagedVec<EqualCandidate>.init(alloc);
        try eq_cands.appendSlice(_.equal_candidates.items);

        let eq = try _.equal.clone(alloc);
        return ScopedState {
            ready: ready,
            candidates: cands,
            equal_candidates: eq_cands,
            equal: eq,
        };
    }
}

struct Decomposition {
    rules: *const RuleSet;
    scope: ScopedState = ScopedState {},
    bind_order: ManagedVec<BindingId> = ManagedVec<BindingId>.init(std.heap.page_allocator);
    block: Block = Block {},

    static fn init(alloc: std.mem.Allocator, rules: *const RuleSet): !Decomposition {
        let scope = ScopedState {
            ready: ManagedVec<BindingState>.init(alloc),
            candidates: ManagedVec<Candidate>.init(alloc),
            equal_candidates: ManagedVec<EqualCandidate>.init(alloc),
        };
        errdefer scope.deinit(alloc);
        let i: usize = 0;
        while (i < rules.bindings.items.len) {
            try scope.ready.push(BindingState.Unavailable);
            i += 1;
        }
        let d = Decomposition {
            rules: rules,
            scope: scope,
            bind_order: ManagedVec<BindingId>.init(alloc),
            block: Block { steps: ManagedVec<EvalStep>.init(alloc) },
        };
        errdefer d.deinit(alloc);
        try d.addBindings(alloc);
        return d;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.scope.deinit(alloc);
        _.bind_order.deinit();
        _.block.deinit(alloc);
    }

    fn newBlock(*_, alloc: std.mem.Allocator): !Decomposition {
        return Decomposition {
            rules: _.rules,
            scope: try _.scope.clone(alloc),
            bind_order: ManagedVec<BindingId>.init(alloc),
            block: Block { steps: ManagedVec<EvalStep>.init(alloc) },
        };
    }

    fn setReady(*_, alloc: std.mem.Allocator, source: BindingId, state: BindingState): !void {
        if (_.scope.candidates.capacity() == 0) _.scope.candidates.alloc = alloc;
        if (_.scope.equal_candidates.capacity() == 0) _.scope.equal_candidates.alloc = alloc;
        const old = _.scope.ready.items[source];
        if (old == .Unavailable) {
            try _.scope.candidates.push(Candidate {
                kind: HasControlFlow { kind: HasControlFlowKind.Match, a: source },
            });
            try _.scope.candidates.push(Candidate {
                kind: HasControlFlow { kind: HasControlFlowKind.Loop, a: source },
            });
            try _.scope.equal_candidates.push(EqualCandidate {
                source: source,
            });
        }
        _.scope.ready.items[source] = state;
    }

    fn addBindings(*_, alloc: std.mem.Allocator): !void {
        let srcs = ManagedVec<BindingId>.init(alloc);

        let idx: usize = 0;
        while (idx < _.rules.bindings.items.len) {
            const bid: BindingId = @intCast(idx);
            let binding = &_.rules.bindings.items[idx];
            idx += 1;

            if (binding.kind == .Iterator or
                binding.kind == .MatchVariant or
                binding.kind == .ExtractStruct or
                binding.kind == .MatchSome)
            {
                continue;
            }

            if (bindingStateOrder(_.scope.ready.items[bid]) < bindingStateOrder(BindingState.Available)) {
                srcs.clearRetainingCapacity();
                try binding.collectSources(alloc, &srcs);
                let all_avail = true;
                for (s of srcs.items) {
                    if (bindingStateOrder(_.scope.ready.items[s]) < bindingStateOrder(BindingState.Available)) {
                        all_avail = false;
                        break;
                    }
                }
                if (all_avail) {
                    try _.setReady(alloc, bid, BindingState.Available);
                }
            }
        }
    }

    fn useExpr(*_, alloc: std.mem.Allocator, name: BindingId): !void {
        if (bindingStateOrder(_.scope.ready.items[name]) < bindingStateOrder(BindingState.Emitted)) {
            try _.setReady(alloc, name, BindingState.Emitted);
            let binding = &_.rules.bindings.items[name];

            let srcs = ManagedVec<BindingId>.init(alloc);
            try binding.collectSources(alloc, &srcs);
            for (s of srcs.items) {
                try _.useExpr(alloc, s);
            }

            let should_let_bind = true;
            switch (binding.kind) {
                .ConstInt, .ConstPrim, .Argument, .MatchTuple => should_let_bind = false,
                .MakeVariant, .MakeStruct => should_let_bind = binding.params.items.len > 0,
                else => should_let_bind = true,
            }
            if (should_let_bind) {
                if (_.bind_order.capacity() == 0) _.bind_order.alloc = alloc;
                try _.bind_order.push(name);
            }
        }
    }

    fn sort(*_, alloc: std.mem.Allocator, order_in: *[]usize): !Block {
        if (_.block.steps.capacity() == 0) _.block.steps.alloc = alloc;
        let order: []usize = order_in;
        while (best := _.bestControlFlow(order)) {
            const pp = best.partition(_.rules, order).valid;
            if (pp == 0) break;
            let this_part = order[0..pp];
            order = order[pp..];

            const cf = try _.makeControlFlow(alloc, best, this_part);
            const bo = _.bind_order;
            _.bind_order = ManagedVec<BindingId>.init(alloc);
            try _.block.steps.push(EvalStep {
                bind_order: bo,
                check: cf,
            });
        }

        // Sort remaining rules by descending priority, then ascending rule index.
        let i: usize = 1;
        while (i < order.len) {
            const key = order[i];
            const key_prio = _.rules.rules.items[key].prio;
            let j = i;
            while (j > 0) {
                const prev = order[j - 1];
                const prev_prio = _.rules.rules.items[prev].prio;
                if (prev_prio < key_prio or (prev_prio == key_prio and prev > key)) {
                    order[j] = prev;
                    j -= 1;
                } else {
                    break;
                }
            }
            order[j] = key;
            i += 1;
        }

        for (idx of order) {
            let rule = &_.rules.rules.items[idx];
            for (imp of rule.impure.items) {
                try _.useExpr(alloc, imp);
            }
            try _.useExpr(alloc, rule.result);

            const bo = _.bind_order;
            _.bind_order = ManagedVec<BindingId>.init(alloc);
            try _.block.steps.push(EvalStep {
                bind_order: bo,
                check: ControlFlow {
                    kind: ControlFlowKind.Return,
                    primary_id: rule.result,
                    pos: rule.pos,
                },
            });
        }

        const out = _.block;
        _.block = Block {};
        return out;
    }

    fn makeControlFlow(*_, alloc: std.mem.Allocator, best: HasControlFlow, order_in: *[]usize): !ControlFlow {
        let order: []usize = order_in;
        switch (best.kind) {
            .Match => {
                const source = best.a;
                try _.useExpr(alloc, source);
                try _.addBindings(alloc);

                // Sort `order` by constraint on `source`.
                let i: usize = 1;
                while (i < order.len) {
                    const key = order[i];
                    const kc = _.rules.rules.items[key].getConstraint(source).?;
                    let j = i;
                    while (j > 0) {
                        const prev = order[j - 1];
                        const pc = _.rules.rules.items[prev].getConstraint(source).?;
                        if (pc.cmp(kc) > 0) {
                            order[j] = prev;
                            j -= 1;
                        } else {
                            break;
                        }
                    }
                    order[j] = key;
                    i += 1;
                }

                let arms = ManagedVec<MatchArm>.init(alloc);
                errdefer {
                    let k: usize = 0;
                    while (k < arms.items.len) {
                        arms.items[k].deinit(alloc);
                        k += 1;
                    }
                    arms.deinit();
                }

                let start: usize = 0;
                while (start < order.len) {
                    const con = _.rules.rules.items[order[start]].getConstraint(source).?;
                    let end = start + 1;
                    while (end < order.len) {
                        const next_con = _.rules.rules.items[order[end]].getConstraint(source).?;
                        if (!con.eql(next_con)) break;
                        end += 1;
                    }

                    let child = try _.newBlock(alloc);
                    defer child.deinit(alloc);
                    try child.setReady(alloc, source, BindingState.Matched);

                    let nested = try con.bindingsFor(alloc, source);

                    let arm_bindings = ManagedVec<BindingId?>.init(alloc);

                    let changed = false;
                    for (nb of nested.items) {
                        const found = child.rules.findBinding(&nb);
                        try arm_bindings.push(found);
                        if (fb := found) {
                            try child.setReady(alloc, fb, BindingState.Emitted);
                            changed = true;
                        }
                    }
                    if (changed) {
                        try child.addBindings(alloc);
                    }

                    let sub_order = order[start..end];
                    const body = try child.sort(alloc, sub_order);
                    try arms.push(MatchArm {
                        constraint: con,
                        bindings: arm_bindings,
                        body: body,
                    });

                    start = end;
                }

                return ControlFlow {
                    kind: ControlFlowKind.Match,
                    primary_id: source,
                    arms: arms,
                };
            },
            .Equal => {
                const a = best.a;
                const b = best.b;
                try _.useExpr(alloc, a);
                try _.useExpr(alloc, b);
                try _.addBindings(alloc);

                let child = try _.newBlock(alloc);
                defer child.deinit(alloc);
                if (a != b) {
                    try child.scope.equal.merge(alloc, a, b);
                }
                const body = try child.sort(alloc, order);
                return ControlFlow {
                    kind: ControlFlowKind.Equal,
                    primary_id: a,
                    secondary_id: b,
                    body: body,
                };
            },
            .Loop => {
                const source = best.a;
                const iter_probe = Binding { kind: BindingKind.Iterator, source: source };
                const result = _.rules.findBinding(&iter_probe).?;

                const base_state = _.scope.ready.items[source];
                try _.useExpr(alloc, source);
                _.scope.ready.items[source] = base_state;
                try _.addBindings(alloc);

                let child = try _.newBlock(alloc);
                defer child.deinit(alloc);
                try child.setReady(alloc, source, BindingState.Matched);
                try child.setReady(alloc, result, BindingState.Emitted);
                try child.addBindings(alloc);
                const body = try child.sort(alloc, order);
                return ControlFlow {
                    kind: ControlFlowKind.Loop,
                    primary_id: result,
                    body: body,
                };
            },
        }
    }

    fn bestControlFlow(*_, order_in: *[]usize): HasControlFlow? {
        let order: []usize = order_in;
        if (order.len == 0) {
            _.scope.candidates.clearRetainingCapacity();
            return null;
        }

        // Retain valid normal candidates and recompute scores.
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.scope.candidates.items.len) {
            let cand = _.scope.candidates.items[read_idx];
            read_idx += 1;
            const state = _.scope.ready.items[cand.kind.a];
            if (state == .Matched) continue;
            const part = cand.kind.partition(_.rules, order);
            if (!part.any_matched) continue;
            cand.score = Score { count: part.valid, state: state };
            _.scope.candidates.items[write_idx] = cand;
            write_idx += 1;
        }
        _.scope.candidates.truncate(write_idx);

        let best: Candidate? = null;
        for (cand of _.scope.candidates.items) {
            if (b := best) {
                if (cand.cmp(b) > 0) best = cand;
            } else {
                best = cand;
            }
        }

        // Retain valid equal candidates and recompute upper-bound scores.
        write_idx = 0;
        read_idx = 0;
        while (read_idx < _.scope.equal_candidates.items.len) {
            let ec = _.scope.equal_candidates.items[read_idx];
            read_idx += 1;
            const state = _.scope.ready.items[ec.source];
            if (state == .Matched) continue;

            // Partition order by whether rule.equals.find(ec.source) is non-null.
            let left: usize = 0;
            let right: usize = order.len;
            while (left < right) {
                if (_.rules.rules.items[order[left]].equals.find(ec.source) != null) {
                    left += 1;
                } else {
                    right -= 1;
                    const tmp = order[left];
                    order[left] = order[right];
                    order[right] = tmp;
                }
            }
            if (left == 0) continue;
            const valid = respectPriority(_.rules, order, left);
            ec.score = Score { count: valid, state: state };
            _.scope.equal_candidates.items[write_idx] = ec;
            write_idx += 1;
        }
        _.scope.equal_candidates.truncate(write_idx);

        // Sort equal_candidates descending by EqualCandidate.cmp.
        let i: usize = 1;
        while (i < _.scope.equal_candidates.items.len) {
            const key = _.scope.equal_candidates.items[i];
            let j = i;
            while (j > 0 and _.scope.equal_candidates.items[j - 1].cmp(key) < 0) {
                _.scope.equal_candidates.items[j] = _.scope.equal_candidates.items[j - 1];
                j -= 1;
            }
            _.scope.equal_candidates.items[j] = key;
            i += 1;
        }

        // Branch-and-bound search over pairs of equal candidates.
        let xi: usize = 0;
        while (xi < _.scope.equal_candidates.items.len) {
            const x = _.scope.equal_candidates.items[xi];
            if (b := best) {
                if (x.score.cmp(b.score) < 0) break;
            }
            let yi: usize = xi + 1;
            while (yi < _.scope.equal_candidates.items.len) {
                const y = _.scope.equal_candidates.items[yi];
                if (b := best) {
                    if (y.score.cmp(b.score) < 0) break;
                }
                if (!_.scope.equal.inSameSet(x.source, y.source)) {
                    const lo_id = if (x.source < y.source) x.source else y.source;
                    const hi_id = if (x.source < y.source) y.source else x.source;
                    const kind = HasControlFlow {
                        kind: HasControlFlowKind.Equal,
                        a: lo_id,
                        b: hi_id,
                    };
                    const min_state = if (bindingStateOrder(x.score.state) <= bindingStateOrder(y.score.state))
                        x.score.state
                    else
                        y.score.state;
                    const pair = Candidate {
                        kind: kind,
                        score: Score {
                            count: kind.partition(_.rules, order).valid,
                            state: min_state,
                        },
                    };
                    if (b := best) {
                        if (pair.cmp(b) > 0) best = pair;
                    } else {
                        best = pair;
                    }
                }
                yi += 1;
            }
            xi += 1;
        }

        if (b := best) {
            if (b.score.count > 0) {
                return b.kind;
            }
        }
        return null;
    }
}
