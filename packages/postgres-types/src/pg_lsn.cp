// PostgreSQL Write-Ahead Log Sequence Number (`PG_LSN`) type.
// 1:1 port of crates.io/postgres-types@0.2.15 src/pg_lsn.rs.
const std = @import("std");
import {
    IsNull,
    ByteBuf,
    lsnToSql,
    lsnFromSql,
} from "../../postgres-protocol/src/index.cp";
import { Type } from "./type_gen.cp";

/// Postgres `PG_LSN` type, mirroring `postgres_types::PgLsn`.
pub struct PgLsn {
    pub raw: u64,

    pub static fn fromU64(v: u64): PgLsn {
        return PgLsn { raw: v };
    }

    pub fn toU64(): u64 {
        return _.raw;
    }

    /// Parses a PostgreSQL LSN string in `"X/Y"` hexadecimal format (e.g. `"16/B374D848"`).
    pub static fn fromStr(lsn_str: []const u8): !PgLsn {
        const slash = std.mem.indexOfScalar(u8, lsn_str, '/') orelse return error.ParseLsnError;
        const hi_str = lsn_str[0..slash];
        const lo_str = lsn_str[slash + 1 ..];
        if (hi_str.len == 0 or lo_str.len == 0) {
            return error.ParseLsnError;
        }
        const hi = std.fmt.parseInt(u64, hi_str, 16) catch return error.ParseLsnError;
        const lo = std.fmt.parseInt(u64, lo_str, 16) catch return error.ParseLsnError;
        if (hi > 0xFFFFFFFF or lo > 0xFFFFFFFF) {
            return error.ParseLsnError;
        }
        return PgLsn { raw: (hi << 32) | lo };
    }

    /// Formats this LSN as uppercase `"X/Y"` hexadecimal string.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        const hi: u32 = @intCast(_.raw >> 32);
        const lo: u32 = @intCast(_.raw & 0xFFFFFFFF);
        return std.fmt.allocPrint(alloc, "{X}/{X}", .{ hi, lo });
    }

    pub fn eql(other: PgLsn): bool {
        return _.raw == other.raw;
    }

    pub fn cmp(other: PgLsn): i8 {
        if (_.raw < other.raw) return -1;
        if (_.raw > other.raw) return 1;
        return 0;
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.PG_LSN);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !PgLsn {
        if (!PgLsn.accepts(ty)) return error.WrongType;
        const v = try lsnFromSql(raw);
        return PgLsn { raw: v };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!PgLsn.accepts(ty)) return error.WrongType;
        try lsnToSql(_.raw, out);
        return IsNull.No;
    }
}
