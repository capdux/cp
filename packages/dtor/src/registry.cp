// dtor::registry — Runtime LIFO & priority-ordered destructor registry and module-exit coordinator
const std = @import("std");
import { DtorError } from "./attrs.cp";

/// Lifecycle phase of a `DtorRegistry`.
pub const ExitPhase = enum {
    Active,
    ModuleUnloading,
    ProcessExiting,
    Exited,

    pub fn label(): []const u8 {
        return switch (_) {
            .Active => "active",
            .ModuleUnloading => "module_unloading",
            .ProcessExiting => "process_exiting",
            .Exited => "exited",
        };
    }
};

/// Scope at which a destructor runs.
pub const DtorScope = enum {
    ProcessExit,
    ModuleExit,
};

/// Callback signature for a registered destructor function.
pub const DtorCallback = *const fn (*anyopaque) void;

/// Single registered destructor entry.
pub struct DtorEntry {
    pub id: u64,
    pub name: []u8,
    pub module_name: []u8,
    pub scope: DtorScope,
    pub priority: u16,
    pub registration_order: u64,
    pub callback: DtorCallback?,
    pub user_data: (*anyopaque)?,
    pub executed: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.module_name); }
    }
}

/// Execution trace record captured when destructors run.
pub struct ExecutionRecord {
    pub id: u64,
    pub name: []u8,
    pub module_name: []u8,
    pub scope: DtorScope,
    pub priority: u16,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.module_name); }
    }
}

/// Runtime destructor coordinator enforcing C/C++ `atexit` LIFO semantics,
/// priority tiers (higher priority runs later / lower priority runs first, matching ELF `.fini_array`),
/// module-scoped unload, and re-entrancy protection.
pub struct DtorRegistry {
    pub entries: std.ArrayList(DtorEntry),
    pub trace: std.ArrayList(ExecutionRecord),
    pub phase: ExitPhase,
    pub next_id: u64,
    pub in_progress: bool,

    pub static fn init(): DtorRegistry {
        return .{
            .entries = .empty,
            .trace = .empty,
            .phase = .Active,
            .next_id = 1,
            .in_progress = false,
        };
    }

    /// Register a process-exit destructor (`#[dtor]`).
    pub fn register(*_, allocator: std.mem.Allocator, name: []const u8, cb: DtorCallback?, ctx: (*anyopaque)?): !u64 {
        return try _.registerDetailed(allocator, name, "main", .ProcessExit, 65535, cb, ctx);
    }

    /// Register a module-exit destructor (`#[dtor(at_module_exit)]`).
    pub fn registerAtModuleExit(*_, allocator: std.mem.Allocator, module_name: []const u8, name: []const u8, cb: DtorCallback?, ctx: (*anyopaque)?): !u64 {
        return try _.registerDetailed(allocator, name, module_name, .ModuleExit, 65535, cb, ctx);
    }

    /// Register a destructor with full metadata (module, scope, priority).
    pub fn registerDetailed(
        *_,
        allocator: std.mem.Allocator,
        name: []const u8,
        module_name: []const u8,
        scope: DtorScope,
        priority: u16,
        cb: DtorCallback?,
        ctx: (*anyopaque)?,
    ): !u64 {
        if (_.phase == .Exited) return DtorError.AlreadyExited;
        const id = _.next_id;
        _.next_id += 1;
        const dup_name = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(dup_name); } }
        const dup_mod = try unsafe { allocator.dupe(u8, module_name) };
        errdefer { unsafe { allocator.free(dup_mod); } }

        try _.entries.append(allocator, .{
            .id = id,
            .name = dup_name,
            .module_name = dup_mod,
            .scope = scope,
            .priority = priority,
            .registration_order = id,
            .callback = cb,
            .user_data = ctx,
            .executed = false,
        });
        return id;
    }

    /// Compare two entries for execution order: lower priority first, then LIFO (higher registration_order first).
    fn shouldRunBefore(a: DtorEntry, b: DtorEntry): bool {
        if (a.priority != b.priority) return a.priority < b.priority;
        return a.registration_order > b.registration_order;
    }

    fn executeIndex(*_, allocator: std.mem.Allocator, idx: usize): !void {
        _.entries.items[idx].executed = true;
        if (cb := _.entries.items[idx].callback) {
            if (ud := _.entries.items[idx].user_data) {
                cb(ud);
            }
        }
        try _.trace.append(allocator, .{
            .id = _.entries.items[idx].id,
            .name = try unsafe { allocator.dupe(u8, _.entries.items[idx].name) },
            .module_name = try unsafe { allocator.dupe(u8, _.entries.items[idx].module_name) },
            .scope = _.entries.items[idx].scope,
            .priority = _.entries.items[idx].priority,
        });
    }

    /// Run all pending `ModuleExit` destructors belonging to `module_name` in priority + LIFO order.
    pub fn runModuleExit(*_, allocator: std.mem.Allocator, module_name: []const u8): !usize {
        if (_.in_progress) return DtorError.ReentrantExit;
        _.in_progress = true;
        const prev_phase = _.phase;
        _.phase = .ModuleUnloading;
        defer {
            _.in_progress = false;
            _.phase = prev_phase;
        }

        let ran: usize = 0;
        while (true) {
            let best_idx: usize? = null;
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                const e = _.entries.items[i];
                if (e.executed) continue;
                if (e.scope != .ModuleExit) continue;
                if (!std.mem.eql(u8, e.module_name, module_name)) continue;
                if (best_idx == null or shouldRunBefore(e, _.entries.items[best_idx.?])) {
                    best_idx = i;
                }
            }
            if (bi := best_idx) {
                try _.executeIndex(allocator, bi);
                ran += 1;
            } else {
                break;
            }
        }
        return ran;
    }

    /// Run all remaining unexecuted destructors (both `ProcessExit` and any still-loaded `ModuleExit`)
    /// in priority + LIFO order, transitioning the registry to `.Exited`.
    pub fn runProcessExit(*_, allocator: std.mem.Allocator): !usize {
        if (_.in_progress) return DtorError.ReentrantExit;
        if (_.phase == .Exited) return DtorError.AlreadyExited;

        _.in_progress = true;
        _.phase = .ProcessExiting;
        defer {
            _.in_progress = false;
            _.phase = .Exited;
        }

        let ran: usize = 0;
        while (true) {
            let best_idx: usize? = null;
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                const e = _.entries.items[i];
                if (e.executed) continue;
                if (best_idx == null or shouldRunBefore(e, _.entries.items[best_idx.?])) {
                    best_idx = i;
                }
            }
            if (bi := best_idx) {
                try _.executeIndex(allocator, bi);
                ran += 1;
            } else {
                break;
            }
        }
        return ran;
    }

    pub fn pendingCount(): usize {
        let count: usize = 0;
        for (e of _.entries.items) {
            if (!e.executed) count += 1;
        }
        return count;
    }

    pub fn executedCount(): usize {
        return _.trace.items.len;
    }

    pub fn totalRegistered(): usize {
        return _.entries.items.len;
    }

    pub fn traceNames(allocator: std.mem.Allocator): ![][]const u8 {
        let out = try unsafe { allocator.alloc([]const u8, _.trace.items.len) };
        let i: usize = 0;
        while (i < _.trace.items.len) : (i += 1) {
            out[i] = _.trace.items[i].name;
        }
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
        let j: usize = 0;
        while (j < _.trace.items.len) : (j += 1) _.trace.items[j].deinit(allocator);
        _.trace.deinit(allocator);
    }
}
