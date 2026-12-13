// packages/loom/src/rt_path.cp — CDSChecker exploration tree, branches, schedules, and backtracking
// Ported 1:1 from crates.io/loom@0.7.3 (src/rt/path.rs)

import { Vec } from "cap:collections";
import { MAX_THREADS, MAX_ATOMIC_HISTORY } from "./rt_vv.cp";

/// Per-thread scheduling state at a single branch point in the exploration tree.
pub enum PathThreadState {
    Active,
    Yield,
    Visited,
    Disabled,
}

/// Kind of nondeterministic branch point in a loom execution path.
pub enum BranchKind {
    Schedule,
    Load,
    Spurious,
}

/// A single scheduling branch point choosing which runnable thread executes next.
pub struct ScheduleBranch {
    pub threads: [5]PathThreadState;
    pub active_thread: usize;
    pub preempted: bool;

    pub static fn new(active_thread: usize): ScheduleBranch {
        let b = ScheduleBranch {
            threads: [
                PathThreadState.Disabled,
                PathThreadState.Disabled,
                PathThreadState.Disabled,
                PathThreadState.Disabled,
                PathThreadState.Disabled,
            ],
            active_thread: active_thread,
            preempted: false,
        };
        if (active_thread < MAX_THREADS) {
            b.threads[active_thread] = PathThreadState.Active;
        }
        return b;
    }

    pub fn setRunnable(*_, tid: usize) {
        if (tid < MAX_THREADS && _.threads[tid] == PathThreadState.Disabled) {
            _.threads[tid] = PathThreadState.Yield;
        }
    }

    pub fn markVisited(*_, tid: usize) {
        if (tid < MAX_THREADS) {
            _.threads[tid] = PathThreadState.Visited;
        }
    }

    /// Advances to the next unvisited runnable thread in this branch point.
    /// Returns the chosen thread ID, or null if all alternatives at this branch are exhausted.
    pub fn nextAlternative(*_): usize? {
        if (_.active_thread < MAX_THREADS) {
            _.threads[_.active_thread] = PathThreadState.Visited;
        }
        let i: usize = 0;
        while (i < MAX_THREADS) {
            if (_.threads[i] == PathThreadState.Yield) {
                _.threads[i] = PathThreadState.Active;
                _.active_thread = i;
                _.preempted = true;
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn hasRemainingAlternatives(): bool {
        let i: usize = 0;
        while (i < MAX_THREADS) {
            if (_.threads[i] == PathThreadState.Yield) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// A load-value branch point selecting which store in an atomic's history a relaxed load observes.
pub struct LoadBranch {
    pub choices: [7]usize;
    pub choice_count: usize;
    pub current_idx: usize;

    pub static fn new(): LoadBranch {
        return LoadBranch {
            choices: [0, 0, 0, 0, 0, 0, 0],
            choice_count: 0,
            current_idx: 0,
        };
    }

    pub fn pushChoice(*_, store_idx: usize) {
        if (_.choice_count < MAX_ATOMIC_HISTORY) {
            _.choices[_.choice_count] = store_idx;
            _.choice_count += 1;
        }
    }

    pub fn currentChoice(): usize {
        if (_.current_idx < _.choice_count) {
            return _.choices[_.current_idx];
        }
        return 0;
    }

    pub fn advance(*_): bool {
        if (_.current_idx + 1 < _.choice_count) {
            _.current_idx += 1;
            return true;
        }
        return false;
    }

    pub fn hasRemaining(): bool {
        return _.current_idx + 1 < _.choice_count;
    }
}

/// A binary branch point modeling spurious failures (e.g. `compare_exchange_weak`, `Condvar::wait`).
pub struct SpuriousBranch {
    pub is_spurious: bool;
    pub explored_both: bool;

    pub static fn new(): SpuriousBranch {
        return SpuriousBranch {
            is_spurious: false,
            explored_both: false,
        };
    }

    pub fn advance(*_): bool {
        if (!_.explored_both) {
            _.is_spurious = true;
            _.explored_both = true;
            return true;
        }
        return false;
    }
}

/// Tagged node in the execution exploration path.
pub struct PathNode {
    pub kind: BranchKind;
    pub schedule: ScheduleBranch;
    pub load: LoadBranch;
    pub spurious: SpuriousBranch;

    pub static fn scheduleNode(b: ScheduleBranch): PathNode {
        return PathNode {
            kind: BranchKind.Schedule,
            schedule: b,
            load: LoadBranch.new(),
            spurious: SpuriousBranch.new(),
        };
    }

    pub static fn loadNode(b: LoadBranch): PathNode {
        return PathNode {
            kind: BranchKind.Load,
            schedule: ScheduleBranch.new(0),
            load: b,
            spurious: SpuriousBranch.new(),
        };
    }

    pub static fn spuriousNode(b: SpuriousBranch): PathNode {
        return PathNode {
            kind: BranchKind.Spurious,
            schedule: ScheduleBranch.new(0),
            load: LoadBranch.new(),
            spurious: b,
        };
    }
}

/// Full DFS exploration path managing preemption bounds, branch limits, and backtracking.
/// Ported 1:1 from `loom/src/rt/path.rs::Path`.
pub struct Path {
    pub branches: Vec<PathNode>;
    pub pos: usize;
    pub max_branches: usize;
    pub preemption_bound: usize?;
    pub current_preemptions: usize;
    pub is_exploring: bool;
    pub skip_current_branch: bool;
    pub total_permutations: usize;

    pub static fn new(max_branches: usize, preemption_bound: usize?): Path {
        return Path {
            branches: Vec<PathNode>.new(),
            pos: 0,
            max_branches: max_branches,
            preemption_bound: preemption_bound,
            current_preemptions: 0,
            is_exploring: true,
            skip_current_branch: false,
            total_permutations: 0,
        };
    }

    pub fn deinit(*_) {
        _.branches.deinit();
    }

    pub fn depth(): usize {
        return _.branches.len;
    }

    pub fn position(): usize {
        return _.pos;
    }

    /// Returns true if we have reached the configured `max_branches` limit.
    pub fn atBranchLimit(): bool {
        return _.branches.len >= _.max_branches;
    }

    /// Returns true if preemption bound allows another preemption.
    pub fn canPreempt(): bool {
        if (bound := _.preemption_bound) {
            return _.current_preemptions < bound;
        }
        return true;
    }

    /// Records or replays a thread scheduling branch at the current path position.
    pub fn branchThread(*_, active_tid: usize, runnable_mask: u8): usize {
        if (_.pos < _.branches.len) {
            let chosen = _.branches.data[_.pos].schedule.active_thread;
            if (_.branches.data[_.pos].schedule.preempted) {
                _.current_preemptions += 1;
            }
            _.pos += 1;
            return chosen;
        }

        // New branch point
        let sb = ScheduleBranch.new(active_tid);
        if (_.is_exploring && !_.atBranchLimit() && _.canPreempt()) {
            let tid: usize = 0;
            while (tid < MAX_THREADS) {
                let bit: u8 = ((1 as u8) << (tid as u3));
                if ((runnable_mask & bit) != 0 && tid != active_tid) {
                    sb.setRunnable(tid);
                }
                tid += 1;
            }
        }
        _.branches.push(PathNode.scheduleNode(sb));
        _.pos += 1;
        return active_tid;
    }

    /// Records or replays a relaxed atomic load-value selection branch.
    pub fn branchLoad(*_, choices: []const usize): usize {
        if (_.pos < _.branches.len) {
            let c = _.branches.data[_.pos].load.currentChoice();
            _.pos += 1;
            return c;
        }
        let lb = LoadBranch.new();
        let i: usize = 0;
        while (i < choices.len && i < MAX_ATOMIC_HISTORY) {
            lb.pushChoice(choices[i]);
            i += 1;
        }
        let chosen = lb.currentChoice();
        _.branches.push(PathNode.loadNode(lb));
        _.pos += 1;
        return chosen;
    }

    /// Records or replays a spurious wakeup / weak CAS failure branch.
    pub fn branchSpurious(*_): bool {
        if (_.pos < _.branches.len) {
            let sp = _.branches.data[_.pos].spurious.is_spurious;
            _.pos += 1;
            return sp;
        }
        let sb = SpuriousBranch.new();
        if (!_.is_exploring || _.atBranchLimit()) {
            sb.explored_both = true;
        }
        _.branches.push(PathNode.spuriousNode(sb));
        _.pos += 1;
        return false;
    }

    /// Backtracks to the deepest branch point with unexplored alternatives.
    /// Returns true if another permutation exists, or false when the search space is exhausted.
    pub fn step(*_): bool {
        _.total_permutations += 1;
        _.pos = 0;
        _.current_preemptions = 0;
        _.skip_current_branch = false;

        while (_.branches.len > 0) {
            let last_idx = _.branches.len - 1;
            let kind = _.branches.data[last_idx].kind;
            match (kind) {
                BranchKind.Schedule => {
                    if (next_tid := _.branches.data[last_idx].schedule.nextAlternative()) {
                        * = next_tid;
                        return true;
                    }
                },
                BranchKind.Load => {
                    if (_.branches.data[last_idx].load.advance()) {
                        return true;
                    }
                },
                BranchKind.Spurious => {
                    if (_.branches.data[last_idx].spurious.advance()) {
                        return true;
                    }
                },
            };
            * = _.branches.pop();
        }
        return false;
    }

    /// Clears the exploration path for a fresh model check run.
    pub fn reset(*_) {
        _.branches.clear();
        _.pos = 0;
        _.current_preemptions = 0;
        _.skip_current_branch = false;
        _.total_permutations = 0;
    }
}
