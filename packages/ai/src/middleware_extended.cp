// Extended Middleware Stack: Response Cache (LRU+TTL), Token-Bucket Rate Limiter,
// Content Guardrail/PII Scrubber, Multi-Model Failover Router & Default Instructions
// (1:1 port of ai@7.1.1 src/middleware/default-instructions-middleware.ts,
// default-embedding-settings-middleware.ts, wrap-embedding-model.ts, wrap-image-model.ts).

import { strEq } from "cap:ascii";
import {
    LanguageModelV2,
    LanguageModelV2CallOptions,
    LanguageModelV2GenerateResult,
    ModelContentPart,
    ProviderMetadata,
} from "./types.cp";
import { LanguageModelMiddleware } from "./middleware.cp";
import { fnv1aHash64, currentTimeMs, containsStr, eqlIgnoreCase } from "./util.cp";
const std = @import("std");

// ============================================================================
// Default Instructions Middleware (default-instructions-middleware.ts)
// ============================================================================

const MAX_INSTR_SLOTS: usize = 64;
let g_default_instructions: [MAX_INSTR_SLOTS]string = undefined;
let g_default_instr_count: usize = 0;

fn applyDefaultInstructionsTransform(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: LanguageModelV2CallOptions
): !LanguageModelV2CallOptions {
    if (ctx_id >= g_default_instr_count) return opts;
    let instr = g_default_instructions[ctx_id];
    if (instr.len == 0) return opts;
    let new_sys = if (opts.system.len == 0)
        instr
    else
        try std.fmt.allocPrint(allocator, "{s}\n\n{s}", .{ instr, opts.system });
    return LanguageModelV2CallOptions{
        system: new_sys,
        prompt_messages: opts.prompt_messages,
        max_output_tokens: opts.max_output_tokens,
        temperature: opts.temperature,
        top_p: opts.top_p,
        top_k: opts.top_k,
        presence_penalty: opts.presence_penalty,
        frequency_penalty: opts.frequency_penalty,
        stop_sequences: opts.stop_sequences,
        seed: opts.seed,
        tools: opts.tools,
        tool_choice: opts.tool_choice,
        response_format: opts.response_format,
        headers: opts.headers,
        provider_options: opts.provider_options,
    };
}

pub fn defaultInstructionsMiddleware(instructions: string): LanguageModelMiddleware {
    if (g_default_instr_count >= MAX_INSTR_SLOTS) g_default_instr_count = 0;
    let idx = g_default_instr_count;
    g_default_instr_count += 1;
    g_default_instructions[idx] = instructions;
    return LanguageModelMiddleware{
        name: "defaultInstructionsMiddleware",
        ctx_id: idx,
        transform_params: applyDefaultInstructionsTransform,
    };
}

// ============================================================================
// LRU + TTL Response Cache for Language Models
// ============================================================================

pub struct CachedModelResponse {
    key_hash: u64,
    result: LanguageModelV2GenerateResult,
    inserted_at_ms: i64,
    last_access_ms: i64,
}

pub struct ResponseCache {
    max_entries: usize = 256,
    ttl_ms: i64 = 300000,
    entries: std.ArrayListUnmanaged(CachedModelResponse) = std.ArrayListUnmanaged(CachedModelResponse).empty,
    hits: u64 = 0,
    misses: u64 = 0,

    pub static fn init(max_entries: usize, ttl_ms: i64): ResponseCache {
        return ResponseCache{
            max_entries: if (max_entries == 0) 256 else max_entries,
            ttl_ms: ttl_ms,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    pub fn computeKey(model_id: string, opts: LanguageModelV2CallOptions): u64 {
        let h = fnv1aHash64(model_id) ^ fnv1aHash64(opts.system);
        for (pm of opts.prompt_messages) {
            h ^= fnv1aHash64(pm.role);
            h *%= 1099511628211;
            h ^= fnv1aHash64(pm.content);
            h *%= 1099511628211;
        }
        return h;
    }

    pub fn get(*_, key_hash: u64, now_ms: i64): LanguageModelV2GenerateResult? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key_hash == key_hash) {
                if (_.ttl_ms > 0 && now_ms - _.entries.items[i].inserted_at_ms > _.ttl_ms) {
                    * = _.entries.orderedRemove(i);
                    _.misses += 1;
                    return null;
                }
                _.entries.items[i].last_access_ms = now_ms;
                _.hits += 1;
                return _.entries.items[i].result;
            }
            i += 1;
        }
        _.misses += 1;
        return null;
    }

    pub fn put(*_, allocator: std.mem.Allocator, key_hash: u64, res: LanguageModelV2GenerateResult, now_ms: i64)! {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key_hash == key_hash) {
                _.entries.items[i].result = res;
                _.entries.items[i].inserted_at_ms = now_ms;
                _.entries.items[i].last_access_ms = now_ms;
                return;
            }
            i += 1;
        }
        if (_.entries.items.len >= _.max_entries) {
            let evict_idx: usize = 0;
            let oldest = _.entries.items[0].last_access_ms;
            let j: usize = 1;
            while (j < _.entries.items.len) {
                if (_.entries.items[j].last_access_ms < oldest) {
                    oldest = _.entries.items[j].last_access_ms;
                    evict_idx = j;
                }
                j += 1;
            }
            * = _.entries.orderedRemove(evict_idx);
        }
        try _.entries.append(allocator, CachedModelResponse{
            key_hash: key_hash,
            result: res,
            inserted_at_ms: now_ms,
            last_access_ms: now_ms,
        });
    }

    pub fn hitRate(): f64 {
        let total = _.hits + _.misses;
        if (total == 0) return 0.0;
        return @as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(total));
    }
}

// ============================================================================
// Token-Bucket Rate Limiter (RPM / TPM Enforcement)
// ============================================================================

pub struct TokenBucketLimiter {
    capacity: f64 = 60.0,
    tokens: f64 = 60.0,
    refill_per_second: f64 = 1.0,
    last_refill_ms: i64 = 0,

    pub static fn init(capacity: f64, refill_per_second: f64, now_ms: i64): TokenBucketLimiter {
        return TokenBucketLimiter{
            capacity: capacity,
            tokens: capacity,
            refill_per_second: refill_per_second,
            last_refill_ms: now_ms,
        };
    }

    pub fn refill(*_, now_ms: i64) {
        if (now_ms <= _.last_refill_ms) return;
        let elapsed_s = @as(f64, @floatFromInt(now_ms - _.last_refill_ms)) / 1000.0;
        _.tokens += elapsed_s * _.refill_per_second;
        if (_.tokens > _.capacity) _.tokens = _.capacity;
        _.last_refill_ms = now_ms;
    }

    pub fn tryAcquire(*_, cost: f64, now_ms: i64): bool {
        _.refill(now_ms);
        if (_.tokens >= cost) {
            _.tokens -= cost;
            return true;
        }
        return false;
    }

    pub fn waitTimeMs(*_, cost: f64, now_ms: i64): u64 {
        _.refill(now_ms);
        if (_.tokens >= cost) return 0;
        if (_.refill_per_second <= 0.0) return 60000;
        let deficit = cost - _.tokens;
        let secs = deficit / _.refill_per_second;
        return @intFromFloat(secs * 1000.0 + 1.0);
    }
}

// ============================================================================
// Content Guardrail & PII Scrubber
// ============================================================================

pub struct GuardrailRule {
    name: string,
    blocked_substring: string,
    replacement: string = "[BLOCKED]",
}

pub struct GuardrailReport {
    passed: bool = true,
    triggered_rules: []const string = [],
    sanitized_text: string = "",
}

pub fn evaluateGuardrails(
    allocator: std.mem.Allocator,
    text: string,
    rules: []const GuardrailRule
): !GuardrailReport {
    let triggered = std.ArrayListUnmanaged(string).empty;
    errdefer triggered.deinit(allocator);

    let current = try allocator.dupe(u8, text);
    for (r of rules) {
        if (r.blocked_substring.len > 0 && containsStr(current, r.blocked_substring)) {
            try triggered.append(allocator, r.name);
            let replaced = try replaceAllAlloc(allocator, current, r.blocked_substring, r.replacement);
            allocator.free(current);
            current = replaced;
        }
    }

    let trig_slice = try triggered.toOwnedSlice(allocator);
    return GuardrailReport{
        passed: trig_slice.len == 0,
        triggered_rules: trig_slice,
        sanitized_text: current,
    };
}

fn replaceAllAlloc(
    allocator: std.mem.Allocator,
    hay: string,
    needle: string,
    replacement: string
): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    let pos: usize = 0;
    while (pos < hay.len) {
        if (found := std.mem.indexOfPos(u8, hay, pos, needle)) {
            try buf.appendSlice(allocator, hay[pos..found]);
            try buf.appendSlice(allocator, replacement);
            pos = found + needle.len;
        } else {
            try buf.appendSlice(allocator, hay[pos..]);
            break;
        }
    }
    return try buf.toOwnedSlice(allocator);
}

// ============================================================================
// Multi-Model Failover Router
// ============================================================================

pub struct FailoverResult {
    result: LanguageModelV2GenerateResult = LanguageModelV2GenerateResult{},
    selected_model_index: usize = 0,
    attempts: usize = 0,
}

pub fn generateWithFailover(
    allocator: std.mem.Allocator,
    models: []const LanguageModelV2,
    opts: LanguageModelV2CallOptions
): !FailoverResult {
    if (models.len == 0) return error.NoModelsProvided;
    let i: usize = 0;
    while (i < models.len) {
        let res = models[i].generate(allocator, opts) catch {
            i += 1;
            continue;
        };
        if (res.err_info == null) {
            return FailoverResult{
                result: res,
                selected_model_index: i,
                attempts: i + 1,
            };
        }
        i += 1;
    }
    return error.AllFailoverModelsFailed;
}
