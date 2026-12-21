// Task instrumentation protobuf types for console-api (rs.tokio.console.tasks).

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    Timestamp, Duration, WireReader,
    writeBytesField, writeU64Field, writeI32Field, writeSubMsg, dupeStr,
} from "./wire.cp";
import { Id, MetaId, SpanId, Field, Location, PollStats } from "./common.cp";

pub enum TaskKind: i32 {
    Spawn = 0,
    Blocking = 1,

    pub fn asStrName(): []const u8 {
        return switch (_) { .Spawn => "SPAWN", .Blocking => "BLOCKING" };
    }

    pub static fn fromStrName(value: []const u8): TaskKind? {
        if (strEq(value, "SPAWN")) return .Spawn;
        if (strEq(value, "BLOCKING")) return .Blocking;
        return null;
    }

    pub static fn fromI32(v: i32): TaskKind? {
        return switch (v) { 0 => .Spawn, 1 => .Blocking, else => null };
    }
}

pub struct DurationHistogram {
    raw_histogram: []const u8 = "",
    max_value: u64 = 0,
    high_outliers: u64 = 0,
    highest_outlier: u64? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.raw_histogram.len > 0) { unsafe { alloc.free(_.raw_histogram); } _.raw_histogram = ""; }
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.raw_histogram.len > 0) writeBytesField(buf, alloc, 1, _.raw_histogram)?;
        if (_.max_value != 0) writeU64Field(buf, alloc, 2, _.max_value)?;
        if (_.high_outliers != 0) writeU64Field(buf, alloc, 3, _.high_outliers)?;
        if (ho := _.highest_outlier) writeU64Field(buf, alloc, 4, ho)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): DurationHistogram! {
        let out = DurationHistogram{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { if (out.raw_histogram.len > 0) unsafe { alloc.free(out.raw_histogram); } out.raw_histogram = dupeStr(alloc, reader.readBytes()?)?; },
                2 => { out.max_value = reader.readVarint()?; },
                3 => { out.high_outliers = reader.readVarint()?; },
                4 => { out.highest_outlier = reader.readVarint()?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct TaskStats {
    created_at: Timestamp? = null,
    dropped_at: Timestamp? = null,
    wakes: u64 = 0,
    waker_clones: u64 = 0,
    waker_drops: u64 = 0,
    last_wake: Timestamp? = null,
    poll_stats: PollStats? = null,
    self_wakes: u64 = 0,
    scheduled_time: Duration? = null,

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (ts := _.created_at) writeSubMsg(buf, alloc, 1, ts)?;
        if (ts := _.dropped_at) writeSubMsg(buf, alloc, 2, ts)?;
        if (_.wakes != 0) writeU64Field(buf, alloc, 3, _.wakes)?;
        if (_.waker_clones != 0) writeU64Field(buf, alloc, 4, _.waker_clones)?;
        if (_.waker_drops != 0) writeU64Field(buf, alloc, 5, _.waker_drops)?;
        if (ts := _.last_wake) writeSubMsg(buf, alloc, 6, ts)?;
        if (ps := _.poll_stats) writeSubMsg(buf, alloc, 7, ps)?;
        if (_.self_wakes != 0) writeU64Field(buf, alloc, 8, _.self_wakes)?;
        if (d := _.scheduled_time) writeSubMsg(buf, alloc, 9, d)?;
    }

    pub static fn decode(data: []const u8): TaskStats! {
        let out = TaskStats{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.created_at = Timestamp.decode(reader.readBytes()?)?; },
                2 => { out.dropped_at = Timestamp.decode(reader.readBytes()?)?; },
                3 => { out.wakes = reader.readVarint()?; },
                4 => { out.waker_clones = reader.readVarint()?; },
                5 => { out.waker_drops = reader.readVarint()?; },
                6 => { out.last_wake = Timestamp.decode(reader.readBytes()?)?; },
                7 => { out.poll_stats = PollStats.decode(reader.readBytes()?)?; },
                8 => { out.self_wakes = reader.readVarint()?; },
                9 => { out.scheduled_time = Duration.decode(reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct ConsoleTask {
    id: Id? = null,
    metadata: MetaId? = null,
    kind: i32 = 0,
    fields: std.ArrayList(Field) = std.ArrayList(Field).empty,
    parents: std.ArrayList(SpanId) = std.ArrayList(SpanId).empty,
    location: Location? = null,

    pub fn kindEnum(): TaskKind { return TaskKind.fromI32(_.kind) orelse .Spawn; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.fields.items) f.deinit(alloc);
        _.fields.deinit(alloc);
        _.parents.deinit(alloc);
        if (*loc := _.location) loc.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (tid := _.id) writeSubMsg(buf, alloc, 1, tid)?;
        if (mid := _.metadata) writeSubMsg(buf, alloc, 2, mid)?;
        if (_.kind != 0) writeI32Field(buf, alloc, 3, _.kind)?;
        for (f of _.fields.items) writeSubMsg(buf, alloc, 4, f)?;
        for (p of _.parents.items) writeSubMsg(buf, alloc, 5, p)?;
        if (loc := _.location) writeSubMsg(buf, alloc, 6, loc)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): ConsoleTask! {
        let out = ConsoleTask{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.id = Id.decode(reader.readBytes()?)?; },
                2 => { out.metadata = MetaId.decode(reader.readBytes()?)?; },
                3 => { out.kind = reader.readI32()?; },
                4 => { out.fields.append(alloc, Field.decode(alloc, reader.readBytes()?)?)?; },
                5 => { out.parents.append(alloc, SpanId.decode(reader.readBytes()?)?)?; },
                6 => { out.location = Location.decode(alloc, reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub enum PollTimesHistogramTag: u8 {
    LegacyHistogram = 3,
    Histogram = 4,
}

pub struct PollTimesHistogram {
    tag: PollTimesHistogramTag = .Histogram,
    legacy_histogram: []const u8 = "",
    histogram: DurationHistogram = DurationHistogram{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag == .LegacyHistogram && _.legacy_histogram.len > 0) {
            unsafe { alloc.free(_.legacy_histogram); }
            _.legacy_histogram = "";
        }
        if (_.tag == .Histogram) _.histogram.deinit(alloc);
    }
}

pub struct TaskDetails {
    task_id: Id? = null,
    now: Timestamp? = null,
    scheduled_times_histogram: DurationHistogram? = null,
    poll_times_histogram: PollTimesHistogram? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (*h := _.scheduled_times_histogram) h.deinit(alloc);
        if (*p := _.poll_times_histogram) p.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (tid := _.task_id) writeSubMsg(buf, alloc, 1, tid)?;
        if (ts := _.now) writeSubMsg(buf, alloc, 2, ts)?;
        if (pth := _.poll_times_histogram) {
            switch (pth.tag) {
                .LegacyHistogram => writeBytesField(buf, alloc, 3, pth.legacy_histogram)?,
                .Histogram => writeSubMsg(buf, alloc, 4, pth.histogram)?,
            }
        }
        if (sth := _.scheduled_times_histogram) writeSubMsg(buf, alloc, 5, sth)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): TaskDetails! {
        let out = TaskDetails{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.task_id = Id.decode(reader.readBytes()?)?; },
                2 => { out.now = Timestamp.decode(reader.readBytes()?)?; },
                3 => {
                    if (*old := out.poll_times_histogram) old.deinit(alloc);
                    out.poll_times_histogram = PollTimesHistogram{
                        tag: .LegacyHistogram,
                        legacy_histogram: dupeStr(alloc, reader.readBytes()?)?,
                    };
                },
                4 => {
                    if (*old := out.poll_times_histogram) old.deinit(alloc);
                    out.poll_times_histogram = PollTimesHistogram{
                        tag: .Histogram,
                        histogram: DurationHistogram.decode(alloc, reader.readBytes()?)?,
                    };
                },
                5 => {
                    if (*old := out.scheduled_times_histogram) old.deinit(alloc);
                    out.scheduled_times_histogram = DurationHistogram.decode(alloc, reader.readBytes()?)?;
                },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct TaskStatsEntry {
    key: u64 = 0,
    value: TaskStats = TaskStats{},
}

pub struct TaskUpdate {
    new_tasks: std.ArrayList(ConsoleTask) = std.ArrayList(ConsoleTask).empty,
    stats_update: std.ArrayList(TaskStatsEntry) = std.ArrayList(TaskStatsEntry).empty,
    dropped_events: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*t of _.new_tasks.items) t.deinit(alloc);
        _.new_tasks.deinit(alloc);
        _.stats_update.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        for (t of _.new_tasks.items) writeSubMsg(buf, alloc, 1, t)?;
        for (entry of _.stats_update.items) {
            let map_entry: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer map_entry.deinit(alloc);
            writeU64Field(&map_entry, alloc, 1, entry.key)?;
            writeSubMsg(&map_entry, alloc, 2, entry.value)?;
            writeBytesField(buf, alloc, 3, map_entry.items)?;
        }
        if (_.dropped_events != 0) writeU64Field(buf, alloc, 4, _.dropped_events)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): TaskUpdate! {
        let out = TaskUpdate{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.new_tasks.append(alloc, ConsoleTask.decode(alloc, reader.readBytes()?)?)?; },
                3 => {
                    let er = WireReader.init(reader.readBytes()?);
                    let entry = TaskStatsEntry{};
                    while (!er.isEof()) {
                        const etag = er.readTag()?;
                        if (etag.field_number == 1) {
                            entry.key = er.readVarint()?;
                        } else if (etag.field_number == 2) {
                            entry.value = TaskStats.decode(er.readBytes()?)?;
                        } else {
                            er.skipField(etag.wire_type)?;
                        }
                    }
                    out.stats_update.append(alloc, entry)?;
                },
                4 => { out.dropped_events = reader.readVarint()?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}
