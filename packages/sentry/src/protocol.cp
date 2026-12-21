// Sentry Protocol v7 data types and Envelope serialization.
// Covers Event, Level, Breadcrumb, User, Exception, Stacktrace, Frame,
// SessionUpdate, Transaction, Span, Attachment, LogEntry, MetricEntry, and Envelope.

const std = @import("std");
import { Uuid, simdFormatHex32 } from "cap:uuid";
import { eqIgnoreCase } from "cap:ascii";

pub fn nowUnixMs(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(.REALTIME, &ts);
    return (ts.sec as i64) * 1000 + @divTrunc(ts.nsec as i64, 1000000);
}

pub fn nowUnixSec(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(.REALTIME, &ts);
    return ts.sec as i64;
}

pub enum Level {
    Debug, Info, Warning, Error, Fatal,

    pub fn asStr(): []const u8 {
        if (_ == Level.Debug) return "debug";
        if (_ == Level.Info) return "info";
        if (_ == Level.Warning) return "warning";
        if (_ == Level.Error) return "error";
        return "fatal";
    }

    pub static fn fromStr(s: []const u8): Level? {
        if (eqIgnoreCase(s, "debug")) return Level.Debug;
        if (eqIgnoreCase(s, "info")) return Level.Info;
        if (eqIgnoreCase(s, "warning") || eqIgnoreCase(s, "warn")) return Level.Warning;
        if (eqIgnoreCase(s, "error")) return Level.Error;
        if (eqIgnoreCase(s, "fatal")) return Level.Fatal;
        return null;
    }
}

pub enum SessionStatus {
    Ok, Exited, Crashed, Abnormal,

    pub fn asStr(): []const u8 {
        if (_ == SessionStatus.Ok) return "ok";
        if (_ == SessionStatus.Exited) return "exited";
        if (_ == SessionStatus.Crashed) return "crashed";
        return "abnormal";
    }
}

pub enum SessionMode { Application, Request }

pub struct KeyValue { pub key: []const u8, pub value: []const u8 }

pub struct User {
    pub id: ([]const u8)?, pub email: ([]const u8)?, pub ip_address: ([]const u8)?,
    pub username: ([]const u8)?, pub segment: ([]const u8)?,

    pub static fn empty(): User {
        return User { id: null, email: null, ip_address: null, username: null, segment: null };
    }
}

pub struct Breadcrumb {
    pub timestamp: i64, pub ty: []const u8, pub category: ([]const u8)?,
    pub level: Level, pub message: ([]const u8)?,

    pub static fn defaultBreadcrumb(msg: []const u8): Breadcrumb {
        return Breadcrumb { timestamp: nowUnixSec(), ty: "default", category: null, level: Level.Info, message: msg };
    }
}

pub struct Frame {
    pub function: ([]const u8)?, pub filename: ([]const u8)?, pub abs_path: ([]const u8)?,
    pub module: ([]const u8)?, pub lineno: u64?, pub colno: u64?,
    pub in_app: bool?, pub package_name: ([]const u8)?,

    pub static fn new(function_name: []const u8, filename: []const u8, lineno: u64): Frame {
        return Frame {
            function: function_name, filename: filename, abs_path: null, module: null,
            lineno: lineno, colno: null, in_app: true, package_name: null,
        };
    }
}

pub struct Stacktrace {
    pub alloc: std.mem.Allocator,
    pub frames: std.ArrayList(Frame),

    pub static fn init(alloc: std.mem.Allocator): Stacktrace {
        return Stacktrace { alloc: alloc, frames: std.ArrayList(Frame).empty };
    }
    pub fn deinit(*_) { _.frames.deinit(_.alloc); }
    pub fn addFrame(*_, frame: Frame): !void { try _.frames.append(_.alloc, frame); }
}

pub struct ExceptionValue {
    pub ty: []const u8, pub value: ([]const u8)?, pub module: ([]const u8)?,
    pub mechanism_type: []const u8, pub handled: bool, pub frames: ([]const Frame)?,

    pub static fn new(ty: []const u8, value: []const u8): ExceptionValue {
        return ExceptionValue { ty: ty, value: value, module: null, mechanism_type: "generic", handled: true, frames: null };
    }
}

/// Generate a 32-character lowercase hex Sentry event/trace ID using `cap:uuid` v4.
pub fn newEventId(): [32]u8 {
    const u = Uuid.v4();
    let out: [32]u8 = undefined;
    simdFormatHex32(&u.bytes, &out, false);
    return out;
}

/// Generate a 16-character lowercase hex Sentry span ID.
pub fn newSpanId(): [16]u8 {
    const full = newEventId();
    let out: [16]u8 = undefined;
    @memcpy(out[0..16], full[0..16]);
    return out;
}

/// Append a JSON-escaped string (with surrounding quotes) to `out`.
pub fn appendJsonString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(alloc, '"');
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { try out.appendSlice(alloc, "\\\""); }
        else if (c == '\\') { try out.appendSlice(alloc, "\\\\"); }
        else if (c == '\n') { try out.appendSlice(alloc, "\\n"); }
        else if (c == '\r') { try out.appendSlice(alloc, "\\r"); }
        else if (c == '\t') { try out.appendSlice(alloc, "\\t"); }
        else if (c < 0x20) {
            let hex: [6]u8 = undefined;
            try out.appendSlice(alloc, std.fmt.bufPrint(&hex, "\\u{x:0>4}", .{c}) catch "\\u0000");
        } else { try out.append(alloc, c); }
        i += 1;
    }
    try out.append(alloc, '"');
}

fn appendOptField(alloc: std.mem.Allocator, out: *std.ArrayList(u8), key: []const u8, val: ([]const u8)?): !void {
    if (v := val) {
        try out.appendSlice(alloc, ",\"");
        try out.appendSlice(alloc, key);
        try out.appendSlice(alloc, "\":");
        try appendJsonString(alloc, out, v);
    }
}

fn appendKvMap(alloc: std.mem.Allocator, out: *std.ArrayList(u8), name: []const u8, items: []const KeyValue): !void {
    if (items.len == 0) return;
    try out.appendSlice(alloc, ",\"");
    try out.appendSlice(alloc, name);
    try out.appendSlice(alloc, "\":{");
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) try out.append(alloc, ',');
        try appendJsonString(alloc, out, items[i].key);
        try out.append(alloc, ':');
        try appendJsonString(alloc, out, items[i].value);
        i += 1;
    }
    try out.append(alloc, '}');
}

pub struct SentryEvent {
    pub alloc: std.mem.Allocator,
    pub event_id: [32]u8, pub level: Level, pub timestamp: i64,
    pub message: ([]const u8)?, pub logger: ([]const u8)?, pub platform: []const u8,
    pub release: ([]const u8)?, pub dist: ([]const u8)?, pub environment: ([]const u8)?,
    pub server_name: ([]const u8)?, pub transaction: ([]const u8)?, pub user: User?,
    pub tags: std.ArrayList(KeyValue), pub extra: std.ArrayList(KeyValue),
    pub breadcrumbs: std.ArrayList(Breadcrumb), pub exceptions: std.ArrayList(ExceptionValue),
    pub fingerprint: std.ArrayList([]const u8),

    pub static fn new(alloc: std.mem.Allocator): SentryEvent {
        return SentryEvent {
            alloc: alloc, event_id: newEventId(), level: Level.Error, timestamp: nowUnixSec(),
            message: null, logger: null, platform: "other", release: null, dist: null,
            environment: null, server_name: null, transaction: null, user: null,
            tags: std.ArrayList(KeyValue).empty, extra: std.ArrayList(KeyValue).empty,
            breadcrumbs: std.ArrayList(Breadcrumb).empty, exceptions: std.ArrayList(ExceptionValue).empty,
            fingerprint: std.ArrayList([]const u8).empty,
        };
    }

    pub static fn fromMessage(alloc: std.mem.Allocator, msg: []const u8, level: Level): SentryEvent {
        let ev = SentryEvent.new(alloc);
        ev.message = msg;
        ev.level = level;
        return ev;
    }

    pub fn deinit(*_) {
        _.tags.deinit(_.alloc);
        _.extra.deinit(_.alloc);
        _.breadcrumbs.deinit(_.alloc);
        _.exceptions.deinit(_.alloc);
        _.fingerprint.deinit(_.alloc);
    }

    pub fn addTag(*_, key: []const u8, value: []const u8): !void { try _.tags.append(_.alloc, KeyValue { key: key, value: value }); }
    pub fn addExtra(*_, key: []const u8, value: []const u8): !void { try _.extra.append(_.alloc, KeyValue { key: key, value: value }); }
    pub fn addBreadcrumb(*_, crumb: Breadcrumb): !void { try _.breadcrumbs.append(_.alloc, crumb); }
    pub fn addException(*_, exc: ExceptionValue): !void { try _.exceptions.append(_.alloc, exc); }
    pub fn eventIdStr(): []const u8 { return _.event_id[0..32]; }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"event_id\":");
        try appendJsonString(alloc, &out, _.event_id[0..32]);
        try out.appendSlice(alloc, ",\"level\":");
        try appendJsonString(alloc, &out, _.level.asStr());
        try out.appendSlice(alloc, ",\"platform\":");
        try appendJsonString(alloc, &out, _.platform);
        let ts_buf: [32]u8 = undefined;
        try out.appendSlice(alloc, ",\"timestamp\":");
        try out.appendSlice(alloc, std.fmt.bufPrint(&ts_buf, "{d}", .{_.timestamp}) catch "0");

        try appendOptField(alloc, &out, "message", _.message);
        try appendOptField(alloc, &out, "logger", _.logger);
        try appendOptField(alloc, &out, "release", _.release);
        try appendOptField(alloc, &out, "dist", _.dist);
        try appendOptField(alloc, &out, "environment", _.environment);
        try appendOptField(alloc, &out, "server_name", _.server_name);
        try appendOptField(alloc, &out, "transaction", _.transaction);

        if (u := _.user) {
            try out.appendSlice(alloc, ",\"user\":{");
            let first = true;
            if (v := u.id) { try out.appendSlice(alloc, "\"id\":"); try appendJsonString(alloc, &out, v); first = false; }
            if (v := u.email) { if (!first) try out.append(alloc, ','); try out.appendSlice(alloc, "\"email\":"); try appendJsonString(alloc, &out, v); first = false; }
            if (v := u.username) { if (!first) try out.append(alloc, ','); try out.appendSlice(alloc, "\"username\":"); try appendJsonString(alloc, &out, v); first = false; }
            if (v := u.ip_address) { if (!first) try out.append(alloc, ','); try out.appendSlice(alloc, "\"ip_address\":"); try appendJsonString(alloc, &out, v); }
            try out.append(alloc, '}');
        }

        try appendKvMap(alloc, &out, "tags", _.tags.items);
        try appendKvMap(alloc, &out, "extra", _.extra.items);

        if (_.breadcrumbs.items.len > 0) {
            try out.appendSlice(alloc, ",\"breadcrumbs\":{\"values\":[");
            let i: usize = 0;
            while (i < _.breadcrumbs.items.len) {
                if (i > 0) try out.append(alloc, ',');
                const b = _.breadcrumbs.items[i];
                try out.appendSlice(alloc, "{\"type\":");
                try appendJsonString(alloc, &out, b.ty);
                try out.appendSlice(alloc, ",\"level\":");
                try appendJsonString(alloc, &out, b.level.asStr());
                try appendOptField(alloc, &out, "category", b.category);
                try appendOptField(alloc, &out, "message", b.message);
                try out.append(alloc, '}');
                i += 1;
            }
            try out.appendSlice(alloc, "]}");
        }

        if (_.exceptions.items.len > 0) {
            try out.appendSlice(alloc, ",\"exception\":{\"values\":[");
            let i: usize = 0;
            while (i < _.exceptions.items.len) {
                if (i > 0) try out.append(alloc, ',');
                const ex = _.exceptions.items[i];
                try out.appendSlice(alloc, "{\"type\":");
                try appendJsonString(alloc, &out, ex.ty);
                try appendOptField(alloc, &out, "value", ex.value);
                try out.appendSlice(alloc, ",\"mechanism\":{\"type\":");
                try appendJsonString(alloc, &out, ex.mechanism_type);
                try out.appendSlice(alloc, ",\"handled\":");
                try out.appendSlice(alloc, if (ex.handled) "true" else "false");
                try out.append(alloc, '}');
                if (frames := ex.frames) {
                    try out.appendSlice(alloc, ",\"stacktrace\":{\"frames\":[");
                    let fi: usize = 0;
                    while (fi < frames.len) {
                        if (fi > 0) try out.append(alloc, ',');
                        const fr = frames[fi];
                        try out.appendSlice(alloc, "{\"in_app\":");
                        try out.appendSlice(alloc, if (fr.in_app orelse false) "true" else "false");
                        try appendOptField(alloc, &out, "function", fr.function);
                        try appendOptField(alloc, &out, "filename", fr.filename);
                        if (ln := fr.lineno) {
                            let lbuf: [24]u8 = undefined;
                            try out.appendSlice(alloc, ",\"lineno\":");
                            try out.appendSlice(alloc, std.fmt.bufPrint(&lbuf, "{d}", .{ln}) catch "0");
                        }
                        try out.append(alloc, '}');
                        fi += 1;
                    }
                    try out.appendSlice(alloc, "]}");
                }
                try out.append(alloc, '}');
                i += 1;
            }
            try out.appendSlice(alloc, "]}");
        }

        try out.append(alloc, '}');
        return try out.toOwnedSlice(alloc);
    }
}

pub struct SessionUpdate {
    pub sid: [32]u8, pub distinct_id: ([]const u8)?, pub init_flag: bool,
    pub started: i64, pub timestamp: i64, pub status: SessionStatus,
    pub errors: u64, pub duration: f64?, pub release: ([]const u8)?, pub environment: ([]const u8)?,

    pub static fn start(release: ([]const u8)?, environment: ([]const u8)?): SessionUpdate {
        const now = nowUnixSec();
        return SessionUpdate {
            sid: newEventId(), distinct_id: null, init_flag: true, started: now, timestamp: now,
            status: SessionStatus.Ok, errors: 0, duration: null, release: release, environment: environment,
        };
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"sid\":");
        try appendJsonString(alloc, &out, _.sid[0..32]);
        try out.appendSlice(alloc, ",\"init\":");
        try out.appendSlice(alloc, if (_.init_flag) "true" else "false");
        try out.appendSlice(alloc, ",\"status\":");
        try appendJsonString(alloc, &out, _.status.asStr());
        let nbuf: [32]u8 = undefined;
        try out.appendSlice(alloc, ",\"errors\":");
        try out.appendSlice(alloc, std.fmt.bufPrint(&nbuf, "{d}", .{_.errors}) catch "0");
        if (rel := _.release) {
            try out.appendSlice(alloc, ",\"attrs\":{\"release\":");
            try appendJsonString(alloc, &out, rel);
            try appendOptField(alloc, &out, "environment", _.environment);
            try out.append(alloc, '}');
        }
        try out.append(alloc, '}');
        return try out.toOwnedSlice(alloc);
    }
}

pub struct Span {
    pub span_id: [16]u8, pub trace_id: [32]u8, pub parent_span_id: ([16]u8)?,
    pub op: ([]const u8)?, pub description: ([]const u8)?, pub status: ([]const u8)?,
    pub start_timestamp: i64, pub timestamp: i64?,

    pub static fn new(trace_id: [32]u8, op: []const u8, description: []const u8): Span {
        return Span {
            span_id: newSpanId(), trace_id: trace_id, parent_span_id: null,
            op: op, description: description, status: "ok", start_timestamp: nowUnixSec(), timestamp: null,
        };
    }
}

pub struct Transaction {
    pub alloc: std.mem.Allocator, pub event_id: [32]u8, pub name: []const u8,
    pub trace_id: [32]u8, pub span_id: [16]u8, pub start_timestamp: i64, pub timestamp: i64,
    pub spans: std.ArrayList(Span), pub release: ([]const u8)?, pub environment: ([]const u8)?,

    pub static fn new(alloc: std.mem.Allocator, name: []const u8): Transaction {
        const now = nowUnixSec();
        return Transaction {
            alloc: alloc, event_id: newEventId(), name: name, trace_id: newEventId(),
            span_id: newSpanId(), start_timestamp: now, timestamp: now,
            spans: std.ArrayList(Span).empty, release: null, environment: null,
        };
    }
    pub fn deinit(*_) { _.spans.deinit(_.alloc); }
    pub fn addSpan(*_, span: Span): !void { try _.spans.append(_.alloc, span); }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"event_id\":");
        try appendJsonString(alloc, &out, _.event_id[0..32]);
        try out.appendSlice(alloc, ",\"type\":\"transaction\",\"transaction\":");
        try appendJsonString(alloc, &out, _.name);
        try out.appendSlice(alloc, ",\"contexts\":{\"trace\":{\"trace_id\":");
        try appendJsonString(alloc, &out, _.trace_id[0..32]);
        try out.appendSlice(alloc, ",\"span_id\":");
        try appendJsonString(alloc, &out, _.span_id[0..16]);
        try out.appendSlice(alloc, "}}");
        if (_.spans.items.len > 0) {
            try out.appendSlice(alloc, ",\"spans\":[");
            let i: usize = 0;
            while (i < _.spans.items.len) {
                if (i > 0) try out.append(alloc, ',');
                const sp = _.spans.items[i];
                try out.appendSlice(alloc, "{\"span_id\":");
                try appendJsonString(alloc, &out, sp.span_id[0..16]);
                try out.appendSlice(alloc, ",\"trace_id\":");
                try appendJsonString(alloc, &out, sp.trace_id[0..32]);
                try appendOptField(alloc, &out, "op", sp.op);
                try appendOptField(alloc, &out, "description", sp.description);
                try out.append(alloc, '}');
                i += 1;
            }
            try out.append(alloc, ']');
        }
        try out.append(alloc, '}');
        return try out.toOwnedSlice(alloc);
    }
}

pub struct Attachment { pub filename: []const u8, pub content_type: []const u8, pub buffer: []const u8 }
pub struct LogEntry { pub timestamp: i64, pub level: Level, pub body: []const u8, pub trace_id: ([32]u8)? }
pub struct MetricEntry { pub name: []const u8, pub unit: []const u8, pub value: f64, pub metric_type: []const u8 }

pub enum EnvelopeItemKind {
    Event, Session, Transaction, Attachment, Logs, Metrics, ClientReport,

    pub fn headerType(): []const u8 {
        if (_ == EnvelopeItemKind.Event) return "event";
        if (_ == EnvelopeItemKind.Session) return "session";
        if (_ == EnvelopeItemKind.Transaction) return "transaction";
        if (_ == EnvelopeItemKind.Attachment) return "attachment";
        if (_ == EnvelopeItemKind.Logs) return "log";
        if (_ == EnvelopeItemKind.Metrics) return "trace_metric";
        return "client_report";
    }
}

pub struct EnvelopeItem {
    pub kind: EnvelopeItemKind, pub payload: []u8,
    pub filename: ([]const u8)?, pub content_type: ([]const u8)?, pub item_count: usize,

    pub fn clone(alloc: std.mem.Allocator): !EnvelopeItem {
        return EnvelopeItem {
            kind: _.kind, payload: try unsafe { alloc.dupe(u8, _.payload) },
            filename: _.filename, content_type: _.content_type, item_count: _.item_count,
        };
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.payload.len > 0) unsafe { alloc.free(_.payload); }
        _.payload = &.{};
    }
}

pub struct EnvelopeHeader {
    pub event_id: ([32]u8)?, pub dsn: ([]const u8)?, pub sent_at: i64?,
    pub sdk_name: []const u8, pub sdk_version: []const u8,

    pub static fn defaultHeader(): EnvelopeHeader {
        return EnvelopeHeader { event_id: null, dsn: null, sent_at: null, sdk_name: "sentry.cp", sdk_version: "0.49.6" };
    }
}

pub struct Envelope {
    pub alloc: std.mem.Allocator,
    pub header: EnvelopeHeader,
    pub items: std.ArrayList(EnvelopeItem),

    pub static fn new(alloc: std.mem.Allocator): Envelope {
        return Envelope { alloc: alloc, header: EnvelopeHeader.defaultHeader(), items: std.ArrayList(EnvelopeItem).empty };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) { _.items.items[i].deinit(_.alloc); i += 1; }
        _.items.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Envelope {
        let copy = Envelope.new(alloc);
        errdefer copy.deinit();
        copy.header = _.header;
        let i: usize = 0;
        while (i < _.items.items.len) { try copy.items.append(alloc, try _.items.items[i].clone(alloc)); i += 1; }
        return copy;
    }

    pub fn itemCount(): usize { return _.items.items.len; }
    pub fn isEmpty(): bool { return _.items.items.len == 0; }
    pub fn addItem(*_, item: EnvelopeItem): !void { try _.items.append(_.alloc, item); }

    pub fn addEvent(*_, event: *const SentryEvent): !void {
        const json = try event.toJson(_.alloc);
        errdefer { unsafe { _.alloc.free(json); } }
        if (_.header.event_id == null) _.header.event_id = event.event_id;
        try _.items.append(_.alloc, EnvelopeItem { kind: EnvelopeItemKind.Event, payload: json, filename: null, content_type: "application/json", item_count: 1 });
    }

    pub fn addSession(*_, session: *const SessionUpdate): !void {
        const json = try session.toJson(_.alloc);
        errdefer { unsafe { _.alloc.free(json); } }
        try _.items.append(_.alloc, EnvelopeItem { kind: EnvelopeItemKind.Session, payload: json, filename: null, content_type: "application/json", item_count: 1 });
    }

    pub fn addTransaction(*_, tx: *const Transaction): !void {
        const json = try tx.toJson(_.alloc);
        errdefer { unsafe { _.alloc.free(json); } }
        if (_.header.event_id == null) _.header.event_id = tx.event_id;
        try _.items.append(_.alloc, EnvelopeItem { kind: EnvelopeItemKind.Transaction, payload: json, filename: null, content_type: "application/json", item_count: 1 });
    }

    pub fn addAttachment(*_, att: Attachment): !void {
        const copy = try unsafe { _.alloc.dupe(u8, att.buffer) };
        errdefer { unsafe { _.alloc.free(copy); } }
        try _.items.append(_.alloc, EnvelopeItem { kind: EnvelopeItemKind.Attachment, payload: copy, filename: att.filename, content_type: att.content_type, item_count: 1 });
    }

    pub fn addRawItem(*_, kind: EnvelopeItemKind, payload: []const u8, count: usize): !void {
        const copy = try unsafe { _.alloc.dupe(u8, payload) };
        errdefer { unsafe { _.alloc.free(copy); } }
        try _.items.append(_.alloc, EnvelopeItem { kind: kind, payload: copy, filename: null, content_type: "application/json", item_count: if (count == 0) 1 else count });
    }

    pub fn serialize(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '{');
        let hfirst = true;
        if (eid := _.header.event_id) { try out.appendSlice(alloc, "\"event_id\":"); try appendJsonString(alloc, &out, eid[0..32]); hfirst = false; }
        if (d := _.header.dsn) { if (!hfirst) try out.append(alloc, ','); try out.appendSlice(alloc, "\"dsn\":"); try appendJsonString(alloc, &out, d); hfirst = false; }
        if (!hfirst) try out.append(alloc, ',');
        try out.appendSlice(alloc, "\"sdk\":{\"name\":");
        try appendJsonString(alloc, &out, _.header.sdk_name);
        try out.appendSlice(alloc, ",\"version\":");
        try appendJsonString(alloc, &out, _.header.sdk_version);
        try out.appendSlice(alloc, "}}\n");

        let i: usize = 0;
        while (i < _.items.items.len) {
            const item = _.items.items[i];
            try out.appendSlice(alloc, "{\"type\":");
            try appendJsonString(alloc, &out, item.kind.headerType());
            let lbuf: [32]u8 = undefined;
            try out.appendSlice(alloc, ",\"length\":");
            try out.appendSlice(alloc, std.fmt.bufPrint(&lbuf, "{d}", .{item.payload.len}) catch "0");
            try appendOptField(alloc, &out, "filename", item.filename);
            try appendOptField(alloc, &out, "content_type", item.content_type);
            try out.appendSlice(alloc, "}\n");
            try out.appendSlice(alloc, item.payload);
            try out.append(alloc, '\n');
            i += 1;
        }
        return try out.toOwnedSlice(alloc);
    }
}
