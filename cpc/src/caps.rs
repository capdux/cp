// Origin: Design absorbed from _ref/blood (MIT, anomalyco/blood)

//! Package Capability & FFI Boundary Enforcement for CP.
//!
//! Enforces static capability grants (`fs`, `net`, `process`, `env`, `stdio`,
//! `clock`, `random`, `ffi`, `unsafe`) and hard boundaries on FFI (`E0240`) and
//! `unsafe` / `zig {}` escape hatches (`E0241`), driven either by CLI flags
//! (`--caps=...`, `--deny-ffi`, `--deny-unsafe`) or automatically by the
//! nearest `cap.json` manifest.

use crate::ast::{self, *};
use crate::diagnostic::Diagnostic;
use crate::Span;
use serde::{Deserialize, Serialize};
use std::collections::HashSet;
use std::fmt;
use std::fs;
use std::path::{Path, PathBuf};

/// Compatibility alias for `ast::Module`.
pub type Program = ast::Module;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, PartialOrd, Ord, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum CapKind {
    Fs,
    Net,
    Process,
    Env,
    Stdio,
    Clock,
    Random,
    Ffi,
    Unsafe,
}

impl CapKind {
    pub fn as_str(&self) -> &'static str {
        match self {
            CapKind::Fs => "fs",
            CapKind::Net => "net",
            CapKind::Process => "process",
            CapKind::Env => "env",
            CapKind::Stdio => "stdio",
            CapKind::Clock => "clock",
            CapKind::Random => "random",
            CapKind::Ffi => "ffi",
            CapKind::Unsafe => "unsafe",
        }
    }

    pub fn from_name(s: &str) -> Option<Self> {
        match s.trim().to_ascii_lowercase().as_str() {
            "fs" | "filesystem" => Some(CapKind::Fs),
            "net" | "network" | "http" | "ws" | "tls" | "dns" => Some(CapKind::Net),
            "process" | "proc" | "shell" | "exec" => Some(CapKind::Process),
            "env" => Some(CapKind::Env),
            "stdio" | "io" => Some(CapKind::Stdio),
            "clock" | "time" => Some(CapKind::Clock),
            "random" | "rand" => Some(CapKind::Random),
            "ffi" | "c" => Some(CapKind::Ffi),
            "unsafe" => Some(CapKind::Unsafe),
            _ => None,
        }
    }
}

impl fmt::Display for CapKind {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(self.as_str())
    }
}

/// Parse a comma-separated capability list (e.g. `"fs,net,clock"` or `"none"` / `""`).
pub fn parse_caps_csv(csv: &str) -> Result<Vec<CapKind>, String> {
    let trimmed = csv.trim();
    if trimmed.is_empty() || trimmed.eq_ignore_ascii_case("none") {
        return Ok(Vec::new());
    }
    let mut caps = Vec::new();
    for raw in trimmed.split(',') {
        let part = raw.trim();
        if part.is_empty() {
            continue;
        }
        match CapKind::from_name(part) {
            Some(c) => {
                if !caps.contains(&c) {
                    caps.push(c);
                }
            }
            None => {
                return Err(format!(
                    "unknown capability '{}'; valid capabilities are: fs, net, process, env, stdio, clock, random, ffi, unsafe (or 'none')",
                    part
                ));
            }
        }
    }
    Ok(caps)
}

#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct PackageCaps {
    /// `None` means unrestricted (full backwards compatibility).
    /// `Some(list)` restricts imports/operations to only the listed capabilities.
    pub caps: Option<Vec<CapKind>>,
    pub allow_ffi: bool,
    pub allow_unsafe: bool,
}

impl Default for PackageCaps {
    fn default() -> Self {
        Self::unrestricted()
    }
}

impl PackageCaps {
    pub fn unrestricted() -> Self {
        Self {
            caps: None,
            allow_ffi: true,
            allow_unsafe: true,
        }
    }

    pub fn is_restricted(&self) -> bool {
        self.caps.is_some() || !self.allow_ffi || !self.allow_unsafe
    }

    pub fn allows_cap(&self, cap: CapKind) -> bool {
        match cap {
            CapKind::Ffi => self.allows_ffi(),
            CapKind::Unsafe => self.allows_unsafe(),
            other => match &self.caps {
                None => true,
                Some(list) => list.contains(&other),
            },
        }
    }

    pub fn allows_ffi(&self) -> bool {
        if !self.allow_ffi {
            return false;
        }
        match &self.caps {
            None => true,
            Some(list) => list.contains(&CapKind::Ffi),
        }
    }

    pub fn allows_unsafe(&self) -> bool {
        if !self.allow_unsafe {
            return false;
        }
        match &self.caps {
            None => true,
            Some(list) => list.contains(&CapKind::Unsafe),
        }
    }

    /// Merge CLI overrides on top of an existing policy (e.g. from `cap.json`).
    pub fn with_cli_overrides(
        mut self,
        cli_caps: Option<Vec<CapKind>>,
        deny_ffi: bool,
        deny_unsafe: bool,
    ) -> Self {
        if let Some(c) = cli_caps {
            self.caps = Some(c);
        }
        if deny_ffi {
            self.allow_ffi = false;
        }
        if deny_unsafe {
            self.allow_unsafe = false;
        }
        self
    }
}

#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct CapViolation {
    pub code: String,
    pub cap: CapKind,
    pub message: String,
    pub file: PathBuf,
    pub span: Span,
    pub cause: String,
    pub help: String,
    pub suggestion: String,
}

impl CapViolation {
    pub fn to_diagnostic(&self) -> Diagnostic {
        Diagnostic::new(self.code.clone(), self.message.clone())
            .with_span(self.span)
            .with_cause(self.cause.clone())
            .with_help(self.help.clone())
            .with_suggestion(self.suggestion.clone())
    }
}

/// Walk upward from `file_path` to locate the nearest `cap.json`.
/// Returns `Some(PackageCaps)` only if that manifest explicitly declares
/// `"caps"`, `"allow_ffi"`, or `"allow_unsafe"` (or a nested `"capabilities"` object).
pub fn load_caps_from_manifest(file_path: &Path) -> Option<PackageCaps> {
    let abs = fs::canonicalize(file_path).unwrap_or_else(|_| {
        if file_path.is_absolute() {
            file_path.to_path_buf()
        } else {
            std::env::current_dir()
                .map(|d| d.join(file_path))
                .unwrap_or_else(|_| file_path.to_path_buf())
        }
    });

    let mut cur = if abs.is_dir() {
        Some(abs.as_path())
    } else {
        abs.parent()
    };

    while let Some(dir) = cur {
        let manifest = dir.join("cap.json");
        if manifest.is_file() {
            let text = fs::read_to_string(&manifest).ok()?;
            let val: serde_json::Value = serde_json::from_str(&text).ok()?;
            return parse_manifest_caps(&val);
        }
        cur = dir.parent();
    }
    None
}

fn parse_manifest_caps(root: &serde_json::Value) -> Option<PackageCaps> {
    let obj = root.as_object()?;
    let target = obj
        .get("capabilities")
        .and_then(|v| v.as_object())
        .unwrap_or(obj);

    let has_caps = target.get("caps").is_some();
    let has_allow_ffi = target.get("allow_ffi").is_some();
    let has_allow_unsafe = target.get("allow_unsafe").is_some();

    if !has_caps && !has_allow_ffi && !has_allow_unsafe {
        return None;
    }

    let caps = target.get("caps").and_then(|v| v.as_array()).map(|arr| {
        arr.iter()
            .filter_map(|item| item.as_str().and_then(CapKind::from_name))
            .collect::<Vec<_>>()
    });

    let allow_ffi = target
        .get("allow_ffi")
        .and_then(|v| v.as_bool())
        .unwrap_or(true);
    let allow_unsafe = target
        .get("allow_unsafe")
        .and_then(|v| v.as_bool())
        .unwrap_or(true);

    // If manifest explicitly sets allow_ffi: true, allow_unsafe: true, and no caps array,
    // treat as unrestricted (no enforcement needed).
    let policy = PackageCaps {
        caps,
        allow_ffi,
        allow_unsafe,
    };
    if policy.is_restricted() {
        Some(policy)
    } else {
        None
    }
}

/// Map a CP import source specifier (e.g. `"cap:fs"`, `"cap:http/server"`) to the
/// required capability, if any.
pub fn required_cap_for_import(source: &str) -> Option<CapKind> {
    let rest = source.strip_prefix("cap:")?;
    let top = rest.split('/').next().unwrap_or(rest).trim();
    match top {
        "fs" => Some(CapKind::Fs),
        "net" | "http" | "ws" | "tls" | "dns" => Some(CapKind::Net),
        "process" | "shell" | "exec" => Some(CapKind::Process),
        "env" => Some(CapKind::Env),
        "io" | "stdio" => Some(CapKind::Stdio),
        "time" | "clock" => Some(CapKind::Clock),
        "rand" | "random" => Some(CapKind::Random),
        _ => None,
    }
}

/// Static capability, FFI boundary, and unsafe-block checker.
pub fn check_capabilities(
    file_path: &Path,
    source: &str,
    program: &ast::Module,
    policy: &PackageCaps,
) -> Vec<CapViolation> {
    if !policy.is_restricted() {
        return Vec::new();
    }

    let mut checker = CapChecker {
        file_path: file_path.to_path_buf(),
        source,
        policy,
        violations: Vec::new(),
        seen: HashSet::new(),
    };
    checker.check_module(program);
    checker.violations
}

struct CapChecker<'a> {
    file_path: PathBuf,
    source: &'a str,
    policy: &'a PackageCaps,
    violations: Vec<CapViolation>,
    seen: HashSet<(String, usize, usize)>,
}

impl<'a> CapChecker<'a> {
    fn push_violation(&mut self, v: CapViolation) {
        let key = (v.code.clone(), v.span.start, v.span.end);
        if self.seen.insert(key) {
            self.violations.push(v);
        }
    }

    fn emit_cap_denied(&mut self, cap: CapKind, import_src: &str, span: Span) {
        let granted = match &self.policy.caps {
            Some(list) if !list.is_empty() => list
                .iter()
                .map(|c| c.as_str())
                .collect::<Vec<_>>()
                .join(", "),
            Some(_) => "none".to_string(),
            None => "all".to_string(),
        };
        self.push_violation(CapViolation {
            code: "E0242".to_string(),
            cap,
            message: format!(
                "import '{}' requires capability '{}', which is not granted by package policy",
                import_src, cap
            ),
            file: self.file_path.clone(),
            span,
            cause: format!(
                "active capability policy grants [{}], but '{}' requires '{}'.",
                granted, import_src, cap
            ),
            help: format!(
                "declare '{}' in cap.json \"caps\" array or pass `--caps={}` to cpc check, or remove the '{}' import for pure/sandboxed modules.",
                cap, cap, import_src
            ),
            suggestion: format!(
                "add \"{}\" to cap.json \"caps\" (e.g. {{\"caps\": [\"{}\"]}}) or inject the dependency from a privileged caller",
                cap, cap
            ),
        });
    }

    fn emit_ffi_denied(&mut self, construct: &str, span: Span) {
        self.push_violation(CapViolation {
            code: "E0240".to_string(),
            cap: CapKind::Ffi,
            message: format!(
                "FFI boundary construct '{}' is forbidden by package capability policy",
                construct
            ),
            file: self.file_path.clone(),
            span,
            cause: format!(
                "this package enforces an FFI boundary (allow_ffi=false or missing 'ffi' capability), disallowing '{}'.",
                construct
            ),
            help: "keep FFI declarations isolated inside dedicated @cap/* binding packages with \"allow_ffi\": true / \"ffi\" capability.".to_string(),
            suggestion: format!(
                "remove '{}' or grant FFI access via cap.json (\"allow_ffi\": true, \"caps\": [..., \"ffi\"])",
                construct
            ),
        });
    }

    fn emit_unsafe_denied(&mut self, construct: &str, span: Span) {
        self.push_violation(CapViolation {
            code: "E0241".to_string(),
            cap: CapKind::Unsafe,
            message: format!(
                "unsafe escape construct '{}' is forbidden by package capability policy",
                construct
            ),
            file: self.file_path.clone(),
            span,
            cause: format!(
                "this package disallows unsafe escape hatches (allow_unsafe=false or missing 'unsafe' capability), rejecting '{}'.",
                construct
            ),
            help: "use Safe CP RAII containers and standard library APIs instead of `unsafe { ... }` or `zig { ... }`.".to_string(),
            suggestion: format!(
                "replace '{}' with safe CP code, or explicitly enable it in cap.json (\"allow_unsafe\": true, \"caps\": [..., \"unsafe\"])",
                construct
            ),
        });
    }

    fn check_import_source(&mut self, source: &str, span: Span) {
        if let Some(cap) = required_cap_for_import(source) {
            if !self.policy.allows_cap(cap) {
                self.emit_cap_denied(cap, source, span);
            }
        }
    }

    fn has_ffi_meta(meta: &[MetaItem]) -> Option<&MetaItem> {
        meta.iter()
            .find(|m| m.name.sym == "extern" || m.name.sym == "c")
    }

    fn check_module(&mut self, module: &Module) {
        for item in &module.body {
            self.check_module_item(item);
        }
    }

    fn check_module_item(&mut self, item: &ModuleItem) {
        match item {
            ModuleItem::Import(imp) => {
                self.check_import_source(&imp.source, imp.span);
            }
            ModuleItem::Export(exp) => {
                if let Some(ref src) = exp.source {
                    self.check_import_source(src, exp.span);
                }
            }
            ModuleItem::Decl(decl) => self.check_decl(decl),
            ModuleItem::Stmt(stmt) => self.check_stmt(stmt),
        }
    }

    fn check_decl(&mut self, decl: &Decl) {
        match decl {
            Decl::Func(f) => self.check_function(f),
            Decl::Class(c) => self.check_class(c),
            Decl::Enum(e) => {
                if !self.policy.allows_unsafe() && !e.extra_zig.is_empty() {
                    self.emit_unsafe_denied("zig { ... }", e.span);
                }
                for v in &e.variants {
                    if let Some(ref fs) = v.fields {
                        for f in fs {
                            if let Some(ref def) = f.default {
                                self.check_expr(def);
                            }
                        }
                    }
                    if let Some(ref val) = v.value {
                        self.check_expr(val);
                    }
                }
                for m in &e.methods {
                    self.check_function(m);
                }
                for tb in &e.test_blocks {
                    self.check_block(&tb.body);
                }
            }
            Decl::Trait(t) => {
                for m in &t.methods {
                    if m.is_unsafe && !self.policy.allows_unsafe() {
                        self.emit_unsafe_denied("unsafe fn", m.span);
                    }
                    if let Some(ref body) = m.default_body {
                        self.check_block(body);
                    }
                }
            }
            Decl::Impl(imp) => {
                for m in &imp.methods {
                    self.check_function(m);
                }
            }
            Decl::Interface(iface) => {
                for m in &iface.methods {
                    if m.is_unsafe && !self.policy.allows_unsafe() {
                        self.emit_unsafe_denied("unsafe fn", m.span);
                    }
                }
            }
            Decl::CInclude(ci) => {
                if !self.policy.allows_ffi() {
                    self.emit_ffi_denied(&format!("@cInclude(\"{}\")", ci.header), ci.span);
                }
            }
            Decl::Macro(mac) => {
                self.check_block(&mac.body);
                for m in &mac.methods {
                    self.check_function(m);
                }
            }
            Decl::Dec(dd) => self.check_block(&dd.body),
            Decl::Fuzz(fz) => self.check_block(&fz.body),
            Decl::CfgIf {
                cond,
                then_items,
                else_items,
                ..
            } => {
                self.check_expr(cond);
                for it in then_items {
                    self.check_module_item(it);
                }
                for it in else_items {
                    self.check_module_item(it);
                }
            }
            Decl::ErrorSet(_) | Decl::Meta(_) | Decl::TypeAlias(_) => {}
        }
    }

    fn check_class(&mut self, c: &Class) {
        if !self.policy.allows_ffi() {
            if let Some(m) = Self::has_ffi_meta(&c.meta) {
                self.emit_ffi_denied(&format!("{} struct {}", m.name.sym, c.ident.sym), m.span);
            }
        }
        if !self.policy.allows_unsafe() && !c.extra_zig.is_empty() {
            self.emit_unsafe_denied("zig { ... }", c.span);
        }
        for f in &c.fields {
            if let Some(ref def) = f.default {
                self.check_expr(def);
            }
        }
        for m in &c.methods {
            self.check_function(m);
        }
        for nested in &c.nested_classes {
            self.check_class(nested);
        }
        for tb in &c.test_blocks {
            self.check_block(&tb.body);
        }
    }

    fn check_function(&mut self, f: &Function) {
        if !self.policy.allows_ffi() {
            if let Some(m) = Self::has_ffi_meta(&f.meta) {
                self.emit_ffi_denied(&format!("{} fn {}", m.name.sym, f.ident.sym), f.span);
            }
        }
        if f.is_unsafe && !self.policy.allows_unsafe() {
            self.emit_unsafe_denied(&format!("unsafe fn {}", f.ident.sym), f.span);
        }
        for p in &f.params {
            if let Some(ref def) = p.default {
                self.check_expr(def);
            }
        }
        self.check_block(&f.body);
    }

    fn check_block(&mut self, block: &BlockStmt) {
        for stmt in &block.body {
            self.check_stmt(stmt);
        }
    }

    fn check_stmt(&mut self, stmt: &Stmt) {
        match stmt {
            Stmt::Expr(e) => self.check_expr(e),
            Stmt::Var(v) => {
                if (v.is_extern || v.is_c) && !self.policy.allows_ffi() {
                    self.emit_ffi_denied("extern declaration", v.span);
                }
                if let Some(ref init) = v.init {
                    self.check_expr(init);
                }
            }
            Stmt::Return(r) => {
                if let Some(ref arg) = r.arg {
                    self.check_expr(arg);
                }
            }
            Stmt::Break | Stmt::Continue => {}
            Stmt::If(i) => {
                self.check_expr(&i.test);
                self.check_stmt(&i.cons);
                if let Some(ref alt) = i.alt {
                    self.check_stmt(alt);
                }
            }
            Stmt::While(w) => {
                self.check_expr(&w.test);
                if let Some(ref ce) = w.continue_expr {
                    self.check_expr(ce);
                }
                self.check_stmt(&w.body);
            }
            Stmt::For(f) => {
                self.check_expr(&f.expr);
                self.check_stmt(&f.body);
            }
            Stmt::Match(m) => {
                self.check_expr(&m.disc);
                for arm in &m.arms {
                    if let Some(ref g) = arm.guard {
                        self.check_expr(g);
                    }
                    self.check_stmt(&arm.body);
                }
            }
            Stmt::Spawn(s) => {
                self.check_expr(&s.callee);
                for a in &s.args {
                    self.check_expr(a);
                }
            }
            Stmt::Defer(d) | Stmt::ErrDefer(d) => self.check_stmt(d),
            Stmt::UnsafeBlock(b) => {
                if !self.policy.allows_unsafe() {
                    self.emit_unsafe_denied("unsafe { ... }", b.span);
                }
                self.check_block(b);
            }
            Stmt::ComptimeBlock(b) | Stmt::Block(b) | Stmt::ArenaBlock(b) => self.check_block(b),
            Stmt::TryCatch(tc) => {
                self.check_block(&tc.try_block);
                if let Some(ref cb) = tc.catch_body {
                    self.check_stmt(cb);
                }
            }
            Stmt::Func(f) => self.check_function(f),
            Stmt::Fuzz(fz) => self.check_block(&fz.body),
        }
    }

    fn check_expr(&mut self, expr: &Expr) {
        match expr {
            Expr::Ident(_) | Expr::Lit(_) | Expr::PipePlaceholder(_) | Expr::Continue(_) => {}
            Expr::Bin(b) => {
                self.check_expr(&b.left);
                self.check_expr(&b.right);
            }
            Expr::Call(c) | Expr::New(c) | Expr::OptCall(c) => {
                self.check_expr(&c.callee);
                for a in &c.args {
                    self.check_expr(a);
                }
            }
            Expr::Member(m) | Expr::OptMember(m) => {
                if !self.policy.allows_ffi() {
                    if let Expr::Ident(obj_id) = &*m.obj {
                        if obj_id.sym == "std" && m.prop.sym == "c" {
                            self.emit_ffi_denied("std.c.*", m.span);
                        }
                    }
                }
                self.check_expr(&m.obj);
            }
            Expr::Slice(s) => {
                self.check_expr(&s.obj);
                if let Some(ref st) = s.start {
                    self.check_expr(st);
                }
                if let Some(ref e) = s.end {
                    self.check_expr(e);
                }
                if let Some(ref sent) = s.sentinel {
                    self.check_expr(sent);
                }
            }
            Expr::Match(m) => {
                self.check_expr(&m.disc);
                for arm in &m.arms {
                    if let Some(ref g) = arm.guard {
                        self.check_expr(g);
                    }
                    self.check_stmt(&arm.body);
                }
            }
            Expr::Spawn(s) => {
                self.check_expr(&s.callee);
                for a in &s.args {
                    self.check_expr(a);
                }
            }
            Expr::Receive(_) => {}
            Expr::Zig(z) => {
                if !self.policy.allows_unsafe() {
                    self.emit_unsafe_denied("zig { ... }", z.span);
                }
                if !self.policy.allows_ffi() {
                    if z.code.contains("@cImport") {
                        self.emit_ffi_denied("@cImport", z.span);
                    } else if z.code.contains("std.c.") {
                        self.emit_ffi_denied("std.c.*", z.span);
                    } else if z.code.contains("extern ") {
                        self.emit_ffi_denied("extern", z.span);
                    }
                }
            }
            Expr::Unsafe(b) => {
                if !self.policy.allows_unsafe() {
                    self.emit_unsafe_denied("unsafe { ... }", b.span);
                }
                self.check_block(b);
            }
            Expr::InlineAsm { span, .. } => {
                if !self.policy.allows_unsafe() {
                    self.emit_unsafe_denied("asm { ... }", *span);
                }
            }
            Expr::Builtin(b) => {
                let norm = b.name.trim_start_matches('@');
                if norm == "import" && b.args.len() == 1 {
                    if let Expr::Lit(Lit::Str(src)) = &b.args[0] {
                        self.check_import_source(src, b.span);
                    }
                } else if matches!(
                    norm,
                    "cImport" | "cInclude" | "cDefine" | "cUndef" | "extern"
                ) && !self.policy.allows_ffi()
                {
                    self.emit_ffi_denied(&b.name, b.span);
                }
                for a in &b.args {
                    self.check_expr(a);
                }
            }
            Expr::Question(e)
            | Expr::ErrWrap(e)
            | Expr::BoxNew(e)
            | Expr::Await(e)
            | Expr::Move(e)
            | Expr::Borrow(e, _)
            | Expr::ReflectOf { expr: e, .. }
            | Expr::Deref(e)
            | Expr::Unwrap(e)
            | Expr::BitNot(e)
            | Expr::Neg(e)
            | Expr::ComptimeExpr(e) => self.check_expr(e),
            Expr::QuestionFallback { expr, fallback, .. } => {
                self.check_expr(expr);
                self.check_expr(fallback);
            }
            Expr::NullCoalesce { left, right } => {
                self.check_expr(left);
                self.check_expr(right);
            }
            Expr::Catch { expr, body, .. } => {
                self.check_expr(expr);
                self.check_stmt(body);
            }
            Expr::Downcast { obj, .. } => self.check_expr(obj),
            Expr::Array(items) => {
                for a in items {
                    self.check_expr(a);
                }
            }
            Expr::ArrayRepeat(v, c) => {
                self.check_expr(v);
                self.check_expr(c);
            }
            Expr::Object(fields) | Expr::Dict(fields) => {
                for f in fields {
                    self.check_expr(&f.val);
                }
            }
            Expr::Index { obj, index } => {
                self.check_expr(obj);
                self.check_expr(index);
            }
            Expr::Arrow(a) => match &*a.body {
                ArrowBody::Expr(e) => self.check_expr(e),
                ArrowBody::Block(b) => self.check_block(b),
            },
            Expr::EnumInit(e) => {
                if let Some(ref fs) = e.fields {
                    for f in fs {
                        self.check_expr(&f.val);
                    }
                }
                if let Some(ref args) = e.tuple_args {
                    for a in args {
                        self.check_expr(a);
                    }
                }
            }
            Expr::Template(t) => {
                for e in &t.expressions {
                    self.check_expr(e);
                }
            }
            Expr::Range { start, end, .. } => {
                self.check_expr(start);
                self.check_expr(end);
            }
            Expr::Cast { expr, .. } => self.check_expr(expr),
            Expr::Comptime(b) | Expr::Arena(b) => self.check_block(b),
            Expr::If(i) => {
                self.check_expr(&i.test);
                self.check_expr(&i.cons);
                if let Some(ref alt) = i.alt {
                    self.check_expr(alt);
                }
            }
            Expr::LabeledContinue(_, _) => {}
            Expr::Break(_, val) | Expr::Return(_, val) | Expr::LabeledBreak(_, _, val) => {
                if let Some(ref v) = val {
                    self.check_expr(v);
                }
            }
            Expr::LabeledBlock { block, .. } => self.check_block(block),
            Expr::While { stmt, else_expr } => {
                self.check_expr(&stmt.test);
                if let Some(ref ce) = stmt.continue_expr {
                    self.check_expr(ce);
                }
                self.check_stmt(&stmt.body);
                if let Some(ref e) = else_expr {
                    self.check_expr(e);
                }
            }
            Expr::ComptimeMap { entries, .. } => {
                for f in entries {
                    self.check_expr(&f.val);
                }
            }
            Expr::ReflectType { .. } | Expr::TypeVal { .. } => {}
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::parser::Parser as CPParser;
    use std::sync::atomic::{AtomicUsize, Ordering};

    static COUNTER: AtomicUsize = AtomicUsize::new(0);

    fn parse_src(src: &str) -> ast::Module {
        let mut p = CPParser::new(src);
        let (m, _diags) = p.parse_module_with_recovery();
        m
    }

    #[test]
    fn test_unrestricted_default_allows_everything() {
        let src = r#"
import { readFile } from "cap:fs";
extern fn c_puts(s: cstr): i32;
fn main() {
    unsafe {
        let x = 1;
    }
    const c = @cImport("stdio.h");
    const y = std.c.printf("hi");
}
"#;
        let module = parse_src(src);
        let policy = PackageCaps::default();
        assert!(!policy.is_restricted());
        let violations = check_capabilities(Path::new("app.cp"), src, &module, &policy);
        assert!(
            violations.is_empty(),
            "expected 0 violations, got {:?}",
            violations
        );
    }

    #[test]
    fn test_denied_cap_fs_and_allowed_net() {
        let src = r#"
import { readFile } from "cap:fs";
import { get } from "cap:http";
fn main() {}
"#;
        let module = parse_src(src);
        let policy = PackageCaps {
            caps: Some(vec![CapKind::Net]),
            allow_ffi: true,
            allow_unsafe: true,
        };
        let violations = check_capabilities(Path::new("pkg.cp"), src, &module, &policy);
        assert_eq!(violations.len(), 1);
        assert_eq!(violations[0].code, "E0242");
        assert_eq!(violations[0].cap, CapKind::Fs);
        let rendered = violations[0]
            .to_diagnostic()
            .render(Some(src), Some(Path::new("pkg.cp")));
        assert!(rendered.contains("error[E0242]"));
        assert!(rendered.contains("= cause:"));
        assert!(rendered.contains("= help:"));
        assert!(rendered.contains("= suggestion:"));
    }

    #[test]
    fn test_denied_ffi_extern_cimport_stdc() {
        let src = r#"
extern fn puts(s: cstr): i32;
fn main() {
    const c = @cImport("stdlib.h");
    const r = std.c.malloc(16);
}
"#;
        let module = parse_src(src);
        let policy = PackageCaps {
            caps: None,
            allow_ffi: false,
            allow_unsafe: true,
        };
        let violations = check_capabilities(Path::new("ffi_bad.cp"), src, &module, &policy);
        assert!(
            violations.len() >= 3,
            "expected violations for extern, @cImport, and std.c.*, got {:?}",
            violations
        );
        for v in &violations {
            assert_eq!(v.code, "E0240");
            assert_eq!(v.cap, CapKind::Ffi);
            let rendered = v
                .to_diagnostic()
                .render(Some(src), Some(Path::new("ffi_bad.cp")));
            assert!(rendered.contains("error[E0240]"));
            assert!(rendered.contains("= cause:"));
            assert!(rendered.contains("= help:"));
            assert!(rendered.contains("= suggestion:"));
        }
    }

    #[test]
    fn test_denied_unsafe_and_zig_escape() {
        let src = r#"
fn main() {
    unsafe {
        let a = 1;
    }
    zig {
        const b: i32 = 2;
    };
}
"#;
        let module = parse_src(src);
        let policy = PackageCaps {
            caps: None,
            allow_ffi: true,
            allow_unsafe: false,
        };
        let violations = check_capabilities(Path::new("unsafe_bad.cp"), src, &module, &policy);
        assert!(
            violations.len() >= 2,
            "expected violations for unsafe block and zig block, got {:?}",
            violations
        );
        for v in &violations {
            assert_eq!(v.code, "E0241");
            assert_eq!(v.cap, CapKind::Unsafe);
            let rendered = v
                .to_diagnostic()
                .render(Some(src), Some(Path::new("unsafe_bad.cp")));
            assert!(rendered.contains("error[E0241]"));
            assert!(rendered.contains("= cause:"));
            assert!(rendered.contains("= help:"));
            assert!(rendered.contains("= suggestion:"));
        }
    }

    #[test]
    fn test_load_caps_from_manifest_walks_parents() {
        let id = COUNTER.fetch_add(1, Ordering::SeqCst);
        let root =
            std::env::temp_dir().join(format!("cpc_caps_manifest_{}_{}", std::process::id(), id));
        let _ = fs::remove_dir_all(&root);
        let sub = root.join("src/nested");
        fs::create_dir_all(&sub).unwrap();
        let file = sub.join("mod.cp");
        fs::write(&file, "fn main() {}\n").unwrap();

        // 1. Manifest without capability keys -> None (unrestricted)
        fs::write(root.join("cap.json"), r#"{"name": "plain"}"#).unwrap();
        assert_eq!(load_caps_from_manifest(&file), None);

        // 2. Manifest with caps + allow_ffi: false + allow_unsafe: false
        fs::write(
            root.join("cap.json"),
            r#"{"name": "sandboxed", "caps": ["net", "clock"], "allow_ffi": false, "allow_unsafe": false}"#,
        )
        .unwrap();
        let loaded = load_caps_from_manifest(&file).expect("should load caps from parent cap.json");
        assert_eq!(loaded.caps, Some(vec![CapKind::Net, CapKind::Clock]));
        assert!(!loaded.allow_ffi);
        assert!(!loaded.allow_unsafe);

        let _ = fs::remove_dir_all(&root);
    }
}
