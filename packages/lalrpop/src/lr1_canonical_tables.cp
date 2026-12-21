// packages/lalrpop/src/lr1_canonical_tables.cp
// Binary Parse-Table Serialization / Deserialization (`encodeParseTables` / `decodeParseTables`),
// SHA-256 table integrity verification, and compact binary format for precompiled LALRPOP parsers.

import { sha256 } from "cap:crypto";
import { LalrpopError, StringBuf, strEq } from "./session.cp";
import { LRStateMachine } from "./lr1_first_follow.cp";
import { CompiledParseTables } from "./lr1_codegen_table.cp";

pub const PARSE_TABLE_MAGIC: [4]u8 = ['L', 'P', 'T', '1'];
pub const PARSE_TABLE_FORMAT_VERSION: u32 = 1;

/// Write a little-endian u32 into `buf[off..off+4]`.
fn writeU32Le(buf: []u8, off: usize, v: u32) {
    buf[off + 0] = @truncate(v & 0xFF);
    buf[off + 1] = @truncate((v >> 8) & 0xFF);
    buf[off + 2] = @truncate((v >> 16) & 0xFF);
    buf[off + 3] = @truncate((v >> 24) & 0xFF);
}

/// Read a little-endian u32 from `buf[off..off+4]`.
fn readU32Le(buf: []const u8, off: usize): u32 {
    return @as(u32, buf[off + 0]) |
        (@as(u32, buf[off + 1]) << 8) |
        (@as(u32, buf[off + 2]) << 16) |
        (@as(u32, buf[off + 3]) << 24);
}

/// Write a little-endian i32 into `buf[off..off+4]`.
fn writeI32Le(buf: []u8, off: usize, v: i32) {
    let u: u32 = @bitCast(v);
    writeU32Le(buf, off, u);
}

/// Read a little-endian i32 from `buf[off..off+4]`.
fn readI32Le(buf: []const u8, off: usize): i32 {
    let u = readU32Le(buf, off);
    return @bitCast(u);
}

/// Encode `CompiledParseTables` into a compact deterministic binary blob:
/// Header (20 bytes): MAGIC[4] | VERSION(u32) | NUM_STATES(u32) | NUM_TERMINALS(u32) | NUM_NONTERMINALS(u32)
/// Body: ACTION[ns*nt * i32] | EOF_ACTION[ns * i32] | GOTO[ns*nnt * i32]
pub fn encodeParseTables(alloc: std.mem.Allocator, tables: *const CompiledParseTables): LalrpopError![]u8 {
    let header_len: usize = 20;
    let body_entries = tables.action_table.len + tables.eof_action_table.len + tables.goto_table.len;
    let total_bytes = header_len + body_entries * 4;

    let out = unsafe { alloc.alloc(u8, total_bytes) } catch return LalrpopError.OutOfMemory;
    out[0] = PARSE_TABLE_MAGIC[0];
    out[1] = PARSE_TABLE_MAGIC[1];
    out[2] = PARSE_TABLE_MAGIC[2];
    out[3] = PARSE_TABLE_MAGIC[3];
    writeU32Le(out, 4, PARSE_TABLE_FORMAT_VERSION);
    writeU32Le(out, 8, @intCast(tables.num_states));
    writeU32Le(out, 12, @intCast(tables.num_terminals));
    writeU32Le(out, 16, @intCast(tables.num_nonterminals));

    let pos: usize = header_len;
    let i: usize = 0;
    while (i < tables.action_table.len) {
        writeI32Le(out, pos, @intCast(tables.action_table[i]));
        pos += 4;
        i += 1;
    }
    i = 0;
    while (i < tables.eof_action_table.len) {
        writeI32Le(out, pos, @intCast(tables.eof_action_table[i]));
        pos += 4;
        i += 1;
    }
    i = 0;
    while (i < tables.goto_table.len) {
        writeI32Le(out, pos, @intCast(tables.goto_table[i]));
        pos += 4;
        i += 1;
    }
    return out;
}

/// Decode a binary blob produced by `encodeParseTables` back into `CompiledParseTables`.
pub fn decodeParseTables(alloc: std.mem.Allocator, blob: []const u8): LalrpopError!CompiledParseTables {
    if (blob.len < 20) return LalrpopError.InvalidConfig;
    if (blob[0] != PARSE_TABLE_MAGIC[0] ||
        blob[1] != PARSE_TABLE_MAGIC[1] ||
        blob[2] != PARSE_TABLE_MAGIC[2] ||
        blob[3] != PARSE_TABLE_MAGIC[3])
    {
        return LalrpopError.InvalidConfig;
    }
    let ver = readU32Le(blob, 4);
    if (ver != PARSE_TABLE_FORMAT_VERSION) return LalrpopError.InvalidConfig;

    let ns: usize = @intCast(readU32Le(blob, 8));
    let nt: usize = @intCast(readU32Le(blob, 12));
    let nnt: usize = @intCast(readU32Le(blob, 16));

    let act_len = ns * nt;
    let eof_len = ns;
    let goto_len = ns * nnt;
    let expected_bytes = 20 + (act_len + eof_len + goto_len) * 4;
    if (blob.len != expected_bytes) return LalrpopError.InvalidConfig;

    let actions = unsafe { alloc.alloc(i64, act_len) } catch return LalrpopError.OutOfMemory;
    let eofs = unsafe { alloc.alloc(i64, eof_len) } catch {
        unsafe { alloc.free(actions); }
        return LalrpopError.OutOfMemory;
    };
    let gotos = unsafe { alloc.alloc(i64, goto_len) } catch {
        unsafe { alloc.free(actions); }
        unsafe { alloc.free(eofs); }
        return LalrpopError.OutOfMemory;
    };

    let pos: usize = 20;
    let i: usize = 0;
    while (i < act_len) {
        actions[i] = @as(i64, readI32Le(blob, pos));
        pos += 4;
        i += 1;
    }
    i = 0;
    while (i < eof_len) {
        eofs[i] = @as(i64, readI32Le(blob, pos));
        pos += 4;
        i += 1;
    }
    i = 0;
    while (i < goto_len) {
        gotos[i] = @as(i64, readI32Le(blob, pos));
        pos += 4;
        i += 1;
    }

    return CompiledParseTables {
        num_states: ns,
        num_terminals: nt,
        num_nonterminals: nnt,
        action_table: actions,
        eof_action_table: eofs,
        goto_table: gotos,
    };
}

/// Compare two `CompiledParseTables` instances for exact bit-for-bit equality.
pub fn parseTablesEqual(a: *const CompiledParseTables, b: *const CompiledParseTables): bool {
    if (a.num_states != b.num_states || a.num_terminals != b.num_terminals || a.num_nonterminals != b.num_nonterminals) {
        return false;
    }
    let i: usize = 0;
    while (i < a.action_table.len) {
        if (a.action_table[i] != b.action_table[i]) return false;
        i += 1;
    }
    i = 0;
    while (i < a.eof_action_table.len) {
        if (a.eof_action_table[i] != b.eof_action_table[i]) return false;
        i += 1;
    }
    i = 0;
    while (i < a.goto_table.len) {
        if (a.goto_table[i] != b.goto_table[i]) return false;
        i += 1;
    }
    return true;
}

/// Compute SHA-256 hex digest of the encoded binary parse tables for caching & reproducible builds.
pub fn hashParseTables(alloc: std.mem.Allocator, tables: *const CompiledParseTables): LalrpopError![]u8 {
    let blob = try encodeParseTables(alloc, tables);
    defer { unsafe { alloc.free(blob); } }
    let h = sha256(blob);
    let out = unsafe { alloc.alloc(u8, h.len) } catch return LalrpopError.OutOfMemory;
    let i: usize = 0;
    while (i < h.len) {
        out[i] = h[i];
        i += 1;
    }
    return out;
}

/// Roundtrip-verify binary parse table serialization on an `LRStateMachine`.
pub fn verifyBinaryTableRoundtrip(alloc: std.mem.Allocator, sm: *const LRStateMachine): LalrpopError!bool {
    let t1 = try CompiledParseTables.build(alloc, sm);
    defer t1.deinit(alloc);
    let blob = try encodeParseTables(alloc, &t1);
    defer { unsafe { alloc.free(blob); } }
    let t2 = try decodeParseTables(alloc, blob);
    defer t2.deinit(alloc);
    return parseTablesEqual(&t1, &t2);
}

/// Format a compact summary of binary parse table sizes & checksum.
pub fn formatBinaryTableStats(alloc: std.mem.Allocator, sm: *const LRStateMachine): LalrpopError![]u8 {
    let t = try CompiledParseTables.build(alloc, sm);
    defer t.deinit(alloc);
    let blob = try encodeParseTables(alloc, &t);
    defer { unsafe { alloc.free(blob); } }
    let digest = sha256(blob);

    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    try sb.pushStr(alloc, "Binary Parse Table: bytes=");
    try sb.pushUsize(alloc, blob.len);
    try sb.pushStr(alloc, ", states=");
    try sb.pushUsize(alloc, t.num_states);
    try sb.pushStr(alloc, ", sha256=");
    try sb.pushStr(alloc, digest);
    try sb.pushByte(alloc, '\n');
    return try sb.toOwnedSlice(alloc);
}

/// Verify that a binary parse table blob matches an expected SHA-256 hex checksum.
pub fn verifyTableBlobChecksum(blob: []const u8, expected_sha256: []const u8): bool {
    let actual = sha256(blob);
    return strEq(actual, expected_sha256);
}

/// Estimate memory footprint (in bytes) of dense vs comb-compressed parse tables for `sm`.
pub struct TableFootprintEstimate {
    dense_action_bytes: usize;
    dense_goto_bytes: usize;
    total_dense_bytes: usize;
}

pub fn estimateTableFootprint(sm: *const LRStateMachine): TableFootprintEstimate {
    let act_b = sm.numStates() * sm.num_terminals * 4;
    let goto_b = sm.numStates() * sm.num_nonterminals * 4;
    return TableFootprintEstimate {
        dense_action_bytes: act_b,
        dense_goto_bytes: goto_b,
        total_dense_bytes: act_b + goto_b,
    };
}
