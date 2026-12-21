// Source: Absorbed from /data/dev/caprepo/src/cas.cp | Synced: 2026-12-03
// @linkLib("zstd")
// Reference: _ref/fossil/src/schema.c, _ref/fossil/src/content.c, _ref/fossil/src/blob.c (Fossil SQLite CAS & Compression)
// CapRepo Content-Addressable Storage (CAS) & SQLite WAL Storage Kernel (Pure CP)

import { Database } from "cap:sqlite";
import { Lz4Block } from "cap:pack";
import { HashAlg, StreamingHasher } from "cap:crypto";
import { OwnedBytes } from "cap:col";

const CAS_ZSTD_MIN_BYTES: usize = 64;
const CAS_ZSTD_LEVEL: i32 = 3;
const CAS_HEX_LOWER: []const u8 = "0123456789abcdef";

@c {
    fn time(t: *!?): i64;
    fn ZSTD_compressBound(srcSize: usize): usize;
    fn ZSTD_compress(dst: [*]u8, dstCapacity: usize, src: [*]const u8, srcSize: usize, compressionLevel: i32): usize;
    fn ZSTD_decompress(dst: [*]u8, dstCapacity: usize, src: [*]const u8, compressedSize: usize): usize;
    fn ZSTD_isError(code: usize): u32;
}

pub fn casNowSec(): i64 {
    return time(null);
}

pub fn escapeJsonString(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.reserve(s.len + 16) catch return error.OutOfMemory;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch == '"') {
            out.appendSlice("\\\"") catch return error.OutOfMemory;
        } else if (ch == '\\') {
            out.appendSlice("\\\\") catch return error.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice("\\n") catch return error.OutOfMemory;
        } else if (ch == '\r') {
            out.appendSlice("\\r") catch return error.OutOfMemory;
        } else if (ch == '\t') {
            out.appendSlice("\\t") catch return error.OutOfMemory;
        } else if (ch == 0x08) {
            out.appendSlice("\\b") catch return error.OutOfMemory;
        } else if (ch == 0x0C) {
            out.appendSlice("\\f") catch return error.OutOfMemory;
        } else if (ch < 0x20) {
            let esc: [6]u8 = undefined;
            esc[0] = '\\';
            esc[1] = 'u';
            esc[2] = '0';
            esc[3] = '0';
            const hi_nib: usize = @intCast((ch >> 4) & 0x0F);
            const lo_nib: usize = @intCast(ch & 0x0F);
            esc[4] = CAS_HEX_LOWER[hi_nib];
            esc[5] = CAS_HEX_LOWER[lo_nib];
            out.appendSlice(esc[0..6]) catch return error.OutOfMemory;
        } else {
            out.appendByte(ch) catch return error.OutOfMemory;
        }
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

fn casQuerySingleInt(db: *Database, sql: []const u8): i64! {
    let stmt = db.prepare(sql)?;
    defer stmt.close();
    const has_row = stmt.step()?;
    if (has_row) {
        return stmt.columnInt(0);
    }
    return 0;
}

pub struct CasStore {
    db: Database,

    static fn open(db_path: []const u8): CasStore! {
        let db = Database.openDefault(db_path)?;
        errdefer db.close();

        * = db.enableWal() catch {};
        * = db.busyTimeout(5000) catch {};
        db.exec("PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; PRAGMA foreign_keys=ON;")?;

        db.exec(
            "CREATE TABLE IF NOT EXISTS repos (" ++
            "id INTEGER PRIMARY KEY AUTOINCREMENT," ++
            "zone TEXT NOT NULL," ++
            "name TEXT NOT NULL," ++
            "description TEXT NOT NULL DEFAULT ''," ++
            "head_change_id TEXT NOT NULL DEFAULT ''," ++
            "created_at INTEGER NOT NULL," ++
            "updated_at INTEGER NOT NULL," ++
            "UNIQUE(zone, name)" ++
            ");" ++
            "CREATE TABLE IF NOT EXISTS blobs (" ++
            "oid TEXT PRIMARY KEY," ++
            "raw_size INTEGER NOT NULL," ++
            "stored_size INTEGER NOT NULL," ++
            "compressed INTEGER NOT NULL DEFAULT 0," ++
            "data BLOB NOT NULL," ++
            "created_at INTEGER NOT NULL" ++
            ");" ++
            "CREATE TABLE IF NOT EXISTS changes (" ++
            "change_id TEXT NOT NULL," ++
            "revision INTEGER NOT NULL DEFAULT 1," ++
            "repo_id INTEGER NOT NULL," ++
            "parent_change_id TEXT NOT NULL DEFAULT ''," ++
            "author TEXT NOT NULL DEFAULT ''," ++
            "agent_id TEXT NOT NULL DEFAULT ''," ++
            "message TEXT NOT NULL DEFAULT ''," ++
            "tree_json TEXT NOT NULL DEFAULT '{}'," ++
            "has_conflicts INTEGER NOT NULL DEFAULT 0," ++
            "created_at INTEGER NOT NULL," ++
            "PRIMARY KEY (change_id, revision)" ++
            ");" ++
            "CREATE INDEX IF NOT EXISTS idx_changes_repo ON changes(repo_id, created_at DESC);" ++
            "CREATE TABLE IF NOT EXISTS conflicts (" ++
            "conflict_id TEXT PRIMARY KEY," ++
            "repo_id INTEGER NOT NULL," ++
            "change_id TEXT NOT NULL," ++
            "file_path TEXT NOT NULL," ++
            "base_oid TEXT NOT NULL DEFAULT ''," ++
            "ours_oid TEXT NOT NULL DEFAULT ''," ++
            "theirs_oid TEXT NOT NULL DEFAULT ''," ++
            "merged_oid TEXT NOT NULL DEFAULT ''," ++
            "status TEXT NOT NULL DEFAULT 'open'," ++
            "resolved_by TEXT NOT NULL DEFAULT ''," ++
            "resolved_oid TEXT NOT NULL DEFAULT ''," ++
            "created_at INTEGER NOT NULL," ++
            "resolved_at INTEGER NOT NULL DEFAULT 0" ++
            ");" ++
            "CREATE INDEX IF NOT EXISTS idx_conflicts_repo ON conflicts(repo_id, status, created_at DESC);" ++
            "CREATE TABLE IF NOT EXISTS oplog (" ++
            "op_id TEXT PRIMARY KEY," ++
            "repo_id INTEGER NOT NULL," ++
            "op_type TEXT NOT NULL," ++
            "actor TEXT NOT NULL DEFAULT ''," ++
            "before_head TEXT NOT NULL DEFAULT ''," ++
            "after_head TEXT NOT NULL DEFAULT ''," ++
            "snapshot_json TEXT NOT NULL DEFAULT '{}'," ++
            "created_at INTEGER NOT NULL" ++
            ");" ++
            "CREATE INDEX IF NOT EXISTS idx_oplog_repo ON oplog(repo_id, created_at DESC);",
        )?;

        return CasStore{ db: move db };
    }

    fn close(*_) {
        _.db.close();
    }

    fn putBlob(*_, alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
        let hasher = StreamingHasher.init(HashAlg.Sha256);
        hasher.update(raw);
        const oid = hasher.finalHex(alloc)?;
        errdefer { unsafe { alloc.free(oid); } }

        // Fossil-style content deduplication check
        {
            let chk = _.db.prepare("SELECT 1 FROM blobs WHERE oid = ?1")?;
            defer chk.close();
            chk.bindText(1, oid)?;
            const exists = chk.step()?;
            if (exists) {
                return oid;
            }
        }

        let compressed_flag: i64 = 0;
        let zbuf: ([]u8)? = null;
        defer {
            if (zb := zbuf) {
                unsafe { alloc.free(zb); }
            }
        }
        let payload: []const u8 = raw;

        if (raw.len >= CAS_ZSTD_MIN_BYTES) {
            const bound = ZSTD_compressBound(raw.len);
            if (bound > 0) {
                const cbuf = unsafe { alloc.alloc(u8, bound) }?;
                zbuf = cbuf;
                const n = ZSTD_compress(cbuf.ptr, bound, raw.ptr, raw.len, CAS_ZSTD_LEVEL);
                if (ZSTD_isError(n) == 0 && n > 0 && n < raw.len) {
                    payload = cbuf[0..n];
                    compressed_flag = 1;
                }
            }
        }

        let ins = _.db.prepare(
            "INSERT OR IGNORE INTO blobs (oid, raw_size, stored_size, compressed, data, created_at) " ++
            "VALUES (?1, ?2, ?3, ?4, ?5, ?6)",
        )?;
        defer ins.close();
        ins.bindText(1, oid)?;
        ins.bindInt(2, @intCast(raw.len))?;
        ins.bindInt(3, @intCast(payload.len))?;
        ins.bindInt(4, compressed_flag)?;
        ins.bindBlob(5, payload)?;
        ins.bindInt(6, casNowSec())?;
        ins.run()?;

        return oid;
    }

    fn getBlob(*_, alloc: std.mem.Allocator, oid: []const u8): (([]u8)?)! {
        let stmt = _.db.prepare("SELECT raw_size, compressed, data FROM blobs WHERE oid = ?1")?;
        defer stmt.close();
        stmt.bindText(1, oid)?;
        const has_row = stmt.step()?;
        if (!has_row) {
            return null;
        }

        const raw_size_i64 = stmt.columnInt(0);
        const compressed_flag = stmt.columnInt(1);
        const stored_data = stmt.columnBlob(2);

        if (compressed_flag == 0) {
            return unsafe { alloc.dupe(u8, stored_data) }?;
        }

        if (raw_size_i64 <= 0) {
            return unsafe { alloc.dupe(u8, "") }?;
        }
        if (stored_data.len == 0) {
            return error.DecompressFailed;
        }
        const max_out: usize = @intCast(raw_size_i64);
        if (compressed_flag == 2) {
            return Lz4Block.decompress(alloc, stored_data, max_out) catch return error.DecompressFailed;
        }
        const out = unsafe { alloc.alloc(u8, max_out) }?;
        errdefer { unsafe { alloc.free(out); } }
        const dec_n = ZSTD_decompress(out.ptr, max_out, stored_data.ptr, stored_data.len);
        if (ZSTD_isError(dec_n) != 0 || dec_n != max_out) {
            return error.DecompressFailed;
        }
        return out;
    }

    fn statsJson(*_, alloc: std.mem.Allocator): ([]u8)! {
        let blobs_cnt: i64 = 0;
        let raw_bytes: i64 = 0;
        let stored_bytes: i64 = 0;
        {
            let st = _.db.prepare("SELECT COUNT(*), COALESCE(SUM(raw_size), 0), COALESCE(SUM(stored_size), 0) FROM blobs")?;
            defer st.close();
            if (st.step()?) {
                blobs_cnt = st.columnInt(0);
                raw_bytes = st.columnInt(1);
                stored_bytes = st.columnInt(2);
            }
        }
        const repos_cnt = casQuerySingleInt(&_.db, "SELECT COUNT(*) FROM repos")?;
        const changes_cnt = casQuerySingleInt(&_.db, "SELECT COUNT(*) FROM changes")?;
        const open_conflicts = casQuerySingleInt(&_.db, "SELECT COUNT(*) FROM conflicts WHERE status = 'open'")?;

        return std.fmt.allocPrint(
            alloc,
            "{{\"blobs\":{d},\"raw_bytes\":{d},\"stored_bytes\":{d},\"repos\":{d},\"changes\":{d},\"open_conflicts\":{d}}}",
            .{ blobs_cnt, raw_bytes, stored_bytes, repos_cnt, changes_cnt, open_conflicts },
        )?;
    }
}
