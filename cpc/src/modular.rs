use crate::ast::*;
use crate::codegen::Codegen;
use crate::parser::Parser as CPParser;
use crate::resolver::{
    extract_cap_hub_aliases, extract_top_level_zig_pub_names, find_cap_core_file, find_lib_file,
    is_cap_hub_source, is_external_package_source, is_import_used, resolve_cap_hub_target,
    resolve_source_path, scan_cap_hub_members,
};
use crate::sema::Analyzer;
use serde::{Deserialize, Serialize};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet, VecDeque};
use std::fs;
use std::io::{BufRead, BufReader};
use std::path::{Component, Path, PathBuf};
use std::time::Instant;

pub struct ModularOptions<'a> {
    pub entry: &'a Path,
    pub emit_dir: &'a Path,
    pub include_paths: &'a [PathBuf],
    pub beam: bool,
    pub lib: bool,
    pub fuzz: bool,
    pub fuzz_target: Option<String>,
    pub workers: Option<String>,
    pub force: bool,
    pub profile: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
struct CachedFileScan {
    content_hash: u64,
    #[serde(default)]
    interface_hash: u64,
    raw_imports: Vec<String>,
    c_includes: Vec<String>,
    link_libs: Vec<String>,
    link_paths: Vec<String>,
    exported_symbols: Vec<String>,
    reexport_stars: Vec<String>,
    reexport_named: Vec<(String, Vec<String>)>,
    #[serde(default)]
    uses_cap_hub: bool,
    #[serde(default)]
    cap_hub_members: Vec<String>,
    #[serde(default)]
    used_packages: Vec<String>,
}

#[derive(Debug, Default, Serialize, Deserialize)]
struct IncCacheFile {
    version: u32,
    files: HashMap<String, CachedFileScan>,
}

#[derive(Debug, Clone)]
enum ResolvedTarget {
    Std,
    CapHub,
    CpFile(PathBuf),
    ZigFile(PathBuf),
    External(String),
}

struct ModuleNode {
    abs_path: PathBuf,
    rel_zig_path: PathBuf,
    scan: CachedFileScan,
    resolved_edges: Vec<(String, ResolvedTarget)>,
    inc_hash: String,
    is_dirty: bool,
}

#[derive(Default)]
struct ImportedEnv {
    decls: Vec<Decl>,
    vars: Vec<VarDecl>,
    zig_globals: Vec<String>,
    extra_error_sets: Vec<ErrorSetDecl>,
}

pub fn fnv1a64(bytes: &[u8]) -> u64 {
    let mut hash: u64 = 0xcbf29ce484222325;
    for &b in bytes {
        hash ^= b as u64;
        hash = hash.wrapping_mul(0x100000001b3);
    }
    hash
}

fn fnv1a_update(hash: &mut u64, bytes: &[u8]) {
    for &b in bytes {
        *hash ^= b as u64;
        *hash = hash.wrapping_mul(0x100000001b3);
    }
}

fn path_has_component(path: &Path, name: &str) -> bool {
    path.components()
        .any(|c| matches!(c, Component::Normal(s) if s == name))
}

pub fn detect_project_root(entry_abs: &Path) -> PathBuf {
    let entry_dir = entry_abs.parent().unwrap_or(Path::new("."));
    let mut src_parent: Option<PathBuf> = None;

    let mut cur = Some(entry_dir);
    while let Some(dir) = cur {
        if src_parent.is_none() && dir.file_name().map_or(false, |n| n == "src") {
            if let Some(p) = dir.parent() {
                src_parent = Some(p.to_path_buf());
            }
        }
        let cap_json = dir.join("cap.json");
        if cap_json.exists() {
            if let Ok(rel) = entry_abs.strip_prefix(dir) {
                if !path_has_component(rel, "temp") {
                    return dir.to_path_buf();
                }
            }
        }
        cur = dir.parent();
    }

    if let Some(p) = src_parent {
        return p;
    }
    entry_dir.to_path_buf()
}

fn collect_lib_roots(project_root: &Path, include_paths: &[PathBuf]) -> Vec<PathBuf> {
    let mut roots = Vec::new();
    for inc in include_paths {
        if let Ok(canon) = fs::canonicalize(inc) {
            if canon != project_root && !roots.contains(&canon) {
                roots.push(canon);
            }
        }
    }
    for default_dir in &["/data/dev/cp/lib", "/root/.cap/lib"] {
        if let Ok(canon) = fs::canonicalize(default_dir) {
            if canon != project_root && !roots.contains(&canon) {
                roots.push(canon);
            }
        }
    }
    roots
}

fn replace_cp_ext_with_zig(rel: &Path) -> PathBuf {
    let s = rel.to_string_lossy();
    if let Some(stripped) = s.strip_suffix(".cp") {
        PathBuf::from(format!("{}.zig", stripped))
    } else if s.ends_with(".zig") {
        rel.to_path_buf()
    } else {
        rel.with_extension("zig")
    }
}

pub fn map_module_rel_path(abs_path: &Path, project_root: &Path, lib_roots: &[PathBuf]) -> PathBuf {
    for lib_root in lib_roots {
        if let Ok(rel) = abs_path.strip_prefix(lib_root) {
            return PathBuf::from("_lib").join(replace_cp_ext_with_zig(rel));
        }
    }
    if let Ok(rel) = abs_path.strip_prefix(project_root) {
        return replace_cp_ext_with_zig(rel);
    }
    // Check if inside a cap_modules directory
    let comps: Vec<String> = abs_path
        .components()
        .filter_map(|c| match c {
            Component::Normal(s) => Some(s.to_string_lossy().to_string()),
            _ => None,
        })
        .collect();
    if let Some(pos) = comps.iter().rposition(|c| c == "cap_modules") {
        let mut rel = PathBuf::from("_deps");
        for part in &comps[pos + 1..] {
            rel.push(part);
        }
        return replace_cp_ext_with_zig(&rel);
    }
    let hash_short = fnv1a64(abs_path.to_string_lossy().as_bytes()) & 0xffff_ffff;
    let file_name = abs_path
        .file_name()
        .map(|n| n.to_string_lossy().to_string())
        .unwrap_or_else(|| "mod.cp".to_string());
    replace_cp_ext_with_zig(&PathBuf::from(format!(
        "_ext/{:08x}_{}",
        hash_short, file_name
    )))
}

pub fn compute_zig_import_rel(from_zig_rel: &Path, to_zig_rel: &Path) -> String {
    let from_dir = from_zig_rel.parent().unwrap_or(Path::new(""));
    let from_comps: Vec<_> = from_dir
        .components()
        .filter(|c| matches!(c, Component::Normal(_)))
        .collect();
    let to_comps: Vec<_> = to_zig_rel
        .components()
        .filter(|c| matches!(c, Component::Normal(_)))
        .collect();

    let mut common = 0usize;
    while common < from_comps.len()
        && common < to_comps.len()
        && from_comps[common] == to_comps[common]
    {
        common += 1;
    }

    let mut parts: Vec<String> = Vec::new();
    for _ in common..from_comps.len() {
        parts.push("..".to_string());
    }
    for comp in &to_comps[common..] {
        if let Component::Normal(os) = comp {
            parts.push(os.to_string_lossy().to_string());
        }
    }
    let joined = parts.join("/");
    if joined.starts_with("../") || joined.starts_with("./") {
        joined
    } else {
        format!("./{}", joined)
    }
}

fn resolve_modular_import(
    importer_abs: &Path,
    source: &str,
    include_paths: &[PathBuf],
) -> ResolvedTarget {
    if source == "std" {
        return ResolvedTarget::Std;
    }
    if is_cap_hub_source(source) {
        return ResolvedTarget::CapHub;
    }
    if source.ends_with(".zig")
        && (source.starts_with("./") || source.starts_with("../") || source.starts_with('/'))
    {
        let candidate = importer_abs.parent().unwrap_or(Path::new(".")).join(source);
        if let Ok(canon) = fs::canonicalize(&candidate) {
            return ResolvedTarget::ZigFile(canon);
        }
    }
    if let Some(p) = resolve_source_path(importer_abs, source, include_paths) {
        if let Ok(canon) = fs::canonicalize(&p) {
            return ResolvedTarget::CpFile(canon);
        }
        return ResolvedTarget::CpFile(p);
    }
    ResolvedTarget::External(source.to_string())
}

fn extract_pragma_arg(line: &str, prefix: &str) -> Option<String> {
    let rest = line.strip_prefix(prefix)?;
    let end = rest.find('"')?;
    Some(rest[..end].to_string())
}

fn extract_zig_pub_names(zig_code: &str, out: &mut Vec<String>) {
    for line in zig_code.lines() {
        let trimmed = line.trim();
        let Some(stripped) = trimmed.strip_prefix("pub ") else {
            continue;
        };
        let stripped = stripped.trim_start();
        let rest_opt = stripped
            .strip_prefix("const ")
            .or_else(|| stripped.strip_prefix("var "))
            .or_else(|| stripped.strip_prefix("fn "))
            .or_else(|| stripped.strip_prefix("inline fn "))
            .or_else(|| stripped.strip_prefix("extern fn "))
            .or_else(|| stripped.strip_prefix("extern \"c\" fn "));
        if let Some(rest) = rest_opt {
            if let Some(name) = rest.split(&[' ', ':', '=', '(', '<'][..]).next() {
                let name = name.trim();
                if !name.is_empty() && !out.contains(&name.to_string()) {
                    out.push(name.to_string());
                }
            }
        }
    }
}

fn scan_cp_module(path: &Path, raw_bytes: &[u8]) -> anyhow::Result<(CachedFileScan, Module)> {
    let code = String::from_utf8(raw_bytes.to_vec())
        .map_err(|e| anyhow::anyhow!("Invalid UTF-8 in {}: {}", path.display(), e))?;
    let fp = crate::incremental::compute_file_fingerprint(&code);
    let content_hash = fp.content_hash;
    let interface_hash = fp.interface_hash;

    let mut parser = CPParser::new(&code);
    let (module, p_diags) = parser.parse_module_with_recovery();
    if !p_diags.is_empty() {
        let rendered = p_diags
            .iter()
            .map(|d| d.render(Some(&code), Some(path)))
            .collect::<Vec<_>>()
            .join("\n");
        return Err(anyhow::anyhow!("{}", rendered));
    }

    let mut raw_imports = Vec::new();
    let mut used_packages = Vec::new();
    let mut c_includes = Vec::new();
    let mut link_libs = Vec::new();
    let mut link_paths = Vec::new();
    let mut exported_symbols = Vec::new();
    let mut reexport_stars = Vec::new();
    let mut reexport_named = Vec::new();
    let referenced_idents = crate::ast_visitor::collect_module_referenced_idents(&module);

    for line in code.lines() {
        let trimmed = line.trim();
        if let Some(comment) = trimmed.strip_prefix("//") {
            let c = comment.trim_start();
            if let Some(p) = extract_pragma_arg(c, "@linkPath(\"") {
                if !link_paths.contains(&p) {
                    link_paths.push(p);
                }
            } else if let Some(l) = extract_pragma_arg(c, "@linkLib(\"")
                .or_else(|| extract_pragma_arg(c, "@linkLibrary(\""))
            {
                if !link_libs.contains(&l) {
                    link_libs.push(l);
                }
            } else if let Some(h) = extract_pragma_arg(c, "@cInclude(\"") {
                if !c_includes.contains(&h) {
                    c_includes.push(h);
                }
            }
        }
    }

    let push_sym = |out: &mut Vec<String>, s: &str| {
        if !s.is_empty() && !out.contains(&s.to_string()) {
            out.push(s.to_string());
        }
    };

    for item in &module.body {
        match item {
            ModuleItem::Import(imp) => {
                if is_external_package_source(&imp.source) {
                    if !is_import_used(imp, &referenced_idents) {
                        continue;
                    }
                    if !used_packages.contains(&imp.source) {
                        used_packages.push(imp.source.clone());
                    }
                } else if imp.source.starts_with("cap:") && is_import_used(imp, &referenced_idents)
                {
                    if !used_packages.contains(&imp.source) {
                        used_packages.push(imp.source.clone());
                    }
                }
                if !raw_imports.contains(&imp.source) {
                    raw_imports.push(imp.source.clone());
                }
            }
            ModuleItem::Export(exp) => {
                if let Some(src) = &exp.source {
                    if is_external_package_source(src) || src.starts_with("cap:") {
                        if !used_packages.contains(src) {
                            used_packages.push(src.clone());
                        }
                    }
                    if !raw_imports.contains(src) {
                        raw_imports.push(src.clone());
                    }
                    if exp.specifiers.is_empty() {
                        if !reexport_stars.contains(src) {
                            reexport_stars.push(src.clone());
                        }
                    } else {
                        let specs: Vec<String> = exp
                            .specifiers
                            .iter()
                            .map(|s| s.exported.sym.clone())
                            .collect();
                        for s in &specs {
                            push_sym(&mut exported_symbols, s);
                        }
                        reexport_named.push((src.clone(), specs));
                    }
                } else {
                    for s in &exp.specifiers {
                        push_sym(&mut exported_symbols, &s.exported.sym);
                    }
                }
            }
            ModuleItem::Decl(decl) => match decl {
                Decl::Func(f) => push_sym(&mut exported_symbols, &f.ident.sym),
                Decl::Class(c) => {
                    if !c.meta.iter().any(|m| m.name.sym == "c") || c.is_pub {
                        push_sym(&mut exported_symbols, &c.ident.sym);
                    }
                }
                Decl::Enum(e) => push_sym(&mut exported_symbols, &e.ident.sym),
                Decl::Trait(t) => push_sym(&mut exported_symbols, &t.ident.sym),
                Decl::ErrorSet(es) => push_sym(&mut exported_symbols, &es.ident.sym),
                Decl::TypeAlias(ta) if ta.is_pub => push_sym(&mut exported_symbols, &ta.ident.sym),
                Decl::CInclude(ci) => {
                    if !c_includes.contains(&ci.header) {
                        c_includes.push(ci.header.clone());
                    }
                }
                _ => {}
            },
            ModuleItem::Stmt(Stmt::Var(v)) => {
                if v.is_pub || v.is_extern {
                    if let Pattern::Ident(id) = &v.pat {
                        push_sym(&mut exported_symbols, &id.sym);
                    }
                }
            }
            ModuleItem::Stmt(Stmt::Expr(Expr::Zig(z))) => {
                extract_zig_pub_names(&z.code, &mut exported_symbols);
            }
            _ => {}
        }
    }

    let (uses_cap_hub, cap_aliases, cap_named_specs) = extract_cap_hub_aliases(&module);
    let mut cap_hub_members: Vec<String> = Vec::new();
    if uses_cap_hub {
        let mut mem_set = scan_cap_hub_members(&code, &cap_aliases);
        for sp in cap_named_specs {
            if resolve_cap_hub_target(&sp).is_some() {
                mem_set.insert(sp);
            }
        }
        cap_hub_members = mem_set.into_iter().collect();
    }

    let scan = CachedFileScan {
        content_hash,
        interface_hash,
        raw_imports,
        c_includes,
        link_libs,
        link_paths,
        exported_symbols,
        reexport_stars,
        reexport_named,
        uses_cap_hub,
        cap_hub_members,
        used_packages,
    };
    Ok((scan, module))
}

fn read_first_line(path: &Path) -> Option<String> {
    let file = fs::File::open(path).ok()?;
    let mut reader = BufReader::new(file);
    let mut line = String::new();
    reader.read_line(&mut line).ok()?;
    Some(line.trim_end_matches(&['\r', '\n'][..]).to_string())
}

fn check_parallel_cap_json(project_root: &Path) -> bool {
    let p = project_root.join("cap.json");
    if let Ok(content) = fs::read_to_string(p) {
        return content.contains("\"mode\": \"parallel\"")
            || content.contains("\"mode\":\"parallel\"");
    }
    false
}

fn hash_dep_interface_transitive(
    dep_path: &Path,
    nodes: &HashMap<PathBuf, ModuleNode>,
    visited: &mut HashSet<PathBuf>,
    h: &mut u64,
) {
    if !visited.insert(dep_path.to_path_buf()) {
        return;
    }
    let Some(dep_node) = nodes.get(dep_path) else {
        return;
    };
    fnv1a_update(h, &dep_node.scan.interface_hash.to_le_bytes());
    for sym in &dep_node.scan.exported_symbols {
        fnv1a_update(h, sym.as_bytes());
        fnv1a_update(h, &[0x1e]);
    }
    if !dep_node.scan.reexport_stars.is_empty() || !dep_node.scan.reexport_named.is_empty() {
        for star_src in &dep_node.scan.reexport_stars {
            if let Some((_, ResolvedTarget::CpFile(target_abs))) =
                dep_node.resolved_edges.iter().find(|(s, _)| s == star_src)
            {
                hash_dep_interface_transitive(target_abs, nodes, visited, h);
            }
        }
        for (named_src, syms) in &dep_node.scan.reexport_named {
            for sym in syms {
                fnv1a_update(h, sym.as_bytes());
                fnv1a_update(h, &[0x1d]);
            }
            if let Some((_, ResolvedTarget::CpFile(target_abs))) =
                dep_node.resolved_edges.iter().find(|(s, _)| s == named_src)
            {
                hash_dep_interface_transitive(target_abs, nodes, visited, h);
            }
        }
    }
}

fn compute_module_inc_hash(
    scan: &CachedFileScan,
    resolved_edges: &[(String, ResolvedTarget)],
    nodes: &HashMap<PathBuf, ModuleNode>,
    mounted_cap_ns: &BTreeMap<String, PathBuf>,
    is_entry: bool,
    is_parallel_entry: bool,
    opts: &ModularOptions,
) -> String {
    let mut h: u64 = 0xcbf29ce484222325;
    if is_entry {
        fnv1a_update(&mut h, b"cpc-modular-v6:");
    } else {
        fnv1a_update(&mut h, b"cpc-modular-v6-sub:");
    }
    fnv1a_update(&mut h, env!("CARGO_PKG_VERSION").as_bytes());
    fnv1a_update(
        &mut h,
        &[
            is_entry as u8,
            is_parallel_entry as u8,
            opts.beam as u8,
            opts.lib as u8,
            opts.fuzz as u8,
        ],
    );
    if let Some(ref ft) = opts.fuzz_target {
        fnv1a_update(&mut h, ft.as_bytes());
    }
    fnv1a_update(&mut h, b"profile:");
    fnv1a_update(&mut h, opts.profile.as_bytes());
    if is_entry {
        if let Some(ref w) = opts.workers {
            fnv1a_update(&mut h, b"workers:");
            fnv1a_update(&mut h, w.as_bytes());
        }
    }
    // Own module uses full content_hash; dependencies use interface_hash (Red-Green early cutoff).
    fnv1a_update(&mut h, &scan.content_hash.to_le_bytes());
    for (raw, target) in resolved_edges {
        fnv1a_update(&mut h, raw.as_bytes());
        fnv1a_update(&mut h, b"->");
        match target {
            ResolvedTarget::Std => fnv1a_update(&mut h, b"std"),
            ResolvedTarget::CapHub => {
                fnv1a_update(&mut h, b"cap_hub");
                for ns in &scan.cap_hub_members {
                    fnv1a_update(&mut h, ns.as_bytes());
                    if let Some(sub_abs) = mounted_cap_ns.get(ns) {
                        let mut vis = HashSet::new();
                        hash_dep_interface_transitive(sub_abs, nodes, &mut vis, &mut h);
                    }
                }
            }
            ResolvedTarget::CpFile(p) => {
                fnv1a_update(&mut h, p.to_string_lossy().as_bytes());
                let mut vis = HashSet::new();
                hash_dep_interface_transitive(p, nodes, &mut vis, &mut h);
            }
            ResolvedTarget::ZigFile(p) => {
                fnv1a_update(&mut h, p.to_string_lossy().as_bytes());
                if let Ok(bytes) = fs::read(p) {
                    fnv1a_update(&mut h, &fnv1a64(&bytes).to_le_bytes());
                }
            }
            ResolvedTarget::External(s) => fnv1a_update(&mut h, s.as_bytes()),
        }
        fnv1a_update(&mut h, b";");
    }
    format!("{:016x}", h)
}

fn collect_transitive_exports(
    mod_path: &Path,
    nodes: &HashMap<PathBuf, ModuleNode>,
    visited: &mut HashSet<PathBuf>,
    out: &mut Vec<String>,
) {
    if !visited.insert(mod_path.to_path_buf()) {
        return;
    }
    let Some(node) = nodes.get(mod_path) else {
        return;
    };
    for sym in &node.scan.exported_symbols {
        if !out.contains(sym) {
            out.push(sym.clone());
        }
    }
    for star_src in &node.scan.reexport_stars {
        if let Some((_, ResolvedTarget::CpFile(target_abs))) =
            node.resolved_edges.iter().find(|(s, _)| s == star_src)
        {
            collect_transitive_exports(target_abs, nodes, visited, out);
        }
    }
}

fn get_or_parse_module<'a>(
    abs_path: &Path,
    parsed_modules: &'a mut HashMap<PathBuf, Module>,
) -> anyhow::Result<&'a Module> {
    if !parsed_modules.contains_key(abs_path) {
        let raw = fs::read(abs_path)?;
        let (_, module) = scan_cp_module(abs_path, &raw)?;
        parsed_modules.insert(abs_path.to_path_buf(), module);
    }
    Ok(parsed_modules.get(abs_path).unwrap())
}

fn decl_name(d: &Decl) -> Option<&str> {
    match d {
        Decl::Func(f) => Some(f.ident.sym.as_str()),
        Decl::Class(c) => Some(c.ident.sym.as_str()),
        Decl::Enum(e) => Some(e.ident.sym.as_str()),
        Decl::Trait(t) => Some(t.ident.sym.as_str()),
        Decl::ErrorSet(es) => Some(es.ident.sym.as_str()),
        Decl::TypeAlias(ta) => Some(ta.ident.sym.as_str()),
        Decl::Dec(dec) => Some(dec.ident.sym.as_str()),
        Decl::Macro(m) => Some(m.ident.sym.as_str()),
        Decl::Meta(m) => Some(m.ident.sym.as_str()),
        _ => None,
    }
}

fn set_decl_name(d: &mut Decl, name: String) {
    match d {
        Decl::Func(f) => f.ident.sym = name,
        Decl::Class(c) => c.ident.sym = name,
        Decl::Enum(e) => e.ident.sym = name,
        Decl::Trait(t) => t.ident.sym = name,
        Decl::ErrorSet(es) => es.ident.sym = name,
        Decl::TypeAlias(ta) => ta.ident.sym = name,
        Decl::Dec(dec) => dec.ident.sym = name,
        Decl::Macro(m) => m.ident.sym = name,
        Decl::Meta(m) => m.ident.sym = name,
        _ => {}
    }
}

fn collect_exported_env_from_module(
    target_abs: &Path,
    wanted_names: Option<&HashSet<String>>,
    nodes: &HashMap<PathBuf, ModuleNode>,
    parsed_modules: &mut HashMap<PathBuf, Module>,
    visited: &mut HashSet<(PathBuf, Option<Vec<String>>)>,
    env: &mut ImportedEnv,
) -> anyhow::Result<()> {
    let key = (
        target_abs.to_path_buf(),
        wanted_names.map(|w| {
            let mut v: Vec<String> = w.iter().cloned().collect();
            v.sort();
            v
        }),
    );
    if !visited.insert(key) {
        return Ok(());
    }
    let module = get_or_parse_module(target_abs, parsed_modules)?.clone();
    let allow = |name: &str| wanted_names.map_or(true, |w| w.contains(name));

    for item in &module.body {
        match item {
            ModuleItem::Decl(d) => {
                if let Some(n) = decl_name(d) {
                    if allow(n) {
                        env.decls.push(d.clone());
                    } else if let Decl::ErrorSet(es) = d {
                        env.extra_error_sets.push(es.clone());
                    }
                }
            }
            ModuleItem::Stmt(Stmt::Var(v)) => {
                if let Pattern::Ident(id) = &v.pat {
                    if allow(&id.sym) {
                        env.vars.push((**v).clone());
                    }
                }
            }
            ModuleItem::Stmt(Stmt::Expr(Expr::Zig(z))) => {
                let mut names = Vec::new();
                extract_zig_pub_names(&z.code, &mut names);
                for n in names {
                    if allow(&n) {
                        env.zig_globals.push(n);
                    }
                }
            }
            ModuleItem::Export(exp) => {
                if let Some(src) = &exp.source {
                    if let Some(node) = nodes.get(target_abs) {
                        if let Some((_, ResolvedTarget::CpFile(sub_abs))) =
                            node.resolved_edges.iter().find(|(s, _)| s == src)
                        {
                            if exp.specifiers.is_empty() {
                                collect_exported_env_from_module(
                                    sub_abs,
                                    wanted_names,
                                    nodes,
                                    parsed_modules,
                                    visited,
                                    env,
                                )?;
                            } else {
                                let mut sub_wanted = HashSet::new();
                                let mut local_to_exported: HashMap<String, Vec<String>> =
                                    HashMap::new();
                                let mut has_renames = false;
                                for sp in &exp.specifiers {
                                    if allow(&sp.exported.sym) {
                                        sub_wanted.insert(sp.local.sym.clone());
                                        local_to_exported
                                            .entry(sp.local.sym.clone())
                                            .or_default()
                                            .push(sp.exported.sym.clone());
                                        if sp.exported.sym != sp.local.sym {
                                            has_renames = true;
                                        }
                                    }
                                }
                                if !sub_wanted.is_empty() {
                                    if !has_renames {
                                        collect_exported_env_from_module(
                                            sub_abs,
                                            Some(&sub_wanted),
                                            nodes,
                                            parsed_modules,
                                            visited,
                                            env,
                                        )?;
                                    } else {
                                        let mut sub_env = ImportedEnv::default();
                                        let mut sub_visited = HashSet::new();
                                        collect_exported_env_from_module(
                                            sub_abs,
                                            Some(&sub_wanted),
                                            nodes,
                                            parsed_modules,
                                            &mut sub_visited,
                                            &mut sub_env,
                                        )?;
                                        for d in sub_env.decls {
                                            if let Some(orig) = decl_name(&d) {
                                                if let Some(aliases) = local_to_exported.get(orig) {
                                                    for alias in aliases {
                                                        if alias == orig {
                                                            env.decls.push(d.clone());
                                                        } else {
                                                            let mut renamed = d.clone();
                                                            set_decl_name(
                                                                &mut renamed,
                                                                alias.clone(),
                                                            );
                                                            env.decls.push(renamed);
                                                        }
                                                    }
                                                } else {
                                                    env.decls.push(d);
                                                }
                                            } else {
                                                env.decls.push(d);
                                            }
                                        }
                                        for v in sub_env.vars {
                                            if let Pattern::Ident(ref id) = v.pat {
                                                if let Some(aliases) =
                                                    local_to_exported.get(&id.sym)
                                                {
                                                    for alias in aliases {
                                                        if alias == &id.sym {
                                                            env.vars.push(v.clone());
                                                        } else {
                                                            let mut renamed = v.clone();
                                                            if let Pattern::Ident(ref mut rid) =
                                                                renamed.pat
                                                            {
                                                                rid.sym = alias.clone();
                                                            }
                                                            env.vars.push(renamed);
                                                        }
                                                    }
                                                } else {
                                                    env.vars.push(v);
                                                }
                                            } else {
                                                env.vars.push(v);
                                            }
                                        }
                                        for zg in sub_env.zig_globals {
                                            if let Some(aliases) = local_to_exported.get(&zg) {
                                                for alias in aliases {
                                                    env.zig_globals.push(alias.clone());
                                                }
                                            } else {
                                                env.zig_globals.push(zg);
                                            }
                                        }
                                        for es in sub_env.extra_error_sets {
                                            if let Some(aliases) =
                                                local_to_exported.get(&es.ident.sym)
                                            {
                                                for alias in aliases {
                                                    if alias == &es.ident.sym {
                                                        env.extra_error_sets.push(es.clone());
                                                    } else {
                                                        let mut renamed = es.clone();
                                                        renamed.ident.sym = alias.clone();
                                                        env.extra_error_sets.push(renamed);
                                                    }
                                                }
                                            } else {
                                                env.extra_error_sets.push(es);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            _ => {}
        }
    }
    Ok(())
}

fn populate_codegen_from_env(codegen: &mut Codegen, env: &ImportedEnv) {
    for decl in &env.decls {
        match decl {
            Decl::Func(f) => {
                codegen.modular_imported_symbols.insert(f.ident.sym.clone());
                codegen.fn_sigs.insert(f.ident.sym.clone(), f.clone());
            }
            Decl::Class(c) => {
                codegen.modular_imported_symbols.insert(c.ident.sym.clone());
                if (c.is_ref || c.meta.iter().any(|m| m.name.sym == "ref"))
                    && !c.meta.iter().any(|m| m.name.sym == "value")
                {
                    codegen.ref_classes.insert(c.ident.sym.clone());
                }
                if c.is_union || c.meta.iter().any(|m| m.name.sym == "value") {
                    codegen.value_classes.insert(c.ident.sym.clone());
                }
                codegen.class_defs.insert(c.ident.sym.clone(), c.clone());
            }
            Decl::Enum(e) => {
                codegen.modular_imported_symbols.insert(e.ident.sym.clone());
                codegen.enum_defs.insert(e.ident.sym.clone(), e.clone());
            }
            Decl::ErrorSet(es) => {
                codegen
                    .modular_imported_symbols
                    .insert(es.ident.sym.clone());
                codegen
                    .error_sets
                    .insert(es.ident.sym.clone(), es.variants.clone());
                if !es.unions.is_empty() || es.variants.is_empty() {
                    codegen.open_error_sets.insert(es.ident.sym.clone());
                }
            }
            Decl::Trait(t) => {
                codegen.modular_imported_symbols.insert(t.ident.sym.clone());
                codegen.trait_defs.insert(t.ident.sym.clone(), t.clone());
            }
            Decl::TypeAlias(ta) => {
                codegen
                    .modular_imported_symbols
                    .insert(ta.ident.sym.clone());
                codegen
                    .type_aliases
                    .insert(ta.ident.sym.clone(), ta.clone());
            }
            Decl::Dec(d) => {
                codegen.dec_defs.insert(d.ident.sym.clone(), d.clone());
            }
            _ => {}
        }
    }
    for v in &env.vars {
        if let Pattern::Ident(id) = &v.pat {
            codegen.modular_imported_symbols.insert(id.sym.clone());
            if let Some(ty) = &v.ty {
                codegen.var_cp_types.insert(id.sym.clone(), ty.clone());
                codegen.global_var_types.insert(id.sym.clone(), ty.clone());
            }
            if v.kind == VarDeclKind::Const {
                if let Some(init) = &v.init {
                    codegen.record_std_or_testing_alias(&id.sym, init);
                }
                if let Some(Expr::Zig(z)) = &v.init {
                    let trimmed = z.code.trim_start();
                    if let Some(rest) = trimmed.strip_prefix("error") {
                        if rest.starts_with('{') || rest.starts_with(char::is_whitespace) {
                            codegen.error_sets.insert(id.sym.clone(), Vec::new());
                            codegen.open_error_sets.insert(id.sym.clone());
                        }
                    }
                }
            }
            if !v.is_extern
                && v.kind == VarDeclKind::Const
                && id
                    .sym
                    .chars()
                    .next()
                    .map_or(false, |c| c.is_ascii_uppercase())
            {
                codegen.value_classes.insert(id.sym.clone());
            }
        }
    }
    for zg in &env.zig_globals {
        codegen.value_classes.insert(zg.clone());
    }
    for es in &env.extra_error_sets {
        codegen
            .error_sets
            .entry(es.ident.sym.clone())
            .or_insert_with(|| es.variants.clone());
        if !es.unions.is_empty() || es.variants.is_empty() {
            codegen.open_error_sets.insert(es.ident.sym.clone());
        }
    }
}

fn collect_type_refs_from_sym(sym: &str, out: &mut HashSet<String>) {
    for tok in sym.split(|c: char| {
        matches!(
            c,
            '<' | '>' | '(' | ')' | ',' | ' ' | '\t' | ':' | '?' | '!' | '*' | '&' | '[' | ']'
        )
    }) {
        let tok = tok.trim();
        if tok.is_empty() || tok.contains('.') {
            continue;
        }
        if matches!(
            tok,
            "u8" | "i8"
                | "u16"
                | "i16"
                | "i32"
                | "u32"
                | "i64"
                | "u64"
                | "i128"
                | "u128"
                | "isize"
                | "usize"
                | "f16"
                | "f32"
                | "f64"
                | "f80"
                | "f128"
                | "bool"
                | "void"
                | "string"
                | "any"
                | "anytype"
                | "anyerror"
                | "anyopaque"
                | "type"
                | "Self"
                | "this"
                | "const"
                | "c_int"
                | "c_uint"
                | "c_short"
                | "c_ushort"
                | "c_long"
                | "c_ulong"
                | "c_char"
                | "c_uchar"
        ) {
            continue;
        }
        if tok.chars().all(|c| c.is_ascii_digit()) {
            continue;
        }
        out.insert(tok.to_string());
    }
}

fn collect_type_refs_from_error_type(et: &ErrorType, out: &mut HashSet<String>) {
    match et {
        ErrorType::Named(id) | ErrorType::BoxDyn(id) => collect_type_refs_from_sym(&id.sym, out),
        ErrorType::Union(ids) => {
            for id in ids {
                collect_type_refs_from_sym(&id.sym, out);
            }
        }
        ErrorType::AnonSet(_) | ErrorType::DefaultError | ErrorType::AnyErr => {}
    }
}

fn collect_type_refs_from_type(ty: &Type, out: &mut HashSet<String>) {
    match ty {
        Type::Ref(id) | Type::BoxDyn(id) | Type::BareDyn(id) => {
            collect_type_refs_from_sym(&id.sym, out);
        }
        Type::Array(inner)
        | Type::FixedArray(inner, _)
        | Type::Set(inner)
        | Type::ErrorUnion(inner)
        | Type::Optional(inner)
        | Type::BorrowType { inner, .. }
        | Type::Shared(inner)
        | Type::RawPtr { inner, .. }
        | Type::ManyRawPtr(inner)
        | Type::CPtr(inner)
        | Type::SentinelPtr(inner, _)
        | Type::SentinelSlice(inner, _)
        | Type::Aligned { inner, .. } => {
            collect_type_refs_from_type(inner, out);
        }
        Type::Map(k, v) | Type::Dict(k, v) => {
            collect_type_refs_from_type(k, out);
            collect_type_refs_from_type(v, out);
        }
        Type::Tuple(elems) => {
            for e in elems {
                collect_type_refs_from_type(e, out);
            }
        }
        Type::Object(fields) => {
            for f in fields {
                collect_type_refs_from_type(&f.ty, out);
            }
        }
        Type::Fn(params, ret) | Type::CFn(params, ret) => {
            for p in params {
                collect_type_refs_from_type(p, out);
            }
            collect_type_refs_from_type(ret, out);
        }
        Type::ResultType { ok, err } => {
            collect_type_refs_from_type(ok, out);
            collect_type_refs_from_error_type(err, out);
        }
        Type::Conditional(_, t1, t2) => {
            collect_type_refs_from_type(t1, out);
            collect_type_refs_from_type(t2, out);
        }
        _ => {}
    }
}

fn collect_type_refs_from_decl(decl: &Decl, out: &mut HashSet<String>) {
    match decl {
        Decl::Func(f) => {
            for p in &f.params {
                collect_type_refs_from_type(&p.ty, out);
            }
            if let Some(rt) = &f.return_type {
                collect_type_refs_from_type(rt, out);
            }
        }
        Decl::Class(c) => {
            for f in &c.fields {
                collect_type_refs_from_type(&f.ty, out);
            }
            for m in &c.methods {
                for p in &m.params {
                    collect_type_refs_from_type(&p.ty, out);
                }
                if let Some(rt) = &m.return_type {
                    collect_type_refs_from_type(rt, out);
                }
            }
            for imp in &c.implements {
                collect_type_refs_from_sym(&imp.sym, out);
            }
            if let Some(ext) = &c.extends {
                collect_type_refs_from_sym(&ext.sym, out);
            }
            for nc in &c.nested_classes {
                collect_type_refs_from_decl(&Decl::Class(nc.clone()), out);
            }
        }
        Decl::Enum(e) => {
            if let Some(tt) = &e.tag_type {
                collect_type_refs_from_type(tt, out);
            }
            for v in &e.variants {
                if let Some(tty) = &v.tuple_type {
                    collect_type_refs_from_type(tty, out);
                }
                if let Some(fields) = &v.fields {
                    for f in fields {
                        collect_type_refs_from_type(&f.ty, out);
                    }
                }
                if let Some(fe) = &v.from_err {
                    collect_type_refs_from_sym(&fe.sym, out);
                }
            }
            for m in &e.methods {
                for p in &m.params {
                    collect_type_refs_from_type(&p.ty, out);
                }
                if let Some(rt) = &m.return_type {
                    collect_type_refs_from_type(rt, out);
                }
            }
        }
        Decl::TypeAlias(ta) => {
            collect_type_refs_from_type(&ta.target_ty, out);
        }
        Decl::ErrorSet(es) => {
            for u in &es.unions {
                collect_type_refs_from_sym(u, out);
            }
        }
        Decl::Trait(t) => {
            for m in &t.methods {
                for p in &m.params {
                    collect_type_refs_from_type(&p.ty, out);
                }
                if let Some(rt) = &m.return_type {
                    collect_type_refs_from_type(rt, out);
                }
            }
        }
        _ => {}
    }
}

fn is_type_level_decl(d: &Decl) -> bool {
    matches!(
        d,
        Decl::Class(_) | Decl::Enum(_) | Decl::TypeAlias(_) | Decl::ErrorSet(_) | Decl::Trait(_)
    )
}

fn resolve_cp_edge_any(
    from_abs: &Path,
    source: &str,
    nodes_opt: Option<&HashMap<PathBuf, ModuleNode>>,
    include_paths: &[PathBuf],
) -> Option<PathBuf> {
    if let Some(nodes) = nodes_opt {
        if let Some(node) = nodes.get(from_abs) {
            if let Some((_, ResolvedTarget::CpFile(sub_abs))) =
                node.resolved_edges.iter().find(|(s, _)| s == source)
            {
                return Some(sub_abs.clone());
            }
        }
    }
    if source == "std" || source.ends_with(".zig") || is_cap_hub_source(source) {
        return None;
    }
    resolve_source_path(from_abs, source, include_paths)
        .and_then(|p| fs::canonicalize(&p).ok().or(Some(p)))
}

fn collect_exported_env_any(
    target_abs: &Path,
    wanted_names: Option<&HashSet<String>>,
    nodes_opt: Option<&HashMap<PathBuf, ModuleNode>>,
    include_paths: &[PathBuf],
    parsed_modules: &mut HashMap<PathBuf, Module>,
    visited: &mut HashSet<(PathBuf, Option<Vec<String>>)>,
    env: &mut ImportedEnv,
) -> anyhow::Result<()> {
    if let Some(nodes) = nodes_opt {
        if nodes.contains_key(target_abs) {
            return collect_exported_env_from_module(
                target_abs,
                wanted_names,
                nodes,
                parsed_modules,
                visited,
                env,
            );
        }
    }
    let key = (
        target_abs.to_path_buf(),
        wanted_names.map(|w| {
            let mut v: Vec<String> = w.iter().cloned().collect();
            v.sort();
            v
        }),
    );
    if !visited.insert(key) {
        return Ok(());
    }
    let module = get_or_parse_module(target_abs, parsed_modules)?.clone();
    let allow = |name: &str| wanted_names.map_or(true, |w| w.contains(name));

    for item in &module.body {
        match item {
            ModuleItem::Decl(d) => {
                if let Some(n) = decl_name(d) {
                    if allow(n) {
                        env.decls.push(d.clone());
                    } else if let Decl::ErrorSet(es) = d {
                        env.extra_error_sets.push(es.clone());
                    }
                }
            }
            ModuleItem::Stmt(Stmt::Var(v)) => {
                if let Pattern::Ident(id) = &v.pat {
                    if allow(&id.sym) {
                        env.vars.push((**v).clone());
                    }
                }
            }
            ModuleItem::Export(exp) => {
                if let Some(src) = &exp.source {
                    if let Some(sub_abs) =
                        resolve_cp_edge_any(target_abs, src, nodes_opt, include_paths)
                    {
                        if exp.specifiers.is_empty() {
                            let _ = collect_exported_env_any(
                                &sub_abs,
                                wanted_names,
                                nodes_opt,
                                include_paths,
                                parsed_modules,
                                visited,
                                env,
                            );
                        } else {
                            let mut sub_wanted = HashSet::new();
                            let mut local_to_exported: HashMap<String, Vec<String>> =
                                HashMap::new();
                            let mut has_renames = false;
                            for sp in &exp.specifiers {
                                if allow(&sp.exported.sym) {
                                    sub_wanted.insert(sp.local.sym.clone());
                                    local_to_exported
                                        .entry(sp.local.sym.clone())
                                        .or_default()
                                        .push(sp.exported.sym.clone());
                                    if sp.exported.sym != sp.local.sym {
                                        has_renames = true;
                                    }
                                }
                            }
                            if !sub_wanted.is_empty() {
                                if !has_renames {
                                    let _ = collect_exported_env_any(
                                        &sub_abs,
                                        Some(&sub_wanted),
                                        nodes_opt,
                                        include_paths,
                                        parsed_modules,
                                        visited,
                                        env,
                                    );
                                } else {
                                    let mut sub_env = ImportedEnv::default();
                                    let mut sub_visited = HashSet::new();
                                    let _ = collect_exported_env_any(
                                        &sub_abs,
                                        Some(&sub_wanted),
                                        nodes_opt,
                                        include_paths,
                                        parsed_modules,
                                        &mut sub_visited,
                                        &mut sub_env,
                                    );
                                    for d in sub_env.decls {
                                        if let Some(orig) = decl_name(&d) {
                                            if let Some(aliases) = local_to_exported.get(orig) {
                                                for alias in aliases {
                                                    if alias == orig {
                                                        env.decls.push(d.clone());
                                                    } else {
                                                        let mut renamed = d.clone();
                                                        set_decl_name(&mut renamed, alias.clone());
                                                        env.decls.push(renamed);
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            _ => {}
        }
    }
    Ok(())
}

/// Collects transitive type-level declarations (`class`/`struct`, `enum`, `type`, `err`, `trait`)
/// referenced in the signatures of directly imported declarations (e.g. `OwnedBytes` and
/// `RaiiColError` referenced in `pub fn dumpModule(...): RaiiColError!OwnedBytes`) even when
/// the current module did not directly import those types.
fn collect_transitive_type_metadata(
    seed_modules: &[PathBuf],
    imported_env: &ImportedEnv,
    nodes_opt: Option<&HashMap<PathBuf, ModuleNode>>,
    include_paths: &[PathBuf],
    parsed_modules: &mut HashMap<PathBuf, Module>,
) -> Vec<Decl> {
    let mut known_types: HashSet<String> = HashSet::new();
    for d in &imported_env.decls {
        if is_type_level_decl(d) {
            if let Some(n) = decl_name(d) {
                known_types.insert(n.to_string());
            }
        }
    }
    for es in &imported_env.extra_error_sets {
        known_types.insert(es.ident.sym.clone());
    }

    let mut initial_needed: HashSet<String> = HashSet::new();
    for d in &imported_env.decls {
        collect_type_refs_from_decl(d, &mut initial_needed);
    }
    for v in &imported_env.vars {
        if let Some(ty) = &v.ty {
            collect_type_refs_from_type(ty, &mut initial_needed);
        }
    }
    initial_needed.retain(|sym| !known_types.contains(sym));
    if initial_needed.is_empty() {
        return Vec::new();
    }

    let mut queue: VecDeque<(PathBuf, HashSet<String>)> = VecDeque::new();
    for m in seed_modules {
        queue.push_back((m.clone(), initial_needed.clone()));
    }

    let mut visited_queries: HashSet<(PathBuf, String)> = HashSet::new();
    let mut bg_decls: Vec<Decl> = Vec::new();

    while let Some((mod_abs, wanted)) = queue.pop_front() {
        let missing: HashSet<String> = wanted
            .into_iter()
            .filter(|sym| !known_types.contains(sym))
            .collect();
        if missing.is_empty() {
            continue;
        }
        let Ok(mod_ast) = get_or_parse_module(&mod_abs, parsed_modules).map(|m| m.clone()) else {
            continue;
        };

        for item in &mod_ast.body {
            let (src, specifiers_opt) = match item {
                ModuleItem::Import(imp) => (&imp.source, Some(&imp.specifiers)),
                ModuleItem::Export(exp) => {
                    if let Some(src) = &exp.source {
                        (src, None)
                    } else {
                        continue;
                    }
                }
                _ => continue,
            };
            let Some(sub_abs) = resolve_cp_edge_any(&mod_abs, src, nodes_opt, include_paths) else {
                continue;
            };

            let mut sub_wanted: HashSet<String> = HashSet::new();
            let mut orig_to_locals: HashMap<String, Vec<String>> = HashMap::new();

            if let Some(specs) = specifiers_opt {
                let has_star = specs.is_empty() || specs.iter().any(|s| s.imported.sym == "*");
                if has_star {
                    for sym in &missing {
                        if visited_queries.insert((sub_abs.clone(), sym.clone())) {
                            sub_wanted.insert(sym.clone());
                        }
                    }
                } else {
                    for sp in specs {
                        if missing.contains(&sp.local.sym)
                            && visited_queries.insert((sub_abs.clone(), sp.imported.sym.clone()))
                        {
                            sub_wanted.insert(sp.imported.sym.clone());
                            orig_to_locals
                                .entry(sp.imported.sym.clone())
                                .or_default()
                                .push(sp.local.sym.clone());
                        }
                    }
                }
            } else {
                for sym in &missing {
                    if visited_queries.insert((sub_abs.clone(), sym.clone())) {
                        sub_wanted.insert(sym.clone());
                    }
                }
            }

            if sub_wanted.is_empty() {
                continue;
            }

            let mut sub_env = ImportedEnv::default();
            let mut sub_visited = HashSet::new();
            if collect_exported_env_any(
                &sub_abs,
                Some(&sub_wanted),
                nodes_opt,
                include_paths,
                parsed_modules,
                &mut sub_visited,
                &mut sub_env,
            )
            .is_err()
            {
                continue;
            }

            let mut next_needed: HashSet<String> = HashSet::new();
            for d in sub_env.decls {
                if !is_type_level_decl(&d) {
                    continue;
                }
                let Some(orig_name) = decl_name(&d).map(|s| s.to_string()) else {
                    continue;
                };
                if let Some(locals) = orig_to_locals.get(&orig_name) {
                    for local in locals {
                        if known_types.insert(local.clone()) {
                            let mut decl_to_add = d.clone();
                            if local != &orig_name {
                                set_decl_name(&mut decl_to_add, local.clone());
                            }
                            collect_type_refs_from_decl(&decl_to_add, &mut next_needed);
                            bg_decls.push(decl_to_add);
                        }
                    }
                } else if known_types.insert(orig_name) {
                    collect_type_refs_from_decl(&d, &mut next_needed);
                    bg_decls.push(d);
                }
            }
            next_needed.retain(|sym| !known_types.contains(sym));
            if !next_needed.is_empty() {
                queue.push_back((sub_abs, next_needed));
            }
        }
    }

    bg_decls
}

fn populate_codegen_background_types(codegen: &mut Codegen, bg_decls: &[Decl]) {
    for decl in bg_decls {
        match decl {
            Decl::Class(c) => {
                if !codegen.class_defs.contains_key(&c.ident.sym) {
                    codegen.modular_imported_symbols.insert(c.ident.sym.clone());
                    if (c.is_ref || c.meta.iter().any(|m| m.name.sym == "ref"))
                        && !c.meta.iter().any(|m| m.name.sym == "value")
                    {
                        codegen.ref_classes.insert(c.ident.sym.clone());
                    }
                    if c.is_union || c.meta.iter().any(|m| m.name.sym == "value") {
                        codegen.value_classes.insert(c.ident.sym.clone());
                    }
                    codegen.class_defs.insert(c.ident.sym.clone(), c.clone());
                }
            }
            Decl::Enum(e) => {
                codegen
                    .enum_defs
                    .entry(e.ident.sym.clone())
                    .or_insert_with(|| e.clone());
            }
            Decl::TypeAlias(ta) => {
                codegen
                    .type_aliases
                    .entry(ta.ident.sym.clone())
                    .or_insert_with(|| ta.clone());
            }
            Decl::ErrorSet(es) => {
                codegen
                    .error_sets
                    .entry(es.ident.sym.clone())
                    .or_insert_with(|| es.variants.clone());
                if !es.unions.is_empty() || es.variants.is_empty() {
                    codegen.open_error_sets.insert(es.ident.sym.clone());
                }
            }
            Decl::Trait(t) => {
                codegen
                    .trait_defs
                    .entry(t.ident.sym.clone())
                    .or_insert_with(|| t.clone());
            }
            _ => {}
        }
    }
}

/// Loads cross-file imported declaration metadata (`type_aliases`, `enum_defs`, `class_defs`,
/// `fn_sigs`, `error_sets`, `imported_ns_fn_sigs`, plus transitive type definitions) for
/// single-file `--lib` compilation without merging imported items into the emitted Zig module.
pub fn populate_lib_mode_imported_metadata(
    input: &Path,
    module: &Module,
    include_paths: &[PathBuf],
    codegen: &mut Codegen,
) {
    let input_abs = fs::canonicalize(input).unwrap_or_else(|_| input.to_path_buf());
    let mut parsed_modules: HashMap<PathBuf, Module> = HashMap::new();
    let mut imported_env = ImportedEnv::default();
    let mut env_visited = HashSet::new();
    let mut seed_modules: Vec<PathBuf> = Vec::new();
    let mut explicit_imports: Vec<(PathBuf, Vec<(String, String)>)> = Vec::new();
    let mut ns_imports: Vec<(String, PathBuf)> = Vec::new();

    for item in &module.body {
        if let ModuleItem::Import(imp) = item {
            let Some(target_abs) =
                resolve_cp_edge_any(&input_abs, &imp.source, None, include_paths)
            else {
                continue;
            };
            if !seed_modules.contains(&target_abs) {
                seed_modules.push(target_abs.clone());
            }
            if let Some(def) = &imp.default_specifier {
                ns_imports.push((def.sym.clone(), target_abs.clone()));
            }
            let mut named_specs: Vec<(String, String)> = Vec::new();
            for sp in &imp.specifiers {
                if sp.imported.sym != "*" {
                    named_specs.push((sp.imported.sym.clone(), sp.local.sym.clone()));
                }
            }
            if !named_specs.is_empty() {
                explicit_imports.push((target_abs.clone(), named_specs));
            }
            let _ = collect_exported_env_any(
                &target_abs,
                None,
                None,
                include_paths,
                &mut parsed_modules,
                &mut env_visited,
                &mut imported_env,
            );
        }
    }

    for (target_abs, specs) in &explicit_imports {
        let mut sub_wanted: HashSet<String> = HashSet::new();
        let mut orig_to_locals: HashMap<String, Vec<String>> = HashMap::new();
        for (orig, local) in specs {
            sub_wanted.insert(orig.clone());
            orig_to_locals
                .entry(orig.clone())
                .or_default()
                .push(local.clone());
        }
        let mut sub_env = ImportedEnv::default();
        let mut sub_visited = HashSet::new();
        if collect_exported_env_any(
            target_abs,
            Some(&sub_wanted),
            None,
            include_paths,
            &mut parsed_modules,
            &mut sub_visited,
            &mut sub_env,
        )
        .is_err()
        {
            continue;
        }
        let mut bound_locals: HashSet<String> = HashSet::new();
        let mut aliased_decls: Vec<Decl> = Vec::new();
        for d in sub_env.decls {
            if let Some(orig) = decl_name(&d) {
                if let Some(locals) = orig_to_locals.get(orig) {
                    for local in locals {
                        bound_locals.insert(local.clone());
                        if local == orig {
                            aliased_decls.push(d.clone());
                        } else {
                            let mut renamed = d.clone();
                            set_decl_name(&mut renamed, local.clone());
                            aliased_decls.push(renamed);
                        }
                    }
                }
            }
        }
        if !bound_locals.is_empty() {
            imported_env
                .decls
                .retain(|d| decl_name(d).map_or(true, |n| !bound_locals.contains(n)));
            imported_env.decls.extend(aliased_decls);
        }
    }

    let bg_types = collect_transitive_type_metadata(
        &seed_modules,
        &imported_env,
        None,
        include_paths,
        &mut parsed_modules,
    );
    populate_codegen_from_env(codegen, &imported_env);
    populate_codegen_background_types(codegen, &bg_types);

    for (ns_sym, target_abs) in &ns_imports {
        let mut ns_env = ImportedEnv::default();
        let mut ns_visited = HashSet::new();
        if collect_exported_env_any(
            target_abs,
            None,
            None,
            include_paths,
            &mut parsed_modules,
            &mut ns_visited,
            &mut ns_env,
        )
        .is_ok()
        {
            for d in &ns_env.decls {
                if let Decl::Func(f) = d {
                    codegen
                        .imported_ns_fn_sigs
                        .insert((ns_sym.clone(), f.ident.sym.clone()), f.clone());
                }
            }
        }
    }
}

fn write_if_changed(path: &Path, content: &[u8], force: bool) -> anyhow::Result<bool> {
    if !force {
        if let Ok(existing) = fs::read(path) {
            if existing == content {
                return Ok(false);
            }
        }
    }
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    fs::write(path, content)?;
    Ok(true)
}

pub fn compile_modular(opts: &ModularOptions) -> anyhow::Result<()> {
    let start_time = Instant::now();
    let entry_abs = fs::canonicalize(opts.entry).map_err(|e| {
        anyhow::anyhow!("Failed to resolve entry '{}': {}", opts.entry.display(), e)
    })?;
    let project_root = detect_project_root(&entry_abs);
    let lib_roots = collect_lib_roots(&project_root, opts.include_paths);
    let is_parallel_entry = check_parallel_cap_json(&project_root);

    fs::create_dir_all(opts.emit_dir)?;

    let cache_path = opts.emit_dir.join(".cp_inc_cache.json");
    let mut cache: IncCacheFile = fs::read_to_string(&cache_path)
        .ok()
        .and_then(|s| serde_json::from_str(&s).ok())
        .filter(|c: &IncCacheFile| c.version == 4)
        .unwrap_or_else(|| IncCacheFile {
            version: 4,
            files: HashMap::new(),
        });
    let mut cache_modified = false;

    let mut parsed_modules: HashMap<PathBuf, Module> = HashMap::new();
    let mut nodes: HashMap<PathBuf, ModuleNode> = HashMap::new();
    let mut order: Vec<PathBuf> = Vec::new();
    let mut zig_files_to_sync: HashMap<PathBuf, PathBuf> = HashMap::new();
    let mut queue: VecDeque<PathBuf> = VecDeque::new();
    let mut visited: HashSet<PathBuf> = HashSet::new();
    let mut uses_cap_hub = false;
    let mut cap_core_abs: Option<PathBuf> = None;
    let mut mounted_cap_ns: BTreeMap<String, PathBuf> = BTreeMap::new();

    visited.insert(entry_abs.clone());
    queue.push_back(entry_abs.clone());

    while let Some(abs_path) = queue.pop_front() {
        let raw_bytes = fs::read(&abs_path)
            .map_err(|e| anyhow::anyhow!("Failed to read '{}': {}", abs_path.display(), e))?;
        let content_hash = fnv1a64(&raw_bytes);
        let key_str = abs_path.to_string_lossy().to_string();

        let scan = if let Some(cached_scan) = cache.files.get(&key_str) {
            if cached_scan.content_hash == content_hash && cached_scan.interface_hash != 0 {
                cached_scan.clone()
            } else {
                let (s, module) = scan_cp_module(&abs_path, &raw_bytes)?;
                parsed_modules.insert(abs_path.clone(), module);
                cache.files.insert(key_str, s.clone());
                cache_modified = true;
                s
            }
        } else {
            let (s, module) = scan_cp_module(&abs_path, &raw_bytes)?;
            parsed_modules.insert(abs_path.clone(), module);
            cache.files.insert(key_str, s.clone());
            cache_modified = true;
            s
        };

        if scan.uses_cap_hub {
            uses_cap_hub = true;
            if cap_core_abs.is_none() {
                if let Some(core_p) = find_cap_core_file(opts.include_paths) {
                    cap_core_abs = Some(core_p.clone());
                    if visited.insert(core_p.clone()) {
                        queue.push_back(core_p);
                    }
                }
            }
            for ns in &scan.cap_hub_members {
                if let Some(rel_cp) = resolve_cap_hub_target(ns) {
                    if let Some(sub_abs) = find_lib_file(&rel_cp, opts.include_paths) {
                        mounted_cap_ns
                            .entry(ns.clone())
                            .or_insert_with(|| sub_abs.clone());
                        if visited.insert(sub_abs.clone()) {
                            queue.push_back(sub_abs);
                        }
                    }
                }
            }
        }

        let mut resolved_edges = Vec::with_capacity(scan.raw_imports.len());
        for src in &scan.raw_imports {
            let target = resolve_modular_import(&abs_path, src, opts.include_paths);
            match &target {
                ResolvedTarget::CpFile(dep_abs) => {
                    if visited.insert(dep_abs.clone()) {
                        queue.push_back(dep_abs.clone());
                    }
                }
                ResolvedTarget::ZigFile(zig_abs) => {
                    let zig_rel = map_module_rel_path(zig_abs, &project_root, &lib_roots);
                    zig_files_to_sync.insert(zig_abs.clone(), zig_rel);
                }
                _ => {}
            }
            resolved_edges.push((src.clone(), target));
        }

        let rel_zig_path = map_module_rel_path(&abs_path, &project_root, &lib_roots);

        order.push(abs_path.clone());
        nodes.insert(
            abs_path,
            ModuleNode {
                abs_path: order.last().unwrap().clone(),
                rel_zig_path,
                scan,
                resolved_edges,
                inc_hash: String::new(),
                is_dirty: true,
            },
        );
    }

    // Second pass: compute Red-Green incremental hashes using dependencies' interface_hash
    // so body-only edits in a dependency keep all downstream modules GREEN.
    let computed_hashes: Vec<(PathBuf, String, bool)> = order
        .iter()
        .map(|mod_path| {
            let node = nodes.get(mod_path).unwrap();
            let is_entry = node.abs_path == entry_abs;
            let inc_hash = compute_module_inc_hash(
                &node.scan,
                &node.resolved_edges,
                &nodes,
                &mounted_cap_ns,
                is_entry,
                is_entry && is_parallel_entry,
                opts,
            );
            let out_zig_path = opts.emit_dir.join(&node.rel_zig_path);
            let expected_header = format!("// @cp_inc_hash:{}", inc_hash);
            let is_dirty = opts.force
                || !out_zig_path.exists()
                || read_first_line(&out_zig_path).as_deref() != Some(expected_header.as_str());
            (mod_path.clone(), inc_hash, is_dirty)
        })
        .collect();
    for (mod_path, inc_hash, is_dirty) in computed_hashes {
        if let Some(node) = nodes.get_mut(&mod_path) {
            node.inc_hash = inc_hash;
            node.is_dirty = is_dirty;
        }
    }

    // Sync shared runtime __cp_runtime.zig (only writes if content differs or --force)
    let runtime_rel = PathBuf::from("__cp_runtime.zig");
    let runtime_out = opts.emit_dir.join(&runtime_rel);
    let runtime_code = Codegen::generate_shared_runtime();
    let _ = write_if_changed(&runtime_out, runtime_code.as_bytes(), opts.force)?;

    // Sync any directly imported .zig files into emit_dir
    for (zig_abs, zig_rel) in &zig_files_to_sync {
        if let Ok(bytes) = fs::read(zig_abs) {
            let dest = opts.emit_dir.join(zig_rel);
            let _ = write_if_changed(&dest, &bytes, opts.force)?;
        }
    }

    let total = order.len();
    let mut transpiled = 0usize;
    let mut cached = 0usize;

    for mod_path in &order {
        let node = nodes.get(mod_path).unwrap();
        if !node.is_dirty {
            cached += 1;
            continue;
        }
        transpiled += 1;

        let is_entry = node.abs_path == entry_abs;
        let mut import_map: HashMap<String, String> = HashMap::new();
        let mut star_exports: HashMap<String, Vec<String>> = HashMap::new();
        let mut imported_env = ImportedEnv::default();
        let mut env_visited = HashSet::new();

        // Parse module first (needed for AST)
        let mut module = get_or_parse_module(&node.abs_path, &mut parsed_modules)?.clone();
        let referenced_idents = crate::ast_visitor::collect_module_referenced_idents(&module);
        module.body.retain(|item| match item {
            ModuleItem::Import(imp) if is_external_package_source(&imp.source) => {
                is_import_used(imp, &referenced_idents)
            }
            _ => true,
        });

        // Build import_map and collect ImportedEnv for direct imports/re-exports
        let mut per_target_wanted: HashMap<PathBuf, Option<HashSet<String>>> = HashMap::new();
        let mut explicit_imports: Vec<(PathBuf, Vec<(String, String)>)> = Vec::new();
        let mut ns_imports: Vec<(String, PathBuf)> = Vec::new();
        for item in &module.body {
            match item {
                ModuleItem::Import(imp) => {
                    if let Some((_, ResolvedTarget::CpFile(target_abs))) =
                        node.resolved_edges.iter().find(|(s, _)| s == &imp.source)
                    {
                        if let Some(def) = &imp.default_specifier {
                            ns_imports.push((def.sym.clone(), target_abs.clone()));
                        }
                        if let Some(target_node) = nodes.get(target_abs) {
                            let rel_str = compute_zig_import_rel(
                                &node.rel_zig_path,
                                &target_node.rel_zig_path,
                            );
                            import_map.insert(imp.source.clone(), rel_str);
                        }
                        if !star_exports.contains_key(&imp.source) {
                            let mut star_list = Vec::new();
                            let mut star_vis = HashSet::new();
                            collect_transitive_exports(
                                target_abs,
                                &nodes,
                                &mut star_vis,
                                &mut star_list,
                            );
                            star_exports.insert(imp.source.clone(), star_list);
                        }
                        // Load all exported type/decl metadata from the imported module so
                        // chained field/method access on returned structs (e.g. `TinyAsciiStr4.fromStr("US").value`)
                        // infers concrete types instead of falling back to `*anyopaque`.
                        per_target_wanted.insert(target_abs.clone(), None);
                        let mut named_specs: Vec<(String, String)> = Vec::new();
                        for sp in &imp.specifiers {
                            if sp.imported.sym != "*" {
                                named_specs.push((sp.imported.sym.clone(), sp.local.sym.clone()));
                            }
                        }
                        if !named_specs.is_empty() {
                            explicit_imports.push((target_abs.clone(), named_specs));
                        }
                    } else if let Some((_, ResolvedTarget::ZigFile(zig_abs))) =
                        node.resolved_edges.iter().find(|(s, _)| s == &imp.source)
                    {
                        if let Some(zig_rel) = zig_files_to_sync.get(zig_abs) {
                            let rel_str = compute_zig_import_rel(&node.rel_zig_path, zig_rel);
                            import_map.insert(imp.source.clone(), rel_str);
                        }
                    } else if imp.source == "std" {
                        import_map.insert(imp.source.clone(), "std".to_string());
                    } else if is_cap_hub_source(&imp.source) {
                        let cap_index_rel = PathBuf::from("_lib/_cap/index.zig");
                        let rel_str = compute_zig_import_rel(&node.rel_zig_path, &cap_index_rel);
                        import_map.insert(imp.source.clone(), rel_str);
                    }
                }
                ModuleItem::Export(exp) => {
                    if let Some(src) = &exp.source {
                        if let Some((_, ResolvedTarget::CpFile(target_abs))) =
                            node.resolved_edges.iter().find(|(s, _)| s == src)
                        {
                            if let Some(target_node) = nodes.get(target_abs) {
                                let rel_str = compute_zig_import_rel(
                                    &node.rel_zig_path,
                                    &target_node.rel_zig_path,
                                );
                                import_map.insert(src.clone(), rel_str);
                            }
                            if exp.specifiers.is_empty() {
                                let mut star_list = Vec::new();
                                let mut star_vis = HashSet::new();
                                collect_transitive_exports(
                                    target_abs,
                                    &nodes,
                                    &mut star_vis,
                                    &mut star_list,
                                );
                                star_exports.insert(src.clone(), star_list);
                                per_target_wanted.insert(target_abs.clone(), None);
                            } else {
                                let entry_wanted = per_target_wanted
                                    .entry(target_abs.clone())
                                    .or_insert_with(|| Some(HashSet::new()));
                                if let Some(set) = entry_wanted {
                                    for sp in &exp.specifiers {
                                        set.insert(sp.local.sym.clone());
                                    }
                                }
                            }
                        } else if let Some((_, ResolvedTarget::ZigFile(zig_abs))) =
                            node.resolved_edges.iter().find(|(s, _)| s == src)
                        {
                            if let Some(zig_rel) = zig_files_to_sync.get(zig_abs) {
                                let rel_str = compute_zig_import_rel(&node.rel_zig_path, zig_rel);
                                import_map.insert(src.clone(), rel_str);
                            }
                        }
                    }
                }
                _ => {}
            }
        }

        let mut cap_ns_env = ImportedEnv::default();
        if node.scan.uses_cap_hub {
            let cap_index_rel = PathBuf::from("_lib/_cap/index.zig");
            let rel_str = compute_zig_import_rel(&node.rel_zig_path, &cap_index_rel);
            import_map
                .entry("cap".to_string())
                .or_insert_with(|| rel_str.clone());
            import_map.entry("cap:core".to_string()).or_insert(rel_str);
            let mut cap_ns_visited = HashSet::new();
            for ns in &node.scan.cap_hub_members {
                if let Some(sub_abs) = mounted_cap_ns.get(ns) {
                    collect_exported_env_from_module(
                        sub_abs,
                        None,
                        &nodes,
                        &mut parsed_modules,
                        &mut cap_ns_visited,
                        &mut cap_ns_env,
                    )?;
                }
            }
        }

        for (target_abs, wanted_opt) in &per_target_wanted {
            collect_exported_env_from_module(
                target_abs,
                wanted_opt.as_ref(),
                &nodes,
                &mut parsed_modules,
                &mut env_visited,
                &mut imported_env,
            )?;
        }

        // Apply explicit named imports (including `orig as local` aliases) AFTER bulk
        // export collection so an explicit binding ALWAYS wins over any unimported
        // symbol with the same name in the source module (or another imported module).
        for (target_abs, specs) in &explicit_imports {
            let mut sub_wanted: HashSet<String> = HashSet::new();
            let mut orig_to_locals: HashMap<String, Vec<String>> = HashMap::new();
            for (orig, local) in specs {
                sub_wanted.insert(orig.clone());
                orig_to_locals
                    .entry(orig.clone())
                    .or_default()
                    .push(local.clone());
            }
            let mut sub_env = ImportedEnv::default();
            let mut sub_visited = HashSet::new();
            collect_exported_env_from_module(
                target_abs,
                Some(&sub_wanted),
                &nodes,
                &mut parsed_modules,
                &mut sub_visited,
                &mut sub_env,
            )?;

            let mut bound_locals: HashSet<String> = HashSet::new();
            let mut aliased_decls: Vec<Decl> = Vec::new();
            for d in sub_env.decls {
                if let Some(orig) = decl_name(&d) {
                    if let Some(locals) = orig_to_locals.get(orig) {
                        for local in locals {
                            bound_locals.insert(local.clone());
                            if local == orig {
                                aliased_decls.push(d.clone());
                            } else {
                                let mut renamed = d.clone();
                                set_decl_name(&mut renamed, local.clone());
                                aliased_decls.push(renamed);
                            }
                        }
                    }
                }
            }
            let mut aliased_vars: Vec<VarDecl> = Vec::new();
            for v in sub_env.vars {
                if let Pattern::Ident(ref id) = v.pat {
                    if let Some(locals) = orig_to_locals.get(&id.sym) {
                        for local in locals {
                            bound_locals.insert(local.clone());
                            if local == &id.sym {
                                aliased_vars.push(v.clone());
                            } else {
                                let mut renamed = v.clone();
                                if let Pattern::Ident(ref mut rid) = renamed.pat {
                                    rid.sym = local.clone();
                                }
                                aliased_vars.push(renamed);
                            }
                        }
                    }
                }
            }
            let mut aliased_zig_globals: Vec<String> = Vec::new();
            for zg in sub_env.zig_globals {
                if let Some(locals) = orig_to_locals.get(&zg) {
                    for local in locals {
                        bound_locals.insert(local.clone());
                        aliased_zig_globals.push(local.clone());
                    }
                }
            }
            let mut aliased_error_sets: Vec<ErrorSetDecl> = Vec::new();
            for es in sub_env.extra_error_sets {
                if let Some(locals) = orig_to_locals.get(&es.ident.sym) {
                    for local in locals {
                        bound_locals.insert(local.clone());
                        if local == &es.ident.sym {
                            aliased_error_sets.push(es.clone());
                        } else {
                            let mut renamed = es.clone();
                            renamed.ident.sym = local.clone();
                            aliased_error_sets.push(renamed);
                        }
                    }
                }
            }

            if !bound_locals.is_empty() {
                imported_env
                    .decls
                    .retain(|d| decl_name(d).map_or(true, |n| !bound_locals.contains(n)));
                imported_env.vars.retain(|v| match &v.pat {
                    Pattern::Ident(id) => !bound_locals.contains(&id.sym),
                    _ => true,
                });
                imported_env
                    .zig_globals
                    .retain(|zg| !bound_locals.contains(zg));
                imported_env
                    .extra_error_sets
                    .retain(|es| !bound_locals.contains(&es.ident.sym));
                imported_env.decls.extend(aliased_decls);
                imported_env.vars.extend(aliased_vars);
                imported_env.zig_globals.extend(aliased_zig_globals);
                imported_env.extra_error_sets.extend(aliased_error_sets);
            }
        }

        let seed_modules: Vec<PathBuf> = per_target_wanted.keys().cloned().collect();
        let bg_type_decls = collect_transitive_type_metadata(
            &seed_modules,
            &imported_env,
            Some(&nodes),
            opts.include_paths,
            &mut parsed_modules,
        );
        let mut ns_fn_sigs: Vec<((String, String), Function)> = Vec::new();
        for (ns_sym, target_abs) in &ns_imports {
            let mut ns_env = ImportedEnv::default();
            let mut ns_visited = HashSet::new();
            if collect_exported_env_from_module(
                target_abs,
                None,
                &nodes,
                &mut parsed_modules,
                &mut ns_visited,
                &mut ns_env,
            )
            .is_ok()
            {
                for d in &ns_env.decls {
                    if let Decl::Func(f) = d {
                        ns_fn_sigs.push(((ns_sym.clone(), f.ident.sym.clone()), f.clone()));
                    }
                }
            }
        }

        // Semantic analysis on this single module with imported declarations pre-registered
        let mut analyzer = Analyzer::new();
        for decl in &imported_env.decls {
            analyzer.register_imported_decl(decl);
        }
        for var in &imported_env.vars {
            analyzer.register_imported_var(var);
        }
        let _ = analyzer.analyze_module(&mut module);
        let mut diags = analyzer.get_diagnostics();
        if !diags.is_empty() {
            let code = fs::read_to_string(&node.abs_path).ok();
            crate::diagnostic::mark_cascades(&mut diags, code.as_deref());
            let mut seen_codes = HashSet::new();
            let rendered = diags
                .iter()
                .filter(|d| d.cascade_of.is_none())
                .map(|d| {
                    let seen = !seen_codes.insert(d.code.clone());
                    d.render_dedup(code.as_deref(), Some(&node.abs_path), seen)
                })
                .collect::<Vec<_>>()
                .join("\n");
            return Err(anyhow::anyhow!("{}", rendered));
        }

        let is_fuzz = opts.fuzz || std::env::var("CP_FUZZ").is_ok();
        let fuzz_tgt = opts
            .fuzz_target
            .clone()
            .or_else(|| std::env::var("CP_FUZZ_TARGET").ok());
        let rt_rel_import = compute_zig_import_rel(&node.rel_zig_path, &runtime_rel);
        let code_str = fs::read_to_string(&node.abs_path).ok();
        let node_abs_clone = node.abs_path.clone();
        let node_hash_clone = node.inc_hash.clone();
        let beam = opts.beam;
        let lib = opts.lib;
        let profile = opts.profile.clone();
        let parallel_entry = is_entry && is_parallel_entry;
        let workers_spec = if is_entry { opts.workers.clone() } else { None };
        let mod_used_packages: BTreeSet<String> = if is_entry {
            order
                .iter()
                .flat_map(|p| nodes[p].scan.used_packages.iter().cloned())
                .collect()
        } else {
            node.scan.used_packages.iter().cloned().collect()
        };

        let zig_res = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
            let mut codegen = Codegen::new();
            codegen.is_beam_mode = beam;
            codegen.build_profile = profile;
            codegen.is_lib_mode = lib;
            codegen.is_fuzz_mode = is_fuzz;
            codegen.fuzz_target_filter = fuzz_tgt;
            codegen.modular_mode = true;
            codegen.modular_is_entry = is_entry;
            codegen.modular_runtime_import = Some(rt_rel_import);
            codegen.modular_inc_hash = Some(node_hash_clone);
            codegen.modular_import_map = import_map;
            codegen.modular_module_exports = star_exports;
            codegen.used_packages = mod_used_packages;
            if parallel_entry {
                codegen.is_parallel_runtime = true;
            }
            codegen.cli_workers_spec = workers_spec;
            populate_codegen_from_env(&mut codegen, &imported_env);
            populate_codegen_background_types(&mut codegen, &bg_type_decls);
            for (k, f) in &ns_fn_sigs {
                codegen.imported_ns_fn_sigs.insert(k.clone(), f.clone());
            }
            for decl in &cap_ns_env.decls {
                match decl {
                    Decl::Enum(e) => {
                        codegen
                            .enum_defs
                            .entry(e.ident.sym.clone())
                            .or_insert_with(|| e.clone());
                    }
                    Decl::Class(c) if c.is_union => {
                        codegen
                            .class_defs
                            .entry(c.ident.sym.clone())
                            .or_insert_with(|| c.clone());
                    }
                    _ => {}
                }
            }
            codegen.source_dir = node_abs_clone.parent().map(|p| p.to_path_buf());
            if let Some(ref c) = code_str {
                codegen.init_source(Some(&node_abs_clone.display().to_string()), Some(c));
            }
            let code = codegen.generate_module(&module);
            (code, codegen.source_map_entries)
        }));

        let (zig_code, map_entries) = match zig_res {
            Ok(res) => res,
            Err(err) => {
                let msg = if let Some(s) = err.downcast_ref::<&str>() {
                    s.to_string()
                } else if let Some(s) = err.downcast_ref::<String>() {
                    s.clone()
                } else {
                    "Internal compiler error".to_string()
                };
                let code = fs::read_to_string(&node.abs_path).ok();
                let diag = crate::diagnostic::from_compiler_error_msg(&msg, code.as_deref());
                return Err(anyhow::anyhow!(
                    "{}",
                    diag.render(code.as_deref(), Some(&node.abs_path))
                ));
            }
        };

        let out_zig_path = opts.emit_dir.join(&node.rel_zig_path);
        if let Some(parent) = out_zig_path.parent() {
            fs::create_dir_all(parent)?;
        }
        fs::write(&out_zig_path, &zig_code)?;

        let mut sm = crate::source_map::SourceMap::new(
            node.abs_path.display().to_string(),
            out_zig_path.display().to_string(),
        );
        sm.mappings = map_entries;
        let map_path = out_zig_path.with_extension("zig.map");
        let _ = fs::write(map_path, sm.to_json());
    }

    if uses_cap_hub {
        let cap_index_rel = PathBuf::from("_lib/_cap/index.zig");
        let cap_index_out = opts.emit_dir.join(&cap_index_rel);
        let mut hub_zig = String::from(
            "// Generated by CP Compiler — Lazy Cap Hub Index (compile-time mounted)\n",
        );
        let mut emitted_names: HashSet<String> = HashSet::new();

        if let Some(ref core_abs) = cap_core_abs {
            if let Some(core_node) = nodes.get(core_abs) {
                let core_rel_str = compute_zig_import_rel(&cap_index_rel, &core_node.rel_zig_path);
                hub_zig.push_str(&format!(
                    "const __core = @import(\"{}\");\n\n",
                    core_rel_str
                ));

                let core_zig_path = opts.emit_dir.join(&core_node.rel_zig_path);
                if let Ok(core_zig_src) = fs::read_to_string(&core_zig_path) {
                    for sym in extract_top_level_zig_pub_names(&core_zig_src) {
                        if mounted_cap_ns.contains_key(&sym) {
                            continue;
                        }
                        if emitted_names.insert(sym.clone()) {
                            let esc = Codegen::escape_zig_ident(&sym);
                            hub_zig.push_str(&format!("pub const {0} = __core.{0};\n", esc));
                        }
                    }
                }
            }
        }

        if !mounted_cap_ns.is_empty() {
            hub_zig.push_str("\n// Lazily mounted sub-namespaces:\n");
            for (ns, sub_abs) in &mounted_cap_ns {
                if let Some(sub_node) = nodes.get(sub_abs) {
                    if emitted_names.insert(ns.clone()) {
                        let sub_rel_str =
                            compute_zig_import_rel(&cap_index_rel, &sub_node.rel_zig_path);
                        let esc = Codegen::escape_zig_ident(ns);
                        hub_zig.push_str(&format!(
                            "pub const {} = @import(\"{}\");\n",
                            esc, sub_rel_str
                        ));
                    }
                }
            }
        }

        let _ = write_if_changed(&cap_index_out, hub_zig.as_bytes(), opts.force)?;
    }

    if cache_modified {
        if let Ok(json) = serde_json::to_string(&cache) {
            let _ = fs::write(&cache_path, json);
        }
    }

    // Write .cp_modular_manifest.txt and optional __cp_entry.zig wrapper at emit_dir root
    let entry_node = nodes.get(&entry_abs).unwrap();
    let entry_module_zig_path = opts.emit_dir.join(&entry_node.rel_zig_path);
    let entry_has_parent = entry_node
        .rel_zig_path
        .parent()
        .map_or(false, |p| !p.as_os_str().is_empty());

    let entry_zig_path = if entry_has_parent {
        let rel_from_root = entry_node.rel_zig_path.to_string_lossy().replace('\\', "/");
        let wrapper_path = opts.emit_dir.join("__cp_entry.zig");
        let wrapper_code = if opts.fuzz || opts.beam {
            format!(
                "comptime {{\n    _ = @import(\"./{}\");\n}}\n",
                rel_from_root
            )
        } else {
            format!(
                "const __entry = @import(\"./{}\");\npub const main = if (@hasDecl(__entry, \"main\")) __entry.main else struct {{\n    pub fn main() void {{}}\n}}.main;\n",
                rel_from_root
            )
        };
        let _ = write_if_changed(&wrapper_path, wrapper_code.as_bytes(), opts.force)?;
        wrapper_path
    } else {
        entry_module_zig_path.clone()
    };

    let mut link_paths: BTreeSet<String> = Codegen::new().linker_paths.into_iter().collect();
    let mut link_libs: BTreeSet<String> = BTreeSet::new();
    let mut c_includes: BTreeSet<String> = BTreeSet::new();
    let mut all_used_pkgs: BTreeSet<String> = BTreeSet::new();
    for p in &order {
        let node = &nodes[p];
        for lp in &node.scan.link_paths {
            link_paths.insert(lp.clone());
        }
        for ll in &node.scan.link_libs {
            link_libs.insert(ll.clone());
        }
        for ci in &node.scan.c_includes {
            c_includes.insert(ci.clone());
        }
        for pkg in &node.scan.used_packages {
            all_used_pkgs.insert(pkg.clone());
        }
    }

    let mut manifest = String::new();
    manifest.push_str(&format!("entry={}\n", entry_zig_path.display()));
    manifest.push_str(&format!(
        "entry_module={}\n",
        entry_module_zig_path.display()
    ));
    manifest.push_str(&format!("runtime={}\n", runtime_out.display()));
    for lp in &link_paths {
        manifest.push_str(&format!("linkPath={}\n", lp));
    }
    for ll in &link_libs {
        manifest.push_str(&format!("linkLib={}\n", ll));
    }
    for ci in &c_includes {
        manifest.push_str(&format!("cInclude={}\n", ci));
    }
    for pkg in &all_used_pkgs {
        manifest.push_str(&format!("usedPkg={}\n", pkg));
    }
    for p in &order {
        let node = &nodes[p];
        manifest.push_str(&format!(
            "module={} -> {}\n",
            node.abs_path.display(),
            node.rel_zig_path.display()
        ));
    }
    let manifest_path = opts.emit_dir.join(".cp_modular_manifest.txt");
    let _ = write_if_changed(&manifest_path, manifest.as_bytes(), opts.force)?;

    let elapsed_ms = start_time.elapsed().as_millis();
    println!(
        "[cpc-modular] total={} transpiled={} cached={} entry={} ({}ms)",
        total,
        transpiled,
        cached,
        entry_zig_path.display(),
        elapsed_ms
    );

    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_modular_and_lib_cross_file_type_alias_cast_enum_ctor_and_transitive_raii() {
        let tmp_root =
            std::env::temp_dir().join(format!("cpc_cross_file_ergo_test_{}", std::process::id()));
        let _ = fs::remove_dir_all(&tmp_root);
        fs::create_dir_all(&tmp_root).expect("create temp dir");

        let raii_path = tmp_root.join("raii_buf.cp");
        let defs_path = tmp_root.join("defs.cp");
        let entry_path = tmp_root.join("entry.cp");
        let emit_dir = tmp_root.join("out");

        fs::write(
            &raii_path,
            r#"
pub err BufErr { Oom }

pub class RaiiBuf {
    pub len: usize = 0;
    ~init() {
        _.len = 0;
    }
}
"#,
        )
        .expect("write raii_buf.cp");

        fs::write(
            &defs_path,
            r#"
import { RaiiBuf, BufErr } from "./raii_buf.cp";

pub type IdentId = u32;

pub class Boxed {
    pub val: IdentId = 0;
    pub static fn New(v: IdentId): Boxed {
        return Boxed{ val: v };
    }
}

pub enum Expr {
    Ident: IdentId,
    Empty,
    pub static fn FromId(v: IdentId): Expr {
        return Expr.Ident(v);
    }
}

pub fn makeBuf(): BufErr!RaiiBuf {
    return RaiiBuf{ len: 42 };
}
"#,
        )
        .expect("write defs.cp");

        fs::write(
            &entry_path,
            r#"
import defs from "./defs.cp";
import { IdentId, Boxed, Expr, makeBuf } from "./defs.cp";

pub fn run(idx: usize)! {
    const id1: IdentId = idx as IdentId;
    const id2: defs.IdentId = idx as defs.IdentId;
    const bx = Boxed.New(id1);
    const e1 = Expr.Ident(bx.val);
    const e2 = defs.Expr.Ident(id2);
    const e3 = Expr.Empty;
    const e4 = defs.Expr.Empty;
    const e5 = Expr.FromId(id1);
    * = e1;
    * = e2;
    * = e3;
    * = e4;
    * = e5;
    const d1 = makeBuf()?;
    const d2 = defs.makeBuf()?;
    * = d1.len;
    * = d2.len;
}

fn main()! {
    run(7)?;
}
"#,
        )
        .expect("write entry.cp");

        // 1. Modular compilation test
        compile_modular(&ModularOptions {
            entry: &entry_path,
            emit_dir: &emit_dir,
            include_paths: &[],
            beam: false,
            lib: false,
            fuzz: false,
            fuzz_target: None,
            workers: None,
            force: true,
            profile: "debug".to_string(),
        })
        .expect("compile_modular should succeed");

        let entry_zig = fs::read_to_string(emit_dir.join("entry.zig")).expect("read entry.zig");
        assert!(
            entry_zig.contains("cp_cast_int(IdentId, idx)"),
            "modular: expected `idx as IdentId` -> cp_cast_int(IdentId, idx), got:\n{}",
            entry_zig
        );
        assert!(
            entry_zig.contains("cp_cast_int(defs.IdentId, idx)"),
            "modular: expected `idx as defs.IdentId` -> comptime @typeInfo int dispatch, got:\n{}",
            entry_zig
        );
        assert!(
            entry_zig.contains("const bx = Boxed.New(id1);"),
            "modular: class static method must stay a call, got:\n{}",
            entry_zig
        );
        assert!(
            entry_zig.contains("const e1 = Expr{ .Ident = bx.val };"),
            "modular: cross-file enum ctor must emit union literal, got:\n{}",
            entry_zig
        );
        assert!(
            entry_zig.contains("const e2 = defs.Expr{ .Ident = id2 };"),
            "modular: namespace cross-file enum ctor must emit union literal, got:\n{}",
            entry_zig
        );
        assert!(
            entry_zig.contains("const e3 = Expr{ .Empty = {} };")
                && entry_zig.contains("const e4 = defs.Expr{ .Empty = {} };"),
            "modular: cross-file unit variant on tagged enum must emit void payload, got:\n{}",
            entry_zig
        );
        assert!(
            entry_zig.contains("const e5 = Expr.FromId(id1);"),
            "modular: enum static method must stay a call, got:\n{}",
            entry_zig
        );
        assert!(
            entry_zig.contains("var __d1_moved = false;")
                && entry_zig.contains("var __d2_moved = false;")
                && entry_zig.contains("__cp_deinit"),
            "modular: transitive RAII return without importing RaiiBuf must emit defer __cp_deinit, got:\n{}",
            entry_zig
        );

        // 2. Single-file --lib compilation metadata test
        let raw_entry = fs::read_to_string(&entry_path).expect("read entry.cp");
        let mut parser = CPParser::new(&raw_entry);
        let module = parser.parse_module().expect("parse entry.cp");
        let mut lib_cg = Codegen::new();
        lib_cg.is_lib_mode = true;
        populate_lib_mode_imported_metadata(&entry_path, &module, &[], &mut lib_cg);
        let lib_zig = lib_cg.generate_module(&module);
        assert!(
            lib_zig.contains("cp_cast_int(IdentId, idx)"),
            "--lib: expected `idx as IdentId` -> cp_cast_int(IdentId, idx), got:\n{}",
            lib_zig
        );
        assert!(
            lib_zig.contains("const e1 = Expr{ .Ident = bx.val };")
                && lib_zig.contains("const bx = Boxed.New(id1);"),
            "--lib: expected cross-file enum ctor and static method distinction, got:\n{}",
            lib_zig
        );
        assert!(
            lib_zig.contains("var __d1_moved = false;")
                && lib_zig.contains("var __d2_moved = false;")
                && lib_zig.contains("__cp_deinit"),
            "--lib: expected transitive RAII defer cleanup, got:\n{}",
            lib_zig
        );

        let _ = fs::remove_dir_all(&tmp_root);
    }
}
