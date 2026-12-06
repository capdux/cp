use std::path::Path;
use std::ptr;
use std::slice;

use oxc::allocator::Allocator;
use oxc::ast::ast::*;
use oxc::ast_visit::{walk, Visit};
use oxc::parser::Parser;
use oxc::semantic::SemanticBuilder;
use oxc::span::{GetSpan, SourceType, Span};
use serde::{Deserialize, Serialize};

#[derive(Deserialize, Default)]
struct LintOptions {
    #[serde(default)]
    allow_console: bool,
}

#[derive(Serialize)]
struct LintDiagnostic {
    rule: String,
    severity: String,
    message: String,
    line: usize,
    column: usize,
}

#[derive(Serialize)]
struct LintReport {
    filename: String,
    error_count: usize,
    warning_count: usize,
    diagnostics: Vec<LintDiagnostic>,
}

unsafe fn write_out_string(s: String, out_ptr: *mut *mut u8, out_len: *mut usize) {
    if out_ptr.is_null() || out_len.is_null() {
        return;
    }
    let mut boxed: Box<[u8]> = s.into_bytes().into_boxed_slice();
    let len = boxed.len();
    let ptr = boxed.as_mut_ptr();
    std::mem::forget(boxed);
    *out_ptr = ptr;
    *out_len = len;
}

unsafe fn write_out_empty(out_ptr: *mut *mut u8, out_len: *mut usize) {
    if !out_ptr.is_null() {
        *out_ptr = ptr::null_mut();
    }
    if !out_len.is_null() {
        *out_len = 0;
    }
}

unsafe fn read_utf8<'a>(ptr: *const u8, len: usize) -> Result<&'a str, String> {
    if len == 0 {
        return Ok("");
    }
    if ptr.is_null() {
        return Err("null pointer with non-zero length".to_string());
    }
    let bytes = slice::from_raw_parts(ptr, len);
    std::str::from_utf8(bytes).map_err(|e| format!("invalid utf-8: {}", e))
}

fn offset_to_line_col(source: &str, offset: usize) -> (usize, usize) {
    let clamped = offset.min(source.len());
    let prefix = &source[..clamped];
    let line = prefix.bytes().filter(|&b| b == b'\n').count() + 1;
    let col = match prefix.rfind('\n') {
        Some(idx) => clamped - idx,
        None => clamped + 1,
    };
    (line, col)
}

struct OxlintVisitor<'s> {
    source: &'s str,
    allow_console: bool,
    diags: Vec<LintDiagnostic>,
}

impl<'s> OxlintVisitor<'s> {
    fn push(&mut self, rule: &str, severity: &str, message: &str, span: Span) {
        let (line, column) = offset_to_line_col(self.source, span.start as usize);
        self.diags.push(LintDiagnostic {
            rule: rule.to_string(),
            severity: severity.to_string(),
            message: message.to_string(),
            line,
            column,
        });
    }
}

impl<'a, 's> Visit<'a> for OxlintVisitor<'s> {
    fn visit_debugger_statement(&mut self, it: &DebuggerStatement) {
        self.push(
            "eslint/no-debugger",
            "error",
            "Unexpected 'debugger' statement.",
            it.span,
        );
    }

    fn visit_variable_declaration(&mut self, it: &VariableDeclaration<'a>) {
        if it.kind == VariableDeclarationKind::Var {
            self.push(
                "eslint/no-var",
                "warning",
                "Unexpected var, use let or const instead.",
                it.span,
            );
        }
        walk::walk_variable_declaration(self, it);
    }

    fn visit_binary_expression(&mut self, it: &BinaryExpression<'a>) {
        match it.operator {
            BinaryOperator::Equality => {
                self.push(
                    "eslint/eqeqeq",
                    "warning",
                    "Expected '===' and instead saw '=='.",
                    it.span,
                );
            }
            BinaryOperator::Inequality => {
                self.push(
                    "eslint/eqeqeq",
                    "warning",
                    "Expected '!==' and instead saw '!='.",
                    it.span,
                );
            }
            _ => {}
        }
        walk::walk_binary_expression(self, it);
    }

    fn visit_call_expression(&mut self, it: &CallExpression<'a>) {
        if let Expression::Identifier(ident) = &it.callee {
            if ident.name == "eval" {
                self.push(
                    "eslint/no-eval",
                    "error",
                    "eval can be harmful.",
                    it.span,
                );
            }
        } else if !self.allow_console {
            if let Expression::StaticMemberExpression(mem) = &it.callee {
                if let Expression::Identifier(obj) = &mem.object {
                    if obj.name == "console" {
                        self.push(
                            "eslint/no-console",
                            "warning",
                            "Unexpected console statement.",
                            it.span,
                        );
                    }
                }
            }
        }
        walk::walk_call_expression(self, it);
    }

    fn visit_block_statement(&mut self, it: &BlockStatement<'a>) {
        if it.body.is_empty() {
            self.push(
                "eslint/no-empty",
                "warning",
                "Empty block statement.",
                it.span,
            );
        }
        walk::walk_block_statement(self, it);
    }

    fn visit_if_statement(&mut self, it: &IfStatement<'a>) {
        if matches!(it.test, Expression::BooleanLiteral(_)) {
            self.push(
                "eslint/no-constant-condition",
                "error",
                "Unexpected constant condition in if statement.",
                it.test.span(),
            );
        }
        walk::walk_if_statement(self, it);
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_oxlint_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_oxlint_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "oxlint-oxc-0.161.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Lint a JS/TS/JSX/TSX source file using Oxc parser + semantic analysis + Oxlint AST rules.
/// Returns total diagnostic count (>= 0) on success, or negative on internal error.
/// Thread-safe: pure per-call arena allocator, safe for multi-threaded CP pipelines.
#[no_mangle]
pub unsafe extern "C" fn cp_oxlint_lint(
    code_ptr: *const u8,
    code_len: usize,
    filename_ptr: *const u8,
    filename_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_json_ptr: *mut *mut u8,
    out_json_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_json_ptr, out_json_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<(i32, String), String> {
        let code = read_utf8(code_ptr, code_len)?;
        let filename = read_utf8(filename_ptr, filename_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let opts: LintOptions = if opts_json.trim().is_empty() {
            LintOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid oxlint options json: {}", e))?
        };

        let source_type = SourceType::from_path(Path::new(if filename.is_empty() {
            "input.ts"
        } else {
            filename
        }))
        .unwrap_or_default();

        let allocator = Allocator::default();
        let ret = Parser::new(&allocator, code, source_type).parse();

        let mut diags: Vec<LintDiagnostic> = Vec::new();
        for err in &ret.diagnostics {
            let offset = err
                .labels
                .first()
                .map(|l| l.offset())
                .unwrap_or(0);
            let (line, column) = offset_to_line_col(code, offset as usize);
            diags.push(LintDiagnostic {
                rule: "oxc/parse-error".to_string(),
                severity: "error".to_string(),
                message: err.to_string(),
                line,
                column,
            });
        }

        let sem_ret = SemanticBuilder::new()
            .with_check_syntax_error(true)
            .build(&ret.program);

        for err in &sem_ret.diagnostics {
            let offset = err
                .labels
                .first()
                .map(|l| l.offset())
                .unwrap_or(0);
            let (line, column) = offset_to_line_col(code, offset as usize);
            diags.push(LintDiagnostic {
                rule: "oxc/semantic-error".to_string(),
                severity: "error".to_string(),
                message: err.to_string(),
                line,
                column,
            });
        }

        // Check unused local bindings via Oxc scoping table
        let scoping = sem_ret.semantic.scoping();
        for symbol_id in scoping.symbol_ids() {
            let name = scoping.symbol_name(symbol_id);
            if name.starts_with('_') {
                continue;
            }
            let flags = scoping.symbol_flags(symbol_id);
            if flags.is_variable() && scoping.get_resolved_reference_ids(symbol_id).is_empty() {
                let span = scoping.symbol_span(symbol_id);
                let (line, column) = offset_to_line_col(code, span.start as usize);
                diags.push(LintDiagnostic {
                    rule: "eslint/no-unused-vars".to_string(),
                    severity: "warning".to_string(),
                    message: format!("'{}' is assigned a value but never used.", name),
                    line,
                    column,
                });
            }
        }

        let mut visitor = OxlintVisitor {
            source: code,
            allow_console: opts.allow_console,
            diags,
        };
        visitor.visit_program(&ret.program);

        let error_count = visitor
            .diags
            .iter()
            .filter(|d| d.severity == "error")
            .count();
        let warning_count = visitor
            .diags
            .iter()
            .filter(|d| d.severity == "warning")
            .count();
        let total = visitor.diags.len() as i32;

        let report = LintReport {
            filename: filename.to_string(),
            error_count,
            warning_count,
            diagnostics: visitor.diags,
        };
        let json = serde_json::to_string(&report)
            .map_err(|e| format!("failed to serialize lint report: {}", e))?;
        Ok((total, json))
    });

    match result {
        Ok(Ok((count, json))) => {
            write_out_string(json, out_json_ptr, out_json_len);
            count
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            -1
        }
        Err(_) => {
            write_out_string(
                "oxlint panic during lint".to_string(),
                out_err_ptr,
                out_err_len,
            );
            -2
        }
    }
}
