// @agent/harness/pluginKernel — Pure-CP, zero-FFI Cordis-style "Everything-is-a-Plugin"
// microkernel for AI Agent harnesses (migrated from DeepSeek Harness core/boot/extensions).
// Supports typed slots + conflict policies, Kahn topological activation with cycle detection,
// hot enable/disable, priority-ordered hook dispatch with short-circuiting, and reverse
// topological teardown. 100% Strict-RAII via `cap:col`.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

pub const HOOK_MASK_ALL: u8 = 0x7F;
pub const HOOK_MASK_NONE: u8 = 0x00;

pub err PluginKernelError {
    OutOfMemory,
    EmptyPluginId,
    DuplicatePluginId,
    SlotConflict,
    SelfDependency,
    MissingDependency,
    CyclicPluginDependency,
    PluginNotFound,
    InvalidPluginState,
    ActiveDependentExists,
}

// ============================================================================
// 1. Enums & Core Cordis Vocabulary
// ============================================================================

pub enum PluginSlotKind: u8 {
    Model = 0, Tool = 1, Memory = 2, Sandbox = 3, Browser = 4, Storage = 5,
    Guard = 6, Compaction = 7, Scheduler = 8, Ui = 9, Custom = 10,

    pub static fn fromU8(v: u8): PluginSlotKind! {
        return switch (v) {
            0 => .Model, 1 => .Tool, 2 => .Memory, 3 => .Sandbox, 4 => .Browser,
            5 => .Storage, 6 => .Guard, 7 => .Compaction, 8 => .Scheduler,
            9 => .Ui, 10 => .Custom,
            else => PluginKernelError.InvalidPluginState,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Model => "model", .Tool => "tool", .Memory => "memory",
            .Sandbox => "sandbox", .Browser => "browser", .Storage => "storage",
            .Guard => "guard", .Compaction => "compaction", .Scheduler => "scheduler",
            .Ui => "ui", .Custom => "custom",
        };
    }
}

pub enum SlotConflictPolicy: u8 {
    AllowMultiple = 0,
    Exclusive = 1,
    ReplaceExisting = 2,
}

pub enum PluginState: u8 {
    Registered = 0,
    Active = 1,
    Disabled = 2,
    Disposed = 3,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Registered => "registered", .Active => "active",
            .Disabled => "disabled", .Disposed => "disposed",
        };
    }

    pub fn isRunnable(): bool { return _ == .Active; }
}

pub enum HookPhase: u8 {
    BeforeRun = 0, BeforePlan = 1, BeforeTool = 2, AfterTool = 3,
    BeforeCompact = 4, AfterRun = 5, OnError = 6,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .BeforeRun => "before_run", .BeforePlan => "before_plan",
            .BeforeTool => "before_tool", .AfterTool => "after_tool",
            .BeforeCompact => "before_compact", .AfterRun => "after_run",
            .OnError => "on_error",
        };
    }

    pub fn bitMask(): u8 {
        const shift: u3 = @intFromEnum(_) as u3;
        return (1 as u8) << shift;
    }
}

pub enum HookVerdict: u8 {
    Continue = 0,
    Modify = 1,
    PauseForHuman = 2,
    Abort = 3,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Continue => "continue", .Modify => "modify",
            .PauseForHuman => "pause_for_human", .Abort => "abort",
        };
    }

    pub fn isShortCircuit(): bool { return _ == .PauseForHuman || _ == .Abort; }
}

/// Zero-anyopaque hook callback invoked by `PluginKernel.dispatchHook`.
pub type PluginHookFn = *const fn (
    ctx: usize,
    plugin_id: []const u8,
    phase: HookPhase,
    target_name: []const u8,
    payload: []const u8,
    out_payload: *OwnedBytes,
    out_reason: *OwnedBytes,
): HookVerdict;

// ============================================================================
// 2. Descriptors, Dependencies & Hook Dispatch Payloads
// ============================================================================

pub struct PluginDependency {
    pub target_id: []const u8 = "",
    pub optional: bool = false,
}

pub struct PluginDescriptor {
    pub id: []const u8 = "",
    pub name: []const u8 = "",
    pub version: []const u8 = "0.1.0",
    pub slot: PluginSlotKind = .Custom,
    pub conflict_policy: SlotConflictPolicy = .AllowMultiple,
    pub priority: i32 = 0,
    pub hook_mask: u8 = HOOK_MASK_ALL,
    pub deps: []const PluginDependency = &.{},
    pub hook_handler: PluginHookFn? = null,
    pub hook_ctx: usize = 0,
    pub default_verdict: HookVerdict = .Continue,
    pub default_reason: []const u8 = "",
}

pub struct HookContext {
    pub phase: HookPhase = .BeforeRun,
    pub session_id: []const u8 = "",
    pub target_name: []const u8 = "",
    pub payload: []const u8 = "",
}

pub struct HookDecision {
    pub verdict: HookVerdict = .Continue,
    pub plugin_id: OwnedBytes,
    pub reason: OwnedBytes,
    pub payload: OwnedBytes,
    pub invoked_count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): HookDecision {
        return HookDecision {
            verdict: .Continue,
            plugin_id: OwnedBytes.init(alloc),
            reason: OwnedBytes.init(alloc),
            payload: OwnedBytes.init(alloc),
            invoked_count: 0,
        };
    }

    pub fn pluginId(): []const u8 { return _.plugin_id.asSlice(); }
    pub fn reasonText(): []const u8 { return _.reason.asSlice(); }
    pub fn payloadText(): []const u8 { return _.payload.asSlice(); }

    ~init() {
        _.plugin_id.deinit();
        _.reason.deinit();
        _.payload.deinit();
    }

    pub fn deinit(*_) { _.~init(); }
}

pub struct PluginSnapshot {
    pub id: []const u8 = "",
    pub name: []const u8 = "",
    pub version: []const u8 = "",
    pub slot: PluginSlotKind = .Custom,
    pub conflict_policy: SlotConflictPolicy = .AllowMultiple,
    pub state: PluginState = .Registered,
    pub priority: i32 = 0,
    pub hook_mask: u8 = HOOK_MASK_NONE,
    pub dep_count: usize = 0,
    pub activation_rank: usize = 0,
    pub invocations: u64 = 0,
}

pub struct PluginIdList {
    pub ids: ManagedVec<OwnedBytes>,

    pub static fn init(alloc: std.mem.Allocator): PluginIdList {
        return PluginIdList { ids: ManagedVec<OwnedBytes>.init(alloc) };
    }

    pub fn len(): usize { return _.ids.items.len; }

    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.ids.items.len) return null;
        return _.ids.items[idx].asSlice();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.ids.items.len) : (i += 1) { _.ids.items[i].deinit(); }
        _.ids.deinit();
    }

    pub fn deinit(*_) { _.~init(); }
}

// ============================================================================
// 3. Internal Owned Plugin Records & Helpers
// ============================================================================

struct StoredDependency {
    target_id: OwnedBytes,
    optional: bool,
    fn deinit(*_) { _.target_id.deinit(); }
}

struct StoredPlugin {
    id: OwnedBytes,
    name: OwnedBytes,
    version: OwnedBytes,
    slot: PluginSlotKind,
    conflict_policy: SlotConflictPolicy,
    state: PluginState,
    priority: i32,
    hook_mask: u8,
    deps: ManagedVec<StoredDependency>,
    hook_handler: PluginHookFn?,
    hook_ctx: usize,
    default_verdict: HookVerdict,
    default_reason: OwnedBytes,
    activation_rank: usize,
    invocations: u64,

    fn deinit(*_) {
        _.id.deinit();
        _.name.deinit();
        _.version.deinit();
        _.default_reason.deinit();
        let i: usize = 0;
        while (i < _.deps.items.len) : (i += 1) { _.deps.items[i].deinit(); }
        _.deps.deinit();
    }

    fn toSnapshot(): PluginSnapshot {
        return PluginSnapshot {
            id: _.id.asSlice(),
            name: _.name.asSlice(),
            version: _.version.asSlice(),
            slot: _.slot,
            conflict_policy: _.conflict_policy,
            state: _.state,
            priority: _.priority,
            hook_mask: _.hook_mask,
            dep_count: _.deps.items.len,
            activation_rank: _.activation_rank,
            invocations: _.invocations,
        };
    }
}

fn cloneBytes(alloc: std.mem.Allocator, src: []const u8): OwnedBytes! {
    return OwnedBytes.fromSlice(alloc, src) catch return PluginKernelError.OutOfMemory;
}

fn replaceOwnedBytes(dst: *OwnedBytes, src: []const u8): void! {
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return PluginKernelError.OutOfMemory;
    }
}

// ============================================================================
// 4. PluginKernel — Cordis Dependency Graph, Lifecycle & Hook Dispatcher
// ============================================================================

pub struct PluginKernel {
    alloc: std.mem.Allocator,
    plugins: ManagedVec<StoredPlugin>,
    id_index: ManagedStringMap<usize>,
    activation_order: ManagedVec<usize>,
    disposal_order: ManagedVec<usize>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): PluginKernel {
        return PluginKernel {
            alloc: alloc,
            plugins: ManagedVec<StoredPlugin>.init(alloc),
            id_index: ManagedStringMap<usize>.init(alloc),
            activation_order: ManagedVec<usize>.init(alloc),
            disposal_order: ManagedVec<usize>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.id_index.deinit();
            _.activation_order.deinit();
            _.disposal_order.deinit();
            let i: usize = 0;
            while (i < _.plugins.items.len) : (i += 1) { _.plugins.items[i].deinit(); }
            _.plugins.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn pluginCount(): usize { return _.plugins.items.len; }

    pub fn activePluginCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.plugins.items.len) : (i += 1) {
            if (_.plugins.items[i].state == .Active) total += 1;
        }
        return total;
    }

    pub fn getPlugin(plugin_id: []const u8): PluginSnapshot? {
        const idx = _.id_index.get(plugin_id) orelse return null;
        return _.plugins.items[idx].toSnapshot();
    }

    /// Registers a plugin after enforcing unique id, self-dependency guard, and slot policy.
    pub fn registerPlugin(*_, desc: PluginDescriptor): void! {
        if (desc.id.len == 0) return PluginKernelError.EmptyPluginId;
        if (_.id_index.contains(desc.id)) return PluginKernelError.DuplicatePluginId;

        let d: usize = 0;
        while (d < desc.deps.len) : (d += 1) {
            if (desc.deps[d].target_id.len == 0) return PluginKernelError.MissingDependency;
            if (std.mem.eql(u8, desc.deps[d].target_id, desc.id)) return PluginKernelError.SelfDependency;
        }

        let i: usize = 0;
        while (i < _.plugins.items.len) : (i += 1) {
            const existing = &_.plugins.items[i];
            if (existing.state == .Disposed || existing.slot != desc.slot) continue;
            if (desc.conflict_policy == .Exclusive) return PluginKernelError.SlotConflict;
            if (existing.conflict_policy == .Exclusive && desc.conflict_policy != .ReplaceExisting) {
                return PluginKernelError.SlotConflict;
            }
        }

        let owned_deps = ManagedVec<StoredDependency>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < owned_deps.items.len) : (k += 1) { owned_deps.items[k].deinit(); }
            owned_deps.deinit();
        }
        d = 0;
        while (d < desc.deps.len) : (d += 1) {
            let target_copy = cloneBytes(_.alloc, desc.deps[d].target_id)?;
            errdefer target_copy.deinit();
            owned_deps.push(StoredDependency {
                target_id: move target_copy,
                optional: desc.deps[d].optional,
            }) catch return PluginKernelError.OutOfMemory;
        }

        let id_copy = cloneBytes(_.alloc, desc.id)?;
        errdefer id_copy.deinit();
        let name_copy = cloneBytes(_.alloc, if (desc.name.len > 0) desc.name else desc.id)?;
        errdefer name_copy.deinit();
        let ver_copy = cloneBytes(_.alloc, desc.version)?;
        errdefer ver_copy.deinit();
        let reason_copy = cloneBytes(_.alloc, desc.default_reason)?;
        errdefer reason_copy.deinit();

        const new_idx = _.plugins.items.len;
        _.plugins.push(StoredPlugin {
            id: move id_copy, name: move name_copy, version: move ver_copy,
            slot: desc.slot, conflict_policy: desc.conflict_policy,
            state: .Registered, priority: desc.priority, hook_mask: desc.hook_mask,
            deps: move owned_deps, hook_handler: desc.hook_handler,
            hook_ctx: desc.hook_ctx, default_verdict: desc.default_verdict,
            default_reason: move reason_copy, activation_rank: 0, invocations: 0,
        }) catch return PluginKernelError.OutOfMemory;

        _.id_index.put(desc.id, new_idx) catch {
            if (popped := _.plugins.pop()) {
                let p = popped;
                p.deinit();
            }
            return PluginKernelError.OutOfMemory;
        };

        if (desc.conflict_policy == .ReplaceExisting) {
            let j: usize = 0;
            while (j < new_idx) : (j += 1) {
                if (_.plugins.items[j].slot == desc.slot && _.plugins.items[j].state != .Disposed) {
                    _.plugins.items[j].state = .Disposed;
                }
            }
        }
    }

    /// Validates dependencies, detects cycles via Kahn's algorithm (`CyclicPluginDependency`),
    /// and activates all live plugins in deterministic topological order.
    pub fn activateAll(*_): usize! {
        const n = _.plugins.items.len;
        if (n == 0) {
            _.activation_order.clearRetainingCapacity();
            return 0;
        }

        let eligible = ManagedVec<u8>.init(_.alloc);
        defer eligible.deinit();
        let indegree = ManagedVec<usize>.init(_.alloc);
        defer indegree.deinit();
        let processed = ManagedVec<u8>.init(_.alloc);
        defer processed.deinit();
        let topo = ManagedVec<usize>.init(_.alloc);
        defer topo.deinit();

        let candidate_count: usize = 0;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const is_live: u8 = if (_.plugins.items[i].state != .Disposed) 1 else 0;
            eligible.push(is_live) catch return PluginKernelError.OutOfMemory;
            indegree.push(0) catch return PluginKernelError.OutOfMemory;
            processed.push(0) catch return PluginKernelError.OutOfMemory;
            if (is_live == 1) candidate_count += 1;
        }

        i = 0;
        while (i < n) : (i += 1) {
            if (eligible.items[i] == 0) continue;
            const plugin = &_.plugins.items[i];
            let d: usize = 0;
            while (d < plugin.deps.items.len) : (d += 1) {
                const dep = &plugin.deps.items[d];
                const dep_idx_opt = _.id_index.get(dep.target_id.asSlice());
                if (dep_idx_opt == null || eligible.items[dep_idx_opt.?] == 0) {
                    if (!dep.optional) return PluginKernelError.MissingDependency;
                    continue;
                }
                if (dep_idx_opt.? == i) return PluginKernelError.SelfDependency;
                indegree.items[i] += 1;
            }
        }

        while (topo.items.len < candidate_count) {
            let best_found = false;
            let best_idx: usize = 0;
            let best_prio: i32 = 0;
            let idx: usize = 0;
            while (idx < n) : (idx += 1) {
                if (eligible.items[idx] == 1 && processed.items[idx] == 0 && indegree.items[idx] == 0) {
                    const p = _.plugins.items[idx].priority;
                    if (!best_found || p > best_prio) {
                        best_found = true;
                        best_idx = idx;
                        best_prio = p;
                    }
                }
            }
            if (!best_found) return PluginKernelError.CyclicPluginDependency;

            processed.items[best_idx] = 1;
            topo.push(best_idx) catch return PluginKernelError.OutOfMemory;

            const best_id = _.plugins.items[best_idx].id.asSlice();
            let k: usize = 0;
            while (k < n) : (k += 1) {
                if (eligible.items[k] == 0 || processed.items[k] == 1) continue;
                const cand = &_.plugins.items[k];
                let d: usize = 0;
                while (d < cand.deps.items.len) : (d += 1) {
                    if (std.mem.eql(u8, cand.deps.items[d].target_id.asSlice(), best_id) && indegree.items[k] > 0) {
                        indegree.items[k] -= 1;
                    }
                }
            }
        }

        _.activation_order.clearRetainingCapacity();
        let active_total: usize = 0;
        let t: usize = 0;
        while (t < topo.items.len) : (t += 1) {
            const p_idx = topo.items[t];
            _.activation_order.push(p_idx) catch return PluginKernelError.OutOfMemory;
            _.plugins.items[p_idx].activation_rank = t + 1;
            if (_.plugins.items[p_idx].state == .Registered) _.plugins.items[p_idx].state = .Active;
            if (_.plugins.items[p_idx].state == .Active) active_total += 1;
        }
        return active_total;
    }

    /// Hot-enables or hot-disables a plugin at runtime.
    pub fn setPluginEnabled(*_, plugin_id: []const u8, enabled: bool): PluginState! {
        const idx = _.id_index.get(plugin_id) orelse return PluginKernelError.PluginNotFound;
        if (_.plugins.items[idx].state == .Disposed) return PluginKernelError.InvalidPluginState;
        if (!enabled) {
            _.plugins.items[idx].state = .Disabled;
            return .Disabled;
        }

        const plugin = &_.plugins.items[idx];
        let d: usize = 0;
        while (d < plugin.deps.items.len) : (d += 1) {
            const dep = &plugin.deps.items[d];
            if (dep.optional) continue;
            const dep_idx = _.id_index.get(dep.target_id.asSlice()) orelse return PluginKernelError.MissingDependency;
            if (_.plugins.items[dep_idx].state != .Active) return PluginKernelError.InvalidPluginState;
        }

        _.plugins.items[idx].state = .Active;
        let already_ordered = false;
        let o: usize = 0;
        while (o < _.activation_order.items.len) : (o += 1) {
            if (_.activation_order.items[o] == idx) { already_ordered = true; break; }
        }
        if (!already_ordered) {
            _.activation_order.push(idx) catch return PluginKernelError.OutOfMemory;
            _.plugins.items[idx].activation_rank = _.activation_order.items.len;
        }
        return .Active;
    }

    /// Dispatches a hook across active subscribed plugins in descending priority order,
    /// short-circuiting immediately on `PauseForHuman` or `Abort`.
    pub fn dispatchHook(*_, ctx: HookContext): HookDecision! {
        let decision = HookDecision.init(_.alloc);
        errdefer decision.deinit();
        if (ctx.payload.len > 0) {
            decision.payload.appendSlice(ctx.payload) catch return PluginKernelError.OutOfMemory;
        }

        const mask = ctx.phase.bitMask();
        let candidates = ManagedVec<usize>.init(_.alloc);
        defer candidates.deinit();
        let i: usize = 0;
        while (i < _.plugins.items.len) : (i += 1) {
            const p = &_.plugins.items[i];
            if (p.state == .Active && (p.hook_mask & mask) != 0) {
                candidates.push(i) catch return PluginKernelError.OutOfMemory;
            }
        }

        let s: usize = 1;
        while (s < candidates.items.len) : (s += 1) {
            const key_idx = candidates.items[s];
            const key_p = &_.plugins.items[key_idx];
            let j: usize = s;
            while (j > 0) {
                const prev_idx = candidates.items[j - 1];
                const prev_p = &_.plugins.items[prev_idx];
                const comes_before = (key_p.priority > prev_p.priority) ||
                    (key_p.priority == prev_p.priority && key_p.activation_rank < prev_p.activation_rank) ||
                    (key_p.priority == prev_p.priority && key_p.activation_rank == prev_p.activation_rank && key_idx < prev_idx);
                if (!comes_before) break;
                candidates.items[j] = prev_idx;
                j -= 1;
            }
            candidates.items[j] = key_idx;
        }

        let next_payload = OwnedBytes.init(_.alloc);
        defer next_payload.deinit();
        let next_reason = OwnedBytes.init(_.alloc);
        defer next_reason.deinit();

        let c: usize = 0;
        while (c < candidates.items.len) : (c += 1) {
            let p = &_.plugins.items[candidates.items[c]];
            p.invocations += 1;
            decision.invoked_count += 1;
            next_payload.clearRetainingCapacity();
            next_reason.clearRetainingCapacity();

            let verdict: HookVerdict = p.default_verdict;
            if (handler := p.hook_handler) {
                verdict = handler(
                    p.hook_ctx, p.id.asSlice(), ctx.phase, ctx.target_name,
                    decision.payload.asSlice(), *next_payload, *next_reason,
                );
            } else if (p.default_reason.len > 0) {
                next_reason.appendSlice(p.default_reason.asSlice()) catch return PluginKernelError.OutOfMemory;
            }

            switch (verdict) {
                .Continue => {},
                .Modify => {
                    replaceOwnedBytes(*decision.payload, next_payload.asSlice())?;
                    replaceOwnedBytes(*decision.plugin_id, p.id.asSlice())?;
                    if (next_reason.len > 0) replaceOwnedBytes(*decision.reason, next_reason.asSlice())?;
                    decision.verdict = .Modify;
                },
                .PauseForHuman, .Abort => {
                    decision.verdict = verdict;
                    replaceOwnedBytes(*decision.plugin_id, p.id.asSlice())?;
                    replaceOwnedBytes(*decision.reason, next_reason.asSlice())?;
                    if (next_payload.len > 0) replaceOwnedBytes(*decision.payload, next_payload.asSlice())?;
                    return decision;
                },
            }
        }
        return decision;
    }

    /// Safely tears down all live plugins in exact reverse topological order.
    pub fn disposeAll(*_): usize! {
        _.disposal_order.clearRetainingCapacity();
        let disposed_count: usize = 0;

        let i: usize = _.activation_order.items.len;
        while (i > 0) {
            i -= 1;
            const p_idx = _.activation_order.items[i];
            if (_.plugins.items[p_idx].state != .Disposed) {
                _.plugins.items[p_idx].state = .Disposed;
                _.disposal_order.push(p_idx) catch return PluginKernelError.OutOfMemory;
                disposed_count += 1;
            }
        }

        let r: usize = _.plugins.items.len;
        while (r > 0) {
            r -= 1;
            if (_.plugins.items[r].state != .Disposed) {
                _.plugins.items[r].state = .Disposed;
                _.disposal_order.push(r) catch return PluginKernelError.OutOfMemory;
                disposed_count += 1;
            }
        }
        _.activation_order.clearRetainingCapacity();
        return disposed_count;
    }

    /// Returns active plugin IDs occupying `slot` in topological activation order.
    pub fn listActiveBySlot(slot: PluginSlotKind): PluginIdList! {
        let out = PluginIdList.init(_.alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.activation_order.items.len) : (i += 1) {
            const p = &_.plugins.items[_.activation_order.items[i]];
            if (p.state == .Active && p.slot == slot) {
                let copy = cloneBytes(_.alloc, p.id.asSlice())?;
                errdefer copy.deinit();
                out.ids.push(move copy) catch return PluginKernelError.OutOfMemory;
            }
        }
        return out;
    }

    pub fn getActivationOrder(): PluginIdList! {
        let out = PluginIdList.init(_.alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.activation_order.items.len) : (i += 1) {
            let copy = cloneBytes(_.alloc, _.plugins.items[_.activation_order.items[i]].id.asSlice())?;
            errdefer copy.deinit();
            out.ids.push(move copy) catch return PluginKernelError.OutOfMemory;
        }
        return out;
    }

    pub fn getDisposalOrder(): PluginIdList! {
        let out = PluginIdList.init(_.alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.disposal_order.items.len) : (i += 1) {
            let copy = cloneBytes(_.alloc, _.plugins.items[_.disposal_order.items[i]].id.asSlice())?;
            errdefer copy.deinit();
            out.ids.push(move copy) catch return PluginKernelError.OutOfMemory;
        }
        return out;
    }
}
