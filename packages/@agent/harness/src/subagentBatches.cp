// Origin: Absorbed from DeerFlow 2.0 subagents/{batch_lease,batch_dependencies,batch_acceptance,provider_failures}.py & subagent_batches/continuation.py (MIT, bytedance/deer-flow)
//
// @agent/harness — Durable Multi-Subagent Batch Robustness Subsystems:
//   1. Batch Lease & Timeout Renewal (`BatchLease`, `BatchLeaseRenewalResult`, `BatchLeaseManager`)
//   2. Subtask DAG Dependency Scheduling & Capacity Gate (`BatchDepStatus`, `BatchTaskNode`, `BatchDagScheduler`)
//   3. Model Provider Failure Classification (`ProviderFailureKind`, `ProviderFailureInfo`, `classifyProviderFailure`)
//   4. Conservative Partial-Failure Recovery / Continuation (`ContinuationAction`, `ContinuationPolicy`, `ContinuationDecision`, `BatchContinuationPlanner`)
//   5. Batch Acceptance Checker (`AcceptanceVerdict`, `AcceptanceCriteria`, `AcceptanceItemResult`, `BatchAcceptanceReport`, `evaluateBatchAcceptance`)
//
// 100% Pure Safe CP, Zero-FFI, Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

pub const DEFAULT_MIN_HEARTBEAT_MS: i64 = 1000;
pub const MAX_ACCEPTANCE_RATIO_BPS: u32 = 10000;
pub const MAX_JSON_ACCEPTANCE_BYTES: usize = 50000;

pub err SubagentBatchError {
    OutOfMemory,
    EmptyItemId,
    EmptyOwner,
    EmptyToken,
    InvalidTtl,
    InvalidConcurrency,
    LeaseNotFound,
    LeaseConflict,
    LeaseOwnerMismatch,
    LeaseTokenMismatch,
    LeaseExpired,
    LeaseCancelled,
    DuplicateTaskKey,
    TaskNotFound,
    SelfDependency,
    MissingDependency,
    CycleDetected,
    InvalidTaskState,
    CapacityExceeded,
    InvalidAcceptanceRatio,
    InvalidBatchState,
}

// ============================================================================
// 0. Internal RAII String & ASCII Helpers (Zero-Unsafe)
// ============================================================================

fn dupBatchStr(alloc: std.mem.Allocator, src: []const u8): OwnedStr! {
    return OwnedStr.fromSlice(alloc, src) catch return SubagentBatchError.OutOfMemory;
}

fn replaceBatchStr(dst: *OwnedStr, src: []const u8): void! {
    if (src.len > dst.capacity()) {
        dst.reserve(src.len - dst.length()) catch return SubagentBatchError.OutOfMemory;
    }
    dst.clearRetainingCapacity();
    if (src.len > 0) dst.appendSlice(src) catch return SubagentBatchError.OutOfMemory;
}

fn asciiLower(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }
fn isAsciiSpace(c: u8): bool { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn eqlAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

fn containsAsciiIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) : (j += 1) {
            if (asciiLower(haystack[i + j]) != asciiLower(needle[j])) { matched = false; break; }
        }
        if (matched) return true;
    }
    return false;
}

pub struct BatchStringList {
    alloc: std.mem.Allocator,
    entries: ManagedVec<OwnedStr>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): BatchStringList {
        return BatchStringList { alloc: alloc, entries: ManagedVec<OwnedStr>.init(alloc), active: true };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) { _.entries.items[i].deinit(); }
            _.entries.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }
    pub fn get(index: usize): ([]const u8)? { return if (index < _.entries.items.len) _.entries.items[index].asSlice() else null; }

    pub fn contains(target: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].asSlice(), target)) return true;
        }
        return false;
    }

    pub fn pushCopy(*_, value: []const u8): void! {
        let owned = dupBatchStr(_.alloc, value)?;
        errdefer owned.deinit();
        _.entries.push(owned) catch return SubagentBatchError.OutOfMemory;
    }

    pub fn pushUniqueCopy(*_, value: []const u8): bool! {
        if (_.contains(value)) return false;
        _.pushCopy(value)?;
        return true;
    }

    pub fn pushFormatted(*_, prefix: []const u8, detail: []const u8): void! {
        let owned = OwnedStr.init(_.alloc);
        errdefer owned.deinit();
        owned.appendSlice(prefix) catch return SubagentBatchError.OutOfMemory;
        owned.appendSlice(detail) catch return SubagentBatchError.OutOfMemory;
        _.entries.push(owned) catch return SubagentBatchError.OutOfMemory;
    }
}

// ============================================================================
// 1. Batch Lease & Timeout Renewal (`BatchLease`, `BatchLeaseManager`)
// ============================================================================

pub struct BatchLease {
    pub item_id: []const u8 = "",
    pub owner: []const u8 = "",
    pub token: []const u8 = "",
    pub generation: u64 = 1,
    pub acquired_at_ms: i64 = 0,
    pub renewed_at_ms: i64 = 0,
    pub expires_at_ms: i64 = 0,
    pub ttl_ms: i64 = 0,
    pub valid: bool = true,
    pub cancel_requested: bool = false,

    pub fn isExpired(now_ms: i64): bool { return !_.valid || _.cancel_requested || now_ms >= _.expires_at_ms; }
    pub fn remainingMs(now_ms: i64): i64 { return if (_.isExpired(now_ms)) 0 else (_.expires_at_ms - now_ms); }
    pub fn heartbeatIntervalMs(): i64 {
        const third = @divTrunc(_.ttl_ms, 3);
        return if (third > DEFAULT_MIN_HEARTBEAT_MS) third else DEFAULT_MIN_HEARTBEAT_MS;
    }
}

pub struct BatchLeaseRenewalResult {
    pub valid: bool = false,
    pub cancel_requested: bool = false,
    pub generation: u64 = 0,
    pub expires_at_ms: i64 = 0,
}

struct StoredBatchLease {
    item_id: OwnedStr,
    owner: OwnedStr,
    token: OwnedStr,
    generation: u64,
    acquired_at_ms: i64,
    renewed_at_ms: i64,
    expires_at_ms: i64,
    ttl_ms: i64,
    valid: bool,
    cancel_requested: bool,

    fn deinit(*_) { _.item_id.deinit(); _.owner.deinit(); _.token.deinit(); }
    fn isLiveAt(now_ms: i64): bool { return _.valid && !_.cancel_requested && now_ms < _.expires_at_ms; }
    fn toView(): BatchLease {
        return BatchLease {
            item_id: _.item_id.asSlice(), owner: _.owner.asSlice(), token: _.token.asSlice(),
            generation: _.generation, acquired_at_ms: _.acquired_at_ms, renewed_at_ms: _.renewed_at_ms,
            expires_at_ms: _.expires_at_ms, ttl_ms: _.ttl_ms, valid: _.valid, cancel_requested: _.cancel_requested,
        };
    }
}

pub struct BatchLeaseManager {
    alloc: std.mem.Allocator,
    leases: ManagedVec<StoredBatchLease>,
    lease_index: ManagedStringMap<usize>,
    next_generation: u64 = 1,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): BatchLeaseManager {
        return BatchLeaseManager {
            alloc: alloc, leases: ManagedVec<StoredBatchLease>.init(alloc),
            lease_index: ManagedStringMap<usize>.init(alloc), next_generation: 1, active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.lease_index.deinit();
            let i: usize = 0;
            while (i < _.leases.items.len) : (i += 1) { _.leases.items[i].deinit(); }
            _.leases.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    fn resetEntryForOwner(*_, idx: usize, owner: []const u8, token: []const u8, ttl_ms: i64, now_ms: i64): BatchLease! {
        let entry = &_.leases.items[idx];
        replaceBatchStr(&entry.owner, owner)?;
        replaceBatchStr(&entry.token, token)?;
        const gen = _.next_generation;
        _.next_generation += 1;
        entry.generation = gen;
        entry.acquired_at_ms = now_ms;
        entry.renewed_at_ms = now_ms;
        entry.ttl_ms = ttl_ms;
        entry.expires_at_ms = now_ms + ttl_ms;
        entry.valid = true;
        entry.cancel_requested = false;
        return entry.toView();
    }

    pub fn acquire(*_, item_id: []const u8, owner: []const u8, token: []const u8, ttl_ms: i64, now_ms: i64): BatchLease! {
        if (item_id.len == 0) return SubagentBatchError.EmptyItemId;
        if (owner.len == 0) return SubagentBatchError.EmptyOwner;
        if (token.len == 0) return SubagentBatchError.EmptyToken;
        if (ttl_ms <= 0) return SubagentBatchError.InvalidTtl;

        if (idx := _.lease_index.get(item_id)) {
            let entry = &_.leases.items[idx];
            if (entry.isLiveAt(now_ms)) {
                if (std.mem.eql(u8, entry.owner.asSlice(), owner) && std.mem.eql(u8, entry.token.asSlice(), token)) {
                    entry.renewed_at_ms = now_ms;
                    entry.ttl_ms = ttl_ms;
                    entry.expires_at_ms = now_ms + ttl_ms;
                    return entry.toView();
                }
                return SubagentBatchError.LeaseConflict;
            }
            return _.resetEntryForOwner(idx, owner, token, ttl_ms, now_ms);
        }

        let owned_item = dupBatchStr(_.alloc, item_id)?;
        errdefer owned_item.deinit();
        let owned_owner = dupBatchStr(_.alloc, owner)?;
        errdefer owned_owner.deinit();
        let owned_token = dupBatchStr(_.alloc, token)?;
        errdefer owned_token.deinit();

        const gen = _.next_generation;
        const new_idx = _.leases.items.len;
        _.leases.push(StoredBatchLease {
            item_id: owned_item, owner: owned_owner, token: owned_token, generation: gen,
            acquired_at_ms: now_ms, renewed_at_ms: now_ms, expires_at_ms: now_ms + ttl_ms,
            ttl_ms: ttl_ms, valid: true, cancel_requested: false,
        }) catch return SubagentBatchError.OutOfMemory;

        _.lease_index.put(item_id, new_idx) catch {
            if (popped := _.leases.pop()) { let mp = popped; mp.deinit(); }
            return SubagentBatchError.OutOfMemory;
        };
        _.next_generation += 1;
        return _.leases.items[new_idx].toView();
    }

    pub fn renew(*_, item_id: []const u8, owner: []const u8, token: []const u8, ttl_ms: i64, now_ms: i64): BatchLeaseRenewalResult {
        const idx = _.lease_index.get(item_id) orelse return BatchLeaseRenewalResult {};
        let entry = &_.leases.items[idx];
        if (entry.cancel_requested) {
            entry.valid = false;
            return BatchLeaseRenewalResult { valid: false, cancel_requested: true, generation: entry.generation, expires_at_ms: entry.expires_at_ms };
        }
        if (!entry.valid || now_ms >= entry.expires_at_ms) {
            entry.valid = false;
            return BatchLeaseRenewalResult { valid: false, cancel_requested: false, generation: entry.generation, expires_at_ms: entry.expires_at_ms };
        }
        if (!std.mem.eql(u8, entry.owner.asSlice(), owner) || !std.mem.eql(u8, entry.token.asSlice(), token)) {
            return BatchLeaseRenewalResult { valid: false, cancel_requested: false, generation: entry.generation, expires_at_ms: entry.expires_at_ms };
        }
        const effective_ttl = if (ttl_ms > 0) ttl_ms else entry.ttl_ms;
        entry.renewed_at_ms = now_ms;
        entry.ttl_ms = effective_ttl;
        entry.expires_at_ms = now_ms + effective_ttl;
        return BatchLeaseRenewalResult { valid: true, cancel_requested: false, generation: entry.generation, expires_at_ms: entry.expires_at_ms };
    }

    pub fn takeoverStale(*_, item_id: []const u8, new_owner: []const u8, new_token: []const u8, ttl_ms: i64, now_ms: i64): BatchLease! {
        if (item_id.len == 0) return SubagentBatchError.EmptyItemId;
        if (new_owner.len == 0) return SubagentBatchError.EmptyOwner;
        if (new_token.len == 0) return SubagentBatchError.EmptyToken;
        if (ttl_ms <= 0) return SubagentBatchError.InvalidTtl;
        const idx = _.lease_index.get(item_id) orelse return SubagentBatchError.LeaseNotFound;
        if (_.leases.items[idx].isLiveAt(now_ms)) return SubagentBatchError.LeaseConflict;
        return _.resetEntryForOwner(idx, new_owner, new_token, ttl_ms, now_ms);
    }

    pub fn requestCancel(*_, item_id: []const u8): bool {
        const idx = _.lease_index.get(item_id) orelse return false;
        _.leases.items[idx].cancel_requested = true;
        _.leases.items[idx].valid = false;
        return true;
    }

    pub fn release(*_, item_id: []const u8, owner: []const u8, token: []const u8): bool {
        const idx = _.lease_index.get(item_id) orelse return false;
        let entry = &_.leases.items[idx];
        if (!entry.valid) return false;
        if (!std.mem.eql(u8, entry.owner.asSlice(), owner) || !std.mem.eql(u8, entry.token.asSlice(), token)) return false;
        entry.valid = false;
        return true;
    }

    pub fn isExpired(item_id: []const u8, now_ms: i64): bool {
        const idx = _.lease_index.get(item_id) orelse return true;
        return !_.leases.items[idx].isLiveAt(now_ms);
    }

    pub fn getLease(item_id: []const u8): BatchLease? {
        const idx = _.lease_index.get(item_id) orelse return null;
        return _.leases.items[idx].toView();
    }

    pub fn activeLeaseCount(now_ms: i64): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.leases.items.len) : (i += 1) { if (_.leases.items[i].isLiveAt(now_ms)) count += 1; }
        return count;
    }

    pub fn expiredLeaseCount(now_ms: i64): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.leases.items.len) : (i += 1) { if (!_.leases.items[i].isLiveAt(now_ms)) count += 1; }
        return count;
    }

    pub fn totalLeaseCount(): usize { return _.leases.items.len; }

    pub fn purgeExpired(*_, now_ms: i64): usize {
        let purged: usize = 0;
        let i: usize = 0;
        while (i < _.leases.items.len) : (i += 1) {
            if (_.leases.items[i].valid && now_ms >= _.leases.items[i].expires_at_ms) {
                _.leases.items[i].valid = false;
                purged += 1;
            }
        }
        return purged;
    }
}

// ============================================================================
// 2. Subtask DAG Dependency Scheduling & Capacity Gate (`BatchDagScheduler`)
// ============================================================================

pub enum BatchDepStatus: u8 {
    Pending = 0,
    Running = 1,
    Succeeded = 2,
    Failed = 3,
    Cancelled = 4,
    Blocked = 5,
    OutcomeUnknown = 6,

    pub static fn fromU8(v: u8): BatchDepStatus? {
        return switch (v) { 0 => .Pending, 1 => .Running, 2 => .Succeeded, 3 => .Failed, 4 => .Cancelled, 5 => .Blocked, 6 => .OutcomeUnknown, else => null };
    }

    pub fn isTerminal(): bool {
        return switch (_) { .Succeeded, .Failed, .Cancelled, .Blocked, .OutcomeUnknown => true, else => false };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) { .Pending => "pending", .Running => "running", .Succeeded => "succeeded", .Failed => "failed", .Cancelled => "cancelled", .Blocked => "blocked", .OutcomeUnknown => "outcome_unknown" };
    }
}

pub struct BatchTaskNode {
    pub key: []const u8 = "",
    pub prompt: []const u8 = "",
    pub status: BatchDepStatus = .Pending,
    pub attempt: u32 = 0,
    pub max_attempts: u32 = 1,
    pub critical: bool = false,
    pub dispatch_started: bool = false,
    pub dep_count: usize = 0,
    pub error_text: []const u8 = "",
    pub result_text: []const u8 = "",
}

struct StoredBatchTaskNode {
    key: OwnedStr,
    prompt: OwnedStr,
    deps: BatchStringList,
    status: BatchDepStatus,
    attempt: u32,
    max_attempts: u32,
    critical: bool,
    dispatch_started: bool,
    error_text: OwnedStr,
    result_text: OwnedStr,

    fn deinit(*_) { _.key.deinit(); _.prompt.deinit(); _.deps.deinit(); _.error_text.deinit(); _.result_text.deinit(); }

    fn toView(): BatchTaskNode {
        return BatchTaskNode {
            key: _.key.asSlice(), prompt: _.prompt.asSlice(), status: _.status, attempt: _.attempt,
            max_attempts: _.max_attempts, critical: _.critical, dispatch_started: _.dispatch_started,
            dep_count: _.deps.len(), error_text: _.error_text.asSlice(), result_text: _.result_text.asSlice(),
        };
    }
}

pub struct BatchDagScheduler {
    alloc: std.mem.Allocator,
    max_concurrency: usize,
    nodes: ManagedVec<StoredBatchTaskNode>,
    node_index: ManagedStringMap<usize>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, max_concurrency: usize): BatchDagScheduler! {
        if (max_concurrency == 0) return SubagentBatchError.InvalidConcurrency;
        return BatchDagScheduler {
            alloc: alloc, max_concurrency: max_concurrency,
            nodes: ManagedVec<StoredBatchTaskNode>.init(alloc), node_index: ManagedStringMap<usize>.init(alloc), active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.node_index.deinit();
            let i: usize = 0;
            while (i < _.nodes.items.len) : (i += 1) { _.nodes.items[i].deinit(); }
            _.nodes.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn maxConcurrency(): usize { return _.max_concurrency; }
    pub fn taskCount(): usize { return _.nodes.items.len; }
    pub fn runningCount(): usize { return _.countByStatus(.Running); }

    pub fn setMaxConcurrency(*_, max_concurrency: usize): void! {
        if (max_concurrency == 0) return SubagentBatchError.InvalidConcurrency;
        _.max_concurrency = max_concurrency;
    }

    pub fn countByStatus(status: BatchDepStatus): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) { if (_.nodes.items[i].status == status) count += 1; }
        return count;
    }

    pub fn getTask(key: []const u8): BatchTaskNode? {
        const idx = _.node_index.get(key) orelse return null;
        return _.nodes.items[idx].toView();
    }

    pub fn addTask(*_, key: []const u8, prompt: []const u8, depends_on: []const []const u8, max_attempts: u32, critical: bool): void! {
        if (key.len == 0) return SubagentBatchError.EmptyItemId;
        if (_.node_index.contains(key)) return SubagentBatchError.DuplicateTaskKey;

        let owned_key = dupBatchStr(_.alloc, key)?;
        errdefer owned_key.deinit();
        let owned_prompt = dupBatchStr(_.alloc, prompt)?;
        errdefer owned_prompt.deinit();
        let dep_list = BatchStringList.init(_.alloc);
        errdefer dep_list.deinit();
        let owned_err = OwnedStr.init(_.alloc);
        errdefer owned_err.deinit();
        let owned_res = OwnedStr.init(_.alloc);
        errdefer owned_res.deinit();

        let d: usize = 0;
        while (d < depends_on.len) : (d += 1) {
            const dep_key = depends_on[d];
            if (dep_key.len == 0) return SubagentBatchError.MissingDependency;
            if (std.mem.eql(u8, dep_key, key)) return SubagentBatchError.SelfDependency;
            * = dep_list.pushUniqueCopy(dep_key)?;
        }

        const new_idx = _.nodes.items.len;
        _.nodes.push(StoredBatchTaskNode {
            key: owned_key, prompt: owned_prompt, deps: dep_list, status: .Pending, attempt: 0,
            max_attempts: if (max_attempts > 0) max_attempts else 1, critical: critical,
            dispatch_started: false, error_text: owned_err, result_text: owned_res,
        }) catch return SubagentBatchError.OutOfMemory;

        _.node_index.put(key, new_idx) catch {
            if (popped := _.nodes.pop()) { let mp = popped; mp.deinit(); }
            return SubagentBatchError.OutOfMemory;
        };
    }

    pub fn addDependency(*_, key: []const u8, dep_key: []const u8): void! {
        const idx = _.node_index.get(key) orelse return SubagentBatchError.TaskNotFound;
        if (!_.node_index.contains(dep_key)) return SubagentBatchError.MissingDependency;
        if (std.mem.eql(u8, key, dep_key)) return SubagentBatchError.SelfDependency;
        if (!(_.nodes.items[idx].deps.pushUniqueCopy(dep_key)?)) return;
        _.validateDag() catch |err_val| {
            if (popped := _.nodes.items[idx].deps.entries.pop()) { let mp = popped; mp.deinit(); }
            return err_val;
        };
    }

    pub fn topologicalOrder(alloc: std.mem.Allocator): BatchStringList! {
        const n = _.nodes.items.len;
        let order = BatchStringList.init(alloc);
        errdefer order.deinit();
        if (n == 0) return order;

        let in_degree = ManagedVec<usize>.init(_.alloc);
        defer in_degree.deinit();
        let visited = ManagedVec<u8>.init(_.alloc);
        defer visited.deinit();

        let i: usize = 0;
        while (i < n) : (i += 1) {
            const deps = &_.nodes.items[i].deps;
            let d: usize = 0;
            while (d < deps.len()) : (d += 1) {
                const dep_key = deps.get(d) orelse "";
                if (!_.node_index.contains(dep_key)) return SubagentBatchError.MissingDependency;
                if (std.mem.eql(u8, dep_key, _.nodes.items[i].key.asSlice())) return SubagentBatchError.SelfDependency;
            }
            in_degree.push(deps.len()) catch return SubagentBatchError.OutOfMemory;
            visited.push(0) catch return SubagentBatchError.OutOfMemory;
        }

        let processed: usize = 0;
        while (processed < n) {
            let picked_idx: usize? = null;
            let k: usize = 0;
            while (k < n) : (k += 1) {
                if (visited.items[k] == 0 && in_degree.items[k] == 0) { picked_idx = k; break; }
            }
            const cur = picked_idx orelse return SubagentBatchError.CycleDetected;
            visited.items[cur] = 1;
            const cur_key = _.nodes.items[cur].key.asSlice();
            order.pushCopy(cur_key)?;
            processed += 1;
            let m: usize = 0;
            while (m < n) : (m += 1) {
                if (visited.items[m] == 0 && _.nodes.items[m].deps.contains(cur_key) && in_degree.items[m] > 0) {
                    in_degree.items[m] -= 1;
                }
            }
        }
        return order;
    }

    pub fn validateDag(): void! {
        let order = _.topologicalOrder(_.alloc)?;
        order.deinit();
    }

    fn areDepsSucceeded(node_idx: usize): bool {
        const deps = &_.nodes.items[node_idx].deps;
        let d: usize = 0;
        while (d < deps.len()) : (d += 1) {
            const dep_key = deps.get(d) orelse return false;
            const dep_idx = _.node_index.get(dep_key) orelse return false;
            if (_.nodes.items[dep_idx].status != .Succeeded) return false;
        }
        return true;
    }

    pub fn computeReadySet(alloc: std.mem.Allocator): BatchStringList! {
        _.validateDag()?;
        let ready = BatchStringList.init(alloc);
        errdefer ready.deinit();
        const running = _.runningCount();
        if (running >= _.max_concurrency) return ready;
        const available = _.max_concurrency - running;

        let i: usize = 0;
        while (i < _.nodes.items.len && ready.len() < available) : (i += 1) {
            if (_.nodes.items[i].status == .Pending && _.areDepsSucceeded(i)) {
                ready.pushCopy(_.nodes.items[i].key.asSlice())?;
            }
        }
        return ready;
    }

    pub fn startTask(*_, key: []const u8): void! {
        const idx = _.node_index.get(key) orelse return SubagentBatchError.TaskNotFound;
        if (_.runningCount() >= _.max_concurrency) return SubagentBatchError.CapacityExceeded;
        if (_.nodes.items[idx].status != .Pending || !_.areDepsSucceeded(idx)) return SubagentBatchError.InvalidTaskState;
        _.nodes.items[idx].status = .Running;
        _.nodes.items[idx].attempt += 1;
        _.nodes.items[idx].dispatch_started = true;
    }

    pub fn completeTask(*_, key: []const u8, result_text: []const u8): void! {
        const idx = _.node_index.get(key) orelse return SubagentBatchError.TaskNotFound;
        if (_.nodes.items[idx].status != .Running) return SubagentBatchError.InvalidTaskState;
        replaceBatchStr(&_.nodes.items[idx].result_text, result_text)?;
        replaceBatchStr(&_.nodes.items[idx].error_text, "")?;
        _.nodes.items[idx].status = .Succeeded;
    }

    fn propagateBlockedFrom(*_, root_idx: usize, reason: []const u8): usize! {
        const n = _.nodes.items.len;
        let poisoned = ManagedVec<u8>.init(_.alloc);
        defer poisoned.deinit();
        let i: usize = 0;
        while (i < n) : (i += 1) {
            poisoned.push(if (i == root_idx) 1 else 0) catch return SubagentBatchError.OutOfMemory;
        }
        let blocked_count: usize = 0;
        let changed = true;
        while (changed) {
            changed = false;
            let k: usize = 0;
            while (k < n) : (k += 1) {
                if (poisoned.items[k] != 0) continue;
                const deps = &_.nodes.items[k].deps;
                let dep_poisoned = false;
                let d: usize = 0;
                while (d < deps.len()) : (d += 1) {
                    const dep_key = deps.get(d) orelse continue;
                    if (dep_idx := _.node_index.get(dep_key)) {
                        if (poisoned.items[dep_idx] != 0) { dep_poisoned = true; break; }
                    }
                }
                if (dep_poisoned) {
                    poisoned.items[k] = 1;
                    changed = true;
                    if (_.nodes.items[k].status == .Pending) {
                        _.nodes.items[k].status = .Blocked;
                        replaceBatchStr(&_.nodes.items[k].error_text, reason)?;
                        blocked_count += 1;
                    }
                }
            }
        }
        return blocked_count;
    }

    pub fn failTask(*_, key: []const u8, err_text: []const u8, cascade_dependents: bool): usize! {
        const idx = _.node_index.get(key) orelse return SubagentBatchError.TaskNotFound;
        const st = _.nodes.items[idx].status;
        if (st != .Running && st != .Pending) return SubagentBatchError.InvalidTaskState;
        _.nodes.items[idx].status = .Failed;
        replaceBatchStr(&_.nodes.items[idx].error_text, err_text)?;
        return if (cascade_dependents) _.propagateBlockedFrom(idx, "blocked by upstream task failure") else 0;
    }

    pub fn cancelTask(*_, key: []const u8, reason: []const u8, cascade_dependents: bool): usize! {
        const idx = _.node_index.get(key) orelse return SubagentBatchError.TaskNotFound;
        if (_.nodes.items[idx].status == .Succeeded) return SubagentBatchError.InvalidTaskState;
        _.nodes.items[idx].status = .Cancelled;
        replaceBatchStr(&_.nodes.items[idx].error_text, if (reason.len > 0) reason else "cancelled")?;
        return if (cascade_dependents) _.propagateBlockedFrom(idx, "blocked by upstream task cancellation") else 0;
    }

    pub fn markOutcomeUnknown(*_, key: []const u8, reason: []const u8): void! {
        const idx = _.node_index.get(key) orelse return SubagentBatchError.TaskNotFound;
        if (_.nodes.items[idx].status != .Running) return SubagentBatchError.InvalidTaskState;
        _.nodes.items[idx].status = .OutcomeUnknown;
        replaceBatchStr(&_.nodes.items[idx].error_text, if (reason.len > 0) reason else "dispatched lease expired with unknown outcome")?;
    }

    pub fn requeueForRetry(*_, key: []const u8): bool! {
        const idx = _.node_index.get(key) orelse return SubagentBatchError.TaskNotFound;
        let node = &_.nodes.items[idx];
        if (node.status != .Failed || node.attempt >= node.max_attempts) return false;
        node.status = .Pending;
        node.dispatch_started = false;
        return true;
    }
}

// ============================================================================
// 3. Model Provider Failure Classification (`ProviderFailureKind`)
// ============================================================================

pub enum ProviderFailureKind: u8 {
    RateLimit = 0,
    Auth = 1,
    ContextOverflow = 2,
    Timeout = 3,
    Transient = 4,
    InvalidRequest = 5,
    Unknown = 6,

    pub static fn fromU8(v: u8): ProviderFailureKind? {
        return switch (v) { 0 => .RateLimit, 1 => .Auth, 2 => .ContextOverflow, 3 => .Timeout, 4 => .Transient, 5 => .InvalidRequest, 6 => .Unknown, else => null };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) { .RateLimit => "rate_limit", .Auth => "auth", .ContextOverflow => "context_overflow", .Timeout => "timeout", .Transient => "transient", .InvalidRequest => "invalid_request", .Unknown => "unknown" };
    }

    pub fn isRetryable(): bool { return switch (_) { .RateLimit, .Timeout, .Transient => true, else => false }; }
    pub fn isFatalBatchFailure(): bool { return switch (_) { .Auth, .ContextOverflow => true, else => false }; }
    pub fn isProviderEndpointOutage(): bool { return switch (_) { .Transient, .Timeout => true, else => false }; }

    pub fn suggestedBackoffMs(attempt: u32): u64 {
        const shift_amt: u6 = if (attempt <= 1) 0 else if (attempt >= 6) 5 else ((attempt - 1) as u6);
        const mult: u64 = (@as(u64, 1)) << shift_amt;
        return switch (_) {
            .RateLimit => if (5000 * mult > 60000) 60000 else 5000 * mult,
            .Timeout => if (2000 * mult > 30000) 30000 else 2000 * mult,
            .Transient => if (1500 * mult > 30000) 30000 else 1500 * mult,
            else => 0,
        };
    }
}

pub struct ProviderFailureInfo {
    pub kind: ProviderFailureKind,
    pub status_code: u16,
    pub retryable: bool,
    pub provider_outage: bool,
    pub pauses_batch: bool,
    pub suggested_backoff_ms: u64,
}

/// Exact DeerFlow `PROVIDER_OUTAGE_REASONS` check: `busy`, `transient`, `circuit_open`.
pub fn isProviderOutageReason(error_reason: []const u8): bool {
    const trimmed = trimAscii(error_reason);
    if (trimmed.len == 0) return false;
    return eqlAsciiIgnoreCase(trimmed, "busy") || eqlAsciiIgnoreCase(trimmed, "transient") || eqlAsciiIgnoreCase(trimmed, "circuit_open");
}

/// Exact DeerFlow `_NON_OUTAGE_ERROR_CODES` check (credential/quota/rate errors that must NOT pause whole batch).
pub fn isNonOutageErrorCode(error_code: []const u8): bool {
    const t = trimAscii(error_code);
    if (t.len == 0) return false;
    return eqlAsciiIgnoreCase(t, "authentication_error") || eqlAsciiIgnoreCase(t, "billing_hard_limit_reached") ||
        eqlAsciiIgnoreCase(t, "insufficient_quota") || eqlAsciiIgnoreCase(t, "invalid_api_key") ||
        eqlAsciiIgnoreCase(t, "limit_burst_rate") || eqlAsciiIgnoreCase(t, "permission_denied") ||
        eqlAsciiIgnoreCase(t, "quota_exceeded") || eqlAsciiIgnoreCase(t, "rate_limit_error") ||
        eqlAsciiIgnoreCase(t, "rate_limit_exceeded");
}

pub fn classifyProviderFailure(status_code: u16, err_text: []const u8): ProviderFailureKind {
    if (status_code == 401 || status_code == 403) return .Auth;
    if (status_code == 429) return .RateLimit;

    if (containsAsciiIgnoreCase(err_text, "context_length_exceeded") || containsAsciiIgnoreCase(err_text, "maximum context length") ||
        containsAsciiIgnoreCase(err_text, "context window") || containsAsciiIgnoreCase(err_text, "too many tokens") ||
        containsAsciiIgnoreCase(err_text, "prompt is too long") || containsAsciiIgnoreCase(err_text, "max_tokens_exceeded") ||
        containsAsciiIgnoreCase(err_text, "context_overflow") || containsAsciiIgnoreCase(err_text, "token limit"))
    {
        return .ContextOverflow;
    }

    if (containsAsciiIgnoreCase(err_text, "authentication_error") || containsAsciiIgnoreCase(err_text, "invalid_api_key") ||
        containsAsciiIgnoreCase(err_text, "invalid api key") || containsAsciiIgnoreCase(err_text, "permission_denied") ||
        containsAsciiIgnoreCase(err_text, "unauthorized") || containsAsciiIgnoreCase(err_text, "forbidden") ||
        containsAsciiIgnoreCase(err_text, "billing_hard_limit_reached") || containsAsciiIgnoreCase(err_text, "insufficient_quota") ||
        containsAsciiIgnoreCase(err_text, "quota_exceeded"))
    {
        return .Auth;
    }

    if (containsAsciiIgnoreCase(err_text, "rate_limit_exceeded") || containsAsciiIgnoreCase(err_text, "rate_limit_error") ||
        containsAsciiIgnoreCase(err_text, "rate_limited") || containsAsciiIgnoreCase(err_text, "rate limit") ||
        containsAsciiIgnoreCase(err_text, "limit_burst_rate") || containsAsciiIgnoreCase(err_text, "too many requests"))
    {
        return .RateLimit;
    }

    if (status_code == 500 || status_code == 502 || status_code == 503 || status_code == 504 || status_code == 529) {
        return .Transient;
    }

    if (status_code == 408 || containsAsciiIgnoreCase(err_text, "timed out") ||
        containsAsciiIgnoreCase(err_text, "timeout") || containsAsciiIgnoreCase(err_text, "deadline exceeded"))
    {
        return .Timeout;
    }

    if (containsAsciiIgnoreCase(err_text, "circuit_open") || containsAsciiIgnoreCase(err_text, "transient") ||
        containsAsciiIgnoreCase(err_text, "service unavailable") || containsAsciiIgnoreCase(err_text, "bad gateway") ||
        containsAsciiIgnoreCase(err_text, "overloaded") || containsAsciiIgnoreCase(err_text, "connection reset") ||
        containsAsciiIgnoreCase(err_text, "temporarily unavailable") || eqlAsciiIgnoreCase(trimAscii(err_text), "busy"))
    {
        return .Transient;
    }

    if (status_code == 400 || status_code == 404 || status_code == 422 ||
        containsAsciiIgnoreCase(err_text, "invalid_request") || containsAsciiIgnoreCase(err_text, "bad request") ||
        containsAsciiIgnoreCase(err_text, "malformed") || containsAsciiIgnoreCase(err_text, "unprocessable"))
    {
        return .InvalidRequest;
    }

    return .Unknown;
}

pub fn inspectProviderFailure(status_code: u16, err_text: []const u8, error_reason: []const u8, error_code: []const u8, attempt: u32): ProviderFailureInfo {
    const kind = classifyProviderFailure(status_code, err_text);
    const reason_is_outage = isProviderOutageReason(error_reason);
    const blocked_status = status_code == 401 || status_code == 403 || status_code == 429;
    return ProviderFailureInfo {
        kind: kind,
        status_code: status_code,
        retryable: kind.isRetryable(),
        provider_outage: reason_is_outage || kind.isRetryable(),
        pauses_batch: !blocked_status && !isNonOutageErrorCode(error_code) && (reason_is_outage || kind.isProviderEndpointOutage()),
        suggested_backoff_ms: kind.suggestedBackoffMs(attempt),
    };
}

// ============================================================================
// 4. Conservative Partial-Failure Recovery / Continuation Planner
// ============================================================================

pub enum ContinuationAction: u8 {
    Complete = 0,
    RetryWave = 1,
    PauseForOutage = 2,
    ProceedPartial = 3,
    StopFatal = 4,
    EscalateHuman = 5,

    pub fn asLabel(): []const u8 {
        return switch (_) { .Complete => "complete", .RetryWave => "retry_wave", .PauseForOutage => "pause_for_outage", .ProceedPartial => "proceed_partial", .StopFatal => "stop_fatal", .EscalateHuman => "escalate_human" };
    }

    pub fn isTerminal(): bool {
        return switch (_) { .Complete, .ProceedPartial, .StopFatal, .EscalateHuman => true, else => false };
    }
}

pub struct ContinuationPolicy {
    pub conservative: bool = true,
    pub max_retries_per_task: u32 = 2,
    pub outage_pause_threshold: u32 = 2,
    pub allow_partial_continuation: bool = true,
    pub min_success_ratio_bps: u32 = 5000,
    pub escalate_on_unknown_outcome: bool = true,
    pub suppress_on_source_stop: bool = true,
}

pub struct BatchItemOutcome {
    pub task_id: []const u8,
    pub status: BatchDepStatus,
    pub critical: bool = false,
    pub attempts_used: u32 = 1,
    pub dispatch_started: bool = true,
    pub status_code: u16 = 0,
    pub error_text: []const u8 = "",
    pub artifact_id: []const u8 = "",
}

pub struct ContinuationContext {
    pub source_run_stopped: bool = false,
    pub source_hard_stopped: bool = false,
    pub batch_cancelled: bool = false,
    pub thread_incarnation_match: bool = true,
    pub unanswered_human_input: bool = false,
}

pub struct ContinuationDecision {
    pub action: ContinuationAction = .StopFatal,
    pub total_items: usize = 0,
    pub succeeded_count: usize = 0,
    pub failed_count: usize = 0,
    pub blocked_count: usize = 0,
    pub unknown_count: usize = 0,
    pub provider_outage_count: u32 = 0,
    pub suggested_wait_ms: u64 = 0,
    pub next_wave_retry_ids: BatchStringList,
    pub preserved_artifacts: BatchStringList,
    pub unknown_outcome_ids: BatchStringList,
    pub fatal_task_ids: BatchStringList,
    pub verdict_reason: OwnedStr,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): ContinuationDecision {
        return ContinuationDecision {
            next_wave_retry_ids: BatchStringList.init(alloc), preserved_artifacts: BatchStringList.init(alloc),
            unknown_outcome_ids: BatchStringList.init(alloc), fatal_task_ids: BatchStringList.init(alloc),
            verdict_reason: OwnedStr.init(alloc), active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.next_wave_retry_ids.deinit();
            _.preserved_artifacts.deinit();
            _.unknown_outcome_ids.deinit();
            _.fatal_task_ids.deinit();
            _.verdict_reason.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn reasonText(): []const u8 { return _.verdict_reason.asSlice(); }
}

pub struct BatchContinuationPlanner {
    pub policy: ContinuationPolicy,

    pub static fn init(policy: ContinuationPolicy): BatchContinuationPlanner {
        return BatchContinuationPlanner { policy: policy };
    }

    pub fn plan(alloc: std.mem.Allocator, outcomes: []const BatchItemOutcome, context: ContinuationContext): ContinuationDecision! {
        let decision = ContinuationDecision.init(alloc);
        errdefer decision.deinit();
        decision.total_items = outcomes.len;

        let critical_failed = false;
        let max_wait_ms: u64 = 0;

        let i: usize = 0;
        while (i < outcomes.len) : (i += 1) {
            const item = outcomes[i];
            switch (item.status) {
                .Succeeded => {
                    decision.succeeded_count += 1;
                    decision.preserved_artifacts.pushCopy(if (item.artifact_id.len > 0) item.artifact_id else item.task_id)?;
                },
                .OutcomeUnknown => {
                    decision.unknown_count += 1;
                    decision.unknown_outcome_ids.pushCopy(item.task_id)?;
                    if (item.critical) critical_failed = true;
                    if (!_.policy.conservative && item.attempts_used < _.policy.max_retries_per_task) {
                        decision.next_wave_retry_ids.pushCopy(item.task_id)?;
                    }
                },
                .Blocked, .Cancelled => {
                    decision.blocked_count += 1;
                    if (item.critical) critical_failed = true;
                },
                .Failed => {
                    decision.failed_count += 1;
                    const kind = classifyProviderFailure(item.status_code, item.error_text);
                    if (kind.isFatalBatchFailure()) decision.fatal_task_ids.pushCopy(item.task_id)?;
                    if (kind.isProviderEndpointOutage()) decision.provider_outage_count += 1;
                    if (kind.isRetryable() && item.attempts_used < _.policy.max_retries_per_task) {
                        decision.next_wave_retry_ids.pushCopy(item.task_id)?;
                        const backoff = kind.suggestedBackoffMs(item.attempts_used);
                        if (backoff > max_wait_ms) max_wait_ms = backoff;
                    } else if (item.critical) {
                        critical_failed = true;
                    }
                },
                .Pending, .Running => {},
            }
        }
        decision.suggested_wait_ms = max_wait_ms;

        if (context.batch_cancelled) {
            decision.action = .StopFatal;
            replaceBatchStr(&decision.verdict_reason, "batch cancelled; follow-up continuation suppressed")?;
            return decision;
        }
        if (context.source_hard_stopped || !context.thread_incarnation_match || (_.policy.suppress_on_source_stop && context.source_run_stopped)) {
            decision.action = .StopFatal;
            replaceBatchStr(&decision.verdict_reason, "originating run stopped or thread incarnation mismatched; continuation suppressed")?;
            return decision;
        }
        if (context.unanswered_human_input) {
            decision.action = .EscalateHuman;
            replaceBatchStr(&decision.verdict_reason, "waiting on unanswered human input before continuation")?;
            return decision;
        }
        if (outcomes.len == 0) {
            decision.action = .StopFatal;
            replaceBatchStr(&decision.verdict_reason, "empty batch has no outcomes to continue")?;
            return decision;
        }
        if (!decision.fatal_task_ids.isEmpty()) {
            decision.action = .StopFatal;
            replaceBatchStr(&decision.verdict_reason, "fatal provider failure (auth or context overflow); preserved completed artifacts and stopped batch")?;
            return decision;
        }
        if (decision.succeeded_count == outcomes.len) {
            decision.action = .Complete;
            replaceBatchStr(&decision.verdict_reason, "all batch items succeeded; ready for follow-up continuation")?;
            return decision;
        }
        if (decision.provider_outage_count >= _.policy.outage_pause_threshold && !decision.next_wave_retry_ids.isEmpty()) {
            decision.action = .PauseForOutage;
            replaceBatchStr(&decision.verdict_reason, "shared model-provider outage threshold reached; pause batch and retry after backoff")?;
            return decision;
        }
        if (!decision.next_wave_retry_ids.isEmpty()) {
            decision.action = .RetryWave;
            replaceBatchStr(&decision.verdict_reason, "scheduling next wave for retryable provider failures while preserving completed artifacts")?;
            return decision;
        }
        if (_.policy.conservative && decision.unknown_count > 0 && _.policy.escalate_on_unknown_outcome) {
            decision.action = .EscalateHuman;
            replaceBatchStr(&decision.verdict_reason, "conservative recovery halted: dispatched items have unknown outcome and require operator confirmation")?;
            return decision;
        }
        if (critical_failed) {
            decision.action = .EscalateHuman;
            replaceBatchStr(&decision.verdict_reason, "critical batch item failed without remaining retries; escalating to operator")?;
            return decision;
        }
        const success_ratio_bps = ((decision.succeeded_count * 10000) / outcomes.len) as u32;
        if (_.policy.allow_partial_continuation && decision.succeeded_count > 0 && success_ratio_bps >= _.policy.min_success_ratio_bps) {
            decision.action = .ProceedPartial;
            replaceBatchStr(&decision.verdict_reason, "proceeding with conservative partial continuation; completed artifacts preserved and failures reported")?;
            return decision;
        }
        decision.action = .EscalateHuman;
        replaceBatchStr(&decision.verdict_reason, "batch success ratio below partial continuation threshold; escalating")?;
        return decision;
    }
}

// ============================================================================
// 5. Batch Acceptance Checker (`evaluateBatchAcceptance`)
// ============================================================================

pub enum AcceptanceVerdict: u8 {
    Pass = 0,
    Partial = 1,
    Fail = 2,

    pub fn asLabel(): []const u8 { return switch (_) { .Pass => "pass", .Partial => "partial", .Fail => "fail" }; }
    pub fn isAccepted(): bool { return _ == .Pass; }
}

pub struct AcceptanceCriteria {
    pub min_pass_ratio_bps: u32 = MAX_ACCEPTANCE_RATIO_BPS,
    pub partial_pass_ratio_bps: u32 = 5000,
    pub require_non_empty_artifact: bool = true,
    pub require_valid_json_artifact: bool = false,
    pub required_json_keys: []const []const u8 = &.{},
    pub required_critical_tasks: []const []const u8 = &.{},
    pub allow_partial_on_non_critical_failure: bool = true,
}

pub struct AcceptanceItemResult {
    pub task_id: []const u8,
    pub succeeded: bool = false,
    pub critical: bool = false,
    pub artifact_content: []const u8 = "",
    pub schema_valid: bool = true,
    pub error_text: []const u8 = "",
}

pub struct BatchAcceptanceReport {
    pub verdict: AcceptanceVerdict = .Fail,
    pub total_items: usize = 0,
    pub passed_items: usize = 0,
    pub failed_items: usize = 0,
    pub critical_total: usize = 0,
    pub critical_failed: usize = 0,
    pub artifact_empty_failures: usize = 0,
    pub schema_failures: usize = 0,
    pub pass_ratio_bps: u32 = 0,
    pub rejection_reasons: BatchStringList,
    pub passed_task_ids: BatchStringList,
    pub failed_task_ids: BatchStringList,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): BatchAcceptanceReport {
        return BatchAcceptanceReport {
            rejection_reasons: BatchStringList.init(alloc), passed_task_ids: BatchStringList.init(alloc),
            failed_task_ids: BatchStringList.init(alloc), active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.rejection_reasons.deinit();
            _.passed_task_ids.deinit();
            _.failed_task_ids.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn rejectionCount(): usize { return _.rejection_reasons.len(); }
    pub fn getRejectionReason(index: usize): ([]const u8)? { return _.rejection_reasons.get(index); }
}

// Bounded zero-allocation JSON syntax & top-level key validator (DeerFlow json-valid / json-keys parity).
struct JsonScanCursor {
    data: []const u8,
    pos: usize = 0,
    depth: u32 = 0,

    fn skipWs(*_) { while (_.pos < _.data.len && isAsciiSpace(_.data[_.pos])) : (_.pos += 1) {} }

    fn parseStringSlice(*_): ([]const u8)? {
        if (_.pos >= _.data.len || _.data[_.pos] != '"') return null;
        _.pos += 1;
        const start = _.pos;
        while (_.pos < _.data.len) {
            const c = _.data[_.pos];
            if (c == '"') { const slice = _.data[start.._.pos]; _.pos += 1; return slice; }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.data.len) return null;
                const esc = _.data[_.pos];
                if (esc == 'u') { if (_.pos + 4 >= _.data.len) return null; _.pos += 5; }
                else if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' || esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') { _.pos += 1; }
                else return null;
                continue;
            }
            if (c < 0x20) return null;
            _.pos += 1;
        }
        return null;
    }

    fn parseNumber(*_): bool {
        if (_.pos < _.data.len && _.data[_.pos] == '-') _.pos += 1;
        if (_.pos >= _.data.len) return false;
        if (_.data[_.pos] == '0') { _.pos += 1; }
        else if (_.data[_.pos] >= '1' && _.data[_.pos] <= '9') { while (_.pos < _.data.len && _.data[_.pos] >= '0' && _.data[_.pos] <= '9') : (_.pos += 1) {} }
        else return false;
        if (_.pos < _.data.len && _.data[_.pos] == '.') {
            _.pos += 1;
            if (_.pos >= _.data.len || _.data[_.pos] < '0' || _.data[_.pos] > '9') return false;
            while (_.pos < _.data.len && _.data[_.pos] >= '0' && _.data[_.pos] <= '9') : (_.pos += 1) {}
        }
        if (_.pos < _.data.len && (_.data[_.pos] == 'e' || _.data[_.pos] == 'E')) {
            _.pos += 1;
            if (_.pos < _.data.len && (_.data[_.pos] == '+' || _.data[_.pos] == '-')) _.pos += 1;
            if (_.pos >= _.data.len || _.data[_.pos] < '0' || _.data[_.pos] > '9') return false;
            while (_.pos < _.data.len && _.data[_.pos] >= '0' && _.data[_.pos] <= '9') : (_.pos += 1) {}
        }
        return true;
    }

    fn parseLiteral(*_, lit: []const u8): bool {
        if (_.pos + lit.len > _.data.len || !std.mem.eql(u8, _.data[_.pos .. _.pos + lit.len], lit)) return false;
        _.pos += lit.len;
        return true;
    }

    fn parseValue(*_): bool {
        _.skipWs();
        if (_.pos >= _.data.len || _.depth > 64) return false;
        const c = _.data[_.pos];
        if (c == '"') return _.parseStringSlice() != null;
        if (c == '{') return _.parseObject(null, null);
        if (c == '[') return _.parseArray();
        if (c == 't') return _.parseLiteral("true");
        if (c == 'f') return _.parseLiteral("false");
        if (c == 'n') return _.parseLiteral("null");
        if (c == '-' || (c >= '0' && c <= '9')) return _.parseNumber();
        return false;
    }

    fn parseArray(*_): bool {
        if (_.pos >= _.data.len || _.data[_.pos] != '[') return false;
        _.pos += 1; _.depth += 1; _.skipWs();
        if (_.pos < _.data.len && _.data[_.pos] == ']') { _.pos += 1; _.depth -= 1; return true; }
        while (true) {
            if (!_.parseValue()) return false;
            _.skipWs();
            if (_.pos >= _.data.len) return false;
            if (_.data[_.pos] == ']') { _.pos += 1; _.depth -= 1; return true; }
            if (_.data[_.pos] != ',') return false;
            _.pos += 1;
        }
    }

    fn parseObject(*_, required_keys: ([]const []const u8)?, found_mask: (*u64)?): bool {
        if (_.pos >= _.data.len || _.data[_.pos] != '{') return false;
        _.pos += 1; _.depth += 1; _.skipWs();
        if (_.pos < _.data.len && _.data[_.pos] == '}') { _.pos += 1; _.depth -= 1; return true; }
        while (true) {
            _.skipWs();
            const key_slice = _.parseStringSlice() orelse return false;
            if (req := required_keys) {
                if (mask_ptr := found_mask) {
                    let k: usize = 0;
                    while (k < req.len && k < 64) : (k += 1) {
                        if (std.mem.eql(u8, key_slice, req[k])) mask_ptr.* |= (@as(u64, 1)) << (k as u6);
                    }
                }
            }
            _.skipWs();
            if (_.pos >= _.data.len || _.data[_.pos] != ':') return false;
            _.pos += 1;
            if (!_.parseValue()) return false;
            _.skipWs();
            if (_.pos >= _.data.len) return false;
            if (_.data[_.pos] == '}') { _.pos += 1; _.depth -= 1; return true; }
            if (_.data[_.pos] != ',') return false;
            _.pos += 1;
        }
    }
}

pub fn isValidJsonContent(content: []const u8): bool {
    const trimmed = trimAscii(content);
    if (trimmed.len == 0 || trimmed.len > MAX_JSON_ACCEPTANCE_BYTES) return false;
    let cursor = JsonScanCursor { data: trimmed, pos: 0, depth: 0 };
    if (!cursor.parseValue()) return false;
    cursor.skipWs();
    return cursor.pos == trimmed.len;
}

pub fn isValidJsonObjectWithKeys(content: []const u8, required_keys: []const []const u8): bool {
    const trimmed = trimAscii(content);
    if (trimmed.len == 0 || trimmed.len > MAX_JSON_ACCEPTANCE_BYTES || required_keys.len > 64) return false;
    let cursor = JsonScanCursor { data: trimmed, pos: 0, depth: 0 };
    let found_mask: u64 = 0;
    if (!cursor.parseObject(required_keys, &found_mask)) return false;
    cursor.skipWs();
    if (cursor.pos != trimmed.len) return false;
    let k: usize = 0;
    while (k < required_keys.len) : (k += 1) {
        if ((found_mask & ((@as(u64, 1)) << (k as u6))) == 0) return false;
    }
    return true;
}

fn isListedTaskId(list: []const []const u8, target: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) { if (std.mem.eql(u8, list[i], target)) return true; }
    return false;
}

pub fn evaluateBatchAcceptance(alloc: std.mem.Allocator, criteria: AcceptanceCriteria, items: []const AcceptanceItemResult): BatchAcceptanceReport! {
    if (criteria.min_pass_ratio_bps > MAX_ACCEPTANCE_RATIO_BPS || criteria.partial_pass_ratio_bps > MAX_ACCEPTANCE_RATIO_BPS) {
        return SubagentBatchError.InvalidAcceptanceRatio;
    }
    let report = BatchAcceptanceReport.init(alloc);
    errdefer report.deinit();
    report.total_items = items.len;
    if (items.len == 0) {
        report.verdict = .Fail;
        report.rejection_reasons.pushCopy("batch contains no items to evaluate")?;
        return report;
    }

    let req_idx: usize = 0;
    while (req_idx < criteria.required_critical_tasks.len) : (req_idx += 1) {
        const req_id = criteria.required_critical_tasks[req_idx];
        let found = false;
        let scan: usize = 0;
        while (scan < items.len) : (scan += 1) {
            if (std.mem.eql(u8, items[scan].task_id, req_id)) { found = true; break; }
        }
        if (!found) {
            report.critical_total += 1;
            report.critical_failed += 1;
            report.failed_task_ids.pushCopy(req_id)?;
            report.rejection_reasons.pushFormatted("missing required critical task: ", req_id)?;
        }
    }

    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const item = items[i];
        const is_critical = item.critical || isListedTaskId(criteria.required_critical_tasks, item.task_id);
        if (is_critical) report.critical_total += 1;

        let item_passed = true;
        if (!item.succeeded) {
            item_passed = false;
            report.rejection_reasons.pushFormatted(if (is_critical) "critical task failed: " else "task failed: ", item.task_id)?;
        } else {
            let artifact_empty = false;
            if (criteria.require_non_empty_artifact && trimAscii(item.artifact_content).len == 0) {
                item_passed = false;
                artifact_empty = true;
                report.artifact_empty_failures += 1;
                report.rejection_reasons.pushFormatted("empty artifact for task: ", item.task_id)?;
            }
            if (!item.schema_valid) {
                item_passed = false;
                report.schema_failures += 1;
                report.rejection_reasons.pushFormatted("schema check failed for task: ", item.task_id)?;
            }
            if (!artifact_empty && criteria.required_json_keys.len > 0) {
                if (!isValidJsonObjectWithKeys(item.artifact_content, criteria.required_json_keys)) {
                    item_passed = false;
                    report.schema_failures += 1;
                    report.rejection_reasons.pushFormatted("JSON object missing required keys or malformed for task: ", item.task_id)?;
                }
            } else if (!artifact_empty && criteria.require_valid_json_artifact) {
                if (!isValidJsonContent(item.artifact_content)) {
                    item_passed = false;
                    report.schema_failures += 1;
                    report.rejection_reasons.pushFormatted("invalid JSON artifact for task: ", item.task_id)?;
                }
            }
        }

        if (item_passed) {
            report.passed_items += 1;
            report.passed_task_ids.pushCopy(item.task_id)?;
        } else {
            report.failed_items += 1;
            if (is_critical) report.critical_failed += 1;
            report.failed_task_ids.pushCopy(item.task_id)?;
        }
    }

    report.pass_ratio_bps = ((report.passed_items * 10000) / items.len) as u32;
    if (report.critical_failed > 0) { report.verdict = .Fail; return report; }
    if (report.pass_ratio_bps >= criteria.min_pass_ratio_bps) { report.verdict = .Pass; return report; }
    if (criteria.allow_partial_on_non_critical_failure && report.passed_items > 0 && report.pass_ratio_bps >= criteria.partial_pass_ratio_bps) {
        report.verdict = .Partial;
        report.rejection_reasons.pushCopy("pass ratio below target threshold; accepted as partial")?;
        return report;
    }
    report.verdict = .Fail;
    report.rejection_reasons.pushCopy("pass ratio below required acceptance threshold")?;
    return report;
}
