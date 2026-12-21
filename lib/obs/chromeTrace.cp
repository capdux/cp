// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/trace/recorder/tracing.ts & _ref/puppeteer/packages/puppeteer-core/src/cdp/Tracing.ts | Synced: 2026-12-01
// ============================================================================
// lib/obs/chromeTrace.cp — Chrome Trace Event Format (Perfetto / chrome://tracing)
// Zero-dependency performance trace recorder outputting standard Chrome Trace JSON.
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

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

fn ctAppendEscaped(out: *OwnedBytes, s: []const u8): void!ChromeTraceError {
    for (b of s) {
        if (b == '"' || b == '\\') {
            out.appendByte('\\') catch return ChromeTraceError.OutOfMemory;
            out.appendByte(b) catch return ChromeTraceError.OutOfMemory;
        } else if (b == '\n') {
            out.appendSlice("\\n") catch return ChromeTraceError.OutOfMemory;
        } else if (b == '\r') {
            out.appendSlice("\\r") catch return ChromeTraceError.OutOfMemory;
        } else if (b == '\t') {
            out.appendSlice("\\t") catch return ChromeTraceError.OutOfMemory;
        } else {
            out.appendByte(b) catch return ChromeTraceError.OutOfMemory;
        }
    }
}

pub struct ChromeTraceRecorder {
    allocator: std.mem.Allocator = undefined,
    pub events: ManagedVec<ChromeTraceEvent> = ManagedVec<ChromeTraceEvent>.init(undefined),
    owned_strings: ManagedVec<[]u8> = ManagedVec<[]u8>.init(undefined),

    pub static fn init(alloc: std.mem.Allocator): ChromeTraceRecorder {
        return ChromeTraceRecorder{
            allocator: alloc,
            events: ManagedVec<ChromeTraceEvent>.init(alloc),
            owned_strings: ManagedVec<[]u8>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.events.deinit();
        for (s of _.owned_strings.items) {
            unsafe { _.allocator.free(s); }
        }
        _.owned_strings.deinit();
    }

    ~init() {
        _.deinit();
    }

    fn intern(*_, s: []const u8): ([]const u8)!ChromeTraceError {
        if (s.len == 0) return "";
        const duped = unsafe { _.allocator.dupe(u8, s) } catch return ChromeTraceError.OutOfMemory;
        _.owned_strings.push(duped) catch {
            unsafe { _.allocator.free(duped); }
            return ChromeTraceError.OutOfMemory;
        };
        return duped;
    }

    pub fn record(*_, ev: ChromeTraceEvent): void!ChromeTraceError {
        const n = _.intern(ev.name)?;
        const c = _.intern(if (ev.cat.len > 0) ev.cat else "default")?;
        const a = _.intern(ev.args_json)?;
        _.events.push(ChromeTraceEvent{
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
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"traceEvents\":[") catch return ChromeTraceError.OutOfMemory;
        let idx: usize = 0;
        let num_buf: [128]u8 = undefined;
        while (idx < _.events.items.len) : (idx += 1) {
            if (idx > 0) {
                out.appendByte(',') catch return ChromeTraceError.OutOfMemory;
            }
            const ev = _.events.items[idx];
            out.appendSlice("{\"name\":\"") catch return ChromeTraceError.OutOfMemory;
            ctAppendEscaped(&out, ev.name)?;
            out.appendSlice("\",\"cat\":\"") catch return ChromeTraceError.OutOfMemory;
            ctAppendEscaped(&out, ev.cat)?;
            out.appendSlice("\",\"ph\":\"") catch return ChromeTraceError.OutOfMemory;
            out.appendSlice(ev.ph.asStr()) catch return ChromeTraceError.OutOfMemory;
            const tail = if (ev.ph == ChromeTracePhase.Complete)
                std.fmt.bufPrint(&num_buf, "\",\"ts\":{d},\"dur\":{d},\"pid\":{d},\"tid\":{d}", .{ ev.ts_us, ev.dur_us, ev.pid, ev.tid }) catch return ChromeTraceError.OutOfMemory
            else
                std.fmt.bufPrint(&num_buf, "\",\"ts\":{d},\"pid\":{d},\"tid\":{d}", .{ ev.ts_us, ev.pid, ev.tid }) catch return ChromeTraceError.OutOfMemory;
            out.appendSlice(tail) catch return ChromeTraceError.OutOfMemory;
            if (ev.args_json.len > 0) {
                out.appendSlice(",\"args\":") catch return ChromeTraceError.OutOfMemory;
                out.appendSlice(ev.args_json) catch return ChromeTraceError.OutOfMemory;
            }
            out.appendByte('}') catch return ChromeTraceError.OutOfMemory;
        }
        out.appendSlice("]}") catch return ChromeTraceError.OutOfMemory;
        return out.toOwnedSlice() catch return ChromeTraceError.OutOfMemory;
    }
}
