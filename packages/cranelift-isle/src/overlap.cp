// Overlap detection for rules in ISLE.
// Ported from `crates.io/cranelift-isle@0.138.1/src/overlap.rs`.

const std = @import("std");
fn mkVoid() {}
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
    defer overlap_errs.deinit(alloc);

    for (e of overlap_errs.items) {
        try res.errors.append(alloc, e);
    }
    // Ownership of elements moved into `res.errors`.
    overlap_errs.clearRetainingCapacity();

    return res;
}

struct OverlapGraph {
    nodes: std.AutoHashMapUnmanaged(Pos, std.AutoHashMapUnmanaged(Pos, void)) = std.AutoHashMapUnmanaged(Pos, std.AutoHashMapUnmanaged(Pos, void)).empty,
    shadowed: std.AutoHashMapUnmanaged(Pos, std.ArrayListUnmanaged(Pos)) = std.AutoHashMapUnmanaged(Pos, std.ArrayListUnmanaged(Pos)).empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        let it = _.nodes.valueIterator();
        while (v := it.next()) {
            v.deinit(alloc);
        }
        _.nodes.deinit(alloc);
        let sit = _.shadowed.valueIterator();
        while (v := sit.next()) {
            v.deinit(alloc);
        }
        _.shadowed.deinit(alloc);
    }

    fn addEdge(*_, alloc: std.mem.Allocator, a: Pos, b: Pos): !void {
        let gop_a = try _.nodes.getOrPut(alloc, a);
        if (!gop_a.found_existing) {
            gop_a.value_ptr.* = std.AutoHashMapUnmanaged(Pos, void).empty;
        }
        try gop_a.value_ptr.put(alloc, b, mkVoid());

        let gop_b = try _.nodes.getOrPut(alloc, b);
        if (!gop_b.found_existing) {
            gop_b.value_ptr.* = std.AutoHashMapUnmanaged(Pos, void).empty;
        }
        try gop_b.value_ptr.put(alloc, a, mkVoid());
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
                    let gop = try _.shadowed.getOrPut(alloc, hi.pos);
                    if (!gop.found_existing) {
                        gop.value_ptr.* = std.ArrayListUnmanaged(Pos).empty;
                    }
                    try gop.value_ptr.append(alloc, lo.pos);
                }
            }
        }
    }

    fn report(*_, alloc: std.mem.Allocator): !std.ArrayListUnmanaged(IsleError) {
        let errors = std.ArrayListUnmanaged(IsleError).empty;
        errdefer {
            let i: usize = 0;
            while (i < errors.items.len) {
                errors.items[i].deinit(alloc);
                i += 1;
            }
            errors.deinit(alloc);
        }

        // Iteratively remove the node with highest degree (tie-break by Pos).
        while (_.nodes.count() > 0) {
            let best_pos = Pos.defaultPos();
            let best_deg: usize = 0;
            let has_best = false;

            let it = _.nodes.iterator();
            while (entry := it.next()) {
                const p = entry.key_ptr.*;
                const deg = entry.value_ptr.count();
                if (!has_best or deg > best_deg or (deg == best_deg and p.cmp(best_pos) > 0)) {
                    best_pos = p;
                    best_deg = deg;
                    has_best = true;
                }
            }
            if (!has_best) break;

            let neighbors = std.ArrayListUnmanaged(Pos).empty;
            defer neighbors.deinit(alloc);

            let removed_opt = _.nodes.fetchRemove(best_pos);
            if (removed_opt != null) {
                defer removed_opt.?.value.deinit(alloc);
                let nit = removed_opt.?.value.keyIterator();
                while (other := nit.next()) {
                    try neighbors.append(alloc, other.*);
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
                            empty_opt.?.value.deinit(alloc);
                        }
                    }
                }
            }

            let rule_spans = std.ArrayListUnmanaged(Span).empty;
            defer rule_spans.deinit(alloc);
            try rule_spans.append(alloc, Span.newSingle(best_pos));
            for (other of neighbors.items) {
                try rule_spans.append(alloc, Span.newSingle(other));
            }
            try errors.append(alloc, try IsleError.overlapError(alloc, "rules are overlapping", rule_spans.items));
        }

        let sit = _.shadowed.iterator();
        while (entry := sit.next()) {
            const mask_pos = entry.key_ptr.*;
            const list = entry.value_ptr.*;
            let spans = std.ArrayListUnmanaged(Span).empty;
            defer spans.deinit(alloc);
            for (p of list.items) {
                try spans.append(alloc, Span.newSingle(p));
            }
            try errors.append(alloc, try IsleError.shadowedError(alloc, spans.items, Span.newSingle(mask_pos)));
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
): !std.ArrayListUnmanaged(IsleError) {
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
