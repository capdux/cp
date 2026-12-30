// cpc_cp/src/migrate/js_infer_expr.cp
// 1:1 lossless port of cpc/src/migrate/js_infer.rs (Part 1: Stats, Lexical Helpers,
// L0 Sidecar `.d.ts` Parser, L1 JSDoc Parser, L2 Expression/Param/Return Inference,
// and Cross-File `ProjectCallSiteIndex`).
// Companion Stage A/B/C pipeline (`preprocessJsToTypedTs`) lives in `js_infer.cp`.
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { StrSlice } from "../diagnostic.cp";
import {
    StringList,
    isFilePath, pathParent, joinPaths, withExtension, readFileOwned
} from "../resolver.cp";
import { internDeps, trimAscii } from "./deps.cp";

// ============================================================================
// Public Stats, Preprocess Result & Path Classifier
// ============================================================================

pub struct JsInferStats {
    pub l0_dts: usize = 0,
    pub l1_jsdoc: usize = 0,
    pub l2_inferred: usize = 0,
    pub l3_generic: usize = 0,
    pub l4_jsval: usize = 0,
    pub cjs_rewrites: usize = 0,
    pub proto_classes: usize = 0,

    pub fn summaryNote(alloc: std.mem.Allocator): RaiiColError!OwnedBytes? {
        const total = _.l0_dts + _.l1_jsdoc + _.l2_inferred + _.l3_generic + _.l4_jsval;
        if (total == 0 && _.cjs_rewrites == 0 && _.proto_classes == 0) return null;
        let out = OwnedBytes.init(alloc);
        out.appendFmt(
            "JS type recovery: L0(.d.ts)={d}, L1(JSDoc)={d}, L2(inferred)={d}, L3(generic)={d}, L4(JsVal)={d} | CJS rewrites={d}, proto->class={d}",
            .{ _.l0_dts, _.l1_jsdoc, _.l2_inferred, _.l3_generic, _.l4_jsval, _.cjs_rewrites, _.proto_classes },
        )?;
        return out;
    }
}

pub struct JsPreprocessResult {
    pub typed_ts: OwnedBytes,
    pub stats: JsInferStats = JsInferStats{},
    pub used_jsval: bool = false,

    ~init() {
        _.typed_ts.~init();
    }
}

pub fn isJsFilePath(path_or_rel: []const u8): bool {
    return std.mem.endsWith(u8, path_or_rel, ".js")
        || std.mem.endsWith(u8, path_or_rel, ".mjs")
        || std.mem.endsWith(u8, path_or_rel, ".cjs");
}

// ============================================================================
// Compact Arena-Backed String -> String Type Environment
// ============================================================================

pub struct StrTypeEnv {
    pub map: ManagedStringMap<StrSlice>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): StrTypeEnv {
        return StrTypeEnv{
            map: ManagedStringMap<StrSlice>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
        _.pool.clear();
    }

    ~init() {
        _.map.~init();
        _.pool.~init();
    }

    pub fn put(*_, key: []const u8, val: []const u8): RaiiColError!void {
        const sl = internDeps(&_.pool, val)?;
        _.map.put(key, sl)?;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        if (sl := _.map.get(key)) return sl.slice(_.pool.asSlice());
        return null;
    }

    pub fn clone(alloc: std.mem.Allocator): RaiiColError!StrTypeEnv {
        let out = StrTypeEnv.init(alloc);
        const p = _.pool.asSlice();
        let slot: usize = 0;
        const n = _.map.slotCount();
        while (slot < n) : (slot += 1) {
            if (_.map.isOccupied(slot)) {
                out.put(_.map.keyAt(slot), _.map.valueAt(slot).slice(p))?;
            }
        }
        return out;
    }
}

// ============================================================================
// Lexical Helpers
// ============================================================================

pub fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

pub fn trimStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isAsciiSpace(s[i])) : (i += 1) {}
    return s[i..];
}

pub fn trimEnd(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && isAsciiSpace(s[end - 1])) : (end -= 1) {}
    return s[0..end];
}

pub fn stripPrefix(s: []const u8, pfx: []const u8): ([]const u8)? {
    if (std.mem.startsWith(u8, s, pfx)) return s[pfx.len..];
    return null;
}

pub fn stripSuffix(s: []const u8, sfx: []const u8): ([]const u8)? {
    if (std.mem.endsWith(u8, s, sfx)) return s[0 .. s.len - sfx.len];
    return null;
}

pub fn isIdentChar(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$';
}

pub fn isIdentStart(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_' || b == '$';
}

pub fn isIdent(s: []const u8): bool {
    if (s.len == 0 || !isIdentStart(s[0])) return false;
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        if (!isIdentChar(s[i])) return false;
    }
    return true;
}

pub fn isJsKeyword(s: []const u8): bool {
    return std.mem.eql(u8, s, "if") || std.mem.eql(u8, s, "else")
        || std.mem.eql(u8, s, "for") || std.mem.eql(u8, s, "while")
        || std.mem.eql(u8, s, "switch") || std.mem.eql(u8, s, "case")
        || std.mem.eql(u8, s, "return") || std.mem.eql(u8, s, "function")
        || std.mem.eql(u8, s, "const") || std.mem.eql(u8, s, "let")
        || std.mem.eql(u8, s, "var") || std.mem.eql(u8, s, "class")
        || std.mem.eql(u8, s, "new") || std.mem.eql(u8, s, "typeof")
        || std.mem.eql(u8, s, "throw") || std.mem.eql(u8, s, "catch")
        || std.mem.eql(u8, s, "try") || std.mem.eql(u8, s, "import")
        || std.mem.eql(u8, s, "export") || std.mem.eql(u8, s, "await")
        || std.mem.eql(u8, s, "async") || std.mem.eql(u8, s, "require");
}

pub fn findMatchingParen(s: []const u8, open_pos: usize): usize? {
    let depth: usize = 0;
    let i = open_pos;
    while (i < s.len) : (i += 1) {
        if (s[i] == '(') { depth += 1; }
        else if (s[i] == ')') {
            if (depth == 0) return null;
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

pub fn splitTopLevel(alloc: std.mem.Allocator, s: []const u8, sep: u8): RaiiColError!StringList {
    let out = StringList.init(alloc);
    let cur = OwnedBytes.init(alloc);
    let dp: usize = 0;
    let db: usize = 0;
    let dk: usize = 0;
    let da: usize = 0;
    let in_str: u8 = 0;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (in_str != 0) {
            cur.appendByte(c)?;
            if (c == in_str) in_str = 0;
            continue;
        }
        if (c == '"' || c == '\'' || c == '`') {
            in_str = c;
            cur.appendByte(c)?;
        } else if (c == '(') { dp += 1; cur.appendByte(c)?; }
        else if (c == ')') { if (dp > 0) dp -= 1; cur.appendByte(c)?; }
        else if (c == '{') { db += 1; cur.appendByte(c)?; }
        else if (c == '}') { if (db > 0) db -= 1; cur.appendByte(c)?; }
        else if (c == '[') { dk += 1; cur.appendByte(c)?; }
        else if (c == ']') { if (dk > 0) dk -= 1; cur.appendByte(c)?; }
        else if (c == '<') { da += 1; cur.appendByte(c)?; }
        else if (c == '>') { if (da > 0) da -= 1; cur.appendByte(c)?; }
        else if (c == sep && dp == 0 && db == 0 && dk == 0 && da == 0) {
            out.push(trimAscii(cur.asSlice()))?;
            cur.clear();
        } else {
            cur.appendByte(c)?;
        }
    }
    const tail = trimAscii(cur.asSlice());
    if (tail.len > 0) out.push(tail)?;
    return out;
}

pub fn findBlockEnd(lines: &StringList, start_line: usize): usize {
    let depth: i32 = 0;
    let saw_open = false;
    let idx = start_line;
    while (idx < lines.count()) : (idx += 1) {
        const l = lines.get(idx);
        let k: usize = 0;
        while (k < l.len) : (k += 1) {
            if (l[k] == '{') { depth += 1; saw_open = true; }
            else if (l[k] == '}') { depth -= 1; }
        }
        if (saw_open && depth <= 0) return idx;
    }
    return start_line;
}

pub struct BraceDelta {
    pub delta: i32 = 0,
    pub saw_open: bool = false,
}

pub fn braceDelta(line: []const u8): BraceDelta {
    let i: usize = 0;
    let delta: i32 = 0;
    let saw_open = false;
    let in_str: u8 = 0;
    while (i < line.len) {
        const b = line[i];
        if (in_str != 0) {
            if (b == '\\') { i += 2; continue; }
            if (b == in_str) in_str = 0;
            i += 1;
            continue;
        }
        if (b == '/' && i + 1 < line.len && line[i + 1] == '/') break;
        if (b == '"' || b == '\'' || b == '`') { in_str = b; }
        else if (b == '{') { delta += 1; saw_open = true; }
        else if (b == '}') { delta -= 1; }
        i += 1;
    }
    return BraceDelta{ delta: delta, saw_open: saw_open };
}

pub fn findFunctionKeyword(trimmed: []const u8): usize? {
    let start: usize = 0;
    while (start < trimmed.len) {
        const rel = std.mem.indexOf(u8, trimmed[start..], "function") ?? return null;
        const pos = start + rel;
        const before_ok = pos == 0 || !isIdentChar(trimmed[pos - 1]);
        const end = pos + 8;
        const after_ok = end < trimmed.len && (isAsciiSpace(trimmed[end]) || trimmed[end] == '(');
        if (before_ok && after_ok) return pos;
        start = end;
    }
    return null;
}

pub fn findReturnKeyword(s: []const u8): usize? {
    let start: usize = 0;
    while (start < s.len) {
        const rel = std.mem.indexOf(u8, s[start..], "return") ?? return null;
        const pos = start + rel;
        const before_ok = pos == 0 || !isIdentChar(s[pos - 1]);
        const end = pos + 6;
        const after_ok = end == s.len || !isIdentChar(s[end]);
        if (before_ok && after_ok) return pos;
        start = end;
    }
    return null;
}

pub struct BracedResult {
    pub inner: []const u8 = &.{},
    pub after: []const u8 = &.{},
}

pub fn extractBraced(s: []const u8): BracedResult? {
    const start = std.mem.indexOfScalar(u8, s, '{') ?? return null;
    let depth: usize = 0;
    let i = start;
    while (i < s.len) : (i += 1) {
        if (s[i] == '{') { depth += 1; }
        else if (s[i] == '}') {
            depth -= 1;
            if (depth == 0) {
                return BracedResult{
                    inner: s[start + 1 .. i],
                    after: trimAscii(s[i + 1 ..]),
                };
            }
        }
    }
    return null;
}

// ============================================================================
// L0: Sidecar `.d.ts` Signature Extraction
// ============================================================================

pub struct FnSigParam {
    pub name: StrSlice = StrSlice{},
    pub has_ty: bool = false,
    pub ty: StrSlice = StrSlice{},
}

pub struct FnSigRecord {
    pub param_start: u32 = 0,
    pub param_len: u32 = 0,
    pub has_ret: bool = false,
    pub ret_ty: StrSlice = StrSlice{},
    pub tp_start: u32 = 0,
    pub tp_len: u32 = 0,
}

pub struct FnSigMap {
    pub records: ManagedVec<FnSigRecord>,
    pub params: ManagedVec<FnSigParam>,
    pub type_params: ManagedVec<StrSlice>,
    pub by_name: ManagedStringMap<usize>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): FnSigMap {
        return FnSigMap{
            records: ManagedVec<FnSigRecord>.init(alloc),
            params: ManagedVec<FnSigParam>.init(alloc),
            type_params: ManagedVec<StrSlice>.init(alloc),
            by_name: ManagedStringMap<usize>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.records.~init();
        _.params.~init();
        _.type_params.~init();
        _.by_name.~init();
        _.pool.~init();
    }

    pub fn text(sl: StrSlice): []const u8 {
        return sl.slice(_.pool.asSlice());
    }

    pub fn get(name: []const u8): FnSigRecord? {
        if (idx := _.by_name.get(name)) return _.records.items[idx];
        return null;
    }

    pub fn paramTypeAt(rec: FnSigRecord, param_idx: usize): ([]const u8)? {
        if (param_idx >= (rec.param_len as usize)) return null;
        const pm = _.params.items[(rec.param_start as usize) + param_idx];
        if (!pm.has_ty) return null;
        return _.text(pm.ty);
    }

    pub fn insertParsedHeader(*_, alloc: std.mem.Allocator, after_fn_kw: []const u8): RaiiColError!bool {
        const paren = std.mem.indexOfScalar(u8, after_fn_kw, '(') ?? return false;
        const before_paren = trimAscii(after_fn_kw[0..paren]);

        let fn_name = before_paren;
        const tp_start = _.type_params.len as u32;
        if (lt := std.mem.indexOfScalar(u8, before_paren, '<')) {
            const gt = std.mem.lastIndexOfScalar(u8, before_paren, '>') ?? return false;
            if (gt <= lt) return false;
            fn_name = trimAscii(before_paren[0..lt]);
            const tps = splitTopLevel(alloc, before_paren[lt + 1 .. gt], ',')?;
            let k: usize = 0;
            while (k < tps.count()) : (k += 1) {
                const tp = trimAscii(tps.get(k));
                if (tp.len > 0) _.type_params.push(internDeps(&_.pool, tp)?)?;
            }
        }
        const tp_len = (_.type_params.len as u32) - tp_start;
        if (!isIdent(fn_name)) return false;

        const close = findMatchingParen(after_fn_kw, paren) ?? return false;
        const params_raw = after_fn_kw[paren + 1 .. close];
        const parts = splitTopLevel(alloc, params_raw, ',')?;

        const param_start = _.params.len as u32;
        let i: usize = 0;
        while (i < parts.count()) : (i += 1) {
            let p = trimAscii(parts.get(i));
            if (std.mem.startsWith(u8, p, "...")) p = p[3..];
            if (p.len == 0) continue;
            if (col := std.mem.indexOfScalar(u8, p, ':')) {
                let pn = trimAscii(p[0..col]);
                if (std.mem.endsWith(u8, pn, "?")) pn = pn[0 .. pn.len - 1];
                let pt = trimAscii(p[col + 1 ..]);
                if (eq := std.mem.indexOfScalar(u8, pt, '=')) pt = trimAscii(pt[0..eq]);
                _.params.push(FnSigParam{
                    name: internDeps(&_.pool, pn)?,
                    has_ty: pt.len > 0,
                    ty: internDeps(&_.pool, pt)?,
                })?;
            } else {
                let pn = p;
                if (eq := std.mem.indexOfScalar(u8, pn, '=')) pn = trimAscii(pn[0..eq]);
                if (std.mem.endsWith(u8, pn, "?")) pn = pn[0 .. pn.len - 1];
                _.params.push(FnSigParam{
                    name: internDeps(&_.pool, pn)?,
                    has_ty: false,
                    ty: StrSlice{},
                })?;
            }
        }
        const param_len = (_.params.len as u32) - param_start;

        let has_ret = false;
        let ret_sl = StrSlice{};
        const after_close = trimStart(after_fn_kw[close + 1 ..]);
        if (after_col := stripPrefix(after_close, ":")) {
            let r = after_col;
            if (b := std.mem.indexOfScalar(u8, r, '{')) r = r[0..b];
            r = trimAscii(r);
            while (std.mem.endsWith(u8, r, ";")) r = trimAscii(r[0 .. r.len - 1]);
            if (r.len > 0) {
                has_ret = true;
                ret_sl = internDeps(&_.pool, r)?;
            }
        }

        const rec = FnSigRecord{
            param_start: param_start,
            param_len: param_len,
            has_ret: has_ret,
            ret_ty: ret_sl,
            tp_start: tp_start,
            tp_len: tp_len,
        };
        if (ex := _.by_name.get(fn_name)) {
            _.records.items[ex] = rec;
        } else {
            const idx = _.records.len;
            _.by_name.put(fn_name, idx)?;
            _.records.push(rec)?;
        }
        return true;
    }
}

pub fn parseDtsSignatures(alloc: std.mem.Allocator, dts: []const u8, out: *FnSigMap): RaiiColError!void {
    let ls: usize = 0;
    let i: usize = 0;
    while (i <= dts.len) : (i += 1) {
        if (i == dts.len || dts[i] == '\n') {
            const t = trimAscii(dts[ls..i]);
            ls = i + 1;
            const is_default = std.mem.indexOf(u8, t, "default ") != null;
            let cleaned = t;
            if (r := stripPrefix(cleaned, "export ")) cleaned = r;
            if (r := stripPrefix(cleaned, "default ")) cleaned = r;
            if (r := stripPrefix(cleaned, "declare ")) cleaned = r;
            if (r := stripPrefix(cleaned, "async ")) cleaned = r;
            if (rest := stripPrefix(cleaned, "function")) {
                if (rest.len > 0 && (rest[0] == '(' || isAsciiSpace(rest[0]))) {
                    const tr = trimStart(rest);
                    if (is_default && tr.len > 0 && tr[0] == '(') {
                        let syn = OwnedBytes.init(alloc);
                        syn.appendSlice("default")?;
                        syn.appendSlice(tr)?;
                        * = out.insertParsedHeader(alloc, syn.asSlice())?;
                    } else {
                        * = out.insertParsedHeader(alloc, tr)?;
                    }
                }
            }
        }
    }
}

fn extractSimpleJsonStringField(alloc: std.mem.Allocator, json_text: []const u8, key: []const u8): RaiiColError!OwnedBytes? {
    let pat = OwnedBytes.init(alloc);
    pat.appendByte('"')?;
    pat.appendSlice(key)?;
    pat.appendByte('"')?;
    const pos = std.mem.indexOf(u8, json_text, pat.asSlice()) ?? return null;
    let i = pos + pat.len;
    while (i < json_text.len && (isAsciiSpace(json_text[i]) || json_text[i] == ':')) : (i += 1) {}
    if (i >= json_text.len || json_text[i] != '"') return null;
    i += 1;
    const start = i;
    while (i < json_text.len && json_text[i] != '"') : (i += 1) {}
    if (i <= start) return null;
    return OwnedBytes.fromSlice(alloc, json_text[start..i])?;
}

pub fn loadSidecarDtsSigs(alloc: std.mem.Allocator, abs_js_path: []const u8): RaiiColError!FnSigMap {
    let sigs = FnSigMap.init(alloc);
    let cands = StringList.init(alloc);

    const exts: [3]([]const u8) = ["d.ts", "d.mts", "d.cts"];
    let ei: usize = 0;
    while (ei < exts.len) : (ei += 1) {
        const p = withExtension(alloc, abs_js_path, exts[ei])?;
        if (isFilePath(p.asSlice())) * = cands.pushUnique(p.asSlice())?;
    }

    let anc = pathParent(abs_js_path);
    let step: usize = 0;
    while (step < 3 && anc.len > 0) : (step += 1) {
        const pkg = joinPaths(alloc, anc, "package.json")?;
        if (isFilePath(pkg.asSlice())) {
            if (raw := readFileOwned(alloc, pkg.asSlice())) {
                if (rel := extractSimpleJsonStringField(alloc, raw.asSlice(), "types")?) {
                    const dts = joinPaths(alloc, anc, rel.asSlice())?;
                    if (isFilePath(dts.asSlice())) * = cands.pushUnique(dts.asSlice())?;
                }
                if (rel := extractSimpleJsonStringField(alloc, raw.asSlice(), "typings")?) {
                    const dts = joinPaths(alloc, anc, rel.asSlice())?;
                    if (isFilePath(dts.asSlice())) * = cands.pushUnique(dts.asSlice())?;
                }
            }
            break;
        }
        const next = pathParent(anc);
        if (std.mem.eql(u8, next, anc)) break;
        anc = next;
    }

    let ci: usize = 0;
    while (ci < cands.count()) : (ci += 1) {
        if (content := readFileOwned(alloc, cands.get(ci))) {
            parseDtsSignatures(alloc, content.asSlice(), &sigs)?;
        }
    }
    return sigs;
}

// ============================================================================
// L1: JSDoc Annotation Parser
// ============================================================================

pub struct JsDocInfo {
    pub params: StrTypeEnv,
    pub has_ret_ty: bool = false,
    pub ret_ty: OwnedBytes,
    pub has_var_ty: bool = false,
    pub var_ty: OwnedBytes,
    pub templates: StringList,
    pub has_typedef_iface: bool = false,
    pub typedef_iface: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): JsDocInfo {
        return JsDocInfo{
            params: StrTypeEnv.init(alloc),
            has_ret_ty: false,
            ret_ty: OwnedBytes.init(alloc),
            has_var_ty: false,
            var_ty: OwnedBytes.init(alloc),
            templates: StringList.init(alloc),
            has_typedef_iface: false,
            typedef_iface: OwnedBytes.init(alloc),
        };
    }

    pub fn clear(*_) {
        _.params.clear();
        _.has_ret_ty = false;
        _.ret_ty.clear();
        _.has_var_ty = false;
        _.var_ty.clear();
        _.templates.clear();
        _.has_typedef_iface = false;
        _.typedef_iface.clear();
    }

    ~init() {
        _.params.~init();
        _.ret_ty.~init();
        _.var_ty.~init();
        _.templates.~init();
        _.typedef_iface.~init();
    }
}

pub fn normalizeJsdocType(alloc: std.mem.Allocator, raw: []const u8): RaiiColError!OwnedBytes {
    let t = trimAscii(raw);
    while (t.len > 0 && t[0] == '{') t = t[1..];
    while (t.len > 0 && t[t.len - 1] == '}') t = t[0 .. t.len - 1];
    t = trimAscii(t);

    if (t.len == 0 || std.mem.eql(u8, t, "*") || std.mem.eql(u8, t, "any")
        || std.mem.eql(u8, t, "unknown") || std.mem.eql(u8, t, "Object") || std.mem.eql(u8, t, "object"))
    {
        return OwnedBytes.fromSlice(alloc, "JsVal");
    }

    const optional = (t[t.len - 1] == '=') || (t[0] == '?');
    let core = t;
    if (core.len > 0 && core[core.len - 1] == '=') core = core[0 .. core.len - 1];
    if (core.len > 0 && (core[0] == '?' || core[0] == '!')) core = core[1..];

    let mapped = OwnedBytes.init(alloc);
    if (std.mem.eql(u8, core, "String") || std.mem.eql(u8, core, "string")) {
        mapped.appendSlice("string")?;
    } else if (std.mem.eql(u8, core, "Number") || std.mem.eql(u8, core, "number")) {
        mapped.appendSlice("number")?;
    } else if (std.mem.eql(u8, core, "Boolean") || std.mem.eql(u8, core, "boolean")) {
        mapped.appendSlice("boolean")?;
    } else if (std.mem.eql(u8, core, "void") || std.mem.eql(u8, core, "undefined")) {
        mapped.appendSlice("void")?;
    } else if (std.mem.eql(u8, core, "null")) {
        mapped.appendSlice("JsVal")?;
    } else if (std.mem.startsWith(u8, core, "Array.<") && core[core.len - 1] == '>') {
        const inner = normalizeJsdocType(alloc, core[7 .. core.len - 1])?;
        mapped.appendSlice(inner.asSlice())?;
        mapped.appendSlice("[]")?;
    } else if (std.mem.startsWith(u8, core, "Array<") && core[core.len - 1] == '>') {
        const inner = normalizeJsdocType(alloc, core[6 .. core.len - 1])?;
        mapped.appendSlice(inner.asSlice())?;
        mapped.appendSlice("[]")?;
    } else if (std.mem.endsWith(u8, core, "[]")) {
        const inner = normalizeJsdocType(alloc, core[0 .. core.len - 2])?;
        mapped.appendSlice(inner.asSlice())?;
        mapped.appendSlice("[]")?;
    } else if (std.mem.indexOfScalar(u8, core, '|') != null) {
        let total_parts: usize = 0;
        let non_null_cnt: usize = 0;
        let only_non_null: []const u8 = "";
        let ps: usize = 0;
        let k: usize = 0;
        while (k <= core.len) : (k += 1) {
            if (k == core.len || core[k] == '|') {
                const part = trimAscii(core[ps..k]);
                ps = k + 1;
                total_parts += 1;
                if (!std.mem.eql(u8, part, "null") && !std.mem.eql(u8, part, "undefined")) {
                    non_null_cnt += 1;
                    only_non_null = part;
                }
            }
        }
        if (non_null_cnt == 1 && non_null_cnt < total_parts) {
            const inner = normalizeJsdocType(alloc, only_non_null)?;
            mapped.appendSlice(inner.asSlice())?;
            mapped.appendSlice(" | null")?;
        } else {
            mapped.appendSlice("JsVal")?;
        }
    } else {
        mapped.appendSlice(core)?;
    }

    if (optional && std.mem.indexOf(u8, mapped.asSlice(), "| null") == null && !std.mem.eql(u8, mapped.asSlice(), "JsVal")) {
        mapped.appendSlice(" | null")?;
    }
    return mapped;
}

fn extractJsdocParamName(after: []const u8): []const u8 {
    let i: usize = 0;
    while (i < after.len && !isAsciiSpace(after[i])) : (i += 1) {}
    let tok = after[0..i];
    if (tok.len > 0 && tok[0] == '[') tok = tok[1..];
    if (tok.len > 0 && tok[tok.len - 1] == ']') tok = tok[0 .. tok.len - 1];
    if (eq := std.mem.indexOfScalar(u8, tok, '=')) tok = tok[0..eq];
    return trimAscii(tok);
}

pub fn parseJsdocBlockInto(alloc: std.mem.Allocator, block_lines: &StringList, info: *JsDocInfo): RaiiColError!void {
    info.clear();
    let typedef_name = OwnedBytes.init(alloc);
    let prop_names = StringList.init(alloc);
    let prop_types = StringList.init(alloc);

    let i: usize = 0;
    while (i < block_lines.count()) : (i += 1) {
        let line = trimAscii(block_lines.get(i));
        if (r := stripPrefix(line, "/**")) line = r;
        if (r := stripSuffix(line, "*/")) line = r;
        line = trimAscii(line);
        if (r := stripPrefix(line, "*")) line = r;
        line = trimAscii(line);

        if (rest := stripPrefix(line, "@param")) {
            if (br := extractBraced(trimAscii(rest))) {
                const name = extractJsdocParamName(br.after);
                if (isIdent(name)) {
                    const norm = normalizeJsdocType(alloc, br.inner)?;
                    info.params.put(name, norm.asSlice())?;
                }
            }
        } else if (rest := stripPrefix(line, "@returns") ?? stripPrefix(line, "@return")) {
            if (br := extractBraced(trimAscii(rest))) {
                const norm = normalizeJsdocType(alloc, br.inner)?;
                info.has_ret_ty = true;
                info.ret_ty.clear();
                info.ret_ty.appendSlice(norm.asSlice())?;
            }
        } else if (rest := stripPrefix(line, "@type")) {
            if (br := extractBraced(trimAscii(rest))) {
                const norm = normalizeJsdocType(alloc, br.inner)?;
                info.has_var_ty = true;
                info.var_ty.clear();
                info.var_ty.appendSlice(norm.asSlice())?;
            }
        } else if (rest := stripPrefix(line, "@template")) {
            let ps: usize = 0;
            let k: usize = 0;
            while (k <= rest.len) : (k += 1) {
                if (k == rest.len || rest[k] == ',') {
                    const tp = trimAscii(rest[ps..k]);
                    ps = k + 1;
                    if (isIdent(tp)) info.templates.push(tp)?;
                }
            }
        } else if (rest := stripPrefix(line, "@typedef")) {
            if (br := extractBraced(trimAscii(rest))) {
                let k: usize = 0;
                while (k < br.after.len && !isAsciiSpace(br.after[k])) : (k += 1) {}
                const tname = trimAscii(br.after[0..k]);
                if (isIdent(tname)) {
                    typedef_name.clear();
                    typedef_name.appendSlice(tname)?;
                }
            }
        } else if (rest := stripPrefix(line, "@property") ?? stripPrefix(line, "@prop")) {
            if (br := extractBraced(trimAscii(rest))) {
                const name = extractJsdocParamName(br.after);
                if (isIdent(name)) {
                    const norm = normalizeJsdocType(alloc, br.inner)?;
                    prop_names.push(name)?;
                    prop_types.push(norm.asSlice())?;
                }
            }
        }
    }

    if (typedef_name.len > 0 && prop_names.count() > 0) {
        info.has_typedef_iface = true;
        info.typedef_iface.appendFmt("export interface {s} {{\n", .{typedef_name.asSlice()})?;
        let p: usize = 0;
        while (p < prop_names.count()) : (p += 1) {
            info.typedef_iface.appendFmt("    {s}: {s};\n", .{ prop_names.get(p), prop_types.get(p) })?;
        }
        info.typedef_iface.appendSlice("}\n")?;
    }
}

pub fn parseJsdocBlock(alloc: std.mem.Allocator, block_lines: &StringList): RaiiColError!JsDocInfo {
    let info = JsDocInfo.init(alloc);
    parseJsdocBlockInto(alloc, block_lines, &info)?;
    return info;
}

// ============================================================================
// L2: Static Expression, Parameter & Return Type Inference
// ============================================================================

fn isNumericLiteral(s: []const u8): bool {
    if (s.len == 0) return false;
    * = std.fmt.parseFloat(f64, s) catch return false;
    return true;
}

pub fn inferExprType(alloc: std.mem.Allocator, expr: []const u8, env: &StrTypeEnv): RaiiColError!OwnedBytes? {
    const e = trimAscii(expr);
    if (e.len == 0) return null;

    if (e.len >= 2 && e[0] == '(' && e[e.len - 1] == ')') {
        if (m := findMatchingParen(e, 0)) {
            if (m == e.len - 1) return inferExprType(alloc, e[1 .. e.len - 1], env);
        }
    }

    if (e.len >= 2 && ((e[0] == '"' && e[e.len - 1] == '"')
        || (e[0] == '\'' && e[e.len - 1] == '\'')
        || (e[0] == '`' && e[e.len - 1] == '`')))
    {
        return OwnedBytes.fromSlice(alloc, "string")?;
    }

    if (std.mem.eql(u8, e, "true") || std.mem.eql(u8, e, "false")) {
        return OwnedBytes.fromSlice(alloc, "boolean")?;
    }
    if (isNumericLiteral(e)) {
        return OwnedBytes.fromSlice(alloc, "number")?;
    }
    if (ty := env.get(e)) {
        return OwnedBytes.fromSlice(alloc, ty)?;
    }

    const bool_needles: [13]([]const u8) = [
        " === ", " !== ", " == ", " != ", " >= ", " <= ",
        " > ", " < ", " && ", " || ", ".startsWith(", ".endsWith(", ".includes(",
    ];
    if (e[0] == '!' || std.mem.startsWith(u8, e, "Array.isArray(")) {
        return OwnedBytes.fromSlice(alloc, "boolean")?;
    }
    let bi: usize = 0;
    while (bi < bool_needles.len) : (bi += 1) {
        if (std.mem.indexOf(u8, e, bool_needles[bi]) != null) {
            return OwnedBytes.fromSlice(alloc, "boolean")?;
        }
    }

    if (std.mem.indexOf(u8, e, " * ") != null || std.mem.indexOf(u8, e, " / ") != null
        || std.mem.indexOf(u8, e, " - ") != null || std.mem.indexOf(u8, e, " % ") != null
        || std.mem.startsWith(u8, e, "Math.") || std.mem.startsWith(u8, e, "Number(")
        || std.mem.startsWith(u8, e, "parseInt(") || std.mem.startsWith(u8, e, "parseFloat(")
        || std.mem.endsWith(u8, e, ".length")
        || std.mem.indexOf(u8, e, ".indexOf(") != null
        || std.mem.indexOf(u8, e, ".lastIndexOf(") != null
        || std.mem.indexOf(u8, e, ".charCodeAt(") != null)
    {
        return OwnedBytes.fromSlice(alloc, "number")?;
    }

    if (std.mem.indexOf(u8, e, ".trim(") != null || std.mem.indexOf(u8, e, ".trimStart(") != null
        || std.mem.indexOf(u8, e, ".trimEnd(") != null || std.mem.indexOf(u8, e, ".toLowerCase(") != null
        || std.mem.indexOf(u8, e, ".toUpperCase(") != null || std.mem.indexOf(u8, e, ".replace(") != null
        || std.mem.indexOf(u8, e, ".replaceAll(") != null || std.mem.indexOf(u8, e, ".substring(") != null
        || std.mem.indexOf(u8, e, ".padStart(") != null || std.mem.indexOf(u8, e, ".padEnd(") != null
        || std.mem.indexOf(u8, e, ".repeat(") != null || std.mem.indexOf(u8, e, ".charAt(") != null
        || std.mem.indexOf(u8, e, ".join(") != null || std.mem.startsWith(u8, e, "String("))
    {
        return OwnedBytes.fromSlice(alloc, "string")?;
    }

    if (std.mem.indexOf(u8, e, " + ") != null) {
        let has_str = false;
        let all_num = true;
        let pos: usize = 0;
        while (pos <= e.len) {
            const next_sep = std.mem.indexOf(u8, e[pos..], " + ");
            const part = if (rel := next_sep) e[pos .. pos + rel] else e[pos..];
            const pt_opt = inferExprType(alloc, part, env)?;
            if (pt := pt_opt) {
                if (std.mem.eql(u8, pt.asSlice(), "string")) {
                    has_str = true;
                    all_num = false;
                } else if (!std.mem.eql(u8, pt.asSlice(), "number")) {
                    all_num = false;
                }
            } else {
                all_num = false;
            }
            if (rel := next_sep) { pos += rel + 3; } else { break; }
        }
        if (has_str) return OwnedBytes.fromSlice(alloc, "string")?;
        if (all_num) return OwnedBytes.fromSlice(alloc, "number")?;
    }

    return null;
}

fn bodyHasPattern(buf: *OwnedBytes, body: []const u8, pfx: []const u8, pname: []const u8, sfx: []const u8): RaiiColError!bool {
    buf.clear();
    buf.appendSlice(pfx)?;
    buf.appendSlice(pname)?;
    buf.appendSlice(sfx)?;
    return std.mem.indexOf(u8, body, buf.asSlice()) != null;
}

pub fn inferParamFromBody(alloc: std.mem.Allocator, pname: []const u8, body: []const u8): RaiiColError!([]const u8)? {
    let pat = OwnedBytes.init(alloc);

    // 1. Control-flow narrowing
    if (bodyHasPattern(&pat, body, "typeof ", pname, " === \"string\"")?
        || bodyHasPattern(&pat, body, "typeof ", pname, " === 'string'")?) return "string";
    if (bodyHasPattern(&pat, body, "typeof ", pname, " === \"number\"")?
        || bodyHasPattern(&pat, body, "typeof ", pname, " === 'number'")?) return "number";
    if (bodyHasPattern(&pat, body, "typeof ", pname, " === \"boolean\"")?
        || bodyHasPattern(&pat, body, "typeof ", pname, " === 'boolean'")?) return "boolean";
    if (bodyHasPattern(&pat, body, "Array.isArray(", pname, ")")?) return "JsVal[]";

    // 2. String method constraints
    const str_methods: [17]([]const u8) = [
        ".startsWith(", ".endsWith(", ".trim(", ".trimStart(", ".trimEnd(", ".split(",
        ".toLowerCase(", ".toUpperCase(", ".replace(", ".replaceAll(", ".substring(",
        ".charCodeAt(", ".charAt(", ".padStart(", ".padEnd(", ".repeat(", ".match(",
    ];
    let si: usize = 0;
    while (si < str_methods.len) : (si += 1) {
        if (bodyHasPattern(&pat, body, "", pname, str_methods[si])?) return "string";
    }

    // 3. Array method constraints
    const arr_methods: [8]([]const u8) = [
        ".push(", ".pop(", ".shift(", ".unshift(", ".forEach(", ".map(", ".filter(", ".reduce(",
    ];
    let ai: usize = 0;
    while (ai < arr_methods.len) : (ai += 1) {
        if (bodyHasPattern(&pat, body, "", pname, arr_methods[ai])?) return "JsVal[]";
    }

    // 4. Numeric operator / Math constraints
    const math_fns: [5]([]const u8) = ["Math.floor(", "Math.ceil(", "Math.round(", "Math.abs(", "Math.sqrt("];
    let mi: usize = 0;
    while (mi < math_fns.len) : (mi += 1) {
        if (bodyHasPattern(&pat, body, math_fns[mi], pname, ")")?) return "number";
    }
    const right_ops: [8]([]const u8) = [" * ", " / ", " - ", " % ", " > ", " < ", " >= ", " <= "];
    let ri: usize = 0;
    while (ri < right_ops.len) : (ri += 1) {
        if (bodyHasPattern(&pat, body, "", pname, right_ops[ri])?) return "number";
    }
    const left_ops: [3]([]const u8) = [" * ", " / ", " - "];
    let li: usize = 0;
    while (li < left_ops.len) : (li += 1) {
        if (bodyHasPattern(&pat, body, left_ops[li], pname, "")?) return "number";
    }

    return null;
}

pub fn isPurePassthroughBody(alloc: std.mem.Allocator, pname: []const u8, lines: &StringList, start_idx: usize, end_idx: usize): RaiiColError!bool {
    let body_count: usize = 0;
    let only_stmt = OwnedBytes.init(alloc);

    let idx = start_idx;
    while (idx <= end_idx && idx < lines.count()) : (idx += 1) {
        const t = trimAscii(lines.get(idx));
        if (idx == start_idx) {
            if (b := std.mem.indexOfScalar(u8, t, '{')) {
                let inner = trimAscii(t[b + 1 ..]);
                while (std.mem.endsWith(u8, inner, ";")) inner = trimAscii(inner[0 .. inner.len - 1]);
                if (std.mem.endsWith(u8, inner, "}")) inner = trimAscii(inner[0 .. inner.len - 1]);
                if (inner.len > 0) {
                    body_count += 1;
                    only_stmt.clear();
                    only_stmt.appendSlice(inner)?;
                }
            }
            continue;
        }
        if (t.len == 0 || std.mem.eql(u8, t, "}") || std.mem.eql(u8, t, "};")) continue;
        body_count += 1;
        if (body_count == 1) {
            only_stmt.clear();
            only_stmt.appendSlice(t)?;
        }
    }

    if (body_count != 1) return false;
    let pat1 = OwnedBytes.init(alloc);
    pat1.appendFmt("return {s};", .{pname})?;
    let pat2 = OwnedBytes.init(alloc);
    pat2.appendFmt("return {s}", .{pname})?;
    return std.mem.eql(u8, only_stmt.asSlice(), pat1.asSlice())
        || std.mem.eql(u8, only_stmt.asSlice(), pat2.asSlice());
}

pub fn inferReturnTypeFromBody(
    alloc: std.mem.Allocator,
    lines: &StringList,
    start_idx: usize,
    end_idx: usize,
    param_types: &StrTypeEnv,
): RaiiColError!OwnedBytes? {
    let env = param_types.clone(alloc)?;
    let ret_types = StringList.init(alloc);
    let saw_bare_return = false;

    let idx = start_idx;
    while (idx <= end_idx && idx < lines.count()) : (idx += 1) {
        const t = trimAscii(lines.get(idx));
        const decl_rest = stripPrefix(t, "const ") ?? (stripPrefix(t, "let ") ?? stripPrefix(t, "var "));
        if (rest := decl_rest) {
            if (eq := std.mem.indexOfScalar(u8, rest, '=')) {
                const lhs_t = trimAscii(rest[0..eq]);
                if (isIdent(lhs_t)) {
                    let rhs_t = trimAscii(rest[eq + 1 ..]);
                    while (std.mem.endsWith(u8, rhs_t, ";")) rhs_t = trimAscii(rhs_t[0 .. rhs_t.len - 1]);
                    if (ty := inferExprType(alloc, rhs_t, &env)?) {
                        env.put(lhs_t, ty.asSlice())?;
                    }
                }
            }
        }
        if (pos := findReturnKeyword(t)) {
            const after = trimAscii(t[pos + 6 ..]);
            if (after.len == 0 || after[0] == ';' || after[0] == '}') {
                saw_bare_return = true;
            } else {
                let expr = if (sc := std.mem.indexOfScalar(u8, after, ';')) after[0..sc] else after;
                expr = trimAscii(expr);
                if (std.mem.endsWith(u8, expr, "}")) expr = trimAscii(expr[0 .. expr.len - 1]);
                if (ty := inferExprType(alloc, expr, &env)?) {
                    ret_types.push(ty.asSlice())?;
                } else {
                    ret_types.push("JsVal")?;
                }
            }
        }
    }

    if (ret_types.count() == 0) {
        return if (saw_bare_return) OwnedBytes.fromSlice(alloc, "void")? else null;
    }

    const first = ret_types.get(0);
    let k: usize = 1;
    while (k < ret_types.count()) : (k += 1) {
        if (!std.mem.eql(u8, ret_types.get(k), first)) {
            return OwnedBytes.fromSlice(alloc, "JsVal")?;
        }
    }
    return OwnedBytes.fromSlice(alloc, first)?;
}

// ============================================================================
// Cross-File Call-Site Index (TS -> JS Argument Type Propagation)
// ============================================================================

struct CallSiteSlot {
    has_ty: bool = false,
    ty: StrSlice = StrSlice{},
}

struct CallSiteEntry {
    slots: [8]CallSiteSlot = [CallSiteSlot{}; 8],
    arg_len: usize = 0,
}

pub struct ProjectCallSiteIndex {
    pub alloc: std.mem.Allocator,
    entries: ManagedVec<CallSiteEntry>,
    by_fn: ManagedStringMap<usize>,
    pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): ProjectCallSiteIndex {
        return ProjectCallSiteIndex{
            alloc: alloc,
            entries: ManagedVec<CallSiteEntry>.init(alloc),
            by_fn: ManagedStringMap<usize>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.entries.~init();
        _.by_fn.~init();
        _.pool.~init();
    }

    pub fn getArgType(fn_name: []const u8, arg_idx: usize): ([]const u8)? {
        if (arg_idx >= 8) return null;
        const eidx = _.by_fn.get(fn_name) ?? return null;
        const entry = _.entries.items[eidx];
        if (arg_idx >= entry.arg_len) return null;
        const slot = entry.slots[arg_idx];
        if (!slot.has_ty) return null;
        return slot.ty.slice(_.pool.asSlice());
    }

    fn mergeSlot(*_, eidx: usize, arg_idx: usize, candidate: []const u8): RaiiColError!void {
        if (arg_idx >= 8) return;
        if (arg_idx + 1 > _.entries.items[eidx].arg_len) {
            _.entries.items[eidx].arg_len = arg_idx + 1;
        }
        const slot = _.entries.items[eidx].slots[arg_idx];
        if (!slot.has_ty) {
            _.entries.items[eidx].slots[arg_idx] = CallSiteSlot{
                has_ty: true,
                ty: internDeps(&_.pool, candidate)?,
            };
        } else if (!std.mem.eql(u8, slot.ty.slice(_.pool.asSlice()), candidate)) {
            _.entries.items[eidx].slots[arg_idx] = CallSiteSlot{
                has_ty: true,
                ty: internDeps(&_.pool, "JsVal")?,
            };
        }
    }

    pub fn collectFromSource(*_, src: []const u8): RaiiColError!void {
        let local_types = StrTypeEnv.init(_.alloc);

        // Pass 1: local variable annotations + TS function parameter types
        let tmp_sigs = FnSigMap.init(_.alloc);
        let ls: usize = 0;
        let li: usize = 0;
        while (li <= src.len) : (li += 1) {
            if (li == src.len || src[li] == '\n') {
                const t = trimAscii(src[ls..li]);
                ls = li + 1;
                const decl_rest = stripPrefix(t, "const ") ?? (stripPrefix(t, "let ") ?? stripPrefix(t, "var "));
                if (rest := decl_rest) {
                    if (eq := std.mem.indexOfScalar(u8, rest, '=')) {
                        const lhs = trimAscii(rest[0..eq]);
                        let rhs = trimAscii(rest[eq + 1 ..]);
                        while (std.mem.endsWith(u8, rhs, ";")) rhs = trimAscii(rhs[0 .. rhs.len - 1]);
                        if (col := std.mem.indexOfScalar(u8, lhs, ':')) {
                            const n = trimAscii(lhs[0..col]);
                            const ty_s = trimAscii(lhs[col + 1 ..]);
                            if (isIdent(n) && ty_s.len > 0) local_types.put(n, ty_s)?;
                        } else if (isIdent(lhs)) {
                            if (inf := inferExprType(_.alloc, rhs, &local_types)?) {
                                local_types.put(lhs, inf.asSlice())?;
                            }
                        }
                    }
                }
                let cleaned = t;
                if (r := stripPrefix(cleaned, "export ")) cleaned = r;
                if (r := stripPrefix(cleaned, "default ")) cleaned = r;
                if (r := stripPrefix(cleaned, "async ")) cleaned = r;
                if (fn_rest := stripPrefix(cleaned, "function ")) {
                    const prev_cnt = tmp_sigs.params.len;
                    if (tmp_sigs.insertParsedHeader(_.alloc, fn_rest)?) {
                        let k = prev_cnt;
                        while (k < tmp_sigs.params.len) : (k += 1) {
                            const pm = tmp_sigs.params.items[k];
                            if (pm.has_ty) {
                                local_types.put(tmp_sigs.text(pm.name), tmp_sigs.text(pm.ty))?;
                            }
                        }
                    }
                }
            }
        }

        // Pass 2: scan `ident(arg0, arg1, ...)` call sites
        let i: usize = 0;
        while (i < src.len) {
            const b = src[i];
            if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_') {
                const start = i;
                while (i < src.len && ((src[i] >= 'a' && src[i] <= 'z') || (src[i] >= 'A' && src[i] <= 'Z') || (src[i] >= '0' && src[i] <= '9') || src[i] == '_')) : (i += 1) {}
                const ident = src[start..i];
                if ((start > 0 && src[start - 1] == '.') || isJsKeyword(ident)) continue;

                let j = i;
                while (j < src.len && isAsciiSpace(src[j])) : (j += 1) {}
                if (j < src.len && src[j] == '(') {
                    if (close := findMatchingParen(src, j)) {
                        const args = splitTopLevel(_.alloc, src[j + 1 .. close], ',')?;
                        if (args.count() > 0 && args.count() <= 8) {
                            let eidx: usize = 0;
                            if (ex := _.by_fn.get(ident)) {
                                eidx = ex;
                            } else {
                                eidx = _.entries.len;
                                _.by_fn.put(ident, eidx)?;
                                _.entries.push(CallSiteEntry{ arg_len: args.count() })?;
                            }
                            let ai: usize = 0;
                            while (ai < args.count()) : (ai += 1) {
                                if (inf := inferExprType(_.alloc, trimAscii(args.get(ai)), &local_types)?) {
                                    _.mergeSlot(eidx, ai, inf.asSlice())?;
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
