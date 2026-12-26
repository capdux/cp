// Origin: _ref/orca/src/main/runtime/rpc/callers/rpc-method-callers.ts (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/machine-link/callers — Pure-CP Strict-RAII default-deny RPC caller admission registry.
// Enforces role, permission scope, mobile routing, teammate isolation, and multi-tenant boundaries.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap frees).

const std = @import("std");
import { OwnedStr, ManagedVec } from "cap:col";

// ============================================================================
// Errors & Helpers
// ============================================================================

pub err CallerPolicyError {
    OutOfMemory,
    InvalidMethod,
    InvalidRule,
}

fn hasControlByte(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == 0 || c == '\r' || c == '\n' || c == ' ' || c == '\t') return true;
    }
    return false;
}

fn matchMethodPattern(method: []const u8, pattern: []const u8, exact_match: bool): bool {
    if (pattern.len == 0 || method.len == 0) return false;
    if (exact_match) {
        return std.mem.eql(u8, method, pattern);
    }
    if (std.mem.eql(u8, method, pattern)) {
        return true;
    }
    if (method.len > pattern.len && std.mem.startsWith(u8, method, pattern)) {
        if (pattern[pattern.len - 1] == '.') {
            return true;
        }
        return method[pattern.len] == '.';
    }
    return false;
}

// ============================================================================
// Caller Roles, Scopes, Mobile/Teammate Policies & Admission Results
// ============================================================================

pub enum CallerRole: u8 {
    Owner = 0,
    PairedDevice = 1,
    WebWui = 2,
    Cli = 3,
    Phone = 4,
    Teammate = 5,
    Bot = 6,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Owner => "owner",
            .PairedDevice => "paired-device",
            .WebWui => "web-wui",
            .Cli => "cli",
            .Phone => "phone",
            .Teammate => "teammate",
            .Bot => "bot",
        };
    }
}

pub enum RpcPermissionScope: u8 {
    Workspace = 0,
    TerminalRead = 1,
    TerminalWrite = 2,
    ApprovalOnly = 3,
    FileRead = 4,
    FileWrite = 5,
    AccountAdmin = 6,
    HostAdmin = 7,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Workspace => "workspace",
            .TerminalRead => "terminal-read",
            .TerminalWrite => "terminal-write",
            .ApprovalOnly => "approval-only",
            .FileRead => "file-read",
            .FileWrite => "file-write",
            .AccountAdmin => "account-admin",
            .HostAdmin => "host-admin",
        };
    }

    pub fn covers(required: RpcPermissionScope): bool {
        if (_ == required) return true;
        return switch (_) {
            .Workspace => required == .TerminalRead ||
                required == .TerminalWrite ||
                required == .ApprovalOnly ||
                required == .FileRead ||
                required == .FileWrite,
            .TerminalWrite => required == .TerminalRead,
            .FileWrite => required == .FileRead,
            .HostAdmin => required == .AccountAdmin,
            else => false,
        };
    }
}

pub enum PhoneAccess: u8 {
    Refused = 0,
    ExecutionHost = 1,
    ControlPlane = 2,
    ScopedTaskFiles = 3,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Refused => "refused",
            .ExecutionHost => "execution-host",
            .ControlPlane => "control-plane",
            .ScopedTaskFiles => "scoped-task-files",
        };
    }
}

pub enum TeammateAccess: u8 {
    Refused = 0,
    AccountWideRefused = 1,
    Scoped = 2,
    Filtered = 3,
    OwnOnly = 4,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Refused => "refused",
            .AccountWideRefused => "account-wide-refused",
            .Scoped => "scoped",
            .Filtered => "filtered",
            .OwnOnly => "own-only",
        };
    }
}

pub enum AdmissionResult: u8 {
    Allowed = 0,
    DeniedUnknownMethod = 1,
    DeniedRoleRefused = 2,
    DeniedAccountWide = 3,
    DeniedScopeMismatch = 4,
    DeniedCrossTenant = 5,

    pub fn isAllowed(): bool {
        return _ == .Allowed;
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Allowed => "allowed",
            .DeniedUnknownMethod => "denied-unknown-method",
            .DeniedRoleRefused => "denied-role-refused",
            .DeniedAccountWide => "denied-account-wide",
            .DeniedScopeMismatch => "denied-scope-mismatch",
            .DeniedCrossTenant => "denied-cross-tenant",
        };
    }
}

// ============================================================================
// CallerRule & Owned Storage Record
// ============================================================================

pub struct CallerRule {
    pub method_prefix: []const u8 = "",
    pub exact_match: bool = true,
    pub scope: RpcPermissionScope = RpcPermissionScope.Workspace,
    pub allow_web_wui: bool = false,
    pub allow_cli: bool = false,
    pub allow_bot: bool = false,
    pub phone: PhoneAccess = PhoneAccess.Refused,
    pub teammate: TeammateAccess = TeammateAccess.Refused,

    pub fn matchesMethod(method: []const u8): bool {
        return matchMethodPattern(method, _.method_prefix, _.exact_match);
    }
}

struct StoredCallerRule {
    method_pattern: OwnedStr,
    exact_match: bool = true,
    scope: RpcPermissionScope = RpcPermissionScope.Workspace,
    allow_web_wui: bool = false,
    allow_cli: bool = false,
    allow_bot: bool = false,
    phone: PhoneAccess = PhoneAccess.Refused,
    teammate: TeammateAccess = TeammateAccess.Refused,

    fn asPublicRule(): CallerRule {
        return CallerRule {
            method_prefix: _.method_pattern.asSlice(),
            exact_match: _.exact_match,
            scope: _.scope,
            allow_web_wui: _.allow_web_wui,
            allow_cli: _.allow_cli,
            allow_bot: _.allow_bot,
            phone: _.phone,
            teammate: _.teammate,
        };
    }
}

// ============================================================================
// CallerPolicyRegistry — Default-Deny Fail-Closed RPC Admission Engine
// ============================================================================

pub struct CallerPolicyRegistry {
    alloc: std.mem.Allocator,
    rules: ManagedVec<StoredCallerRule>,
    active: bool = true,

    /// Creates an empty default-deny registry (all methods denied until declared).
    pub static fn init(alloc: std.mem.Allocator): CallerPolicyRegistry {
        return CallerPolicyRegistry {
            alloc: alloc,
            rules: ManagedVec<StoredCallerRule>.init(alloc),
            active: true,
        };
    }

    /// Creates a registry pre-populated with safe Capdux/CapCode RPC caller rules.
    pub static fn initDefault(alloc: std.mem.Allocator): CallerPolicyRegistry ! CallerPolicyError {
        let reg = CallerPolicyRegistry.init(alloc);
        errdefer reg.deinit();

        // Terminal read / list
        reg.registerRule(CallerRule {
            method_prefix: "terminal.read",
            exact_match: true,
            scope: RpcPermissionScope.TerminalRead,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Scoped,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "terminal.list",
            exact_match: true,
            scope: RpcPermissionScope.TerminalRead,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Scoped,
        })?;

        // Terminal write / control
        reg.registerRule(CallerRule {
            method_prefix: "terminal.send",
            exact_match: true,
            scope: RpcPermissionScope.TerminalWrite,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Refused,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "terminal.write",
            exact_match: true,
            scope: RpcPermissionScope.TerminalWrite,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Refused,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "terminal.resize",
            exact_match: true,
            scope: RpcPermissionScope.TerminalWrite,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Refused,
        })?;

        // Approvals (including Bot approval flow)
        reg.registerRule(CallerRule {
            method_prefix: "approval.list",
            exact_match: true,
            scope: RpcPermissionScope.ApprovalOnly,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: true,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Refused,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "approval.respond",
            exact_match: true,
            scope: RpcPermissionScope.ApprovalOnly,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: true,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Refused,
        })?;

        // Agent orchestration
        reg.registerRule(CallerRule {
            method_prefix: "agent.prompt",
            exact_match: true,
            scope: RpcPermissionScope.Workspace,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Scoped,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "agent.cancel",
            exact_match: true,
            scope: RpcPermissionScope.Workspace,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Scoped,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "agent.view.switch",
            exact_match: true,
            scope: RpcPermissionScope.Workspace,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ExecutionHost,
            teammate: TeammateAccess.Scoped,
        })?;

        // Workspace inspection & annotations (filtered for teammates, control-plane for phone)
        reg.registerRule(CallerRule {
            method_prefix: "workspace.list",
            exact_match: true,
            scope: RpcPermissionScope.Workspace,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ControlPlane,
            teammate: TeammateAccess.Filtered,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "workspace.diff",
            exact_match: true,
            scope: RpcPermissionScope.Workspace,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ControlPlane,
            teammate: TeammateAccess.Filtered,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "workspace.annotate",
            exact_match: true,
            scope: RpcPermissionScope.Workspace,
            allow_web_wui: true,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.ControlPlane,
            teammate: TeammateAccess.Filtered,
        })?;

        // Account & host administration (Owner/Paired/Cli only; Phone refused, Teammate account-wide refused)
        reg.registerRule(CallerRule {
            method_prefix: "account.switch",
            exact_match: true,
            scope: RpcPermissionScope.AccountAdmin,
            allow_web_wui: false,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.Refused,
            teammate: TeammateAccess.AccountWideRefused,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "account.quota",
            exact_match: true,
            scope: RpcPermissionScope.AccountAdmin,
            allow_web_wui: false,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.Refused,
            teammate: TeammateAccess.AccountWideRefused,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "host.pair",
            exact_match: true,
            scope: RpcPermissionScope.HostAdmin,
            allow_web_wui: false,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.Refused,
            teammate: TeammateAccess.AccountWideRefused,
        })?;
        reg.registerRule(CallerRule {
            method_prefix: "host.revoke",
            exact_match: true,
            scope: RpcPermissionScope.HostAdmin,
            allow_web_wui: false,
            allow_cli: true,
            allow_bot: false,
            phone: PhoneAccess.Refused,
            teammate: TeammateAccess.AccountWideRefused,
        })?;

        return reg;
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.rules.length()) : (i += 1) {
                if (entry := _.rules.atMut(i)) {
                    entry.method_pattern.deinit();
                }
            }
            _.rules.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn ruleCount(): usize {
        return _.rules.length();
    }

    /// Registers or updates a per-method caller policy rule.
    pub fn registerRule(*_, rule: CallerRule): void ! CallerPolicyError {
        if (rule.method_prefix.len == 0 || hasControlByte(rule.method_prefix)) {
            return CallerPolicyError.InvalidMethod;
        }

        // Update in place if an identical (pattern, exact_match) rule already exists.
        let i: usize = 0;
        while (i < _.rules.length()) : (i += 1) {
            if (existing := _.rules.atMut(i)) {
                if (existing.exact_match == rule.exact_match &&
                    std.mem.eql(u8, existing.method_pattern.asSlice(), rule.method_prefix))
                {
                    existing.scope = rule.scope;
                    existing.allow_web_wui = rule.allow_web_wui;
                    existing.allow_cli = rule.allow_cli;
                    existing.allow_bot = rule.allow_bot;
                    existing.phone = rule.phone;
                    existing.teammate = rule.teammate;
                    return;
                }
            }
        }

        _.rules.reserve(1) catch return CallerPolicyError.OutOfMemory;
        let owned_pattern = OwnedStr.fromSlice(_.alloc, rule.method_prefix) catch return CallerPolicyError.OutOfMemory;
        let stored = StoredCallerRule {
            method_pattern: move owned_pattern,
            exact_match: rule.exact_match,
            scope: rule.scope,
            allow_web_wui: rule.allow_web_wui,
            allow_cli: rule.allow_cli,
            allow_bot: rule.allow_bot,
            phone: rule.phone,
            teammate: rule.teammate,
        };
        _.rules.appendAssumeCapacity(move stored);
    }

    /// Looks up the most specific matching rule for `method`.
    /// Exact matches take precedence over prefix matches; among prefix matches, longest wins.
    pub fn findRule(method: []const u8): CallerRule? {
        if (method.len == 0 || hasControlByte(method)) return null;

        let best_prefix_idx: usize? = null;
        let best_prefix_len: usize = 0;
        const items = _.rules.asSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            const entry = items[i];
            const pat = entry.method_pattern.asSlice();
            if (entry.exact_match) {
                if (std.mem.eql(u8, method, pat)) {
                    return entry.asPublicRule();
                }
            } else if (matchMethodPattern(method, pat, false)) {
                if (pat.len > best_prefix_len) {
                    best_prefix_len = pat.len;
                    best_prefix_idx = i;
                }
            }
        }

        if (idx := best_prefix_idx) {
            return items[idx].asPublicRule();
        }
        return null;
    }

    /// Evaluates default-deny fail-closed admission for `(method, role, same_tenant, same_workspace)`.
    pub fn admit(
        method: []const u8,
        role: CallerRole,
        same_tenant: bool,
        same_workspace: bool,
    ): AdmissionResult {
        const rule = _.findRule(method) orelse return AdmissionResult.DeniedUnknownMethod;

        return switch (role) {
            .Owner => {
                if (!same_tenant) return AdmissionResult.DeniedCrossTenant;
                return AdmissionResult.Allowed;
            },
            .PairedDevice => {
                if (!same_tenant) return AdmissionResult.DeniedCrossTenant;
                return AdmissionResult.Allowed;
            },
            .WebWui => {
                if (!rule.allow_web_wui) return AdmissionResult.DeniedRoleRefused;
                if (!same_tenant) return AdmissionResult.DeniedCrossTenant;
                return AdmissionResult.Allowed;
            },
            .Cli => {
                if (!rule.allow_cli) return AdmissionResult.DeniedRoleRefused;
                if (!same_tenant) return AdmissionResult.DeniedCrossTenant;
                return AdmissionResult.Allowed;
            },
            .Bot => {
                if (!rule.allow_bot) return AdmissionResult.DeniedRoleRefused;
                if (!same_tenant) return AdmissionResult.DeniedCrossTenant;
                if (!same_workspace && rule.scope != RpcPermissionScope.ApprovalOnly) {
                    return AdmissionResult.DeniedScopeMismatch;
                }
                return AdmissionResult.Allowed;
            },
            .Phone => {
                return switch (rule.phone) {
                    .Refused => AdmissionResult.DeniedRoleRefused,
                    .ExecutionHost => if (same_tenant) AdmissionResult.Allowed else AdmissionResult.DeniedCrossTenant,
                    .ControlPlane => if (same_tenant) AdmissionResult.Allowed else AdmissionResult.DeniedCrossTenant,
                    .ScopedTaskFiles => {
                        if (!same_tenant) return AdmissionResult.DeniedCrossTenant;
                        if (!same_workspace) return AdmissionResult.DeniedScopeMismatch;
                        return AdmissionResult.Allowed;
                    },
                };
            },
            .Teammate => {
                return switch (rule.teammate) {
                    .AccountWideRefused => AdmissionResult.DeniedAccountWide,
                    .Refused => AdmissionResult.DeniedRoleRefused,
                    .Filtered => if (same_tenant) AdmissionResult.Allowed else AdmissionResult.DeniedCrossTenant,
                    .Scoped => {
                        if (!same_tenant) return AdmissionResult.DeniedCrossTenant;
                        if (!same_workspace) return AdmissionResult.DeniedScopeMismatch;
                        return AdmissionResult.Allowed;
                    },
                    .OwnOnly => {
                        if (!same_tenant) return AdmissionResult.DeniedCrossTenant;
                        if (!same_workspace) return AdmissionResult.DeniedScopeMismatch;
                        return AdmissionResult.Allowed;
                    },
                };
            },
        };
    }

    /// Evaluates admission and additionally verifies that `granted_scope` covers the rule's required scope.
    pub fn admitWithScope(
        method: []const u8,
        role: CallerRole,
        granted_scope: RpcPermissionScope,
        same_tenant: bool,
        same_workspace: bool,
    ): AdmissionResult {
        const base = _.admit(method, role, same_tenant, same_workspace);
        if (base != AdmissionResult.Allowed) return base;
        const rule = _.findRule(method) orelse return AdmissionResult.DeniedUnknownMethod;
        if (!granted_scope.covers(rule.scope)) {
            return AdmissionResult.DeniedScopeMismatch;
        }
        return AdmissionResult.Allowed;
    }
}
