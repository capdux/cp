// Origin: Design absorbed from _ref/blood (MIT, anomalyco/blood)

//! AI-First Symbol Graph & Dependency Impact Analysis for CP.
//!
//! Provides three core developer & agent workflows:
//! - `cpc map`: compact, token-efficient symbol inventory across a file or workspace.
//! - `cpc show`: targeted symbol lookup with docs, expanded source body, and cross-file callers.
//! - `cpc affected`: reverse import graph + BFS impact propagation for minimal test selection.

use crate::ast::*;
use crate::lexer::{Lexer, Token};
use crate::parser::Parser as CPParser;
use crate::Span;
use serde::{Deserialize, Serialize};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet, VecDeque};
use std::fs;
use std::path::{Component, Path, PathBuf};

const SKIP_DIRS: &[&str] = &[
    ".git",
    ".cap",
    "target",
    "bin",
    "node_modules",
    "_ref",
    "temp",
    "tmp",
    "zig-out",
    ".zig-cache",
    "zig-cache",
    "cap_modules",
];

fn default_span() -> Span {
    Span { start: 0, end: 0 }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct SymbolEntry {
    pub name: String,
    pub short_name: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub owner: Option<String>,
    pub kind: String,
    pub is_pub: bool,
    pub file: String,
    #[serde(skip)]
    pub file_path: PathBuf,
    pub line: usize,
    pub end_line: usize,
    pub signature: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub doc: Option<String>,
    #[serde(skip, default = "default_span")]
    pub span: Span,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct CallSite {
    pub symbol: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub qualifier: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub caller: Option<String>,
    pub file: String,
    #[serde(skip)]
    pub file_path: PathBuf,
    pub line: usize,
    pub col: usize,
    pub is_call: bool,
    pub snippet: String,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct ImportEdge {
    pub raw_source: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub resolved_path: Option<PathBuf>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub cap_module: Option<String>,
    pub is_reexport: bool,
    pub line: usize,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct FileIndex {
    pub path: String,
    #[serde(skip)]
    pub abs_path: PathBuf,
    pub symbols: Vec<SymbolEntry>,
    #[serde(skip)]
    pub imports: Vec<ImportEdge>,
    #[serde(skip)]
    pub references: Vec<CallSite>,
}

#[derive(Debug, Clone)]
pub struct SymbolIndex {
    pub root: PathBuf,
    pub files: Vec<FileIndex>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct MapOutput {
    pub root: String,
    pub total_files: usize,
    pub total_symbols: usize,
    pub files: Vec<MapFileOutput>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct MapFileOutput {
    pub path: String,
    pub symbols: Vec<SymbolEntry>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ShowMatch {
    pub symbol: SymbolEntry,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub body: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub callers: Option<Vec<CallSite>>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ShowOutput {
    pub query: String,
    pub matches: Vec<ShowMatch>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct AffectedReport {
    pub changed: Vec<String>,
    pub affected_tests: Vec<String>,
    pub skipped_tests: Vec<String>,
    pub total_tests: usize,
}

// ============================================================================
// Path & Line Utilities
// ============================================================================

fn normalize_lexical(path: &Path) -> PathBuf {
    let mut out = PathBuf::new();
    for comp in path.components() {
        match comp {
            Component::CurDir => {}
            Component::ParentDir => {
                if !out.pop() {
                    out.push(comp.as_os_str());
                }
            }
            other => out.push(other.as_os_str()),
        }
    }
    out
}

pub fn canonicalize_or_abs(path: &Path, base: Option<&Path>) -> PathBuf {
    let joined = if path.is_absolute() {
        path.to_path_buf()
    } else if let Some(b) = base {
        let candidate = b.join(path);
        if candidate.exists() {
            candidate
        } else if path.exists() {
            path.to_path_buf()
        } else {
            candidate
        }
    } else {
        path.to_path_buf()
    };
    if let Ok(canon) = fs::canonicalize(&joined) {
        return canon;
    }
    let abs = if joined.is_absolute() {
        joined
    } else if let Ok(cwd) = std::env::current_dir() {
        cwd.join(joined)
    } else {
        joined
    };
    normalize_lexical(&abs)
}

fn display_rel_path(path: &Path, root: &Path) -> String {
    if let Ok(rel) = path.strip_prefix(root) {
        let s = rel.to_string_lossy().replace('\\', "/");
        if !s.is_empty() {
            return s;
        }
    }
    path.to_string_lossy().replace('\\', "/")
}

fn collect_cp_files(path: &Path, out: &mut BTreeSet<PathBuf>) {
    let Ok(meta) = fs::metadata(path) else {
        return;
    };
    if meta.is_file() {
        if let Some(name) = path.file_name().and_then(|s| s.to_str()) {
            if name.ends_with(".cp") && !name.ends_with(".d.cp") {
                out.insert(canonicalize_or_abs(path, None));
            }
        }
        return;
    }
    if meta.is_dir() {
        let Ok(entries) = fs::read_dir(path) else {
            return;
        };
        let mut children: Vec<PathBuf> = entries.flatten().map(|e| e.path()).collect();
        children.sort();
        for child in children {
            if child.is_dir() {
                if let Some(name) = child.file_name().and_then(|s| s.to_str()) {
                    if SKIP_DIRS.contains(&name) {
                        continue;
                    }
                }
            }
            collect_cp_files(&child, out);
        }
    }
}

struct LineIndex {
    line_starts: Vec<usize>,
}

impl LineIndex {
    fn new(src: &str) -> Self {
        let mut line_starts = vec![0usize];
        for (i, b) in src.bytes().enumerate() {
            if b == b'\n' {
                line_starts.push(i + 1);
            }
        }
        Self { line_starts }
    }

    /// Returns 1-based (line, col) for a byte offset.
    fn line_col(&self, offset: usize) -> (usize, usize) {
        let idx = match self.line_starts.binary_search(&offset) {
            Ok(i) => i,
            Err(i) => i.saturating_sub(1),
        };
        let col = offset.saturating_sub(self.line_starts[idx]);
        (idx + 1, col + 1)
    }

    /// Returns 1-based line number for a byte offset.
    fn line_of(&self, offset: usize) -> usize {
        self.line_col(offset).0
    }
}

fn get_line_text<'a>(lines: &[&'a str], line_1based: usize) -> &'a str {
    lines
        .get(line_1based.saturating_sub(1))
        .copied()
        .unwrap_or("")
}

// ============================================================================
// Doc Comment Extractor
// ============================================================================

/// Extract contiguous `///` or `/** ... */` doc comments immediately preceding
/// a declaration starting at `decl_line` (1-based). Skips leading `@attr` lines.
pub fn extract_doc_comment(lines: &[&str], decl_line: usize) -> Option<String> {
    if decl_line <= 1 || lines.is_empty() {
        return None;
    }
    let mut idx = decl_line.saturating_sub(2); // 0-based line immediately above decl
                                               // Walk upward past leading `@decorator` / `@meta` lines attached to the declaration.
    loop {
        let trimmed = lines.get(idx)?.trim();
        if trimmed.starts_with('@') {
            if idx == 0 {
                return None;
            }
            idx -= 1;
            continue;
        }
        break;
    }

    let trimmed = lines.get(idx)?.trim();

    // Case 1: Contiguous `///` doc comments
    if trimmed.starts_with("///") {
        let mut doc_lines: Vec<String> = Vec::new();
        let mut cur = idx;
        loop {
            let t = lines[cur].trim();
            if let Some(rest) = t.strip_prefix("///") {
                let cleaned = rest.strip_prefix(' ').unwrap_or(rest).to_string();
                doc_lines.push(cleaned);
                if cur == 0 {
                    break;
                }
                cur -= 1;
            } else {
                break;
            }
        }
        doc_lines.reverse();
        let joined = doc_lines.join("\n").trim().to_string();
        return if joined.is_empty() {
            None
        } else {
            Some(joined)
        };
    }

    // Case 2: Block doc comment `/** ... */`
    if trimmed.ends_with("*/") {
        let mut cur = idx;
        let mut raw_lines: Vec<&str> = Vec::new();
        let mut found_doc_start = false;
        loop {
            let t = lines[cur].trim();
            raw_lines.push(t);
            if t.starts_with("/**") {
                found_doc_start = true;
                break;
            }
            if t.starts_with("/*") {
                // Plain /* ... */ comment, not a /** doc comment
                break;
            }
            if cur == 0 {
                break;
            }
            cur -= 1;
        }
        if found_doc_start {
            raw_lines.reverse();
            let mut cleaned: Vec<String> = Vec::new();
            for (i, line) in raw_lines.iter().enumerate() {
                let mut s = *line;
                if i == 0 {
                    s = s.strip_prefix("/**").unwrap_or(s);
                }
                if i + 1 == raw_lines.len() {
                    s = s.strip_suffix("*/").unwrap_or(s);
                }
                s = s.trim();
                if let Some(rest) = s.strip_prefix('*') {
                    s = rest.strip_prefix(' ').unwrap_or(rest);
                }
                if !s.is_empty() || (!cleaned.is_empty() && i + 1 < raw_lines.len()) {
                    cleaned.push(s.to_string());
                }
            }
            let joined = cleaned.join("\n").trim().to_string();
            return if joined.is_empty() {
                None
            } else {
                Some(joined)
            };
        }
    }

    None
}

fn first_doc_line(doc: &str) -> &str {
    doc.lines()
        .map(str::trim)
        .find(|l| !l.is_empty())
        .unwrap_or("")
}

// ============================================================================
// Type & Signature Formatting
// ============================================================================

fn format_type(ty: &Type) -> String {
    match ty {
        Type::U8 => "u8".to_string(),
        Type::I8 => "i8".to_string(),
        Type::U16 => "u16".to_string(),
        Type::I16 => "i16".to_string(),
        Type::I32 => "i32".to_string(),
        Type::U32 => "u32".to_string(),
        Type::I64 => "i64".to_string(),
        Type::U64 => "u64".to_string(),
        Type::I128 => "i128".to_string(),
        Type::U128 => "u128".to_string(),
        Type::ISize => "isize".to_string(),
        Type::USize => "usize".to_string(),
        Type::F32 => "f32".to_string(),
        Type::F64 => "f64".to_string(),
        Type::Bool => "bool".to_string(),
        Type::String => "string".to_string(),
        Type::Void => "void".to_string(),
        Type::Any | Type::Auto => "auto".to_string(),
        Type::PID => "PID".to_string(),
        Type::Unknown => "unknown".to_string(),
        Type::Array(inner) => format!("[]{}", format_type(inner)),
        Type::FixedArray(inner, size) => format!("[{}]{}", size, format_type(inner)),
        Type::Map(k, v) => format!("Map<{}, {}>", format_type(k), format_type(v)),
        Type::Dict(k, v) => format!("Dict<{}, {}>", format_type(k), format_type(v)),
        Type::Set(t) => format!("Set<{}>", format_type(t)),
        Type::Tuple(elems) => {
            let parts: Vec<String> = elems.iter().map(format_type).collect();
            format!("[{}]", parts.join(", "))
        }
        Type::Object(fields) => {
            let parts: Vec<String> = fields
                .iter()
                .map(|f| format!("{}: {}", f.ident.sym, format_type(&f.ty)))
                .collect();
            format!("{{ {} }}", parts.join(", "))
        }
        Type::Ref(id) => id.sym.clone(),
        Type::Fn(params, ret) => {
            let parts: Vec<String> = params.iter().map(format_type).collect();
            format!("({}) => {}", parts.join(", "), format_type(ret))
        }
        Type::ErrorUnion(inner) => format!("!{}", format_type(inner)),
        Type::ResultType { ok, err } => {
            let err_s = match err {
                ErrorType::Named(id) => id.sym.clone(),
                ErrorType::Union(ids) => ids
                    .iter()
                    .map(|i| i.sym.as_str())
                    .collect::<Vec<_>>()
                    .join(" | "),
                ErrorType::AnonSet(ids) => format!(
                    "{{{}}}",
                    ids.iter()
                        .map(|i| i.sym.as_str())
                        .collect::<Vec<_>>()
                        .join(", ")
                ),
                ErrorType::BoxDyn(id) => format!("Box<dyn {}>", id.sym),
                ErrorType::DefaultError => "Err".to_string(),
                ErrorType::AnyErr => "AnyErr".to_string(),
            };
            format!("{}!{}", format_type(ok), err_s)
        }
        Type::Optional(inner) => format!("{}?", format_type(inner)),
        Type::BorrowType { inner, is_mut, .. } => {
            if *is_mut {
                format!("*{}", format_type(inner))
            } else {
                format!("&{}", format_type(inner))
            }
        }
        Type::Shared(inner) => format!("Shared<{}>", format_type(inner)),
        Type::BoxDyn(id) => format!("Box<dyn {}>", id.sym),
        Type::BareDyn(id) => format!("dyn {}", id.sym),
        Type::RawPtr { inner, depth } => {
            format!("{}{}", "*".repeat(*depth), format_type(inner))
        }
        Type::ManyRawPtr(inner) => format!("[*]{}", format_type(inner)),
        Type::CPtr(inner) => format!("[*c]{}", format_type(inner)),
        Type::SentinelPtr(inner, v) => format!("[*:{}]{}", v, format_type(inner)),
        Type::SentinelSlice(inner, v) => format!("[:{}]{}", v, format_type(inner)),
        Type::CStr => "cstr".to_string(),
        Type::CFn(params, ret) => {
            let parts: Vec<String> = params.iter().map(format_type).collect();
            format!("@c fn({}): {}", parts.join(", "), format_type(ret))
        }
        Type::Aligned { qual, inner } => format!("{}{}", qual, format_type(inner)),
        Type::Conditional(_, cons, alt) => {
            format!("@if (...) {} else {}", format_type(cons), format_type(alt))
        }
    }
}

fn format_generics(params: &[GenericParam]) -> String {
    if params.is_empty() {
        return String::new();
    }
    let parts: Vec<String> = params
        .iter()
        .map(|gp| match gp {
            GenericParam::Type { ident, bounds } => {
                if bounds.is_empty() {
                    ident.sym.clone()
                } else {
                    let b: Vec<&str> = bounds.iter().map(|x| x.sym.as_str()).collect();
                    format!("{}: {}", ident.sym, b.join(" + "))
                }
            }
            GenericParam::Const { ident, ty } => {
                format!("const {}: {}", ident.sym, format_type(ty))
            }
        })
        .collect();
    format!("<{}>", parts.join(", "))
}

fn format_param(p: &Param) -> String {
    if p.ident.sym == "_" {
        if p.is_mut {
            return "*_".to_string();
        }
        return "_".to_string();
    }
    let mut prefix = String::new();
    if p.is_comptime {
        prefix.push_str("comptime ");
    }
    if p.is_mut {
        prefix.push('*');
    } else if p.is_move {
        prefix.push_str("move ");
    }
    format!("{}{}: {}", prefix, p.ident.sym, format_type(&p.ty))
}

fn format_fn_sig(f: &Function, owner: Option<&str>) -> String {
    let mut out = String::new();
    if f.is_pub {
        out.push_str("pub ");
    }
    if f.is_static {
        out.push_str("static ");
    }
    if f.is_unsafe {
        out.push_str("unsafe ");
    }
    if f.is_async {
        out.push_str("async ");
    }
    out.push_str("fn ");
    if let Some(o) = owner {
        out.push_str(o);
        out.push('.');
    }
    out.push_str(&f.ident.sym);
    out.push_str(&format_generics(&f.generic_params));
    out.push('(');
    let params: Vec<String> = f.params.iter().map(format_param).collect();
    out.push_str(&params.join(", "));
    out.push(')');
    if let Some(ref ret) = f.return_type {
        if *ret != Type::Void {
            out.push_str(": ");
            out.push_str(&format_type(ret));
        }
    }
    out
}

fn format_method_sig(m: &MethodSig, owner: &str) -> String {
    let mut out = String::new();
    if m.is_static {
        out.push_str("static ");
    }
    if m.is_unsafe {
        out.push_str("unsafe ");
    }
    out.push_str("fn ");
    out.push_str(owner);
    out.push('.');
    out.push_str(&m.ident.sym);
    out.push_str(&format_generics(&m.generic_params));
    out.push('(');
    let params: Vec<String> = m.params.iter().map(format_param).collect();
    out.push_str(&params.join(", "));
    out.push(')');
    if let Some(ref ret) = m.return_type {
        if *ret != Type::Void {
            out.push_str(": ");
            out.push_str(&format_type(ret));
        }
    }
    out
}

fn line_has_pub_prefix(lines: &[&str], line_1based: usize) -> bool {
    let trimmed = get_line_text(lines, line_1based).trim_start();
    trimmed.starts_with("pub ")
        || trimmed.starts_with("export ")
        || trimmed.starts_with("pub\t")
        || trimmed.starts_with("export\t")
}

fn detect_class_kind(lines: &[&str], line_1based: usize, is_union: bool) -> &'static str {
    if is_union {
        return "union";
    }
    let line = get_line_text(lines, line_1based);
    for tok in line.split_whitespace() {
        if tok == "class" {
            return "class";
        }
        if tok == "struct" {
            return "struct";
        }
    }
    "struct"
}

fn collect_pattern_names(pat: &Pattern, out: &mut Vec<(String, Span)>) {
    match pat {
        Pattern::Ident(id) => out.push((id.sym.clone(), id.span)),
        Pattern::Array(ps) | Pattern::Tuple(ps) | Pattern::Or(ps) => {
            for p in ps {
                collect_pattern_names(p, out);
            }
        }
        Pattern::Object(props) => {
            for p in props {
                if let Some(v) = &p.val {
                    collect_pattern_names(v, out);
                } else if p.key.sym != "*" {
                    out.push((p.key.sym.clone(), p.key.span));
                }
            }
        }
        Pattern::Binding { ident, subpat } => {
            out.push((ident.sym.clone(), ident.span));
            collect_pattern_names(subpat, out);
        }
        Pattern::Rest(inner) | Pattern::Err(inner) => collect_pattern_names(inner, out),
        _ => {}
    }
}

// ============================================================================
// Import Resolution
// ============================================================================

/// Extract `cap:<mod>` top-level module name (e.g. `"cap:fs"` -> `Some("fs")`,
/// `"cap:http/server"` -> `Some("http")`, `"cap"` -> `Some("core")`).
pub fn extract_cap_module_name(raw_source: &str) -> Option<String> {
    if let Some(rest) = raw_source.strip_prefix("cap:") {
        let top = rest.split('/').next().unwrap_or(rest).trim();
        if !top.is_empty() {
            return Some(top.to_string());
        }
    } else if raw_source == "cap" {
        return Some("core".to_string());
    }
    None
}

/// If `path` lives under `lib/<mod>.cp` or `lib/<mod>/...`, returns `Some(<mod>)`.
pub fn infer_lib_module_from_path(path: &Path) -> Option<String> {
    let comps: Vec<String> = path
        .components()
        .filter_map(|c| match c {
            Component::Normal(s) => s.to_str().map(|x| x.to_string()),
            _ => None,
        })
        .collect();
    for i in 0..comps.len() {
        if comps[i] == "lib" && i + 1 < comps.len() {
            let next = &comps[i + 1];
            if next.starts_with('_') {
                if next == "_cap" {
                    return Some("core".to_string());
                }
                continue;
            }
            if let Some(stem) = next.strip_suffix(".cp") {
                return Some(stem.to_string());
            }
            return Some(next.clone());
        }
    }
    None
}

fn find_lib_dir(root: &Path, from_file: &Path) -> Vec<PathBuf> {
    let mut candidates = Vec::new();
    let root_lib = root.join("lib");
    if root_lib.is_dir() {
        candidates.push(root_lib);
    }
    // Walk ancestors of root and from_file to find a workspace `lib/` directory.
    for start in [Some(root), from_file.parent()] {
        let mut cur = start;
        while let Some(dir) = cur {
            let l = dir.join("lib");
            if l.is_dir() && !candidates.contains(&l) {
                candidates.push(l);
            }
            cur = dir.parent();
        }
    }
    let default_lib = PathBuf::from("/data/dev/cp/lib");
    if default_lib.is_dir() && !candidates.contains(&default_lib) {
        candidates.push(default_lib);
    }
    candidates
}

fn resolve_file_candidate(base: &Path, rel: &str) -> Option<PathBuf> {
    let direct = base.join(rel);
    if direct.is_file() {
        return Some(canonicalize_or_abs(&direct, None));
    }
    if !rel.ends_with(".cp") {
        let with_ext = base.join(format!("{}.cp", rel));
        if with_ext.is_file() {
            return Some(canonicalize_or_abs(&with_ext, None));
        }
    }
    let idx = direct.join("index.cp");
    if idx.is_file() {
        return Some(canonicalize_or_abs(&idx, None));
    }
    let mod_cp = direct.join("mod.cp");
    if mod_cp.is_file() {
        return Some(canonicalize_or_abs(&mod_cp, None));
    }
    None
}

pub fn resolve_import_path(from_file: &Path, raw_source: &str, root: &Path) -> Option<PathBuf> {
    if raw_source.starts_with("./") || raw_source.starts_with("../") {
        let base = from_file.parent().unwrap_or(root);
        return resolve_file_candidate(base, raw_source);
    }

    if let Some(rest) = raw_source.strip_prefix("cap:") {
        let lib_dirs = find_lib_dir(root, from_file);
        for lib_dir in &lib_dirs {
            if let Some(found) = resolve_file_candidate(lib_dir, rest) {
                return Some(found);
            }
            if let Some(mapped) = crate::resolver::resolve_cap_hub_target(rest) {
                let candidate = lib_dir.join(mapped);
                if candidate.is_file() {
                    return Some(canonicalize_or_abs(&candidate, None));
                }
            }
        }
        return None;
    }

    if raw_source == "cap" {
        let lib_dirs = find_lib_dir(root, from_file);
        for lib_dir in &lib_dirs {
            let core = lib_dir.join("_cap/core.cp");
            if core.is_file() {
                return Some(canonicalize_or_abs(&core, None));
            }
        }
        return None;
    }

    if raw_source.ends_with(".cp") {
        if let Some(parent) = from_file.parent() {
            if let Some(found) = resolve_file_candidate(parent, raw_source) {
                return Some(found);
            }
        }
        if let Some(found) = resolve_file_candidate(root, raw_source) {
            return Some(found);
        }
    }

    None
}

// ============================================================================
// AST Traversal for Symbols, Imports, and References/Callers
// ============================================================================

struct FileCollector<'a> {
    file_display: String,
    file_path: PathBuf,
    root: &'a Path,
    lines: Vec<&'a str>,
    line_idx: LineIndex,
    symbols: Vec<SymbolEntry>,
    imports: Vec<ImportEdge>,
    references: Vec<CallSite>,
}

impl<'a> FileCollector<'a> {
    fn new(file_path: PathBuf, root: &'a Path, source: &'a str) -> Self {
        let file_display = display_rel_path(&file_path, root);
        let lines: Vec<&'a str> = source.lines().collect();
        let line_idx = LineIndex::new(source);
        Self {
            file_display,
            file_path,
            root,
            lines,
            line_idx,
            symbols: Vec::new(),
            imports: Vec::new(),
            references: Vec::new(),
        }
    }

    fn record_import(&mut self, raw_source: &str, span: Span, is_reexport: bool) {
        let resolved_path = resolve_import_path(&self.file_path, raw_source, self.root);
        let cap_module = extract_cap_module_name(raw_source);
        let line = self.line_idx.line_of(span.start);
        self.imports.push(ImportEdge {
            raw_source: raw_source.to_string(),
            resolved_path,
            cap_module,
            is_reexport,
            line,
        });
    }

    fn record_ref(
        &mut self,
        symbol: &str,
        qualifier: Option<String>,
        caller: Option<&str>,
        span: Span,
        is_call: bool,
    ) {
        if symbol.is_empty() || symbol == "_" {
            return;
        }
        let (line, col) = self.line_idx.line_col(span.start);
        let snippet = get_line_text(&self.lines, line).trim().to_string();
        self.references.push(CallSite {
            symbol: symbol.to_string(),
            qualifier,
            caller: caller.map(|s| s.to_string()),
            file: self.file_display.clone(),
            file_path: self.file_path.clone(),
            line,
            col,
            is_call,
            snippet,
        });
    }

    fn collect_module(&mut self, module: &Module) {
        for item in &module.body {
            self.collect_module_item(item);
        }
    }

    fn collect_module_item(&mut self, item: &ModuleItem) {
        match item {
            ModuleItem::Import(imp) => {
                self.record_import(&imp.source, imp.span, false);
            }
            ModuleItem::Export(exp) => {
                if let Some(ref src) = exp.source {
                    self.record_import(src, exp.span, true);
                } else {
                    for sp in &exp.specifiers {
                        self.record_ref(&sp.local.sym, None, None, sp.local.span, false);
                    }
                }
            }
            ModuleItem::Decl(decl) => self.collect_decl(decl),
            ModuleItem::Stmt(stmt) => {
                if let Stmt::Var(v) = stmt {
                    self.collect_top_var(v);
                }
                self.visit_stmt(stmt, None);
            }
        }
    }

    fn collect_top_var(&mut self, v: &VarDecl) {
        // Also detect `const mod = @import("...")` as an import edge
        if let Some(Expr::Builtin(b)) = &v.init {
            if b.name == "@import" && b.args.len() == 1 {
                if let Expr::Lit(Lit::Str(src)) = &b.args[0] {
                    self.record_import(src, b.span, false);
                }
            }
        }

        let kind = match v.kind {
            VarDeclKind::Const => "const",
            VarDeclKind::Let => "let",
        };
        let is_pub = v.is_pub || v.is_export || v.is_pub_export;
        let start_line = self.line_idx.line_of(v.span.start);
        let end_line = self.line_idx.line_of(v.span.end.max(v.span.start));
        let doc = extract_doc_comment(&self.lines, start_line);

        let mut names = Vec::new();
        collect_pattern_names(&v.pat, &mut names);
        for (name, _) in names {
            let mut sig = String::new();
            if is_pub {
                sig.push_str("pub ");
            }
            sig.push_str(kind);
            sig.push(' ');
            sig.push_str(&name);
            if let Some(ref ty) = v.ty {
                sig.push_str(": ");
                sig.push_str(&format_type(ty));
            }
            self.symbols.push(SymbolEntry {
                name: name.clone(),
                short_name: name,
                owner: None,
                kind: kind.to_string(),
                is_pub,
                file: self.file_display.clone(),
                file_path: self.file_path.clone(),
                line: start_line,
                end_line,
                signature: sig,
                doc: doc.clone(),
                span: v.span,
            });
        }
    }

    fn collect_decl(&mut self, decl: &Decl) {
        match decl {
            Decl::Func(f) => {
                let start_line = self.line_idx.line_of(f.span.start);
                let end_line = self.line_idx.line_of(f.span.end.max(f.body.span.end));
                let doc = extract_doc_comment(&self.lines, start_line);
                let sig = format_fn_sig(f, None);
                self.symbols.push(SymbolEntry {
                    name: f.ident.sym.clone(),
                    short_name: f.ident.sym.clone(),
                    owner: None,
                    kind: "fn".to_string(),
                    is_pub: f.is_pub,
                    file: self.file_display.clone(),
                    file_path: self.file_path.clone(),
                    line: start_line,
                    end_line,
                    signature: sig,
                    doc,
                    span: f.span,
                });
                self.visit_function(f, &f.ident.sym);
            }
            Decl::Class(c) => {
                self.collect_class(c, None);
            }
            Decl::Enum(e) => {
                let start_line = self.line_idx.line_of(e.span.start);
                let end_line = self.line_idx.line_of(e.span.end.max(e.span.start));
                let is_pub = line_has_pub_prefix(&self.lines, start_line);
                let doc = extract_doc_comment(&self.lines, start_line);
                let mut sig = String::new();
                if is_pub {
                    sig.push_str("pub ");
                }
                sig.push_str("enum ");
                sig.push_str(&e.ident.sym);
                if let Some(ref tag) = e.tag_type {
                    sig.push_str(&format!("({})", format_type(tag)));
                }
                self.symbols.push(SymbolEntry {
                    name: e.ident.sym.clone(),
                    short_name: e.ident.sym.clone(),
                    owner: None,
                    kind: "enum".to_string(),
                    is_pub,
                    file: self.file_display.clone(),
                    file_path: self.file_path.clone(),
                    line: start_line,
                    end_line,
                    signature: sig,
                    doc,
                    span: e.span,
                });

                for v in &e.variants {
                    if let Some(fields) = &v.fields {
                        for f in fields {
                            self.visit_type(&f.ty, Some(&e.ident.sym));
                            if let Some(def) = &f.default {
                                self.visit_expr(def, Some(&e.ident.sym));
                            }
                        }
                    }
                    if let Some(val) = &v.value {
                        self.visit_expr(val, Some(&e.ident.sym));
                    }
                    if let Some(tt) = &v.tuple_type {
                        self.visit_type(tt, Some(&e.ident.sym));
                    }
                }

                for m in &e.methods {
                    self.collect_method(&e.ident.sym, m);
                }
                for tb in &e.test_blocks {
                    self.visit_block(&tb.body, Some(&e.ident.sym));
                }
            }
            Decl::Trait(t) => {
                let start_line = self.line_idx.line_of(t.span.start);
                let end_line = self.line_idx.line_of(t.span.end.max(t.span.start));
                let is_pub = line_has_pub_prefix(&self.lines, start_line);
                let doc = extract_doc_comment(&self.lines, start_line);
                let mut sig = String::new();
                if is_pub {
                    sig.push_str("pub ");
                }
                sig.push_str("trait ");
                sig.push_str(&t.ident.sym);
                sig.push_str(&format_generics(&t.generic_params));
                self.symbols.push(SymbolEntry {
                    name: t.ident.sym.clone(),
                    short_name: t.ident.sym.clone(),
                    owner: None,
                    kind: "trait".to_string(),
                    is_pub,
                    file: self.file_display.clone(),
                    file_path: self.file_path.clone(),
                    line: start_line,
                    end_line,
                    signature: sig,
                    doc,
                    span: t.span,
                });
                for m in &t.methods {
                    let m_line = self.line_idx.line_of(m.span.start);
                    let m_end = self.line_idx.line_of(m.span.end.max(m.span.start));
                    let m_doc = extract_doc_comment(&self.lines, m_line);
                    let qname = format!("{}.{}", t.ident.sym, m.ident.sym);
                    self.symbols.push(SymbolEntry {
                        name: qname.clone(),
                        short_name: m.ident.sym.clone(),
                        owner: Some(t.ident.sym.clone()),
                        kind: "method".to_string(),
                        is_pub,
                        file: self.file_display.clone(),
                        file_path: self.file_path.clone(),
                        line: m_line,
                        end_line: m_end,
                        signature: format_method_sig(m, &t.ident.sym),
                        doc: m_doc,
                        span: m.span,
                    });
                    for p in &m.params {
                        self.visit_type(&p.ty, Some(&qname));
                    }
                    if let Some(ref ret) = m.return_type {
                        self.visit_type(ret, Some(&qname));
                    }
                    if let Some(ref body) = m.default_body {
                        self.visit_block(body, Some(&qname));
                    }
                }
            }
            Decl::Interface(iface) => {
                let start_line = self.line_idx.line_of(iface.span.start);
                let end_line = self.line_idx.line_of(iface.span.end.max(iface.span.start));
                let is_pub = line_has_pub_prefix(&self.lines, start_line);
                let doc = extract_doc_comment(&self.lines, start_line);
                let sig = format!(
                    "{}interface {}",
                    if is_pub { "pub " } else { "" },
                    iface.ident.sym
                );
                self.symbols.push(SymbolEntry {
                    name: iface.ident.sym.clone(),
                    short_name: iface.ident.sym.clone(),
                    owner: None,
                    kind: "interface".to_string(),
                    is_pub,
                    file: self.file_display.clone(),
                    file_path: self.file_path.clone(),
                    line: start_line,
                    end_line,
                    signature: sig,
                    doc,
                    span: iface.span,
                });
            }
            Decl::Impl(imp) => {
                self.record_ref(&imp.trait_name.sym, None, None, imp.trait_name.span, false);
                self.record_ref(
                    &imp.target_name.sym,
                    None,
                    None,
                    imp.target_name.span,
                    false,
                );
                for m in &imp.methods {
                    self.collect_method(&imp.target_name.sym, m);
                }
            }
            Decl::ErrorSet(es) => {
                let start_line = self.line_idx.line_of(es.span.start);
                let end_line = self.line_idx.line_of(es.span.end.max(es.span.start));
                let is_pub = line_has_pub_prefix(&self.lines, start_line);
                let doc = extract_doc_comment(&self.lines, start_line);
                let sig = format!("{}error {}", if is_pub { "pub " } else { "" }, es.ident.sym);
                self.symbols.push(SymbolEntry {
                    name: es.ident.sym.clone(),
                    short_name: es.ident.sym.clone(),
                    owner: None,
                    kind: "error".to_string(),
                    is_pub,
                    file: self.file_display.clone(),
                    file_path: self.file_path.clone(),
                    line: start_line,
                    end_line,
                    signature: sig,
                    doc,
                    span: es.span,
                });
            }
            Decl::TypeAlias(ta) => {
                let start_line = self.line_idx.line_of(ta.span.start);
                let end_line = self.line_idx.line_of(ta.span.end.max(ta.span.start));
                let is_pub = ta.is_pub || line_has_pub_prefix(&self.lines, start_line);
                let doc = extract_doc_comment(&self.lines, start_line);
                let sig = format!(
                    "{}type {} = {}",
                    if is_pub { "pub " } else { "" },
                    ta.ident.sym,
                    format_type(&ta.target_ty)
                );
                self.symbols.push(SymbolEntry {
                    name: ta.ident.sym.clone(),
                    short_name: ta.ident.sym.clone(),
                    owner: None,
                    kind: "type".to_string(),
                    is_pub,
                    file: self.file_display.clone(),
                    file_path: self.file_path.clone(),
                    line: start_line,
                    end_line,
                    signature: sig,
                    doc,
                    span: ta.span,
                });
                self.visit_type(&ta.target_ty, Some(&ta.ident.sym));
            }
            Decl::Macro(mac) => {
                let start_line = self.line_idx.line_of(mac.span.start);
                let end_line = self.line_idx.line_of(mac.span.end.max(mac.body.span.end));
                let is_pub = line_has_pub_prefix(&self.lines, start_line);
                let doc = extract_doc_comment(&self.lines, start_line);
                let sig = format!(
                    "{}macro {}",
                    if is_pub { "pub " } else { "" },
                    mac.ident.sym
                );
                self.symbols.push(SymbolEntry {
                    name: mac.ident.sym.clone(),
                    short_name: mac.ident.sym.clone(),
                    owner: None,
                    kind: "macro".to_string(),
                    is_pub,
                    file: self.file_display.clone(),
                    file_path: self.file_path.clone(),
                    line: start_line,
                    end_line,
                    signature: sig,
                    doc,
                    span: mac.span,
                });
                self.visit_block(&mac.body, Some(&mac.ident.sym));
            }
            Decl::Dec(dd) => {
                self.visit_block(&dd.body, Some(&dd.ident.sym));
            }
            Decl::Meta(_) | Decl::CInclude(_) => {}
            Decl::Fuzz(fz) => {
                let start_line = self.line_idx.line_of(fz.span.start);
                let end_line = self.line_idx.line_of(fz.span.end.max(fz.body.span.end));
                let doc = extract_doc_comment(&self.lines, start_line);
                let sig = format!("fuzz {}({})", fz.name, fz.param_name);
                self.symbols.push(SymbolEntry {
                    name: fz.name.clone(),
                    short_name: fz.name.clone(),
                    owner: None,
                    kind: "fuzz".to_string(),
                    is_pub: false,
                    file: self.file_display.clone(),
                    file_path: self.file_path.clone(),
                    line: start_line,
                    end_line,
                    signature: sig,
                    doc,
                    span: fz.span,
                });
                self.visit_block(&fz.body, Some(&fz.name));
            }
            Decl::CfgIf {
                cond,
                then_items,
                else_items,
                ..
            } => {
                self.visit_expr(cond, None);
                for it in then_items {
                    self.collect_module_item(it);
                }
                for it in else_items {
                    self.collect_module_item(it);
                }
            }
        }
    }

    fn collect_class(&mut self, c: &Class, outer_prefix: Option<&str>) {
        let start_line = self.line_idx.line_of(c.span.start);
        let end_line = self.line_idx.line_of(c.span.end.max(c.span.start));
        let is_pub = c.is_pub || line_has_pub_prefix(&self.lines, start_line);
        let kind = detect_class_kind(&self.lines, start_line, c.is_union);
        let doc = extract_doc_comment(&self.lines, start_line);
        let full_name = match outer_prefix {
            Some(p) => format!("{}.{}", p, c.ident.sym),
            None => c.ident.sym.clone(),
        };

        let mut sig = String::new();
        if is_pub {
            sig.push_str("pub ");
        }
        sig.push_str(kind);
        sig.push(' ');
        sig.push_str(&full_name);
        sig.push_str(&format_generics(&c.generic_params));
        if let Some(ref ext) = c.extends {
            sig.push_str(" extends ");
            sig.push_str(&ext.sym);
            self.record_ref(&ext.sym, None, Some(&full_name), ext.span, false);
        }
        if !c.implements.is_empty() {
            let impls: Vec<&str> = c.implements.iter().map(|i| i.sym.as_str()).collect();
            sig.push_str(" implements ");
            sig.push_str(&impls.join(", "));
            for imp in &c.implements {
                self.record_ref(&imp.sym, None, Some(&full_name), imp.span, false);
            }
        }

        self.symbols.push(SymbolEntry {
            name: full_name.clone(),
            short_name: c.ident.sym.clone(),
            owner: outer_prefix.map(|s| s.to_string()),
            kind: kind.to_string(),
            is_pub,
            file: self.file_display.clone(),
            file_path: self.file_path.clone(),
            line: start_line,
            end_line,
            signature: sig,
            doc,
            span: c.span,
        });

        for field in &c.fields {
            self.visit_type(&field.ty, Some(&full_name));
            if let Some(ref def) = field.default {
                self.visit_expr(def, Some(&full_name));
            }
        }

        for m in &c.methods {
            self.collect_method(&full_name, m);
        }

        for nested in &c.nested_classes {
            self.collect_class(nested, Some(&full_name));
        }

        for tb in &c.test_blocks {
            self.visit_block(&tb.body, Some(&full_name));
        }
    }

    fn collect_method(&mut self, owner: &str, m: &Function) {
        let start_line = self.line_idx.line_of(m.span.start);
        let end_line = self.line_idx.line_of(m.span.end.max(m.body.span.end));
        let doc = extract_doc_comment(&self.lines, start_line);
        let qname = format!("{}.{}", owner, m.ident.sym);
        let sig = format_fn_sig(m, Some(owner));
        self.symbols.push(SymbolEntry {
            name: qname.clone(),
            short_name: m.ident.sym.clone(),
            owner: Some(owner.to_string()),
            kind: "method".to_string(),
            is_pub: m.is_pub,
            file: self.file_display.clone(),
            file_path: self.file_path.clone(),
            line: start_line,
            end_line,
            signature: sig,
            doc,
            span: m.span,
        });
        self.visit_function(m, &qname);
    }

    fn visit_function(&mut self, f: &Function, caller_name: &str) {
        for p in &f.params {
            self.visit_type(&p.ty, Some(caller_name));
            if let Some(ref def) = p.default {
                self.visit_expr(def, Some(caller_name));
            }
        }
        if let Some(ref ret) = f.return_type {
            self.visit_type(ret, Some(caller_name));
        }
        self.visit_block(&f.body, Some(caller_name));
    }

    fn visit_block(&mut self, block: &BlockStmt, caller: Option<&str>) {
        for stmt in &block.body {
            self.visit_stmt(stmt, caller);
        }
    }

    fn visit_stmt(&mut self, stmt: &Stmt, caller: Option<&str>) {
        match stmt {
            Stmt::Expr(e) => self.visit_expr(e, caller),
            Stmt::Var(v) => {
                if let Some(ref ty) = v.ty {
                    self.visit_type(ty, caller);
                }
                if let Some(ref init) = v.init {
                    self.visit_expr(init, caller);
                }
            }
            Stmt::Return(r) => {
                if let Some(ref arg) = r.arg {
                    self.visit_expr(arg, caller);
                }
            }
            Stmt::Break | Stmt::Continue => {}
            Stmt::If(i) => {
                self.visit_expr(&i.test, caller);
                self.visit_stmt(&i.cons, caller);
                if let Some(ref alt) = i.alt {
                    self.visit_stmt(alt, caller);
                }
            }
            Stmt::While(w) => {
                self.visit_expr(&w.test, caller);
                if let Some(ref ce) = w.continue_expr {
                    self.visit_expr(ce, caller);
                }
                self.visit_stmt(&w.body, caller);
            }
            Stmt::For(f) => {
                self.visit_expr(&f.expr, caller);
                self.visit_stmt(&f.body, caller);
            }
            Stmt::Match(m) => {
                self.visit_expr(&m.disc, caller);
                for arm in &m.arms {
                    self.visit_pattern(&arm.pat, caller);
                    if let Some(ref g) = arm.guard {
                        self.visit_expr(g, caller);
                    }
                    self.visit_stmt(&arm.body, caller);
                }
            }
            Stmt::Spawn(s) => {
                self.visit_callee(&s.callee, caller);
                for a in &s.args {
                    self.visit_expr(a, caller);
                }
            }
            Stmt::Defer(d) | Stmt::ErrDefer(d) => self.visit_stmt(d, caller),
            Stmt::ComptimeBlock(b)
            | Stmt::Block(b)
            | Stmt::UnsafeBlock(b)
            | Stmt::ArenaBlock(b) => self.visit_block(b, caller),
            Stmt::TryCatch(tc) => {
                self.visit_block(&tc.try_block, caller);
                if let Some(ref cb) = tc.catch_body {
                    self.visit_stmt(cb, caller);
                }
            }
            Stmt::Func(f) => {
                let inner_name = match caller {
                    Some(c) => format!("{}::{}", c, f.ident.sym),
                    None => f.ident.sym.clone(),
                };
                self.visit_function(f, &inner_name);
            }
            Stmt::Fuzz(fz) => {
                if let Some(ref ty) = fz.param_type {
                    self.visit_type(ty, caller);
                }
                self.visit_block(&fz.body, Some(&fz.name));
            }
        }
    }

    fn extract_qualifier(expr: &Expr) -> Option<String> {
        match expr {
            Expr::Ident(id) => Some(id.sym.clone()),
            Expr::Member(m) | Expr::OptMember(m) => match Self::extract_qualifier(&m.obj) {
                Some(prefix) => Some(format!("{}.{}", prefix, m.prop.sym)),
                None => Some(m.prop.sym.clone()),
            },
            _ => None,
        }
    }

    fn visit_callee(&mut self, callee: &Expr, caller: Option<&str>) {
        match callee {
            Expr::Ident(id) => {
                self.record_ref(&id.sym, None, caller, id.span, true);
            }
            Expr::Member(m) | Expr::OptMember(m) => {
                let qual = Self::extract_qualifier(&m.obj);
                self.record_ref(&m.prop.sym, qual, caller, m.prop.span, true);
                self.visit_expr(&m.obj, caller);
            }
            other => self.visit_expr(other, caller),
        }
    }

    fn visit_expr(&mut self, expr: &Expr, caller: Option<&str>) {
        match expr {
            Expr::Ident(id) => {
                self.record_ref(&id.sym, None, caller, id.span, false);
            }
            Expr::Lit(_)
            | Expr::PipePlaceholder(_)
            | Expr::Continue(_)
            | Expr::InlineAsm { .. } => {}
            Expr::Bin(b) => {
                self.visit_expr(&b.left, caller);
                self.visit_expr(&b.right, caller);
            }
            Expr::Call(c) | Expr::New(c) | Expr::OptCall(c) => {
                self.visit_callee(&c.callee, caller);
                for a in &c.args {
                    self.visit_expr(a, caller);
                }
            }
            Expr::Member(m) | Expr::OptMember(m) => {
                let qual = Self::extract_qualifier(&m.obj);
                self.record_ref(&m.prop.sym, qual, caller, m.prop.span, false);
                self.visit_expr(&m.obj, caller);
            }
            Expr::Slice(s) => {
                self.visit_expr(&s.obj, caller);
                if let Some(ref st) = s.start {
                    self.visit_expr(st, caller);
                }
                if let Some(ref e) = s.end {
                    self.visit_expr(e, caller);
                }
                if let Some(ref sent) = s.sentinel {
                    self.visit_expr(sent, caller);
                }
            }
            Expr::Match(m) => {
                self.visit_expr(&m.disc, caller);
                for arm in &m.arms {
                    self.visit_pattern(&arm.pat, caller);
                    if let Some(ref g) = arm.guard {
                        self.visit_expr(g, caller);
                    }
                    self.visit_stmt(&arm.body, caller);
                }
            }
            Expr::Spawn(s) => {
                self.visit_callee(&s.callee, caller);
                for a in &s.args {
                    self.visit_expr(a, caller);
                }
            }
            Expr::Receive(Some(ty)) => self.visit_type(ty, caller),
            Expr::Receive(None) => {}
            Expr::Zig(z) => {
                // Lightweight token scan inside zig escape blocks using Lexer
                let mut lex = Lexer::new(&z.code);
                while let Some((tok, rel_span)) = lex.next() {
                    if let Token::Ident(id) = tok {
                        let abs_span = Span {
                            start: z.span.start.saturating_add(rel_span.start),
                            end: z.span.start.saturating_add(rel_span.end),
                        };
                        self.record_ref(&id, None, caller, abs_span, false);
                    }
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
            | Expr::ComptimeExpr(e) => self.visit_expr(e, caller),
            Expr::QuestionFallback { expr, fallback, .. } => {
                self.visit_expr(expr, caller);
                self.visit_expr(fallback, caller);
            }
            Expr::NullCoalesce { left, right } => {
                self.visit_expr(left, caller);
                self.visit_expr(right, caller);
            }
            Expr::Catch { expr, body, .. } => {
                self.visit_expr(expr, caller);
                self.visit_stmt(body, caller);
            }
            Expr::Downcast { obj, target_ty, .. } => {
                self.visit_expr(obj, caller);
                self.record_ref(&target_ty.sym, None, caller, target_ty.span, false);
            }
            Expr::Array(items) => {
                for a in items {
                    self.visit_expr(a, caller);
                }
            }
            Expr::ArrayRepeat(v, c) => {
                self.visit_expr(v, caller);
                self.visit_expr(c, caller);
            }
            Expr::Object(fields) | Expr::Dict(fields) => {
                for f in fields {
                    self.visit_expr(&f.val, caller);
                }
            }
            Expr::Index { obj, index } => {
                self.visit_expr(obj, caller);
                self.visit_expr(index, caller);
            }
            Expr::Arrow(a) => match &*a.body {
                ArrowBody::Expr(e) => self.visit_expr(e, caller),
                ArrowBody::Block(b) => self.visit_block(b, caller),
            },
            Expr::EnumInit(e) => {
                self.record_ref(&e.enum_name.sym, None, caller, e.enum_name.span, false);
                if !e.variant_name.sym.is_empty() {
                    self.record_ref(
                        &e.variant_name.sym,
                        Some(e.enum_name.sym.clone()),
                        caller,
                        e.variant_name.span,
                        false,
                    );
                }
                if let Some(ref fs) = e.fields {
                    for f in fs {
                        self.visit_expr(&f.val, caller);
                    }
                }
                if let Some(ref args) = e.tuple_args {
                    for a in args {
                        self.visit_expr(a, caller);
                    }
                }
            }
            Expr::Template(t) => {
                for e in &t.expressions {
                    self.visit_expr(e, caller);
                }
            }
            Expr::Builtin(b) => {
                if b.name == "@import" && b.args.len() == 1 {
                    if let Expr::Lit(Lit::Str(src)) = &b.args[0] {
                        self.record_import(src, b.span, false);
                    }
                }
                for a in &b.args {
                    self.visit_expr(a, caller);
                }
            }
            Expr::ReflectType { target_ty, .. } | Expr::TypeVal { ty: target_ty, .. } => {
                self.visit_type(target_ty, caller);
            }
            Expr::Range { start, end, .. } => {
                self.visit_expr(start, caller);
                self.visit_expr(end, caller);
            }
            Expr::Cast {
                expr, target_ty, ..
            } => {
                self.visit_expr(expr, caller);
                self.visit_type(target_ty, caller);
            }
            Expr::Unsafe(b) | Expr::Comptime(b) | Expr::Arena(b) => self.visit_block(b, caller),
            Expr::If(i) => {
                self.visit_expr(&i.test, caller);
                self.visit_expr(&i.cons, caller);
                if let Some(ref alt) = i.alt {
                    self.visit_expr(alt, caller);
                }
            }
            Expr::LabeledContinue(_, _) => {}
            Expr::Break(_, val) | Expr::Return(_, val) | Expr::LabeledBreak(_, _, val) => {
                if let Some(ref v) = val {
                    self.visit_expr(v, caller);
                }
            }
            Expr::LabeledBlock { block, .. } => self.visit_block(block, caller),
            Expr::While { stmt, else_expr } => {
                self.visit_expr(&stmt.test, caller);
                if let Some(ref ce) = stmt.continue_expr {
                    self.visit_expr(ce, caller);
                }
                self.visit_stmt(&stmt.body, caller);
                if let Some(ref e) = else_expr {
                    self.visit_expr(e, caller);
                }
            }
            Expr::ComptimeMap {
                target_ty, entries, ..
            } => {
                if let Some(ref ty) = target_ty {
                    self.visit_type(ty, caller);
                }
                for f in entries {
                    self.visit_expr(&f.val, caller);
                }
            }
        }
    }

    fn visit_pattern(&mut self, pat: &Pattern, caller: Option<&str>) {
        match pat {
            Pattern::Enum(ep) => {
                self.record_ref(&ep.enum_name.sym, None, caller, ep.enum_name.span, false);
                if let Some(ref fs) = ep.fields {
                    for f in fs {
                        if let Some(ref v) = f.val {
                            self.visit_pattern(v, caller);
                        }
                    }
                }
                if let Some(ref ts) = ep.tuple_pats {
                    for p in ts {
                        self.visit_pattern(p, caller);
                    }
                }
            }
            Pattern::Array(ps) | Pattern::Tuple(ps) | Pattern::Or(ps) => {
                for p in ps {
                    self.visit_pattern(p, caller);
                }
            }
            Pattern::Object(props) => {
                for p in props {
                    if let Some(ref v) = p.val {
                        self.visit_pattern(v, caller);
                    }
                }
            }
            Pattern::Rest(p) | Pattern::Err(p) | Pattern::Binding { subpat: p, .. } => {
                self.visit_pattern(p, caller);
            }
            Pattern::TypeMatch { ty, .. } | Pattern::Type(ty) => self.visit_type(ty, caller),
            Pattern::Expr(e) => self.visit_expr(e, caller),
            _ => {}
        }
    }

    fn visit_type(&mut self, ty: &Type, caller: Option<&str>) {
        match ty {
            Type::Ref(id) | Type::BoxDyn(id) | Type::BareDyn(id) => {
                // Strip generic args suffix if embedded in Ref name (e.g. `Vec<T>`)
                let base = id.sym.split('<').next().unwrap_or(&id.sym).trim();
                self.record_ref(base, None, caller, id.span, false);
            }
            Type::Array(inner)
            | Type::Optional(inner)
            | Type::ErrorUnion(inner)
            | Type::Set(inner)
            | Type::Shared(inner)
            | Type::FixedArray(inner, _)
            | Type::BorrowType { inner, .. }
            | Type::RawPtr { inner, .. }
            | Type::ManyRawPtr(inner)
            | Type::CPtr(inner)
            | Type::SentinelPtr(inner, _)
            | Type::SentinelSlice(inner, _)
            | Type::Aligned { inner, .. } => self.visit_type(inner, caller),
            Type::ResultType { ok, err } => {
                self.visit_type(ok, caller);
                match err {
                    ErrorType::Named(id) | ErrorType::BoxDyn(id) => {
                        self.record_ref(&id.sym, None, caller, id.span, false);
                    }
                    ErrorType::Union(ids) | ErrorType::AnonSet(ids) => {
                        for id in ids {
                            self.record_ref(&id.sym, None, caller, id.span, false);
                        }
                    }
                    _ => {}
                }
            }
            Type::Map(k, v) | Type::Dict(k, v) => {
                self.visit_type(k, caller);
                self.visit_type(v, caller);
            }
            Type::Tuple(elems) => {
                for e in elems {
                    self.visit_type(e, caller);
                }
            }
            Type::Object(fields) => {
                for f in fields {
                    self.visit_type(&f.ty, caller);
                }
            }
            Type::Fn(params, ret) | Type::CFn(params, ret) => {
                for p in params {
                    self.visit_type(p, caller);
                }
                self.visit_type(ret, caller);
            }
            Type::Conditional(cond, cons, alt) => {
                self.visit_expr(cond, caller);
                self.visit_type(cons, caller);
                self.visit_type(alt, caller);
            }
            _ => {}
        }
    }
}

// ============================================================================
// Index Construction & Queries
// ============================================================================

impl SymbolIndex {
    pub fn index_file(file_path: &Path, root: &Path) -> anyhow::Result<FileIndex> {
        let abs_path = canonicalize_or_abs(file_path, Some(root));
        let source = fs::read_to_string(&abs_path)?;
        let mut parser = CPParser::new(&source);
        let (module, _diags) = parser.parse_module_with_recovery();
        let mut collector = FileCollector::new(abs_path.clone(), root, &source);
        collector.collect_module(&module);
        Ok(FileIndex {
            path: collector.file_display,
            abs_path,
            symbols: collector.symbols,
            imports: collector.imports,
            references: collector.references,
        })
    }

    pub fn build(path: &Path) -> anyhow::Result<Self> {
        if !path.exists() {
            anyhow::bail!("path does not exist: '{}'", path.display());
        }
        let abs_input = canonicalize_or_abs(path, None);
        let root = if abs_input.is_file() {
            abs_input
                .parent()
                .map(|p| p.to_path_buf())
                .unwrap_or_else(|| PathBuf::from("."))
        } else {
            abs_input.clone()
        };

        let mut cp_files = BTreeSet::new();
        collect_cp_files(&abs_input, &mut cp_files);

        let mut files = Vec::with_capacity(cp_files.len());
        for f in cp_files {
            if let Ok(fi) = Self::index_file(&f, &root) {
                files.push(fi);
            }
        }
        Ok(Self { root, files })
    }

    pub fn query_map(&self, sig_filter: Option<&str>) -> MapOutput {
        let mut out_files = Vec::new();
        let mut total_symbols = 0usize;

        for f in &self.files {
            let matched: Vec<SymbolEntry> = f
                .symbols
                .iter()
                .filter(|s| match sig_filter {
                    None => true,
                    Some(pat) => matches_sig_pattern(s, pat),
                })
                .cloned()
                .collect();

            if sig_filter.is_some() && matched.is_empty() {
                continue;
            }
            total_symbols += matched.len();
            out_files.push(MapFileOutput {
                path: f.path.clone(),
                symbols: matched,
            });
        }

        MapOutput {
            root: self.root.display().to_string(),
            total_files: out_files.len(),
            total_symbols,
            files: out_files,
        }
    }

    pub fn find_symbols(&self, query: &str) -> Vec<SymbolEntry> {
        let (file_filter, sym_query) = match query.split_once("::") {
            Some((f, s)) => (Some(f.trim()), s.trim()),
            None => (None, query.trim()),
        };

        let matches_file = |entry: &SymbolEntry| -> bool {
            match file_filter {
                None => true,
                Some(ff) => {
                    let norm_ff = ff.replace('\\', "/");
                    entry.file == norm_ff
                        || entry.file.ends_with(&norm_ff)
                        || entry.file.ends_with(&format!("{}.cp", norm_ff))
                        || entry.file.contains(&norm_ff)
                }
            }
        };

        // Pass 1: exact match on full name (`Type.method` or `foo`)
        let mut exact: Vec<SymbolEntry> = Vec::new();
        for f in &self.files {
            for s in &f.symbols {
                if matches_file(s) && s.name == sym_query {
                    exact.push(s.clone());
                }
            }
        }
        if !exact.is_empty() {
            return exact;
        }

        // Pass 2: exact match on short_name (`bar` matches `MyStruct.bar`)
        let mut by_short: Vec<SymbolEntry> = Vec::new();
        for f in &self.files {
            for s in &f.symbols {
                if matches_file(s) && s.short_name == sym_query {
                    by_short.push(s.clone());
                }
            }
        }
        if !by_short.is_empty() {
            return by_short;
        }

        // Pass 3: case-insensitive fallback
        let q_lower = sym_query.to_ascii_lowercase();
        let mut ci: Vec<SymbolEntry> = Vec::new();
        for f in &self.files {
            for s in &f.symbols {
                if matches_file(s)
                    && (s.name.to_ascii_lowercase() == q_lower
                        || s.short_name.to_ascii_lowercase() == q_lower)
                {
                    ci.push(s.clone());
                }
            }
        }
        ci
    }

    pub fn find_callers(&self, target: &SymbolEntry) -> Vec<CallSite> {
        let mut out = Vec::new();
        let mut seen: HashSet<(PathBuf, usize, usize)> = HashSet::new();

        for f in &self.files {
            for cs in &f.references {
                // Exclude self-definition identifier on the exact declaration line (non-call)
                if cs.file_path == target.file_path && cs.line == target.line && !cs.is_call {
                    continue;
                }
                let matched = if let Some(ref owner) = target.owner {
                    // Method `Owner.method`: match `Owner.method` (call or ref) or any `.method(...)` call
                    if cs.symbol != target.short_name {
                        false
                    } else if let Some(ref qual) = cs.qualifier {
                        qual == owner || qual.ends_with(&format!(".{}", owner)) || cs.is_call
                    } else {
                        // Unqualified call inside Owner's own methods (implicit `_`)
                        cs.is_call
                            && cs.caller.as_deref().map_or(false, |c| {
                                c == owner || c.starts_with(&format!("{}.", owner))
                            })
                    }
                } else {
                    // Top-level symbol `foo`: match `foo(...)`, `mod.foo(...)`, or identifier/type ref `foo`
                    if cs.symbol != target.name {
                        false
                    } else if cs.qualifier.is_some() {
                        // Module-qualified call or access (e.g. `utils.foo()`)
                        cs.is_call || target.kind != "fn"
                    } else {
                        true
                    }
                };

                if matched && seen.insert((cs.file_path.clone(), cs.line, cs.col)) {
                    out.push(cs.clone());
                }
            }
        }

        out.sort_by(|a, b| {
            a.file
                .cmp(&b.file)
                .then(a.line.cmp(&b.line))
                .then(a.col.cmp(&b.col))
        });
        out
    }

    pub fn query_show(
        &self,
        symbol: &str,
        callers: bool,
        docs: bool,
        expanded: bool,
    ) -> ShowOutput {
        let matched = self.find_symbols(symbol);
        let mut results = Vec::with_capacity(matched.len());

        for mut entry in matched {
            if !docs {
                entry.doc = None;
            }
            let body = if expanded {
                read_line_range(&entry.file_path, entry.line, entry.end_line)
            } else {
                None
            };
            let found_callers = if callers {
                Some(self.find_callers(&entry))
            } else {
                None
            };
            results.push(ShowMatch {
                symbol: entry,
                body,
                callers: found_callers,
            });
        }

        ShowOutput {
            query: symbol.to_string(),
            matches: results,
        }
    }
}

fn read_line_range(path: &Path, start_line: usize, end_line: usize) -> Option<String> {
    let src = fs::read_to_string(path).ok()?;
    let lines: Vec<&str> = src.lines().collect();
    if lines.is_empty() {
        return None;
    }
    let s = start_line
        .saturating_sub(1)
        .min(lines.len().saturating_sub(1));
    let e = end_line.max(start_line).min(lines.len());
    Some(lines[s..e].join("\n"))
}

/// Wildcard (`*`) and case-insensitive substring matching for `--sig`.
pub fn wildcard_match_ci(pattern: &str, text: &str) -> bool {
    let pat = pattern.to_ascii_lowercase();
    let txt = text.to_ascii_lowercase();
    if !pat.contains('*') {
        return txt.contains(&pat);
    }
    let p: Vec<char> = pat.chars().collect();
    let t: Vec<char> = txt.chars().collect();
    let (mut pi, mut ti) = (0usize, 0usize);
    let mut star_pi: Option<usize> = None;
    let mut star_ti = 0usize;

    while ti < t.len() {
        if pi < p.len() && p[pi] == t[ti] {
            pi += 1;
            ti += 1;
        } else if pi < p.len() && p[pi] == '*' {
            star_pi = Some(pi);
            star_ti = ti;
            pi += 1;
        } else if let Some(sp) = star_pi {
            pi = sp + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }
    while pi < p.len() && p[pi] == '*' {
        pi += 1;
    }
    pi == p.len()
}

fn matches_sig_pattern(entry: &SymbolEntry, pattern: &str) -> bool {
    wildcard_match_ci(pattern, &entry.name)
        || wildcard_match_ci(pattern, &entry.signature)
        || wildcard_match_ci(pattern, &entry.kind)
}

// ============================================================================
// Affected Test Analysis (Reverse Import Graph + BFS)
// ============================================================================

fn is_default_test_file(path: &Path, root: &Path) -> bool {
    let name = path.file_name().and_then(|s| s.to_str()).unwrap_or("");
    if name.starts_with("test_") && name.ends_with(".cp") {
        return true;
    }
    if name.ends_with("_test.cp") {
        return true;
    }
    let rel = display_rel_path(path, root);
    rel.starts_with("cap/test/") && name.ends_with(".cp")
}

pub fn compute_affected(
    root: &Path,
    changed: &[PathBuf],
    tests: &[PathBuf],
) -> anyhow::Result<AffectedReport> {
    let abs_root = canonicalize_or_abs(root, None);

    // 1. Collect candidate test files (preserving original display label when provided)
    let mut candidate_tests: Vec<(PathBuf, String)> = Vec::new();
    let mut seen_test_paths: HashSet<PathBuf> = HashSet::new();

    if tests.is_empty() {
        let mut all_root_files = BTreeSet::new();
        collect_cp_files(&abs_root, &mut all_root_files);
        for f in all_root_files {
            if is_default_test_file(&f, &abs_root) && seen_test_paths.insert(f.clone()) {
                let label = display_rel_path(&f, &abs_root);
                candidate_tests.push((f, label));
            }
        }
    } else {
        for t in tests {
            let abs_t = canonicalize_or_abs(t, Some(&abs_root));
            if abs_t.is_dir() {
                let mut dir_files = BTreeSet::new();
                collect_cp_files(&abs_t, &mut dir_files);
                for f in dir_files {
                    if seen_test_paths.insert(f.clone()) {
                        let label = display_rel_path(&f, &abs_root);
                        candidate_tests.push((f, label));
                    }
                }
            } else if seen_test_paths.insert(abs_t.clone()) {
                let label = t.to_string_lossy().replace('\\', "/");
                candidate_tests.push((abs_t, label));
            }
        }
    }

    // 2. Gather candidate tests + all transitively imported `.cp` files (fast demand-driven graph)
    let mut worklist: VecDeque<PathBuf> = VecDeque::new();
    let mut indexed_set: HashSet<PathBuf> = HashSet::new();

    for (tf, _) in &candidate_tests {
        if indexed_set.insert(tf.clone()) {
            worklist.push_back(tf.clone());
        }
    }

    // Reverse graph: target_file -> set of files that import target_file
    let mut rev_imports: HashMap<PathBuf, BTreeSet<PathBuf>> = HashMap::new();
    // Reverse cap-module map: cap_mod_name (e.g. "fs") -> set of files that import `cap:fs`
    let mut cap_mod_importers: HashMap<String, BTreeSet<PathBuf>> = HashMap::new();

    while let Some(file_path) = worklist.pop_front() {
        let Ok(fi) = SymbolIndex::index_file(&file_path, &abs_root) else {
            continue;
        };
        for edge in fi.imports {
            if let Some(ref cap_mod) = edge.cap_module {
                cap_mod_importers
                    .entry(cap_mod.clone())
                    .or_default()
                    .insert(file_path.clone());
            }
            if let Some(resolved) = edge.resolved_path {
                rev_imports
                    .entry(resolved.clone())
                    .or_default()
                    .insert(file_path.clone());
                if indexed_set.insert(resolved.clone()) {
                    worklist.push_back(resolved);
                }
            }
        }
    }

    // 3. Seed BFS with normalized changed files (+ cap:<mod> dependents for lib/<mod> changes)
    let mut affected_files: HashSet<PathBuf> = HashSet::new();
    let mut queue: VecDeque<PathBuf> = VecDeque::new();
    let mut changed_labels: Vec<String> = Vec::new();

    for ch in changed {
        let abs_ch = canonicalize_or_abs(ch, Some(&abs_root));
        changed_labels.push(ch.to_string_lossy().replace('\\', "/"));

        if affected_files.insert(abs_ch.clone()) {
            queue.push_back(abs_ch.clone());
        }

        // If a `lib/<mod>/...` or `lib/<mod>.cp` file changed, mark all importers of `cap:<mod>` affected!
        if let Some(lib_mod) = infer_lib_module_from_path(&abs_ch) {
            if let Some(importers) = cap_mod_importers.get(&lib_mod) {
                for imp in importers {
                    if affected_files.insert(imp.clone()) {
                        queue.push_back(imp.clone());
                    }
                }
            }
        }
    }

    // 4. BFS transitive reverse propagation
    while let Some(cur) = queue.pop_front() {
        // Also propagate cap:<mod> if cur itself belongs to lib/<mod>
        if let Some(lib_mod) = infer_lib_module_from_path(&cur) {
            if let Some(importers) = cap_mod_importers.get(&lib_mod) {
                for imp in importers {
                    if affected_files.insert(imp.clone()) {
                        queue.push_back(imp.clone());
                    }
                }
            }
        }
        if let Some(dependents) = rev_imports.get(&cur) {
            for dep in dependents {
                if affected_files.insert(dep.clone()) {
                    queue.push_back(dep.clone());
                }
            }
        }
    }

    // 5. Partition candidate tests into affected vs skipped
    let mut affected_tests = Vec::new();
    let mut skipped_tests = Vec::new();
    for (abs_t, label) in &candidate_tests {
        if affected_files.contains(abs_t) {
            affected_tests.push(label.clone());
        } else {
            skipped_tests.push(label.clone());
        }
    }

    Ok(AffectedReport {
        changed: changed_labels,
        total_tests: candidate_tests.len(),
        affected_tests,
        skipped_tests,
    })
}

// ============================================================================
// Public CLI Entrypoints
// ============================================================================

pub fn run_map(
    path: &Path,
    docs: bool,
    sig_filter: Option<&str>,
    json: bool,
) -> anyhow::Result<()> {
    let index = SymbolIndex::build(path)?;
    let mut output = index.query_map(sig_filter);
    if !docs {
        for f in &mut output.files {
            for s in &mut f.symbols {
                s.doc = None;
            }
        }
    }

    if json {
        println!("{}", serde_json::to_string_pretty(&output)?);
        return Ok(());
    }

    for f in &output.files {
        println!("{} ({} symbols)", f.path, f.symbols.len());
        for s in &f.symbols {
            let indent = if s.owner.is_some() { "    " } else { "  " };
            if docs {
                if let Some(ref d) = s.doc {
                    let first = first_doc_line(d);
                    if !first.is_empty() {
                        println!("{}L{:<4} {}  // {}", indent, s.line, s.signature, first);
                        continue;
                    }
                }
            }
            println!("{}L{:<4} {}", indent, s.line, s.signature);
        }
    }
    println!(
        "\nSummary: {} files, {} symbols",
        output.total_files, output.total_symbols
    );
    Ok(())
}

pub fn run_show(
    symbol: &str,
    root: &Path,
    callers: bool,
    docs: bool,
    expanded: bool,
    json: bool,
) -> anyhow::Result<()> {
    let index = SymbolIndex::build(root)?;
    let output = index.query_show(symbol, callers, docs, expanded);

    if json {
        println!("{}", serde_json::to_string_pretty(&output)?);
        return Ok(());
    }

    if output.matches.is_empty() {
        println!(
            "No symbol matching '{}' found under {}",
            symbol,
            root.display()
        );
        return Ok(());
    }

    for (i, m) in output.matches.iter().enumerate() {
        if i > 0 {
            println!("---");
        }
        println!(
            "{}  [{}:{}]",
            m.symbol.signature, m.symbol.file, m.symbol.line
        );
        if docs {
            if let Some(ref d) = m.symbol.doc {
                println!("Docs:");
                for l in d.lines() {
                    println!("  {}", l);
                }
            }
        }
        if expanded {
            if let Some(ref body) = m.body {
                println!("Body:");
                for (offset, line) in body.lines().enumerate() {
                    println!("  {:>4} | {}", m.symbol.line + offset, line);
                }
            }
        }
        if let Some(ref cs_list) = m.callers {
            println!("Callers ({}):", cs_list.len());
            for cs in cs_list {
                let ctx = cs.caller.as_deref().unwrap_or("<top-level>");
                println!("  {}:{} (in {})  {}", cs.file, cs.line, ctx, cs.snippet);
            }
        }
    }
    Ok(())
}

pub fn run_affected(
    root: &Path,
    changed: &[PathBuf],
    tests: &[PathBuf],
    json: bool,
) -> anyhow::Result<()> {
    let report = compute_affected(root, changed, tests)?;
    if json {
        println!("{}", serde_json::to_string_pretty(&report)?);
    } else {
        for t in &report.affected_tests {
            println!("{}", t);
        }
    }
    Ok(())
}

// ============================================================================
// Unit Tests
// ============================================================================

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::{AtomicUsize, Ordering};

    static COUNTER: AtomicUsize = AtomicUsize::new(0);

    fn make_temp_workspace(prefix: &str) -> PathBuf {
        let id = COUNTER.fetch_add(1, Ordering::SeqCst);
        let dir = std::env::temp_dir().join(format!(
            "cpc_symgraph_{}_{}_{}",
            prefix,
            std::process::id(),
            id
        ));
        let _ = fs::remove_dir_all(&dir);
        fs::create_dir_all(&dir).unwrap();
        dir
    }

    fn write_src(root: &Path, rel: &str, content: &str) -> PathBuf {
        let p = root.join(rel);
        if let Some(parent) = p.parent() {
            fs::create_dir_all(parent).unwrap();
        }
        fs::write(&p, content).unwrap();
        p
    }

    #[test]
    fn test_map_collects_symbols_methods_and_docs() {
        let ws = make_temp_workspace("map");
        write_src(
            &ws,
            "src/math.cp",
            r#"/// Adds two integers together.
/// Second line of docs.
pub fn add(a: i32, b: i32): i32 {
    return a + b;
}

/** Counter structure docs */
pub struct Counter {
    val: i32,

    /// Increments the counter.
    pub fn inc(*_, delta: i32): i32 {
        _.val = _.val + delta;
        return _.val;
    }
}

pub enum Color {
    Red,
    Green,
}

pub type Num = i64;
pub const MAX_VAL: i32 = 100;
"#,
        );

        let idx = SymbolIndex::build(&ws).unwrap();
        let all = idx.query_map(None);
        assert_eq!(all.total_files, 1);
        let syms = &all.files[0].symbols;

        let add = syms.iter().find(|s| s.name == "add").expect("add fn");
        assert_eq!(add.kind, "fn");
        assert!(add.is_pub);
        assert!(add.doc.as_deref().unwrap().contains("Adds two integers"));
        assert!(add.signature.contains("pub fn add(a: i32, b: i32): i32"));

        let counter = syms.iter().find(|s| s.name == "Counter").expect("Counter");
        assert_eq!(counter.kind, "struct");
        assert!(counter
            .doc
            .as_deref()
            .unwrap()
            .contains("Counter structure docs"));

        let inc = syms
            .iter()
            .find(|s| s.name == "Counter.inc")
            .expect("Counter.inc method");
        assert_eq!(inc.kind, "method");
        assert_eq!(inc.owner.as_deref(), Some("Counter"));
        assert!(inc
            .doc
            .as_deref()
            .unwrap()
            .contains("Increments the counter"));

        assert!(syms.iter().any(|s| s.name == "Color" && s.kind == "enum"));
        assert!(syms.iter().any(|s| s.name == "Num" && s.kind == "type"));
        assert!(syms
            .iter()
            .any(|s| s.name == "MAX_VAL" && s.kind == "const"));

        // Wildcard --sig filter
        let filtered = idx.query_map(Some("*inc*"));
        assert_eq!(filtered.total_symbols, 1);
        assert_eq!(filtered.files[0].symbols[0].name, "Counter.inc");

        let _ = fs::remove_dir_all(&ws);
    }

    #[test]
    fn test_show_callers_and_expanded() {
        let ws = make_temp_workspace("show");
        write_src(
            &ws,
            "lib_a.cp",
            r#"/// Computes double of x.
pub fn helper(x: i32): i32 {
    return x * 2;
}

pub struct Engine {
    pub fn start(*_): i32 {
        return helper(21);
    }
}
"#,
        );
        write_src(
            &ws,
            "app.cp",
            r#"import { helper, Engine } from "./lib_a.cp";

pub fn run(): i32 {
    let e = Engine {};
    let a = helper(10);
    let b = e.start();
    return a + b;
}
"#,
        );

        let idx = SymbolIndex::build(&ws).unwrap();

        // Show top-level fn with callers, docs, expanded
        let res = idx.query_show("helper", true, true, true);
        assert_eq!(res.matches.len(), 1);
        let m = &res.matches[0];
        assert!(m.symbol.doc.as_deref().unwrap().contains("Computes double"));
        assert!(m.body.as_deref().unwrap().contains("return x * 2;"));
        let callers = m.callers.as_ref().unwrap();
        assert!(
            callers
                .iter()
                .any(|c| c.caller.as_deref() == Some("Engine.start")),
            "expected Engine.start to call helper, got: {:?}",
            callers
        );
        assert!(
            callers.iter().any(|c| c.caller.as_deref() == Some("run")),
            "expected run to call helper, got: {:?}",
            callers
        );

        // Show method `Engine.start` with callers
        let mres = idx.query_show("Engine.start", true, false, false);
        assert_eq!(mres.matches.len(), 1);
        let mcallers = mres.matches[0].callers.as_ref().unwrap();
        assert!(
            mcallers.iter().any(|c| c.caller.as_deref() == Some("run")),
            "expected run to call Engine.start, got: {:?}",
            mcallers
        );

        // Show with `file::sym` syntax
        let fres = idx.query_show("lib_a::helper", false, false, false);
        assert_eq!(fres.matches.len(), 1);
        assert_eq!(fres.matches[0].symbol.name, "helper");

        let _ = fs::remove_dir_all(&ws);
    }

    #[test]
    fn test_affected_transitive_and_cap_module_propagation() {
        let ws = make_temp_workspace("affected");
        // Relative transitive chain: base.cp -> mid.cp -> test_mid.cp
        let base = write_src(&ws, "src/base.cp", "pub fn base_fn(): i32 { return 1; }\n");
        write_src(
            &ws,
            "src/mid.cp",
            "import { base_fn } from \"./base.cp\";\npub fn mid_fn(): i32 { return base_fn(); }\n",
        );
        let t_mid = write_src(
            &ws,
            "tests/test_mid.cp",
            "import { mid_fn } from \"../src/mid.cp\";\nfn main() { let x = mid_fn(); }\n",
        );
        let t_unrelated = write_src(&ws, "tests/test_other.cp", "fn main() { let y = 42; }\n");

        // cap:<mod> chain: lib/fs/helper.cp -> test_fs.cp imports "cap:fs"
        let lib_fs_helper = write_src(
            &ws,
            "lib/fs/helper.cp",
            "pub fn low_read(): i32 { return 0; }\n",
        );
        write_src(
            &ws,
            "lib/fs/index.cp",
            "import { low_read } from \"./helper.cp\";\npub fn read(): i32 { return low_read(); }\n",
        );
        let t_fs = write_src(
            &ws,
            "tests/test_fs.cp",
            "import { read } from \"cap:fs\";\nfn main() { let r = read(); }\n",
        );

        // 1. Changing src/base.cp should affect test_mid.cp ONLY
        let rep1 = compute_affected(
            &ws,
            &[base.clone()],
            &[t_mid.clone(), t_unrelated.clone(), t_fs.clone()],
        )
        .unwrap();
        assert_eq!(rep1.total_tests, 3);
        assert_eq!(rep1.affected_tests.len(), 1);
        assert!(rep1.affected_tests[0].ends_with("test_mid.cp"));
        assert_eq!(rep1.skipped_tests.len(), 2);

        // 2. Changing lib/fs/helper.cp should propagate to cap:fs consumer test_fs.cp
        let rep2 = compute_affected(
            &ws,
            &[lib_fs_helper.clone()],
            &[t_mid.clone(), t_unrelated.clone(), t_fs.clone()],
        )
        .unwrap();
        assert_eq!(rep2.affected_tests.len(), 1);
        assert!(rep2.affected_tests[0].ends_with("test_fs.cp"));
        assert_eq!(rep2.skipped_tests.len(), 2);

        // 3. Changing a test file directly marks that test affected
        let rep3 = compute_affected(
            &ws,
            &[t_unrelated.clone()],
            &[t_mid.clone(), t_unrelated.clone(), t_fs.clone()],
        )
        .unwrap();
        assert_eq!(rep3.affected_tests.len(), 1);
        assert!(rep3.affected_tests[0].ends_with("test_other.cp"));

        let _ = fs::remove_dir_all(&ws);
    }
}
