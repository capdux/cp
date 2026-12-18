// DogStatsD Events (`_e{...}`) and Service Checks (`_sc|...`) wire formatters.
// Complements core StatsD metrics for Datadog / DogStatsD-compatible collectors.

const std = @import("std");
import { CadenceError } from "./types.cp";
import { TagEntry } from "./builder.cp";
import { MetricSink } from "./sinks_core.cp";

/// Alert severity level for a DogStatsD Event.
pub enum AlertType {
    Error,
    Warning,
    Info,
    Success,

    pub fn wireStr(): []const u8 {
        return switch (_) {
            .Error => "error",
            .Warning => "warning",
            .Info => "info",
            .Success => "success",
        };
    }
}

/// Priority level for a DogStatsD Event.
pub enum EventPriority {
    Normal,
    Low,

    pub fn wireStr(): []const u8 {
        return switch (_) {
            .Normal => "normal",
            .Low => "low",
        };
    }
}

/// Status code for a DogStatsD Service Check.
pub enum ServiceCheckStatus {
    Ok,
    Warning,
    Critical,
    Unknown,

    pub fn wireCode(): u8 {
        return switch (_) {
            .Ok => 0,
            .Warning => 1,
            .Critical => 2,
            .Unknown => 3,
        };
    }
}

/// Builder and wire formatter for DogStatsD Event datagrams:
/// `_e{<title.len>,<text.len>}:<title>|<text>[|d:<ts>][|h:<host>][|k:<agg>][|p:<prio>][|s:<src>][|t:<alert>][|#<tags>]`
pub struct EventFormatter {
    allocator: std.mem.Allocator,
    title: []const u8,
    text: []const u8,
    timestamp: u64?,
    hostname: ([]const u8)?,
    aggregation_key: ([]const u8)?,
    priority: EventPriority?,
    source_type: ([]const u8)?,
    alert_type: AlertType?,
    tags: std.ArrayList(TagEntry),

    pub static fn init(alloc: std.mem.Allocator, title: []const u8, text: []const u8): EventFormatter {
        return EventFormatter{
            .allocator = alloc,
            .title = title,
            .text = text,
            .timestamp = null,
            .hostname = null,
            .aggregation_key = null,
            .priority = null,
            .source_type = null,
            .alert_type = null,
            .tags = .empty,
        };
    }

    pub fn withTimestamp(*_, ts: u64): *EventFormatter {
        _.timestamp = ts;
        return _;
    }

    pub fn withHostname(*_, host: []const u8): *EventFormatter {
        _.hostname = host;
        return _;
    }

    pub fn withAggregationKey(*_, agg_key: []const u8): *EventFormatter {
        _.aggregation_key = agg_key;
        return _;
    }

    pub fn withPriority(*_, prio: EventPriority): *EventFormatter {
        _.priority = prio;
        return _;
    }

    pub fn withSourceType(*_, src: []const u8): *EventFormatter {
        _.source_type = src;
        return _;
    }

    pub fn withAlertType(*_, alert: AlertType): *EventFormatter {
        _.alert_type = alert;
        return _;
    }

    pub fn withTag(*_, key: []const u8, value: []const u8): !*EventFormatter {
        try _.tags.append(_.allocator, TagEntry{ .key = key, .value = value });
        return _;
    }

    pub fn withTagValue(*_, value: []const u8): !*EventFormatter {
        try _.tags.append(_.allocator, TagEntry{ .key = null, .value = value });
        return _;
    }

    /// Formats the DogStatsD event datagram into an owned byte slice.
    pub fn format(): ![]u8 {
        if (_.title.len == 0) return CadenceError.InvalidInput;
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(_.allocator);

        let hdr_buf: [64]u8 = undefined;
        const hdr = std.fmt.bufPrint(&hdr_buf, "_e{{{d},{d}}}:", .{ _.title.len, _.text.len }) catch return CadenceError.EncodingError;
        try out.appendSlice(_.allocator, hdr);
        try out.appendSlice(_.allocator, _.title);
        try out.append(_.allocator, '|');
        try out.appendSlice(_.allocator, _.text);

        if (ts := _.timestamp) {
            let ts_buf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&ts_buf, "|d:{d}", .{ts}) catch return CadenceError.EncodingError;
            try out.appendSlice(_.allocator, s);
        }
        if (h := _.hostname) {
            try out.appendSlice(_.allocator, "|h:");
            try out.appendSlice(_.allocator, h);
        }
        if (k := _.aggregation_key) {
            try out.appendSlice(_.allocator, "|k:");
            try out.appendSlice(_.allocator, k);
        }
        if (p := _.priority) {
            try out.appendSlice(_.allocator, "|p:");
            try out.appendSlice(_.allocator, p.wireStr());
        }
        if (s := _.source_type) {
            try out.appendSlice(_.allocator, "|s:");
            try out.appendSlice(_.allocator, s);
        }
        if (a := _.alert_type) {
            try out.appendSlice(_.allocator, "|t:");
            try out.appendSlice(_.allocator, a.wireStr());
        }
        if (_.tags.items.len > 0) {
            try out.appendSlice(_.allocator, "|#");
            for (i of 0.._.tags.items.len) {
                if (i > 0) try out.append(_.allocator, ',');
                const entry = _.tags.items[i];
                if (ek := entry.key) {
                    try out.appendSlice(_.allocator, ek);
                    try out.append(_.allocator, ':');
                }
                try out.appendSlice(_.allocator, entry.value);
            }
        }
        return out.toOwnedSlice(_.allocator);
    }

    /// Formats and emits the event directly to `sink`.
    pub fn emitTo(sink: MetricSink): CadenceError!usize {
        const wire = _.format() catch return CadenceError.EncodingError;
        defer _.allocator.free(wire);
        return sink.emit(wire);
    }

    pub fn deinit(*_) {
        _.tags.deinit(_.allocator);
    }
}

/// Builder and wire formatter for DogStatsD Service Check datagrams:
/// `_sc|<name>|<status>[|d:<ts>][|h:<host>][|#<tags>][|m:<message>]`
pub struct ServiceCheckFormatter {
    allocator: std.mem.Allocator,
    name: []const u8,
    status: ServiceCheckStatus,
    timestamp: u64?,
    hostname: ([]const u8)?,
    note: ([]const u8)?,
    tags: std.ArrayList(TagEntry),

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, status: ServiceCheckStatus): ServiceCheckFormatter {
        return ServiceCheckFormatter{
            .allocator = alloc,
            .name = name,
            .status = status,
            .timestamp = null,
            .hostname = null,
            .note = null,
            .tags = .empty,
        };
    }

    pub fn withTimestamp(*_, ts: u64): *ServiceCheckFormatter {
        _.timestamp = ts;
        return _;
    }

    pub fn withHostname(*_, host: []const u8): *ServiceCheckFormatter {
        _.hostname = host;
        return _;
    }

    pub fn withMessage(*_, msg: []const u8): *ServiceCheckFormatter {
        _.note = msg;
        return _;
    }

    pub fn withTag(*_, key: []const u8, value: []const u8): !*ServiceCheckFormatter {
        try _.tags.append(_.allocator, TagEntry{ .key = key, .value = value });
        return _;
    }

    pub fn format(): ![]u8 {
        if (_.name.len == 0) return CadenceError.InvalidInput;
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(_.allocator);

        try out.appendSlice(_.allocator, "_sc|");
        try out.appendSlice(_.allocator, _.name);
        let code_buf: [8]u8 = undefined;
        const code_s = std.fmt.bufPrint(&code_buf, "|{d}", .{_.status.wireCode()}) catch return CadenceError.EncodingError;
        try out.appendSlice(_.allocator, code_s);

        if (ts := _.timestamp) {
            let ts_buf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&ts_buf, "|d:{d}", .{ts}) catch return CadenceError.EncodingError;
            try out.appendSlice(_.allocator, s);
        }
        if (h := _.hostname) {
            try out.appendSlice(_.allocator, "|h:");
            try out.appendSlice(_.allocator, h);
        }
        if (_.tags.items.len > 0) {
            try out.appendSlice(_.allocator, "|#");
            for (i of 0.._.tags.items.len) {
                if (i > 0) try out.append(_.allocator, ',');
                const entry = _.tags.items[i];
                if (ek := entry.key) {
                    try out.appendSlice(_.allocator, ek);
                    try out.append(_.allocator, ':');
                }
                try out.appendSlice(_.allocator, entry.value);
            }
        }
        if (m := _.note) {
            try out.appendSlice(_.allocator, "|m:");
            try out.appendSlice(_.allocator, m);
        }
        return out.toOwnedSlice(_.allocator);
    }

    pub fn emitTo(sink: MetricSink): CadenceError!usize {
        const wire = _.format() catch return CadenceError.EncodingError;
        defer _.allocator.free(wire);
        return sink.emit(wire);
    }

    pub fn deinit(*_) {
        _.tags.deinit(_.allocator);
    }
}
