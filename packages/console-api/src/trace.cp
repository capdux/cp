// Trace gRPC service and protobuf messages for console-api (rs.tokio.console.trace).

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    Timestamp, WireReader,
    writeBytesField, writeStringField, writeU64Field, writeSubMsg, dupeStr,
} from "./wire.cp";
import { SpanId, Span, RegisterMetadata } from "./common.cp";

pub const TRACE_SERVICE_NAME: []const u8 = "rs.tokio.console.trace.Trace";
pub const PATH_WATCH_TRACE: []const u8 = "/rs.tokio.console.trace.Trace/Watch";

pub struct WatchRequest {
    filter: []const u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.filter.len > 0) { unsafe { alloc.free(_.filter); } _.filter = ""; }
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.filter.len > 0) writeStringField(buf, alloc, 1, _.filter)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): WatchRequest! {
        let out = WatchRequest{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            if (tag.field_number == 1) {
                if (out.filter.len > 0) unsafe { alloc.free(out.filter); }
                out.filter = dupeStr(alloc, reader.readBytes()?)?;
            } else {
                reader.skipField(tag.wire_type)?;
            }
        }
        return out;
    }
}

pub struct ThreadNameEntry {
    thread_id: u64 = 0,
    name: []const u8 = "",
}

pub struct RegisterThreads {
    names: std.ArrayList(ThreadNameEntry) = std.ArrayList(ThreadNameEntry).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (entry of _.names.items) {
            if (entry.name.len > 0) unsafe { alloc.free(entry.name); }
        }
        _.names.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        for (entry of _.names.items) {
            let map_entry: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer map_entry.deinit(alloc);
            writeU64Field(&map_entry, alloc, 1, entry.thread_id)?;
            writeStringField(&map_entry, alloc, 2, entry.name)?;
            writeBytesField(buf, alloc, 1, map_entry.items)?;
        }
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): RegisterThreads! {
        let out = RegisterThreads{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            if (tag.field_number == 1) {
                let er = WireReader.init(reader.readBytes()?);
                let entry = ThreadNameEntry{};
                while (!er.isEof()) {
                    const etag = er.readTag()?;
                    if (etag.field_number == 1) {
                        entry.thread_id = er.readVarint()?;
                    } else if (etag.field_number == 2) {
                        if (entry.name.len > 0) unsafe { alloc.free(entry.name); }
                        entry.name = dupeStr(alloc, er.readBytes()?)?;
                    } else {
                        er.skipField(etag.wire_type)?;
                    }
                }
                out.names.append(alloc, entry)?;
            } else {
                reader.skipField(tag.wire_type)?;
            }
        }
        return out;
    }
}

pub struct Enter {
    span_id: SpanId? = null,
    thread_id: u64 = 0,
    at: Timestamp? = null,

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (sid := _.span_id) writeSubMsg(buf, alloc, 1, sid)?;
        if (_.thread_id != 0) writeU64Field(buf, alloc, 2, _.thread_id)?;
        if (ts := _.at) writeSubMsg(buf, alloc, 3, ts)?;
    }

    pub static fn decode(data: []const u8): Enter! {
        let out = Enter{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.span_id = SpanId.decode(reader.readBytes()?)?; },
                2 => { out.thread_id = reader.readVarint()?; },
                3 => { out.at = Timestamp.decode(reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct Exit {
    span_id: SpanId? = null,
    thread_id: u64 = 0,
    at: Timestamp? = null,

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (sid := _.span_id) writeSubMsg(buf, alloc, 1, sid)?;
        if (_.thread_id != 0) writeU64Field(buf, alloc, 2, _.thread_id)?;
        if (ts := _.at) writeSubMsg(buf, alloc, 3, ts)?;
    }

    pub static fn decode(data: []const u8): Exit! {
        let out = Exit{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.span_id = SpanId.decode(reader.readBytes()?)?; },
                2 => { out.thread_id = reader.readVarint()?; },
                3 => { out.at = Timestamp.decode(reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct Close {
    span_id: SpanId? = null,
    at: Timestamp? = null,

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (sid := _.span_id) writeSubMsg(buf, alloc, 1, sid)?;
        if (ts := _.at) writeSubMsg(buf, alloc, 2, ts)?;
    }

    pub static fn decode(data: []const u8): Close! {
        let out = Close{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.span_id = SpanId.decode(reader.readBytes()?)?; },
                2 => { out.at = Timestamp.decode(reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub enum TraceEventTag: u8 {
    None = 0,
    RegisterThread = 1,
    RegisterMetadata = 2,
    NewSpan = 3,
    EnterSpan = 4,
    ExitSpan = 5,
    CloseSpan = 6,
}

pub struct TraceEvent {
    tag: TraceEventTag = .None,
    register_thread: RegisterThreads = RegisterThreads{},
    register_metadata: RegisterMetadata = RegisterMetadata{},
    new_span: Span = Span{},
    enter_span: Enter = Enter{},
    exit_span: Exit = Exit{},
    close_span: Close = Close{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.tag) {
            .RegisterThread => _.register_thread.deinit(alloc),
            .RegisterMetadata => _.register_metadata.deinit(alloc),
            .NewSpan => _.new_span.deinit(alloc),
            else => {},
        }
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        switch (_.tag) {
            .None => { return; },
            .RegisterThread => writeSubMsg(buf, alloc, 1, _.register_thread)?,
            .RegisterMetadata => writeSubMsg(buf, alloc, 2, _.register_metadata)?,
            .NewSpan => writeSubMsg(buf, alloc, 3, _.new_span)?,
            .EnterSpan => writeSubMsg(buf, alloc, 4, _.enter_span)?,
            .ExitSpan => writeSubMsg(buf, alloc, 5, _.exit_span)?,
            .CloseSpan => writeSubMsg(buf, alloc, 6, _.close_span)?,
        }
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): TraceEvent! {
        let out = TraceEvent{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.tag = .RegisterThread; out.register_thread = RegisterThreads.decode(alloc, reader.readBytes()?)?; },
                2 => { out.tag = .RegisterMetadata; out.register_metadata = RegisterMetadata.decode(alloc, reader.readBytes()?)?; },
                3 => { out.tag = .NewSpan; out.new_span = Span.decode(alloc, reader.readBytes()?)?; },
                4 => { out.tag = .EnterSpan; out.enter_span = Enter.decode(reader.readBytes()?)?; },
                5 => { out.tag = .ExitSpan; out.exit_span = Exit.decode(reader.readBytes()?)?; },
                6 => { out.tag = .CloseSpan; out.close_span = Close.decode(reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct TraceClientConfig {
    origin: []const u8 = "http://127.0.0.1:6669",
    max_decoding_message_size: usize? = null,
    max_encoding_message_size: usize? = null,

    pub static fn init(origin: []const u8): TraceClientConfig {
        return TraceClientConfig{ origin: origin };
    }
}

pub struct TraceServerConfig {
    service_name: []const u8 = TRACE_SERVICE_NAME,
    max_decoding_message_size: usize? = null,
    max_encoding_message_size: usize? = null,

    pub static fn init(): TraceServerConfig {
        return TraceServerConfig{};
    }

    pub fn isWatchPath(path: []const u8): bool {
        return strEq(path, PATH_WATCH_TRACE);
    }
}
