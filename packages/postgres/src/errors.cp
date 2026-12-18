// packages/postgres/src/errors.cp
// Pure-CP port of `postgres@4.2.0` `src/errors.js` + PostgreSQL SQLSTATE error fields & classification.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

/// PostgreSQL ErrorResponse / NoticeResponse single-byte field tags (v3.0 wire spec).
pub const FIELD_SEVERITY_LOCAL: u8 = 'S';
pub const FIELD_SEVERITY: u8 = 'V';
pub const FIELD_CODE: u8 = 'C';
pub const FIELD_MESSAGE: u8 = 'M';
pub const FIELD_DETAIL: u8 = 'D';
pub const FIELD_HINT: u8 = 'H';
pub const FIELD_POSITION: u8 = 'P';
pub const FIELD_INTERNAL_POSITION: u8 = 'p';
pub const FIELD_INTERNAL_QUERY: u8 = 'q';
pub const FIELD_WHERE: u8 = 'W';
pub const FIELD_SCHEMA: u8 = 's';
pub const FIELD_TABLE: u8 = 't';
pub const FIELD_COLUMN: u8 = 'c';
pub const FIELD_DATA_TYPE: u8 = 'd';
pub const FIELD_CONSTRAINT: u8 = 'n';
pub const FIELD_FILE: u8 = 'F';
pub const FIELD_LINE: u8 = 'L';
pub const FIELD_ROUTINE: u8 = 'R';

/// Client-side error categories matching `src/errors.js`.
pub enum PgErrorKind {
    Postgres = 0,
    ConnectionClosed = 1,
    ConnectionEnded = 2,
    ConnectionDestroyed = 3,
    ConnectTimeout = 4,
    QueryTimeout = 5,
    NotTaggedCall = 6,
    UnsafeTransaction = 7,
    UndefinedValue = 8,
    MaxPipelineExceeded = 9,
    AuthFailed = 10,
    ProtocolError = 11,
    NotSupported = 12,
    Generic = 13,
}

/// Structured PostgreSQL server or client error (`PostgresError`).
pub struct PostgresError {
    pub kind: PgErrorKind = PgErrorKind.Generic;
    pub name: string = "PostgresError";
    pub severityLocal: string = "";
    pub severity: string = "";
    pub code: string = "";
    pub message: string = "";
    pub detail: string = "";
    pub hint: string = "";
    pub position: string = "";
    pub internalPosition: string = "";
    pub internalQuery: string = "";
    pub whereClause: string = "";
    pub schemaName: string = "";
    pub tableName: string = "";
    pub columnName: string = "";
    pub dataTypeName: string = "";
    pub constraintName: string = "";
    pub file: string = "";
    pub line: string = "";
    pub routine: string = "";
    pub query: string = "";
    pub address: string = "";
    pub port: u16 = 0;

    /// Check if this error is a server-originated SQLSTATE error.
    pub fn isServerError(): bool {
        return _.kind == PgErrorKind.Postgres && _.code.len == 5;
    }

    /// Return the 2-character SQLSTATE class (e.g. `"23"` for integrity constraint violation).
    pub fn sqlStateClass(): string {
        if (_.code.len >= 2) return _.code[0..2];
        return "";
    }

    /// Return true for transient errors that are safe to retry (serialization/deadlock/connection).
    pub fn isRetryable(): bool {
        if (std.mem.eql(u8, _.code, "40001")) return true; // serialization_failure
        if (std.mem.eql(u8, _.code, "40P01")) return true; // deadlock_detected
        if (std.mem.eql(u8, _.code, "57P01")) return true; // admin_shutdown
        if (std.mem.eql(u8, _.code, "57P02")) return true; // crash_shutdown
        if (std.mem.eql(u8, _.code, "57P03")) return true; // cannot_connect_now
        if (_.kind == PgErrorKind.ConnectionClosed || _.kind == PgErrorKind.ConnectTimeout) return true;
        return false;
    }

    /// Check whether this error represents a unique constraint violation (`23505`).
    pub fn isUniqueViolation(): bool {
        return std.mem.eql(u8, _.code, "23505");
    }

    /// Check whether this error represents a foreign key violation (`23503`).
    pub fn isForeignKeyViolation(): bool {
        return std.mem.eql(u8, _.code, "23503");
    }

    /// Check whether this error represents a NOT NULL violation (`23502`).
    pub fn isNotNullViolation(): bool {
        return std.mem.eql(u8, _.code, "23502");
    }

    /// Check whether this error represents a check constraint violation (`23514`).
    pub fn isCheckViolation(): bool {
        return std.mem.eql(u8, _.code, "23514");
    }

    /// Format a human-readable diagnostic summary of this error.
    pub fn format(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, _.name);
        if (_.code.len > 0) {
            try out.append(alloc, '[');
            try out.appendSlice(alloc, _.code);
            try out.append(alloc, ']');
        }
        try out.appendSlice(alloc, ": ");
        try out.appendSlice(alloc, _.message);
        if (_.detail.len > 0) {
            try out.appendSlice(alloc, " (detail: ");
            try out.appendSlice(alloc, _.detail);
            try out.append(alloc, ')');
        }
        if (_.hint.len > 0) {
            try out.appendSlice(alloc, " [hint: ");
            try out.appendSlice(alloc, _.hint);
            try out.append(alloc, ']');
        }
        return out.toOwnedSlice(alloc);
    }
}

/// Parse null-terminated field sequence from PostgreSQL `ErrorResponse` ('E') or `NoticeResponse` ('N') payload.
pub fn parseErrorFields(payload: []const u8): PostgresError {
    let err = PostgresError{ kind: PgErrorKind.Postgres };
    let pos: usize = 0;
    while (pos < payload.len) {
        const tag = payload[pos];
        pos += 1;
        if (tag == 0) break;
        const start = pos;
        while (pos < payload.len && payload[pos] != 0) {
            pos += 1;
        }
        const val = payload[start..pos];
        if (pos < payload.len) pos += 1; // skip NUL

        switch (tag) {
            FIELD_SEVERITY_LOCAL => err.severityLocal = val,
            FIELD_SEVERITY => err.severity = val,
            FIELD_CODE => err.code = val,
            FIELD_MESSAGE => err.message = val,
            FIELD_DETAIL => err.detail = val,
            FIELD_HINT => err.hint = val,
            FIELD_POSITION => err.position = val,
            FIELD_INTERNAL_POSITION => err.internalPosition = val,
            FIELD_INTERNAL_QUERY => err.internalQuery = val,
            FIELD_WHERE => err.whereClause = val,
            FIELD_SCHEMA => err.schemaName = val,
            FIELD_TABLE => err.tableName = val,
            FIELD_COLUMN => err.columnName = val,
            FIELD_DATA_TYPE => err.dataTypeName = val,
            FIELD_CONSTRAINT => err.constraintName = val,
            FIELD_FILE => err.file = val,
            FIELD_LINE => err.line = val,
            FIELD_ROUTINE => err.routine = val,
            else => {},
        }
    }
    return err;
}

/// Factory namespace matching upstream `Errors` in `src/errors.js`.
pub static class Errors {
    pub static fn connection(code: string, message: string, address: string, port: u16): PostgresError {
        let kind = PgErrorKind.ConnectionClosed;
        if (eqIgnoreCase(code, "CONNECT_TIMEOUT")) {
            kind = PgErrorKind.ConnectTimeout;
        } else if (eqIgnoreCase(code, "CONNECTION_ENDED")) {
            kind = PgErrorKind.ConnectionEnded;
        } else if (eqIgnoreCase(code, "CONNECTION_DESTROYED")) {
            kind = PgErrorKind.ConnectionDestroyed;
        }
        return PostgresError{
            kind: kind,
            code: code,
            message: message,
            address: address,
            port: port,
        };
    }

    pub static fn generic(code: string, message: string): PostgresError {
        let kind = PgErrorKind.Generic;
        if (eqIgnoreCase(code, "UNDEFINED_VALUE")) {
            kind = PgErrorKind.UndefinedValue;
        } else if (eqIgnoreCase(code, "NOT_TAGGED_CALL")) {
            kind = PgErrorKind.NotTaggedCall;
        } else if (eqIgnoreCase(code, "UNSAFE_TRANSACTION")) {
            kind = PgErrorKind.UnsafeTransaction;
        } else if (eqIgnoreCase(code, "QUERY_TIMEOUT")) {
            kind = PgErrorKind.QueryTimeout;
        }
        return PostgresError{
            kind: kind,
            code: code,
            message: message,
        };
    }

    pub static fn notSupported(feature: string): PostgresError {
        return PostgresError{
            kind: PgErrorKind.NotSupported,
            code: "NOT_SUPPORTED",
            message: feature,
        };
    }

    pub static fn authFailed(message: string): PostgresError {
        return PostgresError{
            kind: PgErrorKind.AuthFailed,
            code: "28P01",
            message: message,
        };
    }

    pub static fn protocol(message: string): PostgresError {
        return PostgresError{
            kind: PgErrorKind.ProtocolError,
            code: "08P01",
            message: message,
        };
    }

    pub static fn queryError(base: PostgresError, querySql: string): PostgresError {
        return PostgresError{
            kind: base.kind,
            name: base.name,
            severityLocal: base.severityLocal,
            severity: base.severity,
            code: base.code,
            message: base.message,
            detail: base.detail,
            hint: base.hint,
            position: base.position,
            query: querySql,
            address: base.address,
            port: base.port,
        };
    }
}

/// Human-readable description for common PostgreSQL SQLSTATE 2-char classes.
pub fn describeSqlStateClass(classCode: string): string {
    if (std.mem.eql(u8, classCode, "00")) return "Successful Completion";
    if (std.mem.eql(u8, classCode, "01")) return "Warning";
    if (std.mem.eql(u8, classCode, "02")) return "No Data";
    if (std.mem.eql(u8, classCode, "08")) return "Connection Exception";
    if (std.mem.eql(u8, classCode, "22")) return "Data Exception";
    if (std.mem.eql(u8, classCode, "23")) return "Integrity Constraint Violation";
    if (std.mem.eql(u8, classCode, "25")) return "Invalid Transaction State";
    if (std.mem.eql(u8, classCode, "28")) return "Invalid Authorization Specification";
    if (std.mem.eql(u8, classCode, "3D")) return "Invalid Catalog Name";
    if (std.mem.eql(u8, classCode, "40")) return "Transaction Rollback";
    if (std.mem.eql(u8, classCode, "42")) return "Syntax Error or Access Rule Violation";
    if (std.mem.eql(u8, classCode, "53")) return "Insufficient Resources";
    if (std.mem.eql(u8, classCode, "57")) return "Operator Intervention";
    if (std.mem.eql(u8, classCode, "58")) return "System Error";
    return "Unknown SQLSTATE Class";
}
