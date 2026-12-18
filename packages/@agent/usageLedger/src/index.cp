// @agent/usageLedger — Pure-CP multi-tenant LLM usage metering & billing ledger
// Tracks per-tenant / per-model / per-agent input, cached-input, and output tokens,
// overflow-safe 128-bit micro-USD cost calculation (never floats for money!),
// sliding-window & monthly quota rollups, RFC 4180 CSV & structured JSON invoice export,
// and Zstd 0B-hibernation snapshot persistence.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const USAGE_LEDGER_SCHEMA_VERSION: u32 = 1;
pub const DEFAULT_MAX_SNAPSHOT_BYTES: usize = 64 * 1024 * 1024; // 64 MiB
pub const MICRO_USD_PER_USD: u64 = 1_000_000;
pub const TOKENS_PER_PRICE_UNIT: u128 = 1000;

const MAX_JSON_DEPTH: usize = 64;

pub err UsageLedgerError {
    OutOfMemory,
    EmptyTenantId,
    EmptyModel,
    ModelNotFound,
    InvalidTimeRange,
    Overflow,
    Exceeded,
    InvalidJson,
    InvalidSnapshot,
    CompressionFailed,
    DecompressionFailed,
}

// ============================================================================
// 1. Model Pricing Table & Overflow-Safe 128-bit Micro-USD Cost Calculator
// ============================================================================

/// Pricing schedule for a single LLM model expressed in micro-USD per 1,000 tokens
/// (1 USD = 1,000,000 micro-USD). All monetary arithmetic is strictly integer-based.
pub struct ModelPrice {
    model: []const u8 = "",
    input_micro_usd_per_1k: u64 = 0,
    cached_input_micro_usd_per_1k: u64 = 0,
    output_micro_usd_per_1k: u64 = 0,
}

/// Public read-only view of an immutable usage ledger entry.
/// String slices borrow from the owning `UsageLedger`.
pub struct UsageEntry {
    id: u64 = 0,
    tenant_id: []const u8 = "",
    agent_id: []const u8 = "",
    model: []const u8 = "",
    input_tokens: u64 = 0,
    cached_input_tokens: u64 = 0,
    output_tokens: u64 = 0,
    cost_micro_usd: u64 = 0,
    ts_sec: i64 = 0,
}

/// Aggregated usage and billing rollup for a single tenant over `[from_ts_sec, to_ts_sec]`.
pub struct TenantRollup {
    tenant_id: []const u8 = "",
    from_ts_sec: i64 = 0,
    to_ts_sec: i64 = 0,
    total_requests: u64 = 0,
    total_input_tokens: u64 = 0,
    total_cached_tokens: u64 = 0,
    total_output_tokens: u64 = 0,
    total_cost_micro_usd: u64 = 0,
}

/// Per-model usage and billing breakdown within a tenant's time window.
/// `model` borrows from the owning `UsageLedger`.
pub struct ModelRollup {
    model: []const u8 = "",
    total_requests: u64 = 0,
    total_input_tokens: u64 = 0,
    total_cached_tokens: u64 = 0,
    total_output_tokens: u64 = 0,
    total_cost_micro_usd: u64 = 0,
}

/// Computes exact micro-USD cost using overflow-safe 128-bit integer arithmetic
/// with half-up rounding to the nearest micro-USD:
///   `round_half_up((input * in_rate + cached * cached_rate + output * out_rate) / 1000)`
/// Never uses floating-point arithmetic.
pub fn computeUsageCostMicroUsd(
    input_tokens: u64,
    cached_input_tokens: u64,
    output_tokens: u64,
    price: ModelPrice,
): u64! {
    const in_num: u128 = (input_tokens as u128) * (price.input_micro_usd_per_1k as u128);
    const cached_num: u128 = (cached_input_tokens as u128) * (price.cached_input_micro_usd_per_1k as u128);
    const out_num: u128 = (output_tokens as u128) * (price.output_micro_usd_per_1k as u128);

    const sum1 = std.math.add(u128, in_num, cached_num) catch return UsageLedgerError.Overflow;
    const total_num = std.math.add(u128, sum1, out_num) catch return UsageLedgerError.Overflow;
    const rounded_num = std.math.add(u128, total_num, TOKENS_PER_PRICE_UNIT / 2) catch return UsageLedgerError.Overflow;
    const cost_128: u128 = rounded_num / TOKENS_PER_PRICE_UNIT;

    if (cost_128 > (std.math.maxInt(u64) as u128)) {
        return UsageLedgerError.Overflow;
    }
    return cost_128 as u64;
}

// ============================================================================
// 2. Internal Owned Storage Types & Formatting / Parsing Helpers
// ============================================================================

struct StoredModelPrice {
    model: []u8,
    input_micro_usd_per_1k: u64,
    cached_input_micro_usd_per_1k: u64,
    output_micro_usd_per_1k: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.model.len > 0) {
            alloc.free(_.model);
        }
        _.model = "";
    }

    fn toView(): ModelPrice {
        return ModelPrice {
            model: _.model,
            input_micro_usd_per_1k: _.input_micro_usd_per_1k,
            cached_input_micro_usd_per_1k: _.cached_input_micro_usd_per_1k,
            output_micro_usd_per_1k: _.output_micro_usd_per_1k,
        };
    }
}

struct StoredUsageEntry {
    id: u64,
    tenant_id: []u8,
    agent_id: []u8,
    model: []u8,
    input_tokens: u64,
    cached_input_tokens: u64,
    output_tokens: u64,
    cost_micro_usd: u64,
    ts_sec: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) {
            alloc.free(_.tenant_id);
        }
        if (_.agent_id.len > 0) {
            alloc.free(_.agent_id);
        }
        if (_.model.len > 0) {
            alloc.free(_.model);
        }
        _.tenant_id = "";
        _.agent_id = "";
        _.model = "";
    }

    fn toView(): UsageEntry {
        return UsageEntry {
            id: _.id,
            tenant_id: _.tenant_id,
            agent_id: _.agent_id,
            model: _.model,
            input_tokens: _.input_tokens,
            cached_input_tokens: _.cached_input_tokens,
            output_tokens: _.output_tokens,
            cost_micro_usd: _.cost_micro_usd,
            ts_sec: _.ts_sec,
        };
    }
}

fn dupString(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) {
        return "";
    }
    return alloc.dupe(u8, src) catch return UsageLedgerError.OutOfMemory;
}

fn appendU64Str(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: u64): void! {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(buf[0..], "{d}", .{val}) catch return UsageLedgerError.OutOfMemory;
    out.appendSlice(alloc, s) catch return UsageLedgerError.OutOfMemory;
}

fn appendI64Str(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: i64): void! {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(buf[0..], "{d}", .{val}) catch return UsageLedgerError.OutOfMemory;
    out.appendSlice(alloc, s) catch return UsageLedgerError.OutOfMemory;
}

fn appendJsonEscapedString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.append(alloc, '"') catch return UsageLedgerError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == '"') {
            out.appendSlice(alloc, "\\\"") catch return UsageLedgerError.OutOfMemory;
        } else if (ch == '\\') {
            out.appendSlice(alloc, "\\\\") catch return UsageLedgerError.OutOfMemory;
        } else if (ch == '\b') {
            out.appendSlice(alloc, "\\b") catch return UsageLedgerError.OutOfMemory;
        } else if (ch == 0x0C) {
            out.appendSlice(alloc, "\\f") catch return UsageLedgerError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice(alloc, "\\n") catch return UsageLedgerError.OutOfMemory;
        } else if (ch == '\r') {
            out.appendSlice(alloc, "\\r") catch return UsageLedgerError.OutOfMemory;
        } else if (ch == '\t') {
            out.appendSlice(alloc, "\\t") catch return UsageLedgerError.OutOfMemory;
        } else if (ch < 0x20) {
            const hex = "0123456789abcdef";
            let esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(ch >> 4) & 0x0F], hex[ch & 0x0F] ];
            out.appendSlice(alloc, esc[0..]) catch return UsageLedgerError.OutOfMemory;
        } else {
            out.append(alloc, ch) catch return UsageLedgerError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return UsageLedgerError.OutOfMemory;
}

/// Appends an RFC 4180 CSV field: quotes and doubles `"` if the field contains `,`, `"`, `\r`, or `\n`.
fn appendCsvField(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), field: []const u8): void! {
    let needs_quote = false;
    let i: usize = 0;
    while (i < field.len) {
        const ch = field[i];
        if (ch == ',' || ch == '"' || ch == '\r' || ch == '\n') {
            needs_quote = true;
            break;
        }
        i += 1;
    }

    if (!needs_quote) {
        out.appendSlice(alloc, field) catch return UsageLedgerError.OutOfMemory;
        return;
    }

    out.append(alloc, '"') catch return UsageLedgerError.OutOfMemory;
    i = 0;
    while (i < field.len) {
        const ch = field[i];
        if (ch == '"') {
            out.appendSlice(alloc, "\"\"") catch return UsageLedgerError.OutOfMemory;
        } else {
            out.append(alloc, ch) catch return UsageLedgerError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return UsageLedgerError.OutOfMemory;
}

fn sortModelRollups(rollups: []ModelRollup) {
    // Deterministic insertion sort: cost descending, then model name ascending.
    let i: usize = 1;
    while (i < rollups.len) {
        const key = rollups[i];
        let j: usize = i;
        while (j > 0) {
            const prev = rollups[j - 1];
            const should_swap = (prev.total_cost_micro_usd < key.total_cost_micro_usd) ||
                (prev.total_cost_micro_usd == key.total_cost_micro_usd && std.mem.order(u8, prev.model, key.model) == .gt);
            if (!should_swap) {
                break;
            }
            rollups[j] = prev;
            j -= 1;
        }
        rollups[j] = key;
        i += 1;
    }
}

// ============================================================================
// 3. Minimal RFC 8259 JSON Cursor (Zero-Dependency Snapshot Deserializer)
// ============================================================================

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn peek(*_): u8? {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return null;
        }
        return _.src[_.pos];
    }

    fn expectByte(*_, expected: u8): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != expected) {
            return UsageLedgerError.InvalidJson;
        }
        _.pos += 1;
    }

    fn parseHex4(*_): u16! {
        if (_.pos + 4 > _.src.len) {
            return UsageLedgerError.InvalidJson;
        }
        let val: u16 = 0;
        let i: usize = 0;
        while (i < 4) {
            const c = _.src[_.pos + i];
            let d: u16 = 0;
            if (c >= '0' && c <= '9') {
                d = (c - '0') as u16;
            } else if (c >= 'a' && c <= 'f') {
                d = (10 + (c - 'a')) as u16;
            } else if (c >= 'A' && c <= 'F') {
                d = (10 + (c - 'A')) as u16;
            } else {
                return UsageLedgerError.InvalidJson;
            }
            val = (val << 4) | d;
            i += 1;
        }
        _.pos += 4;
        return val;
    }

    fn parseString(*_, alloc: std.mem.Allocator): []u8! {
        _.expectByte('"')?;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                if (out.items.len == 0) {
                    out.deinit(alloc);
                    return "";
                }
                return out.toOwnedSlice(alloc) catch return UsageLedgerError.OutOfMemory;
            }
            if (c < 0x20) {
                return UsageLedgerError.InvalidJson;
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) {
                    return UsageLedgerError.InvalidJson;
                }
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') {
                    out.append(alloc, '"') catch return UsageLedgerError.OutOfMemory;
                } else if (esc == '\\') {
                    out.append(alloc, '\\') catch return UsageLedgerError.OutOfMemory;
                } else if (esc == '/') {
                    out.append(alloc, '/') catch return UsageLedgerError.OutOfMemory;
                } else if (esc == 'b') {
                    out.append(alloc, '\b') catch return UsageLedgerError.OutOfMemory;
                } else if (esc == 'f') {
                    out.append(alloc, 0x0C) catch return UsageLedgerError.OutOfMemory;
                } else if (esc == 'n') {
                    out.append(alloc, '\n') catch return UsageLedgerError.OutOfMemory;
                } else if (esc == 'r') {
                    out.append(alloc, '\r') catch return UsageLedgerError.OutOfMemory;
                } else if (esc == 't') {
                    out.append(alloc, '\t') catch return UsageLedgerError.OutOfMemory;
                } else if (esc == 'u') {
                    const cp16 = _.parseHex4()?;
                    let codepoint: u21 = cp16 as u21;
                    if (cp16 >= 0xD800 && cp16 <= 0xDBFF) {
                        if (_.pos + 2 > _.src.len || _.src[_.pos] != '\\' || _.src[_.pos + 1] != 'u') {
                            return UsageLedgerError.InvalidJson;
                        }
                        _.pos += 2;
                        const low16 = _.parseHex4()?;
                        if (low16 < 0xDC00 || low16 > 0xDFFF) {
                            return UsageLedgerError.InvalidJson;
                        }
                        codepoint = 0x10000 + (((cp16 - 0xD800) as u21) << 10) + ((low16 - 0xDC00) as u21);
                    }
                    let utf8_buf: [4]u8 = [0; 4];
                    const n = std.unicode.utf8Encode(codepoint, utf8_buf[0..]) catch return UsageLedgerError.InvalidJson;
                    out.appendSlice(alloc, utf8_buf[0..n]) catch return UsageLedgerError.OutOfMemory;
                } else {
                    return UsageLedgerError.InvalidJson;
                }
            } else {
                out.append(alloc, c) catch return UsageLedgerError.OutOfMemory;
            }
        }
        return UsageLedgerError.InvalidJson;
    }

    fn parseU64(*_): u64! {
        _.skipWs();
        const start = _.pos;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos == start) {
            return UsageLedgerError.InvalidJson;
        }
        return std.fmt.parseInt(u64, _.src[start.._.pos], 10) catch return UsageLedgerError.InvalidJson;
    }

    fn parseI64(*_): i64! {
        _.skipWs();
        const start = _.pos;
        if (_.pos < _.src.len && _.src[_.pos] == '-') {
            _.pos += 1;
        }
        const digits_start = _.pos;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos == digits_start) {
            return UsageLedgerError.InvalidJson;
        }
        return std.fmt.parseInt(i64, _.src[start.._.pos], 10) catch return UsageLedgerError.InvalidJson;
    }

    fn skipValue(*_, depth: usize): void! {
        if (depth > MAX_JSON_DEPTH) {
            return UsageLedgerError.InvalidJson;
        }
        const ch = _.peek() orelse return UsageLedgerError.InvalidJson;
        if (ch == '"') {
            _.pos += 1;
            while (_.pos < _.src.len) {
                const c = _.src[_.pos];
                _.pos += 1;
                if (c == '"') {
                    return;
                }
                if (c == '\\') {
                    if (_.pos >= _.src.len) {
                        return UsageLedgerError.InvalidJson;
                    }
                    _.pos += 1;
                }
            }
            return UsageLedgerError.InvalidJson;
        }
        if (ch == '{') {
            _.pos += 1;
            if ((_.peek() orelse return UsageLedgerError.InvalidJson) == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(depth + 1)?;
                _.expectByte(':')?;
                _.skipValue(depth + 1)?;
                const next = _.peek() orelse return UsageLedgerError.InvalidJson;
                if (next == ',') {
                    _.pos += 1;
                } else if (next == '}') {
                    _.pos += 1;
                    return;
                } else {
                    return UsageLedgerError.InvalidJson;
                }
            }
        }
        if (ch == '[') {
            _.pos += 1;
            if ((_.peek() orelse return UsageLedgerError.InvalidJson) == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(depth + 1)?;
                const next = _.peek() orelse return UsageLedgerError.InvalidJson;
                if (next == ',') {
                    _.pos += 1;
                } else if (next == ']') {
                    _.pos += 1;
                    return;
                } else {
                    return UsageLedgerError.InvalidJson;
                }
            }
        }
        if (ch == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos.._.pos + 4], "true")) {
                _.pos += 4;
                return;
            }
            return UsageLedgerError.InvalidJson;
        }
        if (ch == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos.._.pos + 5], "false")) {
                _.pos += 5;
                return;
            }
            return UsageLedgerError.InvalidJson;
        }
        if (ch == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos.._.pos + 4], "null")) {
                _.pos += 4;
                return;
            }
            return UsageLedgerError.InvalidJson;
        }
        // Number token
        const start = _.pos;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') {
                _.pos += 1;
            } else {
                break;
            }
        }
        if (_.pos == start) {
            return UsageLedgerError.InvalidJson;
        }
    }
}

// ============================================================================
// 4. Multi-Tenant UsageLedger (Metering, Rollups, Quotas, Invoices & Zstd)
// ============================================================================

pub struct UsageLedger {
    alloc: std.mem.Allocator,
    prices: std.ArrayListUnmanaged(StoredModelPrice) = .empty,
    entries: std.ArrayListUnmanaged(StoredUsageEntry) = .empty,
    next_id: u64 = 1,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): UsageLedger {
        return UsageLedger {
            alloc: alloc,
            prices: .empty,
            entries: .empty,
            next_id: 1,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let pi: usize = 0;
            while (pi < _.prices.items.len) {
                _.prices.items[pi].deinit(_.alloc);
                pi += 1;
            }
            _.prices.deinit(_.alloc);

            let ei: usize = 0;
            while (ei < _.entries.items.len) {
                _.entries.items[ei].deinit(_.alloc);
                ei += 1;
            }
            _.entries.deinit(_.alloc);

            _.next_id = 1;
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn priceCount(): usize {
        return _.prices.items.len;
    }

    pub fn entryCount(): usize {
        return _.entries.items.len;
    }

    pub fn tenantEntryCount(tenant_id: []const u8): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].tenant_id, tenant_id)) {
                total += 1;
            }
            i += 1;
        }
        return total;
    }

    pub fn getEntry(id: u64): UsageEntry? {
        if (id == 0) {
            return null;
        }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].id == id) {
                return _.entries.items[i].toView();
            }
            i += 1;
        }
        return null;
    }

    // ------------------------------------------------------------------------
    // Pricing Table Operations
    // ------------------------------------------------------------------------

    /// Registers or updates the micro-USD per-1k-token pricing schedule for `price.model`.
    pub fn setModelPrice(*_, price: ModelPrice): void! {
        if (price.model.len == 0) {
            return UsageLedgerError.EmptyModel;
        }
        let i: usize = 0;
        while (i < _.prices.items.len) {
            if (std.mem.eql(u8, _.prices.items[i].model, price.model)) {
                _.prices.items[i].input_micro_usd_per_1k = price.input_micro_usd_per_1k;
                _.prices.items[i].cached_input_micro_usd_per_1k = price.cached_input_micro_usd_per_1k;
                _.prices.items[i].output_micro_usd_per_1k = price.output_micro_usd_per_1k;
                return;
            }
            i += 1;
        }

        const owned_model = dupString(_.alloc, price.model)?;
        errdefer {
            if (owned_model.len > 0) {
                _.alloc.free(owned_model);
            }
        }

        _.prices.append(_.alloc, StoredModelPrice {
            model: owned_model,
            input_micro_usd_per_1k: price.input_micro_usd_per_1k,
            cached_input_micro_usd_per_1k: price.cached_input_micro_usd_per_1k,
            output_micro_usd_per_1k: price.output_micro_usd_per_1k,
        }) catch return UsageLedgerError.OutOfMemory;
    }

    pub fn getModelPrice(model: []const u8): ModelPrice? {
        let i: usize = 0;
        while (i < _.prices.items.len) {
            if (std.mem.eql(u8, _.prices.items[i].model, model)) {
                return _.prices.items[i].toView();
            }
            i += 1;
        }
        return null;
    }

    pub fn removeModelPrice(*_, model: []const u8): bool {
        let i: usize = 0;
        while (i < _.prices.items.len) {
            if (std.mem.eql(u8, _.prices.items[i].model, model)) {
                _.prices.items[i].deinit(_.alloc);
                * = _.prices.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    // ------------------------------------------------------------------------
    // Immutable Usage Recording
    // ------------------------------------------------------------------------

    /// Records an immutable usage entry, automatically computing exact 128-bit micro-USD cost
    /// from the registered `ModelPrice` for `model`. Returns the monotonic entry ID.
    pub fn recordUsage(
        *_,
        tenant_id: []const u8,
        agent_id: []const u8,
        model: []const u8,
        input_tokens: u64,
        cached_input_tokens: u64,
        output_tokens: u64,
        ts_sec: i64,
    ): u64! {
        if (tenant_id.len == 0) {
            return UsageLedgerError.EmptyTenantId;
        }
        if (model.len == 0) {
            return UsageLedgerError.EmptyModel;
        }
        const price = _.getModelPrice(model) orelse return UsageLedgerError.ModelNotFound;
        const cost_micro_usd = computeUsageCostMicroUsd(input_tokens, cached_input_tokens, output_tokens, price)?;
        return _.recordUsageWithCost(
            tenant_id,
            agent_id,
            model,
            input_tokens,
            cached_input_tokens,
            output_tokens,
            cost_micro_usd,
            ts_sec,
        );
    }

    /// Records an immutable usage entry with an explicit pre-computed `cost_micro_usd`.
    /// Does not require `model` to be present in the pricing table.
    pub fn recordUsageWithCost(
        *_,
        tenant_id: []const u8,
        agent_id: []const u8,
        model: []const u8,
        input_tokens: u64,
        cached_input_tokens: u64,
        output_tokens: u64,
        cost_micro_usd: u64,
        ts_sec: i64,
    ): u64! {
        if (tenant_id.len == 0) {
            return UsageLedgerError.EmptyTenantId;
        }
        if (model.len == 0) {
            return UsageLedgerError.EmptyModel;
        }

        const owned_tenant = dupString(_.alloc, tenant_id)?;
        errdefer {
            if (owned_tenant.len > 0) {
                _.alloc.free(owned_tenant);
            }
        }
        const owned_agent = dupString(_.alloc, agent_id)?;
        errdefer {
            if (owned_agent.len > 0) {
                _.alloc.free(owned_agent);
            }
        }
        const owned_model = dupString(_.alloc, model)?;
        errdefer {
            if (owned_model.len > 0) {
                _.alloc.free(owned_model);
            }
        }

        const assigned_id = _.next_id;
        _.entries.append(_.alloc, StoredUsageEntry {
            id: assigned_id,
            tenant_id: owned_tenant,
            agent_id: owned_agent,
            model: owned_model,
            input_tokens: input_tokens,
            cached_input_tokens: cached_input_tokens,
            output_tokens: output_tokens,
            cost_micro_usd: cost_micro_usd,
            ts_sec: ts_sec,
        }) catch return UsageLedgerError.OutOfMemory;

        _.next_id += 1;
        return assigned_id;
    }

    // ------------------------------------------------------------------------
    // Multi-Tenant Rollups & Quota Enforcement
    // ------------------------------------------------------------------------

    /// Computes exact token & micro-USD rollup strictly isolated to `tenant_id`
    /// within the inclusive time window `[from_ts_sec, to_ts_sec]`.
    pub fn rollupTenant(tenant_id: []const u8, from_ts_sec: i64, to_ts_sec: i64): TenantRollup {
        let rollup = TenantRollup {
            tenant_id: tenant_id,
            from_ts_sec: from_ts_sec,
            to_ts_sec: to_ts_sec,
        };
        if (from_ts_sec > to_ts_sec) {
            return rollup;
        }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (e.ts_sec >= from_ts_sec && e.ts_sec <= to_ts_sec && std.mem.eql(u8, e.tenant_id, tenant_id)) {
                rollup.total_requests = rollup.total_requests +| 1;
                rollup.total_input_tokens = rollup.total_input_tokens +| e.input_tokens;
                rollup.total_cached_tokens = rollup.total_cached_tokens +| e.cached_input_tokens;
                rollup.total_output_tokens = rollup.total_output_tokens +| e.output_tokens;
                rollup.total_cost_micro_usd = rollup.total_cost_micro_usd +| e.cost_micro_usd;
            }
            i += 1;
        }
        return rollup;
    }

    /// Computes per-model breakdown strictly isolated to `tenant_id` within `[from_ts_sec, to_ts_sec]`.
    /// Results are sorted deterministically by `total_cost_micro_usd` descending, then `model` ascending.
    /// Caller owns the returned slice (`alloc.free`). `model` slices borrow from the owning `UsageLedger`.
    pub fn rollupByModel(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        from_ts_sec: i64,
        to_ts_sec: i64,
    ): []ModelRollup! {
        if (from_ts_sec > to_ts_sec) {
            return UsageLedgerError.InvalidTimeRange;
        }
        let acc: std.ArrayListUnmanaged(ModelRollup) = .empty;
        errdefer acc.deinit(alloc);

        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (e.ts_sec >= from_ts_sec && e.ts_sec <= to_ts_sec && std.mem.eql(u8, e.tenant_id, tenant_id)) {
                let found_idx: usize? = null;
                let j: usize = 0;
                while (j < acc.items.len) {
                    if (std.mem.eql(u8, acc.items[j].model, e.model)) {
                        found_idx = j;
                        break;
                    }
                    j += 1;
                }
                if (idx := found_idx) {
                    acc.items[idx].total_requests = acc.items[idx].total_requests +| 1;
                    acc.items[idx].total_input_tokens = acc.items[idx].total_input_tokens +| e.input_tokens;
                    acc.items[idx].total_cached_tokens = acc.items[idx].total_cached_tokens +| e.cached_input_tokens;
                    acc.items[idx].total_output_tokens = acc.items[idx].total_output_tokens +| e.output_tokens;
                    acc.items[idx].total_cost_micro_usd = acc.items[idx].total_cost_micro_usd +| e.cost_micro_usd;
                } else {
                    acc.append(alloc, ModelRollup {
                        model: e.model,
                        total_requests: 1,
                        total_input_tokens: e.input_tokens,
                        total_cached_tokens: e.cached_input_tokens,
                        total_output_tokens: e.output_tokens,
                        total_cost_micro_usd: e.cost_micro_usd,
                    }) catch return UsageLedgerError.OutOfMemory;
                }
            }
            i += 1;
        }

        sortModelRollups(acc.items);
        return acc.toOwnedSlice(alloc) catch return UsageLedgerError.OutOfMemory;
    }

    /// Checks a tenant's cumulative spend since `month_start_sec` against `limit_micro_usd`.
    /// Returns remaining micro-USD if within quota, or `UsageLedgerError.Exceeded` if spend exceeds the limit.
    pub fn checkMonthlyLimit(tenant_id: []const u8, month_start_sec: i64, limit_micro_usd: u64): u64! {
        let used: u64 = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (e.ts_sec >= month_start_sec && std.mem.eql(u8, e.tenant_id, tenant_id)) {
                used = used +| e.cost_micro_usd;
            }
            i += 1;
        }
        if (used > limit_micro_usd) {
            return UsageLedgerError.Exceeded;
        }
        return limit_micro_usd - used;
    }

    /// Checks a tenant's spend within a sliding window `[from_ts_sec, to_ts_sec]` against `limit_micro_usd`.
    /// Returns remaining micro-USD if within quota, or `UsageLedgerError.Exceeded` if exceeded.
    pub fn checkWindowLimit(
        tenant_id: []const u8,
        from_ts_sec: i64,
        to_ts_sec: i64,
        limit_micro_usd: u64,
    ): u64! {
        if (from_ts_sec > to_ts_sec) {
            return UsageLedgerError.InvalidTimeRange;
        }
        const rollup = _.rollupTenant(tenant_id, from_ts_sec, to_ts_sec);
        if (rollup.total_cost_micro_usd > limit_micro_usd) {
            return UsageLedgerError.Exceeded;
        }
        return limit_micro_usd - rollup.total_cost_micro_usd;
    }

    // ------------------------------------------------------------------------
    // Invoice Export (RFC 4180 CSV & Structured JSON)
    // ------------------------------------------------------------------------

    /// Exports clean RFC 4180 CSV invoice rows (CRLF line endings, proper quoting/escaping)
    /// strictly isolated to `tenant_id` within `[from_ts_sec, to_ts_sec]`.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportTenantCsv(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        from_ts_sec: i64,
        to_ts_sec: i64,
    ): []u8! {
        if (from_ts_sec > to_ts_sec) {
            return UsageLedgerError.InvalidTimeRange;
        }
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(
            alloc,
            "id,tenant_id,agent_id,model,input_tokens,cached_input_tokens,output_tokens,cost_micro_usd,ts_sec\r\n",
        ) catch return UsageLedgerError.OutOfMemory;

        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (e.ts_sec >= from_ts_sec && e.ts_sec <= to_ts_sec && std.mem.eql(u8, e.tenant_id, tenant_id)) {
                appendU64Str(alloc, *out, e.id)?;
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
                appendCsvField(alloc, *out, e.tenant_id)?;
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
                appendCsvField(alloc, *out, e.agent_id)?;
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
                appendCsvField(alloc, *out, e.model)?;
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
                appendU64Str(alloc, *out, e.input_tokens)?;
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
                appendU64Str(alloc, *out, e.cached_input_tokens)?;
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
                appendU64Str(alloc, *out, e.output_tokens)?;
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
                appendU64Str(alloc, *out, e.cost_micro_usd)?;
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
                appendI64Str(alloc, *out, e.ts_sec)?;
                out.appendSlice(alloc, "\r\n") catch return UsageLedgerError.OutOfMemory;
            }
            i += 1;
        }

        return out.toOwnedSlice(alloc) catch return UsageLedgerError.OutOfMemory;
    }

    /// Exports a structured RFC 8259 JSON billing summary (tenant totals, per-model breakdown,
    /// and line-item entries) strictly isolated to `tenant_id` within `[from_ts_sec, to_ts_sec]`.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportTenantJson(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        from_ts_sec: i64,
        to_ts_sec: i64,
    ): []u8! {
        if (from_ts_sec > to_ts_sec) {
            return UsageLedgerError.InvalidTimeRange;
        }
        const rollup = _.rollupTenant(tenant_id, from_ts_sec, to_ts_sec);
        const by_model = _.rollupByModel(alloc, tenant_id, from_ts_sec, to_ts_sec)?;
        defer alloc.free(by_model);

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, "{\"schema_version\":") catch return UsageLedgerError.OutOfMemory;
        appendU64Str(alloc, *out, USAGE_LEDGER_SCHEMA_VERSION as u64)?;
        out.appendSlice(alloc, ",\"tenant_id\":") catch return UsageLedgerError.OutOfMemory;
        appendJsonEscapedString(alloc, *out, tenant_id)?;
        out.appendSlice(alloc, ",\"from_ts_sec\":") catch return UsageLedgerError.OutOfMemory;
        appendI64Str(alloc, *out, from_ts_sec)?;
        out.appendSlice(alloc, ",\"to_ts_sec\":") catch return UsageLedgerError.OutOfMemory;
        appendI64Str(alloc, *out, to_ts_sec)?;

        // Summary object
        out.appendSlice(alloc, ",\"summary\":{\"total_requests\":") catch return UsageLedgerError.OutOfMemory;
        appendU64Str(alloc, *out, rollup.total_requests)?;
        out.appendSlice(alloc, ",\"total_input_tokens\":") catch return UsageLedgerError.OutOfMemory;
        appendU64Str(alloc, *out, rollup.total_input_tokens)?;
        out.appendSlice(alloc, ",\"total_cached_tokens\":") catch return UsageLedgerError.OutOfMemory;
        appendU64Str(alloc, *out, rollup.total_cached_tokens)?;
        out.appendSlice(alloc, ",\"total_output_tokens\":") catch return UsageLedgerError.OutOfMemory;
        appendU64Str(alloc, *out, rollup.total_output_tokens)?;
        out.appendSlice(alloc, ",\"total_cost_micro_usd\":") catch return UsageLedgerError.OutOfMemory;
        appendU64Str(alloc, *out, rollup.total_cost_micro_usd)?;
        out.append(alloc, '}') catch return UsageLedgerError.OutOfMemory;

        // Per-model breakdown array
        out.appendSlice(alloc, ",\"by_model\":[") catch return UsageLedgerError.OutOfMemory;
        let mi: usize = 0;
        while (mi < by_model.len) {
            if (mi > 0) {
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
            }
            const m = by_model[mi];
            out.appendSlice(alloc, "{\"model\":") catch return UsageLedgerError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, m.model)?;
            out.appendSlice(alloc, ",\"total_requests\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, m.total_requests)?;
            out.appendSlice(alloc, ",\"total_input_tokens\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, m.total_input_tokens)?;
            out.appendSlice(alloc, ",\"total_cached_tokens\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, m.total_cached_tokens)?;
            out.appendSlice(alloc, ",\"total_output_tokens\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, m.total_output_tokens)?;
            out.appendSlice(alloc, ",\"total_cost_micro_usd\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, m.total_cost_micro_usd)?;
            out.append(alloc, '}') catch return UsageLedgerError.OutOfMemory;
            mi += 1;
        }
        out.append(alloc, ']') catch return UsageLedgerError.OutOfMemory;

        // Matching line-item entries
        out.appendSlice(alloc, ",\"entries\":[") catch return UsageLedgerError.OutOfMemory;
        let wrote_entry = false;
        let ei: usize = 0;
        while (ei < _.entries.items.len) {
            const e = _.entries.items[ei];
            if (e.ts_sec >= from_ts_sec && e.ts_sec <= to_ts_sec && std.mem.eql(u8, e.tenant_id, tenant_id)) {
                if (wrote_entry) {
                    out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
                }
                wrote_entry = true;
                out.appendSlice(alloc, "{\"id\":") catch return UsageLedgerError.OutOfMemory;
                appendU64Str(alloc, *out, e.id)?;
                out.appendSlice(alloc, ",\"agent_id\":") catch return UsageLedgerError.OutOfMemory;
                appendJsonEscapedString(alloc, *out, e.agent_id)?;
                out.appendSlice(alloc, ",\"model\":") catch return UsageLedgerError.OutOfMemory;
                appendJsonEscapedString(alloc, *out, e.model)?;
                out.appendSlice(alloc, ",\"input_tokens\":") catch return UsageLedgerError.OutOfMemory;
                appendU64Str(alloc, *out, e.input_tokens)?;
                out.appendSlice(alloc, ",\"cached_input_tokens\":") catch return UsageLedgerError.OutOfMemory;
                appendU64Str(alloc, *out, e.cached_input_tokens)?;
                out.appendSlice(alloc, ",\"output_tokens\":") catch return UsageLedgerError.OutOfMemory;
                appendU64Str(alloc, *out, e.output_tokens)?;
                out.appendSlice(alloc, ",\"cost_micro_usd\":") catch return UsageLedgerError.OutOfMemory;
                appendU64Str(alloc, *out, e.cost_micro_usd)?;
                out.appendSlice(alloc, ",\"ts_sec\":") catch return UsageLedgerError.OutOfMemory;
                appendI64Str(alloc, *out, e.ts_sec)?;
                out.append(alloc, '}') catch return UsageLedgerError.OutOfMemory;
            }
            ei += 1;
        }
        out.appendSlice(alloc, "]}") catch return UsageLedgerError.OutOfMemory;

        return out.toOwnedSlice(alloc) catch return UsageLedgerError.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // Lossless JSON & Zstd 0B-Hibernation Snapshot Persistence
    // ------------------------------------------------------------------------

    /// Serializes the full `UsageLedger` (pricing table + immutable ledger entries) into RFC 8259 JSON.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportJson(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, "{\"version\":") catch return UsageLedgerError.OutOfMemory;
        appendU64Str(alloc, *out, USAGE_LEDGER_SCHEMA_VERSION as u64)?;
        out.appendSlice(alloc, ",\"next_id\":") catch return UsageLedgerError.OutOfMemory;
        appendU64Str(alloc, *out, _.next_id)?;

        // Prices array
        out.appendSlice(alloc, ",\"prices\":[") catch return UsageLedgerError.OutOfMemory;
        let pi: usize = 0;
        while (pi < _.prices.items.len) {
            if (pi > 0) {
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
            }
            const p = _.prices.items[pi];
            out.appendSlice(alloc, "{\"model\":") catch return UsageLedgerError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, p.model)?;
            out.appendSlice(alloc, ",\"input_micro_usd_per_1k\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, p.input_micro_usd_per_1k)?;
            out.appendSlice(alloc, ",\"cached_input_micro_usd_per_1k\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, p.cached_input_micro_usd_per_1k)?;
            out.appendSlice(alloc, ",\"output_micro_usd_per_1k\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, p.output_micro_usd_per_1k)?;
            out.append(alloc, '}') catch return UsageLedgerError.OutOfMemory;
            pi += 1;
        }
        out.append(alloc, ']') catch return UsageLedgerError.OutOfMemory;

        // Entries array
        out.appendSlice(alloc, ",\"entries\":[") catch return UsageLedgerError.OutOfMemory;
        let ei: usize = 0;
        while (ei < _.entries.items.len) {
            if (ei > 0) {
                out.append(alloc, ',') catch return UsageLedgerError.OutOfMemory;
            }
            const e = _.entries.items[ei];
            out.appendSlice(alloc, "{\"id\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, e.id)?;
            out.appendSlice(alloc, ",\"tenant_id\":") catch return UsageLedgerError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, e.tenant_id)?;
            out.appendSlice(alloc, ",\"agent_id\":") catch return UsageLedgerError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, e.agent_id)?;
            out.appendSlice(alloc, ",\"model\":") catch return UsageLedgerError.OutOfMemory;
            appendJsonEscapedString(alloc, *out, e.model)?;
            out.appendSlice(alloc, ",\"input_tokens\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, e.input_tokens)?;
            out.appendSlice(alloc, ",\"cached_input_tokens\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, e.cached_input_tokens)?;
            out.appendSlice(alloc, ",\"output_tokens\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, e.output_tokens)?;
            out.appendSlice(alloc, ",\"cost_micro_usd\":") catch return UsageLedgerError.OutOfMemory;
            appendU64Str(alloc, *out, e.cost_micro_usd)?;
            out.appendSlice(alloc, ",\"ts_sec\":") catch return UsageLedgerError.OutOfMemory;
            appendI64Str(alloc, *out, e.ts_sec)?;
            out.append(alloc, '}') catch return UsageLedgerError.OutOfMemory;
            ei += 1;
        }
        out.appendSlice(alloc, "]}") catch return UsageLedgerError.OutOfMemory;

        return out.toOwnedSlice(alloc) catch return UsageLedgerError.OutOfMemory;
    }

    static fn parsePriceObject(alloc: std.mem.Allocator, cur: *JsonCursor): StoredModelPrice! {
        cur.expectByte('{')?;
        let item = StoredModelPrice {
            model: "",
            input_micro_usd_per_1k: 0,
            cached_input_micro_usd_per_1k: 0,
            output_micro_usd_per_1k: 0,
        };
        errdefer item.deinit(alloc);

        let has_model = false;
        if ((cur.peek() orelse return UsageLedgerError.InvalidJson) != '}') {
            while (true) {
                const key = cur.parseString(alloc)?;
                defer {
                    if (key.len > 0) {
                        alloc.free(key);
                    }
                }
                cur.expectByte(':')?;

                if (std.mem.eql(u8, key, "model")) {
                    const v = cur.parseString(alloc)?;
                    if (item.model.len > 0) {
                        alloc.free(item.model);
                    }
                    item.model = v;
                    has_model = true;
                } else if (std.mem.eql(u8, key, "input_micro_usd_per_1k")) {
                    item.input_micro_usd_per_1k = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "cached_input_micro_usd_per_1k")) {
                    item.cached_input_micro_usd_per_1k = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "output_micro_usd_per_1k")) {
                    item.output_micro_usd_per_1k = cur.parseU64()?;
                } else {
                    cur.skipValue(0)?;
                }

                const next = cur.peek() orelse return UsageLedgerError.InvalidJson;
                if (next == ',') {
                    cur.pos += 1;
                } else if (next == '}') {
                    cur.pos += 1;
                    break;
                } else {
                    return UsageLedgerError.InvalidJson;
                }
            }
        } else {
            cur.pos += 1;
        }

        if (!has_model || item.model.len == 0) {
            return UsageLedgerError.InvalidSnapshot;
        }
        return item;
    }

    static fn parseEntryObject(alloc: std.mem.Allocator, cur: *JsonCursor): StoredUsageEntry! {
        cur.expectByte('{')?;
        let item = StoredUsageEntry {
            id: 0,
            tenant_id: "",
            agent_id: "",
            model: "",
            input_tokens: 0,
            cached_input_tokens: 0,
            output_tokens: 0,
            cost_micro_usd: 0,
            ts_sec: 0,
        };
        errdefer item.deinit(alloc);

        let has_tenant = false;
        let has_model = false;
        if ((cur.peek() orelse return UsageLedgerError.InvalidJson) != '}') {
            while (true) {
                const key = cur.parseString(alloc)?;
                defer {
                    if (key.len > 0) {
                        alloc.free(key);
                    }
                }
                cur.expectByte(':')?;

                if (std.mem.eql(u8, key, "id")) {
                    item.id = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "tenant_id")) {
                    const v = cur.parseString(alloc)?;
                    if (item.tenant_id.len > 0) {
                        alloc.free(item.tenant_id);
                    }
                    item.tenant_id = v;
                    has_tenant = true;
                } else if (std.mem.eql(u8, key, "agent_id")) {
                    const v = cur.parseString(alloc)?;
                    if (item.agent_id.len > 0) {
                        alloc.free(item.agent_id);
                    }
                    item.agent_id = v;
                } else if (std.mem.eql(u8, key, "model")) {
                    const v = cur.parseString(alloc)?;
                    if (item.model.len > 0) {
                        alloc.free(item.model);
                    }
                    item.model = v;
                    has_model = true;
                } else if (std.mem.eql(u8, key, "input_tokens")) {
                    item.input_tokens = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "cached_input_tokens")) {
                    item.cached_input_tokens = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "output_tokens")) {
                    item.output_tokens = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "cost_micro_usd")) {
                    item.cost_micro_usd = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "ts_sec")) {
                    item.ts_sec = cur.parseI64()?;
                } else {
                    cur.skipValue(0)?;
                }

                const next = cur.peek() orelse return UsageLedgerError.InvalidJson;
                if (next == ',') {
                    cur.pos += 1;
                } else if (next == '}') {
                    cur.pos += 1;
                    break;
                } else {
                    return UsageLedgerError.InvalidJson;
                }
            }
        } else {
            cur.pos += 1;
        }

        if (!has_tenant || item.tenant_id.len == 0 || !has_model || item.model.len == 0) {
            return UsageLedgerError.InvalidSnapshot;
        }
        return item;
    }

    /// Restores a `UsageLedger` from JSON produced by `exportJson`.
    pub static fn importJson(alloc: std.mem.Allocator, json_bytes: []const u8): UsageLedger! {
        let cur = JsonCursor { src: json_bytes, pos: 0 };
        let ledger = UsageLedger.init(alloc);
        errdefer ledger.deinit();

        cur.expectByte('{')?;
        let parsed_next_id: u64 = 1;
        let has_entries = false;

        if ((cur.peek() orelse return UsageLedgerError.InvalidJson) != '}') {
            while (true) {
                const key = cur.parseString(alloc)?;
                defer {
                    if (key.len > 0) {
                        alloc.free(key);
                    }
                }
                cur.expectByte(':')?;

                if (std.mem.eql(u8, key, "version")) {
                    const ver = cur.parseU64()?;
                    if (ver != (USAGE_LEDGER_SCHEMA_VERSION as u64)) {
                        return UsageLedgerError.InvalidSnapshot;
                    }
                } else if (std.mem.eql(u8, key, "next_id")) {
                    parsed_next_id = cur.parseU64()?;
                } else if (std.mem.eql(u8, key, "prices")) {
                    cur.expectByte('[')?;
                    if ((cur.peek() orelse return UsageLedgerError.InvalidJson) != ']') {
                        while (true) {
                            let price_item = UsageLedger.parsePriceObject(alloc, *cur)?;
                            ledger.prices.append(alloc, price_item) catch {
                                price_item.deinit(alloc);
                                return UsageLedgerError.OutOfMemory;
                            };
                            const next_p = cur.peek() orelse return UsageLedgerError.InvalidJson;
                            if (next_p == ',') {
                                cur.pos += 1;
                            } else if (next_p == ']') {
                                cur.pos += 1;
                                break;
                            } else {
                                return UsageLedgerError.InvalidJson;
                            }
                        }
                    } else {
                        cur.pos += 1;
                    }
                } else if (std.mem.eql(u8, key, "entries")) {
                    has_entries = true;
                    cur.expectByte('[')?;
                    if ((cur.peek() orelse return UsageLedgerError.InvalidJson) != ']') {
                        while (true) {
                            let entry_item = UsageLedger.parseEntryObject(alloc, *cur)?;
                            ledger.entries.append(alloc, entry_item) catch {
                                entry_item.deinit(alloc);
                                return UsageLedgerError.OutOfMemory;
                            };
                            const next_e = cur.peek() orelse return UsageLedgerError.InvalidJson;
                            if (next_e == ',') {
                                cur.pos += 1;
                            } else if (next_e == ']') {
                                cur.pos += 1;
                                break;
                            } else {
                                return UsageLedgerError.InvalidJson;
                            }
                        }
                    } else {
                        cur.pos += 1;
                    }
                } else {
                    cur.skipValue(0)?;
                }

                const next = cur.peek() orelse return UsageLedgerError.InvalidJson;
                if (next == ',') {
                    cur.pos += 1;
                } else if (next == '}') {
                    cur.pos += 1;
                    break;
                } else {
                    return UsageLedgerError.InvalidJson;
                }
            }
        } else {
            cur.pos += 1;
        }

        cur.skipWs();
        if (cur.pos != cur.src.len || !has_entries) {
            return UsageLedgerError.InvalidJson;
        }

        let max_id: u64 = 0;
        let i: usize = 0;
        while (i < ledger.entries.items.len) {
            if (ledger.entries.items[i].id > max_id) {
                max_id = ledger.entries.items[i].id;
            }
            i += 1;
        }
        ledger.next_id = if (parsed_next_id > max_id) parsed_next_id else max_id + 1;
        return ledger;
    }

    /// Exports a Zstd-compressed snapshot (with XXH64 checksum) for 0B hibernation persistence.
    /// Caller owns the returned slice (`alloc.free`).
    pub fn exportZstdSnapshot(alloc: std.mem.Allocator, level: i32): []u8! {
        const json = _.exportJson(alloc)?;
        defer alloc.free(json);
        return zstdCompressWithLevel(alloc, json, level, true) catch return UsageLedgerError.CompressionFailed;
    }

    /// Restores a `UsageLedger` from a Zstd-compressed hibernation snapshot.
    pub static fn importZstdSnapshot(alloc: std.mem.Allocator, compressed: []const u8): UsageLedger! {
        const json = zstdDecompress(alloc, compressed, DEFAULT_MAX_SNAPSHOT_BYTES) catch return UsageLedgerError.DecompressionFailed;
        defer alloc.free(json);
        return UsageLedger.importJson(alloc, json);
    }
}
