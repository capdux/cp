const std = @import("std");

pub const INFINITE_PREFIX: []const u8 = "$inf$";
pub const SUBSCRIPTION_PREFIX: []const u8 = "$sub$";
pub const PRELOAD_PREFIX: []const u8 = "$req$";

pub const FOCUS_EVENT: u8 = 0;
pub const RECONNECT_EVENT: u8 = 1;
pub const MUTATE_EVENT: u8 = 2;
pub const ERROR_REVALIDATE_EVENT: u8 = 3;
pub const UNLOAD_EVENT: u8 = 4;

pub const DEFAULT_DEDUPING_INTERVAL_MS: u64 = 2000;
pub const DEFAULT_FOCUS_THROTTLE_MS: u64 = 5000;
pub const DEFAULT_LOADING_TIMEOUT_MS: u64 = 3000;
pub const DEFAULT_ERROR_RETRY_INTERVAL_MS: u64 = 5000;
pub const DEFAULT_MAX_BACKOFF_SHIFT: u6 = 8;

pub const RevalidateEvent = enum(u8) {
    focus = 0,
    reconnect = 1,
    mutate = 2,
    error_revalidate = 3,
    unload = 4,

    pub fn toCode(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .focus => "FOCUS_EVENT",
            .reconnect => "RECONNECT_EVENT",
            .mutate => "MUTATE_EVENT",
            .error_revalidate => "ERROR_REVALIDATE_EVENT",
            .unload => "UNLOAD_EVENT",
        };
    }
};

pub const SWRError = error{
    FetchFailed,
    MutationFailed,
    InvalidKey,
    NotFound,
    OutOfMemory,
};
