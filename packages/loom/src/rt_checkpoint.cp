// packages/loom/src/rt_checkpoint.cp — Deterministic path checkpointing, serialization, and replay
// Ported from crates.io/loom@0.7.3 (src/model.rs checkpoint support & src/rt/path.rs)

import { CpVec } from "cap:col";
import { Path, PathNode, BranchKind, ScheduleBranch, LoadBranch, SpuriousBranch, PathThreadState } from "./rt_path.cp";
import { MAX_THREADS } from "./rt_vv.cp";

/// Compact serialized representation of a single branch choice for checkpointing.
pub struct CheckpointStep {
    pub kind: BranchKind;
    pub value: usize;
    pub alt_count: usize;
}

/// Complete deterministic execution checkpoint allowing exact failure reproduction.
pub struct Checkpoint {
    pub iteration: usize;
    pub max_branches: usize;
    pub steps: CpVec<CheckpointStep>;

    pub static fn empty(iteration: usize, max_branches: usize): Checkpoint {
        return Checkpoint {
            iteration: iteration,
            max_branches: max_branches,
            steps: CpVec<CheckpointStep>.new(),
        };
    }

    pub fn deinit(*_) {
        _.steps.deinit();
    }

    /// Captures the current branch decisions from `path` into a `Checkpoint`.
    pub static fn capture(path: Path): Checkpoint {
        let cp = Checkpoint.empty(path.total_permutations, path.max_branches);
        let i: usize = 0;
        while (i < path.branches.len) {
            let node = path.branches.data[i];
            match (node.kind) {
                BranchKind.Schedule => {
                    let alts: usize = 0;
                    let t: usize = 0;
                    while (t < MAX_THREADS) {
                        if (node.schedule.threads[t] == PathThreadState.Yield) {
                            alts += 1;
                        }
                        t += 1;
                    }
                    cp.steps.push(CheckpointStep {
                        kind: BranchKind.Schedule,
                        value: node.schedule.active_thread,
                        alt_count: alts,
                    });
                },
                BranchKind.Load => {
                    cp.steps.push(CheckpointStep {
                        kind: BranchKind.Load,
                        value: node.load.currentChoice(),
                        alt_count: node.load.choice_count,
                    });
                },
                BranchKind.Spurious => {
                    let v: usize = 0;
                    if (node.spurious.is_spurious) { v = 1; }
                    cp.steps.push(CheckpointStep {
                        kind: BranchKind.Spurious,
                        value: v,
                        alt_count: 2,
                    });
                },
            }
            i += 1;
        }
        return cp;
    }

    /// Restores a `Path` to deterministically replay this exact checkpoint.
    pub fn restoreIntoPath(preemption_bound: usize?): Path {
        let p = Path.new(_.max_branches, preemption_bound);
        p.total_permutations = _.iteration;
        let i: usize = 0;
        while (i < _.steps.len) {
            let st = _.steps.data[i];
            match (st.kind) {
                BranchKind.Schedule => {
                    let sb = ScheduleBranch.new(st.value);
                    p.branches.push(PathNode.scheduleNode(sb));
                },
                BranchKind.Load => {
                    let lb = LoadBranch.new();
                    lb.pushChoice(st.value);
                    p.branches.push(PathNode.loadNode(lb));
                },
                BranchKind.Spurious => {
                    let sp = SpuriousBranch.new();
                    sp.is_spurious = (st.value != 0);
                    sp.explored_both = true;
                    p.branches.push(PathNode.spuriousNode(sp));
                },
            }
            i += 1;
        }
        return p;
    }

    /// Encodes the checkpoint into a compact portable ASCII byte buffer (e.g. `S0,L2,P1`).
    pub fn encodeToBytes(): CpVec<u8> {
        let out = CpVec<u8>.new();
        let i: usize = 0;
        while (i < _.steps.len) {
            if (i > 0) {
                out.push(44); // ','
            }
            let st = _.steps.data[i];
            match (st.kind) {
                BranchKind.Schedule => out.push(83), // 'S'
                BranchKind.Load => out.push(76),     // 'L'
                BranchKind.Spurious => out.push(80), // 'P'
            }
            out.push((48 + (st.value % 10)) as u8);
            i += 1;
        }
        return out;
    }

    /// Decodes a compact checkpoint byte string (`S0,L2,P1`) back into a `Checkpoint`.
    pub static fn decodeFromBytes(raw: string, max_branches: usize): Checkpoint {
        let cp = Checkpoint.empty(0, max_branches);
        let i: usize = 0;
        while (i + 1 < raw.len) {
            let tag = raw[i];
            if (tag == 44 || tag == 32 || tag == 10) {
                i += 1;
                continue;
            }
            let digit = raw[i + 1];
            let val: usize = 0;
            if (digit >= 48 && digit <= 57) {
                val = (digit - 48) as usize;
            }
            if (tag == 83) {
                cp.steps.push(CheckpointStep { kind: BranchKind.Schedule, value: val, alt_count: 1 });
            } else if (tag == 76) {
                cp.steps.push(CheckpointStep { kind: BranchKind.Load, value: val, alt_count: 1 });
            } else if (tag == 80) {
                cp.steps.push(CheckpointStep { kind: BranchKind.Spurious, value: val, alt_count: 2 });
            }
            i += 2;
        }
        return cp;
    }

    pub fn len(): usize {
        return _.steps.len;
    }
}
