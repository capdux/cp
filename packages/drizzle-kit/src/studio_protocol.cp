// Drizzle Studio HTTP/JSON-RPC Protocol Router, CORS Headers, Parameter Binding,
// Error Envelopes, and CSV/JSON Row Exporters.
// Ported from drizzle-kit@0.31.11 (src/serializer/studio.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    Dialect,
    SqlBuilder,
    StringPair,
    eqlIgnoreCase,
} from "./types.cp";
import { PgSchema } from "./pg_schema.cp";
import {
    StudioAction,
    StudioRowsQuery,
    buildStudioSelectQuery,
    buildStudioCountQuery,
    buildStudioInsertQuery,
    buildStudioUpdateQuery,
    buildStudioDeleteQuery,
    buildStudioPgInitJson,
} from "./studio.cp";

// ============================================================================
// CORS & HTTP Response Helpers for `https://local.drizzle.studio`
// ============================================================================

pub const STUDIO_ALLOWED_ORIGIN: []const u8 = "https://local.drizzle.studio";

pub fn buildStudioCorsHeaders(allocator: std.mem.Allocator, origin: []const u8): ![]u8 {
    const eff_origin = if (origin.len > 0) origin else STUDIO_ALLOWED_ORIGIN;
    return try std.fmt.allocPrint(
        allocator,
        "Access-Control-Allow-Origin: {s}\r\nAccess-Control-Allow-Methods: GET, POST, OPTIONS\r\nAccess-Control-Allow-Headers: Content-Type, Authorization\r\nAccess-Control-Allow-Credentials: true\r\n",
        .{eff_origin},
    );
}

/// Formats a standard JSON error envelope for Drizzle Studio clients.
pub fn buildStudioErrorJson(allocator: std.mem.Allocator, code: []const u8, message: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "{ \"ok\": false, \"error\": { \"code\": ");
    try sb.appendJsonString(allocator, code);
    try sb.append(allocator, ", \"message\": ");
    try sb.appendJsonString(allocator, message);
    try sb.append(allocator, " } }");
    return try sb.toOwnedSlice(allocator);
}

/// Formats a standard JSON success envelope wrapping a raw JSON `data_json` payload.
pub fn buildStudioOkJson(allocator: std.mem.Allocator, data_json: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "{ \"ok\": true, \"data\": ");
    try sb.append(allocator, data_json);
    try sb.append(allocator, " }");
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// Studio Request Dispatch Planner
// ============================================================================

pub struct StudioDispatchRequest {
    pub action: StudioAction = .unknown,
    pub dialect: Dialect = .postgresql,
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub table: []const u8 = "",
    pub raw_sql: []const u8 = "",
    pub limit: usize = 50,
    pub offset: usize = 0,
    pub values: []const StringPair = &.{},
    pub pk_where: []const StringPair = &.{},
}

pub struct StudioDispatchPlan {
    pub ok: bool = true,
    pub sql_to_run: []u8 = &.{},
    pub response_json: []u8 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.sql_to_run.len > 0) unsafe { allocator.free(_.sql_to_run); }
        if (_.response_json.len > 0) unsafe { allocator.free(_.response_json); }
    }
}

/// Routes a `StudioDispatchRequest` into either a direct JSON response (for `init`)
/// or the exact SQL statement to execute against the connected database.
pub fn dispatchStudioRequest(
    allocator: std.mem.Allocator,
    req: StudioDispatchRequest,
    pg_schema: PgSchema?,
): !StudioDispatchPlan {
    switch (req.action) {
        .init => {
            if (ps := pg_schema) {
                const meta = try buildStudioPgInitJson(allocator, ps);
                defer { unsafe { allocator.free(meta); } }
                return StudioDispatchPlan{
                    .ok = true,
                    .response_json = try buildStudioOkJson(allocator, meta),
                };
            }
            return StudioDispatchPlan{
                .ok = true,
                .response_json = try buildStudioOkJson(allocator, "{ \"version\": \"6.0\" }"),
            };
        },
        .query, .proxy => {
            if (req.raw_sql.len == 0) {
                return StudioDispatchPlan{
                    .ok = false,
                    .response_json = try buildStudioErrorJson(allocator, "EMPTY_SQL", "Query SQL cannot be empty"),
                };
            }
            return StudioDispatchPlan{
                .ok = true,
                .sql_to_run = try unsafe { allocator.dupe(u8, req.raw_sql) },
            };
        },
        .rows => {
            const sql = try buildStudioSelectQuery(allocator, StudioRowsQuery{
                .dialect = req.dialect,
                .schema = req.schema,
                .table = req.table,
                .limit = req.limit,
                .offset = req.offset,
            });
            return StudioDispatchPlan{ .ok = true, .sql_to_run = sql };
        },
        .insert_row => {
            const sql = try buildStudioInsertQuery(allocator, req.dialect, req.schema, req.table, req.values);
            return StudioDispatchPlan{ .ok = true, .sql_to_run = sql };
        },
        .update_row => {
            const sql = try buildStudioUpdateQuery(allocator, req.dialect, req.schema, req.table, req.values, req.pk_where);
            return StudioDispatchPlan{ .ok = true, .sql_to_run = sql };
        },
        .delete_row => {
            const sql = try buildStudioDeleteQuery(allocator, req.dialect, req.schema, req.table, req.pk_where);
            return StudioDispatchPlan{ .ok = true, .sql_to_run = sql };
        },
        else => {
            return StudioDispatchPlan{
                .ok = false,
                .response_json = try buildStudioErrorJson(allocator, "UNKNOWN_ACTION", "Unsupported Drizzle Studio action"),
            };
        },
    }
}

// ============================================================================
// CSV Row Exporter (RFC 4180 compliant for Studio Data Export)
// ============================================================================

/// Exports tabular rows to RFC 4180 CSV format.
pub fn exportRowsToCsv(
    allocator: std.mem.Allocator,
    headers: []const []const u8,
    rows: []const []const []const u8,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try appendCsvRow(allocator, &sb, headers);
    for (row of rows) {
        try appendCsvRow(allocator, &sb, row);
    }
    return try sb.toOwnedSlice(allocator);
}

fn appendCsvRow(allocator: std.mem.Allocator, sb: *SqlBuilder, cells: []const []const u8): !void {
    let i: usize = 0;
    while (i < cells.len) {
        if (i > 0) try sb.appendByte(allocator, ',');
        const cell = cells[i];
        let needs_quote = false;
        for (c of cell) {
            if (c == ',' or c == '"' or c == '\n' or c == '\r') {
                needs_quote = true;
                break;
            }
        }
        if (needs_quote) {
            try sb.appendByte(allocator, '"');
            for (c of cell) {
                if (c == '"') {
                    try sb.append(allocator, "\"\"");
                } else {
                    try sb.appendByte(allocator, c);
                }
            }
            try sb.appendByte(allocator, '"');
        } else {
            try sb.append(allocator, cell);
        }
        i += 1;
    }
    try sb.appendByte(allocator, '\n');
}
