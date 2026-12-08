// LSP Work Done Progress types (`lsp-types::progress`)

const std = @import("std");
import { JsonValue } from "cap:json";
import { NumberOrString } from "./position.cp";
import {
    JsonObjectBuilder,
    getRequiredStr,
    getOptStr,
    getOptBool,
    getOptU32,
} from "./json_helpers.cp";

pub type ProgressToken = NumberOrString;

/// Parameters for `$/progress` notification.
pub struct ProgressParams {
    token: ProgressToken = .{ Number: 0 },
    value: ProgressParamsValue = .{ WorkDone: .{ End: .{} } },

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("token", _.token.toJson());
        try b.put("value", try _.value.toJson(allocator));
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): ProgressParams! {
        const tv = val.get("token") ?? return error.MissingField;
        const vv = val.get("value") ?? return error.MissingField;
        return ProgressParams{
            token: try NumberOrString.fromJson(tv),
            value: ProgressParamsValue{ WorkDone: try WorkDoneProgress.fromJson(vv) },
        };
    }
}

/// Untagged value payload of `ProgressParams`.
pub union(enum) ProgressParamsValue {
    WorkDone: WorkDoneProgress,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .WorkDone wd => wd.toJson(allocator),
        };
    }
}

/// Parameters for `window/workDoneProgress/create`.
pub struct WorkDoneProgressCreateParams {
    token: ProgressToken = .{ Number: 0 },

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("token", _.token.toJson());
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): WorkDoneProgressCreateParams! {
        const tv = val.get("token") ?? return error.MissingField;
        return WorkDoneProgressCreateParams{ token: try NumberOrString.fromJson(tv) };
    }
}

/// Parameters for `window/workDoneProgress/cancel`.
pub struct WorkDoneProgressCancelParams {
    token: ProgressToken = .{ Number: 0 },

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.put("token", _.token.toJson());
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): WorkDoneProgressCancelParams! {
        const tv = val.get("token") ?? return error.MissingField;
        return WorkDoneProgressCancelParams{ token: try NumberOrString.fromJson(tv) };
    }
}

/// Work done progress begin payload (`kind: "begin"`).
pub struct WorkDoneProgressBegin {
    title: []const u8 = "",
    cancellable: bool? = null,
    message: ([]const u8)? = null,
    percentage: u32? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("kind", "begin");
        try b.putStr("title", _.title);
        try b.putOptBool("cancellable", _.cancellable);
        try b.putOptStr("message", _.message);
        try b.putOptU32("percentage", _.percentage);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): WorkDoneProgressBegin! {
        return WorkDoneProgressBegin{
            title: try getRequiredStr(val, "title"),
            cancellable: getOptBool(val, "cancellable"),
            message: getOptStr(val, "message"),
            percentage: getOptU32(val, "percentage"),
        };
    }
}

/// Work done progress report payload (`kind: "report"`).
pub struct WorkDoneProgressReport {
    cancellable: bool? = null,
    message: ([]const u8)? = null,
    percentage: u32? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("kind", "report");
        try b.putOptBool("cancellable", _.cancellable);
        try b.putOptStr("message", _.message);
        try b.putOptU32("percentage", _.percentage);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): WorkDoneProgressReport! {
        return WorkDoneProgressReport{
            cancellable: getOptBool(val, "cancellable"),
            message: getOptStr(val, "message"),
            percentage: getOptU32(val, "percentage"),
        };
    }
}

/// Work done progress end payload (`kind: "end"`).
pub struct WorkDoneProgressEnd {
    message: ([]const u8)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putStr("kind", "end");
        try b.putOptStr("message", _.message);
        return b.build();
    }

    pub static fn fromJson(val: JsonValue): WorkDoneProgressEnd! {
        return WorkDoneProgressEnd{
            message: getOptStr(val, "message"),
        };
    }
}

/// Tagged union of work done progress notifications (`kind`: `"begin"` | `"report"` | `"end"`).
pub union(enum) WorkDoneProgress {
    Begin: WorkDoneProgressBegin,
    Report: WorkDoneProgressReport,
    End: WorkDoneProgressEnd,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        return switch (_) {
            .Begin b => b.toJson(allocator),
            .Report r => r.toJson(allocator),
            .End e => e.toJson(allocator),
        };
    }

    pub static fn fromJson(val: JsonValue): WorkDoneProgress! {
        const kind = try getRequiredStr(val, "kind");
        if (std.mem.eql(u8, kind, "begin")) {
            return WorkDoneProgress{ Begin: try WorkDoneProgressBegin.fromJson(val) };
        }
        if (std.mem.eql(u8, kind, "report")) {
            return WorkDoneProgress{ Report: try WorkDoneProgressReport.fromJson(val) };
        }
        if (std.mem.eql(u8, kind, "end")) {
            return WorkDoneProgress{ End: try WorkDoneProgressEnd.fromJson(val) };
        }
        return error.InvalidVariant;
    }
}
