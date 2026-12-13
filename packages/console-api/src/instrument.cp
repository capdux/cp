// Instrument gRPC service and protobuf messages for console-api (rs.tokio.console.instrument).

const std = @import("std");
import { strEq } from "cap:ascii";
import { Timestamp, WireReader, writeI32Field, writeSubMsg } from "./wire.cp";
import { Id, RegisterMetadata } from "./common.cp";
import { TaskUpdate } from "./tasks.cp";
import { ResourceUpdate } from "./resources.cp";
import { AsyncOpUpdate } from "./async_ops.cp";

pub const INSTRUMENT_SERVICE_NAME: []const u8 = "rs.tokio.console.instrument.Instrument";
pub const PATH_WATCH_UPDATES: []const u8 = "/rs.tokio.console.instrument.Instrument/WatchUpdates";
pub const PATH_WATCH_TASK_DETAILS: []const u8 = "/rs.tokio.console.instrument.Instrument/WatchTaskDetails";
pub const PATH_WATCH_STATE: []const u8 = "/rs.tokio.console.instrument.Instrument/WatchState";
pub const PATH_PAUSE: []const u8 = "/rs.tokio.console.instrument.Instrument/Pause";
pub const PATH_RESUME: []const u8 = "/rs.tokio.console.instrument.Instrument/Resume";

pub enum Temporality: i32 {
    Live = 0,
    Paused = 1,

    pub fn asStrName(): []const u8 {
        return switch (_) { .Live => "LIVE", .Paused => "PAUSED" };
    }

    pub static fn fromStrName(value: []const u8): Temporality? {
        if (strEq(value, "LIVE")) return .Live;
        if (strEq(value, "PAUSED")) return .Paused;
        return null;
    }

    pub static fn fromI32(v: i32): Temporality? {
        return switch (v) { 0 => .Live, 1 => .Paused, else => null };
    }
}

pub struct InstrumentRequest {
    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void { * = buf; * = alloc; }
    pub static fn decode(data: []const u8): InstrumentRequest! { * = data; return InstrumentRequest{}; }
}

pub struct TaskDetailsRequest {
    id: Id? = null,

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (tid := _.id) writeSubMsg(buf, alloc, 1, tid)?;
    }

    pub static fn decode(data: []const u8): TaskDetailsRequest! {
        let out = TaskDetailsRequest{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            if (tag.field_number == 1) { out.id = Id.decode(reader.readBytes()?)?; } else { reader.skipField(tag.wire_type)?; }
        }
        return out;
    }
}

pub struct PauseRequest {
    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void { * = buf; * = alloc; }
    pub static fn decode(data: []const u8): PauseRequest! { * = data; return PauseRequest{}; }
}

pub struct ResumeRequest {
    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void { * = buf; * = alloc; }
    pub static fn decode(data: []const u8): ResumeRequest! { * = data; return ResumeRequest{}; }
}

pub struct StateRequest {
    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void { * = buf; * = alloc; }
    pub static fn decode(data: []const u8): StateRequest! { * = data; return StateRequest{}; }
}

pub struct State {
    temporality: i32 = 0,

    pub fn temporalityEnum(): Temporality { return Temporality.fromI32(_.temporality) orelse .Live; }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.temporality != 0) writeI32Field(buf, alloc, 1, _.temporality)?;
    }

    pub static fn decode(data: []const u8): State! {
        let out = State{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            if (tag.field_number == 1) { out.temporality = reader.readI32()?; } else { reader.skipField(tag.wire_type)?; }
        }
        return out;
    }
}

pub struct PauseResponse {
    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void { * = buf; * = alloc; }
    pub static fn decode(data: []const u8): PauseResponse! { * = data; return PauseResponse{}; }
}

pub struct ResumeResponse {
    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void { * = buf; * = alloc; }
    pub static fn decode(data: []const u8): ResumeResponse! { * = data; return ResumeResponse{}; }
}

pub struct Update {
    now: Timestamp? = null,
    task_update: TaskUpdate? = null,
    resource_update: ResourceUpdate? = null,
    async_op_update: AsyncOpUpdate? = null,
    new_metadata: RegisterMetadata? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (*tu := _.task_update) tu.deinit(alloc);
        if (*ru := _.resource_update) ru.deinit(alloc);
        if (*au := _.async_op_update) au.deinit(alloc);
        if (*nm := _.new_metadata) nm.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (ts := _.now) writeSubMsg(buf, alloc, 1, ts)?;
        if (tu := _.task_update) writeSubMsg(buf, alloc, 2, tu)?;
        if (ru := _.resource_update) writeSubMsg(buf, alloc, 3, ru)?;
        if (au := _.async_op_update) writeSubMsg(buf, alloc, 4, au)?;
        if (nm := _.new_metadata) writeSubMsg(buf, alloc, 5, nm)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): Update! {
        let out = Update{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.now = Timestamp.decode(reader.readBytes()?)?; },
                2 => { out.task_update = TaskUpdate.decode(alloc, reader.readBytes()?)?; },
                3 => { out.resource_update = ResourceUpdate.decode(alloc, reader.readBytes()?)?; },
                4 => { out.async_op_update = AsyncOpUpdate.decode(alloc, reader.readBytes()?)?; },
                5 => { out.new_metadata = RegisterMetadata.decode(alloc, reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub enum InstrumentMethod: u8 {
    WatchUpdates,
    WatchTaskDetails,
    WatchState,
    Pause,
    Resume,

    pub fn path(): []const u8 {
        return switch (_) {
            .WatchUpdates => PATH_WATCH_UPDATES,
            .WatchTaskDetails => PATH_WATCH_TASK_DETAILS,
            .WatchState => PATH_WATCH_STATE,
            .Pause => PATH_PAUSE,
            .Resume => PATH_RESUME,
        };
    }

    pub static fn fromPath(p: []const u8): InstrumentMethod? {
        if (strEq(p, PATH_WATCH_UPDATES)) return .WatchUpdates;
        if (strEq(p, PATH_WATCH_TASK_DETAILS)) return .WatchTaskDetails;
        if (strEq(p, PATH_WATCH_STATE)) return .WatchState;
        if (strEq(p, PATH_PAUSE)) return .Pause;
        if (strEq(p, PATH_RESUME)) return .Resume;
        return null;
    }
}

pub struct InstrumentClientConfig {
    origin: []const u8 = "http://127.0.0.1:6669",
    max_decoding_message_size: usize? = null,
    max_encoding_message_size: usize? = null,
    accept_gzip: bool = false,
    send_gzip: bool = false,

    pub static fn init(origin: []const u8): InstrumentClientConfig {
        return InstrumentClientConfig{ origin: origin };
    }

    pub fn withMaxDecodingSize(*_, limit: usize): *InstrumentClientConfig {
        _.max_decoding_message_size = limit;
        return _;
    }

    pub fn withMaxEncodingSize(*_, limit: usize): *InstrumentClientConfig {
        _.max_encoding_message_size = limit;
        return _;
    }
}

pub struct InstrumentServerConfig {
    service_name: []const u8 = INSTRUMENT_SERVICE_NAME,
    max_decoding_message_size: usize? = null,
    max_encoding_message_size: usize? = null,
    accept_gzip: bool = false,
    send_gzip: bool = false,

    pub static fn init(): InstrumentServerConfig {
        return InstrumentServerConfig{};
    }

    pub fn routePath(path: []const u8): InstrumentMethod? {
        return InstrumentMethod.fromPath(path);
    }
}
