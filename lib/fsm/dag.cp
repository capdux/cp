// Source: cp/lib/fsm/dag.cp (Workflow DAG Scheduler with Parallel Execution Waves)
// Pure CP Directed Acyclic Graph scheduler with Kahn topological waves, ready-node scheduling & failure cascade.

const std = @import("std");
import { ManagedVec, ManagedStringMap } from "cap:col";

pub err DagError {
    CycleDetected,
    DuplicateNode,
    NodeNotFound,
    EmptyNodeId,
    InvalidStateTransition,
    OutOfMemory,
}

pub enum TaskStatus: u8 {
    Pending = 0,
    Running = 1,
    Succeeded = 2,
    Failed = 3,
    Skipped = 4,

    fn isTerminal(): bool {
        return _ == .Succeeded || _ == .Failed || _ == .Skipped;
    }
}

struct DagNode {
    id: []const u8 = "",
    status: TaskStatus = TaskStatus.Pending,
    deps: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    dependents: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
}

pub struct WorkflowDag {
    allocator: std.mem.Allocator = undefined,
    nodes: ManagedVec<DagNode> = ManagedVec<DagNode>.init(std.heap.page_allocator),
    id_to_idx: ManagedStringMap<usize> = ManagedStringMap<usize>.init(std.heap.page_allocator),
    edge_count: usize = 0,

    static fn init(alloc: std.mem.Allocator): WorkflowDag {
        return WorkflowDag{
            allocator: alloc,
            nodes: ManagedVec<DagNode>.init(alloc),
            id_to_idx: ManagedStringMap<usize>.init(alloc),
            edge_count: 0,
        };
    }

    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            unsafe {
                _.allocator.free(_.nodes.items[i].id);
            }
            _.nodes.items[i].deps.deinit();
            _.nodes.items[i].dependents.deinit();
        }
        _.nodes.deinit();
        _.id_to_idx.deinit();
    }

    fn addNode(*_, id: []const u8): void ! DagError {
        if (id.len == 0) {
            return DagError.EmptyNodeId;
        }
        if (_.id_to_idx.contains(id)) {
            return DagError.DuplicateNode;
        }
        const owned_id = unsafe { _.allocator.dupe(u8, id) } catch return DagError.OutOfMemory;
        const idx = _.nodes.items.len;
        _.nodes.push(DagNode{
            id: owned_id,
            status: TaskStatus.Pending,
            deps: ManagedVec<usize>.init(_.allocator),
            dependents: ManagedVec<usize>.init(_.allocator),
        }) catch {
            unsafe {
                _.allocator.free(owned_id);
            }
            return DagError.OutOfMemory;
        };
        _.id_to_idx.put(owned_id, idx) catch {
            * = _.nodes.pop();
            unsafe {
                _.allocator.free(owned_id);
            }
            return DagError.OutOfMemory;
        };
    }

    fn addEdge(*_, dep_id: []const u8, task_id: []const u8): void ! DagError {
        const dep_opt = _.id_to_idx.get(dep_id);
        if (dep_opt == null) {
            return DagError.NodeNotFound;
        }
        const dep_idx = dep_opt.?;

        const task_opt = _.id_to_idx.get(task_id);
        if (task_opt == null) {
            return DagError.NodeNotFound;
        }
        const task_idx = task_opt.?;

        // Deduplicate if the exact edge already exists
        let already_exists = false;
        const existing_deps = _.nodes.items[task_idx].deps.items;
        let i: usize = 0;
        while (i < existing_deps.len) : (i += 1) {
            if (existing_deps[i] == dep_idx) {
                already_exists = true;
                break;
            }
        }

        if (!already_exists) {
            _.nodes.items[task_idx].deps.push(dep_idx) catch return DagError.OutOfMemory;
            _.nodes.items[dep_idx].dependents.push(task_idx) catch {
                * = _.nodes.items[task_idx].deps.pop();
                return DagError.OutOfMemory;
            };
            _.edge_count += 1;
        }
    }

    fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    fn edgeCount(): usize {
        return _.edge_count;
    }

    fn nodeStatus(id: []const u8): TaskStatus? {
        const idx = _.id_to_idx.get(id) ?? return null;
        return _.nodes.items[idx].status;
    }

    fn checkCycleWithAlloc(alloc: std.mem.Allocator): bool ! DagError {
        const n = _.nodes.items.len;
        if (n == 0) return false;

        let in_deg_vec = ManagedVec<usize>.init(alloc);
        defer in_deg_vec.deinit();
        in_deg_vec.ensureUnusedCapacity(n) catch return DagError.OutOfMemory;

        let queue_vec = ManagedVec<usize>.init(alloc);
        defer queue_vec.deinit();
        queue_vec.ensureUnusedCapacity(n) catch return DagError.OutOfMemory;

        let i: usize = 0;
        while (i < n) : (i += 1) {
            const deg = _.nodes.items[i].deps.items.len;
            in_deg_vec.appendAssumeCapacity(deg);
            if (deg == 0) {
                queue_vec.appendAssumeCapacity(i);
            }
        }
        let in_deg = in_deg_vec.asMutSlice();

        let head: usize = 0;
        let visited: usize = 0;
        while (head < queue_vec.items.len) {
            const u = queue_vec.items[head];
            head += 1;
            visited += 1;

            const outs = _.nodes.items[u].dependents.items;
            let k: usize = 0;
            while (k < outs.len) : (k += 1) {
                const v = outs[k];
                in_deg[v] -= 1;
                if (in_deg[v] == 0) {
                    queue_vec.appendAssumeCapacity(v);
                }
            }
        }

        return visited != n;
    }

    fn hasCycle(): bool {
        const n = _.nodes.items.len;
        if (n == 0) return false;
        if (n <= 256) {
            let in_deg: [256]usize = undefined;
            let queue: [256]usize = undefined;
            let head: usize = 0;
            let tail: usize = 0;
            let i: usize = 0;
            while (i < n) : (i += 1) {
                const deg = _.nodes.items[i].deps.items.len;
                in_deg[i] = deg;
                if (deg == 0) {
                    queue[tail] = i;
                    tail += 1;
                }
            }
            let visited: usize = 0;
            while (head < tail) {
                const u = queue[head];
                head += 1;
                visited += 1;
                const outs = _.nodes.items[u].dependents.items;
                let k: usize = 0;
                while (k < outs.len) : (k += 1) {
                    const v = outs[k];
                    in_deg[v] -= 1;
                    if (in_deg[v] == 0) {
                        queue[tail] = v;
                        tail += 1;
                    }
                }
            }
            return visited != n;
        }
        return _.checkCycleWithAlloc(_.allocator) catch true;
    }

    static fn freeWaves(alloc: std.mem.Allocator, waves: [][]string) {
        let i: usize = 0;
        while (i < waves.len) : (i += 1) {
            if (waves[i].len > 0) {
                unsafe {
                    alloc.free(waves[i]);
                }
            }
        }
        if (waves.len > 0) {
            unsafe {
                alloc.free(waves);
            }
        }
    }

    fn executionWaves(alloc: std.mem.Allocator): ([][]string) ! DagError {
        const n = _.nodes.items.len;
        if (n == 0) {
            return unsafe { alloc.alloc([]string, 0) } catch return DagError.OutOfMemory;
        }

        let waves = ManagedVec<[]string>.init(alloc);
        errdefer {
            let wi: usize = 0;
            while (wi < waves.items.len) : (wi += 1) {
                if (waves.items[wi].len > 0) {
                    unsafe {
                        alloc.free(waves.items[wi]);
                    }
                }
            }
            waves.deinit();
        }
        defer waves.deinit();

        let in_deg_vec = ManagedVec<usize>.init(alloc);
        defer in_deg_vec.deinit();
        in_deg_vec.ensureUnusedCapacity(n) catch return DagError.OutOfMemory;

        let cur_wave = ManagedVec<usize>.init(alloc);
        defer cur_wave.deinit();

        let next_wave = ManagedVec<usize>.init(alloc);
        defer next_wave.deinit();

        let i: usize = 0;
        while (i < n) : (i += 1) {
            const deg = _.nodes.items[i].deps.items.len;
            in_deg_vec.appendAssumeCapacity(deg);
            if (deg == 0) {
                cur_wave.push(i) catch return DagError.OutOfMemory;
            }
        }
        let in_deg = in_deg_vec.asMutSlice();

        let visited: usize = 0;
        while (cur_wave.items.len > 0) {
            const w_len = cur_wave.items.len;
            let wave_ids = unsafe { alloc.alloc(string, w_len) } catch return DagError.OutOfMemory;
            errdefer {
                unsafe { alloc.free(wave_ids); }
            }

            next_wave.clearRetainingCapacity();

            let j: usize = 0;
            while (j < w_len) : (j += 1) {
                const u = cur_wave.items[j];
                wave_ids[j] = _.nodes.items[u].id;
                visited += 1;

                const outs = _.nodes.items[u].dependents.items;
                let k: usize = 0;
                while (k < outs.len) : (k += 1) {
                    const v = outs[k];
                    in_deg[v] -= 1;
                    if (in_deg[v] == 0) {
                        next_wave.push(v) catch return DagError.OutOfMemory;
                    }
                }
            }

            waves.push(wave_ids) catch {
                unsafe { alloc.free(wave_ids); }
                return DagError.OutOfMemory;
            };

            // Keep deterministic insertion-index order within next_wave
            let si: usize = 1;
            while (si < next_wave.items.len) : (si += 1) {
                const key = next_wave.items[si];
                let sj: usize = si;
                while (sj > 0 && next_wave.items[sj - 1] > key) : (sj -= 1) {
                    next_wave.items[sj] = next_wave.items[sj - 1];
                }
                next_wave.items[sj] = key;
            }

            cur_wave.clearRetainingCapacity();
            cur_wave.ensureUnusedCapacity(next_wave.items.len) catch return DagError.OutOfMemory;
            for (nv of next_wave.items) {
                cur_wave.appendAssumeCapacity(nv);
            }
        }

        if (visited != n) {
            return DagError.CycleDetected;
        }

        return unsafe { alloc.dupe([]string, waves.asSlice()) } catch return DagError.OutOfMemory;
    }

    fn allDepsSucceeded(node_idx: usize): bool {
        const deps = _.nodes.items[node_idx].deps.items;
        let i: usize = 0;
        while (i < deps.len) : (i += 1) {
            if (_.nodes.items[deps[i]].status != TaskStatus.Succeeded) {
                return false;
            }
        }
        return true;
    }

    fn readyNodes(alloc: std.mem.Allocator): ([]string) ! DagError {
        let out = ManagedVec<string>.init(alloc);
        defer out.deinit();

        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            if (_.nodes.items[i].status == TaskStatus.Pending && _.allDepsSucceeded(i)) {
                out.push(_.nodes.items[i].id) catch return DagError.OutOfMemory;
            }
        }

        return unsafe { alloc.dupe(string, out.asSlice()) } catch return DagError.OutOfMemory;
    }

    fn markRunning(*_, id: []const u8): void ! DagError {
        const idx_opt = _.id_to_idx.get(id);
        if (idx_opt == null) {
            return DagError.NodeNotFound;
        }
        const idx = idx_opt.?;
        if (_.nodes.items[idx].status != TaskStatus.Pending) {
            return DagError.InvalidStateTransition;
        }
        if (!_.allDepsSucceeded(idx)) {
            return DagError.InvalidStateTransition;
        }
        _.nodes.items[idx].status = TaskStatus.Running;
    }

    fn markSucceeded(*_, id: []const u8): void ! DagError {
        const idx_opt = _.id_to_idx.get(id);
        if (idx_opt == null) {
            return DagError.NodeNotFound;
        }
        const idx = idx_opt.?;
        const st = _.nodes.items[idx].status;
        if (st != TaskStatus.Pending && st != TaskStatus.Running) {
            return DagError.InvalidStateTransition;
        }
        if (!_.allDepsSucceeded(idx)) {
            return DagError.InvalidStateTransition;
        }
        _.nodes.items[idx].status = TaskStatus.Succeeded;
    }

    fn markFailed(*_, id: []const u8): void ! DagError {
        const idx_opt = _.id_to_idx.get(id);
        if (idx_opt == null) {
            return DagError.NodeNotFound;
        }
        const idx = idx_opt.?;
        const st = _.nodes.items[idx].status;
        if (st == TaskStatus.Succeeded || st == TaskStatus.Skipped) {
            return DagError.InvalidStateTransition;
        }
        _.nodes.items[idx].status = TaskStatus.Failed;

        // BFS cascade Skipped to all reachable pending downstream dependents
        let queue = ManagedVec<usize>.init(_.allocator);
        defer queue.deinit();

        queue.push(idx) catch return DagError.OutOfMemory;

        let head: usize = 0;
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;

            const outs = _.nodes.items[u].dependents.items;
            let k: usize = 0;
            while (k < outs.len) : (k += 1) {
                const v = outs[k];
                if (_.nodes.items[v].status == TaskStatus.Pending) {
                    _.nodes.items[v].status = TaskStatus.Skipped;
                    queue.push(v) catch return DagError.OutOfMemory;
                }
            }
        }
    }

    fn isComplete(): bool {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            if (!_.nodes.items[i].status.isTerminal()) {
                return false;
            }
        }
        return true;
    }

    fn reset(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].status = TaskStatus.Pending;
        }
    }
}
