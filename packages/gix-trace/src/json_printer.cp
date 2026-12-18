// gix-trace/src/json_printer.cp — JSON / Chrome Trace Event exporter for `TreeArena` forests.

import { CpVec } from "cap:col";
import { FieldSet } from "./field.cp";
import { TreeArena, TreeNodeKind, NO_PARENT } from "./tree.cp";

const std = @import("std");

/// Append raw bytes to `CpVec<u8>`.
fn writeBytes(out: *CpVec<u8>, bytes: []const u8) {
    for (i of 0..bytes.len) {
        out.push(bytes[i]);
    }
}

/// Write a JSON-escaped string (including surrounding quotes) into `out`.
pub fn writeJsonString(out: *CpVec<u8>, text: []const u8) {
    out.push('"');
    for (i of 0..text.len) {
        const c = text[i];
        switch (c) {
            '"' => writeBytes(out, "\\\""),
            '\\' => writeBytes(out, "\\\\"),
            '\n' => writeBytes(out, "\\n"),
            '\r' => writeBytes(out, "\\r"),
            '\t' => writeBytes(out, "\\t"),
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = undefined;
                    const s = std.fmt.bufPrint(&esc, "\\u{x:0>4}", .{c}) catch "";
                    writeBytes(out, s);
                } else {
                    out.push(c);
                }
            },
        }
    }
    out.push('"');
}

/// Write a `FieldSet` as a JSON object `{"k":"v",...}`.
pub fn writeFieldsJson(out: *CpVec<u8>, fields: FieldSet) {
    out.push('{');
    const slice = fields.asSlice();
    let vbuf: [128]u8 = undefined;
    for (i of 0..slice.len) {
        if (i > 0) out.push(',');
        writeJsonString(out, slice[i].key);
        out.push(':');
        switch (slice[i].value.kind) {
            .Empty => writeBytes(out, "null"),
            .Str => writeJsonString(out, slice[i].value.str_val),
            .I64, .U64, .F64, .Bool => {
                const vstr = slice[i].value.formatInto(&vbuf);
                writeBytes(out, vstr);
            },
        }
    }
    out.push('}');
}

/// Options for `JsonPrinter`.
pub struct JsonPrinterConfig {
    /// Emit Chrome Trace Event Format (`{"traceEvents":[...]}`) instead of hierarchical tree JSON.
    chrome_trace_format: bool = false,
    /// Process ID written into Chrome Trace events.
    pid: u32 = 1,
    /// Thread ID written into Chrome Trace events.
    tid: u32 = 1,

    pub static fn treeJson(): JsonPrinterConfig {
        return JsonPrinterConfig { chrome_trace_format: false };
    }

    pub static fn chromeTrace(process_id: u32, thread_id: u32): JsonPrinterConfig {
        return JsonPrinterConfig {
            chrome_trace_format: true,
            pid: process_id,
            tid: thread_id,
        };
    }
}

/// Exports a `TreeArena` into either hierarchical JSON or Chrome Trace Event JSON.
pub struct JsonPrinter {
    config: JsonPrinterConfig = JsonPrinterConfig.treeJson(),

    pub static fn init(): JsonPrinter {
        return JsonPrinter { config: JsonPrinterConfig.treeJson() };
    }

    pub static fn withConfig(cfg: JsonPrinterConfig): JsonPrinter {
        return JsonPrinter { config: cfg };
    }

    fn writeTreeNode(arena: *const TreeArena, node_id: usize, out: *CpVec<u8>) {
        const node = arena.getNode(node_id) orelse return;
        let num_buf: [64]u8 = undefined;
        out.push('{');
        if (node.kind == TreeNodeKind.Span) {
            const sp = node.span;
            writeBytes(out, "\"kind\":\"span\",\"name\":");
            writeJsonString(out, sp.name);
            writeBytes(out, ",\"target\":");
            writeJsonString(out, sp.target);
            writeBytes(out, ",\"level\":");
            writeJsonString(out, sp.level.toStr());
            writeBytes(out, ",\"duration_ns\":");
            writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{sp.total_duration_ns}) catch "0");
            writeBytes(out, ",\"base_duration_ns\":");
            writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{sp.baseDurationNs()}) catch "0");
            writeBytes(out, ",\"cpu_ns\":");
            writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{sp.cpu_time.total_ns}) catch "0");
            writeBytes(out, ",\"fields\":");
            writeFieldsJson(out, sp.fields);
            writeBytes(out, ",\"children\":[");
            let child = sp.first_child;
            let first = true;
            while (child != NO_PARENT) {
                if (!first) out.push(',');
                first = false;
                _.writeTreeNode(arena, child, out);
                const cnode = arena.getNode(child) orelse break;
                child = cnode.next_sibling;
            }
            out.push(']');
        } else {
            const ev = node.event;
            writeBytes(out, "\"kind\":\"event\",\"level\":");
            writeJsonString(out, ev.level.toStr());
            writeBytes(out, ",\"target\":");
            writeJsonString(out, ev.target);
            writeBytes(out, ",\"message\":");
            writeJsonString(out, ev.msg);
            writeBytes(out, ",\"fields\":");
            writeFieldsJson(out, ev.fields);
        }
        out.push('}');
    }

    fn writeChromeEvents(arena: *const TreeArena, out: *CpVec<u8>) {
        writeBytes(out, "{\"traceEvents\":[");
        let num_buf: [64]u8 = undefined;
        let count: usize = 0;
        for (i of 0..arena.len()) {
            const node = arena.getNode(i) orelse continue;
            if (count > 0) out.push(',');
            count += 1;
            out.push('{');
            if (node.kind == TreeNodeKind.Span) {
                const sp = node.span;
                writeBytes(out, "\"ph\":\"X\",\"name\":");
                writeJsonString(out, sp.name);
                writeBytes(out, ",\"cat\":");
                writeJsonString(out, sp.target);
                writeBytes(out, ",\"pid\":");
                writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{_.config.pid}) catch "1");
                writeBytes(out, ",\"tid\":");
                writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{_.config.tid}) catch "1");
                writeBytes(out, ",\"ts\":");
                writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{sp.timer.start_wall_ns / 1000}) catch "0");
                writeBytes(out, ",\"dur\":");
                writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{sp.total_duration_ns / 1000}) catch "0");
                writeBytes(out, ",\"args\":");
                writeFieldsJson(out, sp.fields);
            } else {
                const ev = node.event;
                writeBytes(out, "\"ph\":\"i\",\"s\":\"t\",\"name\":");
                writeJsonString(out, ev.msg);
                writeBytes(out, ",\"cat\":");
                writeJsonString(out, ev.target);
                writeBytes(out, ",\"pid\":");
                writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{_.config.pid}) catch "1");
                writeBytes(out, ",\"tid\":");
                writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{_.config.tid}) catch "1");
                writeBytes(out, ",\"ts\":");
                writeBytes(out, std.fmt.bufPrint(&num_buf, "{d}", .{ev.timestamp_ns / 1000}) catch "0");
                writeBytes(out, ",\"args\":");
                writeFieldsJson(out, ev.fields);
            }
            out.push('}');
        }
        writeBytes(out, "]}");
    }

    /// Format `arena` into `out` according to `config`.
    pub fn formatArena(arena: *const TreeArena, out: *CpVec<u8>) {
        if (_.config.chrome_trace_format) {
            _.writeChromeEvents(arena, out);
            return;
        }
        out.push('[');
        const roots = arena.rootIds();
        for (i of 0..roots.len) {
            if (i > 0) out.push(',');
            _.writeTreeNode(arena, roots[i], out);
        }
        out.push(']');
    }
}
