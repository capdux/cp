// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Git Index (DIRC v2/v3) binary parser/writer, Tree<->Index conversion, and Transport/URL-rewrite config resolution.
// Ported from `src/repository/{index,graph,config/transport}.rs`.

const std = @import("std");
import { exists as fsExists } from "cap:fs";
import { fsReadFileSync, fsWriteFileSync } from "./types.cp";
import {
    Kind as HashKind,
    ObjectId,
    Hasher,
    hasher,
} from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
} from "./types.cp";
import {
    Tree,
    TreeEntryMode,
    TreeEditor,
    traverseTree,
} from "./object_tree.cp";
import {
    ProtocolVersion,
    SshVariant,
    parseProtocolVersion,
    parseSshVariant,
    parseConfigBool,
    parseConfigUint,
} from "./config_tree.cp";
import { Snapshot } from "./config_snapshot.cp";
import { repoIndexPath } from "./repository_core.cp";

// ---------------------------------------------------------------------------
// Git Index (DIRC v2/v3) Data Model
// ---------------------------------------------------------------------------

pub enum IndexStage {
    Unconflicted,
    Base,
    Ours,
    Theirs,

    pub fn asU2() -> u16 {
        return switch (_) {
            .Unconflicted => 0,
            .Base => 1,
            .Ours => 2,
            .Theirs => 3,
        };
    }

    pub static fn fromU2(v: u16) -> IndexStage {
        return switch (v & 3) {
            0 => IndexStage.Unconflicted,
            1 => IndexStage.Base,
            2 => IndexStage.Ours,
            else => IndexStage.Theirs,
        };
    }
}

pub struct IndexStat {
    pub ctime_sec: u32,
    pub ctime_nsec: u32,
    pub mtime_sec: u32,
    pub mtime_nsec: u32,
    pub dev: u32,
    pub ino: u32,
    pub uid: u32,
    pub gid: u32,
    pub file_size: u32,

    pub static fn zero() -> IndexStat {
        return IndexStat{
            ctime_sec: 0,
            ctime_nsec: 0,
            mtime_sec: 0,
            mtime_nsec: 0,
            dev: 0,
            ino: 0,
            uid: 0,
            gid: 0,
            file_size: 0,
        };
    }
}

pub struct IndexEntry {
    pub stat: IndexStat,
    pub mode: TreeEntryMode,
    pub oid: ObjectId,
    pub stage: IndexStage,
    pub assume_valid: bool,
    pub intent_to_add: bool,
    pub skip_worktree: bool,
    pub path: []u8,

    pub fn isConflicted() -> bool {
        return _.stage != IndexStage.Unconflicted;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.path);
        _.path = emptyU8Slice();
    }
}

pub struct IndexFile {
    pub version: u32,
    pub hash_kind: HashKind,
    pub entries: GixList<IndexEntry>,

    pub static fn empty(hash_kind: HashKind) -> IndexFile {
        return IndexFile{
            version: 2,
            hash_kind: hash_kind,
            entries: GixList<IndexEntry>.empty(),
        };
    }

    pub fn len() -> usize {
        return _.entries.len();
    }

    pub fn isEmpty() -> bool {
        return _.entries.isEmpty();
    }

    pub fn findEntry(rel_path: []const u8) -> IndexEntry? {
        for (e of _.entries.slice()) {
            if (eqBytes(e.path, rel_path) and e.stage == IndexStage.Unconflicted) return e;
        }
        return null;
    }

    pub fn hasConflicts() -> bool {
        for (e of _.entries.slice()) {
            if (e.isConflicted()) return true;
        }
        return false;
    }

    pub fn upsert(*_, allocator: std.mem.Allocator, rel_path: []const u8, mode: TreeEntryMode, oid: ObjectId, stage: IndexStage) -> GixError {
        let i: usize = 0;
        while (i < _.entries.len_val) : (i += 1) {
            if (eqBytes(_.entries.ptr[i].path, rel_path) and _.entries.ptr[i].stage == stage) {
                _.entries.ptr[i].mode = mode;
                _.entries.ptr[i].oid = oid;
                return GixError.ok();
            }
        }
        const pdup = dupBytes(allocator, rel_path) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
        if (!_.entries.append(allocator, IndexEntry{
            stat: IndexStat.zero(),
            mode: mode,
            oid: oid,
            stage: stage,
            assume_valid: false,
            intent_to_add: false,
            skip_worktree: false,
            path: pdup,
        })) {
            unsafe { allocator.free(pdup); }
            return GixError.make(GixErrorKind.OutOfMemory, "oom");
        }
        return GixError.ok();
    }

    pub fn remove(*_, allocator: std.mem.Allocator, rel_path: []const u8) -> bool {
        let removed = false;
        let i: usize = 0;
        while (i < _.entries.len_val) {
            if (eqBytes(_.entries.ptr[i].path, rel_path)) {
                _.entries.ptr[i].deinit(allocator);
                let j = i;
                while (j + 1 < _.entries.len_val) : (j += 1) {
                    _.entries.ptr[j] = _.entries.ptr[j + 1];
                }
                _.entries.len_val -= 1;
                removed = true;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn sortEntries(*_) {
        let i: usize = 1;
        while (i < _.entries.len_val) : (i += 1) {
            const key = _.entries.ptr[i];
            let j: usize = i;
            while (j > 0) {
                const prev = _.entries.ptr[j - 1];
                const cmp = std.mem.order(u8, prev.path, key.path);
                const greater = cmp == .gt or (cmp == .eq and prev.stage.asU2() > key.stage.asU2());
                if (greater) {
                    _.entries.ptr[j] = prev;
                    j -= 1;
                } else {
                    break;
                }
            }
            _.entries.ptr[j] = key;
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.len()) {
            _.entries.ptr[i].deinit(allocator);
            i += 1;
        }
        _.entries.deinit(allocator);
    }
}

// ---------------------------------------------------------------------------
// Binary DIRC Parser & Encoder
// ---------------------------------------------------------------------------

fn readBeU32(data: []const u8, off: usize) -> u32 {
    return (@as(u32, data[off]) << 24) |
        (@as(u32, data[off + 1]) << 16) |
        (@as(u32, data[off + 2]) << 8) |
        @as(u32, data[off + 3]);
}

fn readBeU16(data: []const u8, off: usize) -> u16 {
    return (@as(u16, data[off]) << 8) | @as(u16, data[off + 1]);
}

fn appendBeU32(allocator: std.mem.Allocator, buf: *ByteBuf, v: u32) -> bool {
    const bytes: [4]u8 = [
        @truncate(v >> 24),
        @truncate(v >> 16),
        @truncate(v >> 8),
        @truncate(v),
    ];
    return buf.appendSlice(allocator, &bytes);
}

fn appendBeU16(allocator: std.mem.Allocator, buf: *ByteBuf, v: u16) -> bool {
    const bytes: [2]u8 = [
        @truncate(v >> 8),
        @truncate(v),
    ];
    return buf.appendSlice(allocator, &bytes);
}

fn modeFromRawU32(raw: u32) -> TreeEntryMode {
    const masked = raw & 0o170777;
    if ((masked & 0o170000) == 0o160000) return TreeEntryMode.Commit;
    if ((masked & 0o170000) == 0o120000) return TreeEntryMode.Link;
    if ((masked & 0o170000) == 0o040000) return TreeEntryMode.Tree;
    if ((masked & 0o000111) != 0) return TreeEntryMode.BlobExecutable;
    return TreeEntryMode.Blob;
}

/// Parse a Git binary `.git/index` file (DIRC v2/v3).
pub fn parseIndexBytes(
    allocator: std.mem.Allocator,
    data: []const u8,
    hash_kind: HashKind,
) -> IndexOpsIndexRes1 {
    const hash_len: usize = if (hash_kind == HashKind.Sha256) 32 else 20;
    if (data.len < 12 + hash_len) {
        return .{ index: null, err: GixError.make(GixErrorKind.InvalidObject, "index file truncated") };
    }
    if (!eqBytes(data[0..4], "DIRC")) {
        return .{ index: null, err: GixError.make(GixErrorKind.InvalidObject, "invalid index magic (expected DIRC)") };
    }
    const version = readBeU32(data, 4);
    if (version < 2 or version > 3) {
        return .{ index: null, err: GixError.make(GixErrorKind.UnsupportedFormat, "unsupported index version") };
    }
    const count = readBeU32(data, 8);

    let idx = IndexFile{
        version: version,
        hash_kind: hash_kind,
        entries: GixList<IndexEntry>.empty(),
    };

    let pos: usize = 12;
    let i: u32 = 0;
    while (i < count) : (i += 1) {
        const entry_start = pos;
        const fixed_size = 40 + hash_len + 2;
        if (pos + fixed_size > data.len) {
            idx.deinit(allocator);
            return .{ index: null, err: GixError.make(GixErrorKind.InvalidObject, "truncated index entry") };
        }
        const stat = IndexStat{
            ctime_sec: readBeU32(data, pos),
            ctime_nsec: readBeU32(data, pos + 4),
            mtime_sec: readBeU32(data, pos + 8),
            mtime_nsec: readBeU32(data, pos + 12),
            dev: readBeU32(data, pos + 16),
            ino: readBeU32(data, pos + 20),
            uid: readBeU32(data, pos + 28),
            gid: readBeU32(data, pos + 32),
            file_size: readBeU32(data, pos + 36),
        };
        const raw_mode = readBeU32(data, pos + 24);
        const mode = modeFromRawU32(raw_mode);
        const oid = ObjectId.tryFromBytes(data[pos + 40 .. pos + 40 + hash_len]) orelse {
            idx.deinit(allocator);
            return .{ index: null, err: GixError.make(GixErrorKind.InvalidObject, "invalid index entry oid") };
        };
        const flags = readBeU16(data, pos + 40 + hash_len);
        const assume_valid = (flags & 0x8000) != 0;
        const has_extended = (flags & 0x4000) != 0;
        const stage = IndexStage.fromU2((flags >> 12) & 3);
        pos += fixed_size;

        let intent_to_add = false;
        let skip_worktree = false;
        if (version >= 3 and has_extended) {
            if (pos + 2 > data.len) {
                idx.deinit(allocator);
                return .{ index: null, err: GixError.make(GixErrorKind.InvalidObject, "truncated extended index flags") };
            }
            const ext = readBeU16(data, pos);
            skip_worktree = (ext & 0x4000) != 0;
            intent_to_add = (ext & 0x2000) != 0;
            pos += 2;
        }

        const nul_opt = std.mem.indexOfScalarPos(u8, data, pos, 0);
        if (nul_opt == null) {
            idx.deinit(allocator);
            return .{ index: null, err: GixError.make(GixErrorKind.InvalidObject, "unterminated index entry path") };
        }
        const nul = nul_opt orelse unreachable;
        const path_dup = dupBytes(allocator, data[pos..nul]) orelse {
            idx.deinit(allocator);
            return .{ index: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        };
        * = idx.entries.append(allocator, IndexEntry{
            stat: stat,
            mode: mode,
            oid: oid,
            stage: stage,
            assume_valid: assume_valid,
            intent_to_add: intent_to_add,
            skip_worktree: skip_worktree,
            path: path_dup,
        });

        // Advance past NUL + 8-byte alignment padding
        const raw_len = (nul + 1) - entry_start;
        const pad = (8 - (raw_len % 8)) % 8;
        pos = nul + 1 + pad;
    }

    return .{ index: idx, err: GixError.ok() };
}

/// Encode an `IndexFile` into canonical Git binary DIRC v2/v3 format with trailing SHA-1/SHA-256 checksum.
pub fn encodeIndexBytes(allocator: std.mem.Allocator, idx: *IndexFile) -> ([]u8)? {
    idx.sortEntries();
    let buf = ByteBuf.empty();

    let use_v3 = false;
    for (e of idx.entries.slice()) {
        if (e.intent_to_add or e.skip_worktree) {
            use_v3 = true;
            break;
        }
    }
    const ver: u32 = if (use_v3) 3 else 2;

    if (!buf.appendSlice(allocator, "DIRC")) { buf.deinit(allocator); return null; }
    if (!appendBeU32(allocator, &buf, ver)) { buf.deinit(allocator); return null; }
    if (!appendBeU32(allocator, &buf, @intCast(idx.entries.len()))) { buf.deinit(allocator); return null; }

    for (e of idx.entries.slice()) {
        const entry_start = buf.len();
        if (!appendBeU32(allocator, &buf, e.stat.ctime_sec)) { buf.deinit(allocator); return null; }
        if (!appendBeU32(allocator, &buf, e.stat.ctime_nsec)) { buf.deinit(allocator); return null; }
        if (!appendBeU32(allocator, &buf, e.stat.mtime_sec)) { buf.deinit(allocator); return null; }
        if (!appendBeU32(allocator, &buf, e.stat.mtime_nsec)) { buf.deinit(allocator); return null; }
        if (!appendBeU32(allocator, &buf, e.stat.dev)) { buf.deinit(allocator); return null; }
        if (!appendBeU32(allocator, &buf, e.stat.ino)) { buf.deinit(allocator); return null; }
        if (!appendBeU32(allocator, &buf, @as(u32, e.mode.rawBits()))) { buf.deinit(allocator); return null; }
        if (!appendBeU32(allocator, &buf, e.stat.uid)) { buf.deinit(allocator); return null; }
        if (!appendBeU32(allocator, &buf, e.stat.gid)) { buf.deinit(allocator); return null; }
        if (!appendBeU32(allocator, &buf, e.stat.file_size)) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, e.oid.asBytes())) { buf.deinit(allocator); return null; }

        const name_len_bits: u16 = if (e.path.len < 0x0FFF) @intCast(e.path.len) else 0x0FFF;
        const needs_ext = e.intent_to_add or e.skip_worktree;
        let flags: u16 = name_len_bits | (e.stage.asU2() << 12);
        if (e.assume_valid) flags |= 0x8000;
        if (needs_ext) flags |= 0x4000;
        if (!appendBeU16(allocator, &buf, flags)) { buf.deinit(allocator); return null; }

        if (needs_ext) {
            let ext: u16 = 0;
            if (e.skip_worktree) ext |= 0x4000;
            if (e.intent_to_add) ext |= 0x2000;
            if (!appendBeU16(allocator, &buf, ext)) { buf.deinit(allocator); return null; }
        }

        if (!buf.appendSlice(allocator, e.path)) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, 0)) { buf.deinit(allocator); return null; }

        const entry_len = buf.len() - entry_start;
        const pad = (8 - (entry_len % 8)) % 8;
        let p: usize = 0;
        while (p < pad) : (p += 1) {
            if (!buf.append(allocator, 0)) { buf.deinit(allocator); return null; }
        }
    }

    // Append trailing digest checksum
    let h = hasher(idx.hash_kind);
    h.update(buf.slice());
    const digest = h.finalize();
    if (!buf.appendSlice(allocator, digest.asBytes())) { buf.deinit(allocator); return null; }

    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

pub fn repoReadIndex(repo: *const Repository) -> IndexOpsIndexRes1 {
    const path = repoIndexPath(repo) orelse {
        return .{ index: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    defer { unsafe { repo.allocator.free(path); } }
    if (!fsExists(path)) {
        return .{ index: IndexFile.empty(repo.config.object_hash), err: GixError.ok() };
    }
    const bytes = fsReadFileSync(repo.allocator, path) catch {
        return .{ index: null, err: GixError.withDetail(GixErrorKind.IoError, "failed to read index", path) };
    };
    defer { unsafe { repo.allocator.free(bytes); } }
    return parseIndexBytes(repo.allocator, bytes, repo.config.object_hash);
}

pub fn repoWriteIndex(repo: *const Repository, idx: *IndexFile) -> GixError {
    const path = repoIndexPath(repo) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
    defer { unsafe { repo.allocator.free(path); } }
    const bytes = encodeIndexBytes(repo.allocator, idx) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
    defer { unsafe { repo.allocator.free(bytes); } }
    fsWriteFileSync(path, bytes) catch {
        return GixError.withDetail(GixErrorKind.IoError, "failed to write index", path);
    };
    return GixError.ok();
}

pub fn indexFromTree(tree: *const Tree) -> struct { index: IndexFile, err: GixError } {
    const alloc = tree.repo.allocator;
    let idx = IndexFile.empty(tree.repo.config.object_hash);
    const trav = traverseTree(tree, false);
    if (trav.err.isErr()) {
        let tr = trav.recorder;
        tr.deinit(alloc);
        return .{ index: idx, err: trav.err };
    }
    let rec = trav.recorder;
    defer rec.deinit(alloc);
    for (r of rec.records.slice()) {
        * = idx.upsert(alloc, r.path, r.mode, r.oid, IndexStage.Unconflicted);
    }
    idx.sortEntries();
    return .{ index: idx, err: GixError.ok() };
}

pub fn treeFromIndex(repo: *Repository, idx: *const IndexFile) -> IndexOpsIdRes2 {
    if (idx.hasConflicts()) {
        return .{ id: null, err: GixError.make(GixErrorKind.MergeConflict, "cannot write tree from index with unmerged entries") };
    }
    let editor = TreeEditor.empty(repo);
    defer editor.deinit();
    for (e of idx.entries.slice()) {
        const uerr = editor.upsert(e.path, e.mode, e.oid);
        if (uerr.isErr()) return .{ id: null, err: uerr };
    }
    return editor.write();
}

// ---------------------------------------------------------------------------
// Transport Config & URL Rewriting (`url.<base>.insteadOf`, `pushInsteadOf`)
// ---------------------------------------------------------------------------

pub struct UrlRewriteRule {
    pub replacement: []const u8,
    pub match_prefix: []const u8,
    pub push_only: bool,
}

/// Apply longest-prefix `url.<base>.insteadOf` (or `pushInsteadOf`) rewrite to `raw_url`.
pub fn rewriteUrl(
    repo: *const Repository,
    raw_url: []const u8,
    for_push: bool,
) -> ([]u8)? {
    let best_match_len: usize = 0;
    let best_base: ([]const u8)? = null;

    for (kv of repo.config_entries.slice()) {
        if (!eqIgnoreAsciiCase(kv.section, "url")) continue;
        const base = kv.subsection orelse continue;
        const is_instead = eqIgnoreAsciiCase(kv.key, "insteadOf");
        const is_push_instead = eqIgnoreAsciiCase(kv.key, "pushInsteadOf");
        if (!is_instead and !(for_push and is_push_instead)) continue;
        if (kv.value.len == 0) continue;
        if (startsWith(raw_url, kv.value) and kv.value.len > best_match_len) {
            best_match_len = kv.value.len;
            best_base = base;
        }
    }

    const replacement = best_base orelse return dupBytes(repo.allocator, raw_url);
    let buf = ByteBuf.empty();
    if (!buf.appendSlice(repo.allocator, replacement)) { buf.deinit(repo.allocator); return null; }
    if (!buf.appendSlice(repo.allocator, raw_url[best_match_len..])) { buf.deinit(repo.allocator); return null; }
    const out = dupBytes(repo.allocator, buf.slice());
    buf.deinit(repo.allocator);
    return out;
}

pub struct TransportConfig {
    pub protocol_version: ProtocolVersion,
    pub ssh_variant: SshVariant,
    pub ssh_command: ([]const u8)?,
    pub http_proxy: ([]const u8)?,
    pub http_ssl_verify: bool,
    pub http_user_agent: ([]const u8)?,
    pub http_follow_redirects: []const u8,
    pub http_post_buffer: u64,
}

pub fn resolveTransportConfig(repo: *const Repository) -> TransportConfig {
    const snap = Snapshot.fromRepo(repo);
    let proto = ProtocolVersion.V2;
    if (v := snap.string("protocol.version")) {
        if (pv := parseProtocolVersion(v)) proto = pv;
    }
    let ssh_var = SshVariant.Auto;
    if (v := snap.string("ssh.variant")) {
        if (sv := parseSshVariant(v)) ssh_var = sv;
    }
    let ssl_verify = true;
    if (v := snap.boolean("http.sslVerify")) ssl_verify = v;
    let post_buf: u64 = 1048576;
    if (v := snap.uinteger("http.postBuffer")) post_buf = v;

    return TransportConfig{
        protocol_version: proto,
        ssh_variant: ssh_var,
        ssh_command: snap.string("core.sshCommand"),
        http_proxy: snap.string("http.proxy"),
        http_ssl_verify: ssl_verify,
        http_user_agent: snap.string("http.userAgent"),
        http_follow_redirects: snap.stringOr("http.followRedirects", "initial"),
        http_post_buffer: post_buf,
    };
}

// Named result structs for optional fields
pub struct IndexOpsIndexRes1 {
    pub index: IndexFile?,
    pub err: GixError,
}

pub struct IndexOpsIdRes2 {
    pub id: ObjectId?,
    pub err: GixError,
}
