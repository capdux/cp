// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/trace/recorder/tracing.ts & _ref/puppeteer/packages/puppeteer-core/src/cdp/Tracing.ts | Synced: 2026-12-01
// ============================================================================
// lib/obs/chromeTrace.cp — Chrome Trace Event Format (Perfetto / chrome://tracing)
// Zero-dependency performance trace recorder outputting standard Chrome Trace JSON.
// ============================================================================

const std = @import("std");

pub error ChromeTraceError {
    OutOfMemory,
}

pub enum ChromeTracePhase: u8 {
    Begin,     // "B"
    End,       // "E"
    Complete,  // "X"
    Instant,   // "i"
    Counter,   // "C"
    Metadata,  // "M"

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Begin => "B",
            .End => "E",
            .Complete => "X",
            .Instant => "i",
            .Counter => "C",
            .Metadata => "M",
        };
    }
}

pub struct ChromeTraceEvent {
    pub name: []const u8 = "",
    pub cat: []const u8 = "default",
    pub ph: ChromeTracePhase = ChromeTracePhase.Complete,
    pub ts_us: u64 = 0,
    pub dur_us: u64 = 0,
    pub pid: u32 = 1,
    pub tid: u32 = 1,
    pub args_json: []const u8 = "",
}

fn ctAppendEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void!ChromeTraceError {
    for (b of s) {
        if (b == '"' || b == '\\') {
            out.append(alloc, '\\') catch return ChromeTraceError.OutOfMemory;
            out.append(alloc, b) catch return ChromeTraceError.OutOfMemory;
        } else if (b == '\n') {
            out.appendSlice(alloc, "\\n") catch return ChromeTraceError.OutOfMemory;
        } else if (b == '\r') {
            out.appendSlice(alloc, "\\r") catch return ChromeTraceError.OutOfMemory;
        } else if (b == '\t') {
            out.appendSlice(alloc, "\\t") catch return ChromeTraceError.OutOfMemory;
        } else {
            out.append(alloc, b) catch return ChromeTraceError.OutOfMemory;
        }
    }
}

pub struct ChromeTraceRecorder {
    allocator: std.mem.Allocator = undefined,
    pub events: std.ArrayList(ChromeTraceEvent) = .empty,
    owned_strings: std.ArrayList([]u8) = .empty,

    pub static fn init(alloc: std.mem.Allocator): ChromeTraceRecorder {
        return ChromeTraceRecorder{
            allocator: alloc,
            events: .empty,
            owned_strings: .empty,
        };
    }

    pub fn deinit(*_) {
        _.events.deinit(_.allocator);
        _.events = .empty;
        for (s of _.owned_strings.items) {
            _.allocator.free(s);
        }
        _.owned_strings.deinit(_.allocator);
        _.owned_strings = .empty;
    }

    ~init() {
        _.deinit();
    }

    fn intern(*_, s: []const u8): ([]const u8)!ChromeTraceError {
        if (s.len == 0) return "";
        const duped = _.allocator.dupe(u8, s) catch return ChromeTraceError.OutOfMemory;
        _.owned_strings.append(_.allocator, duped) catch {
            _.allocator.free(duped);
            return ChromeTraceError.OutOfMemory;
        };
        return duped;
    }

    pub fn record(*_, ev: ChromeTraceEvent): void!ChromeTraceError {
        const n = _.intern(ev.name)?;
        const c = _.intern(if (ev.cat.len > 0) ev.cat else "default")?;
        const a = _.intern(ev.args_json)?;
        _.events.append(_.allocator, ChromeTraceEvent{
            name: n,
            cat: c,
            ph: ev.ph,
            ts_us: ev.ts_us,
            dur_us: ev.dur_us,
            pid: ev.pid,
            tid: ev.tid,
            args_json: a,
        }) catch return ChromeTraceError.OutOfMemory;
    }

    pub fn recordComplete(*_, name: []const u8, cat: []const u8, ts_us: u64, dur_us: u64, pid: u32, tid: u32): void!ChromeTraceError {
        return _.record(ChromeTraceEvent{
            name: name,
            cat: cat,
            ph: ChromeTracePhase.Complete,
            ts_us: ts_us,
            dur_us: dur_us,
            pid: pid,
            tid: tid,
        });
    }

    pub fn recordBegin(*_, name: []const u8, cat: []const u8, ts_us: u64, pid: u32, tid: u32): void!ChromeTraceError {
        return _.record(ChromeTraceEvent{
            name: name,
            cat: cat,
            ph: ChromeTracePhase.Begin,
            ts_us: ts_us,
            pid: pid,
            tid: tid,
        });
    }

    pub fn recordEnd(*_, name: []const u8, cat: []const u8, ts_us: u64, pid: u32, tid: u32): void!ChromeTraceError {
        return _.record(ChromeTraceEvent{
            name: name,
            cat: cat,
            ph: ChromeTracePhase.End,
            ts_us: ts_us,
            pid: pid,
            tid: tid,
        });
    }

    pub fn recordInstant(*_, name: []const u8, cat: []const u8, ts_us: u64, pid: u32, tid: u32): void!ChromeTraceError {
        return _.record(ChromeTraceEvent{
            name: name,
            cat: cat,
            ph: ChromeTracePhase.Instant,
            ts_us: ts_us,
            pid: pid,
            tid: tid,
        });
    }

    pub fn recordCounter(*_, name: []const u8, ts_us: u64, pid: u32, args_json: []const u8): void!ChromeTraceError {
        return _.record(ChromeTraceEvent{
            name: name,
            cat: "counter",
            ph: ChromeTracePhase.Counter,
            ts_us: ts_us,
            pid: pid,
            tid: 0,
            args_json: args_json,
        });
    }

    pub fn eventCount(): usize {
        return _.events.items.len;
    }

    /// Serialize all recorded events to Chrome Trace Event Format JSON (compatible with Perfetto & chrome://tracing).
    pub fn toJson(alloc: std.mem.Allocator): ([]u8)!ChromeTraceError {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, "{\"traceEvents\":[") catch return ChromeTraceError.OutOfMemory;
        let idx: usize = 0;
        let num_buf: [128]u8 = undefined;
        while (idx < _.events.items.len) : (idx += 1) {
            if (idx > 0) {
                out.append(alloc, ',') catch return ChromeTraceError.OutOfMemory;
            }
            const ev = _.events.items[idx];
            out.appendSlice(alloc, "{\"name\":\"") catch return ChromeTraceError.OutOfMemory;
            ctAppendEscaped(alloc, &out, ev.name)?;
            out.appendSlice(alloc, "\",\"cat\":\"") catch return ChromeTraceError.OutOfMemory;
            ctAppendEscaped(alloc, &out, ev.cat)?;
            out.appendSlice(alloc, "\",\"ph\":\"") catch return ChromeTraceError.OutOfMemory;
            out.appendSlice(alloc, ev.ph.asStr()) catch return ChromeTraceError.OutOfMemory;
            const tail = if (ev.ph == ChromeTracePhase.Complete)
                std.fmt.bufPrint(&num_buf, "\",\"ts\":{d},\"dur\":{d},\"pid\":{d},\"tid\":{d}", .{ ev.ts_us, ev.dur_us, ev.pid, ev.tid }) catch return ChromeTraceError.OutOfMemory
            else
                std.fmt.bufPrint(&num_buf, "\",\"ts\":{d},\"pid\":{d},\"tid\":{d}", .{ ev.ts_us, ev.pid, ev.tid }) catch return ChromeTraceError.OutOfMemory;
            out.appendSlice(alloc, tail) catch return ChromeTraceError.OutOfMemory;
            if (ev.args_json.len > 0) {
                out.appendSlice(alloc, ",\"args\":") catch return ChromeTraceError.OutOfMemory;
                out.appendSlice(alloc, ev.args_json) catch return ChromeTraceError.OutOfMemory;
            }
            out.append(alloc, '}') catch return ChromeTraceError.OutOfMemory;
        }
        out.appendSlice(alloc, "]}") catch return ChromeTraceError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return ChromeTraceError.OutOfMemory;
    }
}
