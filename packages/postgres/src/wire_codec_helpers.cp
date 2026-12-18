// packages/postgres/src/wire_codec_helpers.cp
// Extended PostgreSQL v3.0 wire parsers (ParameterDescription, NegotiateProtocolVersion,
// CopyBothResponse), BackendMockEncoder for loopback testing, and Postgres URI serializer.

const std = @import("std");
import { readU16BE, readU32BE, writeU16BE, writeU32BE } from "cap:bin";
import { WireFormat } from "./types.cp";
import { PostgresOptions, SslMode } from "./startup.cp";
import { ColumnMeta, BE_AUTH, BE_PARAM_STATUS, BE_BACKEND_KEY_DATA, BE_READY_FOR_QUERY, BE_ROW_DESCRIPTION, BE_DATA_ROW, BE_COMMAND_COMPLETE, BE_ERROR_RESPONSE, BE_PARSE_COMPLETE, BE_BIND_COMPLETE, BE_NOTIFICATION } from "./protocol.cp";

pub const BE_NEGOTIATE_PROTOCOL: u8 = 'v';
pub const BE_COPY_BOTH_RESPONSE: u8 = 'W';

/// Parsed `ParameterDescription` ('t') message listing expected parameter type OIDs.
pub struct ParamDescription {
    pub paramOids: std.ArrayListUnmanaged(u32) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.paramOids.deinit(alloc);
    }
}

pub fn parseParameterDescription(alloc: std.mem.Allocator, payload: []const u8): ParamDescription! {
    let desc = ParamDescription{};
    errdefer desc.deinit(alloc);
    if (payload.len < 2) return desc;
    const count = usize((readU16BE(payload, 0) ?? 0));
    let i: usize = 0;
    while (i < count && 2 + i * 4 + 4 <= payload.len) {
        try desc.paramOids.append(alloc, (readU32BE(payload, 2 + i * 4) ?? 0));
        i += 1;
    }
    return desc;
}

/// Parsed `NegotiateProtocolVersion` ('v') message.
pub struct NegotiateProtocolMsg {
    pub newestMinorVersion: u32 = 0;
    pub unrecognizedOptions: std.ArrayListUnmanaged(string) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.unrecognizedOptions.deinit(alloc);
    }
}

pub fn parseNegotiateProtocolVersion(alloc: std.mem.Allocator, payload: []const u8): NegotiateProtocolMsg! {
    let msg = NegotiateProtocolMsg{};
    errdefer msg.deinit(alloc);
    if (payload.len < 8) return msg;
    msg.newestMinorVersion = (readU32BE(payload, 0) ?? 0);
    const count = usize((readU32BE(payload, 4) ?? 0));
    let pos: usize = 8;
    let i: usize = 0;
    while (i < count && pos < payload.len) {
        const start = pos;
        while (pos < payload.len && payload[pos] != 0) pos += 1;
        try msg.unrecognizedOptions.append(alloc, payload[start..pos]);
        if (pos < payload.len) pos += 1;
        i += 1;
    }
    return msg;
}

/// Serialize `PostgresOptions` back to a canonical `postgres://` connection URI.
pub fn formatPostgresUrl(alloc: std.mem.Allocator, opts: PostgresOptions, redactPassword: bool): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "postgres://");
    if (opts.user.len > 0) {
        try out.appendSlice(alloc, opts.user);
        if (opts.password.len > 0) {
            try out.append(alloc, ':');
            if (redactPassword) {
                try out.appendSlice(alloc, "***");
            } else {
                try out.appendSlice(alloc, opts.password);
            }
        }
        try out.append(alloc, '@');
    }
    if (std.mem.indexOfScalar(u8, opts.host, ':') != null) {
        try out.append(alloc, '[');
        try out.appendSlice(alloc, opts.host);
        try out.append(alloc, ']');
    } else {
        try out.appendSlice(alloc, opts.host);
    }
    const portStr = try std.fmt.allocPrint(alloc, ":{d}/", .{ opts.port });
    defer alloc.free(portStr);
    try out.appendSlice(alloc, portStr);
    try out.appendSlice(alloc, opts.database);

    const sslStr = switch (opts.ssl) {
        SslMode.Disable => "disable",
        SslMode.Allow => "allow",
        SslMode.Prefer => "prefer",
        SslMode.Require => "require",
        SslMode.VerifyCa => "verify-ca",
        SslMode.VerifyFull => "verify-full",
    };
    const qs = try std.fmt.allocPrint(alloc, "?sslmode={s}", .{ sslStr });
    defer alloc.free(qs);
    try out.appendSlice(alloc, qs);
    if (opts.applicationName.len > 0) {
        try out.appendSlice(alloc, "&application_name=");
        try out.appendSlice(alloc, opts.applicationName);
    }
    return out.toOwnedSlice(alloc);
}

/// Backend wire frame builder for deterministic protocol loopback and unit tests.
pub struct BackendFrameBuilder {
    pub buf: std.ArrayListUnmanaged(u8);

    pub static fn init(): BackendFrameBuilder {
        return BackendFrameBuilder{ buf: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    fn appendFrame(*_, alloc: std.mem.Allocator, tag: u8, payload: []const u8): void! {
        try _.buf.append(alloc, tag);
        let lenBuf: [4]u8 = undefined;
        writeU32BE(&lenBuf, 0, u32(payload.len + 4));
        try _.buf.appendSlice(alloc, &lenBuf);
        try _.buf.appendSlice(alloc, payload);
    }

    pub fn writeAuthOk(*_, alloc: std.mem.Allocator): void! {
        try _.appendFrame(alloc, BE_AUTH, "\x00\x00\x00\x00");
    }

    pub fn writeAuthMd5(*_, alloc: std.mem.Allocator, salt: [4]u8): void! {
        let p: [8]u8 = [0, 0, 0, 5, salt[0], salt[1], salt[2], salt[3]];
        try _.appendFrame(alloc, BE_AUTH, &p);
    }

    pub fn writeParamStatus(*_, alloc: std.mem.Allocator, name: string, value: string): void! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, name);
        try p.append(alloc, 0);
        try p.appendSlice(alloc, value);
        try p.append(alloc, 0);
        try _.appendFrame(alloc, BE_PARAM_STATUS, p.items);
    }

    pub fn writeBackendKeyData(*_, alloc: std.mem.Allocator, pid: i32, secret: i32): void! {
        let p: [8]u8 = undefined;
        const pu: u32 = @bitCast(pid);
        const su: u32 = @bitCast(secret);
        writeU32BE(&p, 0, pu);
        writeU32BE(&p, 4, su);
        try _.appendFrame(alloc, BE_BACKEND_KEY_DATA, &p);
    }

    pub fn writeReadyForQuery(*_, alloc: std.mem.Allocator, statusByte: u8): void! {
        let p: [1]u8 = [statusByte];
        try _.appendFrame(alloc, BE_READY_FOR_QUERY, &p);
    }

    pub fn writeParseComplete(*_, alloc: std.mem.Allocator): void! {
        try _.appendFrame(alloc, BE_PARSE_COMPLETE, "");
    }

    pub fn writeBindComplete(*_, alloc: std.mem.Allocator): void! {
        try _.appendFrame(alloc, BE_BIND_COMPLETE, "");
    }

    pub fn writeRowDescription(*_, alloc: std.mem.Allocator, cols: []const ColumnMeta): void! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        let cnt: [2]u8 = undefined;
        writeU16BE(&cnt, 0, u16(cols.len));
        try p.appendSlice(alloc, &cnt);
        let i: usize = 0;
        while (i < cols.len) {
            const c = cols[i];
            try p.appendSlice(alloc, c.name);
            try p.append(alloc, 0);
            let meta: [18]u8 = undefined;
            writeU32BE(&meta, 0, c.tableOid);
            const attrU: u16 = @bitCast(c.columnAttr);
            writeU16BE(&meta, 4, attrU);
            writeU32BE(&meta, 6, c.typeOid);
            const szU: u16 = @bitCast(c.typeSize);
            writeU16BE(&meta, 10, szU);
            const modU: u32 = @bitCast(c.typeMod);
            writeU32BE(&meta, 12, modU);
            writeU16BE(&meta, 16, if (c.format == WireFormat.Binary) 1 else 0);
            try p.appendSlice(alloc, &meta);
            i += 1;
        }
        try _.appendFrame(alloc, BE_ROW_DESCRIPTION, p.items);
    }

    pub fn writeDataRow(*_, alloc: std.mem.Allocator, cells: []const ([]const u8)?): void! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        let cnt: [2]u8 = undefined;
        writeU16BE(&cnt, 0, u16(cells.len));
        try p.appendSlice(alloc, &cnt);
        let i: usize = 0;
        while (i < cells.len) {
            let lenBuf: [4]u8 = undefined;
            if (cell := cells[i]) {
                writeU32BE(&lenBuf, 0, u32(cell.len));
                try p.appendSlice(alloc, &lenBuf);
                try p.appendSlice(alloc, cell);
            } else {
                const neg: u32 = @bitCast(@as(i32, -1));
                writeU32BE(&lenBuf, 0, neg);
                try p.appendSlice(alloc, &lenBuf);
            }
            i += 1;
        }
        try _.appendFrame(alloc, BE_DATA_ROW, p.items);
    }

    pub fn writeCommandComplete(*_, alloc: std.mem.Allocator, tag: string): void! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, tag);
        try p.append(alloc, 0);
        try _.appendFrame(alloc, BE_COMMAND_COMPLETE, p.items);
    }

    pub fn writeErrorResponse(*_, alloc: std.mem.Allocator, severity: string, code: string, message: string): void! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.append(alloc, 'S');
        try p.appendSlice(alloc, severity);
        try p.append(alloc, 0);
        try p.append(alloc, 'C');
        try p.appendSlice(alloc, code);
        try p.append(alloc, 0);
        try p.append(alloc, 'M');
        try p.appendSlice(alloc, message);
        try p.append(alloc, 0);
        try p.append(alloc, 0);
        try _.appendFrame(alloc, BE_ERROR_RESPONSE, p.items);
    }

    pub fn writeNotification(*_, alloc: std.mem.Allocator, pid: i32, channel: string, payload: string): void! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        let pidBuf: [4]u8 = undefined;
        const pu: u32 = @bitCast(pid);
        writeU32BE(&pidBuf, 0, pu);
        try p.appendSlice(alloc, &pidBuf);
        try p.appendSlice(alloc, channel);
        try p.append(alloc, 0);
        try p.appendSlice(alloc, payload);
        try p.append(alloc, 0);
        try _.appendFrame(alloc, BE_NOTIFICATION, p.items);
    }
}

/// Active cancel-request registry mapping client query IDs to backend `(pid, secretKey)`.
pub struct CancelEntry {
    pub queryId: u64 = 0;
    pub processId: i32 = 0;
    pub secretKey: i32 = 0;
    pub cancelRequested: bool = false;
}

pub struct CancelRegistry {
    pub entries: std.ArrayListUnmanaged(CancelEntry);

    pub static fn init(): CancelRegistry {
        return CancelRegistry{ entries: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn register(*_, alloc: std.mem.Allocator, queryId: u64, pid: i32, secret: i32): void! {
        try _.entries.append(alloc, CancelEntry{
            queryId: queryId,
            processId: pid,
            secretKey: secret,
        });
    }

    pub fn markCancel(*_, queryId: u64): CancelEntry? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].queryId == queryId) {
                _.entries.items[i].cancelRequested = true;
                return _.entries.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn remove(*_, queryId: u64): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].queryId == queryId) {
                * = _.entries.swapRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// Entry parsed from a `~/.pgpass` file (`hostname:port:database:username:password`).
pub struct PgPassEntry {
    pub host: string = "*";
    pub port: string = "*";
    pub database: string = "*";
    pub user: string = "*";
    pub password: string = "";
}

/// Lookup matching password from `~/.pgpass` text contents.
pub fn lookupPgPass(pgpassContent: string, host: string, port: u16, database: string, user: string): string? {
    let portBuf: [16]u8 = undefined;
    const portStr = std.fmt.bufPrint(&portBuf, "{d}", .{ port }) catch return null;

    let lines = std.mem.splitScalar(u8, pgpassContent, '\n');
    while (rawLine := lines.next()) {
        let line = rawLine;
        if (line.len > 0 && line[line.len - 1] == '\r') line = line[0 .. line.len - 1];
        if (line.len == 0 || line[0] == '#') continue;

        let parts: [5]string = ["", "", "", "", ""];
        let pIdx: usize = 0;
        let start: usize = 0;
        let i: usize = 0;
        while (i < line.len && pIdx < 4) {
            if (line[i] == ':') {
                parts[pIdx] = line[start..i];
                pIdx += 1;
                start = i + 1;
            }
            i += 1;
        }
        if (pIdx != 4) continue;
        parts[4] = line[start..];

        const hostOk = std.mem.eql(u8, parts[0], "*") || std.mem.eql(u8, parts[0], host);
        const portOk = std.mem.eql(u8, parts[1], "*") || std.mem.eql(u8, parts[1], portStr);
        const dbOk = std.mem.eql(u8, parts[2], "*") || std.mem.eql(u8, parts[2], database);
        const userOk = std.mem.eql(u8, parts[3], "*") || std.mem.eql(u8, parts[3], user);
        if (hostOk && portOk && dbOk && userOk) {
            return parts[4];
        }
    }
    return null;
}

/// Parse libpq key=value connection string (`host=db.local port=5432 dbname=app user=admin`).
pub fn parseLibpqConnString(dsn: string): PostgresOptions {
    let opts = PostgresOptions{};
    let i: usize = 0;
    while (i < dsn.len) {
        while (i < dsn.len && (dsn[i] == ' ' || dsn[i] == '\t' || dsn[i] == '\n' || dsn[i] == '\r')) i += 1;
        if (i >= dsn.len) break;
        const kStart = i;
        while (i < dsn.len && dsn[i] != '=' && dsn[i] != ' ') i += 1;
        const key = dsn[kStart..i];
        while (i < dsn.len && dsn[i] == ' ') i += 1;
        if (i >= dsn.len || dsn[i] != '=') break;
        i += 1;
        while (i < dsn.len && dsn[i] == ' ') i += 1;
        if (i >= dsn.len) break;

        let val: string = "";
        if (dsn[i] == '\'') {
            i += 1;
            const vStart = i;
            while (i < dsn.len && dsn[i] != '\'') i += 1;
            val = dsn[vStart..i];
            if (i < dsn.len) i += 1;
        } else {
            const vStart = i;
            while (i < dsn.len && dsn[i] != ' ' && dsn[i] != '\t' && dsn[i] != '\n' && dsn[i] != '\r') i += 1;
            val = dsn[vStart..i];
        }

        if (std.mem.eql(u8, key, "host")) {
            opts.host = val;
        } else if (std.mem.eql(u8, key, "port")) {
            opts.port = std.fmt.parseInt(u16, val, 10) catch 5432;
        } else if (std.mem.eql(u8, key, "dbname") || std.mem.eql(u8, key, "database")) {
            opts.database = val;
        } else if (std.mem.eql(u8, key, "user")) {
            opts.user = val;
        } else if (std.mem.eql(u8, key, "password")) {
            opts.password = val;
        } else if (std.mem.eql(u8, key, "application_name")) {
            opts.applicationName = val;
        } else if (std.mem.eql(u8, key, "connect_timeout")) {
            opts.connectTimeoutSec = std.fmt.parseInt(u32, val, 10) catch 30;
        }
    }
    return opts;
}
