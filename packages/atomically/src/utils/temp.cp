const std = @import("std");
import { ManagedVec } from "cap:col";

import { PosixPath } from "cap:path";
import { attemptUnlink } from "../../../stubborn-fs/src/index.cp";
import { LIMIT_BASENAME_LENGTH } from "../constants.cp";

pub struct TempManager {
    pub store: std.StringHashMap(bool),
    pub allocator: std.mem.Allocator,
    pub counter: u64 = 1,

    pub static fn init(allocator: std.mem.Allocator): TempManager {
        return TempManager{
            store: std.StringHashMap(bool).init(allocator),
            allocator: allocator,
            counter: 1,
        };
    }

    pub fn deinit(*_) {
        _.purgeSyncAll();
        _.store.deinit();
    }

    pub fn create(*_, filePath: []const u8): !([]u8) {
        _.counter += 1;
        const ts_num: u64 = (1700000000 as u64) + (_.counter % 1000000);
        const rand_val: u32 = ((_.counter *% 2654435761) & 0xFFFFFF) as u32;
        return try std.fmt.allocPrint(_.allocator, "{s}.tmp-{d:0>10}{x:0>6}", .{ filePath, ts_num, rand_val });
    }

    pub fn get(*_, filePath: []const u8, purge_flag: bool): !([]u8) {
        let attempts: usize = 0;
        while (attempts < 16) : (attempts += 1) {
            const raw = try _.create(filePath);
            defer { unsafe { _.allocator.free(raw); } }
            const trunc = try truncate(_.allocator, raw);
            if (!_.store.contains(trunc)) {
                const key_copy = try unsafe { _.allocator.dupe(u8, trunc) };
                try _.store.put(key_copy, purge_flag);
                return trunc;
            }
            unsafe { _.allocator.free(trunc); }
        }
        return error.TempCollision;
    }

    pub fn dispose(*_, tempPath: []const u8) {
        if (kv := _.store.fetchRemove(tempPath)) {
            unsafe { _.allocator.free(kv.key); }
        }
    }

    pub fn purgeSync(*_, tempPath: []const u8) {
        if (kv := _.store.fetchRemove(tempPath)) {
            const should_purge = kv.value;
            unsafe { _.allocator.free(kv.key); }
            if (should_purge) attemptUnlink(tempPath);
        }
    }

    pub fn purgeSyncAll(*_) {
        let keys_to_remove = ManagedVec<[]const u8>.init(_.allocator);
        let it = _.store.iterator();
        while (entry := it.next()) {
            keys_to_remove.push(entry.key_ptr.*) catch {};
        }
        for (k of keys_to_remove.items) {
            if (kv := _.store.fetchRemove(k)) {
                if (kv.value) attemptUnlink(kv.key);
                unsafe { _.allocator.free(kv.key); }
            }
        }
    }
}

/// Truncate basename to LIMIT_BASENAME_LENGTH while preserving leading dot, extension, and .tmp- suffix.
pub fn truncate(allocator: std.mem.Allocator, filePath: []const u8): !([]u8) {
    const px = PosixPath{};
    const basename = px.basename(filePath, null);
    if (basename.len <= LIMIT_BASENAME_LENGTH) {
        return try unsafe { allocator.dupe(u8, filePath) };
    }
    const dir_prefix_len = if (filePath.len >= basename.len) filePath.len - basename.len else 0;
    const dir_prefix = filePath[0..dir_prefix_len];

    let leading_dot: []const u8 = "";
    let body = basename;
    if (body.len > 0 && body[0] == '.') {
        leading_dot = ".";
        body = body[1..];
    }

    let suffix_start: usize = body.len;
    if (tmp_idx := std.mem.lastIndexOf(u8, body, ".tmp-")) {
        suffix_start = tmp_idx;
        if (ext_idx := std.mem.lastIndexOfScalar(u8, body[0..tmp_idx], '.')) {
            suffix_start = ext_idx;
        }
    } else if (ext_idx := std.mem.lastIndexOfScalar(u8, body, '.')) {
        suffix_start = ext_idx;
    }

    const core = body[0..suffix_start];
    const suffix = body[suffix_start..];
    const excess = basename.len - LIMIT_BASENAME_LENGTH;
    const keep_len = if (core.len > excess) core.len - excess else 0;
    return try std.fmt.allocPrint(allocator, "{s}{s}{s}{s}", .{ dir_prefix, leading_dot, core[0..keep_len], suffix });
}
