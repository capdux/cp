// Source: npm/postgres@4.2.0 (https://github.com/porsager/postgres, Unlicense) | Upstream LOC: 6736 -> CP LOC: 5436 (80.7%)
// Unified entry point for pure-CP postgres@4.2.0 client (SqlClient, TransactionScope, Diagnostics, re-exports)

const std = @import("std");

pub const VERSION: string = "4.2.0";

export {
    FIELD_SEVERITY_LOCAL,
    FIELD_SEVERITY,
    FIELD_CODE,
    FIELD_MESSAGE,
    FIELD_DETAIL,
    FIELD_HINT,
    FIELD_POSITION,
    FIELD_SCHEMA,
    FIELD_TABLE,
    FIELD_COLUMN,
    FIELD_CONSTRAINT,
    PgErrorKind,
    PostgresError,
    parseErrorFields,
    Errors,
    describeSqlStateClass,
} from "./errors.cp";

export {
    OID_BOOL,
    OID_BYTEA,
    OID_INT2,
    OID_INT4,
    OID_INT8,
    OID_FLOAT4,
    OID_FLOAT8,
    OID_TEXT,
    OID_VARCHAR,
    OID_JSON,
    OID_JSONB,
    OID_UUID,
    OID_DATE,
    OID_TIMESTAMP,
    OID_TIMESTAMPTZ,
    OID_NUMERIC,
    OID_BOOL_ARRAY,
    OID_INT4_ARRAY,
    OID_INT8_ARRAY,
    OID_TEXT_ARRAY,
    OID_UUID_ARRAY,
    PG_EPOCH_OFFSET_US,
    WireFormat,
    PgValueKind,
    PgValue,
    inferOid,
    elementToArrayOid,
    arrayToElementOid,
    supportsBinaryOid,
    encodeTextValue,
    encodeBinaryValue,
    decodeBinaryValue,
    decodeTextValue,
    encodeByteaHex,
    decodeByteaHex,
    encodeUuidBinary,
    decodeUuidBinary,
    parsePgTextArray,
    toCamel,
    fromCamel,
} from "./types.cp";

export {
    PROTOCOL_VERSION_3_0,
    SSL_REQUEST_CODE,
    CANCEL_REQUEST_CODE,
    FE_BIND,
    FE_CLOSE,
    FE_COPY_DATA,
    FE_COPY_DONE,
    FE_COPY_FAIL,
    FE_DESCRIBE,
    FE_EXECUTE,
    FE_FLUSH,
    FE_PARSE,
    FE_PASSWORD,
    FE_QUERY,
    FE_SYNC,
    FE_TERMINATE,
    BE_AUTH,
    BE_BACKEND_KEY_DATA,
    BE_BIND_COMPLETE,
    BE_CLOSE_COMPLETE,
    BE_COMMAND_COMPLETE,
    BE_DATA_ROW,
    BE_EMPTY_QUERY,
    BE_ERROR_RESPONSE,
    BE_NO_DATA,
    BE_NOTICE_RESPONSE,
    BE_NOTIFICATION,
    BE_PARAM_STATUS,
    BE_PARSE_COMPLETE,
    BE_READY_FOR_QUERY,
    BE_ROW_DESCRIPTION,
    WireWriter,
    BackendFrame,
    readBackendFrame,
    ColumnMeta,
    parseRowDescription,
    parseDataRow,
    ParamStatus,
    parseParameterStatus,
    BackendKeyData,
    parseBackendKeyData,
    NotificationMsg,
    parseNotificationResponse,
    CommandTag,
    parseCommandComplete,
    TxIndicator,
    parseReadyForQuery,
} from "./protocol.cp";

export {
    SqlIdentifier,
    escapeIdentifier,
    escapeLiteral,
    ColumnValue,
    BuiltQuery,
    SqlBuilder,
    SqlContext,
    detectSqlContext,
    stripSqlComments,
    buildTemplate,
} from "./build.cp";

export {
    SslMode,
    parseSslMode,
    PostgresOptions,
    parsePostgresUrl,
    AuthKind,
    AuthRequest,
    parseAuthRequest,
    computeMd5Password,
    scramHi,
    ScramClient,
    StartupPhase,
    StartupSession,
} from "./startup.cp";

export {
    QueryPhase,
    PgRow,
    QueryResult,
    CachedStatement,
    StatementCache,
    QueryOpts,
    ActiveQuery,
    ConnState,
    Connection,
} from "./connection.cp";

export {
    PoolWaiter,
    PoolStats,
    Pool,
    INV_WRITE,
    INV_READ,
    LargeObjectHandle,
    WalMessageKind,
    WalBegin,
    WalCommit,
    WalRelation,
    parseWalKind,
    parseWalBegin,
    parseWalCommit,
    parseWalRelation,
    formatLsn,
    parseLsn,
    matchesSubscribePattern,
} from "./pool.cp";

export {
    PG_DATE_EPOCH_DAYS,
    PgDate,
    unixDaysToCivil,
    civilToUnixDays,
    parseIsoDate,
    PgTime,
    PgInterval,
    NUMERIC_POS,
    NUMERIC_NEG,
    NUMERIC_NAN,
    NUMERIC_PINF,
    NUMERIC_NINF,
    decodeNumericBinary,
    PgInet,
    PgPoint,
    PgCircle,
    BinaryArrayView,
    decodeBinaryArray,
    CustomTypeEntry,
    CustomTypeRegistry,
} from "./codecs_ext.cp";

export {
    PGCOPY_SIGNATURE,
    CopyFormat,
    CopyResponseMeta,
    parseCopyResponse,
    encodeCopyTextRow,
    decodeCopyTextRow,
    writeCopyBinaryHeader,
    isValidCopyBinaryHeader,
    writeCopyBinaryTuple,
    writeCopyBinaryTrailer,
    CopyInSession,
    HostEndpoint,
    HostFailoverSelector,
} from "./copy_stream.cp";

export {
    WalColTag,
    WalTupleCol,
    WalTuple,
    parseWalTuple,
    WalInsert,
    parseWalInsert,
    WalUpdate,
    parseWalUpdate,
    WalDelete,
    parseWalDelete,
    WalTruncate,
    parseWalTruncate,
    PrimaryKeepalive,
    parsePrimaryKeepalive,
    encodeStandbyStatusUpdate,
    SubscriptionEntry,
    SubscribeRouter,
} from "./replication.cp";

export {
    SortDir,
    OrderByItem,
    buildUpsertQuery,
    buildOrderLimitClause,
    buildDeclareCursorSql,
    buildFetchCursorSql,
    buildCloseCursorSql,
    QueryBatchPipeline,
    SlowQueryRecord,
    QueryDiagnostics,
} from "./sql_helpers.cp";

export {
    ColumnTransform,
    transformColumnName,
    NamedParam,
    RewrittenNamedQuery,
    rewriteNamedParams,
    resultScalar,
    resultPluckColumn,
    CursorPhase,
    QueryCursor,
    ExplainSummary,
    parseExplainLine,
    PageWindow,
} from "./query_cursor.cp";

export {
    FETCH_ARRAY_TYPES_SQL,
    LIST_TABLES_SQL,
    LIST_COLUMNS_SQL,
    PgTypeMapping,
    PgTypeCatalog,
    TableColumnInfo,
    TableSchema,
    ListenChannel,
    NotificationRouter,
    CfSecureTransport,
    CfSocketOptions,
    resolveCfSocketOptions,
} from "./schema_introspect.cp";

export {
    BE_NEGOTIATE_PROTOCOL,
    BE_COPY_BOTH_RESPONSE,
    ParamDescription,
    parseParameterDescription,
    NegotiateProtocolMsg,
    parseNegotiateProtocolVersion,
    formatPostgresUrl,
    BackendFrameBuilder,
    CancelEntry,
    CancelRegistry,
    PgPassEntry,
    lookupPgPass,
    parseLibpqConnString,
} from "./wire_codec_helpers.cp";

import { PostgresOptions, parsePostgresUrl } from "./startup.cp";
import { Pool, PoolStats } from "./pool.cp";
import { BuiltQuery, buildTemplate, escapeLiteral, escapeIdentifier } from "./build.cp";
import { PgValue } from "./types.cp";
import { QueryOpts } from "./connection.cp";

/// Diagnostics tracing record (`src/diagnostics.js`).
pub struct TraceEvent {
    pub channel: string = "postgres:query";
    pub sql: string = "";
    pub database: string = "";
    pub host: string = "";
    pub port: u16 = 5432;
    pub durationMs: u64 = 0;
    pub rowCount: usize = 0;
    pub failed: bool = false;
}

/// Transaction / Savepoint tracker (`sql.begin()` & `sql.savepoint()` in `src/index.js`).
pub struct TransactionScope {
    pub connIdx: usize;
    pub isolation: string;
    pub savepointDepth: usize;
    pub active: bool;
    pub committed: bool;
    pub rolledBack: bool;

    pub static fn init(connIdx: usize, isolation: string): TransactionScope {
        return TransactionScope{
            connIdx: connIdx,
            isolation: isolation,
            savepointDepth: 0,
            active: true,
            committed: false,
            rolledBack: false,
        };
    }

    pub fn beginSql(alloc: std.mem.Allocator): []u8! {
        if (_.isolation.len > 0) {
            return std.fmt.allocPrint(alloc, "BEGIN {s}", .{ _.isolation });
        }
        return unsafe { alloc.dupe(u8, "BEGIN") };
    }

    pub fn nextSavepointSql(*_, alloc: std.mem.Allocator): []u8! {
        _.savepointDepth += 1;
        return std.fmt.allocPrint(alloc, "SAVEPOINT sp_{d}", .{ _.savepointDepth });
    }

    pub fn releaseSavepointSql(*_, alloc: std.mem.Allocator): []u8! {
        const d = _.savepointDepth;
        if (_.savepointDepth > 0) _.savepointDepth -= 1;
        return std.fmt.allocPrint(alloc, "RELEASE SAVEPOINT sp_{d}", .{ d });
    }

    pub fn rollbackSavepointSql(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(alloc, "ROLLBACK TO SAVEPOINT sp_{d}", .{ _.savepointDepth });
    }

    pub fn markCommitted(*_) {
        _.active = false;
        _.committed = true;
    }

    pub fn markRolledBack(*_) {
        _.active = false;
        _.rolledBack = true;
    }
}

/// Top-level Postgres.js `Sql` client (`src/index.js`).
pub struct SqlClient {
    pub options: PostgresOptions;
    pub pool: Pool;
    pub traces: std.ArrayListUnmanaged(TraceEvent);
    pub tracingEnabled: bool;

    pub static fn fromUrl(url: string): SqlClient {
        const opts = parsePostgresUrl(url);
        return SqlClient{
            options: opts,
            pool: Pool.init(opts),
            traces: .empty,
            tracingEnabled: false,
        };
    }

    pub static fn fromOptions(opts: PostgresOptions): SqlClient {
        return SqlClient{
            options: opts,
            pool: Pool.init(opts),
            traces: .empty,
            tracingEnabled: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pool.deinit(alloc);
        _.traces.deinit(alloc);
    }

    /// Build and enqueue a parameterized query on the pool.
    pub fn query(*_, alloc: std.mem.Allocator, strings: []const string, values: []const PgValue, nowMs: u64): u64?! {
        let built = try buildTemplate(alloc, strings, values);
        defer built.deinit(alloc);
        const connIdx = (try _.pool.acquireForQuery(alloc, nowMs)) orelse return null;
        const qid = try _.pool.connections.items[connIdx].sendQuery(alloc, built, QueryOpts{ prepare: _.options.prepare }, nowMs);
        if (_.tracingEnabled) {
            try _.traces.append(alloc, TraceEvent{
                sql: built.sql,
                database: _.options.database,
                host: _.options.host,
                port: _.options.port,
            });
        }
        return qid;
    }

    /// Build a `LISTEN "channel"` statement (`sql.listen()`).
    pub fn listenSql(alloc: std.mem.Allocator, channel: string): []u8! {
        const esc = try escapeIdentifier(alloc, channel);
        defer { unsafe { alloc.free(esc); } }
        return std.fmt.allocPrint(alloc, "LISTEN {s}", .{ esc });
    }

    /// Build a `SELECT pg_notify($1, $2)` notification query (`sql.notify()`).
    pub fn notifySql(alloc: std.mem.Allocator, channel: string, payload: string): []u8! {
        const cEsc = try escapeLiteral(alloc, channel);
        defer { unsafe { alloc.free(cEsc); } }
        const pEsc = try escapeLiteral(alloc, payload);
        defer { unsafe { alloc.free(pEsc); } }
        return std.fmt.allocPrint(alloc, "SELECT pg_notify({s}, {s})", .{ cEsc, pEsc });
    }

    /// Begin a new transaction by reserving a dedicated pool connection (`sql.begin()`).
    pub fn begin(*_, alloc: std.mem.Allocator, isolation: string, nowMs: u64): TransactionScope?! {
        const connIdx = (try _.pool.reserve(alloc, nowMs)) orelse return null;
        return TransactionScope.init(connIdx, isolation);
    }

    /// End all pool connections gracefully (`sql.end()`).
    pub fn end(*_, alloc: std.mem.Allocator) {
        _.pool.end(alloc);
    }

    pub fn poolStats(): PoolStats {
        return _.pool.stats();
    }
}
