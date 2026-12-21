// Source: cp/lib/crash_handler/format.cp (Human-readable text & RFC 8259 JSON crash report formatting)

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    SignalKind,
    CrashReason,
    StackFrame,
    Breadcrumb,
    MetadataEntry,
    CrashReport,
    signalName,
    signalDescription,
    reasonName,
} from "./crashTypes.cp";
import { FixedCrashWriter } from "./crashRing.cp";

fn appendHex(list: *OwnedBytes, val: usize): ! {
    list.appendSlice("0x")?;
    if (val == 0) {
        list.appendByte('0')?;
        return;
    }
    const hex_digits = "0123456789abcdef";
    let tmp: [32]u8 = undefined;
    let count: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[count] = hex_digits[v & 0xf];
        v = v >> 4;
        count += 1;
    }
    while (count > 0) {
        count -= 1;
        list.appendByte(tmp[count])?;
    }
}

fn appendUint(list: *OwnedBytes, val: u64): ! {
    if (val == 0) {
        list.appendByte('0')?;
        return;
    }
    let tmp: [32]u8 = undefined;
    let count: usize = 0;
    let v = val;
    while (v > 0) {
        let d: u8 = @intCast(v % 10);
        tmp[count] = @as(u8, 48) + d;
        v = v / 10;
        count += 1;
    }
    while (count > 0) {
        count -= 1;
        list.appendByte(tmp[count])?;
    }
}

fn appendInt(list: *OwnedBytes, val: i64): ! {
    if (val < 0) {
        list.appendByte('-')?;
        let abs_val: u64 = @intCast(-val);
        appendUint(list, abs_val)?;
    } else {
        let pos_val: u64 = @intCast(val);
        appendUint(list, pos_val)?;
    }
}

fn appendJsonString(list: *OwnedBytes, s: []const u8): ! {
    const hex_digits = "0123456789abcdef";
    list.appendByte('"')?;
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        switch (c) {
            '"' => list.appendSlice("\\\"")?,
            '\\' => list.appendSlice("\\\\")?,
            '\n' => list.appendSlice("\\n")?,
            '\r' => list.appendSlice("\\r")?,
            '\t' => list.appendSlice("\\t")?,
            0x08 => list.appendSlice("\\b")?,
            0x0c => list.appendSlice("\\f")?,
            else => {
                if (c < 0x20) {
                    list.appendSlice("\\u00")?;
                    list.appendByte(hex_digits[(c >> 4) & 0xf])?;
                    list.appendByte(hex_digits[c & 0xf])?;
                } else {
                    list.appendByte(c)?;
                }
            },
        }
        i += 1;
    }
    list.appendByte('"')?;
}

fn appendReasonDetail(list: *OwnedBytes, reason: CrashReason): ! {
    switch (reason) {
        .Panic msg => list.appendSlice(msg)?,
        .Unreachable => list.appendSlice("reached unreachable code")?,
        .SegmentationFault addr => {
            list.appendSlice("segmentation fault at ")?;
            appendHex(list, addr)?;
        },
        .IllegalInstruction addr => {
            list.appendSlice("illegal instruction at ")?;
            appendHex(list, addr)?;
        },
        .BusError addr => {
            list.appendSlice("bus error at ")?;
            appendHex(list, addr)?;
        },
        .FloatingPointError addr => {
            list.appendSlice("floating point error at ")?;
            appendHex(list, addr)?;
        },
        .Trap addr => {
            list.appendSlice("trap at ")?;
            appendHex(list, addr)?;
        },
        .Abort => list.appendSlice("process aborted")?,
        .OutOfMemory => list.appendSlice("out of memory")?,
        .AssertionFailed msg => list.appendSlice(msg)?,
        .ErrorCode code => {
            list.appendSlice("error code ")?;
            appendInt(list, @intCast(code))?;
        },
    }
}

pub fn formatCrashTextFixed(comptime N: usize, report: *const CrashReport, writer: *FixedCrashWriter(N)) {
    writer.writeBytes("=== CRASH REPORT ===\n");
    writer.writeSignalSummary(report.signal, report.fault_addr);
    writer.writeBytes("Reason: ");
    writer.writeBytes(reasonName(report.reason));
    writer.writeBytes("\nThread: ");
    writer.writeUint(report.thread_id);
    writer.writeBytes("  Timestamp(ms): ");
    writer.writeUint(report.timestamp_ms);
    writer.writeByte('\n');

    if (report.metadata.len > 0) {
        writer.writeBytes("Metadata:\n");
        let mi: usize = 0;
        while (mi < report.metadata.len) {
            let m = report.metadata[mi];
            writer.writeBytes("  ");
            writer.writeRedactedEnv(m.key, m.value);
            mi += 1;
        }
    }

    if (report.frames.len > 0) {
        writer.writeBytes("Stack trace:\n");
        let fi: usize = 0;
        while (fi < report.frames.len) {
            writer.writeFrame(fi, report.frames[fi]);
            fi += 1;
        }
    }

    if (report.breadcrumbs.len > 0) {
        writer.writeBytes("Breadcrumbs:\n");
        let bi: usize = 0;
        while (bi < report.breadcrumbs.len) {
            let b = report.breadcrumbs[bi];
            writer.writeBytes("  [");
            writer.writeUint(b.timestamp_ms);
            writer.writeBytes("] ");
            writer.writeBytes(b.category);
            writer.writeBytes(": ");
            writer.writeBytes(b.message);
            writer.writeByte('\n');
            bi += 1;
        }
    }
}

pub fn formatCrashText(report: *const CrashReport, alloc: std.mem.Allocator): ![]u8 {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("=== CRASH REPORT ===\n")?;
    out.appendSlice(signalName(report.signal))?;
    out.appendSlice(": ")?;
    out.appendSlice(signalDescription(report.signal))?;
    if (report.fault_addr != 0) {
        out.appendSlice(" at ")?;
        appendHex(&out, report.fault_addr)?;
    }
    out.appendByte('\n')?;

    out.appendSlice("Reason: ")?;
    out.appendSlice(reasonName(report.reason))?;
    out.appendSlice(" (")?;
    appendReasonDetail(&out, report.reason)?;
    out.appendSlice(")\n")?;

    out.appendSlice("Thread: ")?;
    appendUint(&out, report.thread_id)?;
    out.appendSlice("  Timestamp(ms): ")?;
    appendUint(&out, report.timestamp_ms)?;
    out.appendByte('\n')?;

    if (report.metadata.len > 0) {
        out.appendSlice("Metadata:\n")?;
        let mi: usize = 0;
        while (mi < report.metadata.len) {
            let m = report.metadata[mi];
            out.appendSlice("  ")?;
            out.appendSlice(m.key)?;
            out.appendSlice("=")?;
            out.appendSlice(m.value)?;
            out.appendByte('\n')?;
            mi += 1;
        }
    }

    if (report.frames.len > 0) {
        out.appendSlice("Stack trace:\n")?;
        let fi: usize = 0;
        while (fi < report.frames.len) {
            let f = report.frames[fi];
            out.appendSlice("  #")?;
            appendUint(&out, @intCast(fi))?;
            out.appendByte(' ')?;
            appendHex(&out, f.addr)?;
            if (f.symbol.len > 0) {
                out.appendSlice(" in ")?;
                out.appendSlice(f.symbol)?;
                if (f.offset > 0) {
                    out.appendByte('+')?;
                    appendHex(&out, f.offset)?;
                }
            }
            if (f.file.len > 0) {
                out.appendSlice(" (")?;
                out.appendSlice(f.file)?;
                if (f.line > 0) {
                    out.appendByte(':')?;
                    appendUint(&out, @intCast(f.line))?;
                    if (f.col > 0) {
                        out.appendByte(':')?;
                        appendUint(&out, @intCast(f.col))?;
                    }
                }
                out.appendByte(')')?;
            }
            out.appendByte('\n')?;
            fi += 1;
        }
    }

    if (report.breadcrumbs.len > 0) {
        out.appendSlice("Breadcrumbs:\n")?;
        let bi: usize = 0;
        while (bi < report.breadcrumbs.len) {
            let b = report.breadcrumbs[bi];
            out.appendSlice("  [")?;
            appendUint(&out, b.timestamp_ms)?;
            out.appendSlice("] ")?;
            out.appendSlice(b.category)?;
            out.appendSlice(": ")?;
            out.appendSlice(b.message)?;
            out.appendByte('\n')?;
            bi += 1;
        }
    }

    return out.toOwnedSlice();
}

pub fn formatCrashJson(report: *const CrashReport, alloc: std.mem.Allocator): ![]u8 {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"signal\":")?;
    appendJsonString(&out, signalName(report.signal))?;
    out.appendSlice(",\"signal_description\":")?;
    appendJsonString(&out, signalDescription(report.signal))?;
    out.appendSlice(",\"reason\":")?;
    appendJsonString(&out, reasonName(report.reason))?;
    out.appendSlice(",\"reason_detail\":")?;
    let detail_buf = OwnedBytes.init(alloc);
    defer detail_buf.deinit();
    appendReasonDetail(&detail_buf, report.reason)?;
    appendJsonString(&out, detail_buf.items)?;

    out.appendSlice(",\"fault_addr\":\"")?;
    appendHex(&out, report.fault_addr)?;
    out.appendSlice("\",\"thread_id\":")?;
    appendUint(&out, report.thread_id)?;
    out.appendSlice(",\"timestamp_ms\":")?;
    appendUint(&out, report.timestamp_ms)?;

    out.appendSlice(",\"frames\":[")?;
    let fi: usize = 0;
    while (fi < report.frames.len) {
        if (fi > 0) {
            out.appendByte(',')?;
        }
        let f = report.frames[fi];
        out.appendSlice("{\"addr\":\"")?;
        appendHex(&out, f.addr)?;
        out.appendSlice("\",\"symbol\":")?;
        appendJsonString(&out, f.symbol)?;
        out.appendSlice(",\"file\":")?;
        appendJsonString(&out, f.file)?;
        out.appendSlice(",\"line\":")?;
        appendUint(&out, @intCast(f.line))?;
        out.appendSlice(",\"col\":")?;
        appendUint(&out, @intCast(f.col))?;
        out.appendSlice(",\"offset\":")?;
        appendUint(&out, @intCast(f.offset))?;
        out.appendByte('}')?;
        fi += 1;
    }

    out.appendSlice("],\"breadcrumbs\":[")?;
    let bi: usize = 0;
    while (bi < report.breadcrumbs.len) {
        if (bi > 0) {
            out.appendByte(',')?;
        }
        let b = report.breadcrumbs[bi];
        out.appendSlice("{\"timestamp_ms\":")?;
        appendUint(&out, b.timestamp_ms)?;
        out.appendSlice(",\"level\":")?;
        appendUint(&out, @intCast(b.level))?;
        out.appendSlice(",\"category\":")?;
        appendJsonString(&out, b.category)?;
        out.appendSlice(",\"message\":")?;
        appendJsonString(&out, b.message)?;
        out.appendByte('}')?;
        bi += 1;
    }

    out.appendSlice("],\"metadata\":[")?;
    let mi: usize = 0;
    while (mi < report.metadata.len) {
        if (mi > 0) {
            out.appendByte(',')?;
        }
        let m = report.metadata[mi];
        out.appendSlice("{\"key\":")?;
        appendJsonString(&out, m.key)?;
        out.appendSlice(",\"value\":")?;
        appendJsonString(&out, m.value)?;
        out.appendByte('}')?;
        mi += 1;
    }

    out.appendSlice("]}")?;
    return out.toOwnedSlice();
}
