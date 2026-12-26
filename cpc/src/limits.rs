// Compiler guardrails (#3): centralized depth, token, and diagnostic limits.

use crate::diagnostic::Diagnostic;
use crate::Span;
use std::sync::OnceLock;

pub const DEFAULT_MAX_SOURCE_BYTES: usize = 32 * 1024 * 1024; // 32 MiB
pub const DEFAULT_MAX_TOKENS: usize = 2_000_000;
pub const DEFAULT_MAX_EXPR_DEPTH: usize = 128;
pub const DEFAULT_MAX_TYPE_DEPTH: usize = 128;
pub const DEFAULT_MAX_STMT_DEPTH: usize = 128;
pub const DEFAULT_MAX_IMPORT_DEPTH: usize = 128;
pub const DEFAULT_MAX_DIAGNOSTICS: usize = 1_000;

/// Centralized safety limits for `cpc` to prevent stack overflows and runaway resource usage.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct CompilerLimits {
    pub max_source_bytes: usize,
    pub max_tokens: usize,
    pub max_expr_depth: usize,
    pub max_type_depth: usize,
    pub max_stmt_depth: usize,
    pub max_import_depth: usize,
    pub max_diagnostics: usize,
}

impl Default for CompilerLimits {
    fn default() -> Self {
        Self {
            max_source_bytes: DEFAULT_MAX_SOURCE_BYTES,
            max_tokens: DEFAULT_MAX_TOKENS,
            max_expr_depth: DEFAULT_MAX_EXPR_DEPTH,
            max_type_depth: DEFAULT_MAX_TYPE_DEPTH,
            max_stmt_depth: DEFAULT_MAX_STMT_DEPTH,
            max_import_depth: DEFAULT_MAX_IMPORT_DEPTH,
            max_diagnostics: DEFAULT_MAX_DIAGNOSTICS,
        }
    }
}

impl CompilerLimits {
    pub fn from_env() -> Self {
        let mut limits = Self::default();
        if let Some(v) = parse_env_usize("CPC_MAX_SOURCE_BYTES") {
            limits.max_source_bytes = v;
        }
        if let Some(v) = parse_env_usize("CPC_MAX_TOKENS") {
            limits.max_tokens = v;
        }
        if let Some(v) = parse_env_usize("CPC_MAX_EXPR_DEPTH") {
            limits.max_expr_depth = v;
        }
        if let Some(v) = parse_env_usize("CPC_MAX_TYPE_DEPTH") {
            limits.max_type_depth = v;
        }
        if let Some(v) = parse_env_usize("CPC_MAX_STMT_DEPTH") {
            limits.max_stmt_depth = v;
        }
        if let Some(v) = parse_env_usize("CPC_MAX_IMPORT_DEPTH") {
            limits.max_import_depth = v;
        }
        if let Some(v) = parse_env_usize("CPC_MAX_DIAGNOSTICS") {
            limits.max_diagnostics = v;
        }
        limits
    }
}

fn parse_env_usize(key: &str) -> Option<usize> {
    std::env::var(key)
        .ok()
        .and_then(|raw| raw.trim().parse::<usize>().ok())
        .filter(|&v| v > 0)
}

static ACTIVE_LIMITS: OnceLock<CompilerLimits> = OnceLock::new();

/// Returns the cached active compiler limits (lazily initialized from environment variables).
pub fn active_limits() -> &'static CompilerLimits {
    ACTIVE_LIMITS.get_or_init(CompilerLimits::from_env)
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum LimitKind {
    SourceBytes,
    Tokens,
    ExprDepth,
    TypeDepth,
    StmtDepth,
    ImportDepth,
    Diagnostics,
}

impl LimitKind {
    pub fn label(self) -> &'static str {
        match self {
            LimitKind::SourceBytes => "source file size (bytes)",
            LimitKind::Tokens => "token count",
            LimitKind::ExprDepth => "expression nesting depth",
            LimitKind::TypeDepth => "type nesting depth",
            LimitKind::StmtDepth => "statement nesting depth",
            LimitKind::ImportDepth => "import nesting depth",
            LimitKind::Diagnostics => "diagnostic count",
        }
    }

    pub fn env_var(self) -> &'static str {
        match self {
            LimitKind::SourceBytes => "CPC_MAX_SOURCE_BYTES",
            LimitKind::Tokens => "CPC_MAX_TOKENS",
            LimitKind::ExprDepth => "CPC_MAX_EXPR_DEPTH",
            LimitKind::TypeDepth => "CPC_MAX_TYPE_DEPTH",
            LimitKind::StmtDepth => "CPC_MAX_STMT_DEPTH",
            LimitKind::ImportDepth => "CPC_MAX_IMPORT_DEPTH",
            LimitKind::Diagnostics => "CPC_MAX_DIAGNOSTICS",
        }
    }
}

/// Constructs an AI-First `E0198` diagnostic when a compiler guardrail limit is exceeded.
pub fn limit_diagnostic(
    kind: LimitKind,
    actual: usize,
    max: usize,
    span: Option<Span>,
) -> Diagnostic {
    let mut diag = Diagnostic::new(
        "E0198",
        format!(
            "compiler limit exceeded: {} reached {} (maximum allowed: {})",
            kind.label(),
            actual,
            max
        ),
    )
    .with_cause(format!(
        "{} ({}) exceeded the compiler safety guardrail ({}) designed to prevent stack overflow and excessive resource usage.",
        kind.label(),
        actual,
        max
    ))
    .with_help(format!(
        "simplify or split deeply nested or oversized code; if this input is legitimately large, raise the limit via environment variable `{}`.",
        kind.env_var()
    ))
    .with_suggestion(match kind {
        LimitKind::SourceBytes => {
            "split the oversized source file into smaller submodules (< 1,500 lines each)".to_string()
        }
        LimitKind::Tokens => {
            "split the module into smaller files or generate data tables externally".to_string()
        }
        LimitKind::ExprDepth => {
            "extract intermediate sub-expressions into `const`/`let` bindings or helper functions"
                .to_string()
        }
        LimitKind::TypeDepth => {
            "introduce named `type` aliases or structs to flatten deeply nested generic/pointer types"
                .to_string()
        }
        LimitKind::StmtDepth => {
            "flatten nested blocks using early `return`/`continue` or extract inner logic into helper functions"
                .to_string()
        }
        LimitKind::ImportDepth => {
            "break deep or cyclic module import chains by extracting shared types into a leaf module"
                .to_string()
        }
        LimitKind::Diagnostics => {
            "fix the earliest root syntax/semantic errors first; subsequent errors are often cascades"
                .to_string()
        }
    });

    if let Some(sp) = span {
        diag = diag.with_span(sp);
    }
    diag
}

/// Checks whether a source buffer's byte length is within `active_limits().max_source_bytes`.
pub fn check_source_size(bytes: usize) -> Result<(), Diagnostic> {
    let max = active_limits().max_source_bytes;
    if bytes > max {
        Err(limit_diagnostic(LimitKind::SourceBytes, bytes, max, None))
    } else {
        Ok(())
    }
}

/// Checks whether a token count is within `active_limits().max_tokens`.
pub fn check_token_count(count: usize) -> Result<(), Diagnostic> {
    let max = active_limits().max_tokens;
    if count > max {
        Err(limit_diagnostic(LimitKind::Tokens, count, max, None))
    } else {
        Ok(())
    }
}

/// Checks whether a module import nesting depth is within `active_limits().max_import_depth`.
pub fn check_import_depth(depth: usize, span: Option<Span>) -> Result<(), Diagnostic> {
    let max = active_limits().max_import_depth;
    if depth > max {
        Err(limit_diagnostic(LimitKind::ImportDepth, depth, max, span))
    } else {
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::parser::Parser;

    #[test]
    fn test_default_limits_and_checks() {
        let defaults = CompilerLimits::default();
        assert_eq!(defaults.max_source_bytes, 32 * 1024 * 1024);
        assert_eq!(defaults.max_tokens, 2_000_000);
        assert_eq!(defaults.max_expr_depth, 128);
        assert_eq!(defaults.max_type_depth, 128);
        assert_eq!(defaults.max_stmt_depth, 128);
        assert_eq!(defaults.max_import_depth, 128);
        assert_eq!(defaults.max_diagnostics, 1_000);

        let limits = active_limits();
        assert!(check_source_size(limits.max_source_bytes).is_ok());
        let size_err = check_source_size(limits.max_source_bytes + 1).unwrap_err();
        assert_eq!(size_err.code, "E0198");
        assert!(size_err.cause.is_some());
        assert!(size_err.help.is_some());
        assert!(size_err.suggestion.is_some());

        assert!(check_token_count(limits.max_tokens).is_ok());
        let tok_err = check_token_count(limits.max_tokens + 1).unwrap_err();
        assert_eq!(tok_err.code, "E0198");
        assert!(tok_err.cause.is_some());
        assert!(tok_err.help.is_some());
        assert!(tok_err.suggestion.is_some());
    }

    #[test]
    fn test_deep_expr_nesting_reports_e0198() {
        let depth = active_limits().max_expr_depth + 88; // e.g. 600 > 512
        let mut src = String::with_capacity(depth * 2 + 64);
        src.push_str("fn main() { let x = ");
        for _ in 0..depth {
            src.push('(');
        }
        src.push('1');
        for _ in 0..depth {
            src.push(')');
        }
        src.push_str("; }");

        let handle = std::thread::Builder::new()
            .stack_size(256 * 1024 * 1024)
            .spawn(move || {
                let mut parser = Parser::new(&src);
                parser.parse_module()
            })
            .expect("spawn parser thread");

        let res = handle
            .join()
            .expect("parser thread must not stack overflow");
        let err = res.expect_err("deeply nested parens must trigger E0198");
        let diags = err.to_diagnostics();
        assert!(
            diags.iter().any(|d| d.code == "E0198"),
            "expected E0198 diagnostic, got: {:?}",
            diags
        );
    }

    #[test]
    fn test_deep_stmt_nesting_reports_e0198() {
        let depth = active_limits().max_stmt_depth + 40;
        let mut src = String::with_capacity(depth * 4 + 64);
        src.push_str("fn main() ");
        for _ in 0..depth {
            src.push_str("{ ");
        }
        src.push_str("let x = 1; ");
        for _ in 0..depth {
            src.push_str("} ");
        }

        let handle = std::thread::Builder::new()
            .stack_size(256 * 1024 * 1024)
            .spawn(move || {
                let mut parser = Parser::new(&src);
                parser.parse_module()
            })
            .expect("spawn parser thread");

        let res = handle
            .join()
            .expect("parser thread must not stack overflow");
        let err = res.expect_err("deeply nested blocks must trigger E0198");
        let diags = err.to_diagnostics();
        assert!(
            diags.iter().any(|d| d.code == "E0198"),
            "expected E0198 diagnostic, got: {:?}",
            diags
        );
    }

    #[test]
    fn test_deep_type_nesting_reports_e0198() {
        let depth = active_limits().max_type_depth + 40;
        let mut src = String::with_capacity(depth * 4 + 64);
        src.push_str("type Deep = ");
        for _ in 0..depth {
            src.push_str("[]");
        }
        src.push_str("i32;");

        let handle = std::thread::Builder::new()
            .stack_size(256 * 1024 * 1024)
            .spawn(move || {
                let mut parser = Parser::new(&src);
                parser.parse_module()
            })
            .expect("spawn parser thread");

        let res = handle
            .join()
            .expect("parser thread must not stack overflow");
        let err = res.expect_err("deeply nested types must trigger E0198");
        let diags = err.to_diagnostics();
        assert!(
            diags.iter().any(|d| d.code == "E0198"),
            "expected E0198 diagnostic, got: {:?}",
            diags
        );
    }

    #[test]
    fn test_normal_nesting_passes() {
        let depth = 16;
        let mut src = String::new();
        src.push_str("type Nested = ");
        for _ in 0..depth {
            src.push_str("Box<");
        }
        src.push_str("i32");
        for _ in 0..depth {
            src.push('>');
        }
        src.push_str(";\nfn main() {\n");
        for _ in 0..depth {
            src.push_str("{ ");
        }
        src.push_str("let v = ");
        for _ in 0..depth {
            src.push('(');
        }
        src.push_str("42");
        for _ in 0..depth {
            src.push(')');
        }
        src.push(';');
        for _ in 0..depth {
            src.push_str(" }");
        }
        src.push_str("\n}\n");

        let mut parser = Parser::new(&src);
        let res = parser.parse_module();
        assert!(
            res.is_ok(),
            "normal nesting should parse cleanly: {:?}",
            res
        );
    }
}
