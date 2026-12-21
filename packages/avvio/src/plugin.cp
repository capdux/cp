// Plugin node model, naming, validation, and option propagation (port of avvio/lib/plugin.js + get-plugin-name.js)
const std = @import("std");
import { strEq } from "cap:ascii";
import { ErrorDetail } from "./errors.cp";

/// User-supplied opaque context pointer passed to plugins and hooks.
pub type ContextPtr = (*anyopaque)?;

/// Key-value option entry passed to `use(name, fn, opts)`.
pub struct PluginOption {
    key: []const u8,
    value: []const u8,
}

/// Plugin options bundle (mirrors Fastify/Avvio plugin options object).
pub struct PluginOpts {
    prefix: ([]const u8)? = null,
    meta_name: ([]const u8)? = null,
    skip_override: bool = false,
    timeout_ms: u64 = 0,
    entries: ([]const PluginOption)? = null,
    user_data: ContextPtr = null,

    pub fn get(key: []const u8): ([]const u8)? {
        if (list := _.entries) {
            for (i of 0..list.len) {
                if (strEq(list[i].key, key)) return list[i].value;
            }
        }
        return null;
    }
}

/// Result returned by a plugin or lifecycle hook.
pub struct HookResult {
    ok: bool = true,
    err_msg: ([]const u8)? = null,

    pub static fn success(): HookResult {
        return HookResult{ ok: true, err_msg: null };
    }

    pub static fn fail(msg: []const u8): HookResult {
        return HookResult{ ok: false, err_msg: msg };
    }
}

/// Plugin metadata resolved according to Avvio's getPluginName rules:
/// 1. Explicit `meta_name` (equivalent to `Symbol.for('fastify.display-name')`)
/// 2. Function/registration name if non-empty
/// 3. Fallback `"anonymous"`
pub fn resolvePluginName(explicit_name: []const u8, opts: PluginOpts): []const u8 {
    if (mn := opts.meta_name) {
        if (mn.len > 0) return mn;
    }
    if (explicit_name.len > 0) return explicit_name;
    return "anonymous";
}

/// Check if a plugin name is considered anonymous.
pub fn isAnonymousPlugin(name: []const u8): bool {
    return name.len == 0 or strEq(name, "anonymous");
}

/// Plugin execution state in the Avvio loading DAG.
pub enum PluginState {
    Pending,
    Executing,
    LoadingChildren,
    Loaded,
    Failed,
}

/// Lifecycle stage for an entry inside a parent plugin's sequential queue.
pub enum EntryKind {
    Plugin,
    After,
}

pub struct PluginRecord {
    id: u64,
    kind: EntryKind,
    name: []u8,
    parent_name: ([]u8)? = null,
    opts: PluginOpts,
    is_after: bool,
    timeout_ms: u64,
    state: PluginState = .Pending,
    started: bool = false,
    loaded: bool = false,
    start_time_ms: i64 = 0,
    stop_time_ms: i64 = 0,
    time_node_id: ([]u8)? = null,
    exec_fn: (*const fn (ctx: ContextPtr, opts: PluginOpts) HookResult)? = null,
    after_fn: (*const fn (err_msg: ([]const u8)?, ctx: ContextPtr) HookResult)? = null,
    encapsulated_ctx: ContextPtr = null,
    children: std.ArrayList(*PluginRecord),
    err_detail: ErrorDetail? = null,

    pub static fn initPlugin(
        alloc: std.mem.Allocator,
        id: u64,
        name: []const u8,
        parent_name: ([]const u8)?,
        exec_fn: *const fn (ctx: ContextPtr, opts: PluginOpts) HookResult,
        opts: PluginOpts,
        timeout_ms: u64,
    ): !*PluginRecord {
        const resolved = resolvePluginName(name, opts);
        let rec = try unsafe { alloc.create(PluginRecord) };
        errdefer { unsafe { alloc.destroy(rec); } }
        rec.* = PluginRecord{
            id: id,
            kind: .Plugin,
            name: try unsafe { alloc.dupe(u8, resolved) },
            parent_name: if (pn := parent_name) try unsafe { alloc.dupe(u8, pn) } else null,
            opts: opts,
            is_after: false,
            timeout_ms: timeout_ms,
            exec_fn: exec_fn,
            children: std.ArrayList(*PluginRecord).empty,
        };
        return rec;
    }

    pub static fn initAfter(
        alloc: std.mem.Allocator,
        id: u64,
        parent_name: ([]const u8)?,
        after_fn: *const fn (err_msg: ([]const u8)?, ctx: ContextPtr) HookResult,
        timeout_ms: u64,
    ): !*PluginRecord {
        let rec = try unsafe { alloc.create(PluginRecord) };
        errdefer { unsafe { alloc.destroy(rec); } }
        rec.* = PluginRecord{
            id: id,
            kind: .After,
            name: try unsafe { alloc.dupe(u8, "bound _after") },
            parent_name: if (pn := parent_name) try unsafe { alloc.dupe(u8, pn) } else null,
            opts: PluginOpts{},
            is_after: true,
            timeout_ms: timeout_ms,
            after_fn: after_fn,
            children: std.ArrayList(*PluginRecord).empty,
        };
        return rec;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        if (pn := _.parent_name) unsafe { alloc.free(pn); }
        if (tn := _.time_node_id) unsafe { alloc.free(tn); }
        if (_.err_detail != null) {
            _.err_detail.?.deinit(alloc);
            _.err_detail = null;
        }
        for (i of 0.._.children.items.len) {
            _.children.items[i].deinit(alloc);
            unsafe { alloc.destroy(_.children.items[i]); }
        }
        _.children.deinit(alloc);
    }

    pub fn enqueue(*_, alloc: std.mem.Allocator, child: *PluginRecord): !void {
        try _.children.append(alloc, child);
    }

    pub fn elapsedMs(): i64 {
        if (!_.loaded) return -1;
        const d = _.stop_time_ms - _.start_time_ms;
        return if (d >= 0) d else 0;
    }
}
