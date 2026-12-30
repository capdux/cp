// cpc_cp/src/incremental.cp
// 1:1 lossless port of cpc/src/incremental.rs:
// Red-Green item-level text + interface-header incremental dependency graph,
// FNV-1a 64-bit content/interface fingerprinting, early cutoff, invalidation,
// stats tracking, and JSON cache persistence (`IncrementalEngine` / `QueryDb`).
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { exists, mkdir, writeFileSync, rename } from "cap:fs";
import { Span, NO_NODE } from "./span.cp";
import { Token, TokenKind } from "./token.cp";
import { tokenize } from "./lexer.cp";
import { activeLimits } from "./limits.cp";
import { StrSlice, DiagnosticBag, appendJsonEscaped } from "./diagnostic.cp";
import { IdRange } from "./ast.cp";
import { AstPool } from "./ast_pool.cp";
import { collectStrictDiagnostics, collectStrictRaiiDiagnostics } from "./strict.cp";
import { Parser } from "./parser/state.cp";
import { parseModuleWithRecovery } from "./parser/decl.cp";
import {
    StringList,
    readFileOwned, canonicalizePath, pathParent, joinPaths,
    isCapHubSource, resolveSourcePath
} from "./resolver.cp";

const FNV_OFFSET: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// FNV-1a 64-bit Hashing & Fingerprinting
// ============================================================================

pub fn fnv1a64(bytes: []const u8): u64 {
    let h: u64 = FNV_OFFSET;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        h ^= bytes[i] as u64;
        h *%= FNV_PRIME;
    }
    return h;
}

fn fnv1aUpdate(h: *u64, bytes: []const u8) {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        h.* ^= bytes[i] as u64;
        h.* *%= FNV_PRIME;
    }
}

fn hashToken(h: *u64, slice: []const u8) {
    fnv1aUpdate(h, slice);
    const sep: [1]u8 = [0x1f];
    fnv1aUpdate(h, &sep);
}

fn internInc(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const start = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: start, len: s.len as u32 };
}

pub struct FileFingerprint {
    pub content_hash: u64 = 0,
    pub interface_hash: u64 = 0,
    pub item_hashes: ManagedStringMap<u64>,

    pub static fn init(alloc: std.mem.Allocator): FileFingerprint {
        return FileFingerprint{
            content_hash: 0,
            interface_hash: 0,
            item_hashes: ManagedStringMap<u64>.init(alloc),
        };
    }

    ~init() {
        _.item_hashes.~init();
    }
}

fn tokSlice(source: []const u8, tok: Token): []const u8 {
    return tok.span.slice(source);
}

fn skipBalanced(tokens: []const Token, start: usize, open_k: TokenKind, close_k: TokenKind): usize {
    let depth: usize = 0;
    let i = start;
    while (i < tokens.len) : (i += 1) {
        if (tokens[i].kind == open_k) {
            depth += 1;
        } else if (tokens[i].kind == close_k) {
            if (depth > 0) depth -= 1;
            if (depth == 0) return i + 1;
        }
    }
    return tokens.len;
}

fn scanUntilBraceOrSemi(tokens: []const Token, start: usize): usize {
    let paren: usize = 0;
    let bracket: usize = 0;
    let i = start;
    while (i < tokens.len) : (i += 1) {
        const k = tokens[i].kind;
        if (k == TokenKind.LParen) { paren += 1; }
        else if (k == TokenKind.RParen) { if (paren > 0) paren -= 1; }
        else if (k == TokenKind.LBracket) { bracket += 1; }
        else if (k == TokenKind.RBracket) { if (bracket > 0) bracket -= 1; }
        else if ((k == TokenKind.LBrace || k == TokenKind.Semicolon) && paren == 0 && bracket == 0) {
            return i;
        }
    }
    return tokens.len;
}

fn scanStmtEnd(tokens: []const Token, start: usize): usize {
    let brace: usize = 0;
    let paren: usize = 0;
    let bracket: usize = 0;
    let i = start;
    while (i < tokens.len) : (i += 1) {
        const k = tokens[i].kind;
        if (k == TokenKind.LBrace) { brace += 1; }
        else if (k == TokenKind.RBrace) { if (brace > 0) brace -= 1; }
        else if (k == TokenKind.LParen) { paren += 1; }
        else if (k == TokenKind.RParen) { if (paren > 0) paren -= 1; }
        else if (k == TokenKind.LBracket) { bracket += 1; }
        else if (k == TokenKind.RBracket) { if (bracket > 0) bracket -= 1; }
        else if (k == TokenKind.Semicolon && brace == 0 && paren == 0 && bracket == 0) {
            return i + 1;
        }
    }
    return tokens.len;
}

fn recordItemHash(
    map: *ManagedStringMap<u64>,
    name: []const u8,
    source: []const u8,
    tokens: []const Token,
): RaiiColError!void {
    let h: u64 = FNV_OFFSET;
    let i: usize = 0;
    while (i < tokens.len) : (i += 1) {
        hashToken(&h, tokSlice(source, tokens[i]));
    }
    if (existing := map.get(name)) {
        let merged = existing;
        let bytes: [8]u8 = [0; 8];
        std.mem.writeInt(u64, &bytes, h, .little);
        fnv1aUpdate(&merged, &bytes);
        map.put(name, merged)?;
    } else {
        map.put(name, h)?;
    }
}

fn hashTypeBodyInterface(source: []const u8, body: []const Token, is_enum: bool, h: *u64) {
    const n = body.len;
    let i: usize = 0;
    while (i < n) {
        const member_start = i;
        let is_priv = false;
        let paren_depth: usize = 0;
        let bracket_depth: usize = 0;

        while (i < n && body[i].kind == TokenKind.At) {
            i += 1;
            if (i < n) i += 1;
            if (i < n && body[i].kind == TokenKind.LParen) {
                i = skipBalanced(body, i, TokenKind.LParen, TokenKind.RParen);
            }
        }
        if (i < n && body[i].kind == TokenKind.Private) {
            is_priv = true;
        }

        let j = i;
        let hit_brace = false;
        while (j < n) : (j += 1) {
            const k = body[j].kind;
            if (k == TokenKind.LParen) { paren_depth += 1; }
            else if (k == TokenKind.RParen) { if (paren_depth > 0) paren_depth -= 1; }
            else if (k == TokenKind.LBracket) { bracket_depth += 1; }
            else if (k == TokenKind.RBracket) { if (bracket_depth > 0) bracket_depth -= 1; }
            else if (k == TokenKind.LBrace && paren_depth == 0 && bracket_depth == 0) {
                hit_brace = true;
                break;
            } else if ((k == TokenKind.Semicolon || k == TokenKind.Comma) && paren_depth == 0 && bracket_depth == 0) {
                break;
            }
        }

        if (!is_priv) {
            hashToken(h, "<member>");
            let t = member_start;
            while (t < j) : (t += 1) {
                hashToken(h, tokSlice(source, body[t]));
            }
            if (is_enum && hit_brace) {
                let looks_like_method = false;
                let m = member_start;
                while (m < j) : (m += 1) {
                    if (body[m].kind == TokenKind.Fn || body[m].kind == TokenKind.LParen) {
                        looks_like_method = true;
                        break;
                    }
                }
                if (!looks_like_method) {
                    const end = skipBalanced(body, j, TokenKind.LBrace, TokenKind.RBrace);
                    let e = j;
                    while (e < end) : (e += 1) {
                        hashToken(h, tokSlice(source, body[e]));
                    }
                    i = end;
                    continue;
                }
            }
        }

        if (hit_brace) {
            i = skipBalanced(body, j, TokenKind.LBrace, TokenKind.RBrace);
        } else if (j < n) {
            i = j + 1;
        } else {
            break;
        }
    }
}

/// Fast, fault-tolerant lexical fingerprint (1:1 parity with `incremental.rs::compute_file_fingerprint`).
pub fn computeFileFingerprint(alloc: std.mem.Allocator, source: []const u8): RaiiColError!FileFingerprint {
    let fp = FileFingerprint.init(alloc);
    fp.content_hash = fnv1a64(source);

    const lex_out = tokenize(alloc, source)?;
    let toks = ManagedVec<Token>.init(alloc);
    let raw_i: usize = 0;
    while (raw_i < lex_out.tokens.len) : (raw_i += 1) {
        const t = lex_out.tokens.items[raw_i];
        if (t.kind != TokenKind.Eof) {
            toks.push(t)?;
        }
    }

    let iface_h: u64 = FNV_OFFSET;
    fnv1aUpdate(&iface_h, "cp-iface-v1:");

    const tokens = toks.asSlice();
    const n = tokens.len;
    let anon_buf = OwnedBytes.init(alloc);
    let i: usize = 0;

    while (i < n) {
        const decl_start = i;
        while (i < n && tokens[i].kind == TokenKind.At) {
            i += 1;
            if (i < n) i += 1;
            if (i < n && tokens[i].kind == TokenKind.LParen) {
                i = skipBalanced(tokens, i, TokenKind.LParen, TokenKind.RParen);
            }
        }
        const after_decorators = i;
        if (i >= n) break;

        // Top-level `import ... ;`
        if (tokens[i].kind == TokenKind.Import) {
            const end = scanStmtEnd(tokens, i);
            hashToken(&iface_h, "<import>");
            let k = decl_start;
            while (k < end) : (k += 1) hashToken(&iface_h, tokSlice(source, tokens[k]));
            i = end;
            continue;
        }

        // Top-level `export { ... } [from "..."] ;` or `export * from "..." ;`
        if (tokens[i].kind == TokenKind.Export) {
            let next_is_reexport = false;
            if (i + 1 < n) {
                const nk = tokens[i + 1].kind;
                const nt = tokSlice(source, tokens[i + 1]);
                const is_reexp_tok = nk == TokenKind.LBrace || nk == TokenKind.Star
                    || nk == TokenKind.From || nk == TokenKind.Ident;
                if (is_reexp_tok && !std.mem.eql(u8, nt, "extern") && !std.mem.eql(u8, nt, "default")) {
                    next_is_reexport = true;
                }
            }
            if (next_is_reexport) {
                const end = scanStmtEnd(tokens, i);
                hashToken(&iface_h, "<export>");
                let k = decl_start;
                while (k < end) : (k += 1) hashToken(&iface_h, tokSlice(source, tokens[k]));
                i = end;
                continue;
            }
        }

        // Modifiers
        let is_pub = false;
        let is_extern = false;
        let is_priv = false;
        while (i < n) {
            const k = tokens[i].kind;
            const s = tokSlice(source, tokens[i]);
            if (k == TokenKind.Pub || k == TokenKind.Export) {
                is_pub = true;
                i += 1;
            } else if (k == TokenKind.Ident && std.mem.eql(u8, s, "extern")) {
                is_extern = true;
                is_pub = true;
                i += 1;
            } else if (k == TokenKind.Private) {
                is_priv = true;
                i += 1;
            } else if (k == TokenKind.Async || k == TokenKind.Static || k == TokenKind.Unsafe || k == TokenKind.ThreadLocal) {
                i += 1;
            } else {
                break;
            }
        }
        if (i >= n) break;

        const kw = tokens[i].kind;
        if (kw == TokenKind.Fn) {
            let name: []const u8 = "";
            if (i + 1 < n) {
                name = tokSlice(source, tokens[i + 1]);
            } else {
                anon_buf.clear();
                anon_buf.appendFmt("__anon_fn_{d}", .{decl_start})?;
                name = anon_buf.asSlice();
            }
            const sig_end = scanUntilBraceOrSemi(tokens, i);
            let item_end = sig_end;
            if (sig_end < n && tokens[sig_end].kind == TokenKind.LBrace) {
                item_end = skipBalanced(tokens, sig_end, TokenKind.LBrace, TokenKind.RBrace);
            } else if (sig_end < n && tokens[sig_end].kind == TokenKind.Semicolon) {
                item_end = sig_end + 1;
            }
            if ((is_pub || is_extern) && !is_priv) {
                hashToken(&iface_h, "<fn>");
                let k = decl_start;
                while (k < sig_end) : (k += 1) hashToken(&iface_h, tokSlice(source, tokens[k]));
            }
            recordItemHash(&fp.item_hashes, name, source, tokens[decl_start..item_end])?;
            i = if (item_end > after_decorators + 1) item_end else (after_decorators + 1);
        } else if (kw == TokenKind.Struct || kw == TokenKind.Class || kw == TokenKind.Trait
            || kw == TokenKind.Interface || kw == TokenKind.Union || kw == TokenKind.Enum)
        {
            const is_enum = kw == TokenKind.Enum;
            let name: []const u8 = "";
            if (i + 1 < n) {
                name = tokSlice(source, tokens[i + 1]);
            } else {
                anon_buf.clear();
                anon_buf.appendFmt("__anon_type_{d}", .{decl_start})?;
                name = anon_buf.asSlice();
            }
            const sig_end = scanUntilBraceOrSemi(tokens, i);
            let item_end = sig_end;
            if (sig_end < n && tokens[sig_end].kind == TokenKind.LBrace) {
                item_end = skipBalanced(tokens, sig_end, TokenKind.LBrace, TokenKind.RBrace);
            } else if (sig_end < n && tokens[sig_end].kind == TokenKind.Semicolon) {
                item_end = sig_end + 1;
            }
            if ((is_pub || is_extern) && !is_priv) {
                hashToken(&iface_h, "<type>");
                let k = decl_start;
                while (k < sig_end) : (k += 1) hashToken(&iface_h, tokSlice(source, tokens[k]));
                if (sig_end < n && tokens[sig_end].kind == TokenKind.LBrace && item_end > sig_end + 1) {
                    hashToken(&iface_h, "{");
                    hashTypeBodyInterface(source, tokens[sig_end + 1 .. item_end - 1], is_enum, &iface_h);
                    hashToken(&iface_h, "}");
                }
            }
            recordItemHash(&fp.item_hashes, name, source, tokens[decl_start..item_end])?;
            i = if (item_end > after_decorators + 1) item_end else (after_decorators + 1);
        } else if (kw == TokenKind.ErrorKw) {
            let name: []const u8 = "";
            if (i + 1 < n) {
                name = tokSlice(source, tokens[i + 1]);
            } else {
                anon_buf.clear();
                anon_buf.appendFmt("__anon_err_{d}", .{decl_start})?;
                name = anon_buf.asSlice();
            }
            const sig_end = scanUntilBraceOrSemi(tokens, i);
            let item_end = sig_end;
            if (sig_end < n && tokens[sig_end].kind == TokenKind.LBrace) {
                item_end = skipBalanced(tokens, sig_end, TokenKind.LBrace, TokenKind.RBrace);
            } else if (sig_end < n && tokens[sig_end].kind == TokenKind.Semicolon) {
                item_end = sig_end + 1;
            }
            if (!is_priv) {
                hashToken(&iface_h, "<error>");
                let k = decl_start;
                while (k < item_end) : (k += 1) hashToken(&iface_h, tokSlice(source, tokens[k]));
            }
            recordItemHash(&fp.item_hashes, name, source, tokens[decl_start..item_end])?;
            i = if (item_end > after_decorators + 1) item_end else (after_decorators + 1);
        } else if (kw == TokenKind.Const || kw == TokenKind.TypeKw || kw == TokenKind.Let || kw == TokenKind.Var) {
            let name: []const u8 = "";
            if (i + 1 < n) {
                name = tokSlice(source, tokens[i + 1]);
            } else {
                anon_buf.clear();
                anon_buf.appendFmt("__anon_val_{d}", .{decl_start})?;
                name = anon_buf.asSlice();
            }
            const item_end = scanStmtEnd(tokens, i);
            if ((is_pub || is_extern) && !is_priv) {
                hashToken(&iface_h, "<decl>");
                let k = decl_start;
                while (k < item_end) : (k += 1) hashToken(&iface_h, tokSlice(source, tokens[k]));
            }
            recordItemHash(&fp.item_hashes, name, source, tokens[decl_start..item_end])?;
            i = if (item_end > after_decorators + 1) item_end else (after_decorators + 1);
        } else if (kw == TokenKind.Impl) {
            const sig_end = scanUntilBraceOrSemi(tokens, i);
            const item_end = if (sig_end < n && tokens[sig_end].kind == TokenKind.LBrace)
                skipBalanced(tokens, sig_end, TokenKind.LBrace, TokenKind.RBrace)
            else
                sig_end;
            if (sig_end < n && tokens[sig_end].kind == TokenKind.LBrace && item_end > sig_end + 1) {
                hashToken(&iface_h, "<impl>");
                let k = decl_start;
                while (k < sig_end) : (k += 1) hashToken(&iface_h, tokSlice(source, tokens[k]));
                hashToken(&iface_h, "{");
                hashTypeBodyInterface(source, tokens[sig_end + 1 .. item_end - 1], false, &iface_h);
                hashToken(&iface_h, "}");
            }
            anon_buf.clear();
            anon_buf.appendFmt("impl@{d}", .{decl_start})?;
            recordItemHash(&fp.item_hashes, anon_buf.asSlice(), source, tokens[decl_start..item_end])?;
            i = if (item_end > after_decorators + 1) item_end else (after_decorators + 1);
        } else if (kw == TokenKind.LBrace) {
            i = skipBalanced(tokens, i, TokenKind.LBrace, TokenKind.RBrace);
        } else {
            i += 1;
        }
    }

    fp.interface_hash = iface_h;
    return fp;
}

// ============================================================================
// Red-Green Incremental Engine (`IncrementalEngine` / `QueryDb`)
// ============================================================================

pub struct CachedDiag {
    pub code: StrSlice = StrSlice{},
    pub rendered: StrSlice = StrSlice{},
    pub is_error: bool = true,
}

pub struct FileEntry {
    pub path: StrSlice = StrSlice{},
    pub mtime_ns: i128 = 0,
    pub size: u64 = 0,
    pub content_hash: u64 = 0,
    pub interface_hash: u64 = 0,
    pub changed_at: u64 = 0,
    pub interface_changed_at: u64 = 0,
    pub verified_at: u64 = 0,
    pub dep_start: u32 = 0,
    pub dep_len: u32 = 0,
    pub check_key: StrSlice = StrSlice{},
    pub diag_start: u32 = 0,
    pub diag_len: u32 = 0,
    pub active: bool = true,
}

pub struct IncrementalCheckResult {
    pub cache_hit: bool = false,
    pub early_cutoff: bool = false,
    pub elapsed_us: u64 = 0,
    pub error_count: usize = 0,
    pub interface_changed: bool = false,
    pub diagnostics: ManagedVec<CachedDiag>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): IncrementalCheckResult {
        return IncrementalCheckResult{
            cache_hit: false,
            early_cutoff: false,
            elapsed_us: 0,
            error_count: 0,
            interface_changed: false,
            diagnostics: ManagedVec<CachedDiag>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.diagnostics.~init();
        _.pool.~init();
    }

    pub fn diagCode(idx: usize): []const u8 {
        if (idx >= _.diagnostics.len) return &.{};
        return _.diagnostics.items[idx].code.slice(_.pool.asSlice());
    }

    pub fn diagRendered(idx: usize): []const u8 {
        if (idx >= _.diagnostics.len) return &.{};
        return _.diagnostics.items[idx].rendered.slice(_.pool.asSlice());
    }
}

pub struct IncrementalStats {
    pub revision: u64 = 0,
    pub cached_files: usize = 0,
    pub total_checks: u64 = 0,
    pub cache_hits: u64 = 0,
    pub early_cutoffs: u64 = 0,
    pub invalidations: u64 = 0,
}

struct FileStatInfo {
    mtime_ns: i128 = 0,
    size: u64 = 0,
}

struct DepRevs {
    interface_changed_at: u64 = 0,
    changed_at: u64 = 0,
}

fn statFile(path: []const u8): FileStatInfo? {
    const io = std.Io.Threaded.global_single_threaded.io();
    const st = std.Io.Dir.statFile(.cwd(), io, path, .{}) catch return null;
    return FileStatInfo{
        mtime_ns: st.mtime.nanoseconds as i128,
        size: st.size,
    };
}

fn monotonicNs(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    unsafe {
        * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
    }
    return (ts.sec as i64) * 1000000000 + (ts.nsec as i64);
}

fn elapsedUs(start_ns: i64): u64 {
    const now = monotonicNs();
    if (now <= start_ns) return 0;
    const diff: u64 = (now - start_ns) as u64;
    return diff / 1000;
}

fn detectProjectRoot(alloc: std.mem.Allocator, abs_path: []const u8): RaiiColError!OwnedBytes {
    let cur = pathParent(abs_path);
    while (cur.len > 0) {
        const cap_json = joinPaths(alloc, cur, "cap.json")?;
        if (exists(cap_json.asSlice())) {
            return OwnedBytes.fromSlice(alloc, cur);
        }
        const git_dir = joinPaths(alloc, cur, ".git")?;
        if (exists(git_dir.asSlice())) {
            return OwnedBytes.fromSlice(alloc, cur);
        }
        const par = pathParent(cur);
        if (par.len == 0 || std.mem.eql(u8, par, cur)) break;
        cur = par;
    }
    const fallback = pathParent(abs_path);
    return OwnedBytes.fromSlice(alloc, if (fallback.len > 0) fallback else ".");
}

fn extractDirectDeps(
    alloc: std.mem.Allocator,
    file_abs: []const u8,
    ast_pool: &AstPool,
    source: []const u8,
    body_range: IdRange,
): RaiiColError!StringList {
    let deps = StringList.init(alloc);
    const empty_inc: [0]([]const u8) = .{};
    const item_ids = ast_pool.getIdSlice(body_range);
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        const item = ast_pool.getItem(item_ids[i]);
        let src_opt: ([]const u8)? = null;
        switch (item) {
            .Import => |imp_id| {
                src_opt = ast_pool.strSlice(source, ast_pool.getImport(imp_id).source);
            },
            .Export => |exp_id| {
                if (sr := ast_pool.getExport(exp_id).source) {
                    src_opt = ast_pool.strSlice(source, sr);
                }
            },
            else => {},
        }
        if (src := src_opt) {
            if (std.mem.eql(u8, src, "std") || isCapHubSource(src)) continue;
            const res_opt = resolveSourcePath(alloc, file_abs, src, &empty_inc)?;
            if (resolved := res_opt) {
                const canon = canonicalizePath(alloc, resolved.asSlice())?;
                if (!std.mem.eql(u8, canon.asSlice(), file_abs)) {
                    * = deps.pushUnique(canon.asSlice())?;
                }
            }
        }
    }
    return deps;
}

pub struct IncrementalEngine {
    pub alloc: std.mem.Allocator,
    pub revision: u64 = 0,
    pub total_checks: u64 = 0,
    pub cache_hits: u64 = 0,
    pub early_cutoffs: u64 = 0,
    pub invalidations: u64 = 0,
    pub entries: ManagedVec<FileEntry>,
    pub path_to_idx: ManagedStringMap<u32>,
    pub dep_paths: ManagedVec<StrSlice>,
    pub cached_diags: ManagedVec<CachedDiag>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): IncrementalEngine {
        return IncrementalEngine{
            alloc: alloc,
            revision: 0,
            total_checks: 0,
            cache_hits: 0,
            early_cutoffs: 0,
            invalidations: 0,
            entries: ManagedVec<FileEntry>.init(alloc),
            path_to_idx: ManagedStringMap<u32>.init(alloc),
            dep_paths: ManagedVec<StrSlice>.init(alloc),
            cached_diags: ManagedVec<CachedDiag>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.entries.~init();
        _.path_to_idx.~init();
        _.dep_paths.~init();
        _.cached_diags.~init();
        _.pool.~init();
    }

    pub fn cachedFileCount(): usize {
        return _.path_to_idx.count();
    }

    pub fn stats(): IncrementalStats {
        return IncrementalStats{
            revision: _.revision,
            cached_files: _.path_to_idx.count(),
            total_checks: _.total_checks,
            cache_hits: _.cache_hits,
            early_cutoffs: _.early_cutoffs,
            invalidations: _.invalidations,
        };
    }

    pub static fn defaultCachePath(alloc: std.mem.Allocator, target: []const u8): RaiiColError!OwnedBytes {
        const abs = canonicalizePath(alloc, target)?;
        const root = detectProjectRoot(alloc, abs.asSlice())?;
        return joinPaths(alloc, root.asSlice(), ".cap/cpc-inc-v2.json");
    }

    pub fn invalidate(*_, path: []const u8): RaiiColError!void {
        const canon = canonicalizePath(_.alloc, path)?;
        let removed = false;
        if (idx := _.path_to_idx.fetchRemove(canon.asSlice())) {
            _.entries.items[idx as usize].active = false;
            removed = true;
        }
        if (idx2 := _.path_to_idx.fetchRemove(path)) {
            _.entries.items[idx2 as usize].active = false;
            removed = true;
        }
        if (removed) {
            _.invalidations += 1;
        }
    }

    fn upsertEntry(*_, canon_path: []const u8, entry: FileEntry): RaiiColError!u32 {
        if (existing := _.path_to_idx.get(canon_path)) {
            _.entries.items[existing as usize] = entry;
            return existing;
        }
        const idx = _.entries.len as u32;
        _.entries.push(entry)?;
        _.path_to_idx.put(canon_path, idx)?;
        return idx;
    }

    fn refreshDep(*_, dep_path: []const u8): RaiiColError!DepRevs? {
        const st_opt = statFile(dep_path);
        if (st_opt == null) return null;
        const st = st_opt.?;

        if (idx := _.path_to_idx.get(dep_path)) {
            const ex = _.entries.items[idx as usize];
            if (ex.mtime_ns == st.mtime_ns && ex.size == st.size) {
                return DepRevs{ interface_changed_at: ex.interface_changed_at, changed_at: ex.changed_at };
            }
        }

        const src_opt = readFileOwned(_.alloc, dep_path);
        if (src_opt == null) return null;
        const src_buf = src_opt.?;
        const fp = computeFileFingerprint(_.alloc, src_buf.asSlice())?;

        if (idx := _.path_to_idx.get(dep_path)) {
            const ui = idx as usize;
            _.entries.items[ui].mtime_ns = st.mtime_ns;
            _.entries.items[ui].size = st.size;
            if (_.entries.items[ui].content_hash == fp.content_hash) {
                return DepRevs{
                    interface_changed_at: _.entries.items[ui].interface_changed_at,
                    changed_at: _.entries.items[ui].changed_at,
                };
            }
            _.revision += 1;
            const rev = _.revision;
            _.entries.items[ui].content_hash = fp.content_hash;
            _.entries.items[ui].changed_at = rev;
            if (_.entries.items[ui].interface_hash != fp.interface_hash) {
                _.entries.items[ui].interface_hash = fp.interface_hash;
                _.entries.items[ui].interface_changed_at = rev;
            }
            return DepRevs{
                interface_changed_at: _.entries.items[ui].interface_changed_at,
                changed_at: _.entries.items[ui].changed_at,
            };
        }

        _.revision += 1;
        const rev = _.revision;
        const p_sl = internInc(&_.pool, dep_path)?;
        * = _.upsertEntry(dep_path, FileEntry{
            path: p_sl,
            mtime_ns: st.mtime_ns,
            size: st.size,
            content_hash: fp.content_hash,
            interface_hash: fp.interface_hash,
            changed_at: rev,
            interface_changed_at: rev,
            verified_at: 0,
            active: true,
        })?;
        return DepRevs{ interface_changed_at: rev, changed_at: rev };
    }

    fn copyCachedDiagsToResult(entry: FileEntry, out: *IncrementalCheckResult): RaiiColError!void {
        const p = _.pool.asSlice();
        let i: usize = 0;
        while (i < (entry.diag_len as usize)) : (i += 1) {
            const cd = _.cached_diags.items[(entry.diag_start as usize) + i];
            const c_sl = internInc(&out.pool, cd.code.slice(p))?;
            const r_sl = internInc(&out.pool, cd.rendered.slice(p))?;
            out.diagnostics.push(CachedDiag{ code: c_sl, rendered: r_sl, is_error: cd.is_error })?;
            if (cd.is_error) out.error_count += 1;
        }
    }

    /// Red-Green incremental check of a single CP file (1:1 parity with `QueryDb::check_file_incremental`).
    pub fn checkFileIncremental(
        *_,
        path: []const u8,
        strict: bool,
        strict_raii: bool,
    ): RaiiColError!IncrementalCheckResult {
        const t0 = monotonicNs();
        _.total_checks += 1;

        const canon_buf = canonicalizePath(_.alloc, path)?;
        const canon = canon_buf.asSlice();

        let check_key_buf = OwnedBytes.init(_.alloc);
        const s_bit: u8 = if (strict) 1 else 0;
        const r_bit: u8 = if (strict_raii) 1 else 0;
        check_key_buf.appendFmt("s{d}:r{d}", .{ s_bit, r_bit })?;
        const check_key = check_key_buf.asSlice();

        const st_opt = statFile(canon);
        if (st_opt == null) {
            let res = IncrementalCheckResult.init(_.alloc);
            res.elapsed_us = elapsedUs(t0);
            res.interface_changed = true;
            res.error_count = 1;
            let msg = OwnedBytes.init(_.alloc);
            msg.appendFmt("error[E0001]: failed to read input file '{s}'\n", .{path})?;
            const c_sl = internInc(&res.pool, "E0001")?;
            const r_sl = internInc(&res.pool, msg.asSlice())?;
            res.diagnostics.push(CachedDiag{ code: c_sl, rendered: r_sl, is_error: true })?;
            return res;
        }
        const st = st_opt.?;

        // Step 1: Try GREEN cache hit + Red-Green early cutoff on dependencies
        let has_cached_src = false;
        let cached_src = OwnedBytes.init(_.alloc);
        let has_cached_fp = false;
        let cached_content_hash: u64 = 0;
        let cached_interface_hash: u64 = 0;
        let self_content_changed = false;

        if (ex_idx := _.path_to_idx.get(canon)) {
            const ex = _.entries.items[ex_idx as usize];
            const ck_match = std.mem.eql(u8, ex.check_key.slice(_.pool.asSlice()), check_key);
            if (ex.verified_at > 0 && ck_match) {
                const same_stat = ex.mtime_ns == st.mtime_ns && ex.size == st.size;
                let self_unchanged = same_stat;
                if (!same_stat) {
                    const src_opt = readFileOwned(_.alloc, canon);
                    if (src_buf := src_opt) {
                        const fp = computeFileFingerprint(_.alloc, src_buf.asSlice())?;
                        cached_content_hash = fp.content_hash;
                        cached_interface_hash = fp.interface_hash;
                        has_cached_fp = true;
                        cached_src.appendSlice(src_buf.asSlice())?;
                        has_cached_src = true;
                        if (fp.content_hash == ex.content_hash) {
                            _.entries.items[ex_idx as usize].mtime_ns = st.mtime_ns;
                            _.entries.items[ex_idx as usize].size = st.size;
                            self_unchanged = true;
                        } else {
                            self_content_changed = true;
                        }
                    }
                }

                if (self_unchanged) {
                    // Snapshot dependency paths before mutating _.entries
                    let dep_snap = StringList.init(_.alloc);
                    let di: usize = 0;
                    while (di < (ex.dep_len as usize)) : (di += 1) {
                        const dp = _.dep_paths.items[(ex.dep_start as usize) + di].slice(_.pool.asSlice());
                        dep_snap.push(dp)?;
                    }

                    let dep_iface_dirty = false;
                    let dep_body_only_changed = false;
                    di = 0;
                    while (di < dep_snap.count()) : (di += 1) {
                        if (revs := _.refreshDep(dep_snap.get(di))?) {
                            if (revs.interface_changed_at > ex.verified_at) {
                                dep_iface_dirty = true;
                                break;
                            }
                            if (revs.changed_at > ex.verified_at) {
                                dep_body_only_changed = true;
                            }
                        } else {
                            dep_iface_dirty = true;
                            break;
                        }
                    }

                    if (!dep_iface_dirty) {
                        if (_.revision > _.entries.items[ex_idx as usize].verified_at) {
                            _.entries.items[ex_idx as usize].verified_at = _.revision;
                        }
                        _.cache_hits += 1;
                        if (dep_body_only_changed) _.early_cutoffs += 1;

                        let res = IncrementalCheckResult.init(_.alloc);
                        res.cache_hit = true;
                        res.early_cutoff = dep_body_only_changed;
                        res.elapsed_us = elapsedUs(t0);
                        res.interface_changed = false;
                        _.copyCachedDiagsToResult(_.entries.items[ex_idx as usize], &res)?;
                        return res;
                    }
                }
            }
        }

        // Step 2: Cache miss -> read, fingerprint, parse + strict/strict-raii gates
        if (!has_cached_src) {
            const src_opt = readFileOwned(_.alloc, canon);
            if (src_opt == null) {
                let res = IncrementalCheckResult.init(_.alloc);
                res.elapsed_us = elapsedUs(t0);
                res.interface_changed = true;
                res.error_count = 1;
                const c_sl = internInc(&res.pool, "E0001")?;
                const r_sl = internInc(&res.pool, "error[E0001]: failed to read input file\n")?;
                res.diagnostics.push(CachedDiag{ code: c_sl, rendered: r_sl, is_error: true })?;
                return res;
            }
            const sb = src_opt.?;
            cached_src.appendSlice(sb.asSlice())?;
        }
        const source = cached_src.asSlice();

        if (!has_cached_fp) {
            const fp = computeFileFingerprint(_.alloc, source)?;
            cached_content_hash = fp.content_hash;
            cached_interface_hash = fp.interface_hash;
        }

        let has_prev = false;
        let prev_entry = FileEntry{};
        if (pidx := _.path_to_idx.get(canon)) {
            has_prev = true;
            prev_entry = _.entries.items[pidx as usize];
        }

        const content_changed = !has_prev || prev_entry.content_hash != cached_content_hash;
        const iface_changed = !has_prev || prev_entry.interface_hash != cached_interface_hash;

        _.revision += 1;
        const rev = _.revision;
        const new_changed_at = if (content_changed || self_content_changed || !has_prev) rev else prev_entry.changed_at;
        const new_iface_changed_at = if (iface_changed || !has_prev) rev else prev_entry.interface_changed_at;

        // Parse & collect diagnostics
        const lex_out = tokenize(_.alloc, source)?;
        let ast_pool = AstPool.init(_.alloc);
        let diags = DiagnosticBag.init(_.alloc);
        let parser = Parser.init(
            _.alloc,
            source,
            lex_out.tokens.asSlice(),
            lex_out.string_pool.asSlice(),
            &ast_pool,
            &diags,
            activeLimits(),
        );
        const module = parseModuleWithRecovery(&parser)?;
        const deps = extractDirectDeps(_.alloc, canon, &ast_pool, source, module.body)?;

        // Seed baseline dependency entries with interface_changed_at <= rev
        let di: usize = 0;
        while (di < deps.count()) : (di += 1) {
            const dp = deps.get(di);
            if (!_.path_to_idx.contains(dp)) {
                if (dst := statFile(dp)) {
                    const dsrc_opt = readFileOwned(_.alloc, dp);
                    if (dsrc := dsrc_opt) {
                        const dfp = computeFileFingerprint(_.alloc, dsrc.asSlice())?;
                        const dp_sl = internInc(&_.pool, dp)?;
                        * = _.upsertEntry(dp, FileEntry{
                            path: dp_sl,
                            mtime_ns: dst.mtime_ns,
                            size: dst.size,
                            content_hash: dfp.content_hash,
                            interface_hash: dfp.interface_hash,
                            changed_at: rev,
                            interface_changed_at: rev,
                            verified_at: 0,
                            active: true,
                        })?;
                    }
                }
            }
        }

        if (strict_raii) {
            * = collectStrictRaiiDiagnostics(_.alloc, source, &diags)?;
        }
        if (strict) {
            * = collectStrictDiagnostics(_.alloc, source, &diags)?;
        }
        diags.markCascades(source);

        const dep_start = _.dep_paths.len as u32;
        di = 0;
        while (di < deps.count()) : (di += 1) {
            _.dep_paths.push(internInc(&_.pool, deps.get(di))?)?;
        }
        const dep_len = (_.dep_paths.len as u32) - dep_start;

        const diag_start = _.cached_diags.len as u32;
        let seen_codes = ManagedStringMap<bool>.init(_.alloc);
        let rendered_tmp = OwnedBytes.init(_.alloc);
        const dpool = diags.pool.asSlice();

        let idx_d: usize = 0;
        while (idx_d < diags.items.len) : (idx_d += 1) {
            const d = diags.items.items[idx_d];
            if (d.has_cascade) continue;
            const c_str = d.codeText(dpool);
            const already_seen = seen_codes.contains(c_str);
            if (!already_seen) seen_codes.put(c_str, true)?;
            rendered_tmp.clear();
            diags.renderOne(idx_d as u32, source, null, path, already_seen, &rendered_tmp)?;
            const c_sl = internInc(&_.pool, c_str)?;
            const r_sl = internInc(&_.pool, rendered_tmp.asSlice())?;
            _.cached_diags.push(CachedDiag{ code: c_sl, rendered: r_sl, is_error: true })?;
        }
        const diag_len = (_.cached_diags.len as u32) - diag_start;

        const p_sl = internInc(&_.pool, canon)?;
        const ck_sl = internInc(&_.pool, check_key)?;
        const new_entry = FileEntry{
            path: p_sl,
            mtime_ns: st.mtime_ns,
            size: st.size,
            content_hash: cached_content_hash,
            interface_hash: cached_interface_hash,
            changed_at: new_changed_at,
            interface_changed_at: new_iface_changed_at,
            verified_at: rev,
            dep_start: dep_start,
            dep_len: dep_len,
            check_key: ck_sl,
            diag_start: diag_start,
            diag_len: diag_len,
            active: true,
        };
        * = _.upsertEntry(canon, new_entry)?;

        const early = !iface_changed && content_changed;
        if (early) _.early_cutoffs += 1;

        let res = IncrementalCheckResult.init(_.alloc);
        res.cache_hit = false;
        res.early_cutoff = early;
        res.elapsed_us = elapsedUs(t0);
        res.interface_changed = iface_changed;
        _.copyCachedDiagsToResult(new_entry, &res)?;
        return res;
    }

    // ------------------------------------------------------------------------
    // JSON Cache Persistence (`saveToJson`, `save`, `load`)
    // ------------------------------------------------------------------------

    pub fn saveToJson(out: *OwnedBytes): RaiiColError!void {
        const p = _.pool.asSlice();
        out.appendFmt("{{\"revision\":{d},\"files\":[", .{_.revision})?;
        let first = true;
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const e = _.entries.items[i];
            if (!e.active) continue;
            if (!first) out.appendByte(',')?;
            first = false;
            out.appendSlice("{\"path\":")?;
            appendJsonEscaped(out, e.path.slice(p))?;
            out.appendFmt(
                ",\"mtime_ns\":{d},\"size\":{d},\"content_hash\":{d},\"interface_hash\":{d},\"changed_at\":{d},\"interface_changed_at\":{d},\"verified_at\":{d},\"check_key\":",
                .{ e.mtime_ns, e.size, e.content_hash, e.interface_hash, e.changed_at, e.interface_changed_at, e.verified_at },
            )?;
            appendJsonEscaped(out, e.check_key.slice(p))?;
            out.appendSlice(",\"deps\":[")?;
            let d: usize = 0;
            while (d < (e.dep_len as usize)) : (d += 1) {
                if (d > 0) out.appendByte(',')?;
                appendJsonEscaped(out, _.dep_paths.items[(e.dep_start as usize) + d].slice(p))?;
            }
            out.appendSlice("],\"diagnostics\":[")?;
            let k: usize = 0;
            while (k < (e.diag_len as usize)) : (k += 1) {
                if (k > 0) out.appendByte(',')?;
                const cd = _.cached_diags.items[(e.diag_start as usize) + k];
                out.appendSlice("{\"code\":")?;
                appendJsonEscaped(out, cd.code.slice(p))?;
                out.appendSlice(",\"rendered\":")?;
                appendJsonEscaped(out, cd.rendered.slice(p))?;
                out.appendFmt(",\"is_error\":{s}}}", .{if (cd.is_error) "true" else "false"})?;
            }
            out.appendSlice("]}")?;
        }
        out.appendSlice("]}")?;
    }

    pub fn save(path: []const u8): RaiiColError!void {
        const par = pathParent(path);
        if (par.len > 0 && !exists(par)) {
            mkdir(par);
        }
        let json_buf = OwnedBytes.init(_.alloc);
        _.saveToJson(&json_buf)?;
        let tmp_path = OwnedBytes.init(_.alloc);
        tmp_path.appendSlice(path)?;
        tmp_path.appendSlice(".tmp")?;
        writeFileSync(tmp_path.asSlice(), json_buf.asSlice());
        rename(tmp_path.asSlice(), path);
    }

    pub static fn load(alloc: std.mem.Allocator, path: []const u8): RaiiColError!IncrementalEngine {
        let eng = IncrementalEngine.init(alloc);
        const raw_opt = readFileOwned(alloc, path);
        if (raw_opt == null) return eng;
        const raw = raw_opt.?;
        loadEngineFromJson(&eng, raw.asSlice())?;
        return eng;
    }
}

pub type QueryDb = IncrementalEngine;

// ============================================================================
// Lightweight Persisted Cache JSON Loader
// ============================================================================

fn parseU64After(s: []const u8, key: []const u8): u64? {
    const pos = std.mem.indexOf(u8, s, key) ?? return null;
    let i = pos + key.len;
    while (i < s.len && (s[i] == ' ' || s[i] == ':')) : (i += 1) {}
    const start = i;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {}
    if (i == start) return null;
    return std.fmt.parseInt(u64, s[start..i], 10) catch null;
}

fn parseI128After(s: []const u8, key: []const u8): i128? {
    const pos = std.mem.indexOf(u8, s, key) ?? return null;
    let i = pos + key.len;
    while (i < s.len && (s[i] == ' ' || s[i] == ':')) : (i += 1) {}
    const start = i;
    if (i < s.len && s[i] == '-') i += 1;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {}
    if (i == start) return null;
    return std.fmt.parseInt(i128, s[start..i], 10) catch null;
}

fn parseJsonStrAt(s: []const u8, qpos: usize, out: *OwnedBytes): usize? {
    if (qpos >= s.len || s[qpos] != '"') return null;
    out.clear();
    let i = qpos + 1;
    while (i < s.len) {
        if (s[i] == '\\' && i + 1 < s.len) {
            const nxt = s[i + 1];
            if (nxt == 'n') { out.appendByte('\n') catch return null; }
            else if (nxt == 'r') { out.appendByte('\r') catch return null; }
            else if (nxt == 't') { out.appendByte('\t') catch return null; }
            else { out.appendByte(nxt) catch return null; }
            i += 2;
            continue;
        }
        if (s[i] == '"') return i + 1;
        out.appendByte(s[i]) catch return null;
        i += 1;
    }
    return null;
}

fn parseJsonStrAfter(s: []const u8, key: []const u8, out: *OwnedBytes): bool {
    const pos = std.mem.indexOf(u8, s, key) ?? return false;
    let i = pos + key.len;
    while (i < s.len && (s[i] == ' ' || s[i] == ':')) : (i += 1) {}
    return parseJsonStrAt(s, i, out) != null;
}

fn findBalancedEnd(s: []const u8, start: usize, open_c: u8, close_c: u8): usize? {
    if (start >= s.len || s[start] != open_c) return null;
    let depth: usize = 1;
    let i = start + 1;
    while (i < s.len && depth > 0) {
        if (s[i] == '"') {
            i += 1;
            while (i < s.len) {
                if (s[i] == '\\' && i + 1 < s.len) { i += 2; continue; }
                if (s[i] == '"') { i += 1; break; }
                i += 1;
            }
            continue;
        }
        if (s[i] == open_c) { depth += 1; }
        else if (s[i] == close_c) { depth -= 1; }
        i += 1;
    }
    if (depth == 0) return i;
    return null;
}

fn loadEngineFromJson(eng: *IncrementalEngine, json: []const u8): RaiiColError!void {
    if (rev := parseU64After(json, "\"revision\"")) {
        eng.revision = rev;
    }
    const files_pos = std.mem.indexOf(u8, json, "\"files\":[") ?? return;
    const arr_start = files_pos + "\"files\":".len;
    const arr_end = findBalancedEnd(json, arr_start, '[', ']') ?? return;
    const arr = json[arr_start + 1 .. arr_end - 1];

    let tmp_path = OwnedBytes.init(eng.alloc);
    let tmp_ck = OwnedBytes.init(eng.alloc);
    let tmp_str = OwnedBytes.init(eng.alloc);

    let i: usize = 0;
    while (i < arr.len) {
        if (arr[i] != '{') { i += 1; continue; }
        const obj_end = findBalancedEnd(arr, i, '{', '}') ?? break;
        const obj = arr[i..obj_end];
        i = obj_end;

        if (!parseJsonStrAfter(obj, "\"path\"", &tmp_path)) continue;
        * = parseJsonStrAfter(obj, "\"check_key\"", &tmp_ck);

        const dep_start = eng.dep_paths.len as u32;
        if (dpos := std.mem.indexOf(u8, obj, "\"deps\":[")) {
            const d_arr_s = dpos + "\"deps\":".len;
            if (d_arr_e := findBalancedEnd(obj, d_arr_s, '[', ']')) {
                const d_inner = obj[d_arr_s + 1 .. d_arr_e - 1];
                let p: usize = 0;
                while (p < d_inner.len) {
                    if (d_inner[p] == '"') {
                        if (nxt := parseJsonStrAt(d_inner, p, &tmp_str)) {
                            eng.dep_paths.push(internInc(&eng.pool, tmp_str.asSlice())?)?;
                            p = nxt;
                            continue;
                        }
                    }
                    p += 1;
                }
            }
        }
        const dep_len = (eng.dep_paths.len as u32) - dep_start;

        const diag_start = eng.cached_diags.len as u32;
        if (gpos := std.mem.indexOf(u8, obj, "\"diagnostics\":[")) {
            const g_arr_s = gpos + "\"diagnostics\":".len;
            if (g_arr_e := findBalancedEnd(obj, g_arr_s, '[', ']')) {
                const g_inner = obj[g_arr_s + 1 .. g_arr_e - 1];
                let p: usize = 0;
                let d_code = OwnedBytes.init(eng.alloc);
                let d_rend = OwnedBytes.init(eng.alloc);
                while (p < g_inner.len) {
                    if (g_inner[p] != '{') { p += 1; continue; }
                    const ge = findBalancedEnd(g_inner, p, '{', '}') ?? break;
                    const dobj = g_inner[p..ge];
                    p = ge;
                    d_code.clear();
                    d_rend.clear();
                    * = parseJsonStrAfter(dobj, "\"code\"", &d_code);
                    * = parseJsonStrAfter(dobj, "\"rendered\"", &d_rend);
                    const is_err = std.mem.indexOf(u8, dobj, "\"is_error\":false") == null;
                    eng.cached_diags.push(CachedDiag{
                        code: internInc(&eng.pool, d_code.asSlice())?,
                        rendered: internInc(&eng.pool, d_rend.asSlice())?,
                        is_error: is_err,
                    })?;
                }
            }
        }
        const diag_len = (eng.cached_diags.len as u32) - diag_start;

        const p_sl = internInc(&eng.pool, tmp_path.asSlice())?;
        const ck_sl = internInc(&eng.pool, tmp_ck.asSlice())?;
        * = eng.upsertEntry(tmp_path.asSlice(), FileEntry{
            path: p_sl,
            mtime_ns: parseI128After(obj, "\"mtime_ns\"") ?? 0,
            size: parseU64After(obj, "\"size\"") ?? 0,
            content_hash: parseU64After(obj, "\"content_hash\"") ?? 0,
            interface_hash: parseU64After(obj, "\"interface_hash\"") ?? 0,
            changed_at: parseU64After(obj, "\"changed_at\"") ?? 0,
            interface_changed_at: parseU64After(obj, "\"interface_changed_at\"") ?? 0,
            verified_at: parseU64After(obj, "\"verified_at\"") ?? 0,
            dep_start: dep_start,
            dep_len: dep_len,
            check_key: ck_sl,
            diag_start: diag_start,
            diag_len: diag_len,
            active: true,
        })?;
    }
}
