mod container;
mod decl;
mod expr;
mod pattern;
mod primary;
mod stmt;
mod types;

use crate::ast::*;
use crate::diagnostic::Diagnostic;
use crate::lexer::{Lexer, Token};
use crate::Span;
use std::path::Path;
use thiserror::Error;

#[derive(Error, Debug)]
pub enum ParseError {
    #[error("Diagnostic: {0:?}")]
    Diagnostic(Diagnostic),
    #[error("Unexpected token: {0:?} at {1:?}")]
    UnexpectedToken(Token, Span),
    #[error("Expected token: {0:?}, found {1:?} at {2:?}")]
    ExpectedToken(Token, Token, Span),
    #[error("End of input reached unexpectedly")]
    EndOfInput,
    #[error("Parse error: {0} at {1:?}")]
    Generic(String, Span),
    #[error("Multiple parse errors")]
    Multiple(Vec<Diagnostic>),
}

impl ParseError {
    pub fn to_diagnostic(&self) -> Diagnostic {
        match self {
            ParseError::Multiple(diags) => {
                diags.first().cloned().unwrap_or_else(|| Diagnostic::new("E0100", "syntax error"))
            }
            ParseError::Diagnostic(d) => d.clone(),
            ParseError::UnexpectedToken(tok, span) => match tok {
                Token::Interface => Diagnostic::new("E0102", "CP does not support 'interface' keyword")
                    .with_span(*span)
                    .with_cause("'interface' has been abolished in CP to decouple data layout from behavior.")
                    .with_help("in CP, use 'trait' for behavior contracts and 'class' / 'struct' for data containers.")
                    .with_suggestion("replace 'interface' with 'trait': trait <Name> { ... }"),
                Token::Try => Diagnostic::new("E0103", "traditional try/catch exception block is not supported in CP")
                    .with_span(*span)
                    .with_cause("CP has completely abolished try/catch in favor of zero-cost error unions and '?' operator.")
                    .with_help("use '?' to propagate errors upward, or 'expr catch err => { ... }' / '?? fallback' to handle them.")
                    .with_suggestion("use 'let val = expr ?;' or 'expr catch err => { ... }'"),
                Token::Mut => Diagnostic::new("E0104", "'mut' keyword is not used in CP")
                    .with_span(*span)
                    .with_cause("in CP, variables declared with 'let' are already mutable by default, and 'const' is used for immutable bindings.")
                    .with_help("CP has abolished 'mut'. Use 'let' directly for mutable variables and mutable local parameters ('let param: Type'), and use '*' for mutable borrows ('*param: Type').")
                    .with_suggestion("remove 'mut': use 'let ...' instead"),
                Token::Any => Diagnostic::new("E0105", "'any' type is not supported in CP")
                    .with_span(*span)
                    .with_cause("untyped 'any' is prohibited to ensure strict type safety and zero-cost runtime performance.")
                    .with_help("use a concrete strong type (e.g. i32, string), a generic type parameter '<T>', or '*anyopaque' for C pointers.")
                    .with_suggestion("replace 'any' with a concrete type or generic '<T>'"),
                Token::Dec => Diagnostic::new("E0131", "'dec' is a reserved decimal type keyword in CP")
                    .with_span(*span)
                    .with_cause("'dec' is reserved for CP's built-in fixed-point decimal type and cannot be used as a variable or parameter name.")
                    .with_help("choose a descriptive identifier name such as 'dec_buf', 'decoded', or 'decoder'.")
                    .with_suggestion("rename 'dec' to 'dec_buf'"),
                _ => Diagnostic::new("E0100", format!("unexpected token '{:?}'", tok))
                    .with_span(*span)
                    .with_cause(format!("parser encountered unexpected token '{:?}'", tok))
                    .with_help("check the syntax around this token."),
            },
            ParseError::ExpectedToken(expected, found, span) => {
                if *found == Token::Dec {
                    Diagnostic::new("E0131", "'dec' is a reserved decimal type keyword in CP")
                        .with_span(*span)
                        .with_cause("'dec' is reserved for CP's built-in fixed-point decimal type and cannot be used as an identifier.")
                        .with_help("choose a descriptive identifier name such as 'dec_buf', 'decoded', or 'decoder'.")
                        .with_suggestion("rename 'dec' to 'dec_buf'")
                } else if *expected == Token::LParen {
                    Diagnostic::new("E0101", "control flow statement must be enclosed in parentheses")
                        .with_span(*span)
                        .with_cause("in CP, control flow statements ('if', 'while', 'for') must be enclosed in parentheses to eliminate ambiguity with struct literal syntax and maintain syntax consistency.")
                        .with_help("headers in 'if', 'while' and 'for' must be enclosed in parentheses: if (condition) { ... }, while (condition) { ... }, for (item of collection) { ... }")
                        .with_suggestion("wrap the control flow expression in parentheses")
                } else {
                    Diagnostic::new("E0111", format!("expected token '{:?}', found '{:?}'", expected, found))
                        .with_span(*span)
                        .with_cause(format!("syntax requires '{:?}' at this position, but found '{:?}'", expected, found))
                        .with_help(format!("ensure that '{:?}' is provided.", expected))
                        .with_suggestion(format!("insert '{:?}' before '{:?}'", expected, found))
                }
            }
            ParseError::EndOfInput => Diagnostic::new("E0199", "end of input reached unexpectedly")
                .with_cause("source code terminated prematurely, likely missing a closing bracket or delimiter.")
                .with_help("check for unclosed braces '{', parentheses '(', or quotes."),
            ParseError::Generic(msg, span) => {
                if msg.contains("= cause:") || msg.contains("= suggestion:") || msg.contains("= help:") {
                    let first_line = msg.lines().next().unwrap_or(msg).to_string();
                    let mut diag = Diagnostic::new("E0101", first_line).with_span(*span);
                    for line in msg.lines() {
                        let trimmed = line.trim();
                        if let Some(rest) = trimmed.strip_prefix("= cause:") {
                            diag.cause = Some(rest.trim().to_string());
                        } else if let Some(rest) = trimmed.strip_prefix("= help:") {
                            diag.help = Some(rest.trim().to_string());
                        } else if let Some(rest) = trimmed.strip_prefix("= suggestion:") {
                            diag.suggestion = Some(rest.trim().to_string());
                        }
                    }
                    diag
                } else if msg.contains("Expected 'of' in for loop") {
                    Diagnostic::new("E0106", "invalid for loop syntax")
                        .with_span(*span)
                        .with_cause("CP does not use C-style three-clause 'for (;;)' loops.")
                        .with_help("CP uses 'for elem of collection' or 'while (cond)' for indexed loops.")
                        .with_suggestion("use 'for elem of list' or 'while (i < len)'")
                } else {
                    Diagnostic::new("E0190", format!("syntax error: {}", msg))
                        .with_span(*span)
                        .with_cause(msg.clone())
                        .with_help("check syntax matching CP language grammar rules.")
                }
            }
        }
    }

    pub fn to_diagnostics(&self) -> Vec<Diagnostic> {
        match self {
            ParseError::Multiple(diags) => diags.clone(),
            other => vec![other.to_diagnostic()],
        }
    }

    pub fn render_all(&self, source: Option<&str>, path: Option<&Path>) -> String {
        let diags = self.to_diagnostics();
        let mut out = String::new();
        for (i, d) in diags.iter().enumerate() {
            if i > 0 {
                out.push('\n');
            }
            out.push_str(&d.render(source, path));
        }
        out
    }

    pub fn to_json_report(&self, source: Option<&str>, path: Option<&Path>) -> String {
        let diags = self.to_diagnostics();
        let json_diags: Vec<_> = diags
            .iter()
            .map(|d| d.to_diagnostic_json(source, path))
            .collect();
        let errors = json_diags.len();
        let root_errors = json_diags.iter().filter(|d| d.cascade_of.is_none()).count();
        let report = crate::diagnostic::DiagnosticReport {
            status: "error".to_string(),
            errors,
            root_errors,
            diagnostics: json_diags,
        };
        serde_json::to_string(&report).unwrap_or_else(|_| "{}".to_string())
    }
}

pub type ParseResult<T> = Result<T, ParseError>;

pub struct Parser<'a> {
    lexer: Lexer<'a>,
    input: &'a str,
    peeked: Option<(Token, Span)>,
    peeked2: Option<(Token, Span)>,
    prev_token_end: usize,
    in_match_guard: bool,
    in_pipeline_rhs: usize,
    in_switch_arm: usize,
    in_paren_pattern: usize,
    recursion_depth: usize,
    expr_depth: usize,
    type_depth: usize,
    stmt_depth: usize,
    token_count: usize,
    pub errors: Vec<Diagnostic>,
}

impl<'a> Parser<'a> {
    pub fn new(input: &'a str) -> Self {
        Self {
            lexer: Lexer::new(input),
            input,
            peeked: None,
            peeked2: None,
            prev_token_end: 0,
            in_match_guard: false,
            in_pipeline_rhs: 0,
            in_switch_arm: 0,
            in_paren_pattern: 0,
            recursion_depth: 0,
            expr_depth: 0,
            type_depth: 0,
            stmt_depth: 0,
            token_count: 0,
            errors: Vec::new(),
        }
    }

    pub(super) fn with_expr_depth<T>(
        &mut self,
        f: impl FnOnce(&mut Self) -> ParseResult<T>,
    ) -> ParseResult<T> {
        let max = crate::limits::active_limits().max_expr_depth;
        let next = self.expr_depth + 1;
        if next > max {
            return Err(ParseError::Diagnostic(crate::limits::limit_diagnostic(
                crate::limits::LimitKind::ExprDepth,
                next,
                max,
                Some(self.peek_span()),
            )));
        }
        self.expr_depth = next;
        let saved_rec = self.recursion_depth;
        self.recursion_depth = 0;
        let res = f(self);
        self.recursion_depth = saved_rec;
        self.expr_depth -= 1;
        res
    }

    pub(super) fn with_type_depth<T>(
        &mut self,
        f: impl FnOnce(&mut Self) -> ParseResult<T>,
    ) -> ParseResult<T> {
        let max = crate::limits::active_limits().max_type_depth;
        let next = self.type_depth + 1;
        if next > max {
            return Err(ParseError::Diagnostic(crate::limits::limit_diagnostic(
                crate::limits::LimitKind::TypeDepth,
                next,
                max,
                Some(self.peek_span()),
            )));
        }
        self.type_depth = next;
        let saved_rec = self.recursion_depth;
        self.recursion_depth = 0;
        let res = f(self);
        self.recursion_depth = saved_rec;
        self.type_depth -= 1;
        res
    }

    pub(super) fn with_stmt_depth<T>(
        &mut self,
        f: impl FnOnce(&mut Self) -> ParseResult<T>,
    ) -> ParseResult<T> {
        let max = crate::limits::active_limits().max_stmt_depth;
        let next = self.stmt_depth + 1;
        if next > max {
            return Err(ParseError::Diagnostic(crate::limits::limit_diagnostic(
                crate::limits::LimitKind::StmtDepth,
                next,
                max,
                Some(self.peek_span()),
            )));
        }
        self.stmt_depth = next;
        let saved_rec = self.recursion_depth;
        self.recursion_depth = 0;
        let res = f(self);
        self.recursion_depth = saved_rec;
        self.stmt_depth -= 1;
        res
    }

    pub(super) fn bump(&mut self) -> ParseResult<(Token, Span)> {
        let (token, span) = if let Some(p) = self.peeked.take() {
            self.peeked = self.peeked2.take();
            p
        } else {
            let (token, range) = self.lexer.next().ok_or(ParseError::EndOfInput)?;
            (
                token,
                Span {
                    start: range.start,
                    end: range.end,
                },
            )
        };
        self.prev_token_end = span.end;
        self.token_count += 1;
        let max_tokens = crate::limits::active_limits().max_tokens;
        if self.token_count > max_tokens {
            return Err(ParseError::Diagnostic(crate::limits::limit_diagnostic(
                crate::limits::LimitKind::Tokens,
                self.token_count,
                max_tokens,
                Some(span),
            )));
        }
        Ok((token, span))
    }

    pub(super) fn peek(&mut self) -> Option<&Token> {
        if self.peeked.is_none() {
            let (token, range) = self.lexer.next()?;
            self.peeked = Some((
                token,
                Span {
                    start: range.start,
                    end: range.end,
                },
            ));
        }
        self.peeked.as_ref().map(|(t, _)| t)
    }

    pub(super) fn peek_next(&mut self) -> Option<&Token> {
        let _ = self.peek();
        if self.peeked2.is_none() {
            if let Some((token, range)) = self.lexer.next() {
                self.peeked2 = Some((
                    token,
                    Span {
                        start: range.start,
                        end: range.end,
                    },
                ));
            }
        }
        self.peeked2.as_ref().map(|(t, _)| t)
    }

    pub(super) fn peek_span(&mut self) -> Span {
        if self.peeked.is_none() {
            if let Some((token, range)) = self.lexer.next() {
                self.peeked = Some((
                    token,
                    Span {
                        start: range.start,
                        end: range.end,
                    },
                ));
            } else {
                return Span { start: 0, end: 0 };
            }
        }
        self.peeked
            .as_ref()
            .map(|(_, s)| *s)
            .unwrap_or(Span { start: 0, end: 0 })
    }

    pub(super) fn expect(&mut self, expected: Token) -> ParseResult<Span> {
        let (token, span) = self.bump()?;
        if token == expected {
            Ok(span)
        } else {
            Err(ParseError::ExpectedToken(expected, token, span))
        }
    }

    pub fn push_error(&mut self, diag: Diagnostic) {
        if let Some(last) = self.errors.last() {
            if last.span == diag.span && last.code == diag.code {
                return;
            }
        }
        let max_diags = crate::limits::active_limits().max_diagnostics;
        if self.errors.len() < max_diags {
            self.errors.push(diag);
        }
    }

    pub fn recover_stmt(&mut self) {
        let mut brace_depth: usize = 0;
        let mut iterations = 0;
        while let Some(tok) = self.peek() {
            iterations += 1;
            if iterations > 1000 {
                let _ = self.bump();
                return;
            }
            match tok {
                Token::LBrace => {
                    brace_depth += 1;
                    let _ = self.bump();
                }
                Token::RBrace => {
                    if brace_depth > 0 {
                        brace_depth -= 1;
                        let _ = self.bump();
                        if brace_depth == 0 {
                            return;
                        }
                    } else {
                        // Reached enclosing block's right brace
                        return;
                    }
                }
                Token::Semicolon => {
                    if brace_depth == 0 {
                        let _ = self.bump();
                        return;
                    } else {
                        let _ = self.bump();
                    }
                }
                Token::Let
                | Token::Const
                | Token::If
                | Token::While
                | Token::For
                | Token::Return
                | Token::Switch
                | Token::Break
                | Token::Continue
                | Token::Defer
                | Token::ErrDefer
                | Token::Unsafe
                    if brace_depth == 0 =>
                {
                    return;
                }
                _ => {
                    let _ = self.bump();
                }
            }
        }
    }

    pub fn recover_module_item(&mut self) {
        let mut brace_depth: usize = 0;
        let mut iterations = 0;
        while let Some(tok) = self.peek() {
            iterations += 1;
            if iterations > 1000 {
                let _ = self.bump();
                return;
            }
            match tok {
                Token::LBrace => {
                    brace_depth += 1;
                    let _ = self.bump();
                }
                Token::RBrace => {
                    if brace_depth > 0 {
                        brace_depth -= 1;
                        let _ = self.bump();
                        if brace_depth == 0 {
                            return;
                        }
                    } else {
                        let _ = self.bump();
                        return;
                    }
                }
                Token::Semicolon if brace_depth == 0 => {
                    let _ = self.bump();
                    return;
                }
                Token::Export
                | Token::Pub
                | Token::Private
                | Token::Import
                | Token::Class
                | Token::Struct
                | Token::Union
                | Token::Enum
                | Token::Fn
                | Token::Async
                | Token::TypeKw
                | Token::Const
                | Token::Let
                | Token::Var
                | Token::Trait
                | Token::Impl
                | Token::Interface
                | Token::At
                    if brace_depth == 0 =>
                {
                    return;
                }
                _ => {
                    let _ = self.bump();
                }
            }
        }
    }

    pub fn parse_module_with_recovery(&mut self) -> (Module, Vec<Diagnostic>) {
        if let Err(diag) = crate::limits::check_source_size(self.input.len()) {
            self.push_error(diag);
            return (
                Module {
                    span: Span { start: 0, end: 0 },
                    body: Vec::new(),
                },
                self.errors.clone(),
            );
        }
        let mut body = Vec::new();
        let start = self.peek_span().start;
        while self.peek().is_some() {
            let start_pos = self.peek_span().start;
            match self.parse_module_item() {
                Ok(items) => body.extend(items),
                Err(err) => {
                    let diag = err.to_diagnostic();
                    let is_limit_err = diag.code == "E0198";
                    self.push_error(diag);
                    if is_limit_err {
                        break;
                    }
                    self.recover_module_item();
                    if let Some(_) = self.peek() {
                        if self.peek_span().start == start_pos {
                            let _ = self.bump();
                        }
                    }
                }
            }
        }
        let end = self.peek_span().end;
        (
            Module {
                span: Span { start, end },
                body,
            },
            self.errors.clone(),
        )
    }

    pub fn parse_module(&mut self) -> ParseResult<Module> {
        let (module, errors) = self.parse_module_with_recovery();
        if !errors.is_empty() {
            return Err(ParseError::Multiple(errors));
        }
        Ok(module)
    }

    pub(super) fn validate_anon_container_expr(&mut self, raw_code: &str, base_offset: usize) {
        let trimmed = raw_code.trim();
        let (layout_prefix, rest) = if let Some(r) = trimmed.strip_prefix("packed") {
            if r.starts_with(char::is_whitespace) {
                ("@packed ", r.trim_start())
            } else {
                ("", trimmed)
            }
        } else if let Some(r) = trimmed.strip_prefix("extern") {
            if r.starts_with(char::is_whitespace) {
                ("@c ", r.trim_start())
            } else {
                ("", trimmed)
            }
        } else {
            ("", trimmed)
        };

        let is_struct_or_union = (rest.starts_with("struct")
            && rest.as_bytes().get("struct".len()).map_or(false, |b| {
                b.is_ascii_whitespace() || *b == b'{' || *b == b'('
            }))
            || (rest.starts_with("union")
                && rest.as_bytes().get("union".len()).map_or(false, |b| {
                    b.is_ascii_whitespace() || *b == b'{' || *b == b'('
                }));

        let is_enum = !is_struct_or_union
            && rest.starts_with("enum")
            && rest.as_bytes().get("enum".len()).map_or(false, |b| {
                b.is_ascii_whitespace() || *b == b'{' || *b == b'('
            });

        if !is_struct_or_union && !is_enum {
            return;
        }

        let Some(brace_idx) = rest.find('{') else {
            return;
        };

        let wrapped = if is_struct_or_union {
            format!(
                "{}{} __CpAnonStruct__ {}",
                layout_prefix,
                rest[..brace_idx].trim_end(),
                &rest[brace_idx..]
            )
        } else {
            let header_after_enum = rest["enum".len()..brace_idx].trim();
            format!(
                "enum __CpAnonEnum__{} {}",
                if header_after_enum.is_empty() {
                    String::new()
                } else {
                    format!(" {}", header_after_enum)
                },
                &rest[brace_idx..]
            )
        };

        let body_len = rest[brace_idx..].len();
        let wrapped_brace_offset = wrapped.len() - body_len;
        let rest_offset_in_raw = rest.as_ptr() as usize - raw_code.as_ptr() as usize;
        let orig_brace_offset = base_offset + rest_offset_in_raw + brace_idx;
        let input_len = self.input.len();

        let mut sub_parser = Parser::new(&wrapped);
        let (_module, diags) = sub_parser.parse_module_with_recovery();
        for mut diag in diags {
            if let Some(sp) = diag.span {
                if sp.start >= wrapped_brace_offset {
                    let mapped_start =
                        (orig_brace_offset + (sp.start - wrapped_brace_offset)).min(input_len);
                    let mapped_end = (orig_brace_offset
                        + sp.end.saturating_sub(wrapped_brace_offset))
                    .max(mapped_start)
                    .min(input_len);
                    diag.span = Some(Span {
                        start: mapped_start,
                        end: mapped_end,
                    });
                } else {
                    let mapped_start = base_offset.min(input_len);
                    let mapped_end = (base_offset + raw_code.len())
                        .max(mapped_start)
                        .min(input_len);
                    diag.span = Some(Span {
                        start: mapped_start,
                        end: mapped_end,
                    });
                }
            } else {
                let mapped_start = base_offset.min(input_len);
                let mapped_end = (base_offset + raw_code.len())
                    .max(mapped_start)
                    .min(input_len);
                diag.span = Some(Span {
                    start: mapped_start,
                    end: mapped_end,
                });
            }
            if diag.help.is_none() {
                diag.help = Some(
                    "fix the syntax error inside this anonymous struct/union/enum expression."
                        .to_string(),
                );
            }
            self.push_error(diag);
        }
    }

    pub(super) fn clone_lookahead(&self) -> Parser<'a> {
        Parser {
            lexer: self.lexer.clone(),
            input: self.input,
            peeked: self.peeked.clone(),
            peeked2: self.peeked2.clone(),
            prev_token_end: self.prev_token_end,
            in_match_guard: self.in_match_guard,
            in_pipeline_rhs: self.in_pipeline_rhs,
            in_switch_arm: self.in_switch_arm,
            in_paren_pattern: self.in_paren_pattern,
            recursion_depth: self.recursion_depth,
            expr_depth: self.expr_depth,
            type_depth: self.type_depth,
            stmt_depth: self.stmt_depth,
            token_count: self.token_count,
            errors: Vec::new(),
        }
    }

    pub(super) fn commit_lookahead(&mut self, probe: Parser<'a>) {
        self.lexer = probe.lexer;
        self.peeked = probe.peeked;
        self.peeked2 = probe.peeked2;
        self.prev_token_end = probe.prev_token_end;
        self.token_count = probe.token_count;
        for diag in probe.errors {
            self.push_error(diag);
        }
    }

    pub(super) fn is_match_expr_after_kw(&mut self, kw_span: Span) -> bool {
        match self.peek() {
            None
            | Some(
                Token::Semicolon
                | Token::RParen
                | Token::RBracket
                | Token::RBrace
                | Token::Comma
                | Token::Colon
                | Token::ColonAssign
                | Token::Assign
                | Token::PlusAssign
                | Token::MinusAssign
                | Token::StarAssign
                | Token::SlashAssign
                | Token::PercentAssign
                | Token::AmpAssign
                | Token::PipeAssign
                | Token::CaretAssign
                | Token::ShlAssign
                | Token::ShrAssign
                | Token::QuestionQuestionAssign
                | Token::WrappingAddAssign
                | Token::WrappingSubAssign
                | Token::WrappingMulAssign
                | Token::SaturatingAddAssign
                | Token::SaturatingSubAssign
                | Token::SaturatingMulAssign
                | Token::SaturatingShlAssign
                | Token::Eq
                | Token::NotEq
                | Token::Less
                | Token::LessEq
                | Token::Greater
                | Token::GreaterEq
                | Token::AmpAmp
                | Token::PipePipe
                | Token::QuestionQuestion
                | Token::QuestionDot
                | Token::DotQuestion
                | Token::Question
                | Token::Plus
                | Token::PlusPlus
                | Token::WrappingAdd
                | Token::WrappingSub
                | Token::WrappingMul
                | Token::SaturatingAdd
                | Token::SaturatingSub
                | Token::SaturatingMul
                | Token::SaturatingShl
                | Token::Slash
                | Token::Percent
                | Token::Pipe
                | Token::Caret
                | Token::Shl
                | Token::Shr
                | Token::Pipeline
                | Token::As
                | Token::In
                | Token::Of
                | Token::Catch
                | Token::DotDot
                | Token::DotDotEq
                | Token::DotDotDot
                | Token::FatArrow
                | Token::Arrow
                | Token::Else
                | Token::LBrace,
            ) => return false,
            Some(Token::Dot) => {
                if self.peek_span().start == kw_span.end {
                    return false;
                }
            }
            Some(Token::LParen) => {
                // Fast O(n) balanced-paren scan for the common `match (disc) { ... }` form
                // to avoid recursive lookahead cost on nested match expressions.
                let mut probe = self.clone_lookahead();
                let mut depth = 0usize;
                while let Ok((tok, _)) = probe.bump() {
                    match tok {
                        Token::LParen => depth += 1,
                        Token::RParen => {
                            depth -= 1;
                            if depth == 0 {
                                break;
                            }
                        }
                        _ => {}
                    }
                }
                if depth == 0 {
                    match probe.peek() {
                        Some(Token::LBrace) => return true,
                        None
                        | Some(
                            Token::Semicolon
                            | Token::RParen
                            | Token::RBracket
                            | Token::RBrace
                            | Token::Comma
                            | Token::Colon
                            | Token::Assign
                            | Token::Else,
                        ) => return false,
                        _ => {}
                    }
                }
            }
            _ => {}
        }
        let mut probe = self.clone_lookahead();
        probe.parse_expr().is_ok() && probe.peek() == Some(&Token::LBrace)
    }

    pub(super) fn is_match_expr_at_current(&mut self) -> bool {
        let mut probe = self.clone_lookahead();
        match probe.bump() {
            Ok((Token::Match | Token::Switch, kw_span)) => probe.is_match_expr_after_kw(kw_span),
            _ => false,
        }
    }

    pub(super) fn is_async_paren_arrow(&mut self) -> bool {
        if self.peek() != Some(&Token::LParen) {
            return false;
        }
        let mut probe = self.clone_lookahead();
        let mut depth = 0usize;
        while let Ok((tok, _)) = probe.bump() {
            match tok {
                Token::LParen => depth += 1,
                Token::RParen => {
                    depth -= 1;
                    if depth == 0 {
                        break;
                    }
                }
                _ => {}
            }
        }
        if depth != 0 {
            return false;
        }
        if probe.peek() == Some(&Token::Colon) {
            let _ = probe.bump();
            if probe.parse_type().is_err() {
                return false;
            }
        }
        probe.peek() == Some(&Token::FatArrow)
    }

    pub(super) fn is_decl_keyword(t: &Token) -> bool {
        matches!(
            t,
            Token::Export
                | Token::Pub
                | Token::Const
                | Token::Let
                | Token::Var
                | Token::ThreadLocal
                | Token::Fn
                | Token::Async
                | Token::Static
                | Token::Unsafe
                | Token::Class
                | Token::Struct
                | Token::Union
                | Token::Ref
                | Token::Meta
                | Token::Dec
                | Token::Macro
                | Token::Trait
                | Token::Impl
                | Token::Enum
                | Token::Interface
                | Token::ErrorKw
                | Token::TypeKw
        ) || matches!(t, Token::Ident(id) if id == "extern" || id == "inline" || id == "noinline")
    }
}

pub(super) fn left_span(expr: &Expr) -> Span {
    match expr {
        Expr::Ident(i) => i.span,
        Expr::Lit(_) => Span { start: 0, end: 0 },
        Expr::Bin(b) => b.span,
        Expr::Call(c) | Expr::OptCall(c) | Expr::New(c) => c.span,
        Expr::Member(m) | Expr::OptMember(m) => m.span,
        Expr::Slice(s) => s.span,
        Expr::Match(m) => m.span,
        Expr::Spawn(s) => s.span,
        Expr::Receive(_) => Span { start: 0, end: 0 },
        Expr::Zig(z) => z.span,
        Expr::Question(e) | Expr::ErrWrap(e) | Expr::BoxNew(e) | Expr::Unwrap(e) => left_span(e),
        Expr::QuestionFallback { expr, .. } | Expr::Catch { expr, .. } => left_span(expr),
        Expr::NullCoalesce { left, .. } => left_span(left),
        Expr::Downcast { obj, .. } => left_span(obj),
        Expr::Array(_) => Span { start: 0, end: 0 },
        Expr::ArrayRepeat(val, _) => left_span(val),
        Expr::Object(_) | Expr::Dict(_) => Span { start: 0, end: 0 },
        Expr::Index { obj, .. } => left_span(obj),
        Expr::Arrow(a) => a.span,
        Expr::EnumInit(e) => e.span,
        Expr::Template(t) => t.span,
        Expr::Await(e) => left_span(e),
        Expr::Move(e) => left_span(e),
        Expr::Borrow(e, _) => left_span(e),
        Expr::Builtin(b) => b.span,
        Expr::ReflectType { span, .. }
        | Expr::ReflectOf { span, .. }
        | Expr::TypeVal { span, .. } => *span,
        Expr::PipePlaceholder(span) => *span,
        Expr::Range { span, .. } => *span,
        Expr::Cast { span, .. } => *span,
        Expr::Deref(d) => left_span(d),
        Expr::BitNot(d) => left_span(d),
        Expr::Neg(d) => left_span(d),
        Expr::Unsafe(b) | Expr::Comptime(b) | Expr::Arena(b) => b.span,
        Expr::ComptimeExpr(e) => left_span(e),
        Expr::If(i) => i.span,
        Expr::Continue(span) | Expr::LabeledContinue(span, _) => *span,
        Expr::Break(span, _) | Expr::LabeledBreak(span, _, _) => *span,
        Expr::LabeledBlock { block, .. } => block.span,
        Expr::While { stmt, .. } => stmt.span,
        Expr::Return(span, _) => *span,
        Expr::InlineAsm { span, .. } | Expr::ComptimeMap { span, .. } => *span,
    }
}

pub(super) fn right_span(expr: &Expr) -> Span {
    match expr {
        Expr::Ident(i) => i.span,
        Expr::Lit(_) => Span { start: 0, end: 0 },
        Expr::Bin(b) => right_span(&b.right),
        Expr::Call(c) | Expr::OptCall(c) | Expr::New(c) => Span {
            start: 0,
            end: c.span.end,
        },
        Expr::Member(m) | Expr::OptMember(m) => m.span,
        Expr::Slice(s) => s.span,
        Expr::Match(m) => m.span,
        Expr::Spawn(s) => s.span,
        Expr::Receive(_) => Span { start: 0, end: 0 },
        Expr::Zig(z) => z.span,
        Expr::Question(e) | Expr::ErrWrap(e) | Expr::BoxNew(e) | Expr::Unwrap(e) => right_span(e),
        Expr::QuestionFallback { fallback, .. } => right_span(fallback),
        Expr::NullCoalesce { right, .. } => right_span(right),
        Expr::Catch { expr, .. } => right_span(expr),
        Expr::Downcast { target_ty, .. } => target_ty.span,
        Expr::Array(_) => Span { start: 0, end: 0 },
        Expr::ArrayRepeat(_, count) => right_span(count),
        Expr::Object(_) | Expr::Dict(_) => Span { start: 0, end: 0 },
        Expr::Index { index, .. } => right_span(index),
        Expr::Arrow(a) => a.span,
        Expr::EnumInit(e) => e.span,
        Expr::Template(t) => t.span,
        Expr::Await(e) => right_span(e),
        Expr::Move(e) => right_span(e),
        Expr::Borrow(e, _) => right_span(e),
        Expr::Builtin(b) => b.span,
        Expr::ReflectType { span, .. }
        | Expr::ReflectOf { span, .. }
        | Expr::TypeVal { span, .. } => *span,
        Expr::PipePlaceholder(span) => *span,
        Expr::Range { span, .. } => *span,
        Expr::Cast { span, .. } => *span,
        Expr::Deref(d) => right_span(d),
        Expr::BitNot(d) => right_span(d),
        Expr::Neg(d) => right_span(d),
        Expr::Unsafe(b) | Expr::Comptime(b) | Expr::Arena(b) => b.span,
        Expr::ComptimeExpr(e) => right_span(e),
        Expr::If(i) => i.span,
        Expr::Continue(span) | Expr::LabeledContinue(span, _) => *span,
        Expr::Break(span, val) | Expr::LabeledBreak(span, _, val) => {
            val.as_ref().map(|v| right_span(v)).unwrap_or(*span)
        }
        Expr::LabeledBlock { block, .. } => block.span,
        Expr::While { stmt, .. } => stmt.span,
        Expr::Return(span, val) => val.as_ref().map(|v| right_span(v)).unwrap_or(*span),
        Expr::InlineAsm { span, .. } | Expr::ComptimeMap { span, .. } => *span,
    }
}

pub fn expr_to_member_str(expr: &Expr) -> Option<String> {
    match expr {
        Expr::Ident(id) => Some(id.sym.clone()),
        Expr::Member(m) => {
            let base = expr_to_member_str(&m.obj)?;
            Some(format!("{}.{}", base, m.prop.sym))
        }
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::codegen::Codegen;

    #[test]
    fn match_ident_assignment_and_negation_with_real_match() {
        let src = r#"
fn filter_indices(only_indices: ([]const u32)?, limit: usize): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < limit) {
        defer i += 1;
        if (allowed := only_indices) {
            let match = false;
            for (idx of allowed) {
                if (idx == i) {
                    match = true;
                    break;
                }
            }
            if (!match) continue;
        }
        let kind = match (i) {
            0 => 10,
            else => 20,
        };
        let kind2 = match i {
            0 => 1,
            else => 2,
        };
        count += kind + kind2;
    }
    return count;
}
"#;
        let mut parser = Parser::new(src);
        let (module, diags) = parser.parse_module_with_recovery();
        assert!(
            diags.is_empty(),
            "expected zero parse diagnostics, got: {:?}",
            diags
        );
        let mut codegen = Codegen::new();
        codegen.is_lib_mode = true;
        let zig = codegen.generate_module(&module);
        assert!(
            zig.contains("match = true;"),
            "missing `match = true;` in generated zig:\n{}",
            zig
        );
        assert!(
            zig.contains("if ((!match))"),
            "missing `if ((!match))` in generated zig:\n{}",
            zig
        );
        assert!(
            zig.contains("switch (i)"),
            "missing genuine `match (i)` lowering in generated zig:\n{}",
            zig
        );
    }

    #[test]
    fn contextual_keywords_as_idents_and_walrus_capture() {
        let src = r#"
fn check_contextual(opt: u32?, flag: bool): u32 {
    let from: u32 = 1;
    let type: u32 = 2;
    let ref: u32 = 3;
    let async: bool = flag;
    let switch: bool = false;
    let match: u32 = 0;
    from += 1;
    type = from + ref;
    if (!async) {
        switch = true;
    }
    if (switch) {
        match = type - 1;
    }
    if (match := opt) {
        return match + from;
    }
    return match;
}
"#;
        let mut parser = Parser::new(src);
        let (_module, diags) = parser.parse_module_with_recovery();
        assert!(
            diags.is_empty(),
            "expected zero parse diagnostics for contextual keywords, got: {:?}",
            diags
        );
    }

    #[test]
    fn range_pattern_never_wipes_prior_parse_errors() {
        let src = r#"
fn broken_before_range(x: bool, c: u8): u32 {
    if (x) {
        let a = ;
        return 1;
    }
    return switch (c) {
        '0'..='9' => 10,
        else => 20,
    };
}
"#;
        let mut parser = Parser::new(src);
        let (_module, diags) = parser.parse_module_with_recovery();
        assert!(
            !diags.is_empty(),
            "parse error before range pattern `'0'..='9'` MUST NOT be silently wiped!"
        );
        let mut parser2 = Parser::new(src);
        assert!(
            parser2.parse_module().is_err(),
            "parse_module() must return Err when prior syntax error precedes a range pattern"
        );
    }

    #[test]
    fn catch_error_capture_vs_parenthesized_fallback_expr() {
        let src = r#"
fn test_catch(a: i32, fallback: u32): u32 {
    let r1: u32 = may_fail() catch (e) {
        * = e;
        return 0;
    };
    let r2: u32 = may_fail() catch (e) blk: {
        * = e;
        break :blk 1;
    };
    let r3: u32 = may_fail() catch (a as u32);
    let r4: u32 = may_fail() catch (1 + 2);
    let r5: u32 = may_fail() catch (fallback);
    return r1 + r2 + r3 + r4 + r5;
}
"#;
        let mut parser = Parser::new(src);
        let (module, diags) = parser.parse_module_with_recovery();
        assert!(
            diags.is_empty(),
            "expected zero parse diagnostics for catch forms, got: {:?}",
            diags
        );
        let func = match &module.body[0] {
            ModuleItem::Decl(Decl::Func(f)) => f,
            other => panic!("expected ModuleItem::Decl(Decl::Func), got {:?}", other),
        };
        let mut catch_idents: Vec<Option<String>> = Vec::new();
        for stmt in &func.body.body {
            if let Stmt::Var(v) = stmt {
                if let Some(Expr::Catch { err_ident, .. }) = &v.init {
                    catch_idents.push(err_ident.as_ref().map(|id| id.sym.clone()));
                }
            }
        }
        assert_eq!(
            catch_idents,
            vec![
                Some("e".to_string()),
                Some("e".to_string()),
                None,
                None,
                None,
            ]
        );
    }
}
