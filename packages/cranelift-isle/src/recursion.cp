// Recursion checking for ISLE terms.
// Ported from `crates.io/cranelift-isle@0.138.1/src/recursion.rs`.

const std = @import("std");
fn mkVoid() {}
import { IsleError, Span } from "./error.cp";
import { TermId } from "./sema_types.cp";
import { TermEnv } from "./sema.cp";
import { Binding, BindingKind, RuleSet, TermRuleSet } from "./trie_again.cp";

enum DfsEventKind {
    Enter,
    Exit,
}

struct DfsEvent {
    kind: DfsEventKind = DfsEventKind.Enter;
    term_id: TermId = 0;
}

enum VisitState {
    Visiting,
    Visited,
}

/// Check for recursive terms. Cyclic terms must be explicitly marked with `rec`.
/// Returns an empty list on success or a list of `RecursionError`s.
pub fn check(
    alloc: std.mem.Allocator,
    terms: []const TermRuleSet,
    termenv: *const TermEnv,
): !std.ArrayListUnmanaged(IsleError) {
    let cyclic = try termsInCycles(alloc, terms);
    defer cyclic.deinit(alloc);

    let errors = std.ArrayListUnmanaged(IsleError).empty;
    errdefer {
        let i: usize = 0;
        while (i < errors.items.len) {
            errors.items[i].deinit(alloc);
            i += 1;
        }
        errors.deinit(alloc);
    }

    let it = cyclic.keyIterator();
    while (tid := it.next()) {
        const term = &termenv.terms.items[tid.*];
        if (!term.isRecursive()) {
            try errors.append(alloc, try IsleError.recursionError(
                alloc,
                "Term is recursive but does not have the `rec` attribute",
                Span.newSingle(term.decl_pos),
            ));
        }
    }
    return errors;
}

/// Find all terms participating in cycles in the term dependency graph.
pub fn termsInCycles(
    alloc: std.mem.Allocator,
    terms: []const TermRuleSet,
): !std.AutoHashMapUnmanaged(TermId, void) {
    let edges = std.AutoHashMapUnmanaged(TermId, std.ArrayListUnmanaged(TermId)).empty;
    defer {
        let it = edges.valueIterator();
        while (v := it.next()) {
            v.deinit(alloc);
        }
        edges.deinit(alloc);
    }

    for (trs of terms) {
        const deps = try termsInRuleSet(alloc, &trs.ruleset);
        try edges.put(alloc, trs.term_id, deps);
    }

    let stack = std.ArrayListUnmanaged(DfsEvent).empty;
    defer stack.deinit(alloc);
    for (trs of terms) {
        try stack.append(alloc, DfsEvent { kind: DfsEventKind.Enter, term_id: trs.term_id });
    }

    let states = std.AutoHashMapUnmanaged(TermId, VisitState).empty;
    defer states.deinit(alloc);

    let path = std.ArrayListUnmanaged(TermId).empty;
    defer path.deinit(alloc);

    let in_cycle = std.AutoHashMapUnmanaged(TermId, void).empty;
    errdefer in_cycle.deinit(alloc);

    while (stack.items.len > 0) {
        const ev = stack.pop().?;
        switch (ev.kind) {
            .Enter => {
                if (st := states.get(ev.term_id)) {
                    if (st == .Visiting) {
                        // Reconstruct cycle from path.
                        let idx = path.items.len;
                        while (idx > 0) {
                            idx -= 1;
                            if (path.items[idx] == ev.term_id) {
                                let k = idx;
                                while (k < path.items.len) {
                                    try in_cycle.put(alloc, path.items[k], mkVoid());
                                    k += 1;
                                }
                                break;
                            }
                        }
                    }
                } else {
                    try states.put(alloc, ev.term_id, VisitState.Visiting);
                    try path.append(alloc, ev.term_id);
                    try stack.append(alloc, DfsEvent { kind: DfsEventKind.Exit, term_id: ev.term_id });
                    if (deps := edges.get(ev.term_id)) {
                        for (dep of deps.items) {
                            try stack.append(alloc, DfsEvent { kind: DfsEventKind.Enter, term_id: dep });
                        }
                    }
                }
            },
            .Exit => {
                try states.put(alloc, ev.term_id, VisitState.Visited);
                if (path.items.len > 0) {
                    * = path.pop();
                }
            },
        }
    }

    return in_cycle;
}

fn termsInRuleSet(alloc: std.mem.Allocator, ruleset: *const RuleSet): !std.ArrayListUnmanaged(TermId) {
    let seen = std.AutoHashMapUnmanaged(TermId, void).empty;
    defer seen.deinit(alloc);
    let out = std.ArrayListUnmanaged(TermId).empty;
    errdefer out.deinit(alloc);

    for (b of ruleset.bindings.items) {
        if (tid := bindingUsedTerm(&b)) {
            if (!seen.contains(tid)) {
                try seen.put(alloc, tid, mkVoid());
                try out.append(alloc, tid);
            }
        }
    }
    return out;
}

fn bindingUsedTerm(b: *const Binding): TermId? {
    if (b.kind == .Constructor or b.kind == .Extractor) {
        return b.term;
    }
    return null;
}
