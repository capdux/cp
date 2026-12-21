const std = @import("std");
import { SigningKey } from "./jwk.cp";

pub struct CacheEntry {
    pub kid: []const u8 = "",
    pub key: SigningKey = SigningKey{},
    pub fetched_at_ms: i64 = 0,
    pub last_access_seq: u64 = 0,
}

pub struct SigningKeyCache {
    pub max_entries: usize,
    pub max_age_ms: i64,
    pub max_age_fallback_ms: i64,
    pub entries: std.ArrayList(CacheEntry),
    pub access_seq: u64,

    pub static fn init(max_entries: usize, max_age_ms: i64, max_age_fallback_ms: i64): SigningKeyCache {
        return SigningKeyCache{
            max_entries: if (max_entries == 0) 5 else max_entries,
            max_age_ms: if (max_age_ms <= 0) 600000 else max_age_ms,
            max_age_fallback_ms: max_age_fallback_ms,
            entries: .empty,
            access_seq: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*entry of _.entries.items) {
            if (entry.kid.len > 0) unsafe { allocator.free(entry.kid); }
            entry.key.deinit(allocator);
        }
        _.entries.deinit(allocator);
    }

    pub fn getFresh(*_, allocator: std.mem.Allocator, kid: []const u8, now_ms: i64): !SigningKey? {
        for (*entry of _.entries.items) {
            if (std.mem.eql(u8, entry.kid, kid)) {
                if ((now_ms - entry.fetched_at_ms) < _.max_age_ms) {
                    _.access_seq += 1;
                    entry.last_access_seq = _.access_seq;
                    return try entry.key.clone(allocator);
                }
                return null;
            }
        }
        return null;
    }

    pub fn getStaleFallback(*_, allocator: std.mem.Allocator, kid: []const u8, now_ms: i64): !SigningKey? {
        if (_.max_age_fallback_ms <= 0) return null;
        for (*entry of _.entries.items) {
            if (std.mem.eql(u8, entry.kid, kid)) {
                if ((now_ms - entry.fetched_at_ms) < (_.max_age_ms + _.max_age_fallback_ms)) {
                    _.access_seq += 1;
                    entry.last_access_seq = _.access_seq;
                    return try entry.key.clone(allocator);
                }
                return null;
            }
        }
        return null;
    }

    pub fn put(*_, allocator: std.mem.Allocator, kid: []const u8, key: SigningKey, now_ms: i64): !void {
        _.access_seq += 1;
        for (*entry of _.entries.items) {
            if (std.mem.eql(u8, entry.kid, kid)) {
                entry.key.deinit(allocator);
                entry.key = try key.clone(allocator);
                entry.fetched_at_ms = now_ms;
                entry.last_access_seq = _.access_seq;
                return;
            }
        }
        if (_.entries.items.len >= _.max_entries) {
            let lru_idx: usize = 0;
            let min_seq = _.entries.items[0].last_access_seq;
            let idx: usize = 0;
            while (idx < _.entries.items.len) : (idx += 1) {
                if (_.entries.items[idx].last_access_seq < min_seq) {
                    min_seq = _.entries.items[idx].last_access_seq;
                    lru_idx = idx;
                }
            }
            if (_.entries.items[lru_idx].kid.len > 0) unsafe { allocator.free(_.entries.items[lru_idx].kid); }
            _.entries.items[lru_idx].key.deinit(allocator);
            * = _.entries.swapRemove(lru_idx);
        }
        try _.entries.append(allocator, CacheEntry{
            kid: if (kid.len > 0) try unsafe { allocator.dupe(u8, kid) } else "",
            key: try key.clone(allocator),
            fetched_at_ms: now_ms,
            last_access_seq: _.access_seq,
        });
    }
}

pub struct JwksRateLimiter {
    pub requests_per_minute: usize,
    pub window_start_ms: i64,
    pub used_tokens: usize,

    pub static fn init(requests_per_minute: usize): JwksRateLimiter {
        return JwksRateLimiter{
            requests_per_minute: if (requests_per_minute == 0) 10 else requests_per_minute,
            window_start_ms: -1,
            used_tokens: 0,
        };
    }

    pub fn tryConsume(*_, now_ms: i64): bool {
        if (_.window_start_ms < 0 || (now_ms - _.window_start_ms) >= 60000) {
            _.window_start_ms = now_ms;
            _.used_tokens = 0;
        }
        if (_.used_tokens >= _.requests_per_minute) return false;
        _.used_tokens += 1;
        return true;
    }

    pub fn remaining(now_ms: i64): usize {
        if (_.window_start_ms < 0 || (now_ms - _.window_start_ms) >= 60000) return _.requests_per_minute;
        if (_.used_tokens >= _.requests_per_minute) return 0;
        return _.requests_per_minute - _.used_tokens;
    }
}
