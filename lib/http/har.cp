// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/har/harTracer.ts (W3C HAR 1.2) | Synced: 2026-11-28
// ============================================================================
// lib/http/har.cp — W3C HTTP Archive (HAR 1.2) Recorder & JSON Serializer
// Shared zero-dependency HAR 1.2 engine for HTTP clients, browsers & devtools.
// ============================================================================

const std = @import("std");
import { JsonValue, JsonField, JSON } from "cap:json";
import { OwnedBytes, ManagedVec } from "cap:col";

pub error HarError {
    OutOfMemory,
}

fn harGlobMatches(pattern: []const u8, text: []const u8): bool {
    if (pattern.len == 0 || std.mem.eql(u8, pattern, "*") || std.mem.eql(u8, pattern, "**")) {
        return true;
    }
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize = pattern.len + 1;
    let star_ti: usize = 0;
    while (ti < text.len) {
        if (pi < pattern.len && (pattern[pi] == '?' || pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len && pattern[pi] == '*') {
            while (pi < pattern.len && pattern[pi] == '*') {
                pi += 1;
            }
            star_pi = pi;
            star_ti = ti;
        } else if (star_pi <= pattern.len) {
            pi = star_pi;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }
    while (pi < pattern.len && pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HarRecordOptions {
    pub har_path: []const u8 = "",
    pub minimal: bool = false,
    pub url_glob: []const u8 = "",
    pub creator_name: []const u8 = "Cap-HTTP",
    pub creator_version: []const u8 = "1.2",
}

@[Copy, Clone, PartialEq, Debug, Hash]
pub struct HarEntry {
    pub started_date_time: []const u8 = "2026-11-28T00:00:00.000Z",
    pub time_ms: f64 = 0.0,
    pub method: []const u8 = "GET",
    pub url: []const u8 = "",
    pub status: i32 = 200,
    pub status_text: []const u8 = "OK",
    pub mime_type: []const u8 = "text/plain",
    pub response_body: []const u8 = "",
    pub body_size: usize = 0,
}

pub struct HarRecorder {
    allocator: std.mem.Allocator = undefined,
    pub options: HarRecordOptions = .{},
    pub entries: ManagedVec<HarEntry> = undefined,
    pub flushed: bool = false,
    owned_strings: ManagedVec<OwnedBytes> = undefined,

    pub static fn init(alloc: std.mem.Allocator, opts: HarRecordOptions): HarRecorder {
        return HarRecorder{
            allocator: alloc,
            options: opts,
            entries: ManagedVec<HarEntry>.init(alloc),
            flushed: false,
            owned_strings: ManagedVec<OwnedBytes>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
        let i: usize = 0;
        while (i < _.owned_strings.len) : (i += 1) {
            _.owned_strings.items[i].deinit();
        }
        _.owned_strings.deinit();
    }

    ~init() {
        _.deinit();
    }

    fn intern(*_, s: []const u8): ([]const u8)!HarError {
        if (s.len == 0) return "";
        let owned = OwnedBytes.fromSlice(_.allocator, s) catch return HarError.OutOfMemory;
        const slice = owned.asSlice();
        _.owned_strings.push(owned) catch {
            owned.deinit();
            return HarError.OutOfMemory;
        };
        return slice;
    }

    pub fn recordEntry(*_, entry: HarEntry): bool!HarError {
        if (_.options.url_glob.len > 0) {
            if (!harGlobMatches(_.options.url_glob, entry.url)) return false;
        }
        const dt = _.intern(entry.started_date_time)?;
        const m = _.intern(entry.method)?;
        const u = _.intern(entry.url)?;
        const st = _.intern(entry.status_text)?;
        const mt = _.intern(entry.mime_type)?;
        const rb = if (_.options.minimal) "" else _.intern(entry.response_body)?;
        _.entries.push(HarEntry{
            started_date_time: dt,
            time_ms: entry.time_ms,
            method: m,
            url: u,
            status: entry.status,
            status_text: st,
            mime_type: mt,
            response_body: rb,
            body_size: entry.body_size,
        }) catch return HarError.OutOfMemory;
        return true;
    }

    pub fn entryCount(): usize {
        return _.entries.items.len;
    }

    /// Serialize HAR 1.2 document using cap:json `JsonValue` + `JSON.stringifyValue`.
    pub fn toJson(*_, alloc: std.mem.Allocator): ([]u8)!HarError {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const aa = arena.allocator();

        let entry_vals = aa.alloc(JsonValue, _.entries.items.len) catch return HarError.OutOfMemory;
        let idx: usize = 0;
        while (idx < _.entries.items.len) : (idx += 1) {
            const e = _.entries.items[idx];
            let req_fields = aa.alloc(JsonField, 2) catch return HarError.OutOfMemory;
            req_fields[0] = JsonField{ key: "method", value: JsonValue{ tag: .String, str_val: e.method } };
            req_fields[1] = JsonField{ key: "url", value: JsonValue{ tag: .String, str_val: e.url } };

            let content_fields = aa.alloc(JsonField, 3) catch return HarError.OutOfMemory;
            content_fields[0] = JsonField{ key: "size", value: JsonValue{ tag: .Number, num_val: @floatFromInt(e.body_size) } };
            content_fields[1] = JsonField{ key: "mimeType", value: JsonValue{ tag: .String, str_val: e.mime_type } };
            content_fields[2] = JsonField{ key: "text", value: JsonValue{ tag: .String, str_val: e.response_body } };

            let resp_fields = aa.alloc(JsonField, 3) catch return HarError.OutOfMemory;
            resp_fields[0] = JsonField{ key: "status", value: JsonValue{ tag: .Number, num_val: @floatFromInt(e.status) } };
            resp_fields[1] = JsonField{ key: "statusText", value: JsonValue{ tag: .String, str_val: e.status_text } };
            resp_fields[2] = JsonField{ key: "content", value: JsonValue{ tag: .Object, obj_val: content_fields } };

            let entry_fields = aa.alloc(JsonField, 4) catch return HarError.OutOfMemory;
            entry_fields[0] = JsonField{ key: "startedDateTime", value: JsonValue{ tag: .String, str_val: e.started_date_time } };
            entry_fields[1] = JsonField{ key: "time", value: JsonValue{ tag: .Number, num_val: e.time_ms } };
            entry_fields[2] = JsonField{ key: "request", value: JsonValue{ tag: .Object, obj_val: req_fields } };
            entry_fields[3] = JsonField{ key: "response", value: JsonValue{ tag: .Object, obj_val: resp_fields } };

            entry_vals[idx] = JsonValue{ tag: .Object, obj_val: entry_fields };
        }

        const cname = if (_.options.creator_name.len > 0) _.options.creator_name else "Cap-HTTP";
        const cver = if (_.options.creator_version.len > 0) _.options.creator_version else "1.2";

        let creator_fields = aa.alloc(JsonField, 2) catch return HarError.OutOfMemory;
        creator_fields[0] = JsonField{ key: "name", value: JsonValue{ tag: .String, str_val: cname } };
        creator_fields[1] = JsonField{ key: "version", value: JsonValue{ tag: .String, str_val: cver } };

        let log_fields = aa.alloc(JsonField, 3) catch return HarError.OutOfMemory;
        log_fields[0] = JsonField{ key: "version", value: JsonValue{ tag: .String, str_val: "1.2" } };
        log_fields[1] = JsonField{ key: "creator", value: JsonValue{ tag: .Object, obj_val: creator_fields } };
        log_fields[2] = JsonField{ key: "entries", value: JsonValue{ tag: .Array, arr_val: entry_vals } };

        let root_fields = aa.alloc(JsonField, 1) catch return HarError.OutOfMemory;
        root_fields[0] = JsonField{ key: "log", value: JsonValue{ tag: .Object, obj_val: log_fields } };

        const root = JsonValue{ tag: .Object, obj_val: root_fields };
        _.flushed = true;
        return JSON.stringifyValue(alloc, root) catch return HarError.OutOfMemory;
    }
}
