// Event recording to JSON lines / memory sink for console-subscriber (src/record.rs).

const std = @import("std");
import { Timestamp } from "../../console-api/src/index.cp";

pub const DATA_FORMAT_VERSION: u8 = 1;

pub struct RecordHeader {
    v: u8 = DATA_FORMAT_VERSION,
    start_time_secs: i64 = 0,
    start_time_nanos: i32 = 0,

    pub static fn init(start_ts: Timestamp): RecordHeader {
        return RecordHeader{
            v: DATA_FORMAT_VERSION,
            start_time_secs: start_ts.seconds,
            start_time_nanos: start_ts.nanos,
        };
    }

    pub fn toJsonLine(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"v\":{d},\"start_time\":{{\"secs\":{d},\"nanos\":{d}}}}}\n",
            .{ _.v, _.start_time_secs, _.start_time_nanos },
        );
    }
}

pub enum RecordEventKind: u8 {
    Spawn,
    Resource,
    AsyncOp,
    PollOp,
    Enter,
    Exit,
    Close,
    Wake,
    WakerClone,
    WakerDrop,
    StateUpdate,
    Metadata,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Spawn => "spawn",
            .Resource => "resource",
            .AsyncOp => "async_op",
            .PollOp => "poll_op",
            .Enter => "enter",
            .Exit => "exit",
            .Close => "close",
            .Wake => "wake",
            .WakerClone => "waker_clone",
            .WakerDrop => "waker_drop",
            .StateUpdate => "state_update",
            .Metadata => "metadata",
        };
    }
}

pub struct RecordedEvent {
    kind: RecordEventKind = .Spawn,
    at_ns: u64 = 0,
    entity_id: u64 = 0,
    meta_id: u64 = 0,
    detail: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail.len > 0) { unsafe { alloc.free(_.detail); } _.detail = []; }
    }

    pub fn toJsonLine(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"kind\":\"{s}\",\"at_ns\":{d},\"id\":{d},\"meta_id\":{d},\"detail\":\"{s}\"}}\n",
            .{ _.kind.asStr(), _.at_ns, _.entity_id, _.meta_id, _.detail },
        );
    }
}

/// Buffered recorder capturing console instrumentation events in JSONL format.
pub struct Recorder {
    header: RecordHeader = RecordHeader{},
    path: ([]u8)? = null,
    buffer: std.ArrayList(u8) = std.ArrayList(u8).empty,
    event_count: u64 = 0,
    dropped_count: u64 = 0,
    max_buffer_bytes: usize = 4 * 1024 * 1024,

    pub static fn init(alloc: std.mem.Allocator, start_ts: Timestamp, path: ([]const u8)?): Recorder! {
        let rec = Recorder{
            header: RecordHeader.init(start_ts),
        };
        errdefer rec.deinit(alloc);
        if (p := path) {
            rec.path = unsafe { alloc.dupe(u8, p) }?;
        }
        const hdr_line = rec.header.toJsonLine(alloc)?;
        defer { unsafe { alloc.free(hdr_line); } }
        rec.buffer.appendSlice(alloc, hdr_line)?;
        return rec;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.path) { unsafe { alloc.free(p); } _.path = null; }
        _.buffer.deinit(alloc);
    }

    pub fn record(*_, alloc: std.mem.Allocator, kind: RecordEventKind, at_ns: u64, entity_id: u64, meta_id: u64, detail: []const u8): bool! {
        const line = std.fmt.allocPrint(
            alloc,
            "{{\"kind\":\"{s}\",\"at_ns\":{d},\"id\":{d},\"meta_id\":{d},\"detail\":\"{s}\"}}\n",
            .{ kind.asStr(), at_ns, entity_id, meta_id, detail },
        )?;
        defer { unsafe { alloc.free(line); } }

        if (_.buffer.items.len + line.len > _.max_buffer_bytes) {
            _.dropped_count += 1;
            return false;
        }
        _.buffer.appendSlice(alloc, line)?;
        _.event_count += 1;
        return true;
    }

    pub fn bytes(): []const u8 {
        return _.buffer.items;
    }

    pub fn eventCount(): u64 {
        return _.event_count;
    }

    pub fn droppedCount(): u64 {
        return _.dropped_count;
    }
}
