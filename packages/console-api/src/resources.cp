// Resource instrumentation protobuf types for console-api (rs.tokio.console.resources).

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    Timestamp, WireReader,
    writeBytesField, writeStringField, writeU64Field, writeI32Field, writeBoolField, writeSubMsg, dupeStr,
} from "./wire.cp";
import { Id, MetaId, Location, Attribute } from "./common.cp";

pub enum KnownResourceKind: i32 {
    Timer = 0,

    pub fn asStrName(): []const u8 { return switch (_) { .Timer => "TIMER" }; }

    pub static fn fromStrName(value: []const u8): KnownResourceKind? {
        if (strEq(value, "TIMER")) return .Timer;
        return null;
    }

    pub static fn fromI32(v: i32): KnownResourceKind? {
        return switch (v) { 0 => .Timer, else => null };
    }
}

pub enum ResourceKindTag: u8 {
    Known = 1,
    Other = 2,
}

pub struct ResourceKind {
    tag: ResourceKindTag = .Known,
    known: i32 = 0,
    other: []const u8 = "",

    pub static fn fromKnown(k: KnownResourceKind): ResourceKind {
        return ResourceKind{ tag: .Known, known: @intFromEnum(k), other: "" };
    }

    pub static fn fromOther(s: []const u8): ResourceKind {
        return ResourceKind{ tag: .Other, known: 0, other: s };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag == .Other && _.other.len > 0) { unsafe { alloc.free(_.other); } _.other = ""; }
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        switch (_.tag) {
            .Known => writeI32Field(buf, alloc, 1, _.known)?,
            .Other => writeStringField(buf, alloc, 2, _.other)?,
        }
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): ResourceKind! {
        let out = ResourceKind{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.tag = .Known; out.known = reader.readI32()?; },
                2 => {
                    if (out.tag == .Other && out.other.len > 0) unsafe { alloc.free(out.other); }
                    out.tag = .Other;
                    out.other = dupeStr(alloc, reader.readBytes()?)?;
                },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct ResourceStats {
    created_at: Timestamp? = null,
    dropped_at: Timestamp? = null,
    attributes: std.ArrayList(Attribute) = std.ArrayList(Attribute).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*a of _.attributes.items) a.deinit(alloc);
        _.attributes.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (ts := _.created_at) writeSubMsg(buf, alloc, 1, ts)?;
        if (ts := _.dropped_at) writeSubMsg(buf, alloc, 2, ts)?;
        for (a of _.attributes.items) writeSubMsg(buf, alloc, 3, a)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): ResourceStats! {
        let out = ResourceStats{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.created_at = Timestamp.decode(reader.readBytes()?)?; },
                2 => { out.dropped_at = Timestamp.decode(reader.readBytes()?)?; },
                3 => { out.attributes.append(alloc, Attribute.decode(alloc, reader.readBytes()?)?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct PollOp {
    metadata: MetaId? = null,
    resource_id: Id? = null,
    name: []const u8 = "",
    task_id: Id? = null,
    async_op_id: Id? = null,
    is_ready: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = ""; }
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (mid := _.metadata) writeSubMsg(buf, alloc, 2, mid)?;
        if (rid := _.resource_id) writeSubMsg(buf, alloc, 3, rid)?;
        if (_.name.len > 0) writeStringField(buf, alloc, 4, _.name)?;
        if (tid := _.task_id) writeSubMsg(buf, alloc, 5, tid)?;
        if (aid := _.async_op_id) writeSubMsg(buf, alloc, 6, aid)?;
        if (_.is_ready) writeBoolField(buf, alloc, 7, true)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): PollOp! {
        let out = PollOp{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                2 => { out.metadata = MetaId.decode(reader.readBytes()?)?; },
                3 => { out.resource_id = Id.decode(reader.readBytes()?)?; },
                4 => { if (out.name.len > 0) unsafe { alloc.free(out.name); } out.name = dupeStr(alloc, reader.readBytes()?)?; },
                5 => { out.task_id = Id.decode(reader.readBytes()?)?; },
                6 => { out.async_op_id = Id.decode(reader.readBytes()?)?; },
                7 => { out.is_ready = reader.readBool()?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct Resource {
    id: Id? = null,
    metadata: MetaId? = null,
    concrete_type: []const u8 = "",
    kind: ResourceKind? = null,
    location: Location? = null,
    parent_resource_id: Id? = null,
    is_internal: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.concrete_type.len > 0) { unsafe { alloc.free(_.concrete_type); } _.concrete_type = ""; }
        if (*k := _.kind) k.deinit(alloc);
        if (*loc := _.location) loc.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (rid := _.id) writeSubMsg(buf, alloc, 1, rid)?;
        if (mid := _.metadata) writeSubMsg(buf, alloc, 2, mid)?;
        if (_.concrete_type.len > 0) writeStringField(buf, alloc, 3, _.concrete_type)?;
        if (k := _.kind) writeSubMsg(buf, alloc, 4, k)?;
        if (loc := _.location) writeSubMsg(buf, alloc, 5, loc)?;
        if (pid := _.parent_resource_id) writeSubMsg(buf, alloc, 6, pid)?;
        if (_.is_internal) writeBoolField(buf, alloc, 7, true)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): Resource! {
        let out = Resource{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.id = Id.decode(reader.readBytes()?)?; },
                2 => { out.metadata = MetaId.decode(reader.readBytes()?)?; },
                3 => { if (out.concrete_type.len > 0) unsafe { alloc.free(out.concrete_type); } out.concrete_type = dupeStr(alloc, reader.readBytes()?)?; },
                4 => { out.kind = ResourceKind.decode(alloc, reader.readBytes()?)?; },
                5 => { out.location = Location.decode(alloc, reader.readBytes()?)?; },
                6 => { out.parent_resource_id = Id.decode(reader.readBytes()?)?; },
                7 => { out.is_internal = reader.readBool()?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct ResourceStatsEntry {
    key: u64 = 0,
    value: ResourceStats = ResourceStats{},
}

pub struct ResourceUpdate {
    new_resources: std.ArrayList(Resource) = std.ArrayList(Resource).empty,
    stats_update: std.ArrayList(ResourceStatsEntry) = std.ArrayList(ResourceStatsEntry).empty,
    new_poll_ops: std.ArrayList(PollOp) = std.ArrayList(PollOp).empty,
    dropped_events: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.new_resources.items) r.deinit(alloc);
        _.new_resources.deinit(alloc);
        for (*e of _.stats_update.items) e.value.deinit(alloc);
        _.stats_update.deinit(alloc);
        for (*p of _.new_poll_ops.items) p.deinit(alloc);
        _.new_poll_ops.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        for (r of _.new_resources.items) writeSubMsg(buf, alloc, 1, r)?;
        for (entry of _.stats_update.items) {
            let map_entry: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer map_entry.deinit(alloc);
            writeU64Field(&map_entry, alloc, 1, entry.key)?;
            writeSubMsg(&map_entry, alloc, 2, entry.value)?;
            writeBytesField(buf, alloc, 2, map_entry.items)?;
        }
        for (p of _.new_poll_ops.items) writeSubMsg(buf, alloc, 3, p)?;
        if (_.dropped_events != 0) writeU64Field(buf, alloc, 4, _.dropped_events)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): ResourceUpdate! {
        let out = ResourceUpdate{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.new_resources.append(alloc, Resource.decode(alloc, reader.readBytes()?)?)?; },
                2 => {
                    let er = WireReader.init(reader.readBytes()?);
                    let entry = ResourceStatsEntry{};
                    while (!er.isEof()) {
                        const etag = er.readTag()?;
                        if (etag.field_number == 1) {
                            entry.key = er.readVarint()?;
                        } else if (etag.field_number == 2) {
                            entry.value = ResourceStats.decode(alloc, er.readBytes()?)?;
                        } else {
                            er.skipField(etag.wire_type)?;
                        }
                    }
                    out.stats_update.append(alloc, entry)?;
                },
                3 => { out.new_poll_ops.append(alloc, PollOp.decode(alloc, reader.readBytes()?)?)?; },
                4 => { out.dropped_events = reader.readVarint()?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}
