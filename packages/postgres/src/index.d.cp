// Type definitions for CP

import { PostgresOptions, parsePostgresUrl } from "./startup.cp";
import { Pool, PoolStats } from "./pool.cp";
import { BuiltQuery, buildTemplate, escapeLiteral, escapeIdentifier } from "./build.cp";
import { PgValue } from "./types.cp";
import { QueryOpts } from "./connection.cp";
export class TraceEvent {
    channel: string,
    sql: string,
    database: string,
    host: string,
    port: u16,
    durationMs: u64,
    rowCount: usize,
    failed: bool,
}

export class TransactionScope {
    connIdx: usize,
    isolation: string,
    savepointDepth: usize,
    active: bool,
    committed: bool,
    rolledBack: bool,
    fn init(connIdx: usize, isolation: string): TransactionScope;
    fn beginSql(alloc: std.mem.Allocator): ![]u8;
    fn nextSavepointSql(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn releaseSavepointSql(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn rollbackSavepointSql(alloc: std.mem.Allocator): ![]u8;
    fn markCommitted(_: auto);
    fn markRolledBack(_: auto);
}

export class SqlClient {
    options: PostgresOptions,
    pool: Pool,
    traces: std.ArrayListUnmanaged(TraceEvent),
    tracingEnabled: bool,
    fn fromUrl(url: string): SqlClient;
    fn fromOptions(opts: PostgresOptions): SqlClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn query(_: auto, alloc: std.mem.Allocator, strings: &[]string, values: &[]PgValue, nowMs: u64): !u64?;
    fn listenSql(alloc: std.mem.Allocator, channel: string): ![]u8;
    fn notifySql(alloc: std.mem.Allocator, channel: string, payload: string): ![]u8;
    fn begin(_: auto, alloc: std.mem.Allocator, isolation: string, nowMs: u64): !TransactionScope?;
    fn end(_: auto, alloc: std.mem.Allocator);
    fn poolStats(): PoolStats;
}

