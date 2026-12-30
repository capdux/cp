// cpc_cp/src/migrate/deps_resolve.cp
// 1:1 lossless port of cpc/src/migrate/deps.rs (Part 2: Tier 1/2 Builtin & Official
// Package Mapping Table, Local Dep Source Locator, Import Path Rewriter,
// `cap.json` Synthesizer, and 6-Section Chinese `migrate.md` Report Generator).
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { StrSlice, appendJsonEscaped } from "../diagnostic.cp";
import {
    StringList,
    isDirPath, isFilePath, pathParent, joinPaths
} from "../resolver.cp";
import {
    SourceLang, DepTierKind, DepTier, ResolvedTier,
    DepMapping, FileReport, ProjectMigrateSummary,
    internDeps, trimAscii
} from "./deps.cp";

// ============================================================================
// 3. Tier 1 (`cap:*` stdlib) & Tier 2 (`@cap/*` official) Mapping Tables
// ============================================================================

fn replaceCharOwned(alloc: std.mem.Allocator, s: []const u8, old_c: u8, new_c: u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out.appendByte(if (s[i] == old_c) new_c else s[i])?;
    }
    return out;
}

fn eqlAny(s: []const u8, a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, s, a) || std.mem.eql(u8, s, b);
}

fn resolveTier1TsJs(alloc: std.mem.Allocator, name: []const u8): RaiiColError!ResolvedTier? {
    if (std.mem.eql(u8, name, "cookie")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:web", "CP 内置 Cookie 解析与序列化（cap:web）")?;
    }
    if (std.mem.eql(u8, name, "memoirist") || std.mem.eql(u8, name, "find-my-way") || std.mem.eql(u8, name, "rou3")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:web", "CP 内置 Radix Tree 高性能路由器（cap:web）")?;
    }
    if (eqlAny(name, "fast-decode-uri-component", "qs")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:web", "CP 内置 URI 解码与 QueryString 解析（cap:web）")?;
    }
    if (std.mem.eql(u8, name, "exact-mirror") || std.mem.eql(u8, name, "zod")
        || std.mem.eql(u8, name, "valibot") || std.mem.eql(u8, name, "arktype")
        || std.mem.eql(u8, name, "@sinclair/typebox"))
    {
        return ResolvedTier.makeBuiltin(alloc, "cap:web", "CP 内置强类型 Schema 校验与数据镜像（cap:web）")?;
    }
    if (eqlAny(name, "file-type", "mime-types")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:web", "CP 内置 MIME 类型与文件魔数识别（cap:web）")?;
    }
    if (eqlAny(name, "@elysiajs/openapi", "openapi-types")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:web", "CP 内置 OpenAPI 契约与文档生成（cap:web）")?;
    }
    if (eqlAny(name, "better-sqlite3", "bun:sqlite")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:sqlite", "CP 内置原生 SQLite3 绑定（cap:sqlite）")?;
    }
    if (std.mem.eql(u8, name, "jose") || std.mem.eql(u8, name, "jsonwebtoken")
        || std.mem.eql(u8, name, "crypto") || std.mem.eql(u8, name, "node:crypto"))
    {
        return ResolvedTier.makeBuiltin(alloc, "cap:crypto", "CP 内置 BoringSSL 密码学与 JWT 支持（cap:crypto）")?;
    }
    if (std.mem.eql(u8, name, "node:fs") || std.mem.eql(u8, name, "fs")
        || std.mem.eql(u8, name, "node:fs/promises") || std.mem.eql(u8, name, "fs/promises"))
    {
        return ResolvedTier.makeBuiltin(alloc, "cap:fs", "CP 内置文件系统标准库（cap:fs）")?;
    }
    if (eqlAny(name, "node:path", "path")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:path", "CP 内置跨平台路径处理库（cap:path）")?;
    }
    if (eqlAny(name, "node:url", "url")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:url", "CP 内置 WHATWG URL 解析库（cap:url）")?;
    }
    if (std.mem.eql(u8, name, "node:http") || std.mem.eql(u8, name, "http")
        || std.mem.eql(u8, name, "node:https") || std.mem.eql(u8, name, "https"))
    {
        return ResolvedTier.makeBuiltin(alloc, "cap:http", "CP 内置高性能 HTTP 协议栈（cap:http）")?;
    }
    if (eqlAny(name, "node:net", "net")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:net", "CP 内置异步 TCP/UDP 网络库（cap:net）")?;
    }
    if (std.mem.eql(u8, name, "ws")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:ws", "CP 内置 WebSocket 客户端/服务端（cap:ws）")?;
    }
    if (std.mem.eql(u8, name, "uuid")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:time", "CP 内置 UUID/ULID 与时间标准库（cap:time）")?;
    }
    if (std.mem.eql(u8, name, "semver")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:semver", "CP 内置 Semver 语义化版本库（cap:semver）")?;
    }
    if (std.mem.eql(u8, name, "toml")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:toml", "CP 内置 TOML 解析与序列化库（cap:toml）")?;
    }
    if (eqlAny(name, "node:zlib", "zlib")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:zlib", "CP 内置 zlib/gzip 压缩库（cap:zlib）")?;
    }
    if (eqlAny(name, "node:buffer", "buffer")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:bytes", "CP 内置零拷贝字节缓冲（cap:bytes）")?;
    }
    if (std.mem.eql(u8, name, "node:os") || std.mem.eql(u8, name, "os")
        || std.mem.eql(u8, name, "node:process") || std.mem.eql(u8, name, "process"))
    {
        return ResolvedTier.makeBuiltin(alloc, "cap:os", "CP 内置操作系统与环境变量标准库（cap:os）")?;
    }
    if (eqlAny(name, "node:child_process", "child_process")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:process", "CP 内置子进程管理标准库（cap:process）")?;
    }
    if (std.mem.eql(u8, name, "node:test") || std.mem.eql(u8, name, "bun:test")
        || std.mem.eql(u8, name, "vitest") || std.mem.eql(u8, name, "@playwright/test")
        || std.mem.eql(u8, name, "jest") || std.mem.eql(u8, name, "@jest/globals")
        || std.mem.eql(u8, name, "mocha") || std.mem.eql(u8, name, "node:assert")
        || std.mem.eql(u8, name, "node:assert/strict") || std.mem.eql(u8, name, "assert")
        || std.mem.eql(u8, name, "expect") || std.mem.eql(u8, name, "ava")
        || std.mem.eql(u8, name, "uvu"))
    {
        return ResolvedTier.makeBuiltin(alloc, "cap:test", "CP 内置单元测试框架（cap:test）")?;
    }
    return null;
}

fn resolveTier1Rs(alloc: std.mem.Allocator, norm: []const u8): RaiiColError!ResolvedTier? {
    if (std.mem.eql(u8, norm, "matchit") || std.mem.eql(u8, norm, "http")
        || std.mem.eql(u8, norm, "headers") || std.mem.eql(u8, norm, "mime")
        || std.mem.eql(u8, norm, "tower-http") || std.mem.eql(u8, norm, "axum-core")
        || std.mem.eql(u8, norm, "h2") || std.mem.eql(u8, norm, "httparse"))
    {
        return ResolvedTier.makeBuiltin(alloc, "cap:web", "CP 内置 Web 路由、HTTP/1.1/2、头与中间件原语（cap:web）")?;
    }
    if (eqlAny(norm, "cookie", "httpdate")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:http", "CP 内置 HTTP Cookie 与日期头编解码（cap:http）")?;
    }
    if (std.mem.eql(u8, norm, "memchr")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:simd", "CP 内置 16-lane SIMD 字节扫描核（cap:simd）")?;
    }
    if (std.mem.eql(u8, norm, "smallvec")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:collections", "CP 内置零堆内联溢出 SmallVec（cap:collections）")?;
    }
    if (std.mem.eql(u8, norm, "url") || std.mem.eql(u8, norm, "percent-encoding") || std.mem.eql(u8, norm, "form-urlencoded")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:url", "CP 内置 URL 与百分号编解码库（cap:url）")?;
    }
    if (std.mem.eql(u8, norm, "serde-json")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:json", "CP 内置高性能 JSON 编解码库（cap:json）")?;
    }
    if (eqlAny(norm, "regex", "regex-automata")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:regex", "CP 内置正则引擎标准库（cap:regex）")?;
    }
    if (std.mem.eql(u8, norm, "rusqlite")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:sqlite", "CP 内置原生 SQLite3 绑定（cap:sqlite）")?;
    }
    if (std.mem.eql(u8, norm, "chrono") || std.mem.eql(u8, norm, "time") || std.mem.eql(u8, norm, "uuid")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:time", "CP 内置时间日期与 UUID 标准库（cap:time）")?;
    }
    if (std.mem.eql(u8, norm, "sha2") || std.mem.eql(u8, norm, "hmac")
        || std.mem.eql(u8, norm, "aes-gcm") || std.mem.eql(u8, norm, "ed25519-dalek")
        || std.mem.eql(u8, norm, "base64"))
    {
        return ResolvedTier.makeBuiltin(alloc, "cap:crypto", "CP 内置 BoringSSL 密码学与 Base64 库（cap:crypto）")?;
    }
    if (std.mem.eql(u8, norm, "tokio") || std.mem.eql(u8, norm, "futures")
        || std.mem.eql(u8, norm, "futures-util") || std.mem.eql(u8, norm, "pin-project-lite"))
    {
        return ResolvedTier.makeBuiltin(alloc, "cap:async", "CP 内置异步运行时与 Future/Actor 调度（cap:async）")?;
    }
    if (std.mem.eql(u8, norm, "bytes")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:bytes", "CP 内置零拷贝字节切片与缓冲（cap:bytes）")?;
    }
    if (eqlAny(norm, "tracing", "log")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:obs", "CP 内置结构化日志与可观测性标准库（cap:obs）")?;
    }
    if (std.mem.eql(u8, norm, "toml")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:toml", "CP 内置 TOML 解析与序列化库（cap:toml）")?;
    }
    if (std.mem.eql(u8, norm, "csv")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:doc", "CP 内置文档与 CSV 解析库（cap:doc）")?;
    }
    if (std.mem.eql(u8, norm, "flate2")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:zlib", "CP 内置 zlib/gzip 压缩库（cap:zlib）")?;
    }
    if (std.mem.eql(u8, norm, "tar")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:pack", "CP 内置归档与 tar 打包库（cap:pack）")?;
    }
    if (std.mem.eql(u8, norm, "prost")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:compiler", "CP 内置协议与代码生成支持（cap:compiler）")?;
    }
    if (std.mem.eql(u8, norm, "semver")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:semver", "CP 内置 Semver 语义化版本库（cap:semver）")?;
    }
    if (eqlAny(norm, "thiserror", "anyhow")) {
        return ResolvedTier.makeBuiltin(alloc, "cap:core", "CP 原生错误联合 `?T` 与核心错误原语（cap:core）")?;
    }
    return null;
}

fn resolveTier2Official(alloc: std.mem.Allocator, norm: []const u8): RaiiColError!ResolvedTier? {
    if (std.mem.eql(u8, norm, "zstd")) return ResolvedTier.makeOfficial(alloc, "@cap/zstd", "^0.1.0", "官方 Zstandard 原生压缩包")?;
    if (std.mem.eql(u8, norm, "lz4")) return ResolvedTier.makeOfficial(alloc, "@cap/lz4", "^0.1.0", "官方 LZ4 极速压缩包")?;
    if (std.mem.eql(u8, norm, "yyjson")) return ResolvedTier.makeOfficial(alloc, "@cap/yyjson", "^0.1.0", "官方 yyjson 高性能 JSON 引擎")?;
    if (eqlAny(norm, "lmdb", "heed")) return ResolvedTier.makeOfficial(alloc, "@cap/lmdb", "^0.1.0", "官方 LMDB 嵌入式 KV 存储")?;
    if (std.mem.eql(u8, norm, "tree-sitter")) return ResolvedTier.makeOfficial(alloc, "@cap/tree-sitter", "^0.1.0", "官方 Tree-sitter 增量语法解析包")?;
    if (std.mem.eql(u8, norm, "yaml") || eqlAny(norm, "js-yaml", "serde-yaml")) return ResolvedTier.makeOfficial(alloc, "@cap/yaml", "^0.1.0", "官方 YAML 解析与序列化包")?;
    if (std.mem.eql(u8, norm, "duckdb")) return ResolvedTier.makeOfficial(alloc, "@cap/duckdb", "^0.1.0", "官方 DuckDB 嵌入式分析型数据库")?;
    if (std.mem.eql(u8, norm, "pcre2")) return ResolvedTier.makeOfficial(alloc, "@cap/pcre2", "^0.1.0", "官方 PCRE2 完整正则引擎包")?;
    if (std.mem.eql(u8, norm, "onnxruntime") || eqlAny(norm, "onnxruntime-node", "ort")) return ResolvedTier.makeOfficial(alloc, "@cap/onnxruntime", "^0.1.0", "官方 ONNX Runtime AI 推理引擎")?;
    if (std.mem.eql(u8, norm, "opus")) return ResolvedTier.makeOfficial(alloc, "@cap/opus", "^0.1.0", "官方 Opus 音频编解码包")?;
    if (std.mem.eql(u8, norm, "libsodium") || eqlAny(norm, "libsodium-wrappers", "sodiumoxide")) return ResolvedTier.makeOfficial(alloc, "@cap/libsodium", "^0.1.0", "官方 libsodium 现代密码学库")?;
    if (std.mem.eql(u8, norm, "cmark") || eqlAny(norm, "marked", "pulldown-cmark")) return ResolvedTier.makeOfficial(alloc, "@cap/cmark", "^0.1.0", "官方 CommonMark / Markdown 解析器")?;
    if (std.mem.eql(u8, norm, "sdl3")) return ResolvedTier.makeOfficial(alloc, "@cap/sdl3", "^0.1.0", "官方 SDL3 多媒体与窗口系统包")?;
    if (std.mem.eql(u8, norm, "freetype")) return ResolvedTier.makeOfficial(alloc, "@cap/freetype", "^0.1.0", "官方 FreeType 字体光栅化包")?;
    if (std.mem.eql(u8, norm, "harfbuzz")) return ResolvedTier.makeOfficial(alloc, "@cap/harfbuzz", "^0.1.0", "官方 HarfBuzz 文本塑形引擎")?;
    if (std.mem.eql(u8, norm, "opencv")) return ResolvedTier.makeOfficial(alloc, "@cap/opencv", "^0.1.0", "官方 OpenCV 计算机视觉包")?;
    if (std.mem.eql(u8, norm, "expat")) return ResolvedTier.makeOfficial(alloc, "@cap/expat", "^0.1.0", "官方 Expat 流式 XML 解析包")?;
    if (std.mem.eql(u8, norm, "mbedtls")) return ResolvedTier.makeOfficial(alloc, "@cap/mbedtls", "^0.1.0", "官方 mbedTLS 嵌入式 TLS 库")?;
    if (eqlAny(norm, "snappy", "snap")) return ResolvedTier.makeOfficial(alloc, "@cap/snappy", "^0.1.0", "官方 Snappy 压缩算法包")?;
    if (eqlAny(norm, "xxhash", "xxhash-rust")) return ResolvedTier.makeOfficial(alloc, "@cap/xxhash", "^0.1.0", "官方 xxHash 极速非加密哈希包")?;
    if (eqlAny(norm, "curl", "reqwest")) return ResolvedTier.makeOfficial(alloc, "@cap/curl", "^0.1.0", "官方 libcurl HTTP 客户端包")?;
    if (eqlAny(norm, "hdr-histogram", "hdrhistogram")) return ResolvedTier.makeOfficial(alloc, "@cap/hdr-histogram", "^0.1.0", "官方 HdrHistogram 高精度延迟直方图")?;
    if (eqlAny(norm, "miniz", "miniz-oxide")) return ResolvedTier.makeOfficial(alloc, "@cap/miniz", "^0.1.0", "官方 miniz 轻量压缩库")?;
    return null;
}

/// Query Tier 1 (`cap:*`) or Tier 2 (`@cap/*`) mapping for `orig_name`.
pub fn resolveBuiltinOrOfficial(
    alloc: std.mem.Allocator,
    lang: SourceLang,
    orig_name: []const u8,
): RaiiColError!ResolvedTier? {
    const name = trimAscii(orig_name);
    if (name.len == 0) return null;

    const norm_buf = replaceCharOwned(alloc, name, '_', '-')?;
    const norm = norm_buf.asSlice();

    const t1 = switch (lang) {
        .Ts, .Js => resolveTier1TsJs(alloc, name)?,
        .Rs => resolveTier1Rs(alloc, norm)?,
    };
    if (t1 != null) return t1;

    return resolveTier2Official(alloc, norm);
}

// ============================================================================
// 4. Local Dependency Source Locator (Tier 3 Recursive Conversion)
// ============================================================================

fn locateTsDepSource(alloc: std.mem.Allocator, src_dir: []const u8, dep_name: []const u8): RaiiColError!OwnedBytes? {
    // 1. src_dir/node_modules/<dep>
    const nm_dir = joinPaths(alloc, src_dir, "node_modules")?;
    const direct = joinPaths(alloc, nm_dir.asSlice(), dep_name)?;
    if (isDirPath(direct.asSlice())) return direct;

    // 2. Ancestor node_modules/<dep> (monorepo hoisting)
    let anc = pathParent(src_dir);
    let step: usize = 0;
    while (step < 4 && anc.len > 0) : (step += 1) {
        const a_nm = joinPaths(alloc, anc, "node_modules")?;
        const cand = joinPaths(alloc, a_nm.asSlice(), dep_name)?;
        if (isDirPath(cand.asSlice())) return cand;
        const next = pathParent(anc);
        if (std.mem.eql(u8, next, anc)) break;
        anc = next;
    }

    // 3. src_dir/packages/<dep> or parent/packages/<dep> (full and unscoped short name)
    let short_name = dep_name;
    if (slash := std.mem.indexOfScalar(u8, dep_name, '/')) {
        short_name = dep_name[slash + 1 ..];
    }

    let bases = StringList.init(alloc);
    bases.push(src_dir)?;
    const par = pathParent(src_dir);
    if (par.len > 0) bases.push(par)?;

    let bi: usize = 0;
    while (bi < bases.count()) : (bi += 1) {
        const pkgs = joinPaths(alloc, bases.get(bi), "packages")?;
        const c1 = joinPaths(alloc, pkgs.asSlice(), dep_name)?;
        if (isDirPath(c1.asSlice())) return c1;
        if (!std.mem.eql(u8, short_name, dep_name)) {
            const c2 = joinPaths(alloc, pkgs.asSlice(), short_name)?;
            if (isDirPath(c2.asSlice())) return c2;
        }
    }
    return null;
}

fn hasCargoToml(alloc: std.mem.Allocator, dir: []const u8): RaiiColError!bool {
    const p = joinPaths(alloc, dir, "Cargo.toml")?;
    return isFilePath(p.asSlice());
}

fn locateRsDepSource(alloc: std.mem.Allocator, src_dir: []const u8, dep_name: []const u8): RaiiColError!OwnedBytes? {
    const hyphen = replaceCharOwned(alloc, dep_name, '_', '-')?;
    const under = replaceCharOwned(alloc, dep_name, '-', '_')?;
    let names = StringList.init(alloc);
    * = names.pushUnique(dep_name)?;
    * = names.pushUnique(hyphen.asSlice())?;
    * = names.pushUnique(under.asSlice())?;

    // 1. Sibling workspace crates (../<dep> or ../crates/<dep>)
    const par = pathParent(src_dir);
    if (par.len > 0) {
        let i: usize = 0;
        while (i < names.count()) : (i += 1) {
            const n = names.get(i);
            const sib = joinPaths(alloc, par, n)?;
            if (isDirPath(sib.asSlice()) && !std.mem.eql(u8, sib.asSlice(), src_dir) && hasCargoToml(alloc, sib.asSlice())?) {
                return sib;
            }
            const crates_dir = joinPaths(alloc, par, "crates")?;
            const in_c = joinPaths(alloc, crates_dir.asSlice(), n)?;
            if (isDirPath(in_c.asSlice()) && hasCargoToml(alloc, in_c.asSlice())?) {
                return in_c;
            }
        }
    }

    // 2. vendor/<dep> and crates/<dep> under src_dir & parent
    let bases = StringList.init(alloc);
    bases.push(src_dir)?;
    if (par.len > 0) bases.push(par)?;

    let bi: usize = 0;
    while (bi < bases.count()) : (bi += 1) {
        const base = bases.get(bi);
        let i: usize = 0;
        while (i < names.count()) : (i += 1) {
            const n = names.get(i);
            const v_dir = joinPaths(alloc, base, "vendor")?;
            const v_cand = joinPaths(alloc, v_dir.asSlice(), n)?;
            if (isDirPath(v_cand.asSlice())) return v_cand;

            const c_dir = joinPaths(alloc, base, "crates")?;
            const c_cand = joinPaths(alloc, c_dir.asSlice(), n)?;
            if (isDirPath(c_cand.asSlice()) && hasCargoToml(alloc, c_cand.asSlice())?) return c_cand;
        }
    }

    // 3. $CARGO_HOME/registry/src/*/<dep>-* or ~/.cargo/registry/src/*/<dep>-*
    let cargo_home = OwnedBytes.init(alloc);
    if (ch_cstr := std.c.getenv("CARGO_HOME")) {
        cargo_home.appendSlice(std.mem.span(ch_cstr))?;
    } else if (home_cstr := std.c.getenv("HOME")) {
        const joined = joinPaths(alloc, std.mem.span(home_cstr), ".cargo")?;
        cargo_home.appendSlice(joined.asSlice())?;
    }
    if (cargo_home.len > 0) {
        const reg_dir = joinPaths(alloc, cargo_home.asSlice(), "registry/src")?;
        if (isDirPath(reg_dir.asSlice())) {
            const io = std.Io.Threaded.global_single_threaded.io();
            let dir_opt: std.Io.Dir? = std.Io.Dir.openDir(.cwd(), io, reg_dir.asSlice(), .{ .iterate = true }) catch null;
            if (d := dir_opt) {
                let reg_d = d;
                defer reg_d.close(io);
                let best = OwnedBytes.init(alloc);
                let it = reg_d.iterate();
                while (entry := it.next(io) catch null) {
                    if (entry.kind != .directory) continue;
                    const idx_path = joinPaths(alloc, reg_dir.asSlice(), entry.name)?;
                    let sub_opt: std.Io.Dir? = std.Io.Dir.openDir(.cwd(), io, idx_path.asSlice(), .{ .iterate = true }) catch null;
                    if (sd := sub_opt) {
                        let sub_d = sd;
                        defer sub_d.close(io);
                        let sit = sub_d.iterate();
                        while (ce := sit.next(io) catch null) {
                            if (ce.kind != .directory) continue;
                            let ni: usize = 0;
                            while (ni < names.count()) : (ni += 1) {
                                const nm = names.get(ni);
                                if (ce.name.len > nm.len + 1
                                    && std.mem.startsWith(u8, ce.name, nm)
                                    && ce.name[nm.len] == '-'
                                    && ce.name[nm.len + 1] >= '0'
                                    && ce.name[nm.len + 1] <= '9')
                                {
                                    const full = joinPaths(alloc, idx_path.asSlice(), ce.name)?;
                                    if (best.len == 0 || std.mem.order(u8, full.asSlice(), best.asSlice()) == .gt) {
                                        best.clear();
                                        best.appendSlice(full.asSlice())?;
                                    }
                                    break;
                                }
                            }
                        }
                    }
                }
                if (best.len > 0) return best;
            }
        }
    }

    return null;
}

/// Locate a dependency's local source directory (explicit path first, then language heuristics).
pub fn locateLocalDepSource(
    alloc: std.mem.Allocator,
    lang: SourceLang,
    src_dir: []const u8,
    dep_name: []const u8,
    explicit_path: ([]const u8)?,
): RaiiColError!OwnedBytes? {
    if (ep := explicit_path) {
        let cand = OwnedBytes.init(alloc);
        if (ep.len > 0 && ep[0] == '/') {
            cand.appendSlice(ep)?;
        } else {
            const j = joinPaths(alloc, src_dir, ep)?;
            cand.appendSlice(j.asSlice())?;
        }
        if (isDirPath(cand.asSlice())) return cand;
    }
    return switch (lang) {
        .Ts, .Js => locateTsDepSource(alloc, src_dir, dep_name),
        .Rs => locateRsDepSource(alloc, src_dir, dep_name),
    };
}

// ============================================================================
// 5. Arena-Backed DepMap & Import Path Rewriter
// ============================================================================

pub struct DepMap {
    pub entries: ManagedVec<DepTier>,
    pub lookup: ManagedStringMap<usize>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): DepMap {
        return DepMap{
            entries: ManagedVec<DepTier>.init(alloc),
            lookup: ManagedStringMap<usize>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.entries.~init();
        _.lookup.~init();
        _.pool.~init();
    }

    pub fn put(
        *_,
        key: []const u8,
        kind: DepTierKind,
        primary: []const u8,
        secondary: []const u8,
        detail: []const u8,
        file_count: usize,
    ): RaiiColError!void {
        const tier = DepTier{
            kind: kind,
            primary: internDeps(&_.pool, primary)?,
            secondary: internDeps(&_.pool, secondary)?,
            detail: internDeps(&_.pool, detail)?,
            file_count: file_count,
        };
        if (idx := _.lookup.get(key)) {
            _.entries.items[idx] = tier;
        } else {
            const idx = _.entries.len;
            _.lookup.put(key, idx)?;
            _.entries.push(tier)?;
        }
    }

    pub fn get(key: []const u8): DepTier? {
        if (idx := _.lookup.get(key)) {
            return _.entries.items[idx];
        }
        return null;
    }

    pub fn text(sl: StrSlice): []const u8 {
        return sl.slice(_.pool.asSlice());
    }
}

fn rewriteRelativePathToCp(alloc: std.mem.Allocator, raw: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.endsWith(u8, raw, ".cp")) return OwnedBytes.fromSlice(alloc, raw);
    let out = OwnedBytes.init(alloc);
    if (std.mem.endsWith(u8, raw, "/")) {
        out.appendSlice(raw)?;
        out.appendSlice("index.cp")?;
        return out;
    }
    const exts: [9]([]const u8) = [".tsx", ".ts", ".mts", ".cts", ".jsx", ".js", ".mjs", ".cjs", ".rs"];
    let i: usize = 0;
    while (i < exts.len) : (i += 1) {
        if (std.mem.endsWith(u8, raw, exts[i])) {
            out.appendSlice(raw[0 .. raw.len - exts[i].len])?;
            out.appendSlice(".cp")?;
            return out;
        }
    }
    out.appendSlice(raw)?;
    out.appendSlice(".cp")?;
    return out;
}

fn appendRustModSegments(out: *OwnedBytes, rest: []const u8): RaiiColError!usize {
    let count: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= rest.len) {
        const at_sep = (i == rest.len) || (i + 1 < rest.len && rest[i] == ':' && rest[i + 1] == ':');
        if (at_sep) {
            const seg = rest[start..i];
            if (seg.len > 0) {
                if (count > 0) out.appendByte('/')?;
                out.appendSlice(seg)?;
                count += 1;
            }
            if (i == rest.len) break;
            i += 2;
            start = i;
            continue;
        }
        i += 1;
    }
    return count;
}

fn rewriteRustModulePathToCp(alloc: std.mem.Allocator, raw: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    if (std.mem.startsWith(u8, raw, "crate::")) {
        out.appendSlice("./")?;
        const cnt = appendRustModSegments(&out, raw["crate::".len..])?;
        if (cnt == 0) { out.appendSlice("index.cp")?; }
        else { out.appendSlice(".cp")?; }
        return out;
    }
    if (std.mem.startsWith(u8, raw, "self::")) {
        out.appendSlice("./")?;
        const cnt = appendRustModSegments(&out, raw["self::".len..])?;
        if (cnt == 0) { out.appendSlice("index.cp")?; }
        else { out.appendSlice(".cp")?; }
        return out;
    }
    if (std.mem.startsWith(u8, raw, "super::")) {
        let up_count: usize = 1;
        let rem = raw["super::".len..];
        while (std.mem.startsWith(u8, rem, "super::")) {
            up_count += 1;
            rem = rem["super::".len..];
        }
        let k: usize = 0;
        while (k < up_count) : (k += 1) out.appendSlice("../")?;
        const cnt = appendRustModSegments(&out, rem)?;
        if (cnt == 0) { out.appendSlice("index.cp")?; }
        else { out.appendSlice(".cp")?; }
        return out;
    }
    out.appendSlice(raw)?;
    return out;
}

pub fn extractBasePackageName(lang: SourceLang, raw: []const u8): []const u8 {
    switch (lang) {
        .Ts, .Js => {
            if (std.mem.startsWith(u8, raw, "node:") || std.mem.startsWith(u8, raw, "bun:")) {
                return raw;
            }
            if (raw.len > 0 && raw[0] == '@') {
                if (first_slash := std.mem.indexOfScalar(u8, raw, '/')) {
                    const after_scope = raw[first_slash + 1 ..];
                    if (second_slash := std.mem.indexOfScalar(u8, after_scope, '/')) {
                        return raw[0 .. first_slash + 1 + second_slash];
                    }
                    return raw;
                }
                return raw;
            }
            if (slash := std.mem.indexOfScalar(u8, raw, '/')) return raw[0..slash];
            return raw;
        },
        .Rs => {
            if (sep := std.mem.indexOf(u8, raw, "::")) return raw[0..sep];
            return raw;
        },
    }
}

fn trimSlashes(s: []const u8): []const u8 {
    let st: usize = 0;
    while (st < s.len && s[st] == '/') : (st += 1) {}
    let en = s.len;
    while (en > st && s[en - 1] == '/') : (en -= 1) {}
    return s[st..en];
}

/// Rewrite an import specifier according to relative paths, Rust `crate::`/`super::`,
/// `dep_map`, and Tier 1/2 fallback tables.
pub fn rewriteImportSource(
    alloc: std.mem.Allocator,
    lang: SourceLang,
    raw_source: []const u8,
    dep_map: &DepMap,
): RaiiColError!OwnedBytes {
    const raw = trimAscii(raw_source);
    if (raw.len == 0) return OwnedBytes.init(alloc);
    if (std.mem.startsWith(u8, raw, "cap:") || std.mem.startsWith(u8, raw, "@cap/")) {
        return OwnedBytes.fromSlice(alloc, raw);
    }
    if (std.mem.startsWith(u8, raw, "./") || std.mem.startsWith(u8, raw, "../") || raw[0] == '/') {
        return rewriteRelativePathToCp(alloc, raw);
    }
    if (lang == SourceLang.Rs
        && (std.mem.startsWith(u8, raw, "crate::")
            || std.mem.startsWith(u8, raw, "super::")
            || std.mem.startsWith(u8, raw, "self::")))
    {
        return rewriteRustModulePathToCp(alloc, raw);
    }

    const base_pkg = extractBasePackageName(lang, raw);
    let found_tier: DepTier? = dep_map.get(raw);
    if (found_tier == null) found_tier = dep_map.get(base_pkg);
    if (found_tier == null && lang == SourceLang.Rs) {
        const hy = replaceCharOwned(alloc, base_pkg, '_', '-')?;
        found_tier = dep_map.get(hy.asSlice());
        if (found_tier == null) {
            const un = replaceCharOwned(alloc, base_pkg, '-', '_')?;
            found_tier = dep_map.get(un.asSlice());
        }
    }

    if (t := found_tier) {
        switch (t.kind) {
            .Builtin, .OfficialPkg => return OwnedBytes.fromSlice(alloc, dep_map.text(t.primary)),
            .RecursiveConverted => {
                const rel = trimSlashes(dep_map.text(t.secondary));
                if (rel.len == 0) return OwnedBytes.fromSlice(alloc, dep_map.text(t.primary));
                let out = OwnedBytes.init(alloc);
                out.appendSlice(rel)?;
                out.appendSlice("/src/index.cp")?;
                return out;
            },
            .PendingManual => return OwnedBytes.fromSlice(alloc, raw),
        }
    }

    if (fb1 := resolveBuiltinOrOfficial(alloc, lang, raw)?) {
        return OwnedBytes.fromSlice(alloc, fb1.primary.asSlice());
    }
    if (fb2 := resolveBuiltinOrOfficial(alloc, lang, base_pkg)?) {
        return OwnedBytes.fromSlice(alloc, fb2.primary.asSlice());
    }
    return OwnedBytes.fromSlice(alloc, raw);
}

// ============================================================================
// 6. `cap.json` Synthesizer
// ============================================================================

pub fn sanitizeCapPkgName(alloc: std.mem.Allocator, raw: []const u8): RaiiColError!OwnedBytes {
    const t = trimAscii(raw);
    if (t.len == 0) return OwnedBytes.fromSlice(alloc, "migrated-cp-pkg");
    let out = OwnedBytes.init(alloc);
    out.reserve(t.len)?;
    let i: usize = 0;
    while (i < t.len) : (i += 1) {
        const c = t[i];
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '@' || c == '/') {
            out.appendByte(c)?;
        } else if (c >= 'A' && c <= 'Z') {
            out.appendByte(c + 32)?;
        } else {
            out.appendByte('-')?;
        }
    }
    return out;
}

fn summaryHasFile(summary: &ProjectMigrateSummary, rel_path: []const u8): bool {
    let i: usize = 0;
    while (i < summary.files.len) : (i += 1) {
        if (std.mem.eql(u8, summary.text(summary.files.items[i].cp_rel_path), rel_path)) return true;
    }
    return false;
}

fn appendCapJsonDepSection(
    out: *OwnedBytes,
    summary: &ProjectMigrateSummary,
    want_dev: bool,
): RaiiColError!usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < summary.deps.len) : (i += 1) {
        const dep = summary.deps.items[i];
        if (dep.is_dev != want_dev) continue;
        if (dep.tier.kind != DepTierKind.OfficialPkg && dep.tier.kind != DepTierKind.RecursiveConverted) continue;

        if (count > 0) out.appendSlice(",\n")?;
        out.appendSlice("    ")?;
        appendJsonEscaped(out, summary.text(dep.tier.primary))?;
        out.appendSlice(": ")?;
        if (dep.tier.kind == DepTierKind.OfficialPkg) {
            appendJsonEscaped(out, summary.text(dep.tier.secondary))?;
        } else {
            const raw_rel = summary.text(dep.tier.secondary);
            const rel = if (std.mem.startsWith(u8, raw_rel, "./")) raw_rel[2..] else raw_rel;
            if (rel.len == 0) {
                appendJsonEscaped(out, "^0.1.0")?;
            } else {
                let spec = OwnedBytes.init(summary.alloc);
                spec.appendSlice("file:./")?;
                spec.appendSlice(rel)?;
                appendJsonEscaped(out, spec.asSlice())?;
            }
        }
        count += 1;
    }
    return count;
}

/// Generate a formatted, ready-to-build `cap.json` manifest from `summary`.
pub fn generateCapJson(alloc: std.mem.Allocator, summary: &ProjectMigrateSummary): RaiiColError!OwnedBytes {
    const pkg_name = sanitizeCapPkgName(alloc, summary.project_name.asSlice())?;
    const ver_t = trimAscii(summary.version.asSlice());
    const version = if (ver_t.len == 0) "0.1.0" else ver_t;

    let main_entry: []const u8 = "src/index.cp";
    if (summaryHasFile(summary, "src/index.cp")) { main_entry = "src/index.cp"; }
    else if (summaryHasFile(summary, "src/main.cp")) { main_entry = "src/main.cp"; }
    else if (summaryHasFile(summary, "src/lib.cp")) { main_entry = "src/lib.cp"; }

    let desc = OwnedBytes.init(alloc);
    desc.appendFmt("Migrated from {s} to CP via `cap from {s}`", .{
        summary.lang.displayName(),
        summary.lang.shortFlag(),
    })?;

    let has_dev = false;
    let di: usize = 0;
    while (di < summary.deps.len) : (di += 1) {
        const d = summary.deps.items[di];
        if (d.is_dev && (d.tier.kind == DepTierKind.OfficialPkg || d.tier.kind == DepTierKind.RecursiveConverted)) {
            has_dev = true;
            break;
        }
    }

    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\n  \"name\": ")?;
    appendJsonEscaped(&out, pkg_name.asSlice())?;
    out.appendSlice(",\n  \"version\": ")?;
    appendJsonEscaped(&out, version)?;
    out.appendSlice(",\n  \"description\": ")?;
    appendJsonEscaped(&out, desc.asSlice())?;
    out.appendSlice(",\n  \"main\": ")?;
    appendJsonEscaped(&out, main_entry)?;
    out.appendSlice(",\n  \"license\": \"MIT\",\n  \"dependencies\": {")?;

    let deps_buf = OwnedBytes.init(alloc);
    const deps_cnt = appendCapJsonDepSection(&deps_buf, summary, false)?;
    if (deps_cnt > 0) {
        out.appendByte('\n')?;
        out.appendSlice(deps_buf.asSlice())?;
        out.appendSlice("\n  }")?;
    } else {
        out.appendByte('}')?;
    }

    if (has_dev) {
        out.appendSlice(",\n  \"devDependencies\": {\n")?;
        * = appendCapJsonDepSection(&out, summary, true)?;
        out.appendSlice("\n  }")?;
    }
    out.appendSlice("\n}")?;
    return out;
}

// ============================================================================
// 7. `migrate.md` 6-Section Chinese Migration Report Generator
// ============================================================================

fn appendEscapedMdCell(out: *OwnedBytes, s: []const u8): RaiiColError!void {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '|') { out.appendSlice("\\|")?; }
        else if (b == '\n') { out.appendByte(' ')?; }
        else if (b != '\r') { out.appendByte(b)?; }
    }
}

fn firstLineOf(s: []const u8): []const u8 {
    if (nl := std.mem.indexOfScalar(u8, s, '\n')) return s[0..nl];
    return s;
}

/// Generate the comprehensive 6-section Chinese migration report `migrate.md`.
pub fn generateMigrateMd(alloc: std.mem.Allocator, summary: &ProjectMigrateSummary): RaiiColError!OwnedBytes {
    let md = OwnedBytes.init(alloc);
    md.reserve(4096)?;

    const total_files = summary.files.len;
    let parse_ok_count: usize = 0;
    let total_orig_lines: usize = 0;
    let total_cp_lines: usize = 0;
    let total_todos: usize = 0;

    let fi: usize = 0;
    while (fi < total_files) : (fi += 1) {
        const f = summary.files.items[fi];
        if (f.parse_ok) parse_ok_count += 1;
        total_orig_lines += f.orig_lines;
        total_cp_lines += f.cp_lines;
        total_todos += f.todo_count;
    }

    const parse_rate_tenths: usize = if (total_files == 0) 1000 else ((parse_ok_count * 1000 + total_files / 2) / total_files);
    const rate_whole = parse_rate_tenths / 10;
    const rate_frac = parse_rate_tenths % 10;

    let t1_idx = ManagedVec<usize>.init(alloc);
    let t2_idx = ManagedVec<usize>.init(alloc);
    let t3_idx = ManagedVec<usize>.init(alloc);
    let pending_idx = ManagedVec<usize>.init(alloc);

    let di: usize = 0;
    while (di < summary.deps.len) : (di += 1) {
        switch (summary.deps.items[di].tier.kind) {
            .Builtin => t1_idx.push(di)?,
            .OfficialPkg => t2_idx.push(di)?,
            .RecursiveConverted => t3_idx.push(di)?,
            .PendingManual => pending_idx.push(di)?,
        }
    }

    md.appendFmt("# `{s}` 迁移报告（{s} → CP）\n\n", .{ summary.project_name.asSlice(), summary.lang.displayName() })?;

    // Section 1: Overview
    md.appendSlice("## 1. 迁移总览与统计\n\n| 指标 | 数值 |\n| --- | --- |\n")?;
    md.appendFmt("| 项目名称 | `{s}` |\n", .{summary.project_name.asSlice()})?;
    md.appendFmt("| 版本号 | `{s}` |\n", .{summary.version.asSlice()})?;
    md.appendFmt("| 源语言 | {s} |\n", .{summary.lang.displayName()})?;
    md.appendFmt("| 源码目录 | `{s}` |\n", .{summary.src_dir.asSlice()})?;
    md.appendFmt("| 输出目录 | `{s}` |\n", .{summary.out_dir.asSlice()})?;
    md.appendFmt("| 迁移文件总数 | {d} |\n", .{total_files})?;
    md.appendFmt("| 代码行数变化 | {d} 行 → {d} 行 |\n", .{ total_orig_lines, total_cp_lines })?;
    md.appendFmt("| `cpc` 语法解析通过率 | {d}/{d} ({d}.{d}%) |\n", .{ parse_ok_count, total_files, rate_whole, rate_frac })?;
    md.appendFmt("| 剩余 `TODO(cap-migrate)` 标记数 | {d} |\n", .{total_todos})?;
    md.appendFmt("| 依赖总计 | {d}（Tier 1 内置: {d} / Tier 2 官方包: {d} / Tier 3 递归转换: {d} / 待人工评估: {d}） |\n\n", .{
        summary.deps.len, t1_idx.len, t2_idx.len, t3_idx.len, pending_idx.len,
    })?;

    // Section 2: 3-Tier Dependencies
    md.appendSlice("## 2. 依赖库 3 级迁移清单\n\n### 2.1 Tier 1 — CP 内置标准库（`cap:*`，零外部依赖直连）\n\n")?;
    if (t1_idx.len == 0) {
        md.appendSlice("_无 Tier 1 内置映射依赖。_\n\n")?;
    } else {
        md.appendSlice("| 原依赖 | 原版本 | 类型 | 目标模块 | 映射说明 |\n| --- | --- | --- | --- | --- |\n")?;
        let k: usize = 0;
        while (k < t1_idx.len) : (k += 1) {
            const dep = summary.deps.items[t1_idx.items[k]];
            md.appendFmt("| `{s}` | `{s}` | {s} | `{s}` | ", .{
                summary.text(dep.orig_name), summary.text(dep.orig_version),
                if (dep.is_dev) "dev" else "runtime", summary.text(dep.tier.primary),
            })?;
            appendEscapedMdCell(&md, summary.text(dep.tier.detail))?;
            md.appendSlice(" |\n")?;
        }
        md.appendByte('\n')?;
    }

    md.appendSlice("### 2.2 Tier 2 — 官方生态可安装包（`@cap/*`）\n\n")?;
    if (t2_idx.len == 0) {
        md.appendSlice("_无 Tier 2 官方包依赖。_\n\n")?;
    } else {
        md.appendSlice("| 原依赖 | 原版本 | 类型 | 官方包 | 建议版本 | 说明 |\n| --- | --- | --- | --- | --- | --- |\n")?;
        let k: usize = 0;
        while (k < t2_idx.len) : (k += 1) {
            const dep = summary.deps.items[t2_idx.items[k]];
            md.appendFmt("| `{s}` | `{s}` | {s} | `{s}` | `{s}` | ", .{
                summary.text(dep.orig_name), summary.text(dep.orig_version),
                if (dep.is_dev) "dev" else "runtime",
                summary.text(dep.tier.primary), summary.text(dep.tier.secondary),
            })?;
            appendEscapedMdCell(&md, summary.text(dep.tier.detail))?;
            md.appendSlice(" |\n")?;
        }
        md.appendSlice("\n> 以上依赖已自动写入 `cap.json`，执行 `cap install` 即可拉取预编译二进制矩阵。\n\n")?;
    }

    md.appendSlice("### 2.3 Tier 3 — 递归转换的独立可发布 CP 库\n\n")?;
    if (t3_idx.len == 0) {
        md.appendSlice("_无 Tier 3 递归转换依赖。_\n\n")?;
    } else {
        md.appendSlice("| 原依赖 | 独立 CP 包名 | 输出相对路径 | 转换文件数 | 来源目录 |\n| --- | --- | --- | --- | --- |\n")?;
        let k: usize = 0;
        while (k < t3_idx.len) : (k += 1) {
            const dep = summary.deps.items[t3_idx.items[k]];
            md.appendFmt("| `{s}` | `{s}` | `{s}` | {d} | `{s}` |\n", .{
                summary.text(dep.orig_name), summary.text(dep.tier.primary),
                summary.text(dep.tier.secondary), dep.tier.file_count, summary.text(dep.tier.detail),
            })?;
        }
        md.appendSlice("\n#### Tier 3 独立 CP 库发布指南\n\n```bash\n")?;
        k = 0;
        while (k < t3_idx.len) : (k += 1) {
            const dep = summary.deps.items[t3_idx.items[k]];
            md.appendFmt("# 校验并发布独立库 {s}\n(cd {s} && cpc check src/ && cap test && cap publish)\n", .{
                summary.text(dep.tier.primary), summary.text(dep.tier.secondary),
            })?;
        }
        md.appendSlice("```\n\n")?;
    }

    if (summary.converted_dep_pkgs.count() > 0) {
        md.appendSlice("已汇总的递归转换子包列表：`")?;
        let k: usize = 0;
        while (k < summary.converted_dep_pkgs.count()) : (k += 1) {
            if (k > 0) md.appendSlice("`, `")?;
            md.appendSlice(summary.converted_dep_pkgs.get(k))?;
        }
        md.appendSlice("`。\n\n")?;
    }

    if (pending_idx.len > 0) {
        md.appendSlice("### 2.4 待人工评估的依赖\n\n| 原依赖 | 原版本 | 类型 | 原因 |\n| --- | --- | --- | --- |\n")?;
        let k: usize = 0;
        while (k < pending_idx.len) : (k += 1) {
            const dep = summary.deps.items[pending_idx.items[k]];
            md.appendFmt("| `{s}` | `{s}` | {s} | ", .{
                summary.text(dep.orig_name), summary.text(dep.orig_version),
                if (dep.is_dev) "dev" else "runtime",
            })?;
            appendEscapedMdCell(&md, summary.text(dep.tier.detail))?;
            md.appendSlice(" |\n")?;
        }
        md.appendByte('\n')?;
    }

    // Section 3: Per-File Details
    md.appendSlice("## 3. 逐文件迁移明细\n\n")?;
    if (total_files == 0) {
        md.appendSlice("_未扫描到可迁移的源文件。_\n\n")?;
    } else {
        md.appendSlice("| 原文件 | 生成 CP 文件 | 行数 (原 → CP) | `cpc` 解析 | `TODO` 数 | 优化项 |\n| --- | --- | --- | --- | --- | --- |\n")?;
        fi = 0;
        while (fi < total_files) : (fi += 1) {
            const f = summary.files.items[fi];
            md.appendFmt("| `{s}` | `{s}` | {d} → {d} | ", .{
                summary.text(f.orig_rel_path), summary.text(f.cp_rel_path), f.orig_lines, f.cp_lines,
            })?;
            if (f.parse_ok) {
                md.appendSlice("✅ 通过")?;
            } else {
                md.appendSlice("⚠️ 需修: ")?;
                const eb = if (f.has_parse_err) firstLineOf(summary.text(f.parse_err)) else "语法需人工调整";
                appendEscapedMdCell(&md, eb)?;
            }
            md.appendFmt(" | {d} | ", .{f.todo_count})?;
            if (f.opt_len == 0) {
                md.appendByte('-')?;
            } else {
                let ni: usize = 0;
                while (ni < (f.opt_len as usize)) : (ni += 1) {
                    if (ni > 0) md.appendSlice("; ")?;
                    appendEscapedMdCell(&md, summary.text(summary.opt_notes.items[(f.opt_start as usize) + ni]))?;
                }
            }
            md.appendSlice(" |\n")?;
        }
        md.appendByte('\n')?;
    }

    // Section 4: Safety & Performance Enhancements
    md.appendSlice("## 4. 功能完整性、安全性增强与 CP 性能增强\n\n")?;
    if (summary.lang == SourceLang.Rs) {
        md.appendSlice("### 4.1 安全性增强与心智负担降低\n\n")?;
        md.appendSlice("- **消除 `'a` 生命周期标注与复杂宏展开**：保留值语义、不可变默认借用与所有权安全，大幅提升代码可读性与编译速度。\n")?;
        md.appendSlice("- **错误联合 `?T` 与可选 `T?` 一体化**：将 `Result<T, E>` / `Option<T>` 平滑映射为 CP 原生错误传播体系，配合 `defer`/`errdefer` 实现确定性资源释放。\n")?;
        md.appendSlice("- **4 门禁质量保障**：全项目可直接纳入 `cpc check`、`cap fmt`、`cap lint`、`cap test` 持续集成门禁。\n\n")?;
        md.appendSlice("### 4.2 CP 性能增强\n\n")?;
        md.appendSlice("- **原生 Zig/LLVM 后端与 CPS 状态机**：无 GC 开销，异步函数自动切分为轻量状态机，低延迟高吞吐。\n")?;
        md.appendSlice("- **标准库零外部依赖直连**：`cap:web`、`cap:json`、`cap:async`、`cap:crypto` 统一共享底层高性能原生实现，显著减少依赖树体积与增量构建耗时。\n\n")?;
    } else {
        md.appendSlice("### 4.1 安全性增强（消除动态类型与 GC 隐患）\n\n")?;
        md.appendSlice("- **消除 `any` / `var` / 隐式原型链**：全部变量收敛为块级 `let`/`const` 与静态强类型签名，编译期拦截空值与类型错配。\n")?;
        md.appendSlice("- **统一错误联合 `?T` 与可选类型 `T?`**：替代脆弱的 `try/catch` 隐式异常栈，强制显式传播（`?`）或处理错误。\n")?;
        md.appendSlice("- **确定性 RAII 内存释放**：通过编译期自动注入 `defer`/`errdefer` 与借用检查，彻底消除 GC Stop-The-World 停顿与资源句柄泄漏。\n")?;
        md.appendSlice("- **4 门禁质量保障**：支持 `cpc check` + `cap fmt` + `cap lint` + `cap test` 全链路静态校验。\n\n")?;
        md.appendSlice("### 4.2 CP 性能增强\n\n")?;
        md.appendSlice("- **原生机器码执行**：CP 编译为 Zig/LLVM 原生状态机（CPS），消除 V8/JSC JIT 预热开销与装箱分配。\n")?;
        md.appendSlice("- **内置零拷贝网络与路由**：Tier 1 依赖直连 `cap:web` / `cap:http` / `cap:crypto`，内存占用显著下降。\n")?;
        md.appendSlice("- **百万级 Actor 并发**：天然兼容 BEAM 抢占式调度与零拷贝 `SharedTensor` / `move` 所有权传递。\n\n")?;
    }

    // Section 5: Manual Follow-Up
    md.appendSlice("## 5. 需人工精修清单与定位方法\n\n")?;
    const failed_cnt = total_files - parse_ok_count;
    if (failed_cnt == 0 && total_todos == 0 && pending_idx.len == 0) {
        md.appendSlice("🎉 本次迁移所有文件均已通过 `cpc` 语法解析，且无残留 `TODO(cap-migrate)` 或未解析依赖。\n\n")?;
    } else {
        if (failed_cnt > 0) {
            md.appendSlice("### 5.1 需优先修复的 `cpc` 语法报错文件\n\n")?;
            fi = 0;
            while (fi < total_files) : (fi += 1) {
                const f = summary.files.items[fi];
                if (!f.parse_ok) {
                    const em = if (f.has_parse_err) firstLineOf(summary.text(f.parse_err)) else "未知解析错误";
                    md.appendFmt("- `{s}`（原 `{s}`）：{s}\n", .{
                        summary.text(f.cp_rel_path), summary.text(f.orig_rel_path), em,
                    })?;
                }
            }
            md.appendByte('\n')?;
        }
        if (total_todos > 0) {
            md.appendSlice("### 5.2 含 `TODO(cap-migrate)` 标记的文件\n\n")?;
            fi = 0;
            while (fi < total_files) : (fi += 1) {
                const f = summary.files.items[fi];
                if (f.todo_count > 0) {
                    md.appendFmt("- `{s}`：{d} 处 `TODO(cap-migrate)`\n", .{ summary.text(f.cp_rel_path), f.todo_count })?;
                }
            }
            md.appendByte('\n')?;
        }
        if (pending_idx.len > 0) {
            md.appendSlice("### 5.3 待人工评估的第三方依赖\n\n")?;
            let k: usize = 0;
            while (k < pending_idx.len) : (k += 1) {
                const dep = summary.deps.items[pending_idx.items[k]];
                md.appendFmt("- `{s}` (`{s}`)：{s}\n", .{
                    summary.text(dep.orig_name), summary.text(dep.orig_version), summary.text(dep.tier.detail),
                })?;
            }
            md.appendByte('\n')?;
        }
        md.appendSlice("### 5.4 快速定位命令\n\n```bash\n")?;
        md.appendFmt("# 检索全部迁移遗留 TODO 标记\nrg -n \"TODO\\(cap-migrate\\)\" {s}\n\n", .{summary.out_dir.asSlice()})?;
        md.appendFmt("# 运行 cpc 逐文件静态诊断（自带 AI-First 修复建议）\ncpc check {s}/src/\n```\n\n", .{summary.out_dir.asSlice()})?;
    }

    // Section 6: Build & Publish Manual
    md.appendSlice("## 6. 测试、调试、运行与正式发布操作手册\n\n```bash\n")?;
    md.appendFmt("cd {s}\n\n# 1. 安装 Tier 2 官方 @cap/* 依赖与本地链接\ncap install\n\n", .{summary.out_dir.asSlice()})?;
    md.appendSlice("# 2. 代码格式化与静态检查（4 门禁）\ncap fmt\ncap lint\ncpc check src/\n\n")?;
    md.appendSlice("# 3. 运行单元测试与本地调试\ncap test\ncap run\n\n")?;
    md.appendSlice("# 4. 构建跨平台原生二进制产物\ncap build\n\n# 5. 打包与正式发布到 cap 包仓库\n")?;
    if (t3_idx.len > 0) {
        md.appendSlice("# 注意：请先按第 2.3 节顺序发布 Tier 3 独立依赖库，再将本包 cap.json 中的 file: 依赖替换为正式版本号\n")?;
    }
    md.appendSlice("cap pack\ncap publish\n```\n")?;

    return md;
}
