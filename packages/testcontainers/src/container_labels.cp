// Standard Testcontainers label constants, LabelSet builder, and Docker API filter JSON encoder.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { StringKV } from "./image.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

fn appendJsonStr(buf: *OwnedBytes, s: []const u8): !void {
    buf.appendByte('"')?;
    for (c of s) {
        switch (c) {
            '"' => buf.appendSlice("\\\"")?,
            '\\' => buf.appendSlice("\\\\")?,
            '\n' => buf.appendSlice("\\n")?,
            '\r' => buf.appendSlice("\\r")?,
            '\t' => buf.appendSlice("\\t")?,
            else => {
                if (c < 0x20) {
                    buf.appendFmt("\\u{x:0>4}", .{c})?;
                } else {
                    buf.appendByte(c)?;
                }
            },
        }
    }
    buf.appendByte('"')?;
}

pub const LABEL_TC: []const u8 = "org.testcontainers";
pub const LABEL_TC_LANG: []const u8 = "org.testcontainers.lang";
pub const LABEL_TC_VERSION: []const u8 = "org.testcontainers.version";
pub const LABEL_TC_SESSION_ID: []const u8 = "org.testcontainers.sessionId";
pub const LABEL_TC_REUSE: []const u8 = "org.testcontainers.reuse";
pub const LABEL_TC_REUSE_HASH: []const u8 = "org.testcontainers.reuse.hash";

/// Managed set of Docker container/network/volume labels with Docker `?filters=` JSON encoding.
pub struct LabelSet {
    items_list: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(): LabelSet { return LabelSet{}; }

    pub static fn defaultTestcontainers(alloc: std.mem.Allocator, session_id: []const u8): LabelSet! {
        let ls = LabelSet.init();
        errdefer ls.deinit(alloc);
        ls.set(alloc, LABEL_TC, "true")?;
        ls.set(alloc, LABEL_TC_LANG, "cp")?;
        ls.set(alloc, LABEL_TC_VERSION, "0.29.2")?;
        ls.set(alloc, LABEL_TC_SESSION_ID, session_id)?;
        return ls;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*kv of _.items_list.items) kv.deinit(alloc);
        _.items_list.deinit();
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        for (*kv of _.items_list.items) {
            if (strEq(kv.key, key)) {
                freeBytes(alloc, kv.value);
                kv.value = dupeBytes(alloc, val)?;
                return;
            }
        }
        if (_.items_list.buf.len == 0) _.items_list.alloc = alloc;
        _.items_list.push(StringKV.init(alloc, key, val)?)?;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (kv of _.items_list.items) {
            if (strEq(kv.key, key)) return kv.value;
        }
        return null;
    }

    pub fn contains(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn len(): usize { return _.items_list.items.len; }

    /// Encode all labels as Docker Engine API `?filters=` JSON: `{"label":["k1=v1","k2=v2"]}`.
    pub fn toDockerFilterJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.appendSlice("{\"label\":[")?;
        for (i of 0.._.items_list.items.len) {
            if (i > 0) buf.appendByte(',')?;
            const kv = _.items_list.items[i];
            let pair = OwnedBytes.init(alloc);
            defer pair.deinit();
            pair.appendFmt("{s}={s}", .{ kv.key, kv.value })?;
            appendJsonStr(&buf, pair.asSlice())?;
        }
        buf.appendSlice("]}")?;
        return buf.toOwnedSlice();
    }
}
