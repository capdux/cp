// cpc_cp/src/modular.cp
// 1:1 lossless port of `cpc/src/modular.rs`:
// Incremental modular per-file CP -> Zig emitter (`--emit-dir <dir>`):
//   - Module graph resolution via `resolver.cp` (local/cap/packages/zig)
//   - Red-Green incremental hashing (`cpc-modular-v6`, `// @cp_inc_hash:<hex>`, `.cpc_cache`)
//   - Cross-file imported & transitive type/RAII/enum/error-set metadata injection (`modular_meta.cp`)
//   - Per-module `.zig` + `.zig.map` + `__cp_runtime.zig` + `__cp_entry.zig` + `.cp_modular_manifest.txt`
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { exists, mkdir, writeFileSync } from "cap:fs";
import { Span, NO_NODE } from "./span.cp";
import { StrSlice, DiagnosticBag } from "./diagnostic.cp";
import { Module, ModuleItem, Decl, Stmt, Pattern, Expr } from "./ast.cp";
import { AstPool } from "./ast_pool.cp";
import { collectModuleReferencedIdents } from "./ast_visitor.cp";
import { fnv1a64, computeFileFingerprint } from "./incremental.cp";
import {
    StringList, pathExists, isFilePath, isDirPath, readFileOwned,
    pathParent, pathFileName, joinPaths, withExtension, canonicalizePath,
    isCapHubSource, isExternalPackageSource, isImportUsed,
    findLibFile, findCapCoreFile, resolveCapHubTarget,
    extractCapHubAliases, scanCapHubMembers, extractTopLevelZigPubNames,
    resolveSourcePath,
} from "./resolver.cp";
import { SourceMap } from "./source_map.cp";
import { Analyzer } from "./sema/state.cp";
import { analyzeModuleWithAnalyzer } from "./sema/mod.cp";
import { Codegen, CgRange } from "./codegen/state.cp";
import { escapeZigIdent } from "./codegen/zig_escape.cp";
import { generateSharedRuntime } from "./codegen/runtime_emit.cp";
import { emitModule } from "./codegen/mod.cp";
import { ParsedModuleCache, parseModuleIntoPool } from "./modular_pool.cp";
import {
    ImportedEnv,
    collectExportedEnvFromModule, collectTransitiveTypeMetadata,
    populateCodegenFromEnv, populateCodegenBackgroundTypes,
    populateAnalyzerFromEnv, populateAnalyzerBackgroundTypes,
} from "./modular_meta.cp";

pub const MODULAR_CACHE_VERSION: string = "cpc-modular-v6";

// ============================================================================
// Public Options & Result Structures
// ============================================================================

pub struct ModularOptions {
    pub entry: []const u8 = "",
    pub emit_dir: []const u8 = "",
    pub include_paths: []const ([]const u8) = &.{},
    pub beam: bool = false,
    pub lib: bool = false,
    pub is_fuzz: bool = false,
    pub fuzz_target: ([]const u8)? = null,
    pub workers: ([]const u8)? = null,
    pub force: bool = false,
    pub profile: []const u8 = "full",
    pub quiet: bool = false,
}

pub struct ModularResult {
    pub ok: bool = true,
    pub total: usize = 0,
    pub transpiled: usize = 0,
    pub cached: usize = 0,
    pub entry_zig_path: OwnedBytes,
    pub entry_module_zig_path: OwnedBytes,
    pub runtime_path: OwnedBytes,
    pub summary_line: OwnedBytes,
    pub errors: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): ModularResult {
        return ModularResult{
            ok: true,
            total: 0,
            transpiled: 0,
            cached: 0,
            entry_zig_path: OwnedBytes.init(alloc),
            entry_module_zig_path: OwnedBytes.init(alloc),
            runtime_path: OwnedBytes.init(alloc),
            summary_line: OwnedBytes.init(alloc),
            errors: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.entry_zig_path.~init();
        _.entry_module_zig_path.~init();
        _.runtime_path.~init();
        _.summary_line.~init();
        _.errors.~init();
    }
}

// ============================================================================
// Internal Graph, Scan & Edge Structures
// ============================================================================

enum ResolvedTargetKind: u8 {
    Std,
    CapHub,
    CpFile,
    ZigFile,
    External,
}

struct ResolvedEdge {
    raw_src: StrSlice = StrSlice{},
    kind: ResolvedTargetKind = ResolvedTargetKind.External,
    target: StrSlice = StrSlice{},
}

struct CachedFileScan {
    content_hash: u64 = 0,
    interface_hash: u64 = 0,
    raw_imports: StringList,
    c_includes: StringList,
    link_libs: StringList,
    link_paths: StringList,
    exported_symbols: StringList,
    reexport_stars: StringList,
    reexport_named_srcs: StringList,
    uses_cap_hub: bool = false,
    cap_hub_members: StringList,
    used_packages: StringList,

    static fn init(alloc: std.mem.Allocator): CachedFileScan {
        return CachedFileScan{
            content_hash: 0,
            interface_hash: 0,
            raw_imports: StringList.init(alloc),
            c_includes: StringList.init(alloc),
            link_libs: StringList.init(alloc),
            link_paths: StringList.init(alloc),
            exported_symbols: StringList.init(alloc),
            reexport_stars: StringList.init(alloc),
            reexport_named_srcs: StringList.init(alloc),
            uses_cap_hub: false,
            cap_hub_members: StringList.init(alloc),
            used_packages: StringList.init(alloc),
        };
    }

    ~init() {
        _.raw_imports.~init();
        _.c_includes.~init();
        _.link_libs.~init();
        _.link_paths.~init();
        _.exported_symbols.~init();
        _.reexport_stars.~init();
        _.reexport_named_srcs.~init();
        _.cap_hub_members.~init();
        _.used_packages.~init();
    }
}

struct ModuleNode {
    abs_path: OwnedBytes,
    rel_zig_path: OwnedBytes,
    scan: CachedFileScan,
    edges: ManagedVec<ResolvedEdge>,
    edge_pool: OwnedBytes,
    inc_hash: OwnedBytes,
    is_dirty: bool = true,

    static fn init(alloc: std.mem.Allocator, abs_p: []const u8, rel_p: []const u8): RaiiColError!ModuleNode {
        return ModuleNode{
            abs_path: OwnedBytes.fromSlice(alloc, abs_p)?,
            rel_zig_path: OwnedBytes.fromSlice(alloc, rel_p)?,
            scan: CachedFileScan.init(alloc),
            edges: ManagedVec<ResolvedEdge>.init(alloc),
            edge_pool: OwnedBytes.init(alloc),
            inc_hash: OwnedBytes.init(alloc),
            is_dirty: true,
        };
    }

    ~init() {
        _.abs_path.~init();
        _.rel_zig_path.~init();
        _.scan.~init();
        _.edges.~init();
        _.edge_pool.~init();
        _.inc_hash.~init();
    }

    fn addEdge(*_, raw: []const u8, kind: ResolvedTargetKind, tgt: []const u8): RaiiColError!void {
        const rs_start = _.edge_pool.len as u32;
        _.edge_pool.appendSlice(raw)?;
        const rs = StrSlice{ start: rs_start, len: raw.len as u32 };
        const ts_start = _.edge_pool.len as u32;
        _.edge_pool.appendSlice(tgt)?;
        const ts = StrSlice{ start: ts_start, len: tgt.len as u32 };
        _.edges.push(ResolvedEdge{ raw_src: rs, kind: kind, target: ts })?;
    }

    fn findEdge(raw: []const u8): ResolvedEdge? {
        const ep = _.edge_pool.asSlice();
        let i: usize = 0;
        while (i < _.edges.len) : (i += 1) {
            if (std.mem.eql(u8, _.edges.items[i].raw_src.slice(ep), raw)) {
                return _.edges.items[i];
            }
        }
        return null;
    }
}

// ============================================================================
// Hashing, Path Mapping & Filesystem Utilities
// ============================================================================

fn fnv1aUpdate(hash: *u64, bytes: []const u8) {
    let h = hash.*;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        h ^= (bytes[i] as u64);
        h = h *% 0x100000001b3;
    }
    hash.* = h;
}

fn fnv1aUpdateU64(hash: *u64, val: u64) {
    let buf: [8]u8 = [0; 8];
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        buf[i] = ((val >> (@intCast(i * 8))) & 0xFF) as u8;
    }
    fnv1aUpdate(hash, &buf);
}

fn stripPrefixPath(path: []const u8, root: []const u8): ([]const u8)? {
    if (root.len == 0 || path.len <= root.len) return null;
    if (!std.mem.startsWith(u8, path, root)) return null;
    if (std.mem.endsWith(u8, root, "/")) return path[root.len..];
    if (path[root.len] == '/') return path[root.len + 1 ..];
    return null;
}

fn pathHasComponent(path: []const u8, comp: []const u8): bool {
    let pos: usize = 0;
    while (pos < path.len) {
        while (pos < path.len && path[pos] == '/') : (pos += 1) {}
        if (pos >= path.len) break;
        const start = pos;
        while (pos < path.len && path[pos] != '/') : (pos += 1) {}
        if (std.mem.eql(u8, path[start..pos], comp)) return true;
    }
    return false;
}

pub fn detectProjectRoot(alloc: std.mem.Allocator, entry_abs: []const u8): RaiiColError!OwnedBytes {
    const entry_dir_raw = pathParent(entry_abs);
    const entry_dir: []const u8 = if (entry_dir_raw.len > 0) entry_dir_raw else ".";
    let src_parent = OwnedBytes.init(alloc);

    let cur = entry_dir;
    while (cur.len > 0) {
        if (src_parent.len == 0 && std.mem.eql(u8, pathFileName(cur), "src")) {
            const sp = pathParent(cur);
            if (sp.len > 0) src_parent.appendSlice(sp)?;
        }
        const cap_json = joinPaths(alloc, cur, "cap.json")?;
        if (pathExists(cap_json.asSlice())) {
            if (rel := stripPrefixPath(entry_abs, cur)) {
                if (!pathHasComponent(rel, "temp")) {
                    return OwnedBytes.fromSlice(alloc, cur)?;
                }
            }
        }
        const next_par = pathParent(cur);
        if (next_par.len == 0 || std.mem.eql(u8, next_par, cur)) break;
        cur = next_par;
    }

    if (src_parent.len > 0) return src_parent;
    return OwnedBytes.fromSlice(alloc, entry_dir)?;
}

fn collectLibRoots(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    include_paths: []const ([]const u8),
): RaiiColError!StringList {
    let roots = StringList.init(alloc);
    let i: usize = 0;
    while (i < include_paths.len) : (i += 1) {
        if (isDirPath(include_paths[i])) {
            const canon = canonicalizePath(alloc, include_paths[i])?;
            if (!std.mem.eql(u8, canon.asSlice(), project_root)) {
                * = roots.pushUnique(canon.asSlice())?;
            }
        }
    }
    const defaults: [2]([]const u8) = ["/data/dev/cp/lib", "/root/.cap/lib"];
    let d: usize = 0;
    while (d < defaults.len) : (d += 1) {
        if (isDirPath(defaults[d])) {
            const canon = canonicalizePath(alloc, defaults[d])?;
            if (!std.mem.eql(u8, canon.asSlice(), project_root)) {
                * = roots.pushUnique(canon.asSlice())?;
            }
        }
    }
    return roots;
}

pub fn replaceCpExtWithZig(alloc: std.mem.Allocator, rel: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.endsWith(u8, rel, ".cp")) {
        let out = OwnedBytes.init(alloc);
        out.appendSlice(rel[0 .. rel.len - 3])?;
        out.appendSlice(".zig")?;
        return out;
    }
    if (std.mem.endsWith(u8, rel, ".zig")) {
        return OwnedBytes.fromSlice(alloc, rel)?;
    }
    return withExtension(alloc, rel, "zig");
}

pub fn mapModuleRelPath(
    alloc: std.mem.Allocator,
    abs_path: []const u8,
    project_root: []const u8,
    lib_roots: &StringList,
): RaiiColError!OwnedBytes {
    let i: usize = 0;
    while (i < lib_roots.count()) : (i += 1) {
        if (rel := stripPrefixPath(abs_path, lib_roots.get(i))) {
            const zig_rel = replaceCpExtWithZig(alloc, rel)?;
            return joinPaths(alloc, "_lib", zig_rel.asSlice())?;
        }
    }
    if (rel := stripPrefixPath(abs_path, project_root)) {
        return replaceCpExtWithZig(alloc, rel)?;
    }
    // Check inside cap_modules
    if (cm_idx := std.mem.lastIndexOf(u8, abs_path, "/cap_modules/")) {
        const after = abs_path[cm_idx + "/cap_modules/".len ..];
        const zig_rel = replaceCpExtWithZig(alloc, after)?;
        return joinPaths(alloc, "_deps", zig_rel.asSlice())?;
    }
    const h32: u32 = (fnv1a64(abs_path) & 0xffffffff) as u32;
    const fname_raw = pathFileName(abs_path);
    const fname: []const u8 = if (fname_raw.len > 0) fname_raw else "mod.cp";
    let ext_p = OwnedBytes.init(alloc);
    ext_p.appendFmt("_ext/{x:0>8}_{s}", .{ h32, fname })?;
    return replaceCpExtWithZig(alloc, ext_p.asSlice())?;
}

pub fn computeZigImportRel(
    alloc: std.mem.Allocator,
    from_zig_rel: []const u8,
    to_zig_rel: []const u8,
): RaiiColError!OwnedBytes {
    const from_dir = pathParent(from_zig_rel);
    let from_comps = StringList.init(alloc);
    let pos: usize = 0;
    while (pos < from_dir.len) {
        while (pos < from_dir.len && from_dir[pos] == '/') : (pos += 1) {}
        if (pos >= from_dir.len) break;
        const s = pos;
        while (pos < from_dir.len && from_dir[pos] != '/') : (pos += 1) {}
        const seg = from_dir[s..pos];
        if (!std.mem.eql(u8, seg, ".")) from_comps.push(seg)?;
    }

    let to_comps = StringList.init(alloc);
    pos = 0;
    while (pos < to_zig_rel.len) {
        while (pos < to_zig_rel.len && to_zig_rel[pos] == '/') : (pos += 1) {}
        if (pos >= to_zig_rel.len) break;
        const s = pos;
        while (pos < to_zig_rel.len && to_zig_rel[pos] != '/') : (pos += 1) {}
        const seg = to_zig_rel[s..pos];
        if (!std.mem.eql(u8, seg, ".")) to_comps.push(seg)?;
    }

    let common: usize = 0;
    while (common < from_comps.count() && common < to_comps.count()
        && std.mem.eql(u8, from_comps.get(common), to_comps.get(common))) : (common += 1) {}

    let out = OwnedBytes.init(alloc);
    let up = common;
    while (up < from_comps.count()) : (up += 1) {
        if (out.len > 0) out.appendByte('/')?;
        out.appendSlice("..")?;
    }
    let down = common;
    while (down < to_comps.count()) : (down += 1) {
        if (out.len > 0) out.appendByte('/')?;
        out.appendSlice(to_comps.get(down))?;
    }
    if (std.mem.startsWith(u8, out.asSlice(), "../") || std.mem.startsWith(u8, out.asSlice(), "./")) {
        return out;
    }
    let prefixed = OwnedBytes.init(alloc);
    prefixed.appendSlice("./")?;
    prefixed.appendSlice(out.asSlice())?;
    return prefixed;
}

pub fn ensureDirRecursive(alloc: std.mem.Allocator, dir_path: []const u8): RaiiColError!void {
    if (dir_path.len == 0 || std.mem.eql(u8, dir_path, ".") || std.mem.eql(u8, dir_path, "/")) return;
    if (exists(dir_path)) return;
    let cur = OwnedBytes.init(alloc);
    let i: usize = 0;
    if (dir_path[0] == '/') {
        cur.appendByte('/')?;
        i = 1;
    }
    while (i < dir_path.len) {
        while (i < dir_path.len && dir_path[i] == '/') : (i += 1) {}
        if (i >= dir_path.len) break;
        const start = i;
        while (i < dir_path.len && dir_path[i] != '/') : (i += 1) {}
        if (cur.len > 0 && cur.asSlice()[cur.len - 1] != '/') {
            cur.appendByte('/')?;
        }
        cur.appendSlice(dir_path[start..i])?;
        if (!exists(cur.asSlice())) {
            mkdir(cur.asSlice());
        }
    }
}

fn writeIfChanged(alloc: std.mem.Allocator, path: []const u8, content: []const u8, force: bool): RaiiColError!bool {
    if (!force && isFilePath(path)) {
        const existing_opt = readFileOwned(alloc, path);
        if (existing := existing_opt) {
            if (std.mem.eql(u8, existing.asSlice(), content)) {
                return false;
            }
        }
    }
    const par = pathParent(path);
    if (par.len > 0) ensureDirRecursive(alloc, par)?;
    writeFileSync(path, content);
    return true;
}

fn readFirstLine(alloc: std.mem.Allocator, path: []const u8): RaiiColError!OwnedBytes? {
    if (content := readFileOwned(alloc, path)) {
        const s = content.asSlice();
        let end: usize = 0;
        while (end < s.len && s[end] != '\n' && s[end] != '\r') : (end += 1) {}
        return OwnedBytes.fromSlice(alloc, s[0..end])?;
    }
    return null;
}

fn checkParallelCapJson(alloc: std.mem.Allocator, project_root: []const u8): RaiiColError!bool {
    const p = joinPaths(alloc, project_root, "cap.json")?;
    const content_opt = readFileOwned(alloc, p.asSlice());
    if (content := content_opt) {
        const s = content.asSlice();
        return std.mem.indexOf(u8, s, "\"mode\": \"parallel\"") != null
            || std.mem.indexOf(u8, s, "\"mode\":\"parallel\"") != null;
    }
    return false;
}

// ============================================================================
// Import Edge Resolution & Module Scanner
// ============================================================================

struct TargetResolution {
    kind: ResolvedTargetKind = ResolvedTargetKind.External,
    path: OwnedBytes,

    ~init() { _.path.~init(); }
}

fn resolveModularImport(
    alloc: std.mem.Allocator,
    importer_abs: []const u8,
    source: []const u8,
    include_paths: []const ([]const u8),
): RaiiColError!TargetResolution {
    if (std.mem.eql(u8, source, "std")) {
        return TargetResolution{ kind: ResolvedTargetKind.Std, path: OwnedBytes.fromSlice(alloc, "std")? };
    }
    if (isCapHubSource(source)) {
        return TargetResolution{ kind: ResolvedTargetKind.CapHub, path: OwnedBytes.fromSlice(alloc, source)? };
    }
    if (std.mem.endsWith(u8, source, ".zig")
        && (std.mem.startsWith(u8, source, "./") || std.mem.startsWith(u8, source, "../") || std.mem.startsWith(u8, source, "/")))
    {
        const par = pathParent(importer_abs);
        const cand = joinPaths(alloc, if (par.len > 0) par else ".", source)?;
        if (isFilePath(cand.asSlice())) {
            const canon = canonicalizePath(alloc, cand.asSlice())?;
            return TargetResolution{ kind: ResolvedTargetKind.ZigFile, path: move canon };
        }
    }
    const res_opt = resolveSourcePath(alloc, importer_abs, source, include_paths)?;
    if (p := res_opt) {
        const canon = canonicalizePath(alloc, p.asSlice())?;
        return TargetResolution{ kind: ResolvedTargetKind.CpFile, path: move canon };
    }
    return TargetResolution{ kind: ResolvedTargetKind.External, path: OwnedBytes.fromSlice(alloc, source)? };
}

fn extractPragmaArg(line: []const u8, prefix: []const u8): ([]const u8)? {
    if (!std.mem.startsWith(u8, line, prefix)) return null;
    const rest = line[prefix.len..];
    if (end := std.mem.indexOfScalar(u8, rest, '"')) {
        return rest[0..end];
    }
    return null;
}

fn scanCpModuleInto(
    alloc: std.mem.Allocator,
    code: []const u8,
    mod: Module,
    pool: *AstPool,
    scan: *CachedFileScan,
): RaiiColError!void {
    const fp = computeFileFingerprint(alloc, code)?;
    scan.content_hash = fp.content_hash;
    scan.interface_hash = fp.interface_hash;

    const empty_src: []const u8 = "";
    const referenced = collectModuleReferencedIdents(alloc, pool, empty_src, mod)?;

    // Scan top-level comment pragmas
    let line_start: usize = 0;
    let idx: usize = 0;
    while (idx <= code.len) : (idx += 1) {
        if (idx == code.len || code[idx] == '\n') {
            const line = std.mem.trim(u8, code[line_start..idx], " \t\r");
            if (std.mem.startsWith(u8, line, "//")) {
                const c = std.mem.trimStart(u8, line[2..], " \t");
                if (lp := extractPragmaArg(c, "@linkPath(\"")) {
                    * = scan.link_paths.pushUnique(lp)?;
                } else if (ll := extractPragmaArg(c, "@linkLib(\"")) {
                    * = scan.link_libs.pushUnique(ll)?;
                } else if (ll2 := extractPragmaArg(c, "@linkLibrary(\"")) {
                    * = scan.link_libs.pushUnique(ll2)?;
                } else if (ci := extractPragmaArg(c, "@cInclude(\"")) {
                    * = scan.c_includes.pushUnique(ci)?;
                }
            }
            line_start = idx + 1;
        }
    }

    const item_ids = pool.getIdSlice(mod.body);
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        switch (pool.getItem(item_ids[i])) {
            .Import => |imp_id| {
                const imp = pool.getImport(imp_id);
                const src = pool.strSlice(empty_src, imp.source);
                if (isExternalPackageSource(src)) {
                    if (!isImportUsed(pool, empty_src, imp, &referenced)) continue;
                    * = scan.used_packages.pushUnique(src)?;
                } else if (std.mem.startsWith(u8, src, "cap:") && isImportUsed(pool, empty_src, imp, &referenced)) {
                    * = scan.used_packages.pushUnique(src)?;
                }
                * = scan.raw_imports.pushUnique(src)?;
            },
            .Export => |ex_id| {
                const exp = pool.getExport(ex_id);
                const specs = pool.getIdSlice(exp.specifiers);
                if (src_ref := exp.source) {
                    const src = pool.strSlice(empty_src, src_ref);
                    if (isExternalPackageSource(src) || std.mem.startsWith(u8, src, "cap:")) {
                        * = scan.used_packages.pushUnique(src)?;
                    }
                    * = scan.raw_imports.pushUnique(src)?;
                    if (specs.len == 0) {
                        * = scan.reexport_stars.pushUnique(src)?;
                    } else {
                        * = scan.reexport_named_srcs.pushUnique(src)?;
                        let si: usize = 0;
                        while (si < specs.len) : (si += 1) {
                            * = scan.exported_symbols.pushUnique(pool.identText(empty_src, pool.getExportSpec(specs[si]).exported))?;
                        }
                    }
                } else {
                    let si: usize = 0;
                    while (si < specs.len) : (si += 1) {
                        * = scan.exported_symbols.pushUnique(pool.identText(empty_src, pool.getExportSpec(specs[si]).exported))?;
                    }
                }
            },
            .Decl => |did| {
                switch (pool.getDecl(did)) {
                    .Func => |fid| { * = scan.exported_symbols.pushUnique(pool.identText(empty_src, pool.getFunc(fid).ident))?; },
                    .Class => |cid| {
                        const cls = pool.getClass(cid);
                        let is_c = false;
                        const metas = pool.getIdSlice(cls.meta);
                        let mi: usize = 0;
                        while (mi < metas.len) : (mi += 1) {
                            if (std.mem.eql(u8, pool.identText(empty_src, pool.getMetaItem(metas[mi]).name), "c")) {
                                is_c = true;
                                break;
                            }
                        }
                        if (!is_c || cls.is_pub) {
                            * = scan.exported_symbols.pushUnique(pool.identText(empty_src, cls.ident))?;
                        }
                    },
                    .Enum => |eid| { * = scan.exported_symbols.pushUnique(pool.identText(empty_src, pool.getEnum(eid).ident))?; },
                    .Trait => |tid| { * = scan.exported_symbols.pushUnique(pool.identText(empty_src, pool.getTrait(tid).ident))?; },
                    .ErrorSet => |esid| { * = scan.exported_symbols.pushUnique(pool.identText(empty_src, pool.getErrorSet(esid).ident))?; },
                    .TypeAlias => |taid| {
                        const ta = pool.getTypeAlias(taid);
                        if (ta.is_pub) * = scan.exported_symbols.pushUnique(pool.identText(empty_src, ta.ident))?;
                    },
                    .CInclude => |ci| { * = scan.c_includes.pushUnique(pool.strSlice(empty_src, ci.header))?; },
                    else => {},
                }
            },
            .Stmt => |sid| {
                switch (pool.getStmt(sid)) {
                    .Var => |vid| {
                        const v = pool.getVarDecl(vid);
                        if ((v.is_pub || v.is_extern) && v.pat != NO_NODE) {
                            switch (pool.getPattern(v.pat)) {
                                .Ident => |id| { * = scan.exported_symbols.pushUnique(pool.identText(empty_src, id))?; },
                                else => {},
                            }
                        }
                    },
                    .Expr => |eid| {
                        if (eid != NO_NODE) {
                            switch (pool.getExpr(eid)) {
                                .Zig => |z| {
                                    const znames = extractTopLevelZigPubNames(alloc, pool.strSlice(empty_src, z.code))?;
                                    let zi: usize = 0;
                                    while (zi < znames.count()) : (zi += 1) {
                                        * = scan.exported_symbols.pushUnique(znames.get(zi))?;
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            },
        }
    }

    const hub = extractCapHubAliases(alloc, pool, empty_src, mod)?;
    scan.uses_cap_hub = hub.uses_cap_hub;
    if (hub.uses_cap_hub) {
        let mems = scanCapHubMembers(alloc, code, &hub.aliases)?;
        let si: usize = 0;
        while (si < hub.named_specs.count()) : (si += 1) {
            const sp_name = hub.named_specs.get(si);
            const t_opt = resolveCapHubTarget(alloc, sp_name)?;
            if (t_opt != null) mems.put(sp_name, true)?;
        }
        let slot: usize = 0;
        while (slot < mems.slotCount()) : (slot += 1) {
            if (mems.isOccupied(slot)) {
                * = scan.cap_hub_members.pushUnique(mems.keyAt(slot))?;
            }
        }
    }
}

// ============================================================================
// Red-Green Transitive Interface Hashing (`cpc-modular-v6`)
// ============================================================================

fn hashDepInterfaceTransitive(
    dep_path: []const u8,
    nodes: &ManagedVec<ModuleNode>,
    path_to_idx: &ManagedStringMap<u32>,
    visited: *ManagedStringMap<u8>,
    h: *u64,
): RaiiColError!void {
    if (visited.contains(dep_path)) return;
    visited.put(dep_path, 1)?;
    const idx_opt = path_to_idx.get(dep_path);
    if (idx_opt == null) return;
    const node = &nodes.items[idx_opt.? as usize];
    fnv1aUpdateU64(h, node.scan.interface_hash);
    let i: usize = 0;
    while (i < node.scan.exported_symbols.count()) : (i += 1) {
        fnv1aUpdate(h, node.scan.exported_symbols.get(i));
        const sep: [1]u8 = [0x1e];
        fnv1aUpdate(h, &sep);
    }
    const ep = node.edge_pool.asSlice();
    i = 0;
    while (i < node.scan.reexport_stars.count()) : (i += 1) {
        if (edge := node.findEdge(node.scan.reexport_stars.get(i))) {
            if (edge.kind == ResolvedTargetKind.CpFile) {
                hashDepInterfaceTransitive(edge.target.slice(ep), nodes, path_to_idx, visited, h)?;
            }
        }
    }
    i = 0;
    while (i < node.scan.reexport_named_srcs.count()) : (i += 1) {
        if (edge := node.findEdge(node.scan.reexport_named_srcs.get(i))) {
            if (edge.kind == ResolvedTargetKind.CpFile) {
                hashDepInterfaceTransitive(edge.target.slice(ep), nodes, path_to_idx, visited, h)?;
            }
        }
    }
}

fn computeModuleIncHash(
    alloc: std.mem.Allocator,
    node: &ModuleNode,
    nodes: &ManagedVec<ModuleNode>,
    path_to_idx: &ManagedStringMap<u32>,
    mounted_cap_ns: &ManagedStringMap<u32>,
    is_entry: bool,
    is_parallel_entry: bool,
    opts: ModularOptions,
): RaiiColError!OwnedBytes {
    let h: u64 = 0xcbf29ce484222325;
    if (is_entry) {
        fnv1aUpdate(&h, "cpc-modular-v6:");
    } else {
        fnv1aUpdate(&h, "cpc-modular-v6-sub:");
    }
    const flags: [5]u8 = [
        if (is_entry) 1 else 0,
        if (is_parallel_entry) 1 else 0,
        if (opts.beam) 1 else 0,
        if (opts.lib) 1 else 0,
        if (opts.is_fuzz) 1 else 0,
    ];
    fnv1aUpdate(&h, &flags);
    if (ft := opts.fuzz_target) fnv1aUpdate(&h, ft);
    fnv1aUpdate(&h, "profile:");
    fnv1aUpdate(&h, opts.profile);
    if (is_entry) {
        if (w := opts.workers) {
            fnv1aUpdate(&h, "workers:");
            fnv1aUpdate(&h, w);
        }
    }
    fnv1aUpdateU64(&h, node.scan.content_hash);

    const ep = node.edge_pool.asSlice();
    let i: usize = 0;
    while (i < node.edges.len) : (i += 1) {
        const edge = node.edges.items[i];
        fnv1aUpdate(&h, edge.raw_src.slice(ep));
        fnv1aUpdate(&h, "->");
        const tgt = edge.target.slice(ep);
        switch (edge.kind) {
            .Std => fnv1aUpdate(&h, "std"),
            .CapHub => {
                fnv1aUpdate(&h, "cap_hub");
                let ci: usize = 0;
                while (ci < node.scan.cap_hub_members.count()) : (ci += 1) {
                    const ns = node.scan.cap_hub_members.get(ci);
                    fnv1aUpdate(&h, ns);
                    if (sub_idx := mounted_cap_ns.get(ns)) {
                        let vis = ManagedStringMap<u8>.init(alloc);
                        hashDepInterfaceTransitive(nodes.items[sub_idx as usize].abs_path.asSlice(), nodes, path_to_idx, &vis, &h)?;
                    }
                }
            },
            .CpFile => {
                fnv1aUpdate(&h, tgt);
                let vis = ManagedStringMap<u8>.init(alloc);
                hashDepInterfaceTransitive(tgt, nodes, path_to_idx, &vis, &h)?;
            },
            .ZigFile => {
                fnv1aUpdate(&h, tgt);
                if (zbuf := readFileOwned(alloc, tgt)) {
                    fnv1aUpdateU64(&h, fnv1a64(zbuf.asSlice()));
                }
            },
            .External => fnv1aUpdate(&h, tgt),
        }
        fnv1aUpdate(&h, ";");
    }

    let hex = OwnedBytes.init(alloc);
    hex.appendFmt("{x:0>16}", .{h})?;
    return hex;
}

fn collectTransitiveExports(
    mod_path: []const u8,
    nodes: &ManagedVec<ModuleNode>,
    path_to_idx: &ManagedStringMap<u32>,
    visited: *ManagedStringMap<u8>,
    out: *StringList,
): RaiiColError!void {
    if (visited.contains(mod_path)) return;
    visited.put(mod_path, 1)?;
    const idx_opt = path_to_idx.get(mod_path);
    if (idx_opt == null) return;
    const node = &nodes.items[idx_opt.? as usize];
    let i: usize = 0;
    while (i < node.scan.exported_symbols.count()) : (i += 1) {
        * = out.pushUnique(node.scan.exported_symbols.get(i))?;
    }
    const ep = node.edge_pool.asSlice();
    i = 0;
    while (i < node.scan.reexport_stars.count()) : (i += 1) {
        if (edge := node.findEdge(node.scan.reexport_stars.get(i))) {
            if (edge.kind == ResolvedTargetKind.CpFile) {
                collectTransitiveExports(edge.target.slice(ep), nodes, path_to_idx, visited, out)?;
            }
        }
    }
}

// ============================================================================
// Main Modular Incremental Compilation Engine (`compileModular`)
// ============================================================================

pub fn compileModular(alloc: std.mem.Allocator, opts: ModularOptions): RaiiColError!ModularResult {
    let result = ModularResult.init(alloc);
    if (!pathExists(opts.entry)) {
        result.ok = false;
        result.errors.appendFmt("Failed to resolve entry '{s}'\n", .{opts.entry})?;
        return result;
    }

    const entry_abs = canonicalizePath(alloc, opts.entry)?;
    const project_root = detectProjectRoot(alloc, entry_abs.asSlice())?;
    const lib_roots = collectLibRoots(alloc, project_root.asSlice(), opts.include_paths)?;
    const is_parallel_entry = checkParallelCapJson(alloc, project_root.asSlice())?;

    ensureDirRecursive(alloc, opts.emit_dir)?;

    let pool = AstPool.init(alloc);
    let mod_cache = ParsedModuleCache.init(alloc);
    let nodes = ManagedVec<ModuleNode>.init(alloc);
    defer {
        let ni: usize = 0;
        while (ni < nodes.len) : (ni += 1) {
            nodes.items[ni].~init();
        }
    }
    let path_to_idx = ManagedStringMap<u32>.init(alloc);
    let zig_sync_abs = StringList.init(alloc);
    let zig_sync_rel = StringList.init(alloc);
    let zig_sync_map = ManagedStringMap<u32>.init(alloc);
    let queue = StringList.init(alloc);
    let queued = ManagedStringMap<u8>.init(alloc);
    let mounted_cap_ns = ManagedStringMap<u32>.init(alloc);
    let mounted_ns_names = StringList.init(alloc);
    let uses_cap_hub = false;
    let cap_core_abs = OwnedBytes.init(alloc);

    queue.push(entry_abs.asSlice())?;
    queued.put(entry_abs.asSlice(), 1)?;

    // Pass 1: BFS build module graph & scan all reachable .cp files
    let q_head: usize = 0;
    while (q_head < queue.count()) : (q_head += 1) {
        const abs_path_buf = OwnedBytes.fromSlice(alloc, queue.get(q_head))?;
        const abs_path = abs_path_buf.asSlice();
        let raw_buf = OwnedBytes.init(alloc);
        if (rb := readFileOwned(alloc, abs_path)) {
            raw_buf.appendSlice(rb.asSlice())?;
        } else {
            result.ok = false;
            result.errors.appendFmt("Failed to read '{s}'\n", .{abs_path})?;
            return result;
        }

        // Parse into shared pool & cache
        let parse_diags = DiagnosticBag.init(alloc);
        const mod_ast = parseModuleIntoPool(alloc, &pool, raw_buf.asSlice(), &parse_diags)?;
        if (parse_diags.hasErrors()) {
            result.ok = false;
            parse_diags.renderAll(raw_buf.asSlice(), abs_path, &result.errors)?;
            return result;
        }
        * = mod_cache.insert(abs_path, raw_buf.asSlice(), mod_ast)?;

        const rel_zig = mapModuleRelPath(alloc, abs_path, project_root.asSlice(), &lib_roots)?;
        let node = ModuleNode.init(alloc, abs_path, rel_zig.asSlice())?;
        scanCpModuleInto(alloc, raw_buf.asSlice(), mod_ast, &pool, &node.scan)?;

        if (node.scan.uses_cap_hub) {
            uses_cap_hub = true;
            if (cap_core_abs.len == 0) {
                if (core_p := findCapCoreFile(alloc, opts.include_paths)?) {
                    cap_core_abs.appendSlice(core_p.asSlice())?;
                    if (!queued.contains(core_p.asSlice())) {
                        queued.put(core_p.asSlice(), 1)?;
                        queue.push(core_p.asSlice())?;
                    }
                }
            }
            let mi: usize = 0;
            while (mi < node.scan.cap_hub_members.count()) : (mi += 1) {
                const ns = node.scan.cap_hub_members.get(mi);
                if (rel_cp := resolveCapHubTarget(alloc, ns)?) {
                    if (sub_abs := findLibFile(alloc, rel_cp.asSlice(), opts.include_paths)?) {
                        * = mounted_ns_names.pushUnique(ns)?;
                        if (!queued.contains(sub_abs.asSlice())) {
                            queued.put(sub_abs.asSlice(), 1)?;
                            queue.push(sub_abs.asSlice())?;
                        }
                    }
                }
            }
        }

        let ri: usize = 0;
        while (ri < node.scan.raw_imports.count()) : (ri += 1) {
            const raw_src = node.scan.raw_imports.get(ri);
            const tgt = resolveModularImport(alloc, abs_path, raw_src, opts.include_paths)?;
            switch (tgt.kind) {
                .CpFile => {
                    if (!queued.contains(tgt.path.asSlice())) {
                        queued.put(tgt.path.asSlice(), 1)?;
                        queue.push(tgt.path.asSlice())?;
                    }
                },
                .ZigFile => {
                    if (!zig_sync_map.contains(tgt.path.asSlice())) {
                        const zrel = mapModuleRelPath(alloc, tgt.path.asSlice(), project_root.asSlice(), &lib_roots)?;
                        const zidx = zig_sync_abs.count() as u32;
                        zig_sync_abs.push(tgt.path.asSlice())?;
                        zig_sync_rel.push(zrel.asSlice())?;
                        zig_sync_map.put(tgt.path.asSlice(), zidx)?;
                    }
                },
                else => {},
            }
            node.addEdge(raw_src, tgt.kind, tgt.path.asSlice())?;
        }

        const node_idx = nodes.len as u32;
        path_to_idx.put(abs_path, node_idx)?;
        nodes.push(move node)?;
    }

    // Bind mounted_cap_ns -> node idx
    let mni: usize = 0;
    while (mni < mounted_ns_names.count()) : (mni += 1) {
        const ns = mounted_ns_names.get(mni);
        if (rel_cp := resolveCapHubTarget(alloc, ns)?) {
            if (sub_abs := findLibFile(alloc, rel_cp.asSlice(), opts.include_paths)?) {
                if (nidx := path_to_idx.get(sub_abs.asSlice())) {
                    mounted_cap_ns.put(ns, nidx)?;
                }
            }
        }
    }

    // Pass 2: Compute Red-Green incremental hashes & dirty flags
    let expected_hdr = OwnedBytes.init(alloc);
    let ni: usize = 0;
    while (ni < nodes.len) : (ni += 1) {
        const is_entry = std.mem.eql(u8, nodes.items[ni].abs_path.asSlice(), entry_abs.asSlice());
        const inc_h = computeModuleIncHash(
            alloc, &nodes.items[ni], &nodes, &path_to_idx, &mounted_cap_ns,
            is_entry, is_entry && is_parallel_entry, opts,
        )?;
        nodes.items[ni].inc_hash.clear();
        nodes.items[ni].inc_hash.appendSlice(inc_h.asSlice())?;

        const out_zig = joinPaths(alloc, opts.emit_dir, nodes.items[ni].rel_zig_path.asSlice())?;
        expected_hdr.clear();
        expected_hdr.appendFmt("// @cp_inc_hash:{s}", .{inc_h.asSlice()})?;
        let dirty = opts.force || !isFilePath(out_zig.asSlice());
        if (!dirty) {
            const fl_opt = readFirstLine(alloc, out_zig.asSlice())?;
            if (fl := fl_opt) {
                if (!std.mem.eql(u8, fl.asSlice(), expected_hdr.asSlice())) {
                    dirty = true;
                }
            } else {
                dirty = true;
            }
        }
        nodes.items[ni].is_dirty = dirty;
    }

    // Sync shared runtime __cp_runtime.zig
    const runtime_rel: []const u8 = "__cp_runtime.zig";
    const runtime_out = joinPaths(alloc, opts.emit_dir, runtime_rel)?;
    const runtime_code = generateSharedRuntime(alloc)?;
    * = writeIfChanged(alloc, runtime_out.asSlice(), runtime_code.asSlice(), opts.force)?;

    // Sync directly imported .zig files
    let zi: usize = 0;
    while (zi < zig_sync_abs.count()) : (zi += 1) {
        if (zbytes := readFileOwned(alloc, zig_sync_abs.get(zi))) {
            const dest = joinPaths(alloc, opts.emit_dir, zig_sync_rel.get(zi))?;
            * = writeIfChanged(alloc, dest.asSlice(), zbytes.asSlice(), opts.force)?;
        }
    }

    // Pass 3: Transpile dirty modules with cross-file + transitive metadata
    result.total = nodes.len;
    const empty_src: []const u8 = "";

    ni = 0;
    while (ni < nodes.len) : (ni += 1) {
        if (!nodes.items[ni].is_dirty) {
            result.cached += 1;
            continue;
        }
        result.transpiled += 1;

        const node_abs = nodes.items[ni].abs_path.asSlice();
        const node_rel = nodes.items[ni].rel_zig_path.asSlice();
        const is_entry = std.mem.eql(u8, node_abs, entry_abs.asSlice());
        const cache_idx = mod_cache.path_to_idx.get(node_abs).?;
        let module = mod_cache.getModule(cache_idx);
        const mod_source = mod_cache.getSource(cache_idx);

        // Build import_map, ImportedEnv, transitive bg types, and namespace fn sigs
        let import_map_keys = StringList.init(alloc);
        let import_map_vals = StringList.init(alloc);
        let imported_env = ImportedEnv.init(alloc);
        let env_visited = ManagedStringMap<u8>.init(alloc);
        let seed_modules = StringList.init(alloc);
        let ns_names = StringList.init(alloc);
        let ns_paths = StringList.init(alloc);

        const ep = nodes.items[ni].edge_pool.asSlice();
        const item_count = module.body.len as usize;
        let ii: usize = 0;
        while (ii < item_count) : (ii += 1) {
            const cur_iid = pool.extra_ids.items[(module.body.start as usize) + ii];
            switch (pool.getItem(cur_iid)) {
                .Import => |imp_id| {
                    const imp = pool.getImport(imp_id);
                    const src = pool.strSlice(empty_src, imp.source);
                    if (edge := nodes.items[ni].findEdge(src)) {
                        const tgt_str = edge.target.slice(ep);
                        switch (edge.kind) {
                            .CpFile => {
                                if (def := imp.default_specifier) {
                                    ns_names.push(pool.identText(empty_src, def))?;
                                    ns_paths.push(tgt_str)?;
                                }
                                if (tidx := path_to_idx.get(tgt_str)) {
                                    const rel_imp = computeZigImportRel(alloc, node_rel, nodes.items[tidx as usize].rel_zig_path.asSlice())?;
                                    import_map_keys.push(src)?;
                                    import_map_vals.push(rel_imp.asSlice())?;
                                }
                                * = seed_modules.pushUnique(tgt_str)?;
                                let has_star = false;
                                let has_named = false;
                                let wanted = ManagedStringMap<u8>.init(alloc);
                                const specs = pool.getIdSlice(imp.specifiers);
                                let si0: usize = 0;
                                while (si0 < specs.len) : (si0 += 1) {
                                    const sp = pool.getImportSpec(specs[si0]);
                                    const orig_n = pool.identText(empty_src, sp.imported);
                                    if (std.mem.eql(u8, orig_n, "*")) {
                                        has_star = true;
                                    } else {
                                        has_named = true;
                                        wanted.put(orig_n, 1)?;
                                    }
                                }
                                const want_ptr: (&ManagedStringMap<u8>)? = if (has_named && !has_star) &wanted else null;
                                collectExportedEnvFromModule(
                                    alloc, tgt_str, want_ptr, opts.include_paths,
                                    &pool, &mod_cache, &env_visited, &imported_env, &result.errors,
                                )?;
                                // Apply named import aliases (`orig as local`)
                                let si: usize = 0;
                                while (si < specs.len) : (si += 1) {
                                    const sp = pool.getImportSpec(specs[si]);
                                    const orig_n = pool.identText(empty_src, sp.imported);
                                    const loc_n = pool.identText(empty_src, sp.local);
                                    if (!std.mem.eql(u8, orig_n, "*") && !std.mem.eql(u8, orig_n, loc_n)) {
                                        let sub_w = ManagedStringMap<u8>.init(alloc);
                                        sub_w.put(orig_n, 1)?;
                                        let sub_env = ImportedEnv.init(alloc);
                                        let sub_vis = ManagedStringMap<u8>.init(alloc);
                                        collectExportedEnvFromModule(
                                            alloc, tgt_str, &sub_w, opts.include_paths,
                                            &pool, &mod_cache, &sub_vis, &sub_env, &result.errors,
                                        )?;
                                        let di: usize = 0;
                                        while (di < sub_env.decls.len) : (di += 1) {
                                            imported_env.pushDecl(sub_env.decls.items[di].decl_id, loc_n)?;
                                        }
                                    }
                                }
                            },
                            .ZigFile => {
                                if (zidx := zig_sync_map.get(tgt_str)) {
                                    const rel_imp = computeZigImportRel(alloc, node_rel, zig_sync_rel.get(zidx as usize))?;
                                    import_map_keys.push(src)?;
                                    import_map_vals.push(rel_imp.asSlice())?;
                                }
                            },
                            .Std => {
                                import_map_keys.push(src)?;
                                import_map_vals.push("std")?;
                            },
                            .CapHub => {
                                const rel_imp = computeZigImportRel(alloc, node_rel, "_lib/_cap/index.zig")?;
                                import_map_keys.push(src)?;
                                import_map_vals.push(rel_imp.asSlice())?;
                            },
                            .External => {},
                        }
                    }
                },
                .Export => |ex_id| {
                    const exp = pool.getExport(ex_id);
                    if (sr := exp.source) {
                        const src = pool.strSlice(empty_src, sr);
                        if (edge := nodes.items[ni].findEdge(src)) {
                            const tgt_str = edge.target.slice(ep);
                            if (edge.kind == ResolvedTargetKind.CpFile) {
                                if (tidx := path_to_idx.get(tgt_str)) {
                                    const rel_imp = computeZigImportRel(alloc, node_rel, nodes.items[tidx as usize].rel_zig_path.asSlice())?;
                                    import_map_keys.push(src)?;
                                    import_map_vals.push(rel_imp.asSlice())?;
                                }
                                * = seed_modules.pushUnique(tgt_str)?;
                                collectExportedEnvFromModule(
                                    alloc, tgt_str, null, opts.include_paths,
                                    &pool, &mod_cache, &env_visited, &imported_env, &result.errors,
                                )?;
                            } else if (edge.kind == ResolvedTargetKind.ZigFile) {
                                if (zidx := zig_sync_map.get(tgt_str)) {
                                    const rel_imp = computeZigImportRel(alloc, node_rel, zig_sync_rel.get(zidx as usize))?;
                                    import_map_keys.push(src)?;
                                    import_map_vals.push(rel_imp.asSlice())?;
                                }
                            }
                        }
                    }
                },
                else => {},
            }
        }

        const bg_decls = collectTransitiveTypeMetadata(
            alloc, &seed_modules, &imported_env, opts.include_paths,
            &pool, &mod_cache, &result.errors,
        )?;

        // Semantic analysis with imported declarations + transitive background types pre-registered
        let sema_diags = DiagnosticBag.init(alloc);
        let az = Analyzer.init(alloc, mod_source, &pool, &sema_diags)?;
        populateAnalyzerFromEnv(&az, &imported_env)?;
        populateAnalyzerBackgroundTypes(&az, bg_decls.asSlice())?;
        * = analyzeModuleWithAnalyzer(&az, &module)?;
        if (sema_diags.hasErrors()) {
            result.ok = false;
            sema_diags.markCascades(mod_source);
            sema_diags.renderAll(mod_source, node_abs, &result.errors)?;
            return result;
        }

        // Codegen emission
        let cg = Codegen.init(alloc, mod_source, &pool)?;
        cg.is_beam_mode = opts.beam;
        cg.build_profile = cg.internStr(opts.profile)?;
        cg.is_lib_mode = opts.lib;
        cg.is_fuzz_mode = opts.is_fuzz;
        if (ft := opts.fuzz_target) cg.fuzz_target_filter = cg.internStr(ft)?;
        cg.modular_mode = true;
        cg.modular_is_entry = is_entry;
        const rt_rel_imp = computeZigImportRel(alloc, node_rel, runtime_rel)?;
        cg.modular_runtime_import = cg.internStr(rt_rel_imp.asSlice())?;
        cg.modular_inc_hash = cg.internStr(nodes.items[ni].inc_hash.asSlice())?;
        if (is_entry && is_parallel_entry) cg.is_parallel_runtime = true;
        if (is_entry) {
            if (w := opts.workers) cg.cli_workers_spec = cg.internStr(w)?;
        }

        let imi: usize = 0;
        while (imi < import_map_keys.count()) : (imi += 1) {
            const v_s = cg.internStr(import_map_vals.get(imi))?;
            cg.modular_import_map.put(import_map_keys.get(imi), v_s)?;
        }

        // Populate transitive exports for all imported/re-exported CpFile edges
        let ei_exp: usize = 0;
        while (ei_exp < nodes.items[ni].edges.len) : (ei_exp += 1) {
            const edge = nodes.items[ni].edges.items[ei_exp];
            if (edge.kind == ResolvedTargetKind.CpFile) {
                const edge_src = edge.raw_src.slice(ep);
                if (cg.modular_star_exports.contains(edge_src)) continue;
                const tgt_p = edge.target.slice(ep);
                let syms = StringList.init(alloc);
                let vis = ManagedStringMap<u8>.init(alloc);
                collectTransitiveExports(tgt_p, &nodes, &path_to_idx, &vis, &syms)?;
                const list_start = cg.str_list_pool.len as u32;
                let si: usize = 0;
                while (si < syms.count()) : (si += 1) {
                    cg.str_list_pool.push(cg.internStr(syms.get(si))?)?;
                }
                cg.modular_star_exports.put(edge_src, CgRange{ start: list_start, len: syms.count() as u32 })?;
            }
        }

        // Record used packages
        if (is_entry) {
            let pk_seen = ManagedStringMap<u8>.init(alloc);
            let pi: usize = 0;
            while (pi < nodes.len) : (pi += 1) {
                let ui: usize = 0;
                while (ui < nodes.items[pi].scan.used_packages.count()) : (ui += 1) {
                    const pkg = nodes.items[pi].scan.used_packages.get(ui);
                    if (!pk_seen.contains(pkg)) {
                        pk_seen.put(pkg, 1)?;
                        cg.used_packages.push(cg.internStr(pkg)?)?;
                    }
                }
            }
        } else {
            let ui: usize = 0;
            while (ui < nodes.items[ni].scan.used_packages.count()) : (ui += 1) {
                cg.used_packages.push(cg.internStr(nodes.items[ni].scan.used_packages.get(ui))?)?;
            }
        }

        populateCodegenFromEnv(&cg, &imported_env)?;
        populateCodegenBackgroundTypes(&cg, bg_decls.asSlice())?;

        // Register namespace imported function signatures
        let nsi: usize = 0;
        while (nsi < ns_names.count()) : (nsi += 1) {
            let ns_env = ImportedEnv.init(alloc);
            let ns_vis = ManagedStringMap<u8>.init(alloc);
            collectExportedEnvFromModule(
                alloc, ns_paths.get(nsi), null, opts.include_paths,
                &pool, &mod_cache, &ns_vis, &ns_env, &result.errors,
            )?;
            let di: usize = 0;
            while (di < ns_env.decls.len) : (di += 1) {
                switch (pool.getDecl(ns_env.decls.items[di].decl_id)) {
                    .Func => |fid| {
                        cg.registerImportedNsFnSig(ns_names.get(nsi), cg.astIdentText(pool.getFunc(fid).ident), fid)?;
                    },
                    else => {},
                }
            }
        }

        cg.initSource(node_abs, mod_source)?;
        const zig_code = emitModule(&cg, module)?;
        if (cg.errors.len > 0) {
            result.ok = false;
            let ei: usize = 0;
            while (ei < cg.errors.len) : (ei += 1) {
                result.errors.appendFmt("error[codegen] {s}: {s}\n", .{ node_abs, cg.strSlice(cg.errors.items[ei].msg) })?;
            }
            return result;
        }

        const out_zig = joinPaths(alloc, opts.emit_dir, node_rel)?;
        * = writeIfChanged(alloc, out_zig.asSlice(), zig_code.asSlice(), true)?;

        // Write .zig.map source map
        let sm = SourceMap.init(alloc, node_abs, out_zig.asSlice())?;
        let smi: usize = 0;
        while (smi < cg.source_map_entries.len) : (smi += 1) {
            const e = cg.source_map_entries.items[smi];
            const smp = cg.source_map_pool.asSlice();
            sm.addEntry(e.zig_line, e.zig_col, e.cpFileText(smp), e.cp_line, e.cp_col, e.symbolText(smp))?;
        }
        let sm_json = OwnedBytes.init(alloc);
        sm.toJson(&sm_json)?;
        const map_path = withExtension(alloc, out_zig.asSlice(), "zig.map")?;
        * = writeIfChanged(alloc, map_path.asSlice(), sm_json.asSlice(), true)?;
    }

    // Emit lazy Cap Hub index if used
    if (uses_cap_hub) {
        const cap_index_rel: []const u8 = "_lib/_cap/index.zig";
        const cap_index_out = joinPaths(alloc, opts.emit_dir, cap_index_rel)?;
        let hub_zig = OwnedBytes.init(alloc);
        hub_zig.appendSlice("// Generated by CP Compiler — Lazy Cap Hub Index\n")?;
        let emitted_names = ManagedStringMap<u8>.init(alloc);
        if (cap_core_abs.len > 0) {
            if (cidx := path_to_idx.get(cap_core_abs.asSlice())) {
                const core_rel = computeZigImportRel(alloc, cap_index_rel, nodes.items[cidx as usize].rel_zig_path.asSlice())?;
                hub_zig.appendFmt("const __core = @import(\"{s}\");\n\n", .{core_rel.asSlice()})?;
                const core_zig_path = joinPaths(alloc, opts.emit_dir, nodes.items[cidx as usize].rel_zig_path.asSlice())?;
                if (cz := readFileOwned(alloc, core_zig_path.asSlice())) {
                    const pnames = extractTopLevelZigPubNames(alloc, cz.asSlice())?;
                    let pi: usize = 0;
                    while (pi < pnames.count()) : (pi += 1) {
                        const sym = pnames.get(pi);
                        if (mounted_cap_ns.contains(sym) || emitted_names.contains(sym)) continue;
                        emitted_names.put(sym, 1)?;
                        const esc = escapeZigIdent(alloc, sym)?;
                        hub_zig.appendFmt("pub const {s} = __core.{s};\n", .{ esc.asSlice(), esc.asSlice() })?;
                    }
                }
            }
        }
        let mki: usize = 0;
        while (mki < mounted_ns_names.count()) : (mki += 1) {
            const ns = mounted_ns_names.get(mki);
            if (emitted_names.contains(ns)) continue;
            if (sidx := mounted_cap_ns.get(ns)) {
                emitted_names.put(ns, 1)?;
                const sub_rel = computeZigImportRel(alloc, cap_index_rel, nodes.items[sidx as usize].rel_zig_path.asSlice())?;
                const esc = escapeZigIdent(alloc, ns)?;
                hub_zig.appendFmt("pub const {s} = @import(\"{s}\");\n", .{ esc.asSlice(), sub_rel.asSlice() })?;
            }
        }
        * = writeIfChanged(alloc, cap_index_out.asSlice(), hub_zig.asSlice(), opts.force)?;
    }

    // Write __cp_entry.zig shim at emit_dir root + .cpc_cache + .cp_modular_manifest.txt
    const entry_idx = path_to_idx.get(entry_abs.asSlice()).?;
    const entry_rel = nodes.items[entry_idx as usize].rel_zig_path.asSlice();
    const entry_mod_zig = joinPaths(alloc, opts.emit_dir, entry_rel)?;
    const entry_wrapper = joinPaths(alloc, opts.emit_dir, "__cp_entry.zig")?;
    let wrapper_code = OwnedBytes.init(alloc);
    if (opts.is_fuzz || opts.beam) {
        wrapper_code.appendFmt("comptime {{\n    _ = @import(\"./{s}\");\n}}\n", .{entry_rel})?;
    } else {
        wrapper_code.appendFmt(
            "const __entry = @import(\"./{s}\");\npub const main = if (@hasDecl(__entry, \"main\")) __entry.main else struct {{\n    pub fn main() void {{}}\n}}.main;\n",
            .{entry_rel},
        )?;
    }
    * = writeIfChanged(alloc, entry_wrapper.asSlice(), wrapper_code.asSlice(), opts.force)?;

    // Write .cpc_cache summary
    let cache_out = OwnedBytes.init(alloc);
    cache_out.appendFmt("version={s}\n", .{MODULAR_CACHE_VERSION})?;
    ni = 0;
    while (ni < nodes.len) : (ni += 1) {
        cache_out.appendFmt("{s}\t{x:0>16}\t{x:0>16}\t{s}\n", .{
            nodes.items[ni].abs_path.asSlice(),
            nodes.items[ni].scan.content_hash,
            nodes.items[ni].scan.interface_hash,
            nodes.items[ni].inc_hash.asSlice(),
        })?;
    }
    const cache_file = joinPaths(alloc, opts.emit_dir, ".cpc_cache")?;
    * = writeIfChanged(alloc, cache_file.asSlice(), cache_out.asSlice(), opts.force)?;

    // Write .cp_modular_manifest.txt
    let manifest = OwnedBytes.init(alloc);
    manifest.appendFmt("entry={s}\n", .{entry_wrapper.asSlice()})?;
    manifest.appendFmt("entry_module={s}\n", .{entry_mod_zig.asSlice()})?;
    manifest.appendFmt("runtime={s}\n", .{runtime_out.asSlice()})?;
    ni = 0;
    while (ni < nodes.len) : (ni += 1) {
        manifest.appendFmt("module={s} -> {s}\n", .{
            nodes.items[ni].abs_path.asSlice(),
            nodes.items[ni].rel_zig_path.asSlice(),
        })?;
    }
    const manifest_path = joinPaths(alloc, opts.emit_dir, ".cp_modular_manifest.txt")?;
    * = writeIfChanged(alloc, manifest_path.asSlice(), manifest.asSlice(), opts.force)?;

    result.entry_zig_path.appendSlice(entry_wrapper.asSlice())?;
    result.entry_module_zig_path.appendSlice(entry_mod_zig.asSlice())?;
    result.runtime_path.appendSlice(runtime_out.asSlice())?;
    result.summary_line.appendFmt(
        "[cpc-modular] total={d} transpiled={d} cached={d} entry={s}",
        .{ result.total, result.transpiled, result.cached, entry_wrapper.asSlice() },
    )?;
    return result;
}
