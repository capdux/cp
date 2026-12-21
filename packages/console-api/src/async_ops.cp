// AsyncOp instrumentation protobuf types for console-api (rs.tokio.console.async_ops).

const std = @import("std");
import {
    Timestamp, WireReader,
    writeBytesField, writeStringField, writeU64Field, writeSubMsg, dupeStr,
} from "./wire.cp";
import { Id, MetaId, PollStats, Attribute } from "./common.cp";

pub struct AsyncOpStats {
    created_at: Timestamp? = null,
    dropped_at: Timestamp? = null,
    task_id: Id? = null,
    poll_stats: PollStats? = null,
    attributes: std.ArrayList(Attribute) = std.ArrayList(Attribute).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*a of _.attributes.items) a.deinit(alloc);
        _.attributes.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (ts := _.created_at) writeSubMsg(buf, alloc, 1, ts)?;
        if (ts := _.dropped_at) writeSubMsg(buf, alloc, 2, ts)?;
        if (tid := _.task_id) writeSubMsg(buf, alloc, 4, tid)?;
        if (ps := _.poll_stats) writeSubMsg(buf, alloc, 5, ps)?;
        for (a of _.attributes.items) writeSubMsg(buf, alloc, 6, a)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): AsyncOpStats! {
        let out = AsyncOpStats{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.created_at = Timestamp.decode(reader.readBytes()?)?; },
                2 => { out.dropped_at = Timestamp.decode(reader.readBytes()?)?; },
                4 => { out.task_id = Id.decode(reader.readBytes()?)?; },
                5 => { out.poll_stats = PollStats.decode(reader.readBytes()?)?; },
                6 => { out.attributes.append(alloc, Attribute.decode(alloc, reader.readBytes()?)?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct AsyncOp {
    id: Id? = null,
    metadata: MetaId? = null,
    source: []const u8 = "",
    parent_async_op_id: Id? = null,
    resource_id: Id? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.source.len > 0) { unsafe { alloc.free(_.source); } _.source = ""; }
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (aid := _.id) writeSubMsg(buf, alloc, 1, aid)?;
        if (mid := _.metadata) writeSubMsg(buf, alloc, 2, mid)?;
        if (_.source.len > 0) writeStringField(buf, alloc, 3, _.source)?;
        if (pid := _.parent_async_op_id) writeSubMsg(buf, alloc, 4, pid)?;
        if (rid := _.resource_id) writeSubMsg(buf, alloc, 5, rid)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): AsyncOp! {
        let out = AsyncOp{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.id = Id.decode(reader.readBytes()?)?; },
                2 => { out.metadata = MetaId.decode(reader.readBytes()?)?; },
                3 => { if (out.source.len > 0) unsafe { alloc.free(out.source); } out.source = dupeStr(alloc, reader.readBytes()?)?; },
                4 => { out.parent_async_op_id = Id.decode(reader.readBytes()?)?; },
                5 => { out.resource_id = Id.decode(reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct AsyncOpStatsEntry {
    key: u64 = 0,
    value: AsyncOpStats = AsyncOpStats{},
}

pub struct AsyncOpUpdate {
    new_async_ops: std.ArrayList(AsyncOp) = std.ArrayList(AsyncOp).empty,
    stats_update: std.ArrayList(AsyncOpStatsEntry) = std.ArrayList(AsyncOpStatsEntry).empty,
    dropped_events: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*a of _.new_async_ops.items) a.deinit(alloc);
        _.new_async_ops.deinit(alloc);
        for (*e of _.stats_update.items) e.value.deinit(alloc);
        _.stats_update.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        for (op of _.new_async_ops.items) writeSubMsg(buf, alloc, 1, op)?;
        for (entry of _.stats_update.items) {
            let map_entry: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer map_entry.deinit(alloc);
            writeU64Field(&map_entry, alloc, 1, entry.key)?;
            writeSubMsg(&map_entry, alloc, 2, entry.value)?;
            writeBytesField(buf, alloc, 2, map_entry.items)?;
        }
        if (_.dropped_events != 0) writeU64Field(buf, alloc, 3, _.dropped_events)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): AsyncOpUpdate! {
        let out = AsyncOpUpdate{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.new_async_ops.append(alloc, AsyncOp.decode(alloc, reader.readBytes()?)?)?; },
                2 => {
                    let er = WireReader.init(reader.readBytes()?);
                    let entry = AsyncOpStatsEntry{};
                    while (!er.isEof()) {
                        const etag = er.readTag()?;
                        if (etag.field_number == 1) {
                            entry.key = er.readVarint()?;
                        } else if (etag.field_number == 2) {
                            entry.value = AsyncOpStats.decode(alloc, er.readBytes()?)?;
                        } else {
                            er.skipField(etag.wire_type)?;
                        }
                    }
                    out.stats_update.append(alloc, entry)?;
                },
                3 => { out.dropped_events = reader.readVarint()?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}
