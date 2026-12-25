// @agent/harness — Dynamic Goal & Todo Re-planner, Verified Deliverables Vault &
// Budget-Capped Subagent / Team Fan-out Coordinator
// 100% Pure-CP Zero-FFI Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

const TEAM_FNV_OFFSET: u64 = 14695981039346656037;
const TEAM_FNV_PRIME: u64 = 1099511628211;

pub err SubagentTeamError {
    OutOfMemory,
    EmptyGoalId,
    EmptyObjective,
    EmptyTodoId,
    EmptyTitle,
    DuplicateTodo,
    TodoNotFound,
    InvalidTodoState,
    EmptyDeliverableId,
    EmptyRunId,
    EmptyPathOrUri,
    DuplicateDeliverable,
    DeliverableNotFound,
    ChecksumMismatch,
    EmptyAgentId,
    EmptyRoleName,
    DuplicateAgent,
    AgentNotFound,
    InvalidAgentState,
    MaxDepthExceeded,
    ParentBudgetExceeded,
    BudgetHalted,
}

// ============================================================================
// 1. Internal Hash & Owned String Helpers
// ============================================================================

fn computePayloadFnv64(data: []const u8): u64 {
    let h: u64 = TEAM_FNV_OFFSET;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= data[i] as u64;
        h = h *% TEAM_FNV_PRIME;
    }
    return h;
}

fn dupTeamStr(alloc: std.mem.Allocator, src: []const u8): OwnedStr! {
    return OwnedStr.fromSlice(alloc, src) catch return SubagentTeamError.OutOfMemory;
}

fn replaceTeamStr(dst: *OwnedStr, src: []const u8): void! {
    if (src.len > dst.capacity()) {
        dst.reserve(src.len - dst.length()) catch return SubagentTeamError.OutOfMemory;
    }
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return SubagentTeamError.OutOfMemory;
    }
}

// ============================================================================
// 2. Dynamic Goal & Todo Re-planner (`GoalTracker`)
// ============================================================================

pub enum TodoStatus: u8 {
    Pending = 0,
    InProgress = 1,
    Completed = 2,
    Skipped = 3,
    Superseded = 4,

    pub static fn fromU8(v: u8): TodoStatus? {
        return switch (v) { 0 => .Pending, 1 => .InProgress, 2 => .Completed, 3 => .Skipped, 4 => .Superseded, else => null };
    }

    pub fn isTerminal(): bool {
        return switch (_) { .Completed, .Skipped, .Superseded => true, else => false };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) { .Pending => "pending", .InProgress => "in_progress", .Completed => "completed", .Skipped => "skipped", .Superseded => "superseded" };
    }
}

pub struct TodoItem {
    pub id: []const u8 = "",
    pub title: []const u8 = "",
    pub parent_goal_id: []const u8 = "",
    pub status: TodoStatus = .Pending,
    pub revision: u32 = 1,
    pub note: []const u8 = "",
}

struct StoredTodoItem {
    id: OwnedStr,
    title: OwnedStr,
    parent_goal_id: OwnedStr,
    status: TodoStatus,
    revision: u32,
    note: OwnedStr,

    fn deinit(*_) {
        _.id.deinit(); _.title.deinit(); _.parent_goal_id.deinit(); _.note.deinit();
    }

    fn toView(): TodoItem {
        return TodoItem {
            id: _.id.asSlice(), title: _.title.asSlice(), parent_goal_id: _.parent_goal_id.asSlice(),
            status: _.status, revision: _.revision, note: _.note.asSlice(),
        };
    }
}

pub struct GoalTracker {
    alloc: std.mem.Allocator,
    goal_id: OwnedStr,
    goal_objective: OwnedStr,
    goal_revision: u32 = 0,
    replan_count: u32 = 0,
    todos: ManagedVec<StoredTodoItem>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): GoalTracker {
        return GoalTracker { alloc: alloc, goal_id: OwnedStr.init(alloc), goal_objective: OwnedStr.init(alloc), goal_revision: 0, replan_count: 0, todos: ManagedVec<StoredTodoItem>.init(alloc), active: true };
    }

    ~init() {
        if (_.active) {
            _.goal_id.deinit();
            _.goal_objective.deinit();
            let i: usize = 0;
            while (i < _.todos.items.len) : (i += 1) { _.todos.items[i].deinit(); }
            _.todos.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn currentGoalId(): []const u8 { return _.goal_id.asSlice(); }
    pub fn currentGoalObjective(): []const u8 { return _.goal_objective.asSlice(); }
    pub fn goalRevision(): u32 { return _.goal_revision; }
    pub fn replanCount(): u32 { return _.replan_count; }
    pub fn todoCount(): usize { return _.todos.items.len; }

    pub fn setGoal(*_, goal_id: []const u8, objective: []const u8): void! {
        if (goal_id.len == 0) return SubagentTeamError.EmptyGoalId;
        if (objective.len == 0) return SubagentTeamError.EmptyObjective;
        replaceTeamStr(&_.goal_id, goal_id)?;
        replaceTeamStr(&_.goal_objective, objective)?;
        _.goal_revision += 1;
    }

    fn findTodoIndex(id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.todos.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.todos.items[i].id.asSlice(), id)) return i;
        }
        return null;
    }

    pub fn getTodo(id: []const u8): TodoItem? {
        if (idx := _.findTodoIndex(id)) return _.todos.items[idx].toView();
        return null;
    }

    pub fn getTodoAt(index: usize): TodoItem? {
        if (index >= _.todos.items.len) return null;
        return _.todos.items[index].toView();
    }

    fn insertStoredTodo(*_, insert_idx: usize, id: []const u8, title: []const u8, parent_goal: []const u8, note: []const u8): TodoItem! {
        let owned_id = dupTeamStr(_.alloc, id)?;
        errdefer owned_id.deinit();
        let owned_title = dupTeamStr(_.alloc, title)?;
        errdefer owned_title.deinit();
        let owned_goal = dupTeamStr(_.alloc, parent_goal)?;
        errdefer owned_goal.deinit();
        let owned_note = dupTeamStr(_.alloc, note)?;
        errdefer owned_note.deinit();

        _.todos.insert(insert_idx, StoredTodoItem {
            id: owned_id,
            title: owned_title,
            parent_goal_id: owned_goal,
            status: .Pending,
            revision: 1,
            note: owned_note,
        }) catch return SubagentTeamError.OutOfMemory;
        return _.todos.items[insert_idx].toView();
    }

    pub fn addTodo(*_, id: []const u8, title: []const u8, note: []const u8): TodoItem! {
        if (id.len == 0) return SubagentTeamError.EmptyTodoId;
        if (title.len == 0) return SubagentTeamError.EmptyTitle;
        if (_.findTodoIndex(id) != null) return SubagentTeamError.DuplicateTodo;
        return _.insertStoredTodo(_.todos.items.len, id, title, _.goal_id.asSlice(), note);
    }

    /// Dynamically inserts a new sub-task immediately after `after_id` during execution.
    pub fn insertTodoAfter(*_, after_id: []const u8, id: []const u8, title: []const u8, note: []const u8): TodoItem! {
        if (id.len == 0) return SubagentTeamError.EmptyTodoId;
        if (title.len == 0) return SubagentTeamError.EmptyTitle;
        if (_.findTodoIndex(id) != null) return SubagentTeamError.DuplicateTodo;
        const anchor_idx = _.findTodoIndex(after_id) orelse return SubagentTeamError.TodoNotFound;
        return _.insertStoredTodo(anchor_idx + 1, id, title, _.goal_id.asSlice(), note);
    }

    pub fn startTodo(*_, id: []const u8): TodoItem! {
        const idx = _.findTodoIndex(id) orelse return SubagentTeamError.TodoNotFound;
        let item = &_.todos.items[idx];
        if (item.status != .Pending) return SubagentTeamError.InvalidTodoState;
        item.status = .InProgress;
        item.revision += 1;
        return item.toView();
    }

    pub fn skipTodo(*_, id: []const u8, note: []const u8): TodoItem! {
        const idx = _.findTodoIndex(id) orelse return SubagentTeamError.TodoNotFound;
        let item = &_.todos.items[idx];
        if (item.status.isTerminal()) return SubagentTeamError.InvalidTodoState;
        if (note.len > 0) replaceTeamStr(&item.note, note)?;
        item.status = .Skipped;
        item.revision += 1;
        return item.toView();
    }

    /// Supersedes `old_id` with replacement task `new_id` immediately after it and increments `replan_count`.
    pub fn replanSupersede(*_, old_id: []const u8, new_id: []const u8, new_title: []const u8, reason_note: []const u8): TodoItem! {
        if (new_id.len == 0) return SubagentTeamError.EmptyTodoId;
        if (new_title.len == 0) return SubagentTeamError.EmptyTitle;
        if (_.findTodoIndex(new_id) != null) return SubagentTeamError.DuplicateTodo;
        const old_idx = _.findTodoIndex(old_id) orelse return SubagentTeamError.TodoNotFound;
        if (_.todos.items[old_idx].status == .Completed || _.todos.items[old_idx].status == .Superseded) {
            return SubagentTeamError.InvalidTodoState;
        }
        if (reason_note.len > 0) replaceTeamStr(&_.todos.items[old_idx].note, reason_note)?;
        const parent_goal = _.todos.items[old_idx].parent_goal_id.asSlice();
        const created = _.insertStoredTodo(old_idx + 1, new_id, new_title, parent_goal, reason_note)?;
        _.todos.items[old_idx].status = .Superseded;
        _.todos.items[old_idx].revision += 1;
        _.replan_count += 1;
        return created;
    }

    pub fn completeTodo(*_, id: []const u8, note: []const u8): TodoItem! {
        const idx = _.findTodoIndex(id) orelse return SubagentTeamError.TodoNotFound;
        let item = &_.todos.items[idx];
        if (item.status == .Superseded) return SubagentTeamError.InvalidTodoState;
        if (note.len > 0) replaceTeamStr(&item.note, note)?;
        item.status = .Completed;
        item.revision += 1;
        return item.toView();
    }

    /// Returns completion ratio in permille (`0..=1000`) over non-superseded tasks.
    pub fn completionRatioPermille(): u32 {
        let active_total: u64 = 0;
        let completed: u64 = 0;
        let i: usize = 0;
        while (i < _.todos.items.len) : (i += 1) {
            const st = _.todos.items[i].status;
            if (st != .Superseded) {
                active_total += 1;
                if (st == .Completed) completed += 1;
            }
        }
        if (active_total == 0) return 0;
        return ((completed * 1000) / active_total) as u32;
    }
}

// ============================================================================
// 3. Verified Deliverables Registry (`DeliverableVault`)
// ============================================================================

pub struct DeliverableItem {
    pub id: []const u8 = "",
    pub run_id: []const u8 = "",
    pub path_or_uri: []const u8 = "",
    pub mime_type: []const u8 = "",
    pub byte_len: u64 = 0,
    pub checksum_fnv64: u64 = 0,
    pub verified: bool = false,
    pub created_at_ms: i64 = 0,
}

struct StoredDeliverable {
    id: OwnedStr,
    run_id: OwnedStr,
    path_or_uri: OwnedStr,
    mime_type: OwnedStr,
    byte_len: u64,
    checksum_fnv64: u64,
    verified: bool,
    created_at_ms: i64,

    fn deinit(*_) {
        _.id.deinit(); _.run_id.deinit(); _.path_or_uri.deinit(); _.mime_type.deinit();
    }

    fn toView(): DeliverableItem {
        return DeliverableItem {
            id: _.id.asSlice(), run_id: _.run_id.asSlice(), path_or_uri: _.path_or_uri.asSlice(),
            mime_type: _.mime_type.asSlice(), byte_len: _.byte_len, checksum_fnv64: _.checksum_fnv64,
            verified: _.verified, created_at_ms: _.created_at_ms,
        };
    }
}

pub struct DeliverableVault {
    alloc: std.mem.Allocator,
    items: ManagedVec<StoredDeliverable>,
    index: ManagedStringMap<usize>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): DeliverableVault {
        return DeliverableVault { alloc: alloc, items: ManagedVec<StoredDeliverable>.init(alloc), index: ManagedStringMap<usize>.init(alloc), active: true };
    }

    ~init() {
        if (_.active) {
            _.index.deinit();
            let i: usize = 0;
            while (i < _.items.items.len) : (i += 1) { _.items.items[i].deinit(); }
            _.items.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn totalCount(): usize { return _.items.items.len; }

    pub fn getDeliverable(id: []const u8): DeliverableItem? {
        if (idx := _.index.get(id)) return _.items.items[idx].toView();
        return null;
    }

    /// Registers a deliverable and automatically computes byte length and FNV-1a64 payload checksum.
    pub fn registerDeliverable(
        *_,
        id: []const u8,
        run_id: []const u8,
        path_or_uri: []const u8,
        mime_type: []const u8,
        payload: []const u8,
        now_ms: i64,
    ): DeliverableItem! {
        if (id.len == 0) return SubagentTeamError.EmptyDeliverableId;
        if (run_id.len == 0) return SubagentTeamError.EmptyRunId;
        if (path_or_uri.len == 0) return SubagentTeamError.EmptyPathOrUri;
        if (_.index.contains(id)) return SubagentTeamError.DuplicateDeliverable;

        let owned_id = dupTeamStr(_.alloc, id)?;
        errdefer owned_id.deinit();
        let owned_run = dupTeamStr(_.alloc, run_id)?;
        errdefer owned_run.deinit();
        let owned_path = dupTeamStr(_.alloc, path_or_uri)?;
        errdefer owned_path.deinit();
        let owned_mime = dupTeamStr(_.alloc, mime_type)?;
        errdefer owned_mime.deinit();

        const idx = _.items.items.len;
        _.items.push(StoredDeliverable {
            id: owned_id,
            run_id: owned_run,
            path_or_uri: owned_path,
            mime_type: owned_mime,
            byte_len: payload.len as u64,
            checksum_fnv64: computePayloadFnv64(payload),
            verified: false,
            created_at_ms: now_ms,
        }) catch return SubagentTeamError.OutOfMemory;

        _.index.put(id, idx) catch {
            if (popped := _.items.pop()) {
                let p = popped;
                p.deinit();
            }
            return SubagentTeamError.OutOfMemory;
        };
        return _.items.items[idx].toView();
    }

    /// Verifies `payload` length and FNV-1a64 checksum and marks the deliverable verified on match.
    pub fn verifyDeliverable(*_, id: []const u8, payload: []const u8): DeliverableItem! {
        const idx = _.index.get(id) orelse return SubagentTeamError.DeliverableNotFound;
        let item = &_.items.items[idx];
        if ((payload.len as u64) != item.byte_len || computePayloadFnv64(payload) != item.checksum_fnv64) {
            return SubagentTeamError.ChecksumMismatch;
        }
        item.verified = true;
        return item.toView();
    }

    pub fn countVerifiedForRun(run_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            const item = &_.items.items[i];
            if (item.verified && std.mem.eql(u8, item.run_id.asSlice(), run_id)) count += 1;
        }
        return count;
    }

    pub fn countForRun(run_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].run_id.asSlice(), run_id)) count += 1;
        }
        return count;
    }
}

// ============================================================================
// 4. Budget-Capped Subagent / Team Fan-out Coordinator (`SubagentTeamHub`)
// ============================================================================

pub enum SubagentStatus: u8 {
    Spawned = 0,
    Running = 1,
    Completed = 2,
    Failed = 3,
    BudgetHalted = 4,
    Cancelled = 5,

    pub static fn fromU8(v: u8): SubagentStatus? {
        return switch (v) { 0 => .Spawned, 1 => .Running, 2 => .Completed, 3 => .Failed, 4 => .BudgetHalted, 5 => .Cancelled, else => null };
    }

    pub fn isActive(): bool {
        return switch (_) { .Spawned, .Running => true, else => false };
    }

    pub fn isTerminal(): bool { return !_.isActive(); }

    pub fn asLabel(): []const u8 {
        return switch (_) { .Spawned => "spawned", .Running => "running", .Completed => "completed", .Failed => "failed", .BudgetHalted => "budget_halted", .Cancelled => "cancelled" };
    }
}

pub struct SubagentBudgetCap {
    pub max_steps: u64 = 0,
    pub max_tokens: u64 = 0,
    pub max_cost_micros: u64 = 0,
    pub max_depth: u32 = 3,

    pub fn isExceeded(steps: u64, tokens: u64, cost_micros: u64): bool {
        if (_.max_steps > 0 && steps > _.max_steps) return true;
        if (_.max_tokens > 0 && tokens > _.max_tokens) return true;
        if (_.max_cost_micros > 0 && cost_micros > _.max_cost_micros) return true;
        return false;
    }

    pub fn fitsWithin(parent_remaining: SubagentBudgetCap): bool {
        if (parent_remaining.max_steps > 0 && (_.max_steps == 0 || _.max_steps > parent_remaining.max_steps)) return false;
        if (parent_remaining.max_tokens > 0 && (_.max_tokens == 0 || _.max_tokens > parent_remaining.max_tokens)) return false;
        if (parent_remaining.max_cost_micros > 0 && (_.max_cost_micros == 0 || _.max_cost_micros > parent_remaining.max_cost_micros)) return false;
        return true;
    }
}

pub struct SubagentUsageRollup {
    pub total_children: usize = 0,
    pub active_children: usize = 0,
    pub halted_children: usize = 0,
    pub steps_used: u64 = 0,
    pub tokens_used: u64 = 0,
    pub cost_micros: u64 = 0,
}

pub struct SubagentTask {
    pub agent_id: []const u8 = "",
    pub parent_run_id: []const u8 = "",
    pub role_name: []const u8 = "",
    pub depth: u32 = 1,
    pub budget_cap: SubagentBudgetCap = SubagentBudgetCap {},
    pub steps_used: u64 = 0,
    pub tokens_used: u64 = 0,
    pub cost_micros: u64 = 0,
    pub status: SubagentStatus = .Spawned,
    pub summary: []const u8 = "",
}

struct StoredSubagentTask {
    agent_id: OwnedStr,
    parent_run_id: OwnedStr,
    role_name: OwnedStr,
    depth: u32,
    budget_cap: SubagentBudgetCap,
    steps_used: u64,
    tokens_used: u64,
    cost_micros: u64,
    status: SubagentStatus,
    summary: OwnedStr,

    fn deinit(*_) {
        _.agent_id.deinit(); _.parent_run_id.deinit(); _.role_name.deinit(); _.summary.deinit();
    }

    fn toView(): SubagentTask {
        return SubagentTask {
            agent_id: _.agent_id.asSlice(), parent_run_id: _.parent_run_id.asSlice(), role_name: _.role_name.asSlice(),
            depth: _.depth, budget_cap: _.budget_cap, steps_used: _.steps_used,
            tokens_used: _.tokens_used, cost_micros: _.cost_micros, status: _.status, summary: _.summary.asSlice(),
        };
    }
}

pub struct SubagentTeamHub {
    alloc: std.mem.Allocator,
    tasks: ManagedVec<StoredSubagentTask>,
    task_index: ManagedStringMap<usize>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SubagentTeamHub {
        return SubagentTeamHub { alloc: alloc, tasks: ManagedVec<StoredSubagentTask>.init(alloc), task_index: ManagedStringMap<usize>.init(alloc), active: true };
    }

    ~init() {
        if (_.active) {
            _.task_index.deinit();
            let i: usize = 0;
            while (i < _.tasks.items.len) : (i += 1) { _.tasks.items[i].deinit(); }
            _.tasks.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn totalCount(): usize { return _.tasks.items.len; }

    pub fn getChild(agent_id: []const u8): SubagentTask? {
        if (idx := _.task_index.get(agent_id)) return _.tasks.items[idx].toView();
        return null;
    }

    /// Spawns a budget-capped child subagent after enforcing `depth <= max_depth` and parent remaining budget.
    pub fn spawnChild(
        *_,
        agent_id: []const u8,
        parent_run_id: []const u8,
        role_name: []const u8,
        depth: u32,
        budget_cap: SubagentBudgetCap,
        parent_remaining: SubagentBudgetCap,
    ): SubagentTask! {
        if (agent_id.len == 0) return SubagentTeamError.EmptyAgentId;
        if (parent_run_id.len == 0) return SubagentTeamError.EmptyRunId;
        if (role_name.len == 0) return SubagentTeamError.EmptyRoleName;
        if (_.task_index.contains(agent_id)) return SubagentTeamError.DuplicateAgent;

        const effective_max_depth: u32 = if (budget_cap.max_depth == 0 || budget_cap.max_depth > parent_remaining.max_depth)
            parent_remaining.max_depth
        else
            budget_cap.max_depth;

        if (depth == 0 || effective_max_depth == 0 || depth > effective_max_depth) return SubagentTeamError.MaxDepthExceeded;
        if (!budget_cap.fitsWithin(parent_remaining)) return SubagentTeamError.ParentBudgetExceeded;

        const effective_cap = SubagentBudgetCap {
            max_steps: budget_cap.max_steps,
            max_tokens: budget_cap.max_tokens,
            max_cost_micros: budget_cap.max_cost_micros,
            max_depth: effective_max_depth,
        };

        let owned_agent = dupTeamStr(_.alloc, agent_id)?;
        errdefer owned_agent.deinit();
        let owned_parent = dupTeamStr(_.alloc, parent_run_id)?;
        errdefer owned_parent.deinit();
        let owned_role = dupTeamStr(_.alloc, role_name)?;
        errdefer owned_role.deinit();
        let owned_summary = OwnedStr.init(_.alloc);
        errdefer owned_summary.deinit();

        const idx = _.tasks.items.len;
        _.tasks.push(StoredSubagentTask {
            agent_id: owned_agent,
            parent_run_id: owned_parent,
            role_name: owned_role,
            depth: depth,
            budget_cap: effective_cap,
            steps_used: 0,
            tokens_used: 0,
            cost_micros: 0,
            status: .Spawned,
            summary: owned_summary,
        }) catch return SubagentTeamError.OutOfMemory;

        _.task_index.put(agent_id, idx) catch {
            if (popped := _.tasks.pop()) {
                let p = popped;
                p.deinit();
            }
            return SubagentTeamError.OutOfMemory;
        };
        return _.tasks.items[idx].toView();
    }

    pub fn markRunning(*_, agent_id: []const u8): SubagentTask! {
        const idx = _.task_index.get(agent_id) orelse return SubagentTeamError.AgentNotFound;
        let task = &_.tasks.items[idx];
        if (task.status != .Spawned) return SubagentTeamError.InvalidAgentState;
        task.status = .Running;
        return task.toView();
    }

    /// Accumulates usage for a child; automatically sets `BudgetHalted` when any cap dimension is exceeded.
    pub fn reportUsage(*_, agent_id: []const u8, delta_steps: u64, delta_tokens: u64, delta_cost_micros: u64): SubagentTask! {
        const idx = _.task_index.get(agent_id) orelse return SubagentTeamError.AgentNotFound;
        let task = &_.tasks.items[idx];
        if (task.status == .BudgetHalted) return SubagentTeamError.BudgetHalted;
        if (task.status.isTerminal()) return SubagentTeamError.InvalidAgentState;
        if (task.status == .Spawned) task.status = .Running;

        task.steps_used = task.steps_used +| delta_steps;
        task.tokens_used = task.tokens_used +| delta_tokens;
        task.cost_micros = task.cost_micros +| delta_cost_micros;

        if (task.budget_cap.isExceeded(task.steps_used, task.tokens_used, task.cost_micros)) {
            task.status = .BudgetHalted;
            replaceTeamStr(&task.summary, "budget cap exceeded")?;
        }
        return task.toView();
    }

    fn finishChild(*_, agent_id: []const u8, next_status: SubagentStatus, summary: []const u8): SubagentTask! {
        const idx = _.task_index.get(agent_id) orelse return SubagentTeamError.AgentNotFound;
        let task = &_.tasks.items[idx];
        if (task.status.isTerminal()) return SubagentTeamError.InvalidAgentState;
        replaceTeamStr(&task.summary, summary)?;
        task.status = next_status;
        return task.toView();
    }

    pub fn completeChild(*_, agent_id: []const u8, summary: []const u8): SubagentTask! {
        return _.finishChild(agent_id, .Completed, summary);
    }

    pub fn failChild(*_, agent_id: []const u8, reason: []const u8): SubagentTask! {
        return _.finishChild(agent_id, .Failed, reason);
    }

    pub fn cancelChild(*_, agent_id: []const u8, reason: []const u8): SubagentTask! {
        return _.finishChild(agent_id, .Cancelled, reason);
    }

    /// Rolls up cumulative step/token/cost usage across all children of `parent_run_id`.
    pub fn rollupUsageForParent(parent_run_id: []const u8): SubagentUsageRollup {
        let rollup = SubagentUsageRollup {};
        let i: usize = 0;
        while (i < _.tasks.items.len) : (i += 1) {
            const task = &_.tasks.items[i];
            if (std.mem.eql(u8, task.parent_run_id.asSlice(), parent_run_id)) {
                rollup.total_children += 1;
                if (task.status.isActive()) rollup.active_children += 1;
                if (task.status == .BudgetHalted) rollup.halted_children += 1;
                rollup.steps_used = rollup.steps_used +| task.steps_used;
                rollup.tokens_used = rollup.tokens_used +| task.tokens_used;
                rollup.cost_micros = rollup.cost_micros +| task.cost_micros;
            }
        }
        return rollup;
    }

    pub fn activeCountForParent(parent_run_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.tasks.items.len) : (i += 1) {
            const task = &_.tasks.items[i];
            if (task.status.isActive() && std.mem.eql(u8, task.parent_run_id.asSlice(), parent_run_id)) count += 1;
        }
        return count;
    }
}
