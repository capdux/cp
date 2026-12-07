// Special PostgreSQL infinity wrappers for `DATE` and `TIMESTAMP` / `TIMESTAMPTZ`.
// 1:1 port of crates.io/postgres-types@0.2.15 src/special.rs.
const std = @import("std");
import {
    IsNull,
    ByteBuf,
    dateToSql,
    dateFromSql,
    timestampToSql,
    timestampFromSql,
} from "../../postgres-protocol/src/index.cp";
import { Type } from "./type_gen.cp";

/// Wrapper representing `infinity`, `-infinity`, or a finite PostgreSQL `DATE` (days since 2000-01-01).
/// Mirrors `postgres_types::Date<T>`.
pub union SpecialDate {
    PosInfinity: void,
    NegInfinity: void,
    Value: i32,

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.DATE);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !SpecialDate {
        if (!SpecialDate.accepts(ty)) return error.WrongType;
        const v = try dateFromSql(raw);
        if (v == std.math.maxInt(i32)) return SpecialDate { PosInfinity: {} };
        if (v == std.math.minInt(i32)) return SpecialDate { NegInfinity: {} };
        return SpecialDate { Value: v };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!SpecialDate.accepts(ty)) return error.WrongType;
        const v: i32 = switch (_.*) {
            .PosInfinity => std.math.maxInt(i32),
            .NegInfinity => std.math.minInt(i32),
            .Value => |d| d,
        };
        try dateToSql(v, out);
        return IsNull.No;
    }

    pub fn eql(other: SpecialDate): bool {
        return switch (_.*) {
            .PosInfinity => switch (other) { .PosInfinity => true, else => false },
            .NegInfinity => switch (other) { .NegInfinity => true, else => false },
            .Value => |a| switch (other) { .Value => |b| a == b, else => false },
        };
    }
}

/// Wrapper representing `infinity`, `-infinity`, or a finite PostgreSQL `TIMESTAMP` / `TIMESTAMPTZ`
/// (microseconds since 2000-01-01 00:00:00).
/// Mirrors `postgres_types::Timestamp<T>`.
pub union SpecialTimestamp {
    PosInfinity: void,
    NegInfinity: void,
    Value: i64,

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.TIMESTAMP) or ty.eql(Type.TIMESTAMPTZ);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !SpecialTimestamp {
        if (!SpecialTimestamp.accepts(ty)) return error.WrongType;
        const v = try timestampFromSql(raw);
        if (v == std.math.maxInt(i64)) return SpecialTimestamp { PosInfinity: {} };
        if (v == std.math.minInt(i64)) return SpecialTimestamp { NegInfinity: {} };
        return SpecialTimestamp { Value: v };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!SpecialTimestamp.accepts(ty)) return error.WrongType;
        const v: i64 = switch (_.*) {
            .PosInfinity => std.math.maxInt(i64),
            .NegInfinity => std.math.minInt(i64),
            .Value => |t| t,
        };
        try timestampToSql(v, out);
        return IsNull.No;
    }

    pub fn eql(other: SpecialTimestamp): bool {
        return switch (_.*) {
            .PosInfinity => switch (other) { .PosInfinity => true, else => false },
            .NegInfinity => switch (other) { .NegInfinity => true, else => false },
            .Value => |a| switch (other) { .Value => |b| a == b, else => false },
        };
    }
}
