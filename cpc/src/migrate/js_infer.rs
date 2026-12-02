// Five-Tier JavaScript / MJS / CJS Type Recovery & Normalization Preprocessor (`cap from -js`)
//
// Pipeline executed on every `.js` / `.mjs` / `.cjs` file (both under `cap from -js`
// and when a TypeScript project imports JS/MJS/CJS modules under `cap from -ts`):
//   Stage A: CommonJS (`require`, `module.exports`, `exports.*`) -> ESM normalization
//   Stage B: Prototype constructor + `Foo.prototype.m = function(...)` -> ES6 `class Foo`
//   Stage C: Five-Tier Type Recovery Funnel:
//     - L0: Sidecar `.d.ts` fusion (same-dir `<stem>.d.ts` or `package.json` `types`/`typings`)
//     - L1: JSDoc (`@param`, `@returns`, `@type`, `@typedef`, `@template`)
//     - L2: Bidirectional static inference (defaults, operator/method constraints,
//           `typeof`/`Array.isArray` narrowing, AND cross-file TS -> JS call-site propagation)
//     - L3: Pure polymorphic function generic promotion (`function id(x) { return x; }` -> `<T>(x: T): T`)
//     - L4: Explicit tagged dynamic value fallback `JsVal` (`cap:js/value`) with Plan-B cpc sugar

use std::collections::{HashMap, HashSet};
use std::fs;
use std::path::Path;

/// Statistics reported into `migrate.md` for each processed JS/MJS/CJS file.
#[derive(Debug, Default, Clone)]
pub struct JsInferStats {
    pub l0_dts: usize,
    pub l1_jsdoc: usize,
    pub l2_inferred: usize,
    pub l3_generic: usize,
    pub l4_jsval: usize,
    pub cjs_rewrites: usize,
    pub proto_classes: usize,
}

impl JsInferStats {
    pub fn summary_note(&self) -> Option<String> {
        let total =
            self.l0_dts + self.l1_jsdoc + self.l2_inferred + self.l3_generic + self.l4_jsval;
        if total == 0 && self.cjs_rewrites == 0 && self.proto_classes == 0 {
            return None;
        }
        Some(format!(
            "JS type recovery: L0(.d.ts)={}, L1(JSDoc)={}, L2(inferred)={}, L3(generic)={}, L4(JsVal)={} | CJS rewrites={}, proto->class={}",
            self.l0_dts,
            self.l1_jsdoc,
            self.l2_inferred,
            self.l3_generic,
            self.l4_jsval,
            self.cjs_rewrites,
            self.proto_classes
        ))
    }
}

pub struct JsPreprocessResult {
    pub typed_ts: String,
    pub stats: JsInferStats,
    pub used_jsval: bool,
}

/// Cross-file call-site argument types collected across TS + JS files in the project
/// so TypeScript callers can propagate concrete argument types into imported `.js`/`.mjs` functions.
#[derive(Debug, Default, Clone)]
pub struct ProjectCallSiteIndex {
    /// `fn_name -> Vec<Option<ts_type>>` (one slot per positional argument)
    pub call_arg_types: HashMap<String, Vec<Option<String>>>,
}

impl ProjectCallSiteIndex {
    pub fn collect_from_source(&mut self, src: &str) {
        // First collect local variable explicit TS annotations (e.g. `const x: string = ...`)
        let mut local_types: HashMap<String, String> = HashMap::new();
        for line in src.lines() {
            let t = line.trim();
            if let Some(rest) = t
                .strip_prefix("const ")
                .or_else(|| t.strip_prefix("let "))
                .or_else(|| t.strip_prefix("var "))
            {
                if let Some((lhs, rhs)) = rest.split_once('=') {
                    let lhs = lhs.trim();
                    if let Some((name, ty)) = lhs.split_once(':') {
                        let n = name.trim();
                        let ty_s = ty.trim();
                        if is_ident(n) && !ty_s.is_empty() {
                            local_types.insert(n.to_string(), ty_s.to_string());
                        }
                    } else if is_ident(lhs) {
                        if let Some(inferred) =
                            infer_expr_type(rhs.trim_end_matches(';').trim(), &local_types)
                        {
                            local_types.insert(lhs.to_string(), inferred);
                        }
                    }
                }
            }
            // Also extract TS function parameter types in this file
            if let Some(sig) = parse_ts_func_signature_line(t) {
                for (pname, pty) in sig.params {
                    if let Some(ty) = pty {
                        local_types.insert(pname, ty);
                    }
                }
            }
        }

        // Scan simple `ident(arg0, arg1, ...)` call sites
        let bytes = src.as_bytes();
        let mut i = 0;
        while i < bytes.len() {
            if bytes[i].is_ascii_alphabetic() || bytes[i] == b'_' {
                let start = i;
                while i < bytes.len() && (bytes[i].is_ascii_alphanumeric() || bytes[i] == b'_') {
                    i += 1;
                }
                let ident = &src[start..i];
                // Skip keywords and method calls (`obj.foo(...)`)
                let prev_ch = if start > 0 {
                    Some(bytes[start - 1])
                } else {
                    None
                };
                if prev_ch == Some(b'.') || is_js_keyword(ident) {
                    continue;
                }
                // Check if followed by `(`
                let mut j = i;
                while j < bytes.len() && bytes[j].is_ascii_whitespace() {
                    j += 1;
                }
                if j < bytes.len() && bytes[j] == b'(' {
                    if let Some(close) = find_matching_paren(src, j) {
                        let args_str = &src[j + 1..close];
                        let args = split_top_level(args_str, ',');
                        if !args.is_empty() && args.len() <= 8 {
                            let entry = self
                                .call_arg_types
                                .entry(ident.to_string())
                                .or_insert_with(|| vec![None; args.len()]);
                            if entry.len() < args.len() {
                                entry.resize(args.len(), None);
                            }
                            for (idx, a) in args.iter().enumerate() {
                                if let Some(ty) = infer_expr_type(a.trim(), &local_types) {
                                    merge_inferred_slot(&mut entry[idx], &ty);
                                }
                            }
                        }
                    }
                }
            } else {
                i += 1;
            }
        }
    }
}

fn merge_inferred_slot(slot: &mut Option<String>, candidate: &str) {
    match slot {
        None => *slot = Some(candidate.to_string()),
        Some(existing) if existing == candidate => {}
        Some(existing) => {
            // Conflicting types across call sites -> downgrade to JsVal
            *existing = "JsVal".to_string();
        }
    }
}

/// Returns true if the path extension is a JS/MJS/CJS file.
pub fn is_js_file_path(path_or_rel: &str) -> bool {
    path_or_rel.ends_with(".js") || path_or_rel.ends_with(".mjs") || path_or_rel.ends_with(".cjs")
}

// ============================================================================
// L0: Sidecar `.d.ts` Signature Extraction
// ============================================================================

#[derive(Debug, Clone)]
struct FnSigInfo {
    params: Vec<(String, Option<String>)>,
    ret_ty: Option<String>,
    type_params: Vec<String>,
}

fn load_sidecar_dts_sigs(abs_js_path: &Path) -> HashMap<String, FnSigInfo> {
    let mut sigs = HashMap::new();
    let mut candidates = Vec::new();

    // 1. Same-directory `<stem>.d.ts` / `<stem>.d.mts` / `<stem>.d.cts`
    for ext in ["d.ts", "d.mts", "d.cts"] {
        let mut p = abs_js_path.to_path_buf();
        p.set_extension(ext);
        if p.is_file() {
            candidates.push(p);
        }
    }

    // 2. Nearest `package.json` `types` / `typings` field
    if let Some(parent) = abs_js_path.parent() {
        for anc in parent.ancestors().take(3) {
            let pkg = anc.join("package.json");
            if pkg.is_file() {
                if let Ok(raw) = fs::read_to_string(&pkg) {
                    if let Ok(v) = serde_json::from_str::<serde_json::Value>(&raw) {
                        for key in ["types", "typings"] {
                            if let Some(rel) = v.get(key).and_then(|x| x.as_str()) {
                                let dts = anc.join(rel);
                                if dts.is_file() {
                                    candidates.push(dts);
                                }
                            }
                        }
                    }
                }
                break;
            }
        }
    }

    for dts_path in candidates {
        if let Ok(content) = fs::read_to_string(&dts_path) {
            parse_dts_signatures(&content, &mut sigs);
        }
    }
    sigs
}

fn parse_dts_signatures(dts: &str, out: &mut HashMap<String, FnSigInfo>) {
    for line in dts.lines() {
        let t = line.trim();
        let is_default = t.contains("default ");
        let cleaned = t
            .trim_start_matches("export ")
            .trim_start_matches("default ")
            .trim_start_matches("declare ")
            .trim_start_matches("async ");
        if let Some(rest) = cleaned.strip_prefix("function") {
            if rest.starts_with('(') || rest.starts_with(char::is_whitespace) {
                let trimmed_rest = rest.trim_start();
                if is_default && trimmed_rest.starts_with('(') {
                    if let Some((_, sig)) =
                        parse_named_ts_fn_header(&format!("default{}", trimmed_rest))
                    {
                        out.insert("default".to_string(), sig);
                    }
                } else if let Some((name, sig)) = parse_named_ts_fn_header(trimmed_rest) {
                    out.insert(name, sig);
                }
            }
        }
    }
}

fn parse_named_ts_fn_header(after_fn_kw: &str) -> Option<(String, FnSigInfo)> {
    let paren = after_fn_kw.find('(')?;
    let before_paren = after_fn_kw[..paren].trim();
    let (name, type_params) = if let Some(lt) = before_paren.find('<') {
        let gt = before_paren.rfind('>')?;
        let n = before_paren[..lt].trim().to_string();
        let tps = before_paren[lt + 1..gt]
            .split(',')
            .map(|s| s.trim().to_string())
            .filter(|s| !s.is_empty())
            .collect();
        (n, tps)
    } else {
        (before_paren.to_string(), Vec::new())
    };
    if !is_ident(&name) {
        return None;
    }
    let close = find_matching_paren(after_fn_kw, paren)?;
    let params_raw = &after_fn_kw[paren + 1..close];
    let mut params = Vec::new();
    for p in split_top_level(params_raw, ',') {
        let p = p.trim().trim_start_matches("...");
        if p.is_empty() {
            continue;
        }
        if let Some((pn, pt)) = p.split_once(':') {
            let pn_clean = pn.trim().trim_end_matches('?').to_string();
            let pt_clean = pt.trim().split('=').next().unwrap_or("").trim().to_string();
            params.push((
                pn_clean,
                if pt_clean.is_empty() {
                    None
                } else {
                    Some(pt_clean)
                },
            ));
        } else {
            let pn_clean = p
                .split('=')
                .next()
                .unwrap_or(p)
                .trim()
                .trim_end_matches('?')
                .to_string();
            params.push((pn_clean, None));
        }
    }
    let after_close = after_fn_kw[close + 1..].trim();
    let ret_ty = if let Some(after_colon) = after_close.strip_prefix(':') {
        let r = after_colon
            .split('{')
            .next()
            .unwrap_or(after_colon)
            .trim_end_matches(';')
            .trim();
        if r.is_empty() {
            None
        } else {
            Some(r.to_string())
        }
    } else {
        None
    };
    Some((
        name,
        FnSigInfo {
            params,
            ret_ty,
            type_params,
        },
    ))
}

fn parse_ts_func_signature_line(t: &str) -> Option<FnSigInfo> {
    let cleaned = t
        .trim_start_matches("export ")
        .trim_start_matches("default ")
        .trim_start_matches("async ");
    let rest = cleaned.strip_prefix("function ")?;
    parse_named_ts_fn_header(rest).map(|(_, s)| s)
}

// ============================================================================
// L1: JSDoc Annotation Parser
// ============================================================================

#[derive(Debug, Default, Clone)]
struct JsDocInfo {
    params: HashMap<String, String>,
    ret_ty: Option<String>,
    var_ty: Option<String>,
    templates: Vec<String>,
    typedef_iface: Option<String>,
}

fn normalize_jsdoc_type(raw: &str) -> String {
    let t = raw
        .trim()
        .trim_start_matches('{')
        .trim_end_matches('}')
        .trim();
    if t.is_empty() || t == "*" || t == "any" || t == "unknown" || t == "Object" || t == "object" {
        return "JsVal".to_string();
    }
    let optional = t.ends_with('=') || t.starts_with('?');
    let core = t
        .trim_end_matches('=')
        .trim_start_matches('?')
        .trim_start_matches('!');
    let mapped = match core {
        "String" | "string" => "string".to_string(),
        "Number" | "number" => "number".to_string(),
        "Boolean" | "boolean" => "boolean".to_string(),
        "void" | "undefined" => "void".to_string(),
        "null" => "JsVal".to_string(),
        s if s.starts_with("Array.<") && s.ends_with('>') => {
            let inner = normalize_jsdoc_type(&s[7..s.len() - 1]);
            format!("{}[]", inner)
        }
        s if s.starts_with("Array<") && s.ends_with('>') => {
            let inner = normalize_jsdoc_type(&s[6..s.len() - 1]);
            format!("{}[]", inner)
        }
        s if s.ends_with("[]") => {
            let inner = normalize_jsdoc_type(&s[..s.len() - 2]);
            format!("{}[]", inner)
        }
        s if s.contains('|') => {
            let parts: Vec<&str> = s.split('|').map(|p| p.trim()).collect();
            let non_null: Vec<&str> = parts
                .iter()
                .copied()
                .filter(|p| *p != "null" && *p != "undefined")
                .collect();
            if non_null.len() == 1 && non_null.len() < parts.len() {
                format!("{} | null", normalize_jsdoc_type(non_null[0]))
            } else {
                "JsVal".to_string()
            }
        }
        other => other.to_string(),
    };
    if optional && !mapped.contains("| null") && mapped != "JsVal" {
        format!("{} | null", mapped)
    } else {
        mapped
    }
}

fn parse_jsdoc_block(block_lines: &[String]) -> JsDocInfo {
    let mut info = JsDocInfo::default();
    let mut typedef_name: Option<String> = None;
    let mut typedef_props: Vec<(String, String)> = Vec::new();

    for raw in block_lines {
        let line = raw
            .trim()
            .trim_start_matches("/**")
            .trim_end_matches("*/")
            .trim_start_matches('*')
            .trim();
        if let Some(rest) = line.strip_prefix("@param") {
            let rest = rest.trim();
            if let Some((ty_raw, after)) = extract_braced(rest) {
                let name = after
                    .split_whitespace()
                    .next()
                    .unwrap_or("")
                    .trim_matches(|c| c == '[' || c == ']')
                    .split('=')
                    .next()
                    .unwrap_or("")
                    .trim();
                if is_ident(name) {
                    info.params
                        .insert(name.to_string(), normalize_jsdoc_type(&ty_raw));
                }
            }
        } else if let Some(rest) = line
            .strip_prefix("@returns")
            .or_else(|| line.strip_prefix("@return"))
        {
            if let Some((ty_raw, _)) = extract_braced(rest.trim()) {
                info.ret_ty = Some(normalize_jsdoc_type(&ty_raw));
            }
        } else if let Some(rest) = line.strip_prefix("@type") {
            if let Some((ty_raw, _)) = extract_braced(rest.trim()) {
                info.var_ty = Some(normalize_jsdoc_type(&ty_raw));
            }
        } else if let Some(rest) = line.strip_prefix("@template") {
            for tp in rest.split(',') {
                let tp = tp.trim();
                if is_ident(tp) {
                    info.templates.push(tp.to_string());
                }
            }
        } else if let Some(rest) = line.strip_prefix("@typedef") {
            if let Some((_, after)) = extract_braced(rest.trim()) {
                let name = after.split_whitespace().next().unwrap_or("").trim();
                if is_ident(name) {
                    typedef_name = Some(name.to_string());
                }
            }
        } else if let Some(rest) = line
            .strip_prefix("@property")
            .or_else(|| line.strip_prefix("@prop"))
        {
            if let Some((ty_raw, after)) = extract_braced(rest.trim()) {
                let name = after
                    .split_whitespace()
                    .next()
                    .unwrap_or("")
                    .trim_matches(|c| c == '[' || c == ']')
                    .split('=')
                    .next()
                    .unwrap_or("")
                    .trim();
                if is_ident(name) {
                    typedef_props.push((name.to_string(), normalize_jsdoc_type(&ty_raw)));
                }
            }
        }
    }

    if let Some(tname) = typedef_name {
        if !typedef_props.is_empty() {
            let mut iface = format!("export interface {} {{\n", tname);
            for (pn, pt) in typedef_props {
                iface.push_str(&format!("    {}: {};\n", pn, pt));
            }
            iface.push_str("}\n");
            info.typedef_iface = Some(iface);
        }
    }
    info
}

fn extract_braced(s: &str) -> Option<(String, &str)> {
    let start = s.find('{')?;
    let bytes = s.as_bytes();
    let mut depth = 0usize;
    let mut i = start;
    while i < bytes.len() {
        match bytes[i] {
            b'{' => depth += 1,
            b'}' => {
                depth -= 1;
                if depth == 0 {
                    return Some((s[start + 1..i].to_string(), s[i + 1..].trim()));
                }
            }
            _ => {}
        }
        i += 1;
    }
    None
}

// ============================================================================
// Stage A: CommonJS -> ESM Normalization
// ============================================================================

fn normalize_commonjs_line(line: &str, stats: &mut JsInferStats) -> String {
    let indent_len = line.len() - line.trim_start().len();
    let indent = &line[..indent_len];
    let t = line.trim();

    // `const x = require("pkg");` / `const { a, b } = require("./mod");`
    if let Some(rest) = t
        .strip_prefix("const ")
        .or_else(|| t.strip_prefix("let "))
        .or_else(|| t.strip_prefix("var "))
    {
        if let Some((lhs, rhs)) = rest.split_once('=') {
            let rhs_t = rhs.trim().trim_end_matches(';').trim();
            if let Some(req_inner) = rhs_t
                .strip_prefix("require(")
                .and_then(|s| s.strip_suffix(')'))
            {
                let mod_spec = req_inner.trim();
                let lhs_t = lhs.trim();
                stats.cjs_rewrites += 1;
                if lhs_t.starts_with('{') && lhs_t.ends_with('}') {
                    return format!("{}import {} from {};", indent, lhs_t, mod_spec);
                } else {
                    return format!("{}import {} from {};", indent, lhs_t, mod_spec);
                }
            }
        }
    }

    // `module.exports = { a, b };` -> `export { a, b };`
    // `module.exports = Foo;` -> `export default Foo;`
    if let Some(rhs) = t.strip_prefix("module.exports") {
        let rhs = rhs.trim();
        if let Some(after_eq) = rhs.strip_prefix('=') {
            let val = after_eq.trim().trim_end_matches(';').trim();
            stats.cjs_rewrites += 1;
            if val.starts_with("require(") {
                if let Some(start_q) = val.find(|c| c == '"' || c == '\'') {
                    let quote = val.as_bytes()[start_q] as char;
                    if let Some(end_rel) = val[start_q + 1..].find(quote) {
                        let spec = &val[start_q + 1..start_q + 1 + end_rel];
                        return format!("{}// [cap-migrate] re-export from \"{}\"", indent, spec);
                    }
                }
                return format!("{}// [cap-migrate] {}", indent, t);
            }
            if val.starts_with('{') && val.ends_with('}') {
                let inner = &val[1..val.len() - 1];
                let all_simple_idents = inner
                    .split(',')
                    .map(|p| p.trim())
                    .filter(|p| !p.is_empty())
                    .all(|p| is_ident(p));
                if all_simple_idents {
                    return format!("{}export {};", indent, val);
                }
                return format!("{}export default {};", indent, val);
            }
            if val.starts_with("function") || val.starts_with("async function") {
                return format!("{}export default {}", indent, val);
            }
            return format!("{}export default {};", indent, val);
        }
    }

    // `exports.foo = function(...) {` -> `export function foo(...) {`
    // `exports.bar = expr;` -> `export const bar = expr;`
    if let Some(rest) = t
        .strip_prefix("exports.")
        .or_else(|| t.strip_prefix("module.exports."))
    {
        if let Some((name, rhs)) = rest.split_once('=') {
            let name = name.trim();
            let rhs_t = rhs.trim();
            if is_ident(name) {
                stats.cjs_rewrites += 1;
                if let Some(fn_rest) = rhs_t.strip_prefix("function") {
                    let fn_rest = fn_rest.trim_start();
                    if fn_rest.starts_with('(') {
                        return format!("{}export function {}{}", indent, name, fn_rest);
                    }
                } else if let Some(fn_rest) = rhs_t.strip_prefix("async function") {
                    let fn_rest = fn_rest.trim_start();
                    if fn_rest.starts_with('(') {
                        return format!("{}export async function {}{}", indent, name, fn_rest);
                    }
                }
                return format!("{}export const {} = {}", indent, name, rhs_t);
            }
        }
    }

    line.to_string()
}

// ============================================================================
// Stage B: Prototype Constructor + `.prototype.` -> ES6 `class`
// ============================================================================

fn rewrite_prototype_classes(lines: Vec<String>, stats: &mut JsInferStats) -> Vec<String> {
    // Detect `Foo.prototype.method = function(...) { ... }`
    let mut proto_methods: HashMap<String, Vec<String>> = HashMap::new();
    let mut skip_ranges: Vec<(usize, usize)> = Vec::new();

    let mut i = 0;
    while i < lines.len() {
        let t = lines[i].trim();
        if let Some(proto_pos) = t.find(".prototype.") {
            let cls_name = t[..proto_pos].trim();
            let after_proto = &t[proto_pos + 11..];
            if is_ident(cls_name) {
                if let Some((mname, rhs)) = after_proto.split_once('=') {
                    let mname = mname.trim();
                    let rhs_t = rhs.trim();
                    if is_ident(mname)
                        && (rhs_t.starts_with("function") || rhs_t.starts_with("async function"))
                    {
                        let end_i = find_block_end(&lines, i);
                        let is_async = rhs_t.starts_with("async ");
                        let paren_pos = rhs_t.find('(').unwrap_or(rhs_t.len());
                        let header_tail = &rhs_t[paren_pos..];
                        let mut method_lines = Vec::new();
                        let prefix = if is_async { "async " } else { "" };
                        method_lines.push(format!("    {}{}{}", prefix, mname, header_tail));
                        for k in (i + 1)..=end_i {
                            let l = &lines[k];
                            if k == end_i && l.trim() == "};" {
                                method_lines.push("    }".to_string());
                            } else {
                                method_lines.push(format!("    {}", l));
                            }
                        }
                        proto_methods
                            .entry(cls_name.to_string())
                            .or_default()
                            .extend(method_lines);
                        skip_ranges.push((i, end_i));
                        i = end_i + 1;
                        continue;
                    }
                }
            }
        }
        i += 1;
    }

    if proto_methods.is_empty() {
        return lines;
    }

    let mut out = Vec::with_capacity(lines.len());
    let mut idx = 0;
    while idx < lines.len() {
        if skip_ranges.iter().any(|&(s, e)| idx >= s && idx <= e) {
            idx += 1;
            continue;
        }
        let t = lines[idx].trim();
        let exported = t.starts_with("export ");
        let body_t = t
            .trim_start_matches("export ")
            .trim_start_matches("default ");
        if let Some(after_fn) = body_t.strip_prefix("function ") {
            if let Some(paren) = after_fn.find('(') {
                let cname = after_fn[..paren].trim();
                if let Some(methods) = proto_methods.remove(cname) {
                    let end_idx = find_block_end(&lines, idx);
                    stats.proto_classes += 1;
                    let exp_kw = if exported { "export " } else { "" };
                    out.push(format!("{}class {} {{", exp_kw, cname));
                    out.push(format!("    constructor{}", &after_fn[paren..]));
                    for k in (idx + 1)..=end_idx {
                        out.push(format!("    {}", lines[k]));
                    }
                    out.extend(methods);
                    out.push("}".to_string());
                    idx = end_idx + 1;
                    continue;
                }
            }
        }
        out.push(lines[idx].clone());
        idx += 1;
    }
    out
}

// ============================================================================
// Stage C: Five-Tier Type Recovery Funnel (L0 -> L1 -> L2 -> L3 -> L4)
// ============================================================================

pub fn preprocess_js_to_typed_ts(
    source: &str,
    abs_js_path: Option<&Path>,
    call_sites: &ProjectCallSiteIndex,
) -> JsPreprocessResult {
    let mut stats = JsInferStats::default();
    let dts_sigs = abs_js_path.map(load_sidecar_dts_sigs).unwrap_or_default();

    // Stage A: CJS -> ESM
    let cjs_lines: Vec<String> = source
        .lines()
        .map(|l| normalize_commonjs_line(l, &mut stats))
        .collect();

    // Stage B: Prototype -> ES6 class
    let lines = rewrite_prototype_classes(cjs_lines, &mut stats);

    // Stage C: Walk top-level / arrow / class-method function declarations with JSDoc capture
    let mut out_lines: Vec<String> = Vec::with_capacity(lines.len() + 16);
    let mut used_jsval = false;
    let mut pending_jsdoc: Option<JsDocInfo> = None;
    let mut brace_depth: i32 = 0;
    let mut class_body_depths: Vec<i32> = Vec::new();
    let mut pending_class_header = false;

    let mut i = 0;
    while i < lines.len() {
        let line = &lines[i];
        let trimmed = line.trim();

        // Capture `/** ... */` JSDoc block
        if trimmed.starts_with("/**") {
            let mut doc_lines = vec![line.clone()];
            if !trimmed.ends_with("*/") || trimmed == "/**" {
                while i + 1 < lines.len() {
                    i += 1;
                    doc_lines.push(lines[i].clone());
                    if lines[i].trim().ends_with("*/") {
                        break;
                    }
                }
            }
            let doc = parse_jsdoc_block(&doc_lines);
            if let Some(iface) = &doc.typedef_iface {
                out_lines.push(iface.clone());
            }
            for dl in doc_lines {
                out_lines.push(dl);
            }
            pending_jsdoc = Some(doc);
            i += 1;
            continue;
        }

        let in_class_member_scope = class_body_depths.last().copied() == Some(brace_depth);
        let starts_class = is_class_decl_header(trimmed);
        let (delta, saw_open_brace) = brace_delta(line);

        // 1. Handle untyped `function name(params) {` and `export default function(params) {`
        let emitted = if is_untyped_js_function_header(trimmed) {
            let block_end = find_block_end(&lines, i);
            let body_slice = &lines[i..=block_end];
            let rewritten = annotate_js_function_header(
                line,
                body_slice,
                &dts_sigs,
                pending_jsdoc.as_ref(),
                call_sites,
                &mut stats,
                &mut used_jsval,
            );
            pending_jsdoc = None;
            rewritten
        }
        // 2. Handle arrow functions: `export const fnName = (a, b) => { ... }` and `const fnName = (a, b) => expr`
        else if let Some(arrow_info) = parse_arrow_fn_header(trimmed) {
            let rewritten = annotate_arrow_fn_header(
                line,
                &arrow_info,
                &lines,
                i,
                &dts_sigs,
                pending_jsdoc.as_ref(),
                call_sites,
                &mut stats,
                &mut used_jsval,
            );
            pending_jsdoc = None;
            rewritten
        }
        // 3. Handle untyped class methods: `methodName(a, b) { ... }`
        else if in_class_member_scope && is_class_method_header(trimmed) {
            let block_end = find_block_end(&lines, i);
            let body_slice = &lines[i..=block_end];
            let rewritten = annotate_class_method_header(
                line,
                body_slice,
                &dts_sigs,
                pending_jsdoc.as_ref(),
                call_sites,
                &mut stats,
                &mut used_jsval,
            );
            pending_jsdoc = None;
            rewritten
        }
        // 4. Handle JSDoc `@type {T}` on `const/let/var x = ...`
        else if let Some(doc) = pending_jsdoc.take() {
            if let Some(var_ty) = doc.var_ty {
                if let Some(rewritten) = inject_var_type_annotation(line, &var_ty) {
                    stats.l1_jsdoc += 1;
                    if var_ty == "JsVal" {
                        used_jsval = true;
                    }
                    rewritten
                } else {
                    line.clone()
                }
            } else {
                line.clone()
            }
        } else {
            line.clone()
        };

        // Update brace depth and class scope stack after processing the line
        let prev_depth = brace_depth;
        brace_depth = (brace_depth + delta).max(0);
        if starts_class {
            if saw_open_brace {
                if brace_depth > prev_depth {
                    class_body_depths.push(brace_depth);
                }
            } else {
                pending_class_header = true;
            }
        } else if pending_class_header && saw_open_brace {
            pending_class_header = false;
            if brace_depth > prev_depth {
                class_body_depths.push(brace_depth);
            }
        }
        while let Some(&d) = class_body_depths.last() {
            if brace_depth < d {
                class_body_depths.pop();
            } else {
                break;
            }
        }

        out_lines.push(emitted);
        i += 1;
    }

    let mut final_src = String::new();
    if used_jsval {
        final_src.push_str("import { JsVal } from \"cap:js/value\";\n");
    }
    for l in out_lines {
        final_src.push_str(&l);
        final_src.push('\n');
    }

    JsPreprocessResult {
        typed_ts: final_src,
        stats,
        used_jsval,
    }
}

struct ResolvedFnSig {
    generic_params: Vec<String>,
    new_params: Vec<String>,
    ret_annot: String,
}

fn resolve_fn_signature(
    fn_name: Option<&str>,
    params_raw: &str,
    body_lines: &[String],
    arrow_expr: Option<&str>,
    has_explicit_ret: bool,
    allow_return_annot: bool,
    allow_l3_generic: bool,
    dts_sigs: &HashMap<String, FnSigInfo>,
    jsdoc: Option<&JsDocInfo>,
    call_sites: &ProjectCallSiteIndex,
    stats: &mut JsInferStats,
    used_jsval: &mut bool,
) -> ResolvedFnSig {
    let body_text = match arrow_expr {
        Some(expr) => expr.to_string(),
        None => body_lines.join("\n"),
    };
    let dts_sig = fn_name.and_then(|n| dts_sigs.get(n));
    let call_args = fn_name.and_then(|n| call_sites.call_arg_types.get(n));

    let raw_params: Vec<String> = split_top_level(params_raw, ',')
        .into_iter()
        .map(|s| s.trim().to_string())
        .filter(|s| !s.is_empty())
        .collect();

    let mut generic_params: Vec<String> = Vec::new();
    if let Some(doc) = jsdoc {
        generic_params.extend(doc.templates.clone());
    } else if let Some(ds) = dts_sig {
        generic_params.extend(ds.type_params.clone());
    }

    let mut param_types: HashMap<String, String> = HashMap::new();
    let mut new_params: Vec<String> = Vec::new();
    let mut l3_generic_ret: Option<String> = None;

    for (idx, p_raw) in raw_params.iter().enumerate() {
        // Already has an explicit TS type annotation? Keep as-is.
        if has_explicit_param_type(p_raw) {
            if let Some((pn, pt)) = p_raw.split_once(':') {
                let pt_s = pt.split('=').next().unwrap_or(pt).trim().to_string();
                param_types.insert(pn.trim().trim_start_matches("...").to_string(), pt_s);
            }
            new_params.push(p_raw.clone());
            continue;
        }

        let is_rest = p_raw.starts_with("...");
        let p_no_rest = p_raw.trim_start_matches("...");
        let (pname, default_val) = match p_no_rest.split_once('=') {
            Some((l, r)) => (l.trim(), Some(r.trim())),
            None => (p_no_rest.trim(), None),
        };

        if !is_ident(pname) {
            // Destructured parameter: keep with `: JsVal`
            *used_jsval = true;
            stats.l4_jsval += 1;
            new_params.push(format!("{}: JsVal", p_raw));
            continue;
        }

        let is_passthrough = allow_l3_generic
            && raw_params.len() == 1
            && match arrow_expr {
                Some(expr) => expr.trim() == pname,
                None => is_pure_passthrough_body(pname, body_lines),
            };

        // L0: Sidecar .d.ts
        let resolved_ty = if let Some(ty) = dts_sig
            .and_then(|s| s.params.get(idx))
            .and_then(|(_, t)| t.clone())
        {
            stats.l0_dts += 1;
            ty
        }
        // L1: JSDoc @param
        else if let Some(ty) = jsdoc.and_then(|d| d.params.get(pname)).cloned() {
            stats.l1_jsdoc += 1;
            ty
        }
        // L2a: Default parameter literal
        else if let Some(def) = default_val.and_then(|d| infer_expr_type(d, &param_types)) {
            stats.l2_inferred += 1;
            def
        }
        // L2b: Cross-file TS -> JS call-site argument propagation
        else if let Some(ty) = call_args
            .and_then(|v| v.get(idx))
            .and_then(|o| o.clone())
            .filter(|t| t != "JsVal")
        {
            stats.l2_inferred += 1;
            ty
        }
        // L2c: Intra-function body usage constraints
        else if let Some(ty) = infer_param_from_body(pname, &body_text) {
            stats.l2_inferred += 1;
            ty
        }
        // L3: Pure polymorphic passthrough (e.g. `function identity(x) { return x; }` or `const id = (x) => x`)
        else if is_passthrough {
            stats.l3_generic += 1;
            if generic_params.is_empty() {
                generic_params.push("T".to_string());
            }
            l3_generic_ret = Some("T".to_string());
            "T".to_string()
        }
        // L4: Explicit JsVal fallback
        else {
            stats.l4_jsval += 1;
            *used_jsval = true;
            if is_rest {
                "JsVal[]".to_string()
            } else {
                "JsVal".to_string()
            }
        };

        if resolved_ty == "JsVal" || resolved_ty == "JsVal[]" {
            *used_jsval = true;
        }
        param_types.insert(pname.to_string(), resolved_ty.clone());

        let rest_prefix = if is_rest { "..." } else { "" };
        if let Some(def) = default_val {
            new_params.push(format!(
                "{}{}: {} = {}",
                rest_prefix, pname, resolved_ty, def
            ));
        } else {
            new_params.push(format!("{}{}: {}", rest_prefix, pname, resolved_ty));
        }
    }

    // Determine return type if allowed and not already explicitly annotated
    let ret_annot = if !allow_return_annot || has_explicit_ret {
        String::new()
    } else if let Some(r) = dts_sig.and_then(|s| s.ret_ty.clone()) {
        stats.l0_dts += 1;
        format!(": {}", r)
    } else if let Some(r) = jsdoc.and_then(|d| d.ret_ty.clone()) {
        stats.l1_jsdoc += 1;
        if r == "JsVal" {
            *used_jsval = true;
        }
        format!(": {}", r)
    } else if let Some(r) = l3_generic_ret {
        format!(": {}", r)
    } else if let Some(expr) = arrow_expr {
        let expr_t = expr.trim();
        if expr_t.is_empty() {
            String::new()
        } else if let Some(r) = infer_expr_type(expr_t, &param_types) {
            stats.l2_inferred += 1;
            if r == "JsVal" {
                *used_jsval = true;
            }
            if r == "void" {
                String::new()
            } else {
                format!(": {}", r)
            }
        } else {
            stats.l4_jsval += 1;
            *used_jsval = true;
            ": JsVal".to_string()
        }
    } else if let Some(r) = infer_return_type_from_body(body_lines, &param_types) {
        stats.l2_inferred += 1;
        if r == "JsVal" {
            *used_jsval = true;
        }
        if r == "void" {
            String::new()
        } else {
            format!(": {}", r)
        }
    } else {
        String::new()
    };

    ResolvedFnSig {
        generic_params,
        new_params,
        ret_annot,
    }
}

fn find_function_keyword(trimmed: &str) -> Option<usize> {
    let bytes = trimmed.as_bytes();
    let needle = b"function";
    let mut start = 0;
    while let Some(rel) = trimmed[start..].find("function") {
        let pos = start + rel;
        let before_ok = pos == 0
            || !(bytes[pos - 1].is_ascii_alphanumeric()
                || bytes[pos - 1] == b'_'
                || bytes[pos - 1] == b'$');
        let end = pos + needle.len();
        let after_ok =
            end < bytes.len() && (bytes[end].is_ascii_whitespace() || bytes[end] == b'(');
        if before_ok && after_ok {
            return Some(pos);
        }
        start = pos + needle.len();
    }
    None
}

fn is_untyped_js_function_header(trimmed: &str) -> bool {
    let rest = trimmed
        .trim_start_matches("export ")
        .trim_start_matches("default ")
        .trim_start_matches("async ");
    if let Some(after_fn) = rest.strip_prefix("function") {
        if let Some(paren) = after_fn.find('(') {
            let name = after_fn[..paren].trim();
            if name.is_empty() {
                // Anonymous default-exported function: `export default [async] function(a, b) {`
                return trimmed.starts_with("export default ") && after_fn.contains(')');
            }
            return after_fn.starts_with(char::is_whitespace)
                && is_ident(name)
                && after_fn.contains(')');
        }
    }
    false
}

fn annotate_js_function_header(
    line: &str,
    body_lines: &[String],
    dts_sigs: &HashMap<String, FnSigInfo>,
    jsdoc: Option<&JsDocInfo>,
    call_sites: &ProjectCallSiteIndex,
    stats: &mut JsInferStats,
    used_jsval: &mut bool,
) -> String {
    let indent_len = line.len() - line.trim_start().len();
    let indent = &line[..indent_len];
    let trimmed = line.trim();

    let fn_kw_pos = match find_function_keyword(trimmed) {
        Some(p) => p,
        None => return line.to_string(),
    };
    let prefix = &trimmed[..fn_kw_pos + 8]; // up to end of `function`
    let after_fn = &trimmed[fn_kw_pos + 8..];
    let paren = match after_fn.find('(') {
        Some(p) => p,
        None => return line.to_string(),
    };
    let close = match find_matching_paren(after_fn, paren) {
        Some(c) => c,
        None => return line.to_string(),
    };

    let before_paren = &after_fn[..paren];
    let fn_name = before_paren.trim();
    let params_raw = &after_fn[paren + 1..close];
    let tail = &after_fn[close + 1..];
    let has_explicit_ret = tail.trim_start().starts_with(':');

    let lookup_name = if fn_name.is_empty() {
        Some("default")
    } else {
        Some(fn_name)
    };

    let resolved = resolve_fn_signature(
        lookup_name,
        params_raw,
        body_lines,
        None,
        has_explicit_ret,
        true,
        true,
        dts_sigs,
        jsdoc,
        call_sites,
        stats,
        used_jsval,
    );

    let gp_str = if resolved.generic_params.is_empty() {
        String::new()
    } else {
        format!("<{}>", resolved.generic_params.join(", "))
    };

    format!(
        "{}{}{}{}({}){}{}",
        indent,
        prefix,
        before_paren,
        gp_str,
        resolved.new_params.join(", "),
        resolved.ret_annot,
        tail
    )
}

struct ArrowFnHeader<'a> {
    decl_kw: &'a str,
    fn_name: &'a str,
    is_async: bool,
    params_raw: &'a str,
    has_explicit_ret: bool,
    after_close: &'a str,
    after_arrow: &'a str,
    single_bare_param: bool,
}

fn parse_arrow_fn_header(trimmed: &str) -> Option<ArrowFnHeader<'_>> {
    let decl_kw = [
        "export const ",
        "export let ",
        "export var ",
        "const ",
        "let ",
        "var ",
    ]
    .into_iter()
    .find(|kw| trimmed.starts_with(kw))?;

    let rest = &trimmed[decl_kw.len()..];
    let eq_pos = rest.find('=')?;
    let rhs_all = &rest[eq_pos + 1..];
    // Reject `==` or `=>`
    if rhs_all.starts_with('=') || rhs_all.starts_with('>') {
        return None;
    }
    let fn_name = rest[..eq_pos].trim();
    if !is_ident(fn_name) {
        return None;
    }

    let rhs_trim = rhs_all.trim_start();
    let (is_async, after_async) = if let Some(s) = rhs_trim.strip_prefix("async") {
        if s.starts_with(char::is_whitespace) {
            (true, s.trim_start())
        } else {
            (false, rhs_trim)
        }
    } else {
        (false, rhs_trim)
    };

    if after_async.starts_with('(') {
        let close = find_matching_paren(after_async, 0)?;
        let params_raw = &after_async[1..close];
        let after_close = &after_async[close + 1..];
        let arrow_pos = after_close.find("=>")?;
        let between = after_close[..arrow_pos].trim();
        if !between.is_empty() && !between.starts_with(':') {
            return None;
        }
        if between.contains('{') || between.contains(';') {
            return None;
        }
        let has_explicit_ret = between.starts_with(':');
        let after_arrow = &after_close[arrow_pos + 2..];
        Some(ArrowFnHeader {
            decl_kw,
            fn_name,
            is_async,
            params_raw,
            has_explicit_ret,
            after_close,
            after_arrow,
            single_bare_param: false,
        })
    } else {
        // Single bare parameter without parens: `const double = x => x * 2;`
        let arrow_pos = after_async.find("=>")?;
        let single_param = after_async[..arrow_pos].trim();
        if !is_ident(single_param) || is_js_keyword(single_param) {
            return None;
        }
        let after_arrow = &after_async[arrow_pos + 2..];
        Some(ArrowFnHeader {
            decl_kw,
            fn_name,
            is_async,
            params_raw: single_param,
            has_explicit_ret: false,
            after_close: &after_async[arrow_pos..],
            after_arrow,
            single_bare_param: true,
        })
    }
}

fn annotate_arrow_fn_header(
    line: &str,
    info: &ArrowFnHeader<'_>,
    lines: &[String],
    line_idx: usize,
    dts_sigs: &HashMap<String, FnSigInfo>,
    jsdoc: Option<&JsDocInfo>,
    call_sites: &ProjectCallSiteIndex,
    stats: &mut JsInferStats,
    used_jsval: &mut bool,
) -> String {
    let indent_len = line.len() - line.trim_start().len();
    let indent = &line[..indent_len];

    let after_arrow_trim = info.after_arrow.trim_start();
    let is_block_body = after_arrow_trim.starts_with('{');

    let (body_slice, arrow_expr_owned): (&[String], Option<String>) = if is_block_body {
        let block_end = find_block_end(lines, line_idx);
        (&lines[line_idx..=block_end], None)
    } else {
        let expr_raw = if after_arrow_trim.is_empty() {
            lines.get(line_idx + 1).map(|s| s.trim()).unwrap_or("")
        } else {
            after_arrow_trim
        };
        let expr_clean = expr_raw.trim_end_matches(';').trim().to_string();
        (&lines[line_idx..=line_idx], Some(expr_clean))
    };

    let resolved = resolve_fn_signature(
        Some(info.fn_name),
        info.params_raw,
        body_slice,
        arrow_expr_owned.as_deref(),
        info.has_explicit_ret,
        true,
        true,
        dts_sigs,
        jsdoc,
        call_sites,
        stats,
        used_jsval,
    );

    let async_prefix = if info.is_async { "async " } else { "" };
    let gp_str = if resolved.generic_params.is_empty() {
        String::new()
    } else {
        format!("<{}>", resolved.generic_params.join(", "))
    };

    if info.single_bare_param {
        format!(
            "{}{}{} = {}{}({}){} =>{}",
            indent,
            info.decl_kw,
            info.fn_name,
            async_prefix,
            gp_str,
            resolved.new_params.join(", "),
            resolved.ret_annot,
            info.after_arrow
        )
    } else {
        format!(
            "{}{}{} = {}{}({}){}{}",
            indent,
            info.decl_kw,
            info.fn_name,
            async_prefix,
            gp_str,
            resolved.new_params.join(", "),
            resolved.ret_annot,
            info.after_close
        )
    }
}

fn is_class_decl_header(trimmed: &str) -> bool {
    let rest = trimmed
        .trim_start_matches("export ")
        .trim_start_matches("default ")
        .trim_start_matches("abstract ");
    rest.starts_with("class ") || rest == "class{"
}

fn split_class_method_header(trimmed: &str) -> Option<(&str, &str, &str, &str, bool, bool)> {
    let mut rest = trimmed;
    let mut has_get = false;
    let mut has_set = false;

    loop {
        let prev = rest;
        for kw in [
            "public ",
            "private ",
            "protected ",
            "static ",
            "async ",
            "get ",
            "set ",
        ] {
            if let Some(after) = rest.strip_prefix(kw) {
                if kw == "get " {
                    has_get = true;
                } else if kw == "set " {
                    has_set = true;
                }
                rest = after.trim_start();
                break;
            }
        }
        if rest.len() == prev.len() {
            break;
        }
    }

    let mod_prefix_len = trimmed.len() - rest.len();
    let modifier_prefix = &trimmed[..mod_prefix_len];

    let paren = rest.find('(')?;
    let method_name = rest[..paren].trim();
    if !is_ident(method_name) || is_js_keyword(method_name) {
        return None;
    }

    let close = find_matching_paren(rest, paren)?;
    let params_raw = &rest[paren + 1..close];
    let tail = &rest[close + 1..];
    let tail_trim = tail.trim_start();
    if !(tail_trim.starts_with('{') || (tail_trim.starts_with(':') && tail_trim.contains('{'))) {
        return None;
    }

    Some((
        modifier_prefix,
        method_name,
        params_raw,
        tail,
        has_get,
        has_set,
    ))
}

fn is_class_method_header(trimmed: &str) -> bool {
    split_class_method_header(trimmed).is_some()
}

fn annotate_class_method_header(
    line: &str,
    body_lines: &[String],
    dts_sigs: &HashMap<String, FnSigInfo>,
    jsdoc: Option<&JsDocInfo>,
    call_sites: &ProjectCallSiteIndex,
    stats: &mut JsInferStats,
    used_jsval: &mut bool,
) -> String {
    let indent_len = line.len() - line.trim_start().len();
    let indent = &line[..indent_len];
    let trimmed = line.trim();

    let (modifier_prefix, method_name, params_raw, tail, has_get, has_set) =
        match split_class_method_header(trimmed) {
            Some(parts) => parts,
            None => return line.to_string(),
        };

    let has_explicit_ret = tail.trim_start().starts_with(':');
    let is_ctor_or_setter = method_name == "constructor" || has_set;
    let allow_return_annot = !is_ctor_or_setter;
    let allow_l3_generic = !is_ctor_or_setter && !has_get;

    let resolved = resolve_fn_signature(
        None,
        params_raw,
        body_lines,
        None,
        has_explicit_ret,
        allow_return_annot,
        allow_l3_generic,
        dts_sigs,
        jsdoc,
        call_sites,
        stats,
        used_jsval,
    );

    let gp_str = if resolved.generic_params.is_empty() {
        String::new()
    } else {
        format!("<{}>", resolved.generic_params.join(", "))
    };

    format!(
        "{}{}{}{}({}){}{}",
        indent,
        modifier_prefix,
        method_name,
        gp_str,
        resolved.new_params.join(", "),
        resolved.ret_annot,
        tail
    )
}

fn brace_delta(line: &str) -> (i32, bool) {
    let bytes = line.as_bytes();
    let mut i = 0;
    let mut delta: i32 = 0;
    let mut saw_open = false;
    let mut in_str: Option<u8> = None;

    while i < bytes.len() {
        let b = bytes[i];
        if let Some(q) = in_str {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == q {
                in_str = None;
            }
            i += 1;
            continue;
        }
        if b == b'/' && i + 1 < bytes.len() && bytes[i + 1] == b'/' {
            break;
        }
        match b {
            b'"' | b'\'' | b'`' => in_str = Some(b),
            b'{' => {
                delta += 1;
                saw_open = true;
            }
            b'}' => {
                delta -= 1;
            }
            _ => {}
        }
        i += 1;
    }
    (delta, saw_open)
}

fn has_explicit_param_type(p: &str) -> bool {
    let before_eq = p.split('=').next().unwrap_or(p);
    before_eq.contains(':')
}

fn inject_var_type_annotation(line: &str, ty: &str) -> Option<String> {
    let indent_len = line.len() - line.trim_start().len();
    let indent = &line[..indent_len];
    let t = line.trim();
    for kw in ["export const ", "export let ", "const ", "let ", "var "] {
        if let Some(rest) = t.strip_prefix(kw) {
            if let Some((lhs, rhs)) = rest.split_once('=') {
                let lhs_t = lhs.trim();
                if is_ident(lhs_t) && !lhs_t.contains(':') {
                    return Some(format!("{}{}{}: {} ={}", indent, kw, lhs_t, ty, rhs));
                }
            }
        }
    }
    None
}

// ============================================================================
// L2 Static Type Inference Helpers
// ============================================================================

fn infer_expr_type(expr: &str, env: &HashMap<String, String>) -> Option<String> {
    let e = expr.trim();
    if e.is_empty() {
        return None;
    }
    if e.starts_with('(') && e.ends_with(')') && find_matching_paren(e, 0) == Some(e.len() - 1) {
        return infer_expr_type(&e[1..e.len() - 1], env);
    }
    if (e.starts_with('"') && e.ends_with('"'))
        || (e.starts_with('\'') && e.ends_with('\''))
        || (e.starts_with('`') && e.ends_with('`'))
    {
        return Some("string".to_string());
    }
    if e == "true" || e == "false" {
        return Some("boolean".to_string());
    }
    if e.parse::<f64>().is_ok() {
        return Some("number".to_string());
    }
    if let Some(ty) = env.get(e) {
        return Some(ty.clone());
    }
    // Simple arithmetic / comparison expressions
    if e.contains(" === ")
        || e.contains(" !== ")
        || e.contains(" == ")
        || e.contains(" != ")
        || e.contains(" >= ")
        || e.contains(" <= ")
        || e.contains(" > ")
        || e.contains(" < ")
        || e.contains(" && ")
        || e.contains(" || ")
        || e.starts_with('!')
        || e.starts_with("Array.isArray(")
        || e.contains(".startsWith(")
        || e.contains(".endsWith(")
        || e.contains(".includes(")
    {
        return Some("boolean".to_string());
    }
    if e.contains(" * ")
        || e.contains(" / ")
        || e.contains(" - ")
        || e.contains(" % ")
        || e.starts_with("Math.")
        || e.starts_with("Number(")
        || e.starts_with("parseInt(")
        || e.starts_with("parseFloat(")
        || e.ends_with(".length")
        || e.contains(".indexOf(")
        || e.contains(".lastIndexOf(")
        || e.contains(".charCodeAt(")
    {
        return Some("number".to_string());
    }
    if e.contains(".trim(")
        || e.contains(".trimStart(")
        || e.contains(".trimEnd(")
        || e.contains(".toLowerCase(")
        || e.contains(".toUpperCase(")
        || e.contains(".replace(")
        || e.contains(".replaceAll(")
        || e.contains(".substring(")
        || e.contains(".padStart(")
        || e.contains(".padEnd(")
        || e.contains(".repeat(")
        || e.contains(".charAt(")
        || e.contains(".join(")
        || e.starts_with("String(")
    {
        return Some("string".to_string());
    }
    if e.contains(" + ") {
        let parts: Vec<&str> = e.split(" + ").collect();
        let mut has_str = false;
        let mut all_num = true;
        for p in parts {
            match infer_expr_type(p, env).as_deref() {
                Some("string") => {
                    has_str = true;
                    all_num = false;
                }
                Some("number") => {}
                _ => all_num = false,
            }
        }
        if has_str {
            return Some("string".to_string());
        }
        if all_num {
            return Some("number".to_string());
        }
    }
    None
}

fn infer_param_from_body(pname: &str, body: &str) -> Option<String> {
    // 1. Control-flow narrowing (`typeof p === "string"`, `Array.isArray(p)`)
    for (needle, ty) in [
        (format!("typeof {} === \"string\"", pname), "string"),
        (format!("typeof {} === 'string'", pname), "string"),
        (format!("typeof {} === \"number\"", pname), "number"),
        (format!("typeof {} === 'number'", pname), "number"),
        (format!("typeof {} === \"boolean\"", pname), "boolean"),
        (format!("typeof {} === 'boolean'", pname), "boolean"),
        (format!("Array.isArray({})", pname), "JsVal[]"),
    ] {
        if body.contains(&needle) {
            return Some(ty.to_string());
        }
    }

    // 2. String method constraints
    for m in [
        "startsWith(",
        "endsWith(",
        "trim(",
        "trimStart(",
        "trimEnd(",
        "split(",
        "toLowerCase(",
        "toUpperCase(",
        "replace(",
        "replaceAll(",
        "substring(",
        "charCodeAt(",
        "charAt(",
        "padStart(",
        "padEnd(",
        "repeat(",
        "match(",
    ] {
        if body.contains(&format!("{}.{}", pname, m)) {
            return Some("string".to_string());
        }
    }

    // 3. Array method constraints
    for m in [
        "push(", "pop(", "shift(", "unshift(", "forEach(", "map(", "filter(", "reduce(",
    ] {
        if body.contains(&format!("{}.{}", pname, m)) {
            return Some("JsVal[]".to_string());
        }
    }

    // 4. Numeric operator / Math constraints
    for pat in [
        format!("Math.floor({})", pname),
        format!("Math.ceil({})", pname),
        format!("Math.round({})", pname),
        format!("Math.abs({})", pname),
        format!("Math.sqrt({})", pname),
        format!("{} * ", pname),
        format!(" * {}", pname),
        format!("{} / ", pname),
        format!(" / {}", pname),
        format!("{} - ", pname),
        format!(" - {}", pname),
        format!("{} % ", pname),
        format!("{} > ", pname),
        format!("{} < ", pname),
        format!("{} >= ", pname),
        format!("{} <= ", pname),
    ] {
        if body.contains(&pat) {
            return Some("number".to_string());
        }
    }

    None
}

fn is_pure_passthrough_body(pname: &str, body_lines: &[String]) -> bool {
    let mut non_empty_body: Vec<&str> = Vec::new();
    for (idx, l) in body_lines.iter().enumerate() {
        let t = l.trim();
        if idx == 0 {
            // Check single-line `function id(x) { return x; }` or `const id = (x) => { return x; };`
            if let Some(brace) = t.find('{') {
                let inner = t[brace + 1..]
                    .trim()
                    .trim_end_matches(';')
                    .trim()
                    .trim_end_matches('}')
                    .trim();
                if !inner.is_empty() {
                    non_empty_body.push(inner);
                }
            }
            continue;
        }
        if t.is_empty() || t == "}" || t == "};" {
            continue;
        }
        non_empty_body.push(t);
    }
    non_empty_body.len() == 1
        && (non_empty_body[0] == format!("return {};", pname)
            || non_empty_body[0] == format!("return {}", pname))
}

fn find_return_keyword(s: &str) -> Option<usize> {
    let bytes = s.as_bytes();
    let needle = b"return";
    let mut start = 0;
    while let Some(rel) = s[start..].find("return") {
        let pos = start + rel;
        let before_ok = pos == 0
            || !(bytes[pos - 1].is_ascii_alphanumeric()
                || bytes[pos - 1] == b'_'
                || bytes[pos - 1] == b'$');
        let end = pos + needle.len();
        let after_ok = end == bytes.len()
            || !(bytes[end].is_ascii_alphanumeric() || bytes[end] == b'_' || bytes[end] == b'$');
        if before_ok && after_ok {
            return Some(pos);
        }
        start = pos + needle.len();
    }
    None
}

fn infer_return_type_from_body(
    body_lines: &[String],
    param_types: &HashMap<String, String>,
) -> Option<String> {
    let mut env = param_types.clone();
    let mut ret_types: Vec<String> = Vec::new();
    let mut saw_bare_return = false;

    for l in body_lines {
        let t = l.trim();
        if let Some(rest) = t
            .strip_prefix("const ")
            .or_else(|| t.strip_prefix("let "))
            .or_else(|| t.strip_prefix("var "))
        {
            if let Some((lhs, rhs)) = rest.split_once('=') {
                let lhs_t = lhs.trim();
                if is_ident(lhs_t) {
                    if let Some(ty) = infer_expr_type(rhs.trim_end_matches(';').trim(), &env) {
                        env.insert(lhs_t.to_string(), ty);
                    }
                }
            }
        }
        if let Some(pos) = find_return_keyword(t) {
            let after = t[pos + 6..].trim();
            if after.is_empty() || after.starts_with(';') || after.starts_with('}') {
                saw_bare_return = true;
            } else {
                let expr = after
                    .split(';')
                    .next()
                    .unwrap_or(after)
                    .trim_end_matches('}')
                    .trim();
                if let Some(ty) = infer_expr_type(expr, &env) {
                    ret_types.push(ty);
                } else {
                    ret_types.push("JsVal".to_string());
                }
            }
        }
    }

    if ret_types.is_empty() {
        return if saw_bare_return {
            Some("void".to_string())
        } else {
            None
        };
    }

    let unique: HashSet<&String> = ret_types.iter().collect();
    if unique.len() == 1 {
        Some(ret_types[0].clone())
    } else {
        Some("JsVal".to_string())
    }
}

// ============================================================================
// Lexical Helpers
// ============================================================================

fn is_ident(s: &str) -> bool {
    let mut chars = s.chars();
    match chars.next() {
        Some(c) if c.is_ascii_alphabetic() || c == '_' || c == '$' => {
            chars.all(|c| c.is_ascii_alphanumeric() || c == '_' || c == '$')
        }
        _ => false,
    }
}

fn is_js_keyword(s: &str) -> bool {
    matches!(
        s,
        "if" | "else"
            | "for"
            | "while"
            | "switch"
            | "case"
            | "return"
            | "function"
            | "const"
            | "let"
            | "var"
            | "class"
            | "new"
            | "typeof"
            | "throw"
            | "catch"
            | "try"
            | "import"
            | "export"
            | "await"
            | "async"
            | "require"
    )
}

fn find_matching_paren(s: &str, open_pos: usize) -> Option<usize> {
    let bytes = s.as_bytes();
    let mut depth = 0usize;
    let mut i = open_pos;
    while i < bytes.len() {
        match bytes[i] {
            b'(' => depth += 1,
            b')' => {
                depth -= 1;
                if depth == 0 {
                    return Some(i);
                }
            }
            _ => {}
        }
        i += 1;
    }
    None
}

fn split_top_level(s: &str, sep: char) -> Vec<String> {
    let mut out = Vec::new();
    let mut cur = String::new();
    let mut depth_paren = 0usize;
    let mut depth_brace = 0usize;
    let mut depth_bracket = 0usize;
    let mut depth_angle = 0usize;
    let mut in_str: Option<char> = None;

    for c in s.chars() {
        if let Some(q) = in_str {
            cur.push(c);
            if c == q {
                in_str = None;
            }
            continue;
        }
        match c {
            '"' | '\'' | '`' => {
                in_str = Some(c);
                cur.push(c);
            }
            '(' => {
                depth_paren += 1;
                cur.push(c);
            }
            ')' => {
                depth_paren = depth_paren.saturating_sub(1);
                cur.push(c);
            }
            '{' => {
                depth_brace += 1;
                cur.push(c);
            }
            '}' => {
                depth_brace = depth_brace.saturating_sub(1);
                cur.push(c);
            }
            '[' => {
                depth_bracket += 1;
                cur.push(c);
            }
            ']' => {
                depth_bracket = depth_bracket.saturating_sub(1);
                cur.push(c);
            }
            '<' => {
                depth_angle += 1;
                cur.push(c);
            }
            '>' => {
                depth_angle = depth_angle.saturating_sub(1);
                cur.push(c);
            }
            x if x == sep
                && depth_paren == 0
                && depth_brace == 0
                && depth_bracket == 0
                && depth_angle == 0 =>
            {
                out.push(cur.trim().to_string());
                cur.clear();
            }
            _ => cur.push(c),
        }
    }
    if !cur.trim().is_empty() {
        out.push(cur.trim().to_string());
    }
    out
}

fn find_block_end(lines: &[String], start_line: usize) -> usize {
    let mut depth: i32 = 0;
    let mut saw_open = false;
    for (idx, l) in lines.iter().enumerate().skip(start_line) {
        for c in l.chars() {
            if c == '{' {
                depth += 1;
                saw_open = true;
            } else if c == '}' {
                depth -= 1;
            }
        }
        if saw_open && depth <= 0 {
            return idx;
        }
    }
    start_line
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_five_tier_js_recovery_and_cjs_normalization() {
        let js = r#"
const path = require("path");

/**
 * @param {string} prefix
 * @param {number} count
 * @returns {string}
 */
export function formatTag(prefix, count) {
    return prefix + count;
}

export function doubleNum(x) {
    return x * 2;
}

export function identity(v) {
    return v;
}

export function dynamicPick(obj, key) {
    return obj[key];
}

module.exports = { formatTag, doubleNum, identity, dynamicPick };
"#;
        let call_sites = ProjectCallSiteIndex::default();
        let res = preprocess_js_to_typed_ts(js, None, &call_sites);
        assert!(res.typed_ts.contains("import path from \"path\";"));
        assert!(res
            .typed_ts
            .contains("export function formatTag(prefix: string, count: number): string"));
        assert!(res
            .typed_ts
            .contains("export function doubleNum(x: number): number"));
        assert!(res
            .typed_ts
            .contains("export function identity<T>(v: T): T"));
        assert!(res
            .typed_ts
            .contains("export function dynamicPick(obj: JsVal, key: JsVal): JsVal"));
        assert!(res
            .typed_ts
            .contains("import { JsVal } from \"cap:js/value\";"));
        assert!(res.used_jsval);
        assert!(res.stats.l1_jsdoc >= 3);
        assert!(res.stats.l2_inferred >= 2);
        assert_eq!(res.stats.l3_generic, 1);
        assert!(res.stats.l4_jsval >= 2);
        assert_eq!(res.stats.cjs_rewrites, 2);
    }

    #[test]
    fn test_cross_file_ts_to_js_call_site_propagation() {
        let ts_caller = r#"
import { greet } from "./greet.mjs";
const user: string = "Alice";
greet(user, 3);
"#;
        let mjs_callee = r#"
export function greet(name, times) {
    return name;
}
"#;
        let mut idx = ProjectCallSiteIndex::default();
        idx.collect_from_source(ts_caller);
        let res = preprocess_js_to_typed_ts(mjs_callee, None, &idx);
        assert!(res
            .typed_ts
            .contains("export function greet(name: string, times: number): string"));
        assert!(!res.used_jsval);
    }

    #[test]
    fn test_arrow_functions_five_tier_recovery() {
        let ts_caller = r#"
import { joinPair } from "./arrows.mjs";
const tag: string = "item";
joinPair(tag, 5);
"#;
        let mjs = r#"
/**
 * @param {string} prefix
 * @param {number} count
 * @returns {string}
 */
export const formatArrow = (prefix, count) => {
    return prefix + count;
};

const withDefaults = (name = "anon", retries = 3) => name;

export const shout = (s) => s.toUpperCase();

const halve = x => x / 2;

export const joinPair = (label, count) => {
    return label;
};

export const passBlock = (v) => {
    return v;
};

const passExpr = (v) => v;

const pickDyn = (obj, key) => obj[key];
"#;
        let mut idx = ProjectCallSiteIndex::default();
        idx.collect_from_source(ts_caller);
        let res = preprocess_js_to_typed_ts(mjs, None, &idx);

        assert!(
            res.typed_ts.contains(
                "export const formatArrow = (prefix: string, count: number): string => {"
            ),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts
                .contains("const withDefaults = (name: string = \"anon\", retries: number = 3): string => name;"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts
                .contains("export const shout = (s: string): string => s.toUpperCase();"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts
                .contains("const halve = (x: number): number => x / 2;"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts
                .contains("export const joinPair = (label: string, count: number): string => {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts
                .contains("export const passBlock = <T>(v: T): T => {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts.contains("const passExpr = <T>(v: T): T => v;"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts
                .contains("const pickDyn = (obj: JsVal, key: JsVal): JsVal => obj[key];"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(res.used_jsval);
        assert!(res.stats.l1_jsdoc >= 3);
        assert!(res.stats.l2_inferred >= 6);
        assert_eq!(res.stats.l3_generic, 2);
        assert!(res.stats.l4_jsval >= 3);
    }

    #[test]
    fn test_anonymous_export_default_function_recovery() {
        let call_sites = ProjectCallSiteIndex::default();

        // L2 operator constraint + return inference
        let mjs_l2 = r#"
export default function(a, b) {
    return a * b;
}
"#;
        let res_l2 = preprocess_js_to_typed_ts(mjs_l2, None, &call_sites);
        assert!(
            res_l2
                .typed_ts
                .contains("export default function(a: number, b: number): number {"),
            "typed_ts:\n{}",
            res_l2.typed_ts
        );
        assert!(!res_l2.used_jsval);

        // L1 JSDoc + async anonymous default export
        let mjs_jsdoc = r#"
/**
 * @param {string} url
 * @returns {string}
 */
export default async function (url) {
    return url.trim();
}
"#;
        let res_jsdoc = preprocess_js_to_typed_ts(mjs_jsdoc, None, &call_sites);
        assert!(
            res_jsdoc
                .typed_ts
                .contains("export default async function (url: string): string {"),
            "typed_ts:\n{}",
            res_jsdoc.typed_ts
        );

        // CJS `module.exports = function(x) { return x; }` -> Stage A + Stage C L3 generic
        let cjs_passthrough = r#"
module.exports = function(x) {
    return x;
}
"#;
        let res_l3 = preprocess_js_to_typed_ts(cjs_passthrough, None, &call_sites);
        assert!(
            res_l3
                .typed_ts
                .contains("export default function<T>(x: T): T {"),
            "typed_ts:\n{}",
            res_l3.typed_ts
        );
        assert_eq!(res_l3.stats.l3_generic, 1);

        // L4 JsVal fallback on anonymous default export
        let mjs_l4 = r#"
export default function(obj, key) {
    return obj[key];
}
"#;
        let res_l4 = preprocess_js_to_typed_ts(mjs_l4, None, &call_sites);
        assert!(
            res_l4
                .typed_ts
                .contains("export default function(obj: JsVal, key: JsVal): JsVal {"),
            "typed_ts:\n{}",
            res_l4.typed_ts
        );
        assert!(res_l4.used_jsval);
    }

    #[test]
    fn test_class_methods_jsdoc_l2_l3_l4_recovery() {
        let js = r#"
export class Formatter {
    constructor(base = 0, label = "default") {
        this.base = base;
        this.label = label;
    }

    /**
     * @param {string} prefix
     * @param {number} count
     * @returns {string}
     */
    format(prefix, count) {
        return prefix + count;
    }

    multiply(x, y) {
        if (x > 0) {
            return x * y;
        }
        return 0;
    }

    static normalize(s) {
        return s.trim();
    }

    echo(v) {
        return v;
    }

    getProp(obj, key) {
        return obj[key];
    }
}
"#;
        let call_sites = ProjectCallSiteIndex::default();
        let res = preprocess_js_to_typed_ts(js, None, &call_sites);

        // constructor gets parameter types, never a return type annotation
        assert!(
            res.typed_ts
                .contains("constructor(base: number = 0, label: string = \"default\") {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            !res.typed_ts
                .contains("constructor(base: number = 0, label: string = \"default\"):"),
            "constructor must not have a return type annotation:\n{}",
            res.typed_ts
        );
        // JSDoc method
        assert!(
            res.typed_ts
                .contains("format(prefix: string, count: number): string {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        // L2 method with inner `if (x > 0) {` control flow left untouched
        assert!(
            res.typed_ts
                .contains("multiply(x: number, y: number): number {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts.contains("if (x > 0) {"),
            "control-flow inside method must not be rewritten:\n{}",
            res.typed_ts
        );
        // static method L2 string inference
        assert!(
            res.typed_ts
                .contains("static normalize(s: string): string {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        // L3 generic method
        assert!(
            res.typed_ts.contains("echo<T>(v: T): T {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        // L4 JsVal method
        assert!(
            res.typed_ts
                .contains("getProp(obj: JsVal, key: JsVal): JsVal {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(res.used_jsval);
        assert!(res.stats.l1_jsdoc >= 3);
        assert!(res.stats.l2_inferred >= 6);
        assert_eq!(res.stats.l3_generic, 1);
        assert!(res.stats.l4_jsval >= 2);
    }

    #[test]
    fn test_prototype_class_then_method_recovery() {
        let js = r#"
function Counter(start = 1) {
    this.count = start;
}
Counter.prototype.scale = function(factor) {
    return factor * 2;
};
"#;
        let call_sites = ProjectCallSiteIndex::default();
        let res = preprocess_js_to_typed_ts(js, None, &call_sites);
        assert_eq!(res.stats.proto_classes, 1);
        assert!(
            res.typed_ts.contains("class Counter {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts.contains("constructor(start: number = 1) {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
        assert!(
            res.typed_ts.contains("scale(factor: number): number {"),
            "typed_ts:\n{}",
            res.typed_ts
        );
    }
}
