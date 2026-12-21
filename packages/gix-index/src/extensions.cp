// REUC, FSMN, LINK, UNTR index extensions and unified extension dispatcher (crates.io/gix-index@0.59.0)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { findByteInBytes } from "cap:bin";
import { Kind as HashKind, ObjectId } from "gix-hash";
import { EwahVec } from "gix-bitmap";
import {
    IndexError,
    IndexErrorKind,
    decodeVarInt,
    encodeVarInt,
    readBeU32,
    readBeU64,
    appendBeU32,
    appendBeU64,
    splitAtByteExclusive,
    parseOctalU32,
    appendOctalU32,
    sliceEql,
    emptyMutBytes,
} from "./version.cp";
import { Stat, Time } from "./entry.cp";
import {
    Signature,
    ExtensionIter,
    Tree,
    TREE_SIGNATURE,
    EOIE_SIGNATURE,
    IEOT_SIGNATURE,
    SPARSE_SIGNATURE,
    signatureEql,
    signatureIsMandatory,
} from "./extensions_tree.cp";

/// Signature of the `REUC` (Resolve Undo) extension.
pub const REUC_SIGNATURE: [4]u8 = [ 'R', 'E', 'U', 'C' ];

/// Signature of the `FSMN` (File System Monitor) extension.
pub const FSMN_SIGNATURE: [4]u8 = [ 'F', 'S', 'M', 'N' ];

/// Signature of the `link` (Split Index) mandatory extension.
pub const LINK_SIGNATURE: [4]u8 = [ 'l', 'i', 'n', 'k' ];

/// Signature of the `UNTR` (Untracked Cache) extension.
pub const UNTR_SIGNATURE: [4]u8 = [ 'U', 'N', 'T', 'R' ];

/// Result of decoding a 36-byte stat block (without `mode`, used by `UNTR`).
pub struct DecodedStat {
    pub stat: Stat,
    pub rest: []const u8,
}

/// Decode a 36-byte `UNTR` stat block (`ctime`, `mtime`, `dev`, `ino`, `uid`, `gid`, `size`).
pub fn decodeStat(data_in: []const u8): DecodedStat? {
    const r0 = readBeU32(data_in) ?? return null;
    const r1 = readBeU32(r0.rest) ?? return null;
    const r2 = readBeU32(r1.rest) ?? return null;
    const r3 = readBeU32(r2.rest) ?? return null;
    const r4 = readBeU32(r3.rest) ?? return null;
    const r5 = readBeU32(r4.rest) ?? return null;
    const r6 = readBeU32(r5.rest) ?? return null;
    const r7 = readBeU32(r6.rest) ?? return null;
    const r8 = readBeU32(r7.rest) ?? return null;
    return DecodedStat{
        stat: Stat{
            ctime: Time{ secs: r0.value, nsecs: r1.value },
            mtime: Time{ secs: r2.value, nsecs: r3.value },
            dev: r4.value,
            ino: r5.value,
            uid: r6.value,
            gid: r7.value,
            size: r8.value,
        },
        rest: r8.rest,
    };
}

/// Encode a 36-byte `UNTR` stat block to `out`.
pub fn writeStat(alloc: std.mem.Allocator, out: *std.ArrayList(u8), st: Stat): !void {
    try appendBeU32(alloc, out, st.ctime.secs);
    try appendBeU32(alloc, out, st.ctime.nsecs);
    try appendBeU32(alloc, out, st.mtime.secs);
    try appendBeU32(alloc, out, st.mtime.nsecs);
    try appendBeU32(alloc, out, st.dev);
    try appendBeU32(alloc, out, st.ino);
    try appendBeU32(alloc, out, st.uid);
    try appendBeU32(alloc, out, st.gid);
    try appendBeU32(alloc, out, st.size);
}

// ---------------------------------------------------------------------------
// REUC (Resolve Undo) extension
// ---------------------------------------------------------------------------

/// Mode and object ID for a recorded merge stage in `REUC`.
pub struct ResolveUndoStage {
    pub mode: u32,
    pub id: ObjectId,
}

/// One resolved conflict path recorded in `REUC` (stages: 0 = base, 1 = ours, 2 = theirs).
pub struct ResolveUndoPath {
    pub name: []u8,
    pub stages: [3]ResolveUndoStage?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        _.name = emptyMutBytes();
    }

    pub fn clone(alloc: std.mem.Allocator): !ResolveUndoPath {
        return ResolveUndoPath{
            name: try unsafe { alloc.dupe(u8, _.name) },
            stages: _.stages,
        };
    }
}

/// Collection of `REUC` entries.
pub struct ResolveUndo {
    pub paths: std.ArrayList(ResolveUndoPath),

    pub static fn new(): ResolveUndo {
        return ResolveUndo{ paths: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.paths.items.len) {
            _.paths.items[i].deinit(alloc);
            i += 1;
        }
        _.paths.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !ResolveUndo {
        let out = ResolveUndo.new();
        errdefer out.deinit(alloc);
        try out.paths.ensureTotalCapacity(alloc, _.paths.items.len);
        let i: usize = 0;
        while (i < _.paths.items.len) {
            out.paths.appendAssumeCapacity(try _.paths.items[i].clone(alloc));
            i += 1;
        }
        return out;
    }

    /// Decode a `REUC` extension payload.
    pub static fn decode(alloc: std.mem.Allocator, data_in: []const u8, object_hash: HashKind): ResolveUndo? {
        const hash_len = object_hash.lenInBytes();
        let data = data_in;
        let out = ResolveUndo.new();

        while (data.len > 0) {
            const path_opt = splitAtByteExclusive(data, 0);
            if (path_opt == null) { out.deinit(alloc); return null; }
            const path_split = path_opt.?;
            data = path_split.tail;

            let modes: [3]u32 = [ 0, 0, 0 ];
            let mi: usize = 0;
            while (mi < 3) {
                const mode_opt = splitAtByteExclusive(data, 0);
                if (mode_opt == null) { out.deinit(alloc); return null; }
                const mode_split = mode_opt.?;
                data = mode_split.tail;
                const parsed_opt = parseOctalU32(mode_split.head);
                if (parsed_opt == null) { out.deinit(alloc); return null; }
                modes[mi] = parsed_opt.?;
                mi += 1;
            }

            let stages: [3]ResolveUndoStage? = [ null, null, null ];
            let si: usize = 0;
            while (si < 3) {
                if (modes[si] != 0) {
                    if (data.len < hash_len) { out.deinit(alloc); return null; }
                    const id_opt = ObjectId.tryFromBytes(data[0..hash_len]);
                    if (id_opt == null) { out.deinit(alloc); return null; }
                    data = data[hash_len..];
                    stages[si] = ResolveUndoStage{ mode: modes[si], id: id_opt.? };
                }
                si += 1;
            }

            const owned_name = unsafe { alloc.dupe(u8, path_split.head) } catch {
                out.deinit(alloc);
                return null;
            };
            out.paths.append(alloc, ResolveUndoPath{
                name: owned_name,
                stages: stages,
            }) catch {
                unsafe { alloc.free(owned_name); }
                out.deinit(alloc);
                return null;
            };
        }
        return out;
    }

    /// Serialize this `REUC` extension (including 8-byte header) to `out`.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        let payload: std.ArrayList(u8) = .empty;
        defer payload.deinit(alloc);
        let i: usize = 0;
        while (i < _.paths.items.len) {
            const item = _.paths.items[i];
            try payload.appendSlice(alloc, item.name);
            try payload.append(alloc, 0);
            let mi: usize = 0;
            while (mi < 3) {
                const mode_val: u32 = if (item.stages[mi] != null) item.stages[mi].?.mode else 0;
                try appendOctalU32(alloc, &payload, mode_val);
                try payload.append(alloc, 0);
                mi += 1;
            }
            let si: usize = 0;
            while (si < 3) {
                if (item.stages[si] != null) {
                    try payload.appendSlice(alloc, item.stages[si].?.id.asBytes());
                }
                si += 1;
            }
            i += 1;
        }
        try out.appendSlice(alloc, &REUC_SIGNATURE);
        try appendBeU32(alloc, out, @as(u32, @intCast(payload.items.len)));
        try out.appendSlice(alloc, payload.items);
    }
}

/// Decoded EWAH bitmap + remaining bytes (avoids untagged union switching).
struct DecodedEwahInline {
    bitmap: EwahVec,
    rest: []const u8,
}

fn decodeEwahInline(alloc: std.mem.Allocator, data: []const u8): DecodedEwahInline? {
    const num_bits_res = readBeU32(data) ?? return null;
    const len_res = readBeU32(num_bits_res.rest) ?? return null;
    const word_len: usize = @as(usize, @intCast(len_res.value));
    const mul_res = @mulWithOverflow(word_len, @sizeOf(u64));
    if (mul_res[1] != 0 || len_res.rest.len < mul_res[0]) return null;

    let bits_bytes = len_res.rest[0..mul_res[0]];
    let buf = ManagedVec<u64>.init(alloc);
    buf.reserve(word_len) catch return null;
    let i: usize = 0;
    while (i < word_len) {
        const w_opt = readBeU64(bits_bytes);
        if (w_opt == null) {
            buf.deinit();
            return null;
        }
        buf.appendAssumeCapacity(w_opt.?.value);
        bits_bytes = w_opt.?.rest;
        i += 1;
    }

    const rlw_opt = readBeU32(len_res.rest[mul_res[0]..]);
    if (rlw_opt == null) {
        buf.deinit();
        return null;
    }
    const rlw_res = rlw_opt.?;
    return DecodedEwahInline{
        bitmap: EwahVec{ num_bits_raw: num_bits_res.value, bits: buf, rlw: @as(u64, rlw_res.value) },
        rest: rlw_res.rest,
    };
}

// ---------------------------------------------------------------------------
// FSMN (File System Monitor) extension
// ---------------------------------------------------------------------------

/// Tag for `FsMonitorToken`.
pub enum FsMonitorTokenKind {
    V1,
    V2,
}

/// Versioned FSMonitor token (`V1` = nanos since 1970, `V2` = opaque NUL-terminated string).
pub struct FsMonitorToken {
    pub kind: FsMonitorTokenKind = FsMonitorTokenKind.V1,
    pub nanos_since_1970: u64 = 0,
    pub token: []u8,

    pub static fn v1(nanos: u64): FsMonitorToken {
        return FsMonitorToken{ kind: FsMonitorTokenKind.V1, nanos_since_1970: nanos, token: emptyMutBytes() };
    }

    pub static fn v2(tok: []u8): FsMonitorToken {
        return FsMonitorToken{ kind: FsMonitorTokenKind.V2, nanos_since_1970: 0, token: tok };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == FsMonitorTokenKind.V2 && _.token.len > 0) {
            unsafe { alloc.free(_.token); }
        }
        _.token = emptyMutBytes();
    }

    pub fn clone(alloc: std.mem.Allocator): !FsMonitorToken {
        if (_.kind == FsMonitorTokenKind.V1) {
            return FsMonitorToken.v1(_.nanos_since_1970);
        }
        return FsMonitorToken.v2(try unsafe { alloc.dupe(u8, _.token) });
    }
}

/// Filesystem monitor cache extension (`FSMN`).
/// Mirrors `gix_index::extension::FsMonitor`.
pub struct FsMonitor {
    pub token: FsMonitorToken,
    /// EWAH bitmap where a set bit indicates the corresponding entry is dirty (NOT valid).
    pub entry_dirty: EwahVec,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.token.deinit(alloc);
        _.entry_dirty.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !FsMonitor {
        let tok = try _.token.clone(alloc);
        errdefer tok.deinit(alloc);
        const bm = try _.entry_dirty.clone(alloc);
        return FsMonitor{ token: tok, entry_dirty: bm };
    }

    /// Decode an `FSMN` extension payload.
    pub static fn decode(alloc: std.mem.Allocator, data_in: []const u8): FsMonitor? {
        const ver_res = readBeU32(data_in) ?? return null;
        let tok = FsMonitorToken.v1(0);
        let data = ver_res.rest;

        if (ver_res.value == 1) {
            const ns_res = readBeU64(data) ?? return null;
            tok = FsMonitorToken.v1(ns_res.value);
            data = ns_res.rest;
        } else if (ver_res.value == 2) {
            const tok_split = splitAtByteExclusive(data, 0) ?? return null;
            const owned = unsafe { alloc.dupe(u8, tok_split.head) } catch return null;
            tok = FsMonitorToken.v2(owned);
            data = tok_split.tail;
        } else {
            return null;
        }

        const sz_opt = readBeU32(data);
        if (sz_opt == null) {
            tok.deinit(alloc);
            return null;
        }
        const sz_res = sz_opt.?;
        const ewah_size: usize = @as(usize, sz_res.value);
        if (sz_res.rest.len != ewah_size) {
            tok.deinit(alloc);
            return null;
        }
        const dec_opt = decodeEwahInline(alloc, sz_res.rest[0..ewah_size]);
        if (dec_opt == null) {
            tok.deinit(alloc);
            return null;
        }
        const ok_val = dec_opt.?;
        if (ok_val.rest.len != 0) {
            let bm = ok_val.bitmap;
            bm.deinit(alloc);
            tok.deinit(alloc);
            return null;
        }
        return FsMonitor{ token: tok, entry_dirty: ok_val.bitmap };
    }

    /// Serialize this `FSMN` extension (including 8-byte header) to `out`.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        let payload: std.ArrayList(u8) = .empty;
        defer payload.deinit(alloc);

        if (_.token.kind == FsMonitorTokenKind.V1) {
            try appendBeU32(alloc, &payload, 1);
            try appendBeU64(alloc, &payload, _.token.nanos_since_1970);
        } else {
            try appendBeU32(alloc, &payload, 2);
            try payload.appendSlice(alloc, _.token.token);
            try payload.append(alloc, 0);
        }

        let ewah_buf: std.ArrayList(u8) = .empty;
        defer ewah_buf.deinit(alloc);
        const werr = _.entry_dirty.writeTo(alloc, &ewah_buf);
        if (werr != null) return error.EwahWriteFailed;

        try appendBeU32(alloc, &payload, @as(u32, @intCast(ewah_buf.items.len)));
        try payload.appendSlice(alloc, ewah_buf.items);

        try out.appendSlice(alloc, &FSMN_SIGNATURE);
        try appendBeU32(alloc, out, @as(u32, @intCast(payload.items.len)));
        try out.appendSlice(alloc, payload.items);
    }
}

// ---------------------------------------------------------------------------
// LINK (Split Index) mandatory extension
// ---------------------------------------------------------------------------

/// Delete and replace EWAH bitmaps for a split index (`link` extension).
pub struct LinkBitmaps {
    pub delete: EwahVec,
    pub replace: EwahVec,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.delete.deinit(alloc);
        _.replace.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !LinkBitmaps {
        let del = try _.delete.clone(alloc);
        errdefer del.deinit(alloc);
        const rep = try _.replace.clone(alloc);
        return LinkBitmaps{ delete: del, replace: rep };
    }
}

/// Split-index `link` extension tracking the shared base index checksum and diff bitmaps.
/// Mirrors `gix_index::extension::Link`.
pub struct Link {
    /// Checksum of the shared index (`sharedindex.<hex>`).
    pub shared_index_checksum: ObjectId,
    /// Optional delete & replace bitmaps (absent when base index is empty / no mutations).
    pub bitmaps: LinkBitmaps?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bitmaps != null) {
            let bm = _.bitmaps.?;
            bm.deinit(alloc);
            _.bitmaps = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Link {
        const bm: LinkBitmaps? = if (_.bitmaps != null) try _.bitmaps.?.clone(alloc) else null;
        return Link{
            shared_index_checksum: _.shared_index_checksum,
            bitmaps: bm,
        };
    }

    /// Decode a `link` extension payload.
    pub static fn decode(alloc: std.mem.Allocator, data_in: []const u8, object_hash: HashKind): LinkResult {
        const hash_len = object_hash.lenInBytes();
        if (data_in.len < hash_len) {
            return linkErr(object_hash, "link extension too short to read shared index checksum");
        }
        const id_opt = ObjectId.tryFromBytes(data_in[0..hash_len]);
        if (id_opt == null) {
            return linkErr(object_hash, "invalid shared index checksum");
        }
        const id = id_opt.?;
        const rest = data_in[hash_len..];
        if (rest.len == 0) {
            return LinkResult{ ok: true, value: Link{ shared_index_checksum: id, bitmaps: null }, err: IndexError.ok() };
        }

        const del_opt = decodeEwahInline(alloc, rest);
        if (del_opt == null) return linkErr(object_hash, "delete bitmap corrupt in link extension");
        let del_bm = del_opt.?.bitmap;
        const after_del = del_opt.?.rest;

        const rep_opt = decodeEwahInline(alloc, after_del);
        if (rep_opt == null) {
            del_bm.deinit(alloc);
            return linkErr(object_hash, "replace bitmap corrupt in link extension");
        }
        let rep_bm = rep_opt.?.bitmap;
        const after_rep = rep_opt.?.rest;

        if (after_rep.len != 0) {
            del_bm.deinit(alloc);
            rep_bm.deinit(alloc);
            return linkErr(object_hash, "garbage trailing link extension");
        }

        return LinkResult{
            ok: true,
            value: Link{ shared_index_checksum: id, bitmaps: LinkBitmaps{ delete: del_bm, replace: rep_bm } },
            err: IndexError.ok(),
        };
    }

    /// Serialize this `link` extension (including 8-byte header) to `out`.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        let payload: std.ArrayList(u8) = .empty;
        defer payload.deinit(alloc);
        try payload.appendSlice(alloc, _.shared_index_checksum.asBytes());
        if (_.bitmaps != null) {
            const bm = _.bitmaps.?;
            if (bm.delete.writeTo(alloc, &payload) != null) return error.EwahWriteFailed;
            if (bm.replace.writeTo(alloc, &payload) != null) return error.EwahWriteFailed;
        }
        try out.appendSlice(alloc, &LINK_SIGNATURE);
        try appendBeU32(alloc, out, @as(u32, @intCast(payload.items.len)));
        try out.appendSlice(alloc, payload.items);
    }
}

/// Result of decoding a `link` extension.
pub struct LinkResult {
    pub ok: bool,
    pub value: Link,
    pub err: IndexError,
}

fn linkErr(object_hash: HashKind, detail: []const u8): LinkResult {
    return LinkResult{
        ok: false,
        value: Link{ shared_index_checksum: ObjectId.nullId(object_hash), bitmaps: null },
        err: IndexError.fail(IndexErrorKind.CorruptExtension, detail),
    };
}

// ---------------------------------------------------------------------------
// UNTR (Untracked Cache) extension
// ---------------------------------------------------------------------------

/// Filesystem `Stat` paired with an `ObjectId` (used for `.git/info/exclude` and `core.excludesfile`).
pub struct OidStat {
    pub stat: Stat,
    pub id: ObjectId,
}

/// A cached directory inside `UntrackedCache`.
pub struct UntrackedDirectory {
    /// Directory name (empty for root directory).
    pub name: []u8,
    /// Untracked file and directory names inside this directory.
    pub untracked_entries: std.ArrayList([]u8),
    /// Indices into `UntrackedCache.directories` for child sub-directories.
    pub sub_directories: std.ArrayList(usize),
    /// Cached directory stat data if valid.
    pub stat: Stat?,
    /// Object ID of per-directory `.gitignore` file, if present.
    pub exclude_file_oid: ObjectId?,
    /// Whether Git marked this directory as check-only.
    pub check_only: bool,

    pub static fn new(alloc: std.mem.Allocator, name_slice: []const u8): !UntrackedDirectory {
        return UntrackedDirectory{
            name: try unsafe { alloc.dupe(u8, name_slice) },
            untracked_entries: .empty,
            sub_directories: .empty,
            stat: null,
            exclude_file_oid: null,
            check_only: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        _.name = emptyMutBytes();
        let i: usize = 0;
        while (i < _.untracked_entries.items.len) {
            if (_.untracked_entries.items[i].len > 0) {
                unsafe { alloc.free(_.untracked_entries.items[i]); }
            }
            i += 1;
        }
        _.untracked_entries.deinit(alloc);
        _.sub_directories.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !UntrackedDirectory {
        let out = try UntrackedDirectory.new(alloc, _.name);
        errdefer out.deinit(alloc);
        out.stat = _.stat;
        out.exclude_file_oid = _.exclude_file_oid;
        out.check_only = _.check_only;
        try out.untracked_entries.ensureTotalCapacity(alloc, _.untracked_entries.items.len);
        let i: usize = 0;
        while (i < _.untracked_entries.items.len) {
            out.untracked_entries.appendAssumeCapacity(try unsafe { alloc.dupe(u8, _.untracked_entries.items[i]) });
            i += 1;
        }
        try out.sub_directories.appendSlice(alloc, _.sub_directories.items);
        return out;
    }

    pub fn clearUntracked(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.untracked_entries.items.len) {
            if (_.untracked_entries.items[i].len > 0) {
                unsafe { alloc.free(_.untracked_entries.items[i]); }
            }
            i += 1;
        }
        _.untracked_entries.clearRetainingCapacity();
    }
}

/// Untracked files cache extension (`UNTR`).
/// Mirrors `gix_index::extension::UntrackedCache`.
pub struct UntrackedCache {
    /// Machine/location identifier for invalidation if copied elsewhere.
    pub identifier: []u8,
    /// Stat and OID of `.git/info/exclude`.
    pub info_exclude: OidStat?,
    /// Stat and OID of `core.excludesfile`.
    pub excludes_file: OidStat?,
    /// Per-directory exclude filename (typically `.gitignore`).
    pub exclude_filename_per_dir: []u8,
    /// Directory traversal flags used by Git.
    pub dir_flags: u32,
    /// Directories tree stored in pre-order flat array (`directories[0]` is root).
    pub directories: std.ArrayList(UntrackedDirectory),

    pub static fn new(
        alloc: std.mem.Allocator,
        identifier_slice: []const u8,
        exclude_per_dir: []const u8,
        dir_flags: u32,
    ): !UntrackedCache {
        const id_owned = try unsafe { alloc.dupe(u8, identifier_slice) };
        errdefer if (id_owned.len > 0) unsafe { alloc.free(id_owned); }
        const ex_owned = try unsafe { alloc.dupe(u8, exclude_per_dir) };
        return UntrackedCache{
            identifier: id_owned,
            info_exclude: null,
            excludes_file: null,
            exclude_filename_per_dir: ex_owned,
            dir_flags: dir_flags,
            directories: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.identifier.len > 0) unsafe { alloc.free(_.identifier); }
        _.identifier = emptyMutBytes();
        if (_.exclude_filename_per_dir.len > 0) unsafe { alloc.free(_.exclude_filename_per_dir); }
        _.exclude_filename_per_dir = emptyMutBytes();
        let i: usize = 0;
        while (i < _.directories.items.len) {
            _.directories.items[i].deinit(alloc);
            i += 1;
        }
        _.directories.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !UntrackedCache {
        let out = try UntrackedCache.new(alloc, _.identifier, _.exclude_filename_per_dir, _.dir_flags);
        errdefer out.deinit(alloc);
        out.info_exclude = _.info_exclude;
        out.excludes_file = _.excludes_file;
        try out.directories.ensureTotalCapacity(alloc, _.directories.items.len);
        let i: usize = 0;
        while (i < _.directories.items.len) {
            out.directories.appendAssumeCapacity(try _.directories.items[i].clone(alloc));
            i += 1;
        }
        return out;
    }

    /// Invalidate cached untracked entries affected by a change at `path`.
    /// Mirrors `UntrackedCache::invalidate_path`.
    pub fn invalidatePath(*_, alloc: std.mem.Allocator, path: []const u8) {
        if (_.directories.items.len == 0) return;
        const invalidate_ancestors = (_.dir_flags & (1 << 1)) != 0;
        let dir_idx: usize = 0;
        let rem = path;
        while (true) {
            const slash_opt = findByteInBytes(rem, '/', 0);
            const component = if (slash_opt != null) rem[0..slash_opt.?] else rem;
            const last = slash_opt == null;

            if (invalidate_ancestors || last) {
                const is_exclude = last && sliceEql(component, _.exclude_filename_per_dir);
                _.invalidateDirectory(alloc, dir_idx, is_exclude);
            }

            let found_child: usize? = null;
            const subs = _.directories.items[dir_idx].sub_directories.items;
            let si: usize = 0;
            while (si < subs.len) {
                const child_idx = subs[si];
                if (child_idx < _.directories.items.len && sliceEql(_.directories.items[child_idx].name, component)) {
                    found_child = child_idx;
                    break;
                }
                si += 1;
            }

            if (found_child != null) {
                if (!last) {
                    dir_idx = found_child.?;
                    rem = rem[slash_opt.? + 1..];
                    continue;
                } else {
                    _.invalidateDirectory(alloc, found_child.?, true);
                    break;
                }
            } else {
                _.invalidateDirectory(alloc, dir_idx, false);
                break;
            }
        }
    }

    fn invalidateDirectory(*_, alloc: std.mem.Allocator, index: usize, recursively: bool) {
        if (index >= _.directories.items.len) return;
        _.directories.items[index].stat = null;
        _.directories.items[index].clearUntracked(alloc);
        _.directories.items[index].check_only = false;
        if (recursively) {
            let pos: usize = 0;
            while (pos < _.directories.items[index].sub_directories.items.len) {
                const child = _.directories.items[index].sub_directories.items[pos];
                _.invalidateDirectory(alloc, child, true);
                pos += 1;
            }
        }
    }

    /// Decode an `UNTR` extension payload.
    pub static fn decode(
        alloc: std.mem.Allocator,
        data_in: []const u8,
        object_hash: HashKind,
        alloc_limit_bytes: usize?,
    ): UntrackedCache? {
        if (data_in.len == 0 || data_in[data_in.len - 1] != 0) return null;
        const id_len_res = decodeVarInt(data_in) ?? return null;
        if (id_len_res.value > id_len_res.rest.len) return null;
        const id_len: usize = @as(usize, @intCast(id_len_res.value));
        const identifier = id_len_res.rest[0..id_len];
        let data = id_len_res.rest[id_len..];

        const hash_len = object_hash.lenInBytes();
        const info_st_res = decodeStat(data) ?? return null;
        const excl_st_res = decodeStat(info_st_res.rest) ?? return null;
        const flags_res = readBeU32(excl_st_res.rest) ?? return null;
        data = flags_res.rest;

        if (data.len < hash_len * 2) return null;
        const info_id = ObjectId.tryFromBytes(data[0..hash_len]) ?? return null;
        data = data[hash_len..];
        const excl_id = ObjectId.tryFromBytes(data[0..hash_len]) ?? return null;
        data = data[hash_len..];

        const per_dir_split = splitAtByteExclusive(data, 0) ?? return null;
        const num_dirs_res = decodeVarInt(per_dir_split.tail) ?? return null;
        data = num_dirs_res.rest;

        let res = UntrackedCache.new(alloc, identifier, per_dir_split.head, flags_res.value) catch return null;
        if (!info_id.isNull()) {
            res.info_exclude = OidStat{ stat: info_st_res.stat, id: info_id };
        }
        if (!excl_id.isNull()) {
            res.excludes_file = OidStat{ stat: excl_st_res.stat, id: excl_id };
        }

        if (num_dirs_res.value == 0) {
            if (data.len != 0) {
                res.deinit(alloc);
                return null;
            }
            return res;
        }

        if (num_dirs_res.value > data.len) {
            res.deinit(alloc);
            return null;
        }
        const num_dirs: usize = @as(usize, @intCast(num_dirs_res.value));
        if (alloc_limit_bytes != null) {
            const mul = @mulWithOverflow(num_dirs, @sizeOf(UntrackedDirectory));
            if (mul[1] != 0 || mul[0] > alloc_limit_bytes.?) {
                res.deinit(alloc);
                return null;
            }
        }
        res.directories.ensureTotalCapacity(alloc, num_dirs) catch {
            res.deinit(alloc);
            return null;
        };

        const after_dirs_opt = decodeUntrackedDirBlock(alloc, data, &res.directories, alloc_limit_bytes);
        if (after_dirs_opt == null) {
            res.deinit(alloc);
            return null;
        }
        const after_dirs = after_dirs_opt.?;
        if (res.directories.items.len != num_dirs) {
            res.deinit(alloc);
            return null;
        }

        // Decode 3 EWAH bitmaps: valid, check_only, hash_valid.
        const r_valid = decodeEwahInline(alloc, after_dirs);
        if (r_valid == null) { res.deinit(alloc); return null; }
        let valid_bm = r_valid.?.bitmap;
        defer valid_bm.deinit(alloc);

        const r_check = decodeEwahInline(alloc, r_valid.?.rest);
        if (r_check == null) { res.deinit(alloc); return null; }
        let check_only_bm = r_check.?.bitmap;
        defer check_only_bm.deinit(alloc);

        const r_hash = decodeEwahInline(alloc, r_check.?.rest);
        if (r_hash == null) { res.deinit(alloc); return null; }
        let hash_valid_bm = r_hash.?.bitmap;
        defer hash_valid_bm.deinit(alloc);
        const d3 = r_hash.?.rest;

        if (valid_bm.numBits() > num_dirs || check_only_bm.numBits() > num_dirs || hash_valid_bm.numBits() > num_dirs) {
            res.deinit(alloc);
            return null;
        }

        let check_ctx = UntrCheckOnlyCtx{ dirs: res.directories.items };
        if (!check_only_bm.forEachSetBit(UntrCheckOnlyCtx, &check_ctx, untrSetCheckOnlyCb)) {
            res.deinit(alloc);
            return null;
        }

        let stat_ctx = UntrStatCtx{ dirs: res.directories.items, data: d3 };
        if (!valid_bm.forEachSetBit(UntrStatCtx, &stat_ctx, untrSetStatCb)) {
            res.deinit(alloc);
            return null;
        }

        let hash_ctx = UntrHashCtx{ dirs: res.directories.items, data: stat_ctx.data, hash_len: hash_len };
        if (!hash_valid_bm.forEachSetBit(UntrHashCtx, &hash_ctx, untrSetHashCb)) {
            res.deinit(alloc);
            return null;
        }

        // Trailing NUL byte checked at the start.
        if (hash_ctx.data.len != 1) {
            res.deinit(alloc);
            return null;
        }
        return res;
    }

    /// Serialize this `UNTR` extension (including 8-byte header) to `out`.
    pub fn writeTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        object_hash: HashKind,
        invalidate: bool,
    ): !void {
        let payload: std.ArrayList(u8) = .empty;
        defer payload.deinit(alloc);

        try encodeVarInt(alloc, &payload, @as(u64, @intCast(_.identifier.len)));
        try payload.appendSlice(alloc, _.identifier);

        const info_st = if (_.info_exclude != null) _.info_exclude.?.stat else Stat.default();
        const excl_st = if (_.excludes_file != null) _.excludes_file.?.stat else Stat.default();
        try writeStat(alloc, &payload, info_st);
        try writeStat(alloc, &payload, excl_st);
        try appendBeU32(alloc, &payload, _.dir_flags);

        const info_id = if (_.info_exclude != null) _.info_exclude.?.id else ObjectId.nullId(object_hash);
        const excl_id = if (_.excludes_file != null) _.excludes_file.?.id else ObjectId.nullId(object_hash);
        try payload.appendSlice(alloc, info_id.asBytes());
        try payload.appendSlice(alloc, excl_id.asBytes());

        try payload.appendSlice(alloc, _.exclude_filename_per_dir);
        try payload.append(alloc, 0);

        const num_dirs = _.directories.items.len;
        try encodeVarInt(alloc, &payload, @as(u64, @intCast(num_dirs)));

        let di: usize = 0;
        while (di < num_dirs) {
            const dir = _.directories.items[di];
            const include_untracked = !invalidate && dir.stat != null;
            const untr_len: usize = if (include_untracked) dir.untracked_entries.items.len else 0;
            try encodeVarInt(alloc, &payload, @as(u64, @intCast(untr_len)));
            try encodeVarInt(alloc, &payload, @as(u64, @intCast(dir.sub_directories.items.len)));
            try payload.appendSlice(alloc, dir.name);
            try payload.append(alloc, 0);
            if (include_untracked) {
                let ui: usize = 0;
                while (ui < dir.untracked_entries.items.len) {
                    try payload.appendSlice(alloc, dir.untracked_entries.items[ui]);
                    try payload.append(alloc, 0);
                    ui += 1;
                }
            }
            di += 1;
        }

        if (num_dirs > 0) {
            let valid_bits = try unsafe { alloc.alloc(bool, num_dirs) };
            defer { unsafe { alloc.free(valid_bits); } }
            let check_bits = try unsafe { alloc.alloc(bool, num_dirs) };
            defer { unsafe { alloc.free(check_bits); } }
            let hash_bits = try unsafe { alloc.alloc(bool, num_dirs) };
            defer { unsafe { alloc.free(hash_bits); } }

            let bi: usize = 0;
            while (bi < num_dirs) {
                const dir = _.directories.items[bi];
                const is_valid = !invalidate && dir.stat != null;
                valid_bits[bi] = is_valid;
                check_bits[bi] = is_valid && dir.check_only;
                hash_bits[bi] = dir.exclude_file_oid != null;
                bi += 1;
            }

            let bm_valid = (try EwahVec.fromBits(alloc, valid_bits)) ?? return error.TooManyDirectories;
            defer bm_valid.deinit(alloc);
            if (bm_valid.writeTo(alloc, &payload) != null) return error.EwahWriteFailed;

            let bm_check = (try EwahVec.fromBits(alloc, check_bits)) ?? return error.TooManyDirectories;
            defer bm_check.deinit(alloc);
            if (bm_check.writeTo(alloc, &payload) != null) return error.EwahWriteFailed;

            let bm_hash = (try EwahVec.fromBits(alloc, hash_bits)) ?? return error.TooManyDirectories;
            defer bm_hash.deinit(alloc);
            if (bm_hash.writeTo(alloc, &payload) != null) return error.EwahWriteFailed;

            let si: usize = 0;
            while (si < num_dirs) {
                const dir = _.directories.items[si];
                if (!invalidate && dir.stat != null) {
                    try writeStat(alloc, &payload, dir.stat.?);
                }
                si += 1;
            }
            let hi: usize = 0;
            while (hi < num_dirs) {
                const dir = _.directories.items[hi];
                if (dir.exclude_file_oid != null) {
                    try payload.appendSlice(alloc, dir.exclude_file_oid.?.asBytes());
                }
                hi += 1;
            }
            try payload.append(alloc, 0);
        }

        if (payload.items.len > std.math.maxInt(u32)) return error.UntrackedCacheTooLarge;
        try out.appendSlice(alloc, &UNTR_SIGNATURE);
        try appendBeU32(alloc, out, @as(u32, @intCast(payload.items.len)));
        try out.appendSlice(alloc, payload.items);
    }
}

struct UntrCheckOnlyCtx {
    dirs: []UntrackedDirectory,
}

fn untrSetCheckOnlyCb(ctx: *UntrCheckOnlyCtx, index: usize): bool {
    if (index >= ctx.dirs.len) return false;
    ctx.dirs[index].check_only = true;
    return true;
}

struct UntrStatCtx {
    dirs: []UntrackedDirectory,
    data: []const u8,
}

fn untrSetStatCb(ctx: *UntrStatCtx, index: usize): bool {
    if (index >= ctx.dirs.len) return false;
    const st_res = decodeStat(ctx.data) ?? return false;
    ctx.dirs[index].stat = st_res.stat;
    ctx.data = st_res.rest;
    return true;
}

struct UntrHashCtx {
    dirs: []UntrackedDirectory,
    data: []const u8,
    hash_len: usize,
}

fn untrSetHashCb(ctx: *UntrHashCtx, index: usize): bool {
    if (index >= ctx.dirs.len) return false;
    if (ctx.data.len < ctx.hash_len) return false;
    const id = ObjectId.tryFromBytes(ctx.data[0..ctx.hash_len]) ?? return false;
    ctx.dirs[index].exclude_file_oid = id;
    ctx.data = ctx.data[ctx.hash_len..];
    return true;
}

fn decodeUntrackedDirBlock(
    alloc: std.mem.Allocator,
    data_in: []const u8,
    directories: *std.ArrayList(UntrackedDirectory),
    alloc_limit_bytes: usize?,
): ([]const u8)? {
    const r_untr = decodeVarInt(data_in) ?? return null;
    const r_dirs = decodeVarInt(r_untr.rest) ?? return null;
    const name_split = splitAtByteExclusive(r_dirs.rest, 0) ?? return null;
    let data = name_split.tail;

    const max_entries = data.len / 2;
    if (r_untr.value > max_entries || r_dirs.value > max_entries) return null;
    const num_untracked: usize = @as(usize, @intCast(r_untr.value));
    const num_dirs: usize = @as(usize, @intCast(r_dirs.value));

    if (alloc_limit_bytes != null) {
        const m1 = @mulWithOverflow(num_untracked, @sizeOf([]u8));
        const m2 = @mulWithOverflow(num_dirs, @sizeOf(usize));
        if (m1[1] != 0 || m2[1] != 0 || m1[0] > alloc_limit_bytes.? || m2[0] > alloc_limit_bytes.?) {
            return null;
        }
    }

    let dir = UntrackedDirectory.new(alloc, name_split.head) catch return null;
    if (num_untracked > 0) {
        dir.untracked_entries.ensureTotalCapacity(alloc, num_untracked) catch {
            dir.deinit(alloc);
            return null;
        };
    }
    let ui: usize = 0;
    while (ui < num_untracked) {
        const u_opt = splitAtByteExclusive(data, 0);
        if (u_opt == null) {
            dir.deinit(alloc);
            return null;
        }
        const u_split = u_opt.?;
        data = u_split.tail;
        const owned_u = unsafe { alloc.dupe(u8, u_split.head) } catch {
            dir.deinit(alloc);
            return null;
        };
        dir.untracked_entries.appendAssumeCapacity(owned_u);
        ui += 1;
    }
    if (num_dirs > 0) {
        dir.sub_directories.ensureTotalCapacity(alloc, num_dirs) catch {
            dir.deinit(alloc);
            return null;
        };
    }

    const dir_index = directories.items.len;
    directories.append(alloc, dir) catch {
        dir.deinit(alloc);
        return null;
    };

    let si: usize = 0;
    while (si < num_dirs) {
        const subdir_index = directories.items.len;
        const next_data = decodeUntrackedDirBlock(alloc, data, directories, alloc_limit_bytes) ?? return null;
        data = next_data;
        directories.items[dir_index].sub_directories.append(alloc, subdir_index) catch return null;
        si += 1;
    }
    return data;
}

// ---------------------------------------------------------------------------
// Unified extension block decoder
// ---------------------------------------------------------------------------

/// Aggregated result of decoding all index extensions.
pub struct DecodedExtensions {
    pub tree: Tree? = null,
    pub link: Link? = null,
    pub resolve_undo: ResolveUndo? = null,
    pub untracked: UntrackedCache? = null,
    pub fs_monitor: FsMonitor? = null,
    pub is_sparse: bool = false,
    pub end_of_index: bool = false,
    pub offset_table: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tree != null) {
            let t = _.tree.?;
            t.deinit(alloc);
            _.tree = null;
        }
        if (_.link != null) {
            let l = _.link.?;
            l.deinit(alloc);
            _.link = null;
        }
        if (_.resolve_undo != null) {
            let r = _.resolve_undo.?;
            r.deinit(alloc);
            _.resolve_undo = null;
        }
        if (_.untracked != null) {
            let u = _.untracked.?;
            u.deinit(alloc);
            _.untracked = null;
        }
        if (_.fs_monitor != null) {
            let f = _.fs_monitor.?;
            f.deinit(alloc);
            _.fs_monitor = null;
        }
    }
}

/// Result of `decodeAllExtensions`.
pub struct DecodeExtensionsResult {
    pub ok: bool,
    pub outcome: DecodedExtensions,
    pub rest: []const u8,
    pub err: IndexError,
}

/// Decode all extensions starting at `data` (up to the trailing checksum of `object_hash`).
/// Mirrors `gix_index::extension::decode::all`.
pub fn decodeAllExtensions(
    alloc: std.mem.Allocator,
    data: []const u8,
    object_hash: HashKind,
    alloc_limit_bytes: usize?,
): DecodeExtensionsResult {
    const iter_opt = ExtensionIter.newWithoutChecksum(data, object_hash);
    if (iter_opt == null) {
        return DecodeExtensionsResult{
            ok: true,
            outcome: DecodedExtensions{},
            rest: data,
            err: IndexError.ok(),
        };
    }
    let iter = iter_opt.?;
    let out = DecodedExtensions{};

    while (item := iter.next()) {
        const sig = item.signature;
        const ext_data = item.data;
        if (signatureEql(sig, TREE_SIGNATURE)) {
            if (out.tree != null) {
                let prev = out.tree.?;
                prev.deinit(alloc);
            }
            out.tree = Tree.decode(alloc, ext_data, object_hash, alloc_limit_bytes);
        } else if (signatureEql(sig, REUC_SIGNATURE)) {
            if (out.resolve_undo != null) {
                let prev = out.resolve_undo.?;
                prev.deinit(alloc);
            }
            out.resolve_undo = ResolveUndo.decode(alloc, ext_data, object_hash);
        } else if (signatureEql(sig, UNTR_SIGNATURE)) {
            if (out.untracked != null) {
                let prev = out.untracked.?;
                prev.deinit(alloc);
            }
            out.untracked = UntrackedCache.decode(alloc, ext_data, object_hash, alloc_limit_bytes);
        } else if (signatureEql(sig, FSMN_SIGNATURE)) {
            if (out.fs_monitor != null) {
                let prev = out.fs_monitor.?;
                prev.deinit(alloc);
            }
            out.fs_monitor = FsMonitor.decode(alloc, ext_data);
        } else if (signatureEql(sig, EOIE_SIGNATURE)) {
            out.end_of_index = true;
        } else if (signatureEql(sig, IEOT_SIGNATURE)) {
            out.offset_table = true;
        } else if (signatureIsMandatory(sig)) {
            if (signatureEql(sig, LINK_SIGNATURE)) {
                const lres = Link.decode(alloc, ext_data, object_hash);
                if (!lres.ok) {
                    out.deinit(alloc);
                    return DecodeExtensionsResult{
                        ok: false,
                        outcome: DecodedExtensions{},
                        rest: data[data.len..],
                        err: lres.err,
                    };
                }
                if (out.link != null) {
                    let prev = out.link.?;
                    prev.deinit(alloc);
                }
                out.link = lres.value;
            } else if (signatureEql(sig, SPARSE_SIGNATURE)) {
                if (ext_data.len != 0) {
                    out.deinit(alloc);
                    return DecodeExtensionsResult{
                        ok: false,
                        outcome: DecodedExtensions{},
                        rest: data[data.len..],
                        err: IndexError.fail(
                            IndexErrorKind.UnsupportedMandatoryExtension,
                            "Encountered non-empty mandatory 'sdir' extension",
                        ),
                    };
                }
                out.is_sparse = true;
            } else {
                out.deinit(alloc);
                return DecodeExtensionsResult{
                    ok: false,
                    outcome: DecodedExtensions{},
                    rest: data[data.len..],
                    err: IndexError.fail(
                        IndexErrorKind.UnsupportedMandatoryExtension,
                        "Encountered mandatory extension which is not implemented",
                    ),
                };
            }
        } else {
            // Skip unknown optional (uppercase) extensions.
        }
    }

    return DecodeExtensionsResult{
        ok: true,
        outcome: out,
        rest: data[iter.consumed..],
        err: IndexError.ok(),
    };
}
