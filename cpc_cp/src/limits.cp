// cpc_cp/src/limits.cp
// 1:1 lossless port of cpc/src/limits.rs:
// Centralized compiler safety limits (recursion depth, source/token volume, diagnostics) and env overrides.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { Span } from "./span.cp";
import { DiagnosticBag } from "./diagnostic.cp";

pub const DEFAULT_MAX_SOURCE_BYTES: usize = 32 * 1024 * 1024; // 32 MiB
pub const DEFAULT_MAX_TOKENS: usize = 2_000_000;
pub const DEFAULT_MAX_EXPR_DEPTH: usize = 128;
pub const DEFAULT_MAX_TYPE_DEPTH: usize = 128;
pub const DEFAULT_MAX_STMT_DEPTH: usize = 128;
pub const DEFAULT_MAX_IMPORT_DEPTH: usize = 128;
pub const DEFAULT_MAX_DIAGNOSTICS: usize = 1_000;

/// Centralized safety limits for `cpc_cp` to prevent stack overflows and runaway resource usage.
pub struct CompilerLimits {
    pub max_source_bytes: usize = DEFAULT_MAX_SOURCE_BYTES,
    pub max_tokens: usize = DEFAULT_MAX_TOKENS,
    pub max_expr_depth: usize = DEFAULT_MAX_EXPR_DEPTH,
    pub max_type_depth: usize = DEFAULT_MAX_TYPE_DEPTH,
    pub max_stmt_depth: usize = DEFAULT_MAX_STMT_DEPTH,
    pub max_import_depth: usize = DEFAULT_MAX_IMPORT_DEPTH,
    pub max_diagnostics: usize = DEFAULT_MAX_DIAGNOSTICS,

    pub static fn defaults(): CompilerLimits {
        return CompilerLimits{
            max_source_bytes: DEFAULT_MAX_SOURCE_BYTES,
            max_tokens: DEFAULT_MAX_TOKENS,
            max_expr_depth: DEFAULT_MAX_EXPR_DEPTH,
            max_type_depth: DEFAULT_MAX_TYPE_DEPTH,
            max_stmt_depth: DEFAULT_MAX_STMT_DEPTH,
            max_import_depth: DEFAULT_MAX_IMPORT_DEPTH,
            max_diagnostics: DEFAULT_MAX_DIAGNOSTICS,
        };
    }

    pub static fn fromEnv(): CompilerLimits {
        let lim = CompilerLimits.defaults();
        if (v := parseEnvUsize("CPC_MAX_SOURCE_BYTES")) {
            lim.max_source_bytes = v;
        }
        if (v := parseEnvUsize("CPC_MAX_TOKENS")) {
            lim.max_tokens = v;
        }
        if (v := parseEnvUsize("CPC_MAX_EXPR_DEPTH")) {
            lim.max_expr_depth = v;
        }
        if (v := parseEnvUsize("CPC_MAX_TYPE_DEPTH")) {
            lim.max_type_depth = v;
        }
        if (v := parseEnvUsize("CPC_MAX_STMT_DEPTH")) {
            lim.max_stmt_depth = v;
        }
        if (v := parseEnvUsize("CPC_MAX_IMPORT_DEPTH")) {
            lim.max_import_depth = v;
        }
        if (v := parseEnvUsize("CPC_MAX_DIAGNOSTICS")) {
            lim.max_diagnostics = v;
        }
        return lim;
    }
}

fn parseEnvUsize(key: [*:0]const u8): usize? {
    if (raw_ptr := std.c.getenv(key)) {
        const raw = std.mem.span(raw_ptr);
        const trimmed = std.mem.trim(u8, raw, " \t\r\n");
        if (trimmed.len == 0) return null;
        const parsed = std.fmt.parseInt(usize, trimmed, 10) catch return null;
        if (parsed > 0) return parsed;
    }
    return null;
}

let g_limits_initialized: bool = false;
let g_active_limits: CompilerLimits = CompilerLimits.defaults();

/// Returns cached active compiler limits (lazily initialized from environment variables).
pub fn activeLimits(): CompilerLimits {
    if (!g_limits_initialized) {
        g_active_limits = CompilerLimits.fromEnv();
        g_limits_initialized = true;
    }
    return g_active_limits;
}

pub enum LimitKind {
    SourceBytes,
    Tokens,
    ExprDepth,
    TypeDepth,
    StmtDepth,
    ImportDepth,
    Diagnostics,

    pub fn label(): []const u8 {
        return match (_) {
            LimitKind.SourceBytes => "source file size (bytes)",
            LimitKind.Tokens => "token count",
            LimitKind.ExprDepth => "expression nesting depth",
            LimitKind.TypeDepth => "type nesting depth",
            LimitKind.StmtDepth => "statement nesting depth",
            LimitKind.ImportDepth => "import nesting depth",
            LimitKind.Diagnostics => "diagnostic count",
        };
    }

    pub fn envVar(): []const u8 {
        return match (_) {
            LimitKind.SourceBytes => "CPC_MAX_SOURCE_BYTES",
            LimitKind.Tokens => "CPC_MAX_TOKENS",
            LimitKind.ExprDepth => "CPC_MAX_EXPR_DEPTH",
            LimitKind.TypeDepth => "CPC_MAX_TYPE_DEPTH",
            LimitKind.StmtDepth => "CPC_MAX_STMT_DEPTH",
            LimitKind.ImportDepth => "CPC_MAX_IMPORT_DEPTH",
            LimitKind.Diagnostics => "CPC_MAX_DIAGNOSTICS",
        };
    }

    pub fn suggestion(): []const u8 {
        return match (_) {
            LimitKind.SourceBytes => "split the oversized source file into smaller submodules (< 1,500 lines each)",
            LimitKind.Tokens => "split the module into smaller files or generate data tables externally",
            LimitKind.ExprDepth => "extract intermediate sub-expressions into `const`/`let` bindings or helper functions",
            LimitKind.TypeDepth => "introduce named `type` aliases or structs to flatten deeply nested generic/pointer types",
            LimitKind.StmtDepth => "flatten nested blocks using early `return`/`continue` or extract inner logic into helper functions",
            LimitKind.ImportDepth => "break deep or cyclic module import chains by extracting shared types into a leaf module",
            LimitKind.Diagnostics => "fix the earliest root syntax/semantic errors first; subsequent errors are often cascades",
        };
    }
}

/// Emits an AI-First `E0198` diagnostic into `bag` when a compiler guardrail limit is exceeded.
pub fn emitLimitDiagnostic(
    bag: *DiagnosticBag,
    kind: LimitKind,
    actual: usize,
    max: usize,
    span: Span?,
): RaiiColError!u32 {
    let tmp = OwnedBytes.init(bag.alloc);
    tmp.appendFmt("compiler limit exceeded: {s} reached {d} (maximum allowed: {d})", .{
        kind.label(),
        actual,
        max,
    })?;
    const idx = bag.add("E0198", tmp.asSlice())?;

    tmp.clear();
    tmp.appendFmt("{s} ({d}) exceeded the compiler safety guardrail ({d}) designed to prevent stack overflow and excessive resource usage.", .{
        kind.label(),
        actual,
        max,
    })?;
    bag.setCause(idx, tmp.asSlice())?;

    tmp.clear();
    tmp.appendFmt("simplify or split deeply nested or oversized code; if this input is legitimately large, raise the limit via environment variable `{s}`.", .{
        kind.envVar(),
    })?;
    bag.setHelp(idx, tmp.asSlice())?;

    bag.setSuggestion(idx, kind.suggestion())?;

    if (sp := span) {
        bag.setSpan(idx, sp);
    }
    return idx;
}

/// Checks whether `bytes <= limits.max_source_bytes`. Returns `true` if ok, else emits `E0198` and returns `false`.
pub fn checkSourceSizeWith(limits: CompilerLimits, bag: *DiagnosticBag, bytes: usize): RaiiColError!bool {
    if (bytes > limits.max_source_bytes) {
        * = emitLimitDiagnostic(bag, LimitKind.SourceBytes, bytes, limits.max_source_bytes, null)?;
        return false;
    }
    return true;
}

pub fn checkSourceSize(bag: *DiagnosticBag, bytes: usize): RaiiColError!bool {
    return checkSourceSizeWith(activeLimits(), bag, bytes);
}

/// Checks whether `count <= limits.max_tokens`.
pub fn checkTokenCountWith(limits: CompilerLimits, bag: *DiagnosticBag, count: usize): RaiiColError!bool {
    if (count > limits.max_tokens) {
        * = emitLimitDiagnostic(bag, LimitKind.Tokens, count, limits.max_tokens, null)?;
        return false;
    }
    return true;
}

pub fn checkTokenCount(bag: *DiagnosticBag, count: usize): RaiiColError!bool {
    return checkTokenCountWith(activeLimits(), bag, count);
}

/// Checks whether `depth <= limits.max_import_depth`.
pub fn checkImportDepthWith(
    limits: CompilerLimits,
    bag: *DiagnosticBag,
    depth: usize,
    span: Span?,
): RaiiColError!bool {
    if (depth > limits.max_import_depth) {
        * = emitLimitDiagnostic(bag, LimitKind.ImportDepth, depth, limits.max_import_depth, span)?;
        return false;
    }
    return true;
}

pub fn checkImportDepth(bag: *DiagnosticBag, depth: usize, span: Span?): RaiiColError!bool {
    return checkImportDepthWith(activeLimits(), bag, depth, span);
}
