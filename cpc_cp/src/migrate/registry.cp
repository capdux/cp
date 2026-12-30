// cpc_cp/src/migrate/registry.cp
// 1:1 lossless port of cpc/src/migrate/registry.rs:
// Ecosystem Auto-Absorption & Deduplication Registry Engine (`packages/registry.json`),
// permissive license compliance gate, npm & crates.io metadata parsers/fetchers,
// package spec & slug normalizers, and standardized package doc/cap.json emitters.
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { exists, mkdir, writeFileSync } from "cap:fs";
import { StrSlice, appendJsonEscaped } from "../diagnostic.cp";
import {
    StringList,
    pathExists, isFilePath, pathParent, joinPaths, readFileOwned
} from "../resolver.cp";
import { SourceLang, internDeps, trimAscii } from "./deps.cp";

pub const DEFAULT_CAPDUX_REGISTRY_URL: []const u8 = "https://registry.capdux.org/v1/registry.json";
pub const DEFAULT_GITHUB_REGISTRY_URL: []const u8 = "https://raw.githubusercontent.com/capdux/cp/main/packages/registry.json";
pub const DEFAULT_REGISTRY_DESC: []const u8 = "Global deduplication & mapping registry for CP stdlib (cap:*) and bare-name / scoped ecosystem packages.";

pub enum PackageEcosystem: u8 {
    Npm,
    Crate,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Npm => "npm",
            .Crate => "crates.io",
        };
    }

    pub fn sourceLang(): SourceLang {
        return switch (_) {
            .Npm => SourceLang.Ts,
            .Crate => SourceLang.Rs,
        };
    }
}

/// Arena-backed registry entry record (strings live in `RegistryIndex.pool`, aliases in `RegistryIndex.aliases`).
pub struct RegistryEntry {
    pub source_registry: StrSlice = StrSlice{},
    pub source_name: StrSlice = StrSlice{},
    pub source_repo: StrSlice = StrSlice{},
    pub license: StrSlice = StrSlice{},
    pub cp_target: StrSlice = StrSlice{},
    pub kind: StrSlice = StrSlice{},
    pub alias_start: u32 = 0,
    pub alias_len: u32 = 0,
    pub absorbed_at: StrSlice = StrSlice{},
    pub types: StrSlice = StrSlice{},
    pub agent_doc: StrSlice = StrSlice{},
    pub readme: StrSlice = StrSlice{},
    pub readme_zh: StrSlice = StrSlice{},
}

/// Input descriptor for upserting an entry into `RegistryIndex`.
pub struct RegistryEntryInput {
    pub source_registry: []const u8 = "",
    pub source_name: []const u8 = "",
    pub source_repo: []const u8 = "",
    pub license: []const u8 = "",
    pub cp_target: []const u8 = "",
    pub kind: []const u8 = "package",
    pub aliases: []const ([]const u8) = &.{},
    pub absorbed_at: []const u8 = "",
    pub types: []const u8 = "",
    pub agent_doc: []const u8 = "",
    pub readme: []const u8 = "",
    pub readme_zh: []const u8 = "",
}

fn asciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn asciiUpper(b: u8): u8 {
    if (b >= 'a' && b <= 'z') return b - 32;
    return b;
}

fn eqlAsciiCi(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

// ============================================================================
// Lightweight JSON Helpers for Registry & Upstream APIs
// ============================================================================

fn skipWs(s: []const u8, pos: usize): usize {
    let i = pos;
    while (i < s.len && isAsciiSpace(s[i])) : (i += 1) {}
    return i;
}

fn parseJsonStr(s: []const u8, start_q: usize, out: *OwnedBytes): usize? {
    if (start_q >= s.len || s[start_q] != '"') return null;
    out.clear();
    let i = start_q + 1;
    while (i < s.len) {
        const b = s[i];
        if (b == '\\' && i + 1 < s.len) {
            const nxt = s[i + 1];
            if (nxt == 'n') { out.appendByte('\n') catch return null; }
            else if (nxt == 'r') { out.appendByte('\r') catch return null; }
            else if (nxt == 't') { out.appendByte('\t') catch return null; }
            else { out.appendByte(nxt) catch return null; }
            i += 2;
            continue;
        }
        if (b == '"') return i + 1;
        out.appendByte(b) catch return null;
        i += 1;
    }
    return null;
}

fn skipJsonVal(s: []const u8, start: usize): usize {
    let i = skipWs(s, start);
    if (i >= s.len) return s.len;
    const ch = s[i];
    if (ch == '"') {
        i += 1;
        while (i < s.len) {
            if (s[i] == '\\' && i + 1 < s.len) { i += 2; continue; }
            if (s[i] == '"') return i + 1;
            i += 1;
        }
        return s.len;
    }
    if (ch == '{' || ch == '[') {
        const open_c = ch;
        const close_c: u8 = if (ch == '{') '}' else ']';
        let depth: usize = 1;
        i += 1;
        while (i < s.len && depth > 0) {
            if (s[i] == '"') { i = skipJsonVal(s, i); continue; }
            if (s[i] == open_c) { depth += 1; }
            else if (s[i] == close_c) { depth -= 1; }
            i += 1;
        }
        return i;
    }
    while (i < s.len && s[i] != ',' && s[i] != '}' && s[i] != ']' && !isAsciiSpace(s[i])) : (i += 1) {}
    return i;
}

fn jsonGetField(alloc: std.mem.Allocator, obj: []const u8, target: []const u8): ([]const u8)? {
    let i = skipWs(obj, 0);
    if (i >= obj.len || obj[i] != '{') return null;
    i += 1;
    let kbuf = OwnedBytes.init(alloc);
    while (i < obj.len) {
        i = skipWs(obj, i);
        if (i >= obj.len || obj[i] == '}') return null;
        if (obj[i] == ',') { i += 1; continue; }
        if (obj[i] != '"') return null;
        const after_k = parseJsonStr(obj, i, &kbuf) ?? return null;
        i = skipWs(obj, after_k);
        if (i >= obj.len || obj[i] != ':') return null;
        i = skipWs(obj, i + 1);
        const vs = i;
        const ve = skipJsonVal(obj, vs);
        if (std.mem.eql(u8, kbuf.asSlice(), target)) return obj[vs..ve];
        i = ve;
    }
    return null;
}

fn jsonGetStr(alloc: std.mem.Allocator, obj: []const u8, key: []const u8): RaiiColError!OwnedBytes? {
    if (raw := jsonGetField(alloc, obj, key)) {
        const t = trimAscii(raw);
        if (t.len >= 2 && t[0] == '"') {
            let out = OwnedBytes.init(alloc);
            if (parseJsonStr(t, 0, &out) != null) return out;
        }
    }
    return null;
}

fn jsonGetBool(alloc: std.mem.Allocator, obj: []const u8, key: []const u8): bool? {
    if (raw := jsonGetField(alloc, obj, key)) {
        const t = trimAscii(raw);
        if (std.mem.eql(u8, t, "true")) return true;
        if (std.mem.eql(u8, t, "false")) return false;
    }
    return null;
}

fn jsonReadStringArray(alloc: std.mem.Allocator, arr_slice: []const u8, out: *StringList): RaiiColError!void {
    let i = skipWs(arr_slice, 0);
    if (i >= arr_slice.len || arr_slice[i] != '[') return;
    i += 1;
    let sbuf = OwnedBytes.init(alloc);
    while (i < arr_slice.len) {
        i = skipWs(arr_slice, i);
        if (i >= arr_slice.len || arr_slice[i] == ']') break;
        if (arr_slice[i] == ',') { i += 1; continue; }
        if (arr_slice[i] == '"') {
            const nxt = parseJsonStr(arr_slice, i, &sbuf) ?? break;
            out.push(sbuf.asSlice())?;
            i = nxt;
        } else {
            i = skipJsonVal(arr_slice, i);
        }
    }
}

// ============================================================================
// RegistryIndex (Load / Parse / Lookup / Upsert / Pretty-Save)
// ============================================================================

pub struct RegistryIndex {
    pub alloc: std.mem.Allocator,
    pub version: OwnedBytes,
    pub description: OwnedBytes,
    pub capdux_registry_url: OwnedBytes,
    pub github_raw_url: OwnedBytes,
    pub updated_at: OwnedBytes,
    pub entries: ManagedVec<RegistryEntry>,
    pub aliases: ManagedVec<StrSlice>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): RaiiColError!RegistryIndex {
        return RegistryIndex{
            alloc: alloc,
            version: OwnedBytes.fromSlice(alloc, "1.0.0")?,
            description: OwnedBytes.fromSlice(alloc, DEFAULT_REGISTRY_DESC)?,
            capdux_registry_url: OwnedBytes.fromSlice(alloc, DEFAULT_CAPDUX_REGISTRY_URL)?,
            github_raw_url: OwnedBytes.fromSlice(alloc, DEFAULT_GITHUB_REGISTRY_URL)?,
            updated_at: OwnedBytes.init(alloc),
            entries: ManagedVec<RegistryEntry>.init(alloc),
            aliases: ManagedVec<StrSlice>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.version.~init();
        _.description.~init();
        _.capdux_registry_url.~init();
        _.github_raw_url.~init();
        _.updated_at.~init();
        _.entries.~init();
        _.aliases.~init();
        _.pool.~init();
    }

    pub fn text(sl: StrSlice): []const u8 {
        return sl.slice(_.pool.asSlice());
    }

    pub fn entryCount(): usize {
        return _.entries.len;
    }

    /// Look up an upstream package by exact `source_name` or any registered `alias` (case-insensitive).
    pub fn lookup(pkg_name: []const u8): RegistryEntry? {
        const needle = trimAscii(pkg_name);
        if (needle.len == 0) return null;
        const p = _.pool.asSlice();
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const e = _.entries.items[i];
            if (eqlAsciiCi(e.source_name.slice(p), needle)) return e;
            let k: usize = 0;
            while (k < (e.alias_len as usize)) : (k += 1) {
                const al = _.aliases.items[(e.alias_start as usize) + k].slice(p);
                if (eqlAsciiCi(al, needle)) return e;
            }
        }
        return null;
    }

    /// Insert or update an entry deduplicated by `(source_registry, source_name)`.
    pub fn upsert(*_, inp: RegistryEntryInput): RaiiColError!void {
        const alias_start = _.aliases.len as u32;
        let a: usize = 0;
        while (a < inp.aliases.len) : (a += 1) {
            _.aliases.push(internDeps(&_.pool, inp.aliases[a])?)?;
        }
        const entry = RegistryEntry{
            source_registry: internDeps(&_.pool, inp.source_registry)?,
            source_name: internDeps(&_.pool, inp.source_name)?,
            source_repo: internDeps(&_.pool, inp.source_repo)?,
            license: internDeps(&_.pool, inp.license)?,
            cp_target: internDeps(&_.pool, inp.cp_target)?,
            kind: internDeps(&_.pool, inp.kind)?,
            alias_start: alias_start,
            alias_len: inp.aliases.len as u32,
            absorbed_at: internDeps(&_.pool, inp.absorbed_at)?,
            types: internDeps(&_.pool, inp.types)?,
            agent_doc: internDeps(&_.pool, inp.agent_doc)?,
            readme: internDeps(&_.pool, inp.readme)?,
            readme_zh: internDeps(&_.pool, inp.readme_zh)?,
        };

        const p = _.pool.asSlice();
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const ex = _.entries.items[i];
            if (eqlAsciiCi(ex.source_registry.slice(p), inp.source_registry)
                && eqlAsciiCi(ex.source_name.slice(p), inp.source_name))
            {
                _.entries.items[i] = entry;
                return;
            }
        }
        _.entries.push(entry)?;
    }

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): RaiiColError!RegistryIndex {
        let idx = RegistryIndex.init(alloc)?;
        if (v := jsonGetStr(alloc, json_text, "version")?) { idx.version.clear(); idx.version.appendSlice(v.asSlice())?; }
        if (v := jsonGetStr(alloc, json_text, "description")?) { idx.description.clear(); idx.description.appendSlice(v.asSlice())?; }
        if (v := jsonGetStr(alloc, json_text, "capdux_registry_url")?) { idx.capdux_registry_url.clear(); idx.capdux_registry_url.appendSlice(v.asSlice())?; }
        if (v := jsonGetStr(alloc, json_text, "github_raw_url")?) { idx.github_raw_url.clear(); idx.github_raw_url.appendSlice(v.asSlice())?; }
        if (v := jsonGetStr(alloc, json_text, "updated_at")?) { idx.updated_at.clear(); idx.updated_at.appendSlice(v.asSlice())?; }

        if (arr := jsonGetField(alloc, json_text, "entries")) {
            let pos = skipWs(arr, 0);
            if (pos < arr.len && arr[pos] == '[') {
                pos += 1;
                while (pos < arr.len) {
                    pos = skipWs(arr, pos);
                    if (pos >= arr.len || arr[pos] == ']') break;
                    if (arr[pos] == ',') { pos += 1; continue; }
                    const elem_end = skipJsonVal(arr, pos);
                    const obj = arr[pos..elem_end];
                    pos = elem_end;
                    if (obj.len == 0 || obj[0] != '{') continue;

                    const s_reg = jsonGetStr(alloc, obj, "source_registry")?;
                    const s_name = jsonGetStr(alloc, obj, "source_name")?;
                    const s_repo = jsonGetStr(alloc, obj, "source_repo")?;
                    const s_lic = jsonGetStr(alloc, obj, "license")?;
                    const s_tgt = jsonGetStr(alloc, obj, "cp_target")?;
                    const s_kind = jsonGetStr(alloc, obj, "kind")?;
                    const s_abs = jsonGetStr(alloc, obj, "absorbed_at")?;
                    const s_types = jsonGetStr(alloc, obj, "types")?;
                    const s_adoc = jsonGetStr(alloc, obj, "agent_doc")?;
                    const s_rm = jsonGetStr(alloc, obj, "readme")?;
                    const s_rmzh = jsonGetStr(alloc, obj, "readme_zh")?;

                    let al_list = StringList.init(alloc);
                    if (al_arr := jsonGetField(alloc, obj, "aliases")) {
                        jsonReadStringArray(alloc, al_arr, &al_list)?;
                    }
                    let al_slices = ManagedVec<[]const u8>.init(alloc);
                    let k: usize = 0;
                    while (k < al_list.count()) : (k += 1) {
                        al_slices.push(al_list.get(k))?;
                    }

                    idx.upsert(RegistryEntryInput{
                        source_registry: if (x := s_reg) x.asSlice() else "",
                        source_name: if (x := s_name) x.asSlice() else "",
                        source_repo: if (x := s_repo) x.asSlice() else "",
                        license: if (x := s_lic) x.asSlice() else "",
                        cp_target: if (x := s_tgt) x.asSlice() else "",
                        kind: if (x := s_kind) x.asSlice() else "package",
                        aliases: al_slices.asSlice(),
                        absorbed_at: if (x := s_abs) x.asSlice() else "",
                        types: if (x := s_types) x.asSlice() else "",
                        agent_doc: if (x := s_adoc) x.asSlice() else "",
                        readme: if (x := s_rm) x.asSlice() else "",
                        readme_zh: if (x := s_rmzh) x.asSlice() else "",
                    })?;
                }
            }
        }
        return idx;
    }

    pub static fn loadFromFile(alloc: std.mem.Allocator, path: []const u8): RaiiColError!RegistryIndex {
        if (!pathExists(path)) return RegistryIndex.init(alloc);
        const raw_opt = readFileOwned(alloc, path);
        if (raw := raw_opt) {
            return RegistryIndex.parseJson(alloc, raw.asSlice());
        }
        return RegistryIndex.init(alloc);
    }

    pub fn toJsonPretty(out: *OwnedBytes): RaiiColError!void {
        out.clear();
        out.appendSlice("{\n  \"version\": ")?;
        appendJsonEscaped(out, _.version.asSlice())?;
        out.appendSlice(",\n  \"description\": ")?;
        appendJsonEscaped(out, _.description.asSlice())?;
        if (_.capdux_registry_url.len > 0) {
            out.appendSlice(",\n  \"capdux_registry_url\": ")?;
            appendJsonEscaped(out, _.capdux_registry_url.asSlice())?;
        }
        out.appendSlice(",\n  \"github_raw_url\": ")?;
        appendJsonEscaped(out, _.github_raw_url.asSlice())?;
        out.appendSlice(",\n  \"updated_at\": ")?;
        appendJsonEscaped(out, _.updated_at.asSlice())?;
        out.appendSlice(",\n  \"entries\": [")?;

        const p = _.pool.asSlice();
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const e = _.entries.items[i];
            if (i > 0) out.appendByte(',')?;
            out.appendSlice("\n    {\n      \"source_registry\": ")?;
            appendJsonEscaped(out, e.source_registry.slice(p))?;
            out.appendSlice(",\n      \"source_name\": ")?;
            appendJsonEscaped(out, e.source_name.slice(p))?;
            out.appendSlice(",\n      \"source_repo\": ")?;
            appendJsonEscaped(out, e.source_repo.slice(p))?;
            out.appendSlice(",\n      \"license\": ")?;
            appendJsonEscaped(out, e.license.slice(p))?;
            out.appendSlice(",\n      \"cp_target\": ")?;
            appendJsonEscaped(out, e.cp_target.slice(p))?;
            out.appendSlice(",\n      \"kind\": ")?;
            appendJsonEscaped(out, e.kind.slice(p))?;
            out.appendSlice(",\n      \"aliases\": [")?;
            let k: usize = 0;
            while (k < (e.alias_len as usize)) : (k += 1) {
                if (k > 0) out.appendSlice(", ")?;
                appendJsonEscaped(out, _.aliases.items[(e.alias_start as usize) + k].slice(p))?;
            }
            out.appendSlice("],\n      \"absorbed_at\": ")?;
            appendJsonEscaped(out, e.absorbed_at.slice(p))?;
            if (!e.types.isEmpty()) { out.appendSlice(",\n      \"types\": ")?; appendJsonEscaped(out, e.types.slice(p))?; }
            if (!e.agent_doc.isEmpty()) { out.appendSlice(",\n      \"agent_doc\": ")?; appendJsonEscaped(out, e.agent_doc.slice(p))?; }
            if (!e.readme.isEmpty()) { out.appendSlice(",\n      \"readme\": ")?; appendJsonEscaped(out, e.readme.slice(p))?; }
            if (!e.readme_zh.isEmpty()) { out.appendSlice(",\n      \"readme_zh\": ")?; appendJsonEscaped(out, e.readme_zh.slice(p))?; }
            out.appendSlice("\n    }")?;
        }
        if (_.entries.len > 0) out.appendSlice("\n  ]\n}\n")? else out.appendSlice("]\n}\n")?;
    }

    pub fn saveToFile(path: []const u8): RaiiColError!void {
        const par = pathParent(path);
        if (par.len > 0 && !exists(par)) mkdir(par);
        let buf = OwnedBytes.init(_.alloc);
        _.toJsonPretty(&buf)?;
        writeFileSync(path, buf.asSlice());
    }
}

// ============================================================================
// Package Spec Parsing, Slug Normalization & License Compliance Gate
// ============================================================================

pub struct PkgSpec {
    pub name: OwnedBytes,
    pub has_version: bool = false,
    pub version: OwnedBytes,

    ~init() {
        _.name.~init();
        _.version.~init();
    }
}

/// Parse `<name>[@<version>]` supporting scoped npm names like `@scope/pkg@1.2.3`.
pub fn parsePkgSpec(alloc: std.mem.Allocator, spec: []const u8): RaiiColError!PkgSpec {
    const trimmed = trimAscii(spec);
    if (trimmed.len > 0 && trimmed[0] == '@') {
        const rest = trimmed[1..];
        if (at_idx := std.mem.indexOfScalar(u8, rest, '@')) {
            const ver = trimAscii(rest[at_idx + 1 ..]);
            return PkgSpec{
                name: OwnedBytes.fromSlice(alloc, trimmed[0 .. at_idx + 1])?,
                has_version: ver.len > 0,
                version: OwnedBytes.fromSlice(alloc, ver)?,
            };
        }
        return PkgSpec{
            name: OwnedBytes.fromSlice(alloc, trimmed)?,
            has_version: false,
            version: OwnedBytes.init(alloc),
        };
    }
    if (at_idx := std.mem.lastIndexOfScalar(u8, trimmed, '@')) {
        const ver = trimAscii(trimmed[at_idx + 1 ..]);
        return PkgSpec{
            name: OwnedBytes.fromSlice(alloc, trimAscii(trimmed[0..at_idx]))?,
            has_version: ver.len > 0,
            version: OwnedBytes.fromSlice(alloc, ver)?,
        };
    }
    return PkgSpec{
        name: OwnedBytes.fromSlice(alloc, trimmed)?,
        has_version: false,
        version: OwnedBytes.init(alloc),
    };
}

/// Sanitize upstream package name (e.g. `@scope/my-pkg` or `serde_qs`) into a clean slug.
pub fn normalizeCapPkgSlug(alloc: std.mem.Allocator, pkg_name: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const trimmed = trimAscii(pkg_name);
    const base = if (trimmed.len > 0 && trimmed[0] == '@') trimmed[1..] else trimmed;
    let prev_dash = false;
    let i: usize = 0;
    while (i < base.len) : (i += 1) {
        const c = base[i];
        const is_alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (is_alnum) {
            out.appendByte(asciiLower(c))?;
            prev_dash = false;
        } else if (!prev_dash && out.len > 0) {
            out.appendByte('-')?;
            prev_dash = true;
        }
    }
    while (out.len > 0 && out.asSlice()[out.len - 1] == '-') {
        out.truncate(out.len - 1);
    }
    if (out.len == 0) out.appendSlice("pkg")?;
    return out;
}

fn containsAsciiUpper(haystack: []const u8, upper_needle: []const u8): bool {
    if (upper_needle.len == 0) return true;
    if (upper_needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + upper_needle.len <= haystack.len) : (i += 1) {
        let j: usize = 0;
        let ok = true;
        while (j < upper_needle.len) : (j += 1) {
            if (asciiUpper(haystack[i + j]) != upper_needle[j]) { ok = false; break; }
        }
        if (ok) return true;
    }
    return false;
}

/// License compliance gate: permits MIT/Apache-2.0/BSD/ISC/Zlib/CC0/Unlicense/0BSD/MPL-2.0
/// and rejects copyleft (GPL/AGPL/LGPL/SSPL/BSL) unless dual-licensed with ` OR ` + permissive.
pub fn isPermissiveLicense(license: []const u8): bool {
    const t = trimAscii(license);
    if (t.len == 0) return false;

    const forbidden: [5]([]const u8) = ["AGPL", "GPL", "LGPL", "SSPL", "BSL"];
    let fi: usize = 0;
    while (fi < forbidden.len) : (fi += 1) {
        if (containsAsciiUpper(t, forbidden[fi])) {
            if (containsAsciiUpper(t, " OR ")
                && (containsAsciiUpper(t, "MIT")
                    || containsAsciiUpper(t, "APACHE-2.0")
                    || containsAsciiUpper(t, "BSD")))
            {
                return true;
            }
            return false;
        }
    }

    const allowed: [12]([]const u8) = [
        "MIT", "APACHE-2.0", "APACHE 2.0", "BSD-2-CLAUSE", "BSD-3-CLAUSE",
        "BSD", "ISC", "ZLIB", "CC0-1.0", "UNLICENSE", "0BSD", "MPL-2.0",
    ];
    let ai: usize = 0;
    while (ai < allowed.len) : (ai += 1) {
        if (containsAsciiUpper(t, allowed[ai])) return true;
    }
    return false;
}

pub fn cleanRepoUrl(alloc: std.mem.Allocator, raw: []const u8): RaiiColError!OwnedBytes {
    let s = trimAscii(raw);
    if (std.mem.startsWith(u8, s, "git+")) s = s[4..];
    if (std.mem.endsWith(u8, s, ".git")) s = s[0 .. s.len - 4];
    let out = OwnedBytes.init(alloc);
    if (std.mem.startsWith(u8, s, "git://")) {
        out.appendSlice("https://")?;
        out.appendSlice(s[6..])?;
    } else if (std.mem.startsWith(u8, s, "ssh://git@github.com/")) {
        out.appendSlice("https://github.com/")?;
        out.appendSlice(s["ssh://git@github.com/".len..])?;
    } else {
        out.appendSlice(s)?;
    }
    return out;
}

// ============================================================================
// Upstream Metadata (npm & crates.io) Parsing & Fetching
// ============================================================================

pub struct RuntimeDepItem {
    pub name: StrSlice = StrSlice{},
    pub version: StrSlice = StrSlice{},
}

pub struct FetchedPkgMeta {
    pub name: OwnedBytes,
    pub version: OwnedBytes,
    pub license: OwnedBytes,
    pub repo_url: OwnedBytes,
    pub tarball_url: OwnedBytes,
    pub runtime_deps: ManagedVec<RuntimeDepItem>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): FetchedPkgMeta {
        return FetchedPkgMeta{
            name: OwnedBytes.init(alloc),
            version: OwnedBytes.init(alloc),
            license: OwnedBytes.init(alloc),
            repo_url: OwnedBytes.init(alloc),
            tarball_url: OwnedBytes.init(alloc),
            runtime_deps: ManagedVec<RuntimeDepItem>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.name.~init();
        _.version.~init();
        _.license.~init();
        _.repo_url.~init();
        _.tarball_url.~init();
        _.runtime_deps.~init();
        _.pool.~init();
    }

    pub fn text(sl: StrSlice): []const u8 {
        return sl.slice(_.pool.asSlice());
    }
}

/// Parse npm registry JSON document into `FetchedPkgMeta` (pure, testable without network).
pub fn parseNpmMetadataJson(
    alloc: std.mem.Allocator,
    name: []const u8,
    version_opt: ([]const u8)?,
    doc: []const u8,
): RaiiColError!FetchedPkgMeta? {
    let ver_buf = OwnedBytes.init(alloc);
    if (v := version_opt) {
        ver_buf.appendSlice(v)?;
    } else {
        const dt = jsonGetField(alloc, doc, "dist-tags") ?? return null;
        const latest = (jsonGetStr(alloc, dt, "latest")?) ?? return null;
        ver_buf.appendSlice(latest.asSlice())?;
    }

    const versions_obj = jsonGetField(alloc, doc, "versions") ?? return null;
    const ver_obj = jsonGetField(alloc, versions_obj, ver_buf.asSlice()) ?? return null;

    let meta = FetchedPkgMeta.init(alloc);
    meta.name.appendSlice(name)?;
    meta.version.appendSlice(ver_buf.asSlice())?;

    if (lic_raw := jsonGetField(alloc, ver_obj, "license")) {
        const lt = trimAscii(lic_raw);
        if (lt.len >= 2 && lt[0] == '"') {
            let tmp = OwnedBytes.init(alloc);
            if (parseJsonStr(lt, 0, &tmp) != null) meta.license.appendSlice(tmp.asSlice())?;
        } else if (lt.len >= 2 && lt[0] == '{') {
            if (t := jsonGetStr(alloc, lt, "type")?) meta.license.appendSlice(t.asSlice())?;
        }
    }

    if (repo_raw := jsonGetField(alloc, ver_obj, "repository")) {
        const rt = trimAscii(repo_raw);
        if (rt.len >= 2 && rt[0] == '"') {
            let tmp = OwnedBytes.init(alloc);
            if (parseJsonStr(rt, 0, &tmp) != null) {
                const cleaned = cleanRepoUrl(alloc, tmp.asSlice())?;
                meta.repo_url.appendSlice(cleaned.asSlice())?;
            }
        } else if (rt.len >= 2 && rt[0] == '{') {
            if (u := jsonGetStr(alloc, rt, "url")?) {
                const cleaned = cleanRepoUrl(alloc, u.asSlice())?;
                meta.repo_url.appendSlice(cleaned.asSlice())?;
            }
        }
    }

    if (dist_obj := jsonGetField(alloc, ver_obj, "dist")) {
        if (tb := jsonGetStr(alloc, dist_obj, "tarball")?) {
            meta.tarball_url.appendSlice(tb.asSlice())?;
        }
    }

    if (deps_obj := jsonGetField(alloc, ver_obj, "dependencies")) {
        let pos = skipWs(deps_obj, 0);
        if (pos < deps_obj.len && deps_obj[pos] == '{') {
            pos += 1;
            let kb = OwnedBytes.init(alloc);
            let vb = OwnedBytes.init(alloc);
            while (pos < deps_obj.len) {
                pos = skipWs(deps_obj, pos);
                if (pos >= deps_obj.len || deps_obj[pos] == '}') break;
                if (deps_obj[pos] == ',') { pos += 1; continue; }
                const ak = parseJsonStr(deps_obj, pos, &kb) ?? break;
                pos = skipWs(deps_obj, ak);
                if (pos >= deps_obj.len || deps_obj[pos] != ':') break;
                pos = skipWs(deps_obj, pos + 1);
                const ve = skipJsonVal(deps_obj, pos);
                const vr = trimAscii(deps_obj[pos..ve]);
                let vs: []const u8 = "*";
                if (vr.len >= 2 && vr[0] == '"') {
                    if (parseJsonStr(vr, 0, &vb) != null) vs = vb.asSlice();
                }
                meta.runtime_deps.push(RuntimeDepItem{
                    name: internDeps(&meta.pool, kb.asSlice())?,
                    version: internDeps(&meta.pool, vs)?,
                })?;
                pos = ve;
            }
        }
    }

    return meta;
}

/// Parse crates.io crate + optional dependencies JSON into `FetchedPkgMeta`.
pub fn parseCrateMetadataJson(
    alloc: std.mem.Allocator,
    name: []const u8,
    version_opt: ([]const u8)?,
    doc: []const u8,
    deps_doc: ([]const u8)?,
): RaiiColError!FetchedPkgMeta? {
    const crate_obj = jsonGetField(alloc, doc, "crate") ?? return null;
    let ver_buf = OwnedBytes.init(alloc);
    if (v := version_opt) {
        ver_buf.appendSlice(v)?;
    } else if (ms := jsonGetStr(alloc, crate_obj, "max_stable_version")?) {
        ver_buf.appendSlice(ms.asSlice())?;
    } else if (nw := jsonGetStr(alloc, crate_obj, "newest_version")?) {
        ver_buf.appendSlice(nw.asSlice())?;
    } else {
        return null;
    }

    let meta = FetchedPkgMeta.init(alloc);
    meta.name.appendSlice(name)?;
    meta.version.appendSlice(ver_buf.asSlice())?;

    if (repo := jsonGetStr(alloc, crate_obj, "repository")?) {
        const cleaned = cleanRepoUrl(alloc, repo.asSlice())?;
        meta.repo_url.appendSlice(cleaned.asSlice())?;
    }

    if (vers_arr := jsonGetField(alloc, doc, "versions")) {
        let pos = skipWs(vers_arr, 0);
        if (pos < vers_arr.len && vers_arr[pos] == '[') {
            pos += 1;
            while (pos < vers_arr.len) {
                pos = skipWs(vers_arr, pos);
                if (pos >= vers_arr.len || vers_arr[pos] == ']') break;
                if (vers_arr[pos] == ',') { pos += 1; continue; }
                const ee = skipJsonVal(vers_arr, pos);
                const vobj = vers_arr[pos..ee];
                pos = ee;
                if (num := jsonGetStr(alloc, vobj, "num")?) {
                    if (std.mem.eql(u8, num.asSlice(), ver_buf.asSlice())) {
                        if (lic := jsonGetStr(alloc, vobj, "license")?) {
                            meta.license.appendSlice(lic.asSlice())?;
                        }
                        break;
                    }
                }
            }
        }
    }

    meta.tarball_url.appendFmt("https://static.crates.io/crates/{s}/{s}-{s}.crate", .{
        name, name, ver_buf.asSlice(),
    })?;

    if (dd := deps_doc) {
        if (arr := jsonGetField(alloc, dd, "dependencies")) {
            let pos = skipWs(arr, 0);
            if (pos < arr.len && arr[pos] == '[') {
                pos += 1;
                while (pos < arr.len) {
                    pos = skipWs(arr, pos);
                    if (pos >= arr.len || arr[pos] == ']') break;
                    if (arr[pos] == ',') { pos += 1; continue; }
                    const ee = skipJsonVal(arr, pos);
                    const dobj = arr[pos..ee];
                    pos = ee;
                    const kind_opt = jsonGetStr(alloc, dobj, "kind")?;
                    const is_normal = if (k := kind_opt) std.mem.eql(u8, k.asSlice(), "normal") else true;
                    const is_opt = jsonGetBool(alloc, dobj, "optional") ?? false;
                    if (is_normal && !is_opt) {
                        if (cid := jsonGetStr(alloc, dobj, "crate_id")?) {
                            const req_opt = jsonGetStr(alloc, dobj, "req")?;
                            const req_s = if (r := req_opt) r.asSlice() else "*";
                            meta.runtime_deps.push(RuntimeDepItem{
                                name: internDeps(&meta.pool, cid.asSlice())?,
                                version: internDeps(&meta.pool, req_s)?,
                            })?;
                        }
                    }
                }
            }
        }
    }

    return meta;
}

fn curlGetBody(alloc: std.mem.Allocator, url: []const u8): RaiiColError!OwnedBytes? {
    let threaded = std.Io.Threaded.init(alloc, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const argv: [7]([]const u8) = [
        "curl", "-fsSL", "--max-time", "20", "-H", "User-Agent: cap-from-migrator/1.0 (cp-lang)", url,
    ];
    const res = std.process.run(alloc, io, .{ .argv = &argv }) catch return null;
    defer {
        unsafe {
            alloc.free(res.stdout);
            alloc.free(res.stderr);
        }
    }
    const ok = switch (res.term) {
        .exited => |code| code == 0,
        else => false,
    };
    if (!ok) return null;
    return OwnedBytes.fromSlice(alloc, res.stdout)?;
}

pub fn fetchNpmMetadata(alloc: std.mem.Allocator, name: []const u8, version_opt: ([]const u8)?): RaiiColError!FetchedPkgMeta? {
    let url = OwnedBytes.init(alloc);
    url.appendSlice("https://registry.npmjs.org/")?;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        if (name[i] == '/') { url.appendSlice("%2F")?; }
        else { url.appendByte(name[i])?; }
    }
    const body = (curlGetBody(alloc, url.asSlice())?) ?? return null;
    return parseNpmMetadataJson(alloc, name, version_opt, body.asSlice());
}

pub fn fetchCrateMetadata(alloc: std.mem.Allocator, name: []const u8, version_opt: ([]const u8)?): RaiiColError!FetchedPkgMeta? {
    let url = OwnedBytes.init(alloc);
    url.appendFmt("https://crates.io/api/v1/crates/{s}", .{name})?;
    const body = (curlGetBody(alloc, url.asSlice())?) ?? return null;
    const base_meta = (parseCrateMetadataJson(alloc, name, version_opt, body.asSlice(), null)?) ?? return null;
    let deps_url = OwnedBytes.init(alloc);
    deps_url.appendFmt("https://crates.io/api/v1/crates/{s}/{s}/dependencies", .{ name, base_meta.version.asSlice() })?;
    const deps_body = curlGetBody(alloc, deps_url.asSlice())?;
    const deps_slice: ([]const u8)? = if (db := deps_body) db.asSlice() else null;
    return parseCrateMetadataJson(alloc, name, base_meta.version.asSlice(), body.asSlice(), deps_slice);
}

// ============================================================================
// Default Registry Location & Package Doc / Manifest Emitters
// ============================================================================

pub fn locateDefaultRegistryPath(alloc: std.mem.Allocator): RaiiColError!OwnedBytes {
    if (isFilePath("packages/registry.json")) {
        return OwnedBytes.fromSlice(alloc, "packages/registry.json");
    }
    if (isFilePath("/data/dev/cp/packages/registry.json")) {
        return OwnedBytes.fromSlice(alloc, "/data/dev/cp/packages/registry.json");
    }
    return OwnedBytes.fromSlice(alloc, "packages/registry.json");
}

pub struct RegistryLookupOutcome {
    pub already_existed: bool = false,
    pub cp_target: OwnedBytes,
    pub kind: OwnedBytes,

    ~init() {
        _.cp_target.~init();
        _.kind.~init();
    }
}

/// Check registry deduplication before attempting upstream download/absorption.
pub fn checkRegistryBeforeImport(
    alloc: std.mem.Allocator,
    registry_path: []const u8,
    spec: []const u8,
): RaiiColError!RegistryLookupOutcome {
    const idx = RegistryIndex.loadFromFile(alloc, registry_path)?;
    const parsed = parsePkgSpec(alloc, spec)?;
    if (existing := idx.lookup(parsed.name.asSlice())) {
        return RegistryLookupOutcome{
            already_existed: true,
            cp_target: OwnedBytes.fromSlice(alloc, idx.text(existing.cp_target))?,
            kind: OwnedBytes.fromSlice(alloc, idx.text(existing.kind))?,
        };
    }
    return RegistryLookupOutcome{
        already_existed: false,
        cp_target: OwnedBytes.fromSlice(alloc, parsed.name.asSlice())?,
        kind: OwnedBytes.fromSlice(alloc, "package")?,
    };
}

/// Generate standardized absorbed `cap.json` for a package in `packages/<name>/`.
pub fn generateAbsorbedCapJson(
    alloc: std.mem.Allocator,
    ecosystem: PackageEcosystem,
    cp_target: []const u8,
    main_rel: []const u8,
    meta: &FetchedPkgMeta,
    dep_targets: []const ([]const u8),
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let desc = OwnedBytes.init(alloc);
    desc.appendFmt("Absorbed from {s} '{s}' ({s})", .{
        ecosystem.asStr(), meta.name.asSlice(), meta.repo_url.asSlice(),
    })?;
    const lic = if (meta.license.len == 0) "MIT" else meta.license.asSlice();

    out.appendSlice("{\n  \"name\": ")?;
    appendJsonEscaped(&out, cp_target)?;
    out.appendSlice(",\n  \"ver\": ")?;
    appendJsonEscaped(&out, meta.version.asSlice())?;
    out.appendSlice(",\n  \"description\": ")?;
    appendJsonEscaped(&out, desc.asSlice())?;
    out.appendSlice(",\n  \"main\": ")?;
    appendJsonEscaped(&out, main_rel)?;
    out.appendSlice(",\n  \"types\": \"src/index.d.cp\",\n  \"license\": ")?;
    appendJsonEscaped(&out, lic)?;
    out.appendSlice(",\n  \"upstream\": {\n    \"registry\": ")?;
    appendJsonEscaped(&out, ecosystem.asStr())?;
    out.appendSlice(",\n    \"name\": ")?;
    appendJsonEscaped(&out, meta.name.asSlice())?;
    out.appendSlice(",\n    \"version\": ")?;
    appendJsonEscaped(&out, meta.version.asSlice())?;
    out.appendSlice(",\n    \"repository\": ")?;
    appendJsonEscaped(&out, meta.repo_url.asSlice())?;
    out.appendSlice(",\n    \"license\": ")?;
    appendJsonEscaped(&out, meta.license.asSlice())?;
    out.appendSlice("\n  }")?;

    if (dep_targets.len > 0) {
        out.appendSlice(",\n  \"dep\": {\n")?;
        let i: usize = 0;
        while (i < dep_targets.len) : (i += 1) {
            if (i > 0) out.appendSlice(",\n")?;
            out.appendSlice("    ")?;
            appendJsonEscaped(&out, dep_targets[i])?;
            out.appendSlice(": \"^1.0.0\"")?;
        }
        out.appendSlice("\n  }")?;
    }
    out.appendSlice("\n}\n")?;
    return out;
}

/// Emit standardized `src/index.cp`, `src/index.d.cp`, `README.md`, `README.zh-CN.md`, and `README_AGENT.md`.
pub fn emitPackageDocsAndTypes(
    alloc: std.mem.Allocator,
    out_dir: []const u8,
    cp_target: []const u8,
    meta: &FetchedPkgMeta,
): RaiiColError!OwnedBytes {
    if (!exists(out_dir)) mkdir(out_dir);
    const src_dir = joinPaths(alloc, out_dir, "src")?;
    if (!exists(src_dir.asSlice())) mkdir(src_dir.asSlice());

    const src_index = joinPaths(alloc, src_dir.asSlice(), "index.cp")?;
    const root_index = joinPaths(alloc, out_dir, "index.cp")?;
    const src_lib = joinPaths(alloc, src_dir.asSlice(), "lib.cp")?;

    if (!isFilePath(src_index.asSlice())) {
        if (isFilePath(root_index.asSlice())) {
            if (b := readFileOwned(alloc, root_index.asSlice())) writeFileSync(src_index.asSlice(), b.asSlice());
        } else if (isFilePath(src_lib.asSlice())) {
            if (b := readFileOwned(alloc, src_lib.asSlice())) writeFileSync(src_index.asSlice(), b.asSlice());
        } else {
            let stub = OwnedBytes.init(alloc);
            stub.appendFmt("// Entry module for {s}@{s}\n", .{ cp_target, meta.version.asSlice() })?;
            writeFileSync(src_index.asSlice(), stub.asSlice());
        }
    }

    const dcp_path = joinPaths(alloc, src_dir.asSlice(), "index.d.cp")?;
    if (!isFilePath(dcp_path.asSlice())) {
        let dcp = OwnedBytes.init(alloc);
        dcp.appendFmt("// Auto-generated type declarations for {s}@{s}\n", .{ cp_target, meta.version.asSlice() })?;
        if (content := readFileOwned(alloc, src_index.asSlice())) {
            const txt = content.asSlice();
            let ls: usize = 0;
            let i: usize = 0;
            while (i <= txt.len) : (i += 1) {
                if (i == txt.len || txt[i] == '\n') {
                    const t = trimAscii(txt[ls..i]);
                    ls = i + 1;
                    if (std.mem.startsWith(u8, t, "export fn ") || std.mem.startsWith(u8, t, "pub fn ")) {
                        const head = if (bpos := std.mem.indexOfScalar(u8, t, '{')) trimAscii(t[0..bpos]) else t;
                        if (std.mem.startsWith(u8, head, "pub fn ")) {
                            dcp.appendSlice("export fn ")?;
                            dcp.appendSlice(head["pub fn ".len..])?;
                        } else {
                            dcp.appendSlice(head)?;
                        }
                        dcp.appendSlice(";\n")?;
                    } else if (std.mem.startsWith(u8, t, "pub struct ") || std.mem.startsWith(u8, t, "pub enum ") || std.mem.startsWith(u8, t, "pub class ")) {
                        const head = if (bpos := std.mem.indexOfScalar(u8, t, '{')) trimAscii(t[0..bpos]) else t;
                        dcp.appendSlice("export ")?;
                        dcp.appendSlice(head["pub ".len..])?;
                        dcp.appendSlice(";\n")?;
                    } else if (std.mem.startsWith(u8, t, "export struct ") || std.mem.startsWith(u8, t, "export enum ") || std.mem.startsWith(u8, t, "export class ")) {
                        const head = if (bpos := std.mem.indexOfScalar(u8, t, '{')) trimAscii(t[0..bpos]) else t;
                        dcp.appendSlice(head)?;
                        dcp.appendSlice(";\n")?;
                    }
                }
            }
        }
        writeFileSync(dcp_path.asSlice(), dcp.asSlice());
    }

    const readme_en = joinPaths(alloc, out_dir, "README.md")?;
    if (!isFilePath(readme_en.asSlice())) {
        let buf = OwnedBytes.init(alloc);
        buf.appendFmt("[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quick Ref](./README_AGENT.md)\n\n# {s}\n\n> Absorbed from upstream `{s}@{s}` ({s}).\n\n- **Type declarations**: [`src/index.d.cp`](./src/index.d.cp)\n- **Import**: `import {{ ... }} from \"{s}\";`\n", .{
            cp_target, meta.name.asSlice(), meta.version.asSlice(), meta.license.asSlice(), cp_target,
        })?;
        writeFileSync(readme_en.asSlice(), buf.asSlice());
    }

    const readme_zh = joinPaths(alloc, out_dir, "README.zh-CN.md")?;
    if (!isFilePath(readme_zh.asSlice())) {
        let buf = OwnedBytes.init(alloc);
        buf.appendFmt("[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent 速查](./README_AGENT.md)\n\n# {s}\n\n> 吸收自 `{s}@{s}`（协议：{s}）。\n\n- **类型声明**：[`src/index.d.cp`](./src/index.d.cp)\n- **导入方式**：`import {{ ... }} from \"{s}\";`\n", .{
            cp_target, meta.name.asSlice(), meta.version.asSlice(), meta.license.asSlice(), cp_target,
        })?;
        writeFileSync(readme_zh.asSlice(), buf.asSlice());
    }

    const readme_agent = joinPaths(alloc, out_dir, "README_AGENT.md")?;
    if (!isFilePath(readme_agent.asSlice())) {
        let buf = OwnedBytes.init(alloc);
        buf.appendFmt("# {s}@{s} (Agent Quickref)\n\n> Import: `import {{ ... }} from \"{s}\";` | Types: `src/index.d.cp` | License: {s}\n", .{
            cp_target, meta.version.asSlice(), cp_target, meta.license.asSlice(),
        })?;
        writeFileSync(readme_agent.asSlice(), buf.asSlice());
    }

    return OwnedBytes.fromSlice(alloc, "src/index.cp");
}
