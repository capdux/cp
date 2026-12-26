// @agent/harness/harnessSpec — Editable 8-Component HarnessSpec (inspired by Google Harness2)
// Deeply integrated with `guardInteraction.cp` (GuardRule / GuardAction / ToolGuardPipeline)
// and `pluginKernel.cp` (PluginDescriptor / PluginSlotKind / PluginKernel).
// 100% Pure-CP, Zero-FFI, Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";
import { GuardRule, GuardAction, ToolRiskLevel, ToolGuardPipeline } from "./guardInteraction.cp";
import { PluginDescriptor, PluginSlotKind, SlotConflictPolicy, PluginKernel, HookVerdict, HOOK_MASK_ALL } from "./pluginKernel.cp";

pub err HarnessSpecError {
    OutOfMemory,
    EmptyComponentName,
    EmptyContent,
    ComponentNotFound,
    InvalidComponentKind,
    NoEditHistory,
    DuplicateGuardRule,
    DuplicatePluginBinding,
    InvalidGuardRule,
    InvalidPluginDescriptor,
}

// ============================================================================
// 1. Harness2 8-Component Taxonomy & Edit Audit Types
// ============================================================================

pub enum HarnessComponentKind: u8 {
    SystemPrompt = 0,
    Guardrails = 1,
    Memory = 2,
    ToolGuidance = 3,
    Subagents = 4,
    Skills = 5,
    Scripts = 6,
    Plugins = 7,

    pub static fn fromU8(v: u8): HarnessComponentKind? {
        return switch (v) {
            0 => .SystemPrompt,
            1 => .Guardrails,
            2 => .Memory,
            3 => .ToolGuidance,
            4 => .Subagents,
            5 => .Skills,
            6 => .Scripts,
            7 => .Plugins,
            else => null,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .SystemPrompt => "system_prompt",
            .Guardrails => "guardrails",
            .Memory => "memory",
            .ToolGuidance => "tool_guidance",
            .Subagents => "subagents",
            .Skills => "skills",
            .Scripts => "scripts",
            .Plugins => "plugins",
        };
    }

    pub static fn fromLabel(label: []const u8): HarnessComponentKind? {
        if (std.mem.eql(u8, label, "system_prompt") || std.mem.eql(u8, label, "system-prompt")) return .SystemPrompt;
        if (std.mem.eql(u8, label, "guardrails")) return .Guardrails;
        if (std.mem.eql(u8, label, "memory")) return .Memory;
        if (std.mem.eql(u8, label, "tool_guidance") || std.mem.eql(u8, label, "tool-guidance")) return .ToolGuidance;
        if (std.mem.eql(u8, label, "subagents") || std.mem.eql(u8, label, "sub_agents")) return .Subagents;
        if (std.mem.eql(u8, label, "skills")) return .Skills;
        if (std.mem.eql(u8, label, "scripts")) return .Scripts;
        if (std.mem.eql(u8, label, "plugins")) return .Plugins;
        return null;
    }

    pub fn isAlwaysOn(): bool {
        return switch (_) {
            .SystemPrompt, .Guardrails, .Memory, .ToolGuidance => true,
            else => false,
        };
    }
}

pub enum SpecEditOp: u8 {
    Set = 0,
    Patch = 1,
    Remove = 2,
    Rollback = 3,
    Toggle = 4,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Set => "set",
            .Patch => "patch",
            .Remove => "remove",
            .Rollback => "rollback",
            .Toggle => "toggle",
        };
    }
}

pub struct SpecComponentEntry {
    pub kind: HarnessComponentKind = .SystemPrompt,
    pub name: []const u8 = "",
    pub content: []const u8 = "",
    pub revision: u32 = 1,
    pub enabled: bool = true,
    pub updated_at_ms: i64 = 0,
}

pub struct SpecEditRecord {
    pub seq: u64 = 0,
    pub kind: HarnessComponentKind = .SystemPrompt,
    pub name: []const u8 = "",
    pub op: SpecEditOp = .Set,
    pub prev_existed: bool = false,
    pub prev_enabled: bool = false,
    pub prev_revision: u32 = 0,
    pub prev_content: []const u8 = "",
    pub new_revision: u32 = 0,
    pub new_content: []const u8 = "",
    pub reason: []const u8 = "",
    pub timestamp_ms: i64 = 0,
}

pub struct SpecComponentList {
    pub entries: ManagedVec<SpecComponentEntry>,

    pub static fn init(alloc: std.mem.Allocator): SpecComponentList {
        return SpecComponentList { entries: ManagedVec<SpecComponentEntry>.init(alloc) };
    }

    pub fn count(): usize { return _.entries.items.len; }

    pub fn at(idx: usize): SpecComponentEntry? {
        if (idx >= _.entries.items.len) return null;
        return _.entries.items[idx];
    }

    ~init() { _.entries.deinit(); }
    pub fn deinit(*_) { _.~init(); }
}

// ============================================================================
// 2. Internal Owned Storage Records
// ============================================================================

struct StoredComponent {
    kind: HarnessComponentKind,
    name: OwnedStr,
    content: OwnedBytes,
    revision: u32,
    enabled: bool,
    updated_at_ms: i64,

    fn deinit(*_) {
        _.name.deinit();
        _.content.deinit();
    }

    fn toView(): SpecComponentEntry {
        return SpecComponentEntry {
            kind: _.kind,
            name: _.name.asSlice(),
            content: _.content.asSlice(),
            revision: _.revision,
            enabled: _.enabled,
            updated_at_ms: _.updated_at_ms,
        };
    }
}

struct StoredEditRecord {
    seq: u64,
    kind: HarnessComponentKind,
    name: OwnedStr,
    op: SpecEditOp,
    prev_existed: bool,
    prev_enabled: bool,
    prev_revision: u32,
    prev_content: OwnedBytes,
    new_revision: u32,
    new_content: OwnedBytes,
    reason: OwnedStr,
    timestamp_ms: i64,

    fn deinit(*_) {
        _.name.deinit();
        _.prev_content.deinit();
        _.new_content.deinit();
        _.reason.deinit();
    }

    fn toView(): SpecEditRecord {
        return SpecEditRecord {
            seq: _.seq,
            kind: _.kind,
            name: _.name.asSlice(),
            op: _.op,
            prev_existed: _.prev_existed,
            prev_enabled: _.prev_enabled,
            prev_revision: _.prev_revision,
            prev_content: _.prev_content.asSlice(),
            new_revision: _.new_revision,
            new_content: _.new_content.asSlice(),
            reason: _.reason.asSlice(),
            timestamp_ms: _.timestamp_ms,
        };
    }
}

struct StoredBoundGuardRule {
    rule_id: OwnedStr,
    tool_pattern: OwnedStr,
    arg_substring: OwnedStr,
    min_risk: ToolRiskLevel,
    action: GuardAction,
    priority: i32,
    reason: OwnedStr,

    fn deinit(*_) {
        _.rule_id.deinit();
        _.tool_pattern.deinit();
        _.arg_substring.deinit();
        _.reason.deinit();
    }

    fn toGuardRule(): GuardRule {
        return GuardRule {
            rule_id: _.rule_id.asSlice(),
            tool_pattern: _.tool_pattern.asSlice(),
            arg_substring: _.arg_substring.asSlice(),
            min_risk: _.min_risk,
            action: _.action,
            priority: _.priority,
            reason: _.reason.asSlice(),
        };
    }
}

struct StoredBoundPlugin {
    id: OwnedStr,
    name: OwnedStr,
    version: OwnedStr,
    slot: PluginSlotKind,
    conflict_policy: SlotConflictPolicy,
    priority: i32,
    hook_mask: u8,
    default_verdict: HookVerdict,
    default_reason: OwnedStr,

    fn deinit(*_) {
        _.id.deinit();
        _.name.deinit();
        _.version.deinit();
        _.default_reason.deinit();
    }

    fn toDescriptor(): PluginDescriptor {
        return PluginDescriptor {
            id: _.id.asSlice(),
            name: _.name.asSlice(),
            version: _.version.asSlice(),
            slot: _.slot,
            conflict_policy: _.conflict_policy,
            priority: _.priority,
            hook_mask: _.hook_mask,
            default_verdict: _.default_verdict,
            default_reason: _.default_reason.asSlice(),
        };
    }
}

// ============================================================================
// 3. Internal Safe Copy & Formatting Helpers
// ============================================================================

fn dupStr(alloc: std.mem.Allocator, src: []const u8): OwnedStr! {
    return OwnedStr.fromSlice(alloc, src) catch return HarnessSpecError.OutOfMemory;
}

fn dupBytes(alloc: std.mem.Allocator, src: []const u8): OwnedBytes! {
    return OwnedBytes.fromSlice(alloc, src) catch return HarnessSpecError.OutOfMemory;
}

fn replaceBytes(dst: *OwnedBytes, src: []const u8): void! {
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return HarnessSpecError.OutOfMemory;
    }
}

fn appendBytes(dst: *OwnedBytes, src: []const u8): void! {
    if (src.len > 0) {
        dst.appendSlice(src) catch return HarnessSpecError.OutOfMemory;
    }
}

fn appendU64(dst: *OwnedBytes, val: u64): void! {
    let buf: [32]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return HarnessSpecError.OutOfMemory;
    appendBytes(dst, text)?;
}

fn appendI32(dst: *OwnedBytes, val: i32): void! {
    let buf: [32]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return HarnessSpecError.OutOfMemory;
    appendBytes(dst, text)?;
}

fn buildComponentKey(alloc: std.mem.Allocator, kind: HarnessComponentKind, name: []const u8): OwnedStr! {
    let key = OwnedStr.init(alloc);
    errdefer key.deinit();
    key.appendSlice(kind.asLabel()) catch return HarnessSpecError.OutOfMemory;
    key.appendSlice("::") catch return HarnessSpecError.OutOfMemory;
    key.appendSlice(name) catch return HarnessSpecError.OutOfMemory;
    return move key;
}

fn formatGuardRuleText(alloc: std.mem.Allocator, rule: GuardRule): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    appendBytes(*out, "[")?;
    appendBytes(*out, rule.action.asLabel())?;
    appendBytes(*out, "] tool=")?;
    appendBytes(*out, if (rule.tool_pattern.len > 0) rule.tool_pattern else "*")?;
    appendBytes(*out, " min_risk=")?;
    appendBytes(*out, rule.min_risk.asLabel())?;
    appendBytes(*out, " priority=")?;
    appendI32(*out, rule.priority)?;
    if (rule.arg_substring.len > 0) {
        appendBytes(*out, " arg~=")?;
        appendBytes(*out, rule.arg_substring)?;
    }
    if (rule.reason.len > 0) {
        appendBytes(*out, " :: ")?;
        appendBytes(*out, rule.reason)?;
    }
    return move out;
}

fn formatPluginText(alloc: std.mem.Allocator, desc: PluginDescriptor): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    appendBytes(*out, "plugin=")?;
    appendBytes(*out, if (desc.name.len > 0) desc.name else desc.id)?;
    appendBytes(*out, " version=")?;
    appendBytes(*out, desc.version)?;
    appendBytes(*out, " slot=")?;
    appendBytes(*out, desc.slot.asLabel())?;
    appendBytes(*out, " priority=")?;
    appendI32(*out, desc.priority)?;
    if (desc.default_reason.len > 0) {
        appendBytes(*out, " :: ")?;
        appendBytes(*out, desc.default_reason)?;
    }
    return move out;
}

// ============================================================================
// 4. HarnessSpec — Unified 8-Component Editable Spec & Versioned Audit Engine
// ============================================================================

pub struct HarnessSpec {
    alloc: std.mem.Allocator,
    components: ManagedVec<StoredComponent>,
    comp_index: ManagedStringMap<usize>,
    edit_log: ManagedVec<StoredEditRecord>,
    bound_guards: ManagedVec<StoredBoundGuardRule>,
    bound_plugins: ManagedVec<StoredBoundPlugin>,
    spec_version: u64 = 0,
    next_edit_seq: u64 = 1,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): HarnessSpec {
        return HarnessSpec {
            alloc: alloc,
            components: ManagedVec<StoredComponent>.init(alloc),
            comp_index: ManagedStringMap<usize>.init(alloc),
            edit_log: ManagedVec<StoredEditRecord>.init(alloc),
            bound_guards: ManagedVec<StoredBoundGuardRule>.init(alloc),
            bound_plugins: ManagedVec<StoredBoundPlugin>.init(alloc),
            spec_version: 0,
            next_edit_seq: 1,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.comp_index.deinit();
            let ci: usize = 0;
            while (ci < _.components.items.len) : (ci += 1) { _.components.items[ci].deinit(); }
            _.components.deinit();
            let ei: usize = 0;
            while (ei < _.edit_log.items.len) : (ei += 1) { _.edit_log.items[ei].deinit(); }
            _.edit_log.deinit();
            let gi: usize = 0;
            while (gi < _.bound_guards.items.len) : (gi += 1) { _.bound_guards.items[gi].deinit(); }
            _.bound_guards.deinit();
            let pi: usize = 0;
            while (pi < _.bound_plugins.items.len) : (pi += 1) { _.bound_plugins.items[pi].deinit(); }
            _.bound_plugins.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    pub fn version(): u64 { return _.spec_version; }
    pub fn componentCount(): usize { return _.components.items.len; }
    pub fn editHistoryCount(): usize { return _.edit_log.items.len; }
    pub fn guardRuleCount(): usize { return _.bound_guards.items.len; }
    pub fn boundPluginCount(): usize { return _.bound_plugins.items.len; }

    fn findComponentIdx(kind: HarnessComponentKind, name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            if (_.components.items[i].kind == kind &&
                std.mem.eql(u8, _.components.items[i].name.asSlice(), name))
            {
                return i;
            }
        }
        return null;
    }

    fn rebuildComponentIndex(*_): void! {
        _.comp_index.clearRetainingCapacity();
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            let key = buildComponentKey(_.alloc, _.components.items[i].kind, _.components.items[i].name.asSlice())?;
            defer key.deinit();
            _.comp_index.put(key.asSlice(), i) catch return HarnessSpecError.OutOfMemory;
        }
    }

    fn recordEdit(
        *_,
        kind: HarnessComponentKind,
        name: []const u8,
        op: SpecEditOp,
        prev_existed: bool,
        prev_enabled: bool,
        prev_revision: u32,
        prev_content: []const u8,
        new_revision: u32,
        new_content: []const u8,
        reason: []const u8,
        timestamp_ms: i64,
    ): void! {
        let owned_name = dupStr(_.alloc, name)?;
        errdefer owned_name.deinit();
        let owned_prev = dupBytes(_.alloc, prev_content)?;
        errdefer owned_prev.deinit();
        let owned_new = dupBytes(_.alloc, new_content)?;
        errdefer owned_new.deinit();
        let owned_reason = dupStr(_.alloc, reason)?;
        errdefer owned_reason.deinit();

        const seq = _.next_edit_seq;
        _.edit_log.push(StoredEditRecord {
            seq: seq,
            kind: kind,
            name: move owned_name,
            op: op,
            prev_existed: prev_existed,
            prev_enabled: prev_enabled,
            prev_revision: prev_revision,
            prev_content: move owned_prev,
            new_revision: new_revision,
            new_content: move owned_new,
            reason: move owned_reason,
            timestamp_ms: timestamp_ms,
        }) catch return HarnessSpecError.OutOfMemory;
        _.next_edit_seq += 1;
    }

    /// Creates or replaces a component entry in one of the 8 Harness2 slots.
    pub fn setComponent(
        *_,
        kind: HarnessComponentKind,
        name: []const u8,
        content: []const u8,
        enabled: bool,
        updated_at_ms: i64,
    ): u32! {
        if (name.len == 0) return HarnessSpecError.EmptyComponentName;

        let key = buildComponentKey(_.alloc, kind, name)?;
        defer key.deinit();

        if (idx := _.comp_index.get(key.asSlice())) {
            let prev_copy = dupBytes(_.alloc, _.components.items[idx].content.asSlice())?;
            defer prev_copy.deinit();
            const prev_rev = _.components.items[idx].revision;
            const prev_enabled = _.components.items[idx].enabled;
            const next_rev = prev_rev + 1;

            replaceBytes(*_.components.items[idx].content, content)?;
            _.components.items[idx].revision = next_rev;
            _.components.items[idx].enabled = enabled;
            _.components.items[idx].updated_at_ms = updated_at_ms;

            _.recordEdit(
                kind, name, .Set,
                true, prev_enabled, prev_rev, prev_copy.asSlice(),
                next_rev, content, "set_component", updated_at_ms,
            )?;
            _.spec_version += 1;
            return next_rev;
        }

        let owned_name = dupStr(_.alloc, name)?;
        errdefer owned_name.deinit();
        let owned_content = dupBytes(_.alloc, content)?;
        errdefer owned_content.deinit();

        const new_idx = _.components.items.len;
        _.components.push(StoredComponent {
            kind: kind,
            name: move owned_name,
            content: move owned_content,
            revision: 1,
            enabled: enabled,
            updated_at_ms: updated_at_ms,
        }) catch return HarnessSpecError.OutOfMemory;

        _.comp_index.put(key.asSlice(), new_idx) catch {
            _.components.items[new_idx].deinit();
            * = _.components.pop();
            return HarnessSpecError.OutOfMemory;
        };

        _.recordEdit(
            kind, name, .Set,
            false, false, 0, "",
            1, content, "create_component", updated_at_ms,
        )?;
        _.spec_version += 1;
        return 1;
    }

    /// Appends a targeted patch snippet to an existing component and logs an auditable revision.
    pub fn patchComponent(
        *_,
        kind: HarnessComponentKind,
        name: []const u8,
        patch_text: []const u8,
        reason: []const u8,
        updated_at_ms: i64,
    ): u32! {
        if (name.len == 0) return HarnessSpecError.EmptyComponentName;
        if (patch_text.len == 0) return HarnessSpecError.EmptyContent;

        let key = buildComponentKey(_.alloc, kind, name)?;
        defer key.deinit();
        const idx = _.comp_index.get(key.asSlice()) orelse return HarnessSpecError.ComponentNotFound;

        let prev_copy = dupBytes(_.alloc, _.components.items[idx].content.asSlice())?;
        defer prev_copy.deinit();
        const prev_rev = _.components.items[idx].revision;
        const prev_enabled = _.components.items[idx].enabled;
        const next_rev = prev_rev + 1;

        if (_.components.items[idx].content.length() > 0) {
            appendBytes(*_.components.items[idx].content, "\n")?;
        }
        appendBytes(*_.components.items[idx].content, patch_text)?;
        _.components.items[idx].revision = next_rev;
        _.components.items[idx].updated_at_ms = updated_at_ms;

        _.recordEdit(
            kind, name, .Patch,
            true, prev_enabled, prev_rev, prev_copy.asSlice(),
            next_rev, _.components.items[idx].content.asSlice(),
            if (reason.len > 0) reason else "patch_component",
            updated_at_ms,
        )?;
        _.spec_version += 1;
        return next_rev;
    }

    /// Enables or disables a component without discarding its content.
    pub fn setComponentEnabled(
        *_,
        kind: HarnessComponentKind,
        name: []const u8,
        enabled: bool,
        updated_at_ms: i64,
    ): void! {
        let key = buildComponentKey(_.alloc, kind, name)?;
        defer key.deinit();
        const idx = _.comp_index.get(key.asSlice()) orelse return HarnessSpecError.ComponentNotFound;

        const prev_enabled = _.components.items[idx].enabled;
        const prev_rev = _.components.items[idx].revision;
        const next_rev = prev_rev + 1;
        _.components.items[idx].enabled = enabled;
        _.components.items[idx].revision = next_rev;
        _.components.items[idx].updated_at_ms = updated_at_ms;

        _.recordEdit(
            kind, name, .Toggle,
            true, prev_enabled, prev_rev, _.components.items[idx].content.asSlice(),
            next_rev, _.components.items[idx].content.asSlice(),
            if (enabled) "enable_component" else "disable_component",
            updated_at_ms,
        )?;
        _.spec_version += 1;
    }

    /// Removes a component entry and records its previous state so rollback remains possible.
    pub fn removeComponent(
        *_,
        kind: HarnessComponentKind,
        name: []const u8,
        updated_at_ms: i64,
    ): bool! {
        const idx = _.findComponentIdx(kind, name) orelse return false;

        let prev_copy = dupBytes(_.alloc, _.components.items[idx].content.asSlice())?;
        defer prev_copy.deinit();
        const prev_rev = _.components.items[idx].revision;
        const prev_enabled = _.components.items[idx].enabled;

        _.components.items[idx].deinit();
        * = _.components.orderedRemove(idx);
        _.rebuildComponentIndex()?;

        _.recordEdit(
            kind, name, .Remove,
            true, prev_enabled, prev_rev, prev_copy.asSlice(),
            0, "", "remove_component", updated_at_ms,
        )?;
        _.spec_version += 1;
        return true;
    }

    pub fn getComponent(kind: HarnessComponentKind, name: []const u8): SpecComponentEntry? {
        const idx = _.findComponentIdx(kind, name) orelse return null;
        return _.components.items[idx].toView();
    }

    pub fn listByKind(alloc: std.mem.Allocator, kind: HarnessComponentKind): SpecComponentList! {
        let out = SpecComponentList.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            if (_.components.items[i].kind == kind) {
                out.entries.push(_.components.items[i].toView()) catch return HarnessSpecError.OutOfMemory;
            }
        }
        return move out;
    }

    pub fn getEditRecord(index: usize): SpecEditRecord? {
        if (index >= _.edit_log.items.len) return null;
        return _.edit_log.items[index].toView();
    }

    fn applyRollbackFromRecord(*_, rec_idx: usize, updated_at_ms: i64): void! {
        const kind = _.edit_log.items[rec_idx].kind;
        let target_name = dupStr(_.alloc, _.edit_log.items[rec_idx].name.asSlice())?;
        defer target_name.deinit();
        let restored_content = dupBytes(_.alloc, _.edit_log.items[rec_idx].prev_content.asSlice())?;
        defer restored_content.deinit();
        const prev_existed = _.edit_log.items[rec_idx].prev_existed;
        const prev_enabled = _.edit_log.items[rec_idx].prev_enabled;
        const prev_rev = _.edit_log.items[rec_idx].prev_revision;

        if (!prev_existed) {
            if (cur_idx := _.findComponentIdx(kind, target_name.asSlice())) {
                let cur_copy = dupBytes(_.alloc, _.components.items[cur_idx].content.asSlice())?;
                defer cur_copy.deinit();
                const cur_rev = _.components.items[cur_idx].revision;
                const cur_enabled = _.components.items[cur_idx].enabled;
                _.components.items[cur_idx].deinit();
                * = _.components.orderedRemove(cur_idx);
                _.rebuildComponentIndex()?;
                _.recordEdit(
                    kind, target_name.asSlice(), .Rollback,
                    true, cur_enabled, cur_rev, cur_copy.asSlice(),
                    0, "", "rollback_remove", updated_at_ms,
                )?;
            }
            _.spec_version += 1;
            return;
        }

        if (cur_idx := _.findComponentIdx(kind, target_name.asSlice())) {
            let cur_copy = dupBytes(_.alloc, _.components.items[cur_idx].content.asSlice())?;
            defer cur_copy.deinit();
            const cur_rev = _.components.items[cur_idx].revision;
            const cur_enabled = _.components.items[cur_idx].enabled;

            replaceBytes(*_.components.items[cur_idx].content, restored_content.asSlice())?;
            _.components.items[cur_idx].revision = prev_rev;
            _.components.items[cur_idx].enabled = prev_enabled;
            _.components.items[cur_idx].updated_at_ms = updated_at_ms;

            _.recordEdit(
                kind, target_name.asSlice(), .Rollback,
                true, cur_enabled, cur_rev, cur_copy.asSlice(),
                prev_rev, restored_content.asSlice(), "rollback_restore", updated_at_ms,
            )?;
            _.spec_version += 1;
            return;
        }

        let owned_name = dupStr(_.alloc, target_name.asSlice())?;
        errdefer owned_name.deinit();
        let owned_content = dupBytes(_.alloc, restored_content.asSlice())?;
        errdefer owned_content.deinit();
        _.components.push(StoredComponent {
            kind: kind,
            name: move owned_name,
            content: move owned_content,
            revision: if (prev_rev > 0) prev_rev else 1,
            enabled: prev_enabled,
            updated_at_ms: updated_at_ms,
        }) catch return HarnessSpecError.OutOfMemory;
        _.rebuildComponentIndex()?;
        _.recordEdit(
            kind, target_name.asSlice(), .Rollback,
            false, false, 0, "",
            if (prev_rev > 0) prev_rev else 1, restored_content.asSlice(),
            "rollback_recreate", updated_at_ms,
        )?;
        _.spec_version += 1;
    }

    /// Rolls back the most recent non-rollback edit in the audit log.
    pub fn rollbackLastEdit(*_, updated_at_ms: i64): bool! {
        let idx = _.edit_log.items.len;
        while (idx > 0) {
            idx -= 1;
            if (_.edit_log.items[idx].op != .Rollback) {
                _.applyRollbackFromRecord(idx, updated_at_ms)?;
                return true;
            }
        }
        return false;
    }

    /// Rolls back the latest non-rollback edit for a specific `(kind, name)` component.
    pub fn rollbackComponent(
        *_,
        kind: HarnessComponentKind,
        name: []const u8,
        updated_at_ms: i64,
    ): bool! {
        let idx = _.edit_log.items.len;
        while (idx > 0) {
            idx -= 1;
            const rec = &_.edit_log.items[idx];
            if (rec.op != .Rollback && rec.kind == kind && std.mem.eql(u8, rec.name.asSlice(), name)) {
                _.applyRollbackFromRecord(idx, updated_at_ms)?;
                return true;
            }
        }
        return false;
    }

    // ========================================================================
    // 5. Guardrails Integration (Direct Reuse of guardInteraction.cp)
    // ========================================================================

    /// Binds a `GuardRule` (from `guardInteraction.cp`) and mirrors it into the `Guardrails` component slot.
    pub fn bindGuardRule(*_, rule: GuardRule, updated_at_ms: i64): void! {
        if (rule.rule_id.len == 0) return HarnessSpecError.InvalidGuardRule;
        let i: usize = 0;
        while (i < _.bound_guards.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.bound_guards.items[i].rule_id.asSlice(), rule.rule_id)) {
                return HarnessSpecError.DuplicateGuardRule;
            }
        }

        let owned_id = dupStr(_.alloc, rule.rule_id)?;
        errdefer owned_id.deinit();
        let owned_pat = dupStr(_.alloc, if (rule.tool_pattern.len > 0) rule.tool_pattern else "*")?;
        errdefer owned_pat.deinit();
        let owned_arg = dupStr(_.alloc, rule.arg_substring)?;
        errdefer owned_arg.deinit();
        let owned_reason = dupStr(_.alloc, rule.reason)?;
        errdefer owned_reason.deinit();

        _.bound_guards.push(StoredBoundGuardRule {
            rule_id: move owned_id,
            tool_pattern: move owned_pat,
            arg_substring: move owned_arg,
            min_risk: rule.min_risk,
            action: rule.action,
            priority: rule.priority,
            reason: move owned_reason,
        }) catch return HarnessSpecError.OutOfMemory;

        let formatted = formatGuardRuleText(_.alloc, rule)?;
        defer formatted.deinit();
        * = _.setComponent(.Guardrails, rule.rule_id, formatted.asSlice(), true, updated_at_ms)?;
    }

    pub fn removeGuardRule(*_, rule_id: []const u8, updated_at_ms: i64): bool! {
        let i: usize = 0;
        while (i < _.bound_guards.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.bound_guards.items[i].rule_id.asSlice(), rule_id)) {
                _.bound_guards.items[i].deinit();
                * = _.bound_guards.orderedRemove(i);
                * = _.removeComponent(.Guardrails, rule_id, updated_at_ms)?;
                return true;
            }
        }
        return false;
    }

    pub fn getGuardRule(rule_id: []const u8): GuardRule? {
        let i: usize = 0;
        while (i < _.bound_guards.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.bound_guards.items[i].rule_id.asSlice(), rule_id)) {
                return _.bound_guards.items[i].toGuardRule();
            }
        }
        return null;
    }

    /// Exports all enabled bound `GuardRule`s into a live `ToolGuardPipeline` (deduplicated by `rule_id`).
    pub fn syncGuardrailsToPipeline(pipeline: *ToolGuardPipeline): usize! {
        let synced: usize = 0;
        let i: usize = 0;
        while (i < _.bound_guards.items.len) : (i += 1) {
            const rule = _.bound_guards.items[i].toGuardRule();
            if (entry := _.getComponent(.Guardrails, rule.rule_id)) {
                if (!entry.enabled) continue;
            }
            if (pipeline.getRule(rule.rule_id) != null) continue;
            pipeline.addRule(rule)?;
            synced += 1;
        }
        return synced;
    }

    // ========================================================================
    // 6. Plugins Integration (Direct Reuse of pluginKernel.cp)
    // ========================================================================

    /// Binds a `PluginDescriptor` (from `pluginKernel.cp`) with deduplication and mirrors it into `Plugins`.
    pub fn bindPlugin(*_, desc: PluginDescriptor, updated_at_ms: i64): void! {
        if (desc.id.len == 0) return HarnessSpecError.InvalidPluginDescriptor;
        let i: usize = 0;
        while (i < _.bound_plugins.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.bound_plugins.items[i].id.asSlice(), desc.id)) {
                return HarnessSpecError.DuplicatePluginBinding;
            }
        }

        let owned_id = dupStr(_.alloc, desc.id)?;
        errdefer owned_id.deinit();
        let owned_name = dupStr(_.alloc, if (desc.name.len > 0) desc.name else desc.id)?;
        errdefer owned_name.deinit();
        let owned_ver = dupStr(_.alloc, if (desc.version.len > 0) desc.version else "0.1.0")?;
        errdefer owned_ver.deinit();
        let owned_reason = dupStr(_.alloc, desc.default_reason)?;
        errdefer owned_reason.deinit();

        _.bound_plugins.push(StoredBoundPlugin {
            id: move owned_id,
            name: move owned_name,
            version: move owned_ver,
            slot: desc.slot,
            conflict_policy: desc.conflict_policy,
            priority: desc.priority,
            hook_mask: if (desc.hook_mask == 0) HOOK_MASK_ALL else desc.hook_mask,
            default_verdict: desc.default_verdict,
            default_reason: move owned_reason,
        }) catch return HarnessSpecError.OutOfMemory;

        let formatted = formatPluginText(_.alloc, desc)?;
        defer formatted.deinit();
        * = _.setComponent(.Plugins, desc.id, formatted.asSlice(), true, updated_at_ms)?;
    }

    pub fn removePluginBinding(*_, plugin_id: []const u8, updated_at_ms: i64): bool! {
        let i: usize = 0;
        while (i < _.bound_plugins.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.bound_plugins.items[i].id.asSlice(), plugin_id)) {
                _.bound_plugins.items[i].deinit();
                * = _.bound_plugins.orderedRemove(i);
                * = _.removeComponent(.Plugins, plugin_id, updated_at_ms)?;
                return true;
            }
        }
        return false;
    }

    pub fn getBoundPlugin(plugin_id: []const u8): PluginDescriptor? {
        let i: usize = 0;
        while (i < _.bound_plugins.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.bound_plugins.items[i].id.asSlice(), plugin_id)) {
                return _.bound_plugins.items[i].toDescriptor();
            }
        }
        return null;
    }

    /// Registers all enabled bound `PluginDescriptor`s into a live `PluginKernel` (deduplicated by `id`).
    pub fn syncPluginsToKernel(kernel: *PluginKernel): usize! {
        let synced: usize = 0;
        let i: usize = 0;
        while (i < _.bound_plugins.items.len) : (i += 1) {
            const desc = _.bound_plugins.items[i].toDescriptor();
            if (entry := _.getComponent(.Plugins, desc.id)) {
                if (!entry.enabled) continue;
            }
            if (kernel.getPlugin(desc.id) != null) continue;
            kernel.registerPlugin(desc)?;
            synced += 1;
        }
        return synced;
    }

    // ========================================================================
    // 7. Prompt Bundle Assembly & Summary Export
    // ========================================================================

    fn appendSection(out: *OwnedBytes, title: []const u8, kind: HarnessComponentKind): void! {
        let has_any = false;
        let i: usize = 0;
        while (i < _.components.items.len) : (i += 1) {
            const item = &_.components.items[i];
            if (item.kind == kind && item.enabled && item.content.length() > 0) {
                has_any = true;
                break;
            }
        }
        if (!has_any) return;

        if (out.length() > 0) appendBytes(out, "\n")?;
        appendBytes(out, "## ")?;
        appendBytes(out, title)?;
        appendBytes(out, "\n")?;

        i = 0;
        while (i < _.components.items.len) : (i += 1) {
            const item = &_.components.items[i];
            if (item.kind != kind || !item.enabled || item.content.length() == 0) continue;
            appendBytes(out, "### ")?;
            appendBytes(out, item.name.asSlice())?;
            appendBytes(out, "\n")?;
            appendBytes(out, item.content.asSlice())?;
            appendBytes(out, "\n")?;
        }
    }

    /// Assembles enabled components in strict priority order for LLM invocation:
    /// `system_prompt` -> `guardrails` -> `tool_guidance` -> `memory` -> `skills`.
    pub fn renderPromptBundle(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        _.appendSection(*out, "System Prompt", .SystemPrompt)?;
        _.appendSection(*out, "Guardrails", .Guardrails)?;
        _.appendSection(*out, "Tool Guidance", .ToolGuidance)?;
        _.appendSection(*out, "Memory", .Memory)?;
        _.appendSection(*out, "Skills", .Skills)?;
        return move out;
    }

    /// Exports a compact human/AI-readable inventory summary across all 8 Harness2 components.
    pub fn exportSummary(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        appendBytes(*out, "HarnessSpec v")?;
        appendU64(*out, _.spec_version)?;
        appendBytes(*out, " | components=")?;
        appendU64(*out, _.components.items.len as u64)?;
        appendBytes(*out, " | edits=")?;
        appendU64(*out, _.edit_log.items.len as u64)?;
        appendBytes(*out, " | guards=")?;
        appendU64(*out, _.bound_guards.items.len as u64)?;
        appendBytes(*out, " | plugins=")?;
        appendU64(*out, _.bound_plugins.items.len as u64)?;
        appendBytes(*out, "\n")?;

        let k: u8 = 0;
        while (k < 8) : (k += 1) {
            if (kind := HarnessComponentKind.fromU8(k)) {
                let total: u64 = 0;
                let enabled_cnt: u64 = 0;
                let i: usize = 0;
                while (i < _.components.items.len) : (i += 1) {
                    if (_.components.items[i].kind == kind) {
                        total += 1;
                        if (_.components.items[i].enabled) enabled_cnt += 1;
                    }
                }
                appendBytes(*out, "- ")?;
                appendBytes(*out, kind.asLabel())?;
                appendBytes(*out, ": ")?;
                appendU64(*out, enabled_cnt)?;
                appendBytes(*out, "/")?;
                appendU64(*out, total)?;
                appendBytes(*out, " enabled\n")?;
            }
        }
        return move out;
    }
}
