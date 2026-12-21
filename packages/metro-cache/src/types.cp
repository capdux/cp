// metro-cache/src/types.cp — Core errors, cache values, and logger types
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";

pub err CacheError {
    InvalidEndpoint,
    HttpFailure,
    NetworkFailure,
    AggregateWriteFailure,
    IoFailure,
    InvalidJson,
    InvalidKey,
    InvalidHex,
    OutOfMemory,
    Timeout,
}

pub struct HttpError {
    pub message: []const u8,
    pub code: u16,

    pub static fn init(message: []const u8, code: u16): HttpError { return HttpError{ message: message, code: code }; }
    pub fn isClientError(): bool { return _.code >= 400 && _.code < 500; }
    pub fn isServerError(): bool { return _.code >= 500 && _.code < 600; }
    pub fn isSuccess(): bool { return _.code >= 200 && _.code <= 299; }
}

pub struct NetworkError {
    pub message: []const u8,
    pub code: []const u8,

    pub static fn init(message: []const u8, code: []const u8): NetworkError { return NetworkError{ message: message, code: code }; }
    pub fn isTimeout(): bool { return strEq(_.code, "ETIMEDOUT"); }
    pub fn isParamsError(): bool { return strEq(_.code, "EGETPARAMS"); }
}

pub enum CacheValueKind {
    Binary,
    Json,
}

pub struct CacheValue {
    pub kind: CacheValueKind,
    pub data: []u8,

    pub static fn binary(allocator: std.mem.Allocator, bytes: []const u8): !CacheValue { return CacheValue{ kind: CacheValueKind.Binary, data: try unsafe { allocator.dupe(u8, bytes) } }; }
    pub static fn json(allocator: std.mem.Allocator, text: []const u8): !CacheValue { return CacheValue{ kind: CacheValueKind.Json, data: try unsafe { allocator.dupe(u8, text) } }; }
    pub fn clone(allocator: std.mem.Allocator): !CacheValue { return CacheValue{ kind: _.kind, data: try unsafe { allocator.dupe(u8, _.data) } }; }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.data.len > 0) { unsafe { allocator.free(_.data); } _.data = &.{}; }
    }
    pub fn isBinary(): bool { return _.kind == CacheValueKind.Binary; }
    pub fn asString(): []const u8 { return _.data; }
}

pub struct CacheLogEntry {
    pub action_name: []const u8,
    pub log_entry_label: []u8,
    pub action_result: []const u8,
    pub duration_ms: i64,
}

pub struct CacheLogger {
    pub entries: std.ArrayList(CacheLogEntry) = .empty,
    pub enabled: bool = true,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (entry of _.entries.items) unsafe { allocator.free(entry.log_entry_label); }
        _.entries.deinit(allocator);
    }

    pub fn log(*_, allocator: std.mem.Allocator, action_name: []const u8, label: []const u8, result: []const u8, duration_ms: i64): !void {
        if (!_.enabled) return;
        try _.entries.append(allocator, CacheLogEntry{
            action_name: action_name,
            log_entry_label: try unsafe { allocator.dupe(u8, label) },
            action_result: result,
            duration_ms: duration_ms,
        });
    }

    pub fn count(): usize { return _.entries.items.len; }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (entry of _.entries.items) unsafe { allocator.free(entry.log_entry_label); }
        _.entries.clearRetainingCapacity();
    }
}

pub struct StoreWriteFailure {
    pub store_name: []const u8,
    pub error_message: []const u8,
}

pub struct AggregateWriteError {
    pub failures: std.ArrayList(StoreWriteFailure) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.failures.deinit(allocator);
    }

    pub fn add(*_, allocator: std.mem.Allocator, store_name: []const u8, error_message: []const u8): !void {
        try _.failures.append(allocator, StoreWriteFailure{
            store_name: store_name,
            error_message: error_message,
        });
    }

    pub fn formatMessage(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice("Cache write failed for store(s): ");
        let seen = ManagedVec<[]const u8>.init(allocator);
        for (f of _.failures.items) {
            let dup = false;
            for (s of seen.items) {
                if (strEq(s, f.store_name)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                if (seen.items.len > 0) try out.appendSlice(", ");
                try out.appendSlice(f.store_name);
                try seen.push(f.store_name);
            }
        }
        return try out.toOwnedSlice();
    }
}
