// Type definitions for CP

export fn appendJsonQuoted(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn stableHashInto(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: HashValue): !void;
export fn stableHash(alloc: std.mem.Allocator, val: HashValue): ![]u8;
export fn serializeKey(alloc: std.mem.Allocator, val: HashValue): !SerializedKey;
export fn serializeStringPair(alloc: std.mem.Allocator, url: &[]u8, token: &[]u8): !SerializedKey;
import { DEFAULT_DEDUPING_INTERVAL_MS, DEFAULT_FOCUS_THROTTLE_MS, DEFAULT_LOADING_TIMEOUT_MS, DEFAULT_ERROR_RETRY_INTERVAL_MS, DEFAULT_MAX_BACKOFF_SHIFT } from "./constants";
export fn mergeConfigs(base: SWRConfig, over: SWRConfigOverride): SWRConfig;
export fn computeErrorRetryDelay(retryCount: usize, baseIntervalMs: u64, jitter: f64): u64;
export fn shouldRetryError(config: SWRConfig, currentRetryCount: usize): bool;
import { RevalidateEvent } from "./constants";
import { SWRError, RevalidateEvent } from "./constants";
import { SWRCache } from "./cache";
export fn internalMutate(cache: &mut SWRCache, key: &[]u8, nextData: (&[]u8)?, mutator: FetcherFn?, revalidator: FetcherFn?, opts: MutatorOptions, nowMs: u64): !MutateResult;
export fn mutateByFilter(cache: &mut SWRCache, predicate: &(&[]u8) => bool, nextData: (&[]u8)?, revalidator: FetcherFn?, opts: MutatorOptions, nowMs: u64): !usize;
import { RevalidateEvent } from "./constants";
import { SWRConfig, SWRConfigOverride, EnvironmentState, mergeConfigs, computeErrorRetryDelay, shouldRetryError } from "./config";
import { SWRCache } from "./cache";
import { FetcherFn, FetchOutcome, MutatorOptions, MutateResult, internalMutate } from "./mutate";
export fn preload(cache: &mut SWRCache, key: &[]u8, fetcher: &(std.mem.Allocator, &[]u8) => FetchOutcome, nowMs: u64): !bool;
import { INFINITE_PREFIX, SUBSCRIPTION_PREFIX, SWRError } from "./constants";
import { SWRCache } from "./cache";
import { FetcherFn, FetchOutcome, MutatorOptions, internalMutate } from "./mutate";
import { RevalidateEvent } from "./constants";
import { SWRConfig, SWRConfigOverride, EnvironmentState, mergeConfigs } from "./config";
import { SWRCache } from "./cache";
import { FetcherFn, MutatorOptions, mutateByFilter, KeyFilterFn } from "./mutate";
import { SWRHook, SWRMiddlewareFn, preload } from "./swr";
