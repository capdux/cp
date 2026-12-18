// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error UsageLedgerError { OutOfMemory, EmptyTenantId, EmptyModel, ModelNotFound, InvalidTimeRange, Overflow, Exceeded, InvalidJson, InvalidSnapshot, CompressionFailed, DecompressionFailed }

export class ModelPrice {
    model: &[]u8,
    input_micro_usd_per_1k: u64,
    cached_input_micro_usd_per_1k: u64,
    output_micro_usd_per_1k: u64,
}

export class UsageEntry {
    id: u64,
    tenant_id: &[]u8,
    agent_id: &[]u8,
    model: &[]u8,
    input_tokens: u64,
    cached_input_tokens: u64,
    output_tokens: u64,
    cost_micro_usd: u64,
    ts_sec: i64,
}

export class TenantRollup {
    tenant_id: &[]u8,
    from_ts_sec: i64,
    to_ts_sec: i64,
    total_requests: u64,
    total_input_tokens: u64,
    total_cached_tokens: u64,
    total_output_tokens: u64,
    total_cost_micro_usd: u64,
}

export class ModelRollup {
    model: &[]u8,
    total_requests: u64,
    total_input_tokens: u64,
    total_cached_tokens: u64,
    total_output_tokens: u64,
    total_cost_micro_usd: u64,
}

export fn computeUsageCostMicroUsd(input_tokens: u64, cached_input_tokens: u64, output_tokens: u64, price: ModelPrice): !u64;
export class StoredModelPrice {
    model: []u8,
    input_micro_usd_per_1k: u64,
    cached_input_micro_usd_per_1k: u64,
    output_micro_usd_per_1k: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(): ModelPrice;
}

export class StoredUsageEntry {
    id: u64,
    tenant_id: []u8,
    agent_id: []u8,
    model: []u8,
    input_tokens: u64,
    cached_input_tokens: u64,
    output_tokens: u64,
    cost_micro_usd: u64,
    ts_sec: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(): UsageEntry;
}

export fn dupString(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn appendU64Str(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: u64): !void;
export fn appendI64Str(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: i64): !void;
export fn appendJsonEscapedString(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn appendCsvField(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), field: &[]u8): !void;
export fn sortModelRollups(rollups: []ModelRollup);
export class JsonCursor {
    src: &[]u8,
    pos: usize,
    fn skipWs(_: auto);
    fn peek(_: auto): u8?;
    fn expectByte(_: auto, expected: u8): !void;
    fn parseHex4(_: auto): !u16;
    fn parseString(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn parseU64(_: auto): !u64;
    fn parseI64(_: auto): !i64;
    fn skipValue(_: auto, depth: usize): !void;
}

export class UsageLedger {
    alloc: std.mem.Allocator,
    prices: std.ArrayListUnmanaged(StoredModelPrice),
    entries: std.ArrayListUnmanaged(StoredUsageEntry),
    next_id: u64,
    active: bool,
    fn init(alloc: std.mem.Allocator): UsageLedger;
    fn __cp_deinit(_: &mut UsageLedger);
    fn deinit(_: auto);
    fn priceCount(): usize;
    fn entryCount(): usize;
    fn tenantEntryCount(tenant_id: &[]u8): usize;
    fn getEntry(id: u64): UsageEntry?;
    fn setModelPrice(_: auto, price: ModelPrice): !void;
    fn getModelPrice(model: &[]u8): ModelPrice?;
    fn removeModelPrice(_: auto, model: &[]u8): bool;
    fn recordUsage(_: auto, tenant_id: &[]u8, agent_id: &[]u8, model: &[]u8, input_tokens: u64, cached_input_tokens: u64, output_tokens: u64, ts_sec: i64): !u64;
    fn recordUsageWithCost(_: auto, tenant_id: &[]u8, agent_id: &[]u8, model: &[]u8, input_tokens: u64, cached_input_tokens: u64, output_tokens: u64, cost_micro_usd: u64, ts_sec: i64): !u64;
    fn rollupTenant(tenant_id: &[]u8, from_ts_sec: i64, to_ts_sec: i64): TenantRollup;
    fn rollupByModel(alloc: std.mem.Allocator, tenant_id: &[]u8, from_ts_sec: i64, to_ts_sec: i64): ![]ModelRollup;
    fn checkMonthlyLimit(tenant_id: &[]u8, month_start_sec: i64, limit_micro_usd: u64): !u64;
    fn checkWindowLimit(tenant_id: &[]u8, from_ts_sec: i64, to_ts_sec: i64, limit_micro_usd: u64): !u64;
    fn exportTenantCsv(alloc: std.mem.Allocator, tenant_id: &[]u8, from_ts_sec: i64, to_ts_sec: i64): ![]u8;
    fn exportTenantJson(alloc: std.mem.Allocator, tenant_id: &[]u8, from_ts_sec: i64, to_ts_sec: i64): ![]u8;
    fn exportJson(alloc: std.mem.Allocator): ![]u8;
    fn parsePriceObject(alloc: std.mem.Allocator, cur: &mut JsonCursor): !StoredModelPrice;
    fn parseEntryObject(alloc: std.mem.Allocator, cur: &mut JsonCursor): !StoredUsageEntry;
    fn importJson(alloc: std.mem.Allocator, json_bytes: &[]u8): !UsageLedger;
    fn exportZstdSnapshot(alloc: std.mem.Allocator, level: i32): ![]u8;
    fn importZstdSnapshot(alloc: std.mem.Allocator, compressed: &[]u8): !UsageLedger;
}

