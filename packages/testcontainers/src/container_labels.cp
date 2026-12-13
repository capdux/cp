// Standard Testcontainers label constants, LabelSet builder, and Docker API filter JSON encoder.

const std = @import("std");
import { strEq } from "cap:ascii";
import { StringKV } from "./image.cp";
import { appendJsonString } from "./json_codec.cp";

pub const LABEL_TC: []const u8 = "org.testcontainers";
pub const LABEL_TC_LANG: []const u8 = "org.testcontainers.lang";
pub const LABEL_TC_VERSION: []const u8 = "org.testcontainers.version";
pub const LABEL_TC_SESSION_ID: []const u8 = "org.testcontainers.sessionId";
pub const LABEL_TC_REUSE: []const u8 = "org.testcontainers.reuse";
pub const LABEL_TC_REUSE_HASH: []const u8 = "org.testcontainers.reuse.hash";

/// Managed set of Docker container/network/volume labels with Docker `?filters=` JSON encoding.
pub struct LabelSet {
    items_list: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,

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
        _.items_list.deinit(alloc);
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        for (*kv of _.items_list.items) {
            if (strEq(kv.key, key)) {
                alloc.free(kv.value);
                kv.value = alloc.dupe(u8, val)?;
                return;
            }
        }
        _.items_list.append(alloc, StringKV.init(alloc, key, val)?)?;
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
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        buf.appendSlice(alloc, "{\"label\":[")?;
        for (i of 0.._.items_list.items.len) {
            if (i > 0) buf.append(alloc, ',')?;
            const kv = _.items_list.items[i];
            const pair = std.fmt.allocPrint(alloc, "{s}={s}", .{ kv.key, kv.value })?;
            defer alloc.free(pair);
            appendJsonString(&buf, alloc, pair)?;
        }
        buf.appendSlice(alloc, "]}")?;
        return buf.toOwnedSlice(alloc);
    }
}
