// Overlap detection for rules in ISLE.
// Ported from `crates.io/cranelift-isle@0.138.1/src/overlap.rs`.

const std = @import("std");
import { ManagedVec, ManagedAutoMap } from "cap:col";
import { Pos } from "./files.cp";
import { IsleError, ErrorKind, Span } from "./error.cp";
import { TermId } from "./sema_types.cp";
import { TermEnv } from "./sema.cp";
import { TrieRule, TermRuleSet, BuildResult, build } from "./trie_again.cp";

/// Check for rule overlaps and shadowed rules across all terms in `termenv`.
pub fn check(alloc: std.mem.Allocator, termenv: *const TermEnv): !BuildResult {
    let res = try build(alloc, termenv);
    errdefer res.deinit(alloc);

    let overlap_errs = try checkOverlaps(alloc, res.terms.items, termenv);

    for (e of overlap_errs.items) {
        try res.errors.push(e);
    }
    // Ownership of elements moved into `res.errors`.
    overlap_errs.clearRetainingCapacity();

    return res;
}

struct OverlapGraph {
    nodes: ManagedAutoMap<Pos, ManagedAutoMap<Pos, u8> > = ManagedAutoMap<Pos, ManagedAutoMap<Pos, u8> >.init(std.heap.page_allocator);
    shadowed: ManagedAutoMap<Pos, ManagedVec<Pos> > = ManagedAutoMap<Pos, ManagedVec<Pos> >.init(std.heap.page_allocator);

    fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        let slot: usize = 0;
        const ncap = _.nodes.slotCount();
        while (slot < ncap) : (slot += 1) {
            if (_.nodes.isOccupied(slot)) {
                _.nodes.valuePtrAt(slot).deinit();
            }
        }
        _.nodes.deinit();

        slot = 0;
        const scap = _.shadowed.slotCount();
        while (slot < scap) : (slot += 1) {
            if (_.shadowed.isOccupied(slot)) {
                _.shadowed.valuePtrAt(slot).deinit();
            }
        }
        _.shadowed.deinit();
    }

    fn addEdge(*_, alloc: std.mem.Allocator, a: Pos, b: Pos): !void {
        if (_.nodes.capacity() == 0) _.nodes.alloc = alloc;
        if (adj_a := _.nodes.getPtr(a)) {
            try adj_a.put(b, 1);
        } else {
            let m = ManagedAutoMap<Pos, u8>.init(alloc);
            try m.put(b, 1);
            try _.nodes.put(a, m);
        }

        if (adj_b := _.nodes.getPtr(b)) {
            try adj_b.put(a, 1);
        } else {
            let m = ManagedAutoMap<Pos, u8>.init(alloc);
            try m.put(a, 1);
            try _.nodes.put(b, m);
        }
    }

    fn checkPair(*_, alloc: std.mem.Allocator, a: *const TrieRule, b: *const TrieRule): !void {
        const ov = a.mayOverlap(b);
        if (ov.overlaps) {
            if (a.prio == b.prio) {
                try _.addEdge(alloc, a.pos, b.pos);
            } else if (ov.subset) {
                const lo = if (a.prio < b.prio) a else b;
                const hi = if (a.prio < b.prio) b else a;
                if (hi.totalConstraints() <= lo.totalConstraints()) {
                    if (_.shadowed.capacity() == 0) _.shadowed.alloc = alloc;
                    if (list_ptr := _.shadowed.getPtr(hi.pos)) {
                        try list_ptr.push(lo.pos);
                    } else {
                        let list = ManagedVec<Pos>.init(alloc);
                        try list.push(lo.pos);
                        try _.shadowed.put(hi.pos, list);
                    }
                }
            }
        }
    }

    fn report(*_, alloc: std.mem.Allocator): !ManagedVec<IsleError> {
        let errors = ManagedVec<IsleError>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < errors.items.len) {
                errors.items[i].deinit(alloc);
                i += 1;
            }
            errors.deinit();
        }

        // Iteratively remove the node with highest degree (tie-break by Pos).
        while (_.nodes.count() > 0) {
            let best_pos = Pos.defaultPos();
            let best_deg: usize = 0;
            let has_best = false;

            let slot: usize = 0;
            const ncap = _.nodes.slotCount();
            while (slot < ncap) : (slot += 1) {
                if (_.nodes.isOccupied(slot)) {
                    const p = _.nodes.keyAt(slot);
                    const deg = _.nodes.valuePtrAt(slot).count();
                    if (!has_best or deg > best_deg or (deg == best_deg and p.cmp(best_pos) > 0)) {
                        best_pos = p;
                        best_deg = deg;
                        has_best = true;
                    }
                }
            }
            if (!has_best) break;

            let neighbors = ManagedVec<Pos>.init(alloc);

            let removed_opt = _.nodes.fetchRemove(best_pos);
            if (removed_opt != null) {
                defer removed_opt.?.deinit();
                let rslot: usize = 0;
                const rcap = removed_opt.?.slotCount();
                while (rslot < rcap) : (rslot += 1) {
                    if (removed_opt.?.isOccupied(rslot)) {
                        try neighbors.push(removed_opt.?.keyAt(rslot));
                    }
                }
            }

            // Sort neighbors deterministically.
            let i: usize = 1;
            while (i < neighbors.items.len) {
                const key = neighbors.items[i];
                let j = i;
                while (j > 0 and neighbors.items[j - 1].cmp(key) > 0) {
                    neighbors.items[j] = neighbors.items[j - 1];
                    j -= 1;
                }
                neighbors.items[j] = key;
                i += 1;
            }

            for (other of neighbors.items) {
                if (back := _.nodes.getPtr(other)) {
                    * = back.remove(best_pos);
                    if (back.count() == 0) {
                        let empty_opt = _.nodes.fetchRemove(other);
                        if (empty_opt != null) {
                            empty_opt.?.deinit();
                        }
                    }
                }
            }

            let rule_spans = ManagedVec<Span>.init(alloc);
            try rule_spans.push(Span.newSingle(best_pos));
            for (other of neighbors.items) {
                try rule_spans.push(Span.newSingle(other));
            }
            try errors.push(try IsleError.overlapError(alloc, "rules are overlapping", rule_spans.items));
        }

        let sslot: usize = 0;
        const scap = _.shadowed.slotCount();
        while (sslot < scap) : (sslot += 1) {
            if (_.shadowed.isOccupied(sslot)) {
                const mask_pos = _.shadowed.keyAt(sslot);
                const list = _.shadowed.valuePtrAt(sslot);
                let spans = ManagedVec<Span>.init(alloc);
                for (p of list.items) {
                    try spans.push(Span.newSingle(p));
                }
                try errors.push(try IsleError.shadowedError(alloc, spans.items, Span.newSingle(mask_pos)));
            }
        }

        // Sort errors by primary span start position.
        let i: usize = 1;
        while (i < errors.items.len) {
            const key = errors.items[i];
            const key_pos = errorSortPos(&key);
            let j = i;
            while (j > 0 and errorSortPos(&errors.items[j - 1]).cmp(key_pos) > 0) {
                errors.items[j] = errors.items[j - 1];
                j -= 1;
            }
            errors.items[j] = key;
            i += 1;
        }

        return errors;
    }
}

fn errorSortPos(err: *const IsleError): Pos {
    if (err.kind == .ShadowedError) {
        return err.span.from_pos;
    }
    if (err.kind == .OverlapError and err.spans.items.len > 0) {
        return err.spans.items[0].from_pos;
    }
    return Pos.defaultPos();
}

fn checkOverlaps(
    alloc: std.mem.Allocator,
    terms: []const TermRuleSet,
    env: *const TermEnv,
): !ManagedVec<IsleError> {
    let graph = OverlapGraph {};
    defer graph.deinit(alloc);

    for (trs of terms) {
        if (env.terms.items[trs.term_id].isMulti()) {
            continue;
        }
        const rules = trs.ruleset.rules.items;
        let i: usize = 0;
        while (i < rules.len) {
            let j: usize = i + 1;
            while (j < rules.len) {
                try graph.checkPair(alloc, &rules[i], &rules[j]);
                j += 1;
            }
            i += 1;
        }
    }
    return graph.report(alloc);
}
