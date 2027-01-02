// Recursion checking for ISLE terms.
// Ported from `crates.io/cranelift-isle@0.138.1/src/recursion.rs`.

const std = @import("std");
import { ManagedVec, ManagedAutoMap } from "cap:col";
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
): !ManagedVec<IsleError> {
    let cyclic = try termsInCycles(alloc, terms);

    let errors = ManagedVec<IsleError>.init(alloc);
    errdefer {
        let i: usize = 0;
        while (i < errors.items.len) {
            errors.items[i].deinit(alloc);
            i += 1;
        }
        errors.deinit();
    }

    let slot: usize = 0;
    const cap = cyclic.slotCount();
    while (slot < cap) : (slot += 1) {
        if (cyclic.isOccupied(slot)) {
            const tid = cyclic.keyAt(slot);
            const term = &termenv.terms.items[tid];
            if (!term.isRecursive()) {
                try errors.push(try IsleError.recursionError(
                    alloc,
                    "Term is recursive but does not have the `rec` attribute",
                    Span.newSingle(term.decl_pos),
                ));
            }
        }
    }
    return errors;
}

/// Find all terms participating in cycles in the term dependency graph.
pub fn termsInCycles(
    alloc: std.mem.Allocator,
    terms: []const TermRuleSet,
): !ManagedAutoMap<TermId, u8> {
    let edges = ManagedAutoMap<TermId, ManagedVec<TermId> >.init(alloc);
    defer {
        let slot: usize = 0;
        const cap = edges.slotCount();
        while (slot < cap) : (slot += 1) {
            if (edges.isOccupied(slot)) {
                edges.valuePtrAt(slot).deinit();
            }
        }
        edges.deinit();
    }

    for (trs of terms) {
        const deps = try termsInRuleSet(alloc, &trs.ruleset);
        try edges.put(trs.term_id, deps);
    }

    let stack = ManagedVec<DfsEvent>.init(alloc);
    for (trs of terms) {
        try stack.push(DfsEvent { kind: DfsEventKind.Enter, term_id: trs.term_id });
    }

    let states = ManagedAutoMap<TermId, VisitState>.init(alloc);
    let path = ManagedVec<TermId>.init(alloc);
    let in_cycle = ManagedAutoMap<TermId, u8>.init(alloc);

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
                                    try in_cycle.put(path.items[k], 1);
                                    k += 1;
                                }
                                break;
                            }
                        }
                    }
                } else {
                    try states.put(ev.term_id, VisitState.Visiting);
                    try path.push(ev.term_id);
                    try stack.push(DfsEvent { kind: DfsEventKind.Exit, term_id: ev.term_id });
                    if (deps := edges.getPtr(ev.term_id)) {
                        for (dep of deps.items) {
                            try stack.push(DfsEvent { kind: DfsEventKind.Enter, term_id: dep });
                        }
                    }
                }
            },
            .Exit => {
                try states.put(ev.term_id, VisitState.Visited);
                if (path.items.len > 0) {
                    * = path.pop();
                }
            },
        }
    }

    return in_cycle;
}

fn termsInRuleSet(alloc: std.mem.Allocator, ruleset: *const RuleSet): !ManagedVec<TermId> {
    let seen = ManagedAutoMap<TermId, u8>.init(alloc);
    let out = ManagedVec<TermId>.init(alloc);

    for (b of ruleset.bindings.items) {
        if (tid := bindingUsedTerm(&b)) {
            if (!seen.contains(tid)) {
                try seen.put(tid, 1);
                try out.push(tid);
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
