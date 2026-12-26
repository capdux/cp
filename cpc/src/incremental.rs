// Item-level Text + Header Red-Green incremental query engine (#1).

use crate::diagnostic::{Diagnostic, DiagnosticJson};
use crate::lexer::Token;
use crate::parser::Parser as CPParser;
use crate::resolver::resolve_source_path;
use crate::sema::Analyzer;
use logos::Logos;
use serde::{Deserialize, Serialize};
use std::collections::{BTreeMap, HashMap, HashSet};
use std::fs;
use std::path::{Path, PathBuf};
use std::time::{Instant, UNIX_EPOCH};

const FNV_OFFSET: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

#[inline]
fn fnv1a64(bytes: &[u8]) -> u64 {
    let mut h = FNV_OFFSET;
    for &b in bytes {
        h ^= b as u64;
        h = h.wrapping_mul(FNV_PRIME);
    }
    h
}

#[inline]
fn fnv1a_update(h: &mut u64, bytes: &[u8]) {
    for &b in bytes {
        *h ^= b as u64;
        *h = h.wrapping_mul(FNV_PRIME);
    }
}

#[inline]
fn hash_token(h: &mut u64, slice: &str) {
    fnv1a_update(h, slice.as_bytes());
    fnv1a_update(h, &[0x1f]);
}

#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct FileFingerprint {
    pub content_hash: u64,
    pub interface_hash: u64,
    pub item_hashes: BTreeMap<String, u64>,
}

/// Fast, fault-tolerant lexical fingerprint of a CP source file.
///
/// - `content_hash`: FNV-1a 64-bit hash of the full source text.
/// - `interface_hash` (Header hash): FNV-1a 64-bit hash of top-level `import` / `export` /
///   `extern` / `pub` signatures and type definitions (`pub fn` signature before `{`,
///   `pub struct`/`pub class`/`pub enum`/`pub trait` public fields & method signatures,
///   `pub const`/`pub type`/`error` declarations). Completely ignores function/method
///   `{ ... }` bodies, comments, and whitespace.
/// - `item_hashes`: per-top-level-item normalized token hash (including body) keyed by item name.
pub fn compute_file_fingerprint(source: &str) -> FileFingerprint {
    let content_hash = fnv1a64(source.as_bytes());

    let mut lex = Token::lexer(source);
    let mut tokens: Vec<(Token, &str)> = Vec::new();
    while let Some(res) = lex.next() {
        let tok = res.unwrap_or(Token::Error);
        tokens.push((tok, lex.slice()));
    }

    let mut interface_hash = FNV_OFFSET;
    fnv1a_update(&mut interface_hash, b"cp-iface-v1:");
    let mut item_hashes: BTreeMap<String, u64> = BTreeMap::new();

    let n = tokens.len();
    let mut i = 0usize;

    while i < n {
        // Collect leading decorators like `@foo` or `@foo(...)`
        let decl_start = i;
        while i < n && tokens[i].0 == Token::At {
            i += 1;
            if i < n {
                i += 1; // decorator name
            }
            if i < n && tokens[i].0 == Token::LParen {
                i = skip_balanced(&tokens, i, Token::LParen, Token::RParen);
            }
        }
        let after_decorators = i;

        if i >= n {
            break;
        }

        // Top-level `import ... ;`
        if tokens[i].0 == Token::Import {
            let end = scan_stmt_end(&tokens, i);
            hash_token(&mut interface_hash, "<import>");
            for &(ref _t, s) in &tokens[decl_start..end] {
                hash_token(&mut interface_hash, s);
            }
            i = end;
            continue;
        }

        // Top-level `export { ... } [from "..."] ;` or `export * from "..." ;`
        if tokens[i].0 == Token::Export {
            let next_is_reexport = i + 1 < n
                && matches!(
                    tokens[i + 1].0,
                    Token::LBrace | Token::Star | Token::From | Token::Ident(_)
                )
                && !(i + 1 < n && matches!(tokens[i + 1].1, "extern" | "default"));
            if next_is_reexport {
                let end = scan_stmt_end(&tokens, i);
                hash_token(&mut interface_hash, "<export>");
                for &(ref _t, s) in &tokens[decl_start..end] {
                    hash_token(&mut interface_hash, s);
                }
                i = end;
                continue;
            }
        }

        // Collect declaration modifiers: pub, export, extern, priv/private, async, static, unsafe, threadlocal
        let mut is_pub = false;
        let mut is_extern = false;
        let mut is_priv = false;
        while i < n {
            match (&tokens[i].0, tokens[i].1) {
                (Token::Pub, _) | (Token::Export, _) => {
                    is_pub = true;
                    i += 1;
                }
                (Token::Ident(_), "extern") => {
                    is_extern = true;
                    is_pub = true;
                    i += 1;
                }
                (Token::Private, _) => {
                    is_priv = true;
                    i += 1;
                }
                (Token::Async, _)
                | (Token::Static, _)
                | (Token::Unsafe, _)
                | (Token::ThreadLocal, _) => {
                    i += 1;
                }
                _ => break,
            }
        }

        if i >= n {
            break;
        }

        let kw = &tokens[i].0;
        match kw {
            // `fn name(...) ... { body }` or `extern fn name(...) ...;`
            Token::Fn => {
                let name = tokens
                    .get(i + 1)
                    .map(|(_, s)| (*s).to_string())
                    .unwrap_or_else(|| format!("__anon_fn_{}", decl_start));
                let sig_end = scan_until_brace_or_semi(&tokens, i);
                let item_end = if sig_end < n && tokens[sig_end].0 == Token::LBrace {
                    skip_balanced(&tokens, sig_end, Token::LBrace, Token::RBrace)
                } else if sig_end < n && tokens[sig_end].0 == Token::Semicolon {
                    sig_end + 1
                } else {
                    sig_end
                };

                if (is_pub || is_extern) && !is_priv {
                    hash_token(&mut interface_hash, "<fn>");
                    for &(_, s) in &tokens[decl_start..sig_end] {
                        hash_token(&mut interface_hash, s);
                    }
                }
                record_item_hash(&mut item_hashes, name, &tokens[decl_start..item_end]);
                i = item_end.max(after_decorators + 1);
            }

            // `struct` / `class` / `trait` / `interface` / `union` / `enum`
            Token::Struct
            | Token::Class
            | Token::Trait
            | Token::Interface
            | Token::Union
            | Token::Enum => {
                let is_enum = *kw == Token::Enum;
                let name = tokens
                    .get(i + 1)
                    .map(|(_, s)| (*s).to_string())
                    .unwrap_or_else(|| format!("__anon_type_{}", decl_start));
                let sig_end = scan_until_brace_or_semi(&tokens, i);
                let item_end = if sig_end < n && tokens[sig_end].0 == Token::LBrace {
                    skip_balanced(&tokens, sig_end, Token::LBrace, Token::RBrace)
                } else if sig_end < n && tokens[sig_end].0 == Token::Semicolon {
                    sig_end + 1
                } else {
                    sig_end
                };

                if (is_pub || is_extern) && !is_priv {
                    hash_token(&mut interface_hash, "<type>");
                    // Header up to `{`
                    for &(_, s) in &tokens[decl_start..sig_end] {
                        hash_token(&mut interface_hash, s);
                    }
                    // Public members inside `{ ... }` (skipping method bodies)
                    if sig_end < n && tokens[sig_end].0 == Token::LBrace && item_end > sig_end + 1 {
                        hash_token(&mut interface_hash, "{");
                        hash_type_body_interface(
                            &tokens[sig_end + 1..item_end - 1],
                            is_enum,
                            &mut interface_hash,
                        );
                        hash_token(&mut interface_hash, "}");
                    }
                }
                record_item_hash(&mut item_hashes, name, &tokens[decl_start..item_end]);
                i = item_end.max(after_decorators + 1);
            }

            // `error Name { ... }` (always part of interface unless explicitly private)
            Token::ErrorKw => {
                let name = tokens
                    .get(i + 1)
                    .map(|(_, s)| (*s).to_string())
                    .unwrap_or_else(|| format!("__anon_err_{}", decl_start));
                let sig_end = scan_until_brace_or_semi(&tokens, i);
                let item_end = if sig_end < n && tokens[sig_end].0 == Token::LBrace {
                    skip_balanced(&tokens, sig_end, Token::LBrace, Token::RBrace)
                } else if sig_end < n && tokens[sig_end].0 == Token::Semicolon {
                    sig_end + 1
                } else {
                    sig_end
                };
                if !is_priv {
                    hash_token(&mut interface_hash, "<error>");
                    for &(_, s) in &tokens[decl_start..item_end] {
                        hash_token(&mut interface_hash, s);
                    }
                }
                record_item_hash(&mut item_hashes, name, &tokens[decl_start..item_end]);
                i = item_end.max(after_decorators + 1);
            }

            // `pub const` / `pub type` / `pub let` / `pub var`
            Token::Const | Token::TypeKw | Token::Let | Token::Var => {
                let name = tokens
                    .get(i + 1)
                    .map(|(_, s)| (*s).to_string())
                    .unwrap_or_else(|| format!("__anon_val_{}", decl_start));
                let item_end = scan_stmt_end(&tokens, i);
                if (is_pub || is_extern) && !is_priv {
                    hash_token(&mut interface_hash, "<decl>");
                    for &(_, s) in &tokens[decl_start..item_end] {
                        hash_token(&mut interface_hash, s);
                    }
                }
                record_item_hash(&mut item_hashes, name, &tokens[decl_start..item_end]);
                i = item_end.max(after_decorators + 1);
            }

            // `impl ... { ... }`
            Token::Impl => {
                let sig_end = scan_until_brace_or_semi(&tokens, i);
                let item_end = if sig_end < n && tokens[sig_end].0 == Token::LBrace {
                    skip_balanced(&tokens, sig_end, Token::LBrace, Token::RBrace)
                } else {
                    sig_end
                };
                // Impl blocks may expose pub methods on types
                if sig_end < n && tokens[sig_end].0 == Token::LBrace && item_end > sig_end + 1 {
                    hash_token(&mut interface_hash, "<impl>");
                    for &(_, s) in &tokens[decl_start..sig_end] {
                        hash_token(&mut interface_hash, s);
                    }
                    hash_token(&mut interface_hash, "{");
                    hash_type_body_interface(
                        &tokens[sig_end + 1..item_end - 1],
                        false,
                        &mut interface_hash,
                    );
                    hash_token(&mut interface_hash, "}");
                }
                let impl_name = format!("impl@{}", decl_start);
                record_item_hash(&mut item_hashes, impl_name, &tokens[decl_start..item_end]);
                i = item_end.max(after_decorators + 1);
            }

            // Skip any other top-level construct (e.g. `zig { ... }`, `test(...) { ... }`, statements)
            Token::LBrace => {
                i = skip_balanced(&tokens, i, Token::LBrace, Token::RBrace);
            }
            _ => {
                i += 1;
            }
        }
    }

    FileFingerprint {
        content_hash,
        interface_hash,
        item_hashes,
    }
}

fn record_item_hash(map: &mut BTreeMap<String, u64>, name: String, tokens: &[(Token, &str)]) {
    let mut h = FNV_OFFSET;
    for &(_, s) in tokens {
        hash_token(&mut h, s);
    }
    map.entry(name)
        .and_modify(|existing| {
            fnv1a_update(existing, &h.to_le_bytes());
        })
        .or_insert(h);
}

/// Hash public member signatures inside a `struct`/`class`/`trait`/`enum`/`impl` body,
/// completely skipping any nested `{ ... }` method bodies.
fn hash_type_body_interface(body: &[(Token, &str)], is_enum: bool, h: &mut u64) {
    let n = body.len();
    let mut i = 0usize;
    while i < n {
        let member_start = i;
        let mut is_priv = false;
        let mut paren_depth = 0usize;
        let mut bracket_depth = 0usize;

        // Scan leading decorators & check visibility
        while i < n && body[i].0 == Token::At {
            i += 1;
            if i < n {
                i += 1;
            }
            if i < n && body[i].0 == Token::LParen {
                i = skip_balanced(body, i, Token::LParen, Token::RParen);
            }
        }
        if i < n && body[i].0 == Token::Private {
            is_priv = true;
        }

        // Scan until member terminator at depth 0: `{` (method body), `;`, or `,`
        let mut j = i;
        let mut hit_brace = false;
        while j < n {
            match body[j].0 {
                Token::LParen => paren_depth += 1,
                Token::RParen => paren_depth = paren_depth.saturating_sub(1),
                Token::LBracket => bracket_depth += 1,
                Token::RBracket => bracket_depth = bracket_depth.saturating_sub(1),
                Token::LBrace if paren_depth == 0 && bracket_depth == 0 => {
                    hit_brace = true;
                    break;
                }
                Token::Semicolon | Token::Comma if paren_depth == 0 && bracket_depth == 0 => {
                    break;
                }
                _ => {}
            }
            j += 1;
        }

        if !is_priv {
            hash_token(h, "<member>");
            for &(_, s) in &body[member_start..j] {
                hash_token(h, s);
            }
            // For enum payloads that use `{ ... }` (unlikely in CP, but safe) vs method bodies:
            // Methods always have `fn` or `(` before `{`. Skip all `{ ... }` blocks so method
            // bodies never perturb `interface_hash`.
            if is_enum && hit_brace {
                // Only hash `{` marker for enum variants if no `fn` and no `(` in header
                let looks_like_method = body[member_start..j]
                    .iter()
                    .any(|(t, _)| matches!(t, Token::Fn | Token::LParen));
                if !looks_like_method {
                    let end = skip_balanced(body, j, Token::LBrace, Token::RBrace);
                    for &(_, s) in &body[j..end] {
                        hash_token(h, s);
                    }
                    i = end;
                    continue;
                }
            }
        }

        if hit_brace {
            i = skip_balanced(body, j, Token::LBrace, Token::RBrace);
        } else if j < n {
            i = j + 1;
        } else {
            break;
        }
    }
}

fn skip_balanced(tokens: &[(Token, &str)], start: usize, open: Token, close: Token) -> usize {
    let mut depth = 0usize;
    let mut i = start;
    while i < tokens.len() {
        if tokens[i].0 == open {
            depth += 1;
        } else if tokens[i].0 == close {
            depth = depth.saturating_sub(1);
            if depth == 0 {
                return i + 1;
            }
        }
        i += 1;
    }
    tokens.len()
}

fn scan_until_brace_or_semi(tokens: &[(Token, &str)], start: usize) -> usize {
    let mut paren = 0usize;
    let mut bracket = 0usize;
    let mut i = start;
    while i < tokens.len() {
        match tokens[i].0 {
            Token::LParen => paren += 1,
            Token::RParen => paren = paren.saturating_sub(1),
            Token::LBracket => bracket += 1,
            Token::RBracket => bracket = bracket.saturating_sub(1),
            Token::LBrace | Token::Semicolon if paren == 0 && bracket == 0 => return i,
            _ => {}
        }
        i += 1;
    }
    tokens.len()
}

fn scan_stmt_end(tokens: &[(Token, &str)], start: usize) -> usize {
    let mut brace = 0usize;
    let mut paren = 0usize;
    let mut bracket = 0usize;
    let mut i = start;
    while i < tokens.len() {
        match tokens[i].0 {
            Token::LBrace => brace += 1,
            Token::RBrace => brace = brace.saturating_sub(1),
            Token::LParen => paren += 1,
            Token::RParen => paren = paren.saturating_sub(1),
            Token::LBracket => bracket += 1,
            Token::RBracket => bracket = bracket.saturating_sub(1),
            Token::Semicolon if brace == 0 && paren == 0 && bracket == 0 => return i + 1,
            _ => {}
        }
        i += 1;
    }
    tokens.len()
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct CachedDiag {
    pub code: String,
    pub rendered: String,
    pub is_error: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct FileEntry {
    pub mtime_ns: u128,
    pub size: u64,
    pub content_hash: u64,
    pub interface_hash: u64,
    pub changed_at: u64,
    pub interface_changed_at: u64,
    pub verified_at: u64,
    pub deps: Vec<PathBuf>,
    pub check_key: String,
    pub diagnostics: Vec<CachedDiag>,
    #[serde(default)]
    pub json_diagnostics: Vec<DiagnosticJson>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct IncrementalCheckResult {
    pub cache_hit: bool,
    pub early_cutoff: bool,
    pub elapsed_us: u64,
    pub error_count: usize,
    pub diagnostics: Vec<CachedDiag>,
    pub interface_changed: bool,
    #[serde(default)]
    pub json_diagnostics: Vec<DiagnosticJson>,
}

#[derive(Debug, Default, Serialize, Deserialize)]
pub struct QueryDb {
    pub revision: u64,
    pub files: HashMap<PathBuf, FileEntry>,
}

fn stat_file(path: &Path) -> std::io::Result<(u128, u64)> {
    let meta = fs::metadata(path)?;
    let mtime_ns = meta
        .modified()
        .ok()
        .and_then(|t| t.duration_since(UNIX_EPOCH).ok())
        .map(|d| d.as_nanos())
        .unwrap_or(0);
    Ok((mtime_ns, meta.len()))
}

fn extract_direct_deps(file_abs: &Path, module: &crate::ast::Module) -> Vec<PathBuf> {
    let mut deps = Vec::new();
    let mut seen = HashSet::new();
    for item in &module.body {
        let src_opt = match item {
            crate::ast::ModuleItem::Import(imp) => Some(imp.source.as_str()),
            crate::ast::ModuleItem::Export(exp) => exp.source.as_deref(),
            _ => None,
        };
        if let Some(src) = src_opt {
            if src == "std" || crate::resolver::is_cap_hub_source(src) {
                continue;
            }
            if let Some(resolved) = resolve_source_path(file_abs, src, &[]) {
                let canon = fs::canonicalize(&resolved).unwrap_or(resolved);
                if canon != file_abs && seen.insert(canon.clone()) {
                    deps.push(canon);
                }
            }
        }
    }
    deps
}

impl QueryDb {
    pub fn new() -> Self {
        Self {
            revision: 0,
            files: HashMap::new(),
        }
    }

    pub fn default_cache_path(target: &Path) -> PathBuf {
        let abs = fs::canonicalize(target).unwrap_or_else(|_| target.to_path_buf());
        let root = crate::modular::detect_project_root(&abs);
        root.join(".cap").join("cpc-inc-v2.json")
    }

    pub fn load(path: &Path) -> Self {
        fs::read_to_string(path)
            .ok()
            .and_then(|s| serde_json::from_str(&s).ok())
            .unwrap_or_else(Self::new)
    }

    pub fn save(&self, path: &Path) -> anyhow::Result<()> {
        if let Some(parent) = path.parent() {
            fs::create_dir_all(parent)?;
        }
        let json = serde_json::to_string(self)?;
        let tmp = path.with_extension("json.tmp");
        fs::write(&tmp, json)?;
        fs::rename(&tmp, path)?;
        Ok(())
    }

    pub fn invalidate(&mut self, path: &Path) {
        let canon = fs::canonicalize(path).unwrap_or_else(|_| path.to_path_buf());
        self.files.remove(&canon);
        self.files.remove(path);
    }

    /// Refresh a dependency's metadata and fingerprint, returning
    /// `(interface_changed_at, changed_at)`.
    /// Does NOT bump `interface_changed_at` if only the file's body changed (early cutoff).
    fn refresh_dep(&mut self, dep_path: &Path) -> Option<(u64, u64)> {
        let (mtime_ns, size) = stat_file(dep_path).ok()?;

        if let Some(existing) = self.files.get(dep_path) {
            if existing.mtime_ns == mtime_ns && existing.size == size {
                return Some((existing.interface_changed_at, existing.changed_at));
            }
        }

        let source = fs::read_to_string(dep_path).ok()?;
        let fp = compute_file_fingerprint(&source);

        if let Some(existing) = self.files.get_mut(dep_path) {
            existing.mtime_ns = mtime_ns;
            existing.size = size;
            if existing.content_hash == fp.content_hash {
                return Some((existing.interface_changed_at, existing.changed_at));
            }
            self.revision += 1;
            let rev = self.revision;
            existing.content_hash = fp.content_hash;
            existing.changed_at = rev;
            if existing.interface_hash != fp.interface_hash {
                existing.interface_hash = fp.interface_hash;
                existing.interface_changed_at = rev;
            }
            return Some((existing.interface_changed_at, existing.changed_at));
        }

        // First time observing this dependency
        self.revision += 1;
        let rev = self.revision;
        let entry = FileEntry {
            mtime_ns,
            size,
            content_hash: fp.content_hash,
            interface_hash: fp.interface_hash,
            changed_at: rev,
            interface_changed_at: rev,
            verified_at: 0,
            deps: Vec::new(),
            check_key: String::new(),
            diagnostics: Vec::new(),
            json_diagnostics: Vec::new(),
        };
        self.files.insert(dep_path.to_path_buf(), entry);
        Some((rev, rev))
    }

    /// Red-Green incremental check of a single CP file.
    pub fn check_file_incremental(
        &mut self,
        path: &Path,
        strict: bool,
        strict_raii: bool,
    ) -> IncrementalCheckResult {
        let t0 = Instant::now();
        let canon = fs::canonicalize(path).unwrap_or_else(|_| path.to_path_buf());
        let check_key = format!("s{}:r{}", strict as u8, strict_raii as u8);

        let (mtime_ns, size) = match stat_file(&canon) {
            Ok(v) => v,
            Err(e) => {
                let d = Diagnostic::new(
                    "E0001",
                    format!("failed to read input file '{}': {}", path.display(), e),
                );
                let rendered = d.render(None, Some(path));
                let json_d = d.to_diagnostic_json(None, Some(path));
                return IncrementalCheckResult {
                    cache_hit: false,
                    early_cutoff: false,
                    elapsed_us: t0.elapsed().as_micros() as u64,
                    error_count: 1,
                    diagnostics: vec![CachedDiag {
                        code: "E0001".to_string(),
                        rendered,
                        is_error: true,
                    }],
                    interface_changed: true,
                    json_diagnostics: vec![json_d],
                };
            }
        };

        // Step 1: Check whether existing entry can satisfy this query
        let mut cached_source: Option<String> = None;
        let mut cached_fp: Option<FileFingerprint> = None;
        let mut self_content_changed = false;

        let can_try_green = self
            .files
            .get(&canon)
            .map(|e| e.verified_at > 0 && e.check_key == check_key)
            .unwrap_or(false);

        if can_try_green {
            let (same_stat, old_content_hash, old_verified_at, deps_snapshot) = {
                let e = self.files.get(&canon).unwrap();
                (
                    e.mtime_ns == mtime_ns && e.size == size,
                    e.content_hash,
                    e.verified_at,
                    e.deps.clone(),
                )
            };

            let self_unchanged = if same_stat {
                true
            } else if let Ok(src) = fs::read_to_string(&canon) {
                let fp = compute_file_fingerprint(&src);
                let eq = fp.content_hash == old_content_hash;
                if eq {
                    if let Some(e) = self.files.get_mut(&canon) {
                        e.mtime_ns = mtime_ns;
                        e.size = size;
                    }
                } else {
                    self_content_changed = true;
                }
                cached_source = Some(src);
                cached_fp = Some(fp);
                eq
            } else {
                false
            };

            if self_unchanged {
                // Verify all dependencies via Red-Green early cutoff
                let mut dep_iface_dirty = false;
                let mut dep_body_only_changed = false;
                for dep in &deps_snapshot {
                    match self.refresh_dep(dep) {
                        Some((dep_iface_at, dep_changed_at)) => {
                            if dep_iface_at > old_verified_at {
                                dep_iface_dirty = true;
                                break;
                            }
                            if dep_changed_at > old_verified_at {
                                dep_body_only_changed = true;
                            }
                        }
                        None => {
                            // Dependency was deleted or unreadable -> re-check
                            dep_iface_dirty = true;
                            break;
                        }
                    }
                }

                if !dep_iface_dirty {
                    let rev = self.revision;
                    let e = self.files.get_mut(&canon).unwrap();
                    if rev > e.verified_at {
                        e.verified_at = rev;
                    }
                    return IncrementalCheckResult {
                        cache_hit: true,
                        early_cutoff: dep_body_only_changed,
                        elapsed_us: t0.elapsed().as_micros() as u64,
                        error_count: e.diagnostics.iter().filter(|d| d.is_error).count(),
                        diagnostics: e.diagnostics.clone(),
                        interface_changed: false,
                        json_diagnostics: e.json_diagnostics.clone(),
                    };
                }
            }
        }

        // Step 2: Cache miss -> read, fingerprint, parse + analyze
        let source = match cached_source {
            Some(s) => s,
            None => match fs::read_to_string(&canon) {
                Ok(s) => s,
                Err(e) => {
                    let d = Diagnostic::new(
                        "E0001",
                        format!("failed to read input file '{}': {}", path.display(), e),
                    );
                    let rendered = d.render(None, Some(path));
                    let json_d = d.to_diagnostic_json(None, Some(path));
                    return IncrementalCheckResult {
                        cache_hit: false,
                        early_cutoff: false,
                        elapsed_us: t0.elapsed().as_micros() as u64,
                        error_count: 1,
                        diagnostics: vec![CachedDiag {
                            code: "E0001".to_string(),
                            rendered,
                            is_error: true,
                        }],
                        interface_changed: true,
                        json_diagnostics: vec![json_d],
                    };
                }
            },
        };
        let fp = cached_fp.unwrap_or_else(|| compute_file_fingerprint(&source));

        let prev_entry = self.files.get(&canon).cloned();
        let content_actually_changed = prev_entry
            .as_ref()
            .map(|e| e.content_hash != fp.content_hash)
            .unwrap_or(true);
        let interface_changed = prev_entry
            .as_ref()
            .map(|e| e.interface_hash != fp.interface_hash)
            .unwrap_or(true);

        self.revision += 1;
        let rev = self.revision;

        let new_changed_at = if content_actually_changed || self_content_changed {
            rev
        } else {
            prev_entry.as_ref().map(|e| e.changed_at).unwrap_or(rev)
        };
        let new_interface_changed_at = if interface_changed {
            rev
        } else {
            prev_entry
                .as_ref()
                .map(|e| e.interface_changed_at)
                .unwrap_or(rev)
        };

        // Run parser + sema + optional strict gate
        let mut parser = CPParser::new(&source);
        let (mut module, mut all_diags) = parser.parse_module_with_recovery();
        let deps = extract_direct_deps(&canon, &module);

        // Ensure every dependency has a baseline entry in QueryDb with interface_changed_at <= rev
        for dep in &deps {
            if !self.files.contains_key(dep) {
                if let (Ok((dm, ds)), Ok(dsrc)) = (stat_file(dep), fs::read_to_string(dep)) {
                    let dfp = compute_file_fingerprint(&dsrc);
                    self.files.insert(
                        dep.clone(),
                        FileEntry {
                            mtime_ns: dm,
                            size: ds,
                            content_hash: dfp.content_hash,
                            interface_hash: dfp.interface_hash,
                            changed_at: rev,
                            interface_changed_at: rev,
                            verified_at: 0,
                            deps: Vec::new(),
                            check_key: String::new(),
                            diagnostics: Vec::new(),
                            json_diagnostics: Vec::new(),
                        },
                    );
                }
            }
        }

        let mut analyzer = Analyzer::new();
        analyzer.strict_raii = strict_raii;
        let _ = analyzer.analyze_module(&mut module);
        all_diags.extend(analyzer.get_diagnostics());
        if strict {
            let strict_diags = crate::strict::collect_strict_diagnostics(&source, &all_diags);
            all_diags.extend(strict_diags);
        }
        crate::diagnostic::mark_cascades(&mut all_diags, Some(&source));

        let mut seen_codes = HashSet::new();
        let cached_diags: Vec<CachedDiag> = all_diags
            .iter()
            .filter(|d| d.cascade_of.is_none())
            .map(|d| {
                let seen = !seen_codes.insert(d.code.clone());
                CachedDiag {
                    code: d.code.clone(),
                    rendered: d.render_dedup(Some(&source), Some(path), seen),
                    is_error: true,
                }
            })
            .collect();

        let json_diagnostics: Vec<DiagnosticJson> = all_diags
            .iter()
            .map(|d| d.to_diagnostic_json(Some(&source), Some(path)))
            .collect();

        let error_count = cached_diags.len();

        let entry = FileEntry {
            mtime_ns,
            size,
            content_hash: fp.content_hash,
            interface_hash: fp.interface_hash,
            changed_at: new_changed_at,
            interface_changed_at: new_interface_changed_at,
            verified_at: rev,
            deps,
            check_key,
            diagnostics: cached_diags.clone(),
            json_diagnostics: json_diagnostics.clone(),
        };
        self.files.insert(canon, entry);

        IncrementalCheckResult {
            cache_hit: false,
            early_cutoff: !interface_changed && content_actually_changed,
            elapsed_us: t0.elapsed().as_micros() as u64,
            error_count,
            diagnostics: cached_diags,
            interface_changed,
            json_diagnostics,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_fingerprint_body_only_change_keeps_interface_hash() {
        let src1 = r#"
// Comment v1
import { foo } from "./bar";

pub fn add(x: i32, y: i32): i32 {
    return x + y;
}

pub struct Counter {
    value: i32,
    pub fn inc(*_): i32 {
        value += 1;
        return value;
    }
}
"#;
        let src2 = r#"
/* Different comment & whitespace */
import { foo } from "./bar";

pub fn add(x: i32, y: i32): i32 {
    let tmp: i32 = x + y;
    return tmp * 1;
}

pub struct Counter {
    value: i32,
    pub fn inc(*_): i32 {
        value = value + 2;
        return value;
    }
}
"#;
        let fp1 = compute_file_fingerprint(src1);
        let fp2 = compute_file_fingerprint(src2);

        assert_ne!(fp1.content_hash, fp2.content_hash);
        assert_eq!(fp1.interface_hash, fp2.interface_hash);
        assert_ne!(fp1.item_hashes.get("add"), fp2.item_hashes.get("add"));
        assert_ne!(
            fp1.item_hashes.get("Counter"),
            fp2.item_hashes.get("Counter")
        );
    }

    #[test]
    fn test_fingerprint_signature_change_invalidates_interface_hash() {
        let src1 = "pub fn add(x: i32, y: i32): i32 { return x + y; }";
        let src2 = "pub fn add(x: i64, y: i64): i64 { return x + y; }";

        let fp1 = compute_file_fingerprint(src1);
        let fp2 = compute_file_fingerprint(src2);

        assert_ne!(fp1.content_hash, fp2.content_hash);
        assert_ne!(fp1.interface_hash, fp2.interface_hash);
    }

    #[test]
    fn test_red_green_early_cutoff_and_signature_invalidation() {
        let dir = std::env::temp_dir().join(format!(
            "cpc_inc_test_{}_{}",
            std::process::id(),
            Instant::now().elapsed().as_nanos()
        ));
        fs::create_dir_all(&dir).unwrap();
        let a_path = dir.join("a.cp");
        let b_path = dir.join("b.cp");

        fs::write(
            &a_path,
            "pub fn add(x: i32, y: i32): i32 {\n    return x + y;\n}\n",
        )
        .unwrap();
        fs::write(
            &b_path,
            "import { add } from \"./a.cp\";\n\npub fn run(): i32 {\n    return add(1, 2);\n}\n",
        )
        .unwrap();

        let mut db = QueryDb::new();

        // 1. Initial check of b.cp -> miss
        let r1 = db.check_file_incremental(&b_path, false, false);
        assert!(!r1.cache_hit);
        assert_eq!(r1.error_count, 0);

        // 2. Immediate re-check -> zero-read GREEN hit
        let r2 = db.check_file_incremental(&b_path, false, false);
        assert!(r2.cache_hit);
        assert_eq!(r2.error_count, 0);

        // 3. Edit ONLY function body of a.cp (make size differ so stat changes immediately)
        fs::write(
            &a_path,
            "pub fn add(x: i32, y: i32): i32 {\n    let sum: i32 = x + y;\n    return sum;\n}\n",
        )
        .unwrap();

        // Downstream b.cp must stay GREEN (early cutoff!)
        let r3 = db.check_file_incremental(&b_path, false, false);
        assert!(
            r3.cache_hit,
            "body-only edit in dep should keep downstream GREEN"
        );
        assert!(r3.early_cutoff, "expected early_cutoff == true");
        assert_eq!(r3.error_count, 0);

        // 4. Edit `pub fn add` signature in a.cp (parameter/return type change)
        fs::write(
            &a_path,
            "pub fn add(x: i64, y: i64): i64 {\n    return x + y;\n}\n",
        )
        .unwrap();

        // Downstream b.cp must automatically turn RED and re-check
        let r4 = db.check_file_incremental(&b_path, false, false);
        assert!(
            !r4.cache_hit,
            "pub fn signature change in dep must invalidate downstream"
        );

        let _ = fs::remove_dir_all(&dir);
    }
}
