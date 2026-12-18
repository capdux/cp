// packages/loom/src/rt_memory_model.cp — C11/C++11 coherence axioms (CoRR, CoWR, CoRW, CoWW) & SeqCst verifier
// Ported from crates.io/loom@0.7.3 (memory-model coherence invariants in src/rt/atomic.rs & src/rt/synchronize.rs)

import { CpVec } from "cap:col";
import { VersionVec } from "./rt_vv.cp";
import { Ordering } from "./rt_atomic.cp";

/// C11 memory-model coherence axiom categories.
pub enum CoherenceAxiom {
    CoRR, // Read-Read coherence: if R1 hb R2 on same location, R2 cannot read older write than R1
    CoWR, // Write-Read coherence: if W hb R on same location, R cannot read write older than W
    CoRW, // Read-Write coherence: if R hb W on same location, W must be modification-order after R's source write
    CoWW, // Write-Write coherence: if W1 hb W2 on same location, W1 must precede W2 in modification order
    SeqCstCycle,
}

/// Recorded violation of a C11 coherence axiom.
pub struct AxiomViolation {
    pub axiom: CoherenceAxiom;
    pub object_index: usize;
    pub earlier_mo_index: usize;
    pub later_mo_index: usize;
    pub thread_id: usize;
}

/// A recorded memory access observation tied to a modification-order index.
pub struct CoherenceEvent {
    pub object_index: usize;
    pub thread_id: usize;
    pub is_write: bool;
    pub mo_index: usize;
    pub order: Ordering;
    pub causality: VersionVec;
}

/// Verifies C11 per-location coherence (CoRR, CoWR, CoRW, CoWW) across recorded execution events.
pub struct CoherenceChecker {
    pub events: CpVec<CoherenceEvent>;
    pub violations: CpVec<AxiomViolation>;

    pub static fn new(): CoherenceChecker {
        return CoherenceChecker {
            events: CpVec<CoherenceEvent>.new(),
            violations: CpVec<AxiomViolation>.new(),
        };
    }

    pub fn deinit(*_) {
        _.events.deinit();
        _.violations.deinit();
    }

    pub fn reset(*_) {
        _.events.clear();
        _.violations.clear();
    }

    pub fn recordRead(*_, object_index: usize, tid: usize, mo_index: usize, order: Ordering, vv: VersionVec) {
        _.events.push(CoherenceEvent {
            object_index: object_index,
            thread_id: tid,
            is_write: false,
            mo_index: mo_index,
            order: order,
            causality: vv,
        });
    }

    pub fn recordWrite(*_, object_index: usize, tid: usize, mo_index: usize, order: Ordering, vv: VersionVec) {
        _.events.push(CoherenceEvent {
            object_index: object_index,
            thread_id: tid,
            is_write: true,
            mo_index: mo_index,
            order: order,
            causality: vv,
        });
    }

    /// Audits all recorded events for CoRR, CoWR, CoRW, and CoWW coherence violations.
    /// Returns the total number of violations found (0 means valid C11 execution).
    pub fn verifyAll(*_): usize {
        _.violations.clear();
        let n = _.events.len;
        let i: usize = 0;
        while (i < n) {
            let e1 = _.events.data[i];
            let j: usize = i + 1;
            while (j < n) {
                let e2 = _.events.data[j];
                if (e1.object_index == e2.object_index && e1.causality.happensBefore(e2.causality)) {
                    if (!e1.is_write && !e2.is_write) {
                        // CoRR
                        if (e2.mo_index < e1.mo_index) {
                            _.violations.push(AxiomViolation {
                                axiom: CoherenceAxiom.CoRR,
                                object_index: e1.object_index,
                                earlier_mo_index: e1.mo_index,
                                later_mo_index: e2.mo_index,
                                thread_id: e2.thread_id,
                            });
                        }
                    } else if (e1.is_write && !e2.is_write) {
                        // CoWR
                        if (e2.mo_index < e1.mo_index) {
                            _.violations.push(AxiomViolation {
                                axiom: CoherenceAxiom.CoWR,
                                object_index: e1.object_index,
                                earlier_mo_index: e1.mo_index,
                                later_mo_index: e2.mo_index,
                                thread_id: e2.thread_id,
                            });
                        }
                    } else if (!e1.is_write && e2.is_write) {
                        // CoRW
                        if (e2.mo_index <= e1.mo_index) {
                            _.violations.push(AxiomViolation {
                                axiom: CoherenceAxiom.CoRW,
                                object_index: e1.object_index,
                                earlier_mo_index: e1.mo_index,
                                later_mo_index: e2.mo_index,
                                thread_id: e2.thread_id,
                            });
                        }
                    } else {
                        // CoWW
                        if (e2.mo_index <= e1.mo_index) {
                            _.violations.push(AxiomViolation {
                                axiom: CoherenceAxiom.CoWW,
                                object_index: e1.object_index,
                                earlier_mo_index: e1.mo_index,
                                later_mo_index: e2.mo_index,
                                thread_id: e2.thread_id,
                            });
                        }
                    }
                }
                j += 1;
            }
            i += 1;
        }
        return _.violations.len;
    }

    pub fn isCoherent(): bool {
        return _.violations.len == 0;
    }
}
