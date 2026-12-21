// Source: cp/lib/perf/trace.cp (Chrome Trace Event JSON exporter & summary table formatter)

import std from "std";
import { OwnedBytes } from "cap:col";
import { PerfEvent } from "./types.cp";
import { PerfStatSummary } from "./stats.cp";

fn appendJsonEscaped(buf: *OwnedBytes, input: []const u8): !void {
    const hex = "0123456789abcdef";
    for (ch of input) {
        switch (ch) {
            '"' => buf.appendSlice("\\\"") catch return error.OutOfMemory,
            '\\' => buf.appendSlice("\\\\") catch return error.OutOfMemory,
            '\n' => buf.appendSlice("\\n") catch return error.OutOfMemory,
            '\r' => buf.appendSlice("\\r") catch return error.OutOfMemory,
            '\t' => buf.appendSlice("\\t") catch return error.OutOfMemory,
            0x08 => buf.appendSlice("\\b") catch return error.OutOfMemory,
            0x0c => buf.appendSlice("\\f") catch return error.OutOfMemory,
            else => {
                if (ch < 0x20) {
                    buf.appendSlice("\\u00") catch return error.OutOfMemory;
                    buf.appendByte(hex[ch >> 4]) catch return error.OutOfMemory;
                    buf.appendByte(hex[ch & 0x0f]) catch return error.OutOfMemory;
                } else {
                    buf.appendByte(ch) catch return error.OutOfMemory;
                }
            },
        }
    }
}

fn appendMicros(buf: *OwnedBytes, ns: u64): !void {
    const us = ns / 1000;
    const rem = ns % 1000;
    if (rem == 0) {
        buf.appendFmt("{d}", .{us}) catch return error.OutOfMemory;
    } else {
        buf.appendFmt("{d}.{d:0>3}", .{ us, rem }) catch return error.OutOfMemory;
    }
}

pub fn exportChromeTraceJson(alloc: std.mem.Allocator, events: []const PerfEvent): ![]u8 {
    let buf = OwnedBytes.init(alloc);
    errdefer buf.deinit();

    buf.appendSlice("{\"traceEvents\":[") catch return error.OutOfMemory;

    let i: usize = 0;
    for (ev of events) {
        if (i > 0) {
            buf.appendByte(',') catch return error.OutOfMemory;
        }
        i += 1;
        buf.appendSlice("{\"name\":\"") catch return error.OutOfMemory;
        try appendJsonEscaped(&buf, ev.name);
        buf.appendSlice("\",\"cat\":\"") catch return error.OutOfMemory;
        const cat = if (ev.category.len > 0) ev.category else "perf";
        try appendJsonEscaped(&buf, cat);
        buf.appendSlice("\",\"ph\":\"") catch return error.OutOfMemory;
        buf.appendByte(ev.phase.toChar()) catch return error.OutOfMemory;
        buf.appendSlice("\",\"ts\":") catch return error.OutOfMemory;
        try appendMicros(&buf, ev.ts_ns);

        if (ev.phase == .Complete) {
            buf.appendSlice(",\"dur\":") catch return error.OutOfMemory;
            try appendMicros(&buf, ev.dur_ns);
        }

        buf.appendFmt(",\"pid\":{d},\"tid\":{d}", .{ ev.pid, ev.tid }) catch return error.OutOfMemory;

        if (ev.phase == .Instant) {
            buf.appendSlice(",\"s\":\"t\"") catch return error.OutOfMemory;
        } else if (ev.phase == .Counter) {
            buf.appendFmt(",\"args\":{{\"value\":{d}}}", .{ev.value}) catch return error.OutOfMemory;
        }

        buf.appendByte('}') catch return error.OutOfMemory;
    }

    buf.appendSlice("]}") catch return error.OutOfMemory;
    return buf.toOwnedSlice() catch return error.OutOfMemory;
}

pub fn formatSummaryTable(alloc: std.mem.Allocator, summaries: []const PerfStatSummary): ![]u8 {
    let buf = OwnedBytes.init(alloc);
    errdefer buf.deinit();

    buf.appendSlice("Name\tCount\tTotal(ns)\tMin(ns)\tAvg(ns)\tMax(ns)\tP95(ns)\tP99(ns)\n") catch return error.OutOfMemory;
    for (s of summaries) {
        buf.appendFmt(
            "{s}\t{d}\t{d}\t{d}\t{d}\t{d}\t{d}\t{d}\n",
            .{ s.name, s.count, s.total_ns, s.min_ns, s.avg_ns, s.max_ns, s.p95_ns, s.p99_ns },
        ) catch return error.OutOfMemory;
    }
    return buf.toOwnedSlice() catch return error.OutOfMemory;
}
