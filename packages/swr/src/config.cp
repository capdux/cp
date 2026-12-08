const std = @import("std");
import {
    DEFAULT_DEDUPING_INTERVAL_MS,
    DEFAULT_FOCUS_THROTTLE_MS,
    DEFAULT_LOADING_TIMEOUT_MS,
    DEFAULT_ERROR_RETRY_INTERVAL_MS,
    DEFAULT_MAX_BACKOFF_SHIFT,
} from "./constants";

pub const CompareFn = *const fn ([]const u8, []const u8) bool;
pub const OnSuccessFn = *const fn ([]const u8, []const u8) void;
pub const OnErrorFn = *const fn ([]const u8, []const u8) void;
pub const OnLoadingSlowFn = *const fn ([]const u8) void;

pub const SWRConfig = struct {
    pub revalidateOnFocus: bool = true,
    pub revalidateOnReconnect: bool = true,
    pub revalidateIfStale: bool = true,
    pub revalidateOnMount: bool? = null,
    pub shouldRetryOnError: bool = true,
    pub errorRetryInterval: u64 = DEFAULT_ERROR_RETRY_INTERVAL_MS,
    pub errorRetryCount: usize? = null,
    pub focusThrottleInterval: u64 = DEFAULT_FOCUS_THROTTLE_MS,
    pub dedupingInterval: u64 = DEFAULT_DEDUPING_INTERVAL_MS,
    pub loadingTimeout: u64 = DEFAULT_LOADING_TIMEOUT_MS,
    pub refreshInterval: u64 = 0,
    pub refreshWhenHidden: bool = false,
    pub refreshWhenOffline: bool = false,
    pub keepPreviousData: bool = false,
    pub fallbackData: ([]const u8)? = null,
    pub isPaused: bool = false,
    pub compare: CompareFn? = null,
    pub onSuccess: OnSuccessFn? = null,
    pub onError: OnErrorFn? = null,
    pub onLoadingSlow: OnLoadingSlowFn? = null,

    pub static fn defaultConfig(): SWRConfig {
        return SWRConfig{};
    }

    pub static fn immutableConfig(): SWRConfig {
        return SWRConfig{
            revalidateIfStale: false,
            revalidateOnFocus: false,
            revalidateOnReconnect: false,
        };
    }

    pub fn isEqual(a: []const u8, b: []const u8): bool {
        if (cmp := _.compare) {
            return cmp(a, b);
        }
        return std.mem.eql(u8, a, b);
    }
};

pub const SWRConfigOverride = struct {
    pub revalidateOnFocus: bool? = null,
    pub revalidateOnReconnect: bool? = null,
    pub revalidateIfStale: bool? = null,
    pub revalidateOnMount: bool? = null,
    pub shouldRetryOnError: bool? = null,
    pub errorRetryInterval: u64? = null,
    pub errorRetryCount: usize? = null,
    pub focusThrottleInterval: u64? = null,
    pub dedupingInterval: u64? = null,
    pub loadingTimeout: u64? = null,
    pub refreshInterval: u64? = null,
    pub refreshWhenHidden: bool? = null,
    pub refreshWhenOffline: bool? = null,
    pub keepPreviousData: bool? = null,
    pub fallbackData: ([]const u8)? = null,
    pub isPaused: bool? = null,
    pub compare: CompareFn? = null,
    pub onSuccess: OnSuccessFn? = null,
    pub onError: OnErrorFn? = null,
    pub onLoadingSlow: OnLoadingSlowFn? = null,
};

pub fn mergeConfigs(base: SWRConfig, over: SWRConfigOverride): SWRConfig {
    return SWRConfig{
        revalidateOnFocus: over.revalidateOnFocus ?? base.revalidateOnFocus,
        revalidateOnReconnect: over.revalidateOnReconnect ?? base.revalidateOnReconnect,
        revalidateIfStale: over.revalidateIfStale ?? base.revalidateIfStale,
        revalidateOnMount: over.revalidateOnMount ?? base.revalidateOnMount,
        shouldRetryOnError: over.shouldRetryOnError ?? base.shouldRetryOnError,
        errorRetryInterval: over.errorRetryInterval ?? base.errorRetryInterval,
        errorRetryCount: over.errorRetryCount ?? base.errorRetryCount,
        focusThrottleInterval: over.focusThrottleInterval ?? base.focusThrottleInterval,
        dedupingInterval: over.dedupingInterval ?? base.dedupingInterval,
        loadingTimeout: over.loadingTimeout ?? base.loadingTimeout,
        refreshInterval: over.refreshInterval ?? base.refreshInterval,
        refreshWhenHidden: over.refreshWhenHidden ?? base.refreshWhenHidden,
        refreshWhenOffline: over.refreshWhenOffline ?? base.refreshWhenOffline,
        keepPreviousData: over.keepPreviousData ?? base.keepPreviousData,
        fallbackData: over.fallbackData ?? base.fallbackData,
        isPaused: over.isPaused ?? base.isPaused,
        compare: over.compare ?? base.compare,
        onSuccess: over.onSuccess ?? base.onSuccess,
        onError: over.onError ?? base.onError,
        onLoadingSlow: over.onLoadingSlow ?? base.onLoadingSlow,
    };
}

/// Exponential backoff matching SWR's `onErrorRetry`:
/// `~~((jitter + 0.5) * (1 << min(count, 8))) * baseInterval`
/// where `jitter` is in `[0.0, 1.0)`.
pub fn computeErrorRetryDelay(retryCount: usize, baseIntervalMs: u64, jitter: f64): u64 {
    const clampedJitter = if (jitter < 0.0) 0.0 else if (jitter >= 1.0) 0.999999 else jitter;
    const shift: u6 = if (retryCount > DEFAULT_MAX_BACKOFF_SHIFT) DEFAULT_MAX_BACKOFF_SHIFT else @as(u6, @intCast(retryCount));
    const mult = @as(f64, @floatFromInt(@as(u64, 1) << shift));
    const factor = @as(u64, @intFromFloat(@floor((clampedJitter + 0.5) * mult)));
    return factor * baseIntervalMs;
}

pub fn shouldRetryError(config: SWRConfig, currentRetryCount: usize): bool {
    if (!config.shouldRetryOnError) return false;
    if (maxRetries := config.errorRetryCount) {
        return currentRetryCount < maxRetries;
    }
    return true;
}

pub const EnvironmentState = struct {
    pub online: bool = true,
    pub visible: bool = true,
    pub lastFocusAtMs: u64 = 0,
    pub hasFocusedOnce: bool = false,

    pub fn isOnline(): bool {
        return _.online;
    }

    pub fn isVisible(): bool {
        return _.visible;
    }

    pub fn canFocusRevalidate(*_, nowMs: u64, throttleMs: u64): bool {
        if (!_.online || !_.visible) return false;
        if (_.hasFocusedOnce && nowMs < _.lastFocusAtMs + throttleMs) {
            return false;
        }
        _.hasFocusedOnce = true;
        _.lastFocusAtMs = nowMs;
        return true;
    }

    pub fn canRefresh(config: SWRConfig): bool {
        if (config.refreshInterval == 0 || config.isPaused) return false;
        if (!_.visible && !config.refreshWhenHidden) return false;
        if (!_.online && !config.refreshWhenOffline) return false;
        return true;
    }
};
