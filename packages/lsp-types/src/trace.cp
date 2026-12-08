// LSP Trace notification types (`lsp-types::trace`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { JsonObjectBuilder, jsonStr, getRequiredStr, getOptStr } from "./json_helpers.cp";

/// Level of verbosity with which the server reports execution trace using `$/logTrace`.
pub enum TraceValue {
    /// The server should not send any `$/logTrace` notification.
    Off,
    /// The server should not add the `verbose` field in `LogTraceParams`.
    Messages,
    /// Verbose trace output.
    Verbose,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Off => "off",
            .Messages => "messages",
            .Verbose => "verbose",
        };
    }

    pub static fn fromStr(s: []const u8): TraceValue! {
        if (std.mem.eql(u8, s, "off")) return .Off;
        if (std.mem.eql(u8, s, "messages")) return .Messages;
        if (std.mem.eql(u8, s, "verbose")) return .Verbose;
        return error.InvalidVariant;
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.asStr());
    }

    pub static fn fromJson(val: JsonValue): TraceValue! {
        const s = val.asString() ?? return error.ExpectedString;
        return TraceValue.fromStr(s);
    }
}

/// Parameters for `$/setTrace`.
pub struct SetTraceParams {
    value: TraceValue = .Off,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("value", _.value.toJson());
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): SetTraceParams! {
        const v = val.get("value") ?? return error.MissingField;
        return SetTraceParams{ value: try TraceValue.fromJson(v) };
    }
}

/// Parameters for `$/logTrace`.
pub struct LogTraceParams {
    message: []const u8 = "",
    verbose: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("message", _.message);
        try b.putOptStr("verbose", _.verbose);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): LogTraceParams! {
        return LogTraceParams{
            message: try getRequiredStr(val, "message"),
            verbose: getOptStr(val, "verbose"),
        };
    }
}
