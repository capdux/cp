// @cap/sandbox-policy — Pure-CP Codex-style command & workspace sandbox/approval policy engine.
// Designed for multi-tenant coding agents (CapCode & CapClaw).
// Zero external C/FFI deps, deterministic `~init()` RAII cleanup.

const std = @import("std");
import { ManagedVec } from "cap:col";

// ============================================================================
// Errors, Enums & Decision Types
// ============================================================================

pub err SandboxPolicyError {
    OutOfMemory,
    InvalidPath,
    EmptyCommand,
}

pub enum ApprovalMode {
    Untrusted,
    OnRequest,
    OnFailure,
    Never,
}

pub enum SandboxMode {
    ReadOnly,
    WorkspaceWrite,
    DangerFullAccess,
}

pub enum CommandRisk {
    ReadOnlySafe,
    WorkspaceMutating,
    NetworkAccess,
    PrivilegedOrDestructive,
    ShellCompoundUnknown,
}

pub enum PolicyAction {
    Allow,
    RequireApproval,
    Deny,
}

pub struct PolicyDecision {
    action: PolicyAction,
    risk: CommandRisk,
    reason: []const u8,
}

pub fn approvalModeToString(mode: ApprovalMode): []const u8 {
    return switch (mode) {
        ApprovalMode.Untrusted => "untrusted",
        ApprovalMode.OnRequest => "on-request",
        ApprovalMode.OnFailure => "on-failure",
        ApprovalMode.Never => "never",
    };
}

pub fn sandboxModeToString(mode: SandboxMode): []const u8 {
    return switch (mode) {
        SandboxMode.ReadOnly => "read-only",
        SandboxMode.WorkspaceWrite => "workspace-write",
        SandboxMode.DangerFullAccess => "danger-full-access",
    };
}

pub fn commandRiskToString(risk: CommandRisk): []const u8 {
    return switch (risk) {
        CommandRisk.ReadOnlySafe => "read-only-safe",
        CommandRisk.WorkspaceMutating => "workspace-mutating",
        CommandRisk.NetworkAccess => "network-access",
        CommandRisk.PrivilegedOrDestructive => "privileged-or-destructive",
        CommandRisk.ShellCompoundUnknown => "shell-compound-unknown",
    };
}

pub fn policyActionToString(action: PolicyAction): []const u8 {
    return switch (action) {
        PolicyAction.Allow => "allow",
        PolicyAction.RequireApproval => "require-approval",
        PolicyAction.Deny => "deny",
    };
}

// ============================================================================
// Lexical Path Normalization (Zero-FFI, NUL-safe, `..` traversal safe)
// ============================================================================

const MAX_PATH_BUF: usize = 2048;
const MAX_PATH_SEGS: usize = 128;

fn hasNulByte(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == 0) return true;
        i += 1;
    }
    return false;
}

/// Normalizes a POSIX path lexically into caller-provided `out_buf`.
/// Collapses `.` and `..`, removes duplicate slashes, preserves leading `/` or `~`,
/// and rejects empty strings or NUL bytes.
fn normalizePathInto(raw_path: []const u8, out_buf: []u8): ([]const u8)! {
    if (raw_path.len == 0 || hasNulByte(raw_path)) {
        return SandboxPolicyError.InvalidPath;
    }

    const is_abs = raw_path[0] == '/';
    const is_tilde = !is_abs && raw_path[0] == '~' && (raw_path.len == 1 || raw_path[1] == '/');

    let segs: [MAX_PATH_SEGS][]const u8 = undefined;
    let seg_count: usize = 0;

    let i: usize = 0;
    if (is_tilde) {
        i = 1;
        while (i < raw_path.len && raw_path[i] == '/') {
            i += 1;
        }
    }

    while (i < raw_path.len) {
        while (i < raw_path.len && raw_path[i] == '/') {
            i += 1;
        }
        if (i >= raw_path.len) break;
        const start = i;
        while (i < raw_path.len && raw_path[i] != '/') {
            i += 1;
        }
        const seg = raw_path[start..i];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        }
        if (std.mem.eql(u8, seg, "..")) {
            if (seg_count > 0 && !std.mem.eql(u8, segs[seg_count - 1], "..")) {
                seg_count -= 1;
            } else if (!is_abs && !is_tilde) {
                if (seg_count >= MAX_PATH_SEGS) return SandboxPolicyError.InvalidPath;
                segs[seg_count] = "..";
                seg_count += 1;
            }
            // For absolute or `~` paths, `..` at root clamps at root.
            continue;
        }
        if (seg_count >= MAX_PATH_SEGS) return SandboxPolicyError.InvalidPath;
        segs[seg_count] = seg;
        seg_count += 1;
    }

    let pos: usize = 0;
    if (is_abs) {
        if (pos >= out_buf.len) return SandboxPolicyError.InvalidPath;
        out_buf[pos] = '/';
        pos += 1;
    } else if (is_tilde) {
        if (pos >= out_buf.len) return SandboxPolicyError.InvalidPath;
        out_buf[pos] = '~';
        pos += 1;
    }

    if (seg_count == 0) {
        if (!is_abs && !is_tilde) {
            if (pos >= out_buf.len) return SandboxPolicyError.InvalidPath;
            out_buf[pos] = '.';
            pos += 1;
        }
        return out_buf[0..pos];
    }

    let k: usize = 0;
    while (k < seg_count) {
        if (k > 0 || is_tilde) {
            if (pos >= out_buf.len) return SandboxPolicyError.InvalidPath;
            out_buf[pos] = '/';
            pos += 1;
        }
        const s = segs[k];
        if (pos + s.len > out_buf.len) return SandboxPolicyError.InvalidPath;
        std.mem.copyForwards(u8, out_buf[pos .. pos + s.len], s);
        pos += s.len;
        k += 1;
    }

    return out_buf[0..pos];
}

fn allocBytes(alloc: std.mem.Allocator, n: usize): ([]u8)! {
    return unsafe { alloc.alloc(u8, n) } catch return SandboxPolicyError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    unsafe {
        alloc.free(s);
    }
}

/// Allocates and returns a lexically normalized copy of `raw_path`.
pub fn normalizePath(alloc: std.mem.Allocator, raw_path: []const u8): ([]u8)! {
    let tmp: [MAX_PATH_BUF]u8 = undefined;
    const norm = normalizePathInto(raw_path, tmp[0..])?;
    const copy = allocBytes(alloc, norm.len)?;
    std.mem.copyForwards(u8, copy, norm);
    return copy;
}

/// Resolves `target_path` relative to `workspace_root` (if relative) and lexically normalizes it.
fn resolveTargetPathInto(workspace_root: []const u8, target_path: []const u8, out_buf: []u8): ([]const u8)! {
    if (target_path.len == 0 || hasNulByte(target_path)) {
        return SandboxPolicyError.InvalidPath;
    }
    const is_abs = target_path[0] == '/';
    const is_tilde = target_path[0] == '~' && (target_path.len == 1 || target_path[1] == '/');
    if (is_abs || is_tilde) {
        return normalizePathInto(target_path, out_buf);
    }

    // Relative path: join workspace_root + "/" + target_path, then normalize.
    let joined: [MAX_PATH_BUF]u8 = undefined;
    if (workspace_root.len + 1 + target_path.len > joined.len) {
        return SandboxPolicyError.InvalidPath;
    }
    std.mem.copyForwards(u8, joined[0..workspace_root.len], workspace_root);
    joined[workspace_root.len] = '/';
    std.mem.copyForwards(u8, joined[workspace_root.len + 1 .. workspace_root.len + 1 + target_path.len], target_path);
    return normalizePathInto(joined[0 .. workspace_root.len + 1 + target_path.len], out_buf);
}

/// Returns true iff normalized `path` is equal to or strictly inside normalized `root`.
/// Enforces segment boundary so `/workspace/app2` does NOT match `/workspace/app`.
pub fn isPathWithinRoot(path: []const u8, root: []const u8): bool {
    if (root.len == 0 || path.len == 0) return false;
    if (std.mem.eql(u8, root, "/")) {
        return path[0] == '/';
    }
    if (std.mem.eql(u8, path, root)) {
        return true;
    }
    if (path.len > root.len && std.mem.startsWith(u8, path, root) && path[root.len] == '/') {
        return true;
    }
    return false;
}

fn containsPathSegmentSequence(path: []const u8, pattern: []const u8): bool {
    if (pattern.len == 0 || path.len < pattern.len) return false;
    if (std.mem.eql(u8, path, pattern)) return true;

    let i: usize = 0;
    const limit = path.len - pattern.len;
    while (i <= limit) {
        const at_start_boundary = (i == 0) || (path[i - 1] == '/');
        if (at_start_boundary && std.mem.eql(u8, path[i .. i + pattern.len], pattern)) {
            const after = i + pattern.len;
            const at_end_boundary = (after == path.len) || (path[after] == '/');
            if (at_end_boundary) {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

fn matchesProtectedPath(normalized_path: []const u8, workspace_root: []const u8, protected_pattern: []const u8): bool {
    if (protected_pattern.len == 0) return false;

    // Absolute protected path (e.g. `/etc`, `/root/.ssh`)
    if (protected_pattern[0] == '/') {
        return isPathWithinRoot(normalized_path, protected_pattern);
    }

    // Home-relative protected path (e.g. `~/.ssh`)
    if (protected_pattern[0] == '~' && (protected_pattern.len == 1 || protected_pattern[1] == '/')) {
        if (isPathWithinRoot(normalized_path, protected_pattern)) {
            return true;
        }
        // Also match `/home/<user>/.ssh` or `/root/.ssh` for `~/.ssh`
        if (protected_pattern.len > 2 && protected_pattern[1] == '/') {
            const tail = protected_pattern[2..];
            if (containsPathSegmentSequence(normalized_path, tail)) {
                return true;
            }
        }
        return false;
    }

    // Relative protected path (e.g. `.git/hooks`, `.env`)
    let joined_buf: [MAX_PATH_BUF]u8 = undefined;
    const resolved_opt = resolveTargetPathInto(workspace_root, protected_pattern, joined_buf[0..]) catch null;
    if (resolved_prot := resolved_opt) {
        if (isPathWithinRoot(normalized_path, resolved_prot)) {
            return true;
        }
    }

    // Also protect nested occurrences inside any subdirectory (e.g. `packages/app/.env`, `sub/.git/hooks/pre-commit`)
    return containsPathSegmentSequence(normalized_path, protected_pattern);
}

// ============================================================================
// SandboxPolicy (Multi-Tenant Policy Container with `~init()` RAII)
// ============================================================================

pub struct SandboxPolicy {
    alloc: std.mem.Allocator,
    sandbox_mode: SandboxMode,
    approval_mode: ApprovalMode,
    workspace_root: []u8,
    writable_roots: ManagedVec<[]u8>,
    protected_paths: ManagedVec<[]u8>,
    allow_prefixes: ManagedVec<[]u8>,
    deny_prefixes: ManagedVec<[]u8>,
    allow_network: bool = false,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        workspace_root: []const u8,
        sandbox_mode: SandboxMode,
        approval_mode: ApprovalMode,
    ): SandboxPolicy! {
        const norm_root = normalizePath(alloc, workspace_root)?;
        let policy = SandboxPolicy {
            alloc: alloc,
            sandbox_mode: sandbox_mode,
            approval_mode: approval_mode,
            workspace_root: norm_root,
            writable_roots: ManagedVec<[]u8>.init(alloc),
            protected_paths: ManagedVec<[]u8>.init(alloc),
            allow_prefixes: ManagedVec<[]u8>.init(alloc),
            deny_prefixes: ManagedVec<[]u8>.init(alloc),
        };
        errdefer policy.deinit();

        // Seed standard protected paths
        policy.addProtectedPath(".git/hooks")?;
        policy.addProtectedPath(".env")?;
        policy.addProtectedPath("/etc")?;
        policy.addProtectedPath("~/.ssh")?;

        return policy;
    }

    ~init() {
        if (_.active) {
            freeBytes(_.alloc, _.workspace_root);

            let i: usize = 0;
            while (i < _.writable_roots.items.len) {
                freeBytes(_.alloc, _.writable_roots.items[i]);
                i += 1;
            }
            _.writable_roots.deinit();

            i = 0;
            while (i < _.protected_paths.items.len) {
                freeBytes(_.alloc, _.protected_paths.items[i]);
                i += 1;
            }
            _.protected_paths.deinit();

            i = 0;
            while (i < _.allow_prefixes.items.len) {
                freeBytes(_.alloc, _.allow_prefixes.items[i]);
                i += 1;
            }
            _.allow_prefixes.deinit();

            i = 0;
            while (i < _.deny_prefixes.items.len) {
                freeBytes(_.alloc, _.deny_prefixes.items[i]);
                i += 1;
            }
            _.deny_prefixes.deinit();

            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn addWritableRoot(*_, root: []const u8): void! {
        const norm = normalizePath(_.alloc, root)?;
        _.writable_roots.push(norm) catch {
            freeBytes(_.alloc, norm);
            return SandboxPolicyError.OutOfMemory;
        };
    }

    pub fn addProtectedPath(*_, path: []const u8): void! {
        const norm = normalizePath(_.alloc, path)?;
        _.protected_paths.push(norm) catch {
            freeBytes(_.alloc, norm);
            return SandboxPolicyError.OutOfMemory;
        };
    }

    pub fn addAllowPrefix(*_, prefix: []const u8): void! {
        const trimmed = trimAsciiWhitespace(prefix);
        if (trimmed.len == 0) return SandboxPolicyError.EmptyCommand;
        const copy = allocBytes(_.alloc, trimmed.len)?;
        std.mem.copyForwards(u8, copy, trimmed);
        _.allow_prefixes.push(copy) catch {
            freeBytes(_.alloc, copy);
            return SandboxPolicyError.OutOfMemory;
        };
    }

    pub fn addDenyPrefix(*_, prefix: []const u8): void! {
        const trimmed = trimAsciiWhitespace(prefix);
        if (trimmed.len == 0) return SandboxPolicyError.EmptyCommand;
        const copy = allocBytes(_.alloc, trimmed.len)?;
        std.mem.copyForwards(u8, copy, trimmed);
        _.deny_prefixes.push(copy) catch {
            freeBytes(_.alloc, copy);
            return SandboxPolicyError.OutOfMemory;
        };
    }

    pub fn setSandboxMode(*_, mode: SandboxMode) {
        _.sandbox_mode = mode;
    }

    pub fn setApprovalMode(*_, mode: ApprovalMode) {
        _.approval_mode = mode;
    }

    pub fn setAllowNetwork(*_, enabled: bool) {
        _.allow_network = enabled;
    }

    pub fn checkPath(target_path: []const u8, is_write: bool): PolicyDecision {
        return checkPathAccess(_, target_path, is_write);
    }

    pub fn evaluate(cmd: []const u8): PolicyDecision {
        return evaluateCommand(_, cmd);
    }
}

// ============================================================================
// Workspace Path Boundary Guard
// ============================================================================

pub fn checkPathAccess(policy: *const SandboxPolicy, target_path: []const u8, is_write: bool): PolicyDecision {
    if (target_path.len == 0 || hasNulByte(target_path)) {
        return PolicyDecision {
            action: PolicyAction.Deny,
            risk: CommandRisk.PrivilegedOrDestructive,
            reason: "invalid path: empty or contains NUL byte",
        };
    }

    let resolved_buf: [MAX_PATH_BUF]u8 = undefined;
    const resolved = resolveTargetPathInto(policy.workspace_root, target_path, resolved_buf[0..]) catch {
        return PolicyDecision {
            action: PolicyAction.Deny,
            risk: CommandRisk.PrivilegedOrDestructive,
            reason: "invalid path: failed lexical normalization",
        };
    };

    // Protected paths are always guarded regardless of workspace containment
    let p_idx: usize = 0;
    while (p_idx < policy.protected_paths.items.len) {
        if (matchesProtectedPath(resolved, policy.workspace_root, policy.protected_paths.items[p_idx])) {
            return PolicyDecision {
                action: PolicyAction.Deny,
                risk: CommandRisk.PrivilegedOrDestructive,
                reason: if (is_write) "write to protected path is denied" else "read of protected path is denied",
            };
        }
        p_idx += 1;
    }

    // Check containment in workspace_root or extra writable_roots
    let in_allowed_root = isPathWithinRoot(resolved, policy.workspace_root);
    if (!in_allowed_root) {
        let w_idx: usize = 0;
        while (w_idx < policy.writable_roots.items.len) {
            if (isPathWithinRoot(resolved, policy.writable_roots.items[w_idx])) {
                in_allowed_root = true;
                break;
            }
            w_idx += 1;
        }
    }

    return switch (policy.sandbox_mode) {
        SandboxMode.ReadOnly => {
            if (is_write) {
                return PolicyDecision {
                    action: PolicyAction.Deny,
                    risk: CommandRisk.WorkspaceMutating,
                    reason: "sandbox mode ReadOnly denies all writes",
                };
            }
            if (in_allowed_root) {
                return PolicyDecision {
                    action: PolicyAction.Allow,
                    risk: CommandRisk.ReadOnlySafe,
                    reason: "read within workspace allowed",
                };
            }
            return PolicyDecision {
                action: PolicyAction.Deny,
                risk: CommandRisk.PrivilegedOrDestructive,
                reason: "read outside workspace boundary denied",
            };
        },
        SandboxMode.WorkspaceWrite => {
            if (in_allowed_root) {
                return PolicyDecision {
                    action: PolicyAction.Allow,
                    risk: if (is_write) CommandRisk.WorkspaceMutating else CommandRisk.ReadOnlySafe,
                    reason: if (is_write) "write within workspace/writable root allowed" else "read within workspace allowed",
                };
            }
            return PolicyDecision {
                action: PolicyAction.Deny,
                risk: CommandRisk.PrivilegedOrDestructive,
                reason: if (is_write) "write outside workspace boundary denied" else "read outside workspace boundary denied",
            };
        },
        SandboxMode.DangerFullAccess => {
            return PolicyDecision {
                action: PolicyAction.Allow,
                risk: if (is_write) CommandRisk.WorkspaceMutating else CommandRisk.ReadOnlySafe,
                reason: "DangerFullAccess permits path access",
            };
        },
    };
}

// ============================================================================
// Shell Command Lexer & Zero-Allocation Parser
// ============================================================================

const MAX_CMD_SCRATCH: usize = 4096;
const MAX_SEGMENTS: usize = 32;
const MAX_ARGS_PER_SEG: usize = 48;
const MAX_REDIRS_PER_SEG: usize = 8;

struct ParsedSegment {
    argc: usize = 0,
    argv: [MAX_ARGS_PER_SEG][]const u8 = undefined,
    redir_count: usize = 0,
    redir_outputs: [MAX_REDIRS_PER_SEG][]const u8 = undefined,
    followed_by_pipe: bool = false,
}

struct ParsedCommand {
    scratch: [MAX_CMD_SCRATCH]u8 = undefined,
    scratch_pos: usize = 0,
    seg_count: usize = 0,
    segments: [MAX_SEGMENTS]ParsedSegment = undefined,
    has_subshell_or_subst: bool = false,
    has_syntax_error: bool = false,
    has_chain_operator: bool = false,
    has_dangerous_env: bool = false,
    overflowed: bool = false,

    fn pushScratchByte(*_, b: u8): bool {
        if (_.scratch_pos >= _.scratch.len) {
            _.overflowed = true;
            return false;
        }
        _.scratch[_.scratch_pos] = b;
        _.scratch_pos += 1;
        return true;
    }
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn trimAsciiWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn isShellOperatorChar(c: u8): bool {
    return c == '|' || c == '&' || c == ';' || c == '>' || c == '<' || c == '\n';
}

fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] < '0' || s[i] > '9') return false;
        i += 1;
    }
    return true;
}

fn isEnvAssignment(tok: []const u8): bool {
    let eq_idx: usize = 0;
    let found = false;
    let i: usize = 0;
    while (i < tok.len) {
        if (tok[i] == '=') {
            eq_idx = i;
            found = true;
            break;
        }
        i += 1;
    }
    if (!found || eq_idx == 0) return false;
    // Key must start with ASCII letter or '_' and contain only [A-Za-z0-9_]
    const c0 = tok[0];
    if (!((c0 >= 'A' && c0 <= 'Z') || (c0 >= 'a' && c0 <= 'z') || c0 == '_')) {
        return false;
    }
    let k: usize = 1;
    while (k < eq_idx) {
        const c = tok[k];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
        k += 1;
    }
    return true;
}

fn isDangerousEnvAssignment(tok: []const u8): bool {
    return std.mem.startsWith(u8, tok, "LD_PRELOAD=") ||
        std.mem.startsWith(u8, tok, "LD_LIBRARY_PATH=") ||
        std.mem.startsWith(u8, tok, "DYLD_INSERT_LIBRARIES=") ||
        std.mem.startsWith(u8, tok, "BASH_ENV=") ||
        std.mem.startsWith(u8, tok, "ENV=");
}

fn isBenignRedirTarget(target: []const u8): bool {
    return std.mem.eql(u8, target, "/dev/null") ||
        std.mem.eql(u8, target, "&1") ||
        std.mem.eql(u8, target, "&2") ||
        std.mem.eql(u8, target, "-");
}

fn parseShellCommand(cmd: []const u8, out: *ParsedCommand) {
    out.scratch_pos = 0;
    out.seg_count = 0;
    out.has_subshell_or_subst = false;
    out.has_syntax_error = false;
    out.has_chain_operator = false;
    out.has_dangerous_env = false;
    out.overflowed = false;

    out.segments[0] = ParsedSegment {};
    let cur_seg: usize = 0;
    let expect_redir_output = false;
    let expect_redir_input = false;

    let i: usize = 0;
    while (i < cmd.len) {
        // Skip horizontal spaces/tabs
        while (i < cmd.len && (cmd[i] == ' ' || cmd[i] == '\t' || cmd[i] == '\r')) {
            i += 1;
        }
        if (i >= cmd.len) break;

        const c = cmd[i];

        // Comment `#` starts comment when at token boundary
        if (c == '#') {
            while (i < cmd.len && cmd[i] != '\n') {
                i += 1;
            }
            continue;
        }

        // Subshell grouping `(` or `)`
        if (c == '(' || c == ')') {
            out.has_subshell_or_subst = true;
            i += 1;
            continue;
        }

        // Command separators: `|`, `||`, `&&`, `&`, `;`, `\n`
        if (c == '|' || c == '&' || c == ';' || c == '\n') {
            // Check `&>` or `&>>` redirection
            if (c == '&' && i + 1 < cmd.len && cmd[i + 1] == '>') {
                i += 2;
                if (i < cmd.len && cmd[i] == '>') i += 1;
                expect_redir_output = true;
                continue;
            }

            let is_pipe = false;
            if (c == '|') {
                if (i + 1 < cmd.len && cmd[i + 1] == '|') {
                    i += 2;
                    out.has_chain_operator = true;
                } else {
                    i += 1;
                    is_pipe = true;
                    out.has_chain_operator = true;
                }
            } else if (c == '&') {
                if (i + 1 < cmd.len && cmd[i + 1] == '&') {
                    i += 2;
                } else {
                    i += 1;
                }
                out.has_chain_operator = true;
            } else {
                i += 1;
                out.has_chain_operator = true;
            }

            if (out.segments[cur_seg].argc > 0 || out.segments[cur_seg].redir_count > 0) {
                out.segments[cur_seg].followed_by_pipe = is_pipe;
                if (cur_seg + 1 >= MAX_SEGMENTS) {
                    out.overflowed = true;
                    return;
                }
                cur_seg += 1;
                out.segments[cur_seg] = ParsedSegment {};
            }
            expect_redir_output = false;
            expect_redir_input = false;
            continue;
        }

        // Redirection operators: `>`, `>>`, `>|`, `>&`, `<`, `<<`, `<(`, `>(`
        if (c == '>' || c == '<') {
            if (i + 1 < cmd.len && cmd[i + 1] == '(') {
                out.has_subshell_or_subst = true;
                i += 2;
                continue;
            }
            if (c == '>') {
                i += 1;
                if (i < cmd.len && (cmd[i] == '>' || cmd[i] == '|')) {
                    i += 1;
                } else if (i < cmd.len && cmd[i] == '&') {
                    // e.g. `>&2`
                    i += 1;
                    while (i < cmd.len && !isAsciiSpace(cmd[i]) && !isShellOperatorChar(cmd[i])) {
                        i += 1;
                    }
                    continue;
                }
                expect_redir_output = true;
                continue;
            } else {
                i += 1;
                if (i < cmd.len && cmd[i] == '<') {
                    i += 1;
                }
                expect_redir_input = true;
                continue;
            }
        }

        // Read a single word token (handling quotes, escapes, `$()`, backticks)
        const tok_start = out.scratch_pos;
        let saw_quote = false;
        while (i < cmd.len && !isAsciiSpace(cmd[i]) && !isShellOperatorChar(cmd[i])) {
            const ch = cmd[i];

            if (ch == '\'') {
                saw_quote = true;
                i += 1;
                let closed = false;
                while (i < cmd.len) {
                    if (cmd[i] == '\'') {
                        closed = true;
                        i += 1;
                        break;
                    }
                    if (!out.pushScratchByte(cmd[i])) return;
                    i += 1;
                }
                if (!closed) {
                    out.has_syntax_error = true;
                    return;
                }
                continue;
            }

            if (ch == '"') {
                saw_quote = true;
                i += 1;
                let closed = false;
                while (i < cmd.len) {
                    const dc = cmd[i];
                    if (dc == '"') {
                        closed = true;
                        i += 1;
                        break;
                    }
                    if (dc == '\\' && i + 1 < cmd.len) {
                        const nxt = cmd[i + 1];
                        if (nxt == '"' || nxt == '\\' || nxt == '$' || nxt == '`') {
                            if (!out.pushScratchByte(nxt)) return;
                            i += 2;
                            continue;
                        }
                    }
                    if (dc == '$' && i + 1 < cmd.len && cmd[i + 1] == '(') {
                        out.has_subshell_or_subst = true;
                    }
                    if (dc == '`') {
                        out.has_subshell_or_subst = true;
                    }
                    if (!out.pushScratchByte(dc)) return;
                    i += 1;
                }
                if (!closed) {
                    out.has_syntax_error = true;
                    return;
                }
                continue;
            }

            if (ch == '\\') {
                if (i + 1 < cmd.len) {
                    if (!out.pushScratchByte(cmd[i + 1])) return;
                    i += 2;
                    continue;
                }
                i += 1;
                continue;
            }

            if (ch == '$' && i + 1 < cmd.len && cmd[i + 1] == '(') {
                out.has_subshell_or_subst = true;
            }
            if (ch == '`') {
                out.has_subshell_or_subst = true;
            }

            if (!out.pushScratchByte(ch)) return;
            i += 1;
        }

        const tok = out.scratch[tok_start..out.scratch_pos];

        // Check for fd-prefixed redirection like `2>` or `1>>` or `2>&1`
        if (!saw_quote && isAllDigits(tok) && i < cmd.len && (cmd[i] == '>' || cmd[i] == '<')) {
            // Do not add fd number to argv; next loop iteration parses the `>` / `<`
            continue;
        }

        if (expect_redir_output) {
            expect_redir_output = false;
            if (!isBenignRedirTarget(tok)) {
                if (out.segments[cur_seg].redir_count < MAX_REDIRS_PER_SEG) {
                    out.segments[cur_seg].redir_outputs[out.segments[cur_seg].redir_count] = tok;
                    out.segments[cur_seg].redir_count += 1;
                } else {
                    out.overflowed = true;
                    return;
                }
            }
            continue;
        }

        if (expect_redir_input) {
            expect_redir_input = false;
            continue;
        }

        if (out.segments[cur_seg].argc < MAX_ARGS_PER_SEG) {
            out.segments[cur_seg].argv[out.segments[cur_seg].argc] = tok;
            out.segments[cur_seg].argc += 1;
        } else {
            out.overflowed = true;
            return;
        }
    }

    if (out.segments[cur_seg].argc > 0 || out.segments[cur_seg].redir_count > 0) {
        out.seg_count = cur_seg + 1;
    } else {
        out.seg_count = cur_seg;
    }
}

// ============================================================================
// Command Risk Classifier
// ============================================================================

fn riskSeverity(r: CommandRisk): u8 {
    return switch (r) {
        CommandRisk.ReadOnlySafe => 0,
        CommandRisk.WorkspaceMutating => 1,
        CommandRisk.NetworkAccess => 2,
        CommandRisk.ShellCompoundUnknown => 3,
        CommandRisk.PrivilegedOrDestructive => 4,
    };
}

fn maxRisk(a: CommandRisk, b: CommandRisk): CommandRisk {
    if (riskSeverity(b) > riskSeverity(a)) return b;
    return a;
}

fn baseCmdName(raw: []const u8): []const u8 {
    // Strip path prefix like `/usr/bin/git` -> `git`
    let last_slash: usize = 0;
    let found = false;
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '/') {
            last_slash = i;
            found = true;
        }
        i += 1;
    }
    if (found && last_slash + 1 < raw.len) {
        return raw[last_slash + 1 ..];
    }
    return raw;
}

fn isShellInterpreter(name: []const u8): bool {
    return std.mem.eql(u8, name, "sh") ||
        std.mem.eql(u8, name, "bash") ||
        std.mem.eql(u8, name, "zsh") ||
        std.mem.eql(u8, name, "dash") ||
        std.mem.eql(u8, name, "ash") ||
        std.mem.eql(u8, name, "ksh") ||
        std.mem.eql(u8, name, "fish") ||
        std.mem.eql(u8, name, "sudo") ||
        std.mem.eql(u8, name, "su") ||
        std.mem.eql(u8, name, "python") ||
        std.mem.eql(u8, name, "python3") ||
        std.mem.eql(u8, name, "perl") ||
        std.mem.eql(u8, name, "ruby") ||
        std.mem.eql(u8, name, "node");
}

fn isNetworkFetcher(name: []const u8): bool {
    return std.mem.eql(u8, name, "curl") ||
        std.mem.eql(u8, name, "wget") ||
        std.mem.eql(u8, name, "fetch") ||
        std.mem.eql(u8, name, "http");
}

fn isAlwaysPrivilegedOrDestructive(name: []const u8): bool {
    if (std.mem.startsWith(u8, name, "mkfs")) return true;
    return std.mem.eql(u8, name, "sudo") ||
        std.mem.eql(u8, name, "su") ||
        std.mem.eql(u8, name, "doas") ||
        std.mem.eql(u8, name, "pkexec") ||
        std.mem.eql(u8, name, "chroot") ||
        std.mem.eql(u8, name, "nsenter") ||
        std.mem.eql(u8, name, "mount") ||
        std.mem.eql(u8, name, "umount") ||
        std.mem.eql(u8, name, "dd") ||
        std.mem.eql(u8, name, "fdisk") ||
        std.mem.eql(u8, name, "parted") ||
        std.mem.eql(u8, name, "wipefs") ||
        std.mem.eql(u8, name, "shred") ||
        std.mem.eql(u8, name, "shutdown") ||
        std.mem.eql(u8, name, "reboot") ||
        std.mem.eql(u8, name, "halt") ||
        std.mem.eql(u8, name, "poweroff") ||
        std.mem.eql(u8, name, "iptables") ||
        std.mem.eql(u8, name, "nft") ||
        std.mem.eql(u8, name, "ufw") ||
        std.mem.eql(u8, name, "systemctl") ||
        std.mem.eql(u8, name, "useradd") ||
        std.mem.eql(u8, name, "userdel") ||
        std.mem.eql(u8, name, "usermod") ||
        std.mem.eql(u8, name, "passwd") ||
        std.mem.eql(u8, name, "visudo");
}

fn isSimpleReadOnlyCmd(name: []const u8): bool {
    return std.mem.eql(u8, name, "ls") ||
        std.mem.eql(u8, name, "ll") ||
        std.mem.eql(u8, name, "dir") ||
        std.mem.eql(u8, name, "tree") ||
        std.mem.eql(u8, name, "cat") ||
        std.mem.eql(u8, name, "head") ||
        std.mem.eql(u8, name, "tail") ||
        std.mem.eql(u8, name, "less") ||
        std.mem.eql(u8, name, "more") ||
        std.mem.eql(u8, name, "nl") ||
        std.mem.eql(u8, name, "tac") ||
        std.mem.eql(u8, name, "rev") ||
        std.mem.eql(u8, name, "rg") ||
        std.mem.eql(u8, name, "grep") ||
        std.mem.eql(u8, name, "egrep") ||
        std.mem.eql(u8, name, "fgrep") ||
        std.mem.eql(u8, name, "ag") ||
        std.mem.eql(u8, name, "wc") ||
        std.mem.eql(u8, name, "pwd") ||
        std.mem.eql(u8, name, "echo") ||
        std.mem.eql(u8, name, "printf") ||
        std.mem.eql(u8, name, "which") ||
        std.mem.eql(u8, name, "whereis") ||
        std.mem.eql(u8, name, "type") ||
        std.mem.eql(u8, name, "stat") ||
        std.mem.eql(u8, name, "file") ||
        std.mem.eql(u8, name, "readlink") ||
        std.mem.eql(u8, name, "realpath") ||
        std.mem.eql(u8, name, "basename") ||
        std.mem.eql(u8, name, "dirname") ||
        std.mem.eql(u8, name, "id") ||
        std.mem.eql(u8, name, "whoami") ||
        std.mem.eql(u8, name, "uname") ||
        std.mem.eql(u8, name, "date") ||
        std.mem.eql(u8, name, "env") ||
        std.mem.eql(u8, name, "printenv") ||
        std.mem.eql(u8, name, "true") ||
        std.mem.eql(u8, name, "false") ||
        std.mem.eql(u8, name, "test") ||
        std.mem.eql(u8, name, "[") ||
        std.mem.eql(u8, name, "diff") ||
        std.mem.eql(u8, name, "cmp") ||
        std.mem.eql(u8, name, "comm") ||
        std.mem.eql(u8, name, "sort") ||
        std.mem.eql(u8, name, "uniq") ||
        std.mem.eql(u8, name, "cut") ||
        std.mem.eql(u8, name, "tr") ||
        std.mem.eql(u8, name, "jq") ||
        std.mem.eql(u8, name, "md5sum") ||
        std.mem.eql(u8, name, "sha256sum") ||
        std.mem.eql(u8, name, "sha1sum") ||
        std.mem.eql(u8, name, "du") ||
        std.mem.eql(u8, name, "df") ||
        std.mem.eql(u8, name, "ps") ||
        std.mem.eql(u8, name, "uptime");
}

fn isNetworkCmd(name: []const u8): bool {
    return std.mem.eql(u8, name, "curl") ||
        std.mem.eql(u8, name, "wget") ||
        std.mem.eql(u8, name, "fetch") ||
        std.mem.eql(u8, name, "http") ||
        std.mem.eql(u8, name, "ssh") ||
        std.mem.eql(u8, name, "scp") ||
        std.mem.eql(u8, name, "sftp") ||
        std.mem.eql(u8, name, "nc") ||
        std.mem.eql(u8, name, "ncat") ||
        std.mem.eql(u8, name, "netcat") ||
        std.mem.eql(u8, name, "socat") ||
        std.mem.eql(u8, name, "telnet") ||
        std.mem.eql(u8, name, "ftp") ||
        std.mem.eql(u8, name, "dig") ||
        std.mem.eql(u8, name, "nslookup") ||
        std.mem.eql(u8, name, "ping") ||
        std.mem.eql(u8, name, "traceroute") ||
        std.mem.eql(u8, name, "whois") ||
        std.mem.eql(u8, name, "apt") ||
        std.mem.eql(u8, name, "apt-get") ||
        std.mem.eql(u8, name, "yum") ||
        std.mem.eql(u8, name, "dnf") ||
        std.mem.eql(u8, name, "brew") ||
        std.mem.eql(u8, name, "apk");
}

fn isWorkspaceMutatingCmd(name: []const u8): bool {
    return std.mem.eql(u8, name, "mkdir") ||
        std.mem.eql(u8, name, "rmdir") ||
        std.mem.eql(u8, name, "touch") ||
        std.mem.eql(u8, name, "cp") ||
        std.mem.eql(u8, name, "mv") ||
        std.mem.eql(u8, name, "ln") ||
        std.mem.eql(u8, name, "truncate") ||
        std.mem.eql(u8, name, "tee") ||
        std.mem.eql(u8, name, "patch") ||
        std.mem.eql(u8, name, "tar") ||
        std.mem.eql(u8, name, "unzip") ||
        std.mem.eql(u8, name, "zip") ||
        std.mem.eql(u8, name, "gzip") ||
        std.mem.eql(u8, name, "gunzip") ||
        std.mem.eql(u8, name, "zig") ||
        std.mem.eql(u8, name, "cargo") ||
        std.mem.eql(u8, name, "rustc") ||
        std.mem.eql(u8, name, "cap") ||
        std.mem.eql(u8, name, "cpc") ||
        std.mem.eql(u8, name, "make") ||
        std.mem.eql(u8, name, "cmake") ||
        std.mem.eql(u8, name, "ninja") ||
        std.mem.eql(u8, name, "go") ||
        std.mem.eql(u8, name, "python") ||
        std.mem.eql(u8, name, "python3") ||
        std.mem.eql(u8, name, "node") ||
        std.mem.eql(u8, name, "bun") ||
        std.mem.eql(u8, name, "deno") ||
        std.mem.eql(u8, name, "pytest") ||
        std.mem.eql(u8, name, "jest") ||
        std.mem.eql(u8, name, "vitest") ||
        std.mem.eql(u8, name, "npm") ||
        std.mem.eql(u8, name, "yarn") ||
        std.mem.eql(u8, name, "pnpm") ||
        std.mem.eql(u8, name, "pip") ||
        std.mem.eql(u8, name, "pip3");
}

fn isCatastrophicRmTarget(arg: []const u8): bool {
    return std.mem.eql(u8, arg, "/") ||
        std.mem.eql(u8, arg, "/*") ||
        std.mem.eql(u8, arg, "~") ||
        std.mem.eql(u8, arg, "~/") ||
        std.mem.eql(u8, arg, "~/*") ||
        std.mem.eql(u8, arg, "..") ||
        std.mem.eql(u8, arg, "/etc") ||
        std.mem.eql(u8, arg, "/usr") ||
        std.mem.eql(u8, arg, "/var") ||
        std.mem.eql(u8, arg, "/bin") ||
        std.mem.eql(u8, arg, "/sbin") ||
        std.mem.eql(u8, arg, "/boot") ||
        std.mem.eql(u8, arg, "/lib") ||
        std.mem.eql(u8, arg, "/root") ||
        std.mem.eql(u8, arg, "/home") ||
        std.mem.startsWith(u8, arg, "/etc/") ||
        std.mem.startsWith(u8, arg, "/usr/") ||
        std.mem.startsWith(u8, arg, "/bin/") ||
        std.mem.startsWith(u8, arg, "/sbin/");
}

fn classifyRm(argv: []const []const u8, start_idx: usize): CommandRisk {
    let has_recursive = false;
    let has_force = false;
    let has_catastrophic_target = false;

    let i: usize = start_idx + 1;
    while (i < argv.len) {
        const a = argv[i];
        if (std.mem.eql(u8, a, "--no-preserve-root")) {
            return CommandRisk.PrivilegedOrDestructive;
        }
        if (a.len > 1 && a[0] == '-' && a[1] != '-') {
            let k: usize = 1;
            while (k < a.len) {
                if (a[k] == 'r' || a[k] == 'R') has_recursive = true;
                if (a[k] == 'f') has_force = true;
                k += 1;
            }
        } else if (std.mem.eql(u8, a, "--recursive")) {
            has_recursive = true;
        } else if (std.mem.eql(u8, a, "--force")) {
            has_force = true;
        } else {
            if (isCatastrophicRmTarget(a)) {
                has_catastrophic_target = true;
            }
        }
        i += 1;
    }

    if (has_catastrophic_target && (has_recursive || has_force)) {
        return CommandRisk.PrivilegedOrDestructive;
    }
    if (has_catastrophic_target) {
        return CommandRisk.PrivilegedOrDestructive;
    }
    return CommandRisk.WorkspaceMutating;
}

fn classifyChmod(argv: []const []const u8, start_idx: usize): CommandRisk {
    let i: usize = start_idx + 1;
    while (i < argv.len) {
        const a = argv[i];
        if (std.mem.eql(u8, a, "777") ||
            std.mem.eql(u8, a, "0777") ||
            std.mem.eql(u8, a, "a+rwx") ||
            std.mem.eql(u8, a, "+s") ||
            std.mem.eql(u8, a, "u+s") ||
            std.mem.eql(u8, a, "g+s") ||
            std.mem.eql(u8, a, "4755") ||
            std.mem.eql(u8, a, "4777"))
        {
            return CommandRisk.PrivilegedOrDestructive;
        }
        i += 1;
    }
    return CommandRisk.WorkspaceMutating;
}

fn classifyFind(argv: []const []const u8, start_idx: usize): CommandRisk {
    let i: usize = start_idx + 1;
    while (i < argv.len) {
        const a = argv[i];
        if (std.mem.eql(u8, a, "-exec") ||
            std.mem.eql(u8, a, "-execdir") ||
            std.mem.eql(u8, a, "-ok") ||
            std.mem.eql(u8, a, "-okdir"))
        {
            return CommandRisk.ShellCompoundUnknown;
        }
        if (std.mem.eql(u8, a, "-delete") ||
            std.mem.eql(u8, a, "-fprint") ||
            std.mem.eql(u8, a, "-fprintf") ||
            std.mem.eql(u8, a, "-fls"))
        {
            return CommandRisk.WorkspaceMutating;
        }
        i += 1;
    }
    return CommandRisk.ReadOnlySafe;
}

fn classifyGit(argv: []const []const u8, start_idx: usize): CommandRisk {
    // Skip global git flags like `-C <dir>`, `--no-pager`, `-c <k=v>`
    let i: usize = start_idx + 1;
    while (i < argv.len) {
        const a = argv[i];
        if (std.mem.eql(u8, a, "-C") || std.mem.eql(u8, a, "-c") || std.mem.eql(u8, a, "--git-dir") || std.mem.eql(u8, a, "--work-tree")) {
            i += 2;
            continue;
        }
        if (a.len > 0 && a[0] == '-') {
            i += 1;
            continue;
        }
        break;
    }
    if (i >= argv.len) {
        return CommandRisk.ReadOnlySafe;
    }

    const sub = argv[i];
    // Read-only git subcommands
    if (std.mem.eql(u8, sub, "status") ||
        std.mem.eql(u8, sub, "diff") ||
        std.mem.eql(u8, sub, "log") ||
        std.mem.eql(u8, sub, "show") ||
        std.mem.eql(u8, sub, "rev-parse") ||
        std.mem.eql(u8, sub, "describe") ||
        std.mem.eql(u8, sub, "blame") ||
        std.mem.eql(u8, sub, "ls-files") ||
        std.mem.eql(u8, sub, "ls-tree") ||
        std.mem.eql(u8, sub, "cat-file") ||
        std.mem.eql(u8, sub, "shortlog") ||
        std.mem.eql(u8, sub, "grep"))
    {
        return CommandRisk.ReadOnlySafe;
    }

    if (std.mem.eql(u8, sub, "branch")) {
        let j: usize = i + 1;
        while (j < argv.len) {
            if (std.mem.eql(u8, argv[j], "-D")) {
                return CommandRisk.PrivilegedOrDestructive;
            }
            if (std.mem.eql(u8, argv[j], "-d") || std.mem.eql(u8, argv[j], "-m") || std.mem.eql(u8, argv[j], "-M")) {
                return CommandRisk.WorkspaceMutating;
            }
            j += 1;
        }
        return CommandRisk.ReadOnlySafe;
    }

    if (std.mem.eql(u8, sub, "push")) {
        let j: usize = i + 1;
        while (j < argv.len) {
            const a = argv[j];
            if (std.mem.eql(u8, a, "--force") ||
                std.mem.eql(u8, a, "-f") ||
                std.mem.eql(u8, a, "--force-with-lease") ||
                std.mem.eql(u8, a, "--mirror"))
            {
                return CommandRisk.PrivilegedOrDestructive;
            }
            j += 1;
        }
        return CommandRisk.NetworkAccess;
    }

    if (std.mem.eql(u8, sub, "reset")) {
        let j: usize = i + 1;
        while (j < argv.len) {
            if (std.mem.eql(u8, argv[j], "--hard")) {
                return CommandRisk.PrivilegedOrDestructive;
            }
            j += 1;
        }
        return CommandRisk.WorkspaceMutating;
    }

    if (std.mem.eql(u8, sub, "clean")) {
        let j: usize = i + 1;
        while (j < argv.len) {
            const a = argv[j];
            if (std.mem.eql(u8, a, "-f") || std.mem.eql(u8, a, "-fd") || std.mem.eql(u8, a, "-fdx") || std.mem.eql(u8, a, "--force")) {
                return CommandRisk.PrivilegedOrDestructive;
            }
            j += 1;
        }
        return CommandRisk.WorkspaceMutating;
    }

    if (std.mem.eql(u8, sub, "fetch") ||
        std.mem.eql(u8, sub, "pull") ||
        std.mem.eql(u8, sub, "clone") ||
        std.mem.eql(u8, sub, "ls-remote"))
    {
        return CommandRisk.NetworkAccess;
    }

    return CommandRisk.WorkspaceMutating;
}

fn classifyPackageManager(name: []const u8, argv: []const []const u8, start_idx: usize): CommandRisk {
    if (start_idx + 1 >= argv.len) {
        return CommandRisk.WorkspaceMutating;
    }
    const sub = argv[start_idx + 1];
    if (std.mem.eql(u8, sub, "install") ||
        std.mem.eql(u8, sub, "i") ||
        std.mem.eql(u8, sub, "add") ||
        std.mem.eql(u8, sub, "publish") ||
        std.mem.eql(u8, sub, "update") ||
        std.mem.eql(u8, sub, "upgrade") ||
        std.mem.eql(u8, sub, "get"))
    {
        return CommandRisk.NetworkAccess;
    }
    if (std.mem.eql(u8, name, "npm") || std.mem.eql(u8, name, "yarn") || std.mem.eql(u8, name, "pnpm") || std.mem.eql(u8, name, "cap") || std.mem.eql(u8, name, "cargo")) {
        return CommandRisk.WorkspaceMutating;
    }
    return CommandRisk.WorkspaceMutating;
}

fn classifySegment(seg: *const ParsedSegment, out_cmd_name: *[]const u8): CommandRisk {
    out_cmd_name.* = "";
    if (seg.argc == 0) {
        if (seg.redir_count > 0) return CommandRisk.WorkspaceMutating;
        return CommandRisk.ShellCompoundUnknown;
    }

    // Skip leading env assignments (`FOO=bar cmd ...`)
    let idx: usize = 0;
    while (idx < seg.argc && isEnvAssignment(seg.argv[idx])) {
        if (isDangerousEnvAssignment(seg.argv[idx])) {
            return CommandRisk.PrivilegedOrDestructive;
        }
        idx += 1;
    }
    if (idx >= seg.argc) {
        return CommandRisk.WorkspaceMutating;
    }

    const cmd_name = baseCmdName(seg.argv[idx]);
    out_cmd_name.* = cmd_name;
    const args = seg.argv[0..seg.argc];

    let risk = CommandRisk.ShellCompoundUnknown;

    if (isAlwaysPrivilegedOrDestructive(cmd_name)) {
        risk = CommandRisk.PrivilegedOrDestructive;
    } else if (std.mem.eql(u8, cmd_name, "rm")) {
        risk = classifyRm(args, idx);
    } else if (std.mem.eql(u8, cmd_name, "chmod")) {
        risk = classifyChmod(args, idx);
    } else if (std.mem.eql(u8, cmd_name, "chown")) {
        risk = CommandRisk.PrivilegedOrDestructive;
    } else if (std.mem.eql(u8, cmd_name, "find")) {
        risk = classifyFind(args, idx);
    } else if (std.mem.eql(u8, cmd_name, "git")) {
        risk = classifyGit(args, idx);
    } else if (std.mem.eql(u8, cmd_name, "npm") ||
        std.mem.eql(u8, cmd_name, "yarn") ||
        std.mem.eql(u8, cmd_name, "pnpm") ||
        std.mem.eql(u8, cmd_name, "pip") ||
        std.mem.eql(u8, cmd_name, "pip3") ||
        std.mem.eql(u8, cmd_name, "cargo") ||
        std.mem.eql(u8, cmd_name, "cap") ||
        std.mem.eql(u8, cmd_name, "go"))
    {
        risk = classifyPackageManager(cmd_name, args, idx);
    } else if (std.mem.eql(u8, cmd_name, "sed")) {
        risk = CommandRisk.ReadOnlySafe;
        let k: usize = idx + 1;
        while (k < args.len) {
            if (std.mem.eql(u8, args[k], "-i") || std.mem.startsWith(u8, args[k], "-i")) {
                risk = CommandRisk.WorkspaceMutating;
                break;
            }
            k += 1;
        }
    } else if (isNetworkCmd(cmd_name)) {
        risk = CommandRisk.NetworkAccess;
    } else if (isSimpleReadOnlyCmd(cmd_name)) {
        risk = CommandRisk.ReadOnlySafe;
    } else if (std.mem.eql(u8, cmd_name, "eval") ||
        std.mem.eql(u8, cmd_name, "exec") ||
        std.mem.eql(u8, cmd_name, "source") ||
        std.mem.eql(u8, cmd_name, ".") ||
        std.mem.eql(u8, cmd_name, "sh") ||
        std.mem.eql(u8, cmd_name, "bash") ||
        std.mem.eql(u8, cmd_name, "zsh"))
    {
        risk = CommandRisk.ShellCompoundUnknown;
    } else if (isWorkspaceMutatingCmd(cmd_name)) {
        risk = CommandRisk.WorkspaceMutating;
    } else {
        risk = CommandRisk.ShellCompoundUnknown;
    }

    // Any output redirection (`>`, `>>`) to a non-benign file upgrades ReadOnlySafe -> WorkspaceMutating
    if (seg.redir_count > 0 && risk == CommandRisk.ReadOnlySafe) {
        risk = CommandRisk.WorkspaceMutating;
    }

    return risk;
}

fn classifyParsed(parsed: *const ParsedCommand): CommandRisk {
    if (parsed.overflowed || parsed.has_syntax_error || parsed.seg_count == 0) {
        return CommandRisk.ShellCompoundUnknown;
    }
    if (parsed.has_dangerous_env) {
        return CommandRisk.PrivilegedOrDestructive;
    }

    let overall = CommandRisk.ReadOnlySafe;
    let prev_was_pipe = false;
    let prev_was_network_fetcher = false;

    let s: usize = 0;
    while (s < parsed.seg_count) {
        let cmd_name: []const u8 = "";
        const seg_risk = classifySegment(&parsed.segments[s], &cmd_name);
        overall = maxRisk(overall, seg_risk);

        // Detect `curl ... | sh`, `wget ... | bash`, `curl ... | python3`, etc.
        if (prev_was_pipe && prev_was_network_fetcher && isShellInterpreter(cmd_name)) {
            overall = CommandRisk.PrivilegedOrDestructive;
        }

        prev_was_pipe = parsed.segments[s].followed_by_pipe;
        prev_was_network_fetcher = isNetworkFetcher(cmd_name);
        s += 1;
    }

    // Command substitution (`$(...)`, `` `...` ``) or subshell never stays ReadOnlySafe or WorkspaceMutating
    if (parsed.has_subshell_or_subst) {
        if (overall != CommandRisk.PrivilegedOrDestructive) {
            overall = CommandRisk.ShellCompoundUnknown;
        }
    }

    return overall;
}

/// Classifies a shell command string into a `CommandRisk` category.
pub fn classifyCommand(cmd: []const u8): CommandRisk {
    const trimmed = trimAsciiWhitespace(cmd);
    if (trimmed.len == 0 || hasNulByte(trimmed)) {
        return CommandRisk.ShellCompoundUnknown;
    }
    let parsed = ParsedCommand {};
    parseShellCommand(trimmed, &parsed);
    return classifyParsed(&parsed);
}

// ============================================================================
// Prefix Matching & Policy Evaluation Engine
// ============================================================================

fn matchesCommandPrefix(cmd_trimmed: []const u8, prefix: []const u8): bool {
    if (prefix.len == 0 || cmd_trimmed.len < prefix.len) return false;
    if (!std.mem.startsWith(u8, cmd_trimmed, prefix)) return false;
    if (cmd_trimmed.len == prefix.len) return true;
    const last_pref = prefix[prefix.len - 1];
    if (last_pref == '/' || last_pref == '=' || isAsciiSpace(last_pref)) return true;
    const next_ch = cmd_trimmed[prefix.len];
    return isAsciiSpace(next_ch) || next_ch == '/' || next_ch == '=' || next_ch == ';' || next_ch == '|' || next_ch == '&';
}

fn containsChainOperator(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '|' || s[i] == '&' || s[i] == ';' || s[i] == '\n') return true;
        i += 1;
    }
    return false;
}

/// Evaluates a shell command against a `SandboxPolicy`, checking:
/// 1. Empty/NUL validation
/// 2. Per-tenant `deny_prefixes` override (highest priority)
/// 3. Output redirection target path boundary checks
/// 4. Per-tenant `allow_prefixes` override (guarded against destructive/subshell/chain smuggling)
/// 5. Deterministic `(SandboxMode, ApprovalMode, CommandRisk)` decision matrix
pub fn evaluateCommand(policy: *const SandboxPolicy, cmd: []const u8): PolicyDecision {
    const trimmed = trimAsciiWhitespace(cmd);
    if (trimmed.len == 0 || hasNulByte(trimmed)) {
        return PolicyDecision {
            action: PolicyAction.Deny,
            risk: CommandRisk.ShellCompoundUnknown,
            reason: "empty or invalid command",
        };
    }

    let parsed = ParsedCommand {};
    parseShellCommand(trimmed, &parsed);
    const risk = classifyParsed(&parsed);

    // 1. Per-tenant deny_prefixes always take precedence
    let d_idx: usize = 0;
    while (d_idx < policy.deny_prefixes.items.len) {
        if (matchesCommandPrefix(trimmed, policy.deny_prefixes.items[d_idx])) {
            return PolicyDecision {
                action: PolicyAction.Deny,
                risk: risk,
                reason: "denied by tenant deny_prefixes rule",
            };
        }
        d_idx += 1;
    }

    // 2. Output redirections (`>`, `>>`) must satisfy workspace path boundary
    let s_idx: usize = 0;
    while (s_idx < parsed.seg_count) {
        const seg = &parsed.segments[s_idx];
        let r_idx: usize = 0;
        while (r_idx < seg.redir_count) {
            const redir_target = seg.redir_outputs[r_idx];
            const path_dec = checkPathAccess(policy, redir_target, true);
            if (path_dec.action == PolicyAction.Deny) {
                // Distinguish ReadOnly sandbox write vs outside-workspace/protected path escape
                if (path_dec.risk == CommandRisk.PrivilegedOrDestructive) {
                    return PolicyDecision {
                        action: PolicyAction.Deny,
                        risk: CommandRisk.PrivilegedOrDestructive,
                        reason: "output redirection to protected or outside-workspace path is denied",
                    };
                }
                if (policy.sandbox_mode == SandboxMode.ReadOnly) {
                    if (policy.approval_mode == ApprovalMode.Never) {
                        return PolicyDecision {
                            action: PolicyAction.Deny,
                            risk: CommandRisk.WorkspaceMutating,
                            reason: "output redirection denied in ReadOnly sandbox",
                        };
                    }
                    return PolicyDecision {
                        action: PolicyAction.RequireApproval,
                        risk: CommandRisk.WorkspaceMutating,
                        reason: "output redirection requires approval in ReadOnly sandbox",
                    };
                }
            }
            r_idx += 1;
        }
        s_idx += 1;
    }

    // 3. Per-tenant allow_prefixes override (cannot bypass destructive commands, subshell injection, or smuggled chains)
    if (risk != CommandRisk.PrivilegedOrDestructive && !parsed.has_subshell_or_subst && !parsed.has_syntax_error) {
        let a_idx: usize = 0;
        while (a_idx < policy.allow_prefixes.items.len) {
            const allow_pref = policy.allow_prefixes.items[a_idx];
            if (matchesCommandPrefix(trimmed, allow_pref)) {
                // Prevent chain smuggling like `cargo test && curl evil.com` matching `cargo test`
                if (!parsed.has_chain_operator || containsChainOperator(allow_pref)) {
                    return PolicyDecision {
                        action: PolicyAction.Allow,
                        risk: risk,
                        reason: "allowed by tenant allow_prefixes rule",
                    };
                }
            }
            a_idx += 1;
        }
    }

    // 4. Evaluate (SandboxMode, ApprovalMode, CommandRisk) matrix
    return switch (risk) {
        CommandRisk.ReadOnlySafe => PolicyDecision {
            action: PolicyAction.Allow,
            risk: risk,
            reason: "read-only safe command allowed",
        },
        CommandRisk.WorkspaceMutating => switch (policy.sandbox_mode) {
            SandboxMode.ReadOnly => switch (policy.approval_mode) {
                ApprovalMode.Never => PolicyDecision {
                    action: PolicyAction.Deny,
                    risk: risk,
                    reason: "workspace mutation denied in ReadOnly sandbox",
                },
                else => PolicyDecision {
                    action: PolicyAction.RequireApproval,
                    risk: risk,
                    reason: "workspace mutation requires approval in ReadOnly sandbox",
                },
            },
            SandboxMode.WorkspaceWrite => switch (policy.approval_mode) {
                ApprovalMode.Untrusted => PolicyDecision {
                    action: PolicyAction.RequireApproval,
                    risk: risk,
                    reason: "Untrusted mode requires approval for workspace mutation",
                },
                else => PolicyDecision {
                    action: PolicyAction.Allow,
                    risk: risk,
                    reason: "workspace mutation allowed in WorkspaceWrite sandbox",
                },
            },
            SandboxMode.DangerFullAccess => switch (policy.approval_mode) {
                ApprovalMode.Untrusted => PolicyDecision {
                    action: PolicyAction.RequireApproval,
                    risk: risk,
                    reason: "Untrusted mode requires approval for mutation",
                },
                else => PolicyDecision {
                    action: PolicyAction.Allow,
                    risk: risk,
                    reason: "mutation allowed in DangerFullAccess",
                },
            },
        },
        CommandRisk.NetworkAccess => {
            if (policy.allow_network && policy.sandbox_mode != SandboxMode.ReadOnly) {
                if (policy.approval_mode == ApprovalMode.Untrusted) {
                    return PolicyDecision {
                        action: PolicyAction.RequireApproval,
                        risk: risk,
                        reason: "Untrusted mode requires approval for network access",
                    };
                }
                return PolicyDecision {
                    action: PolicyAction.Allow,
                    risk: risk,
                    reason: "network access allowed by policy",
                };
            }
            if (policy.sandbox_mode == SandboxMode.DangerFullAccess && policy.approval_mode == ApprovalMode.Never) {
                return PolicyDecision {
                    action: PolicyAction.Allow,
                    risk: risk,
                    reason: "network access allowed in DangerFullAccess with ApprovalMode.Never",
                };
            }
            if (policy.approval_mode == ApprovalMode.Never) {
                return PolicyDecision {
                    action: PolicyAction.Deny,
                    risk: risk,
                    reason: "network access denied in sandbox with ApprovalMode.Never",
                };
            }
            return PolicyDecision {
                action: PolicyAction.RequireApproval,
                risk: risk,
                reason: "network access requires approval",
            };
        },
        CommandRisk.ShellCompoundUnknown => {
            if (policy.sandbox_mode == SandboxMode.DangerFullAccess && policy.approval_mode == ApprovalMode.Never) {
                return PolicyDecision {
                    action: PolicyAction.Allow,
                    risk: risk,
                    reason: "unknown or compound command allowed in DangerFullAccess with ApprovalMode.Never",
                };
            }
            if (policy.approval_mode == ApprovalMode.Never) {
                return PolicyDecision {
                    action: PolicyAction.Deny,
                    risk: risk,
                    reason: "unknown or compound shell command denied with ApprovalMode.Never",
                };
            }
            return PolicyDecision {
                action: PolicyAction.RequireApproval,
                risk: risk,
                reason: "unknown or compound shell command requires approval",
            };
        },
        CommandRisk.PrivilegedOrDestructive => switch (policy.sandbox_mode) {
            SandboxMode.DangerFullAccess => switch (policy.approval_mode) {
                ApprovalMode.Never => PolicyDecision {
                    action: PolicyAction.Allow,
                    risk: risk,
                    reason: "DangerFullAccess with ApprovalMode.Never allows privileged command",
                },
                else => PolicyDecision {
                    action: PolicyAction.RequireApproval,
                    risk: risk,
                    reason: "privileged or destructive command requires explicit approval",
                },
            },
            else => PolicyDecision {
                action: PolicyAction.Deny,
                risk: risk,
                reason: "privileged or destructive command denied by sandbox policy",
            },
        },
    };
}
