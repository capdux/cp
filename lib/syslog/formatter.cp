// Source: cp/lib/syslog/formatter.cp (RFC 5424 & RFC 3164 Syslog Formatter)
// Pure CP zero-C-dependency serializer with automatic PRI calculation,
// NILVALUE '-' handling, and strict SD-PARAM value escaping.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    SyslogError,
    SdParam,
    SdElement,
    SyslogMessage,
} from "./types.cp";

fn appendByte(out: *OwnedBytes, b: u8) ! SyslogError {
    out.appendByte(b) catch return SyslogError.OutOfMemory;
}

fn appendSlice(out: *OwnedBytes, s: []const u8) ! SyslogError {
    out.appendSlice(s) catch return SyslogError.OutOfMemory;
}

fn appendOptOrNil(out: *OwnedBytes, opt: ([]const u8)?) ! SyslogError {
    if (val := opt) {
        if (val.len > 0) {
            appendSlice(out, val)?;
            return;
        }
    }
    appendByte(out, '-')?;
}

fn appendU8Decimal(out: *OwnedBytes, v: u8) ! SyslogError {
    let buf: [4]u8 = undefined;
    let s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return SyslogError.OutOfMemory;
    appendSlice(out, s)?;
}

fn appendEscapedSdValue(out: *OwnedBytes, val: []const u8) ! SyslogError {
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        let ch = val[i];
        if (ch == '"' || ch == '\\' || ch == ']') {
            appendByte(out, '\\')?;
        }
        appendByte(out, ch)?;
    }
}

pub fn formatRfc5424(alloc: std.mem.Allocator, msg: SyslogMessage): ([]u8) ! SyslogError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let pri: u8 = msg.facility.toCode() * 8 + msg.severity.toCode();
    appendByte(&out, '<')?;
    appendU8Decimal(&out, pri)?;
    appendSlice(&out, ">1 ")?;

    appendOptOrNil(&out, msg.timestamp)?;
    appendByte(&out, ' ')?;
    appendOptOrNil(&out, msg.hostname)?;
    appendByte(&out, ' ')?;
    appendOptOrNil(&out, msg.app_name)?;
    appendByte(&out, ' ')?;
    appendOptOrNil(&out, msg.proc_id)?;
    appendByte(&out, ' ')?;
    appendOptOrNil(&out, msg.msg_id)?;
    appendByte(&out, ' ')?;

    if (msg.structured_data.len == 0) {
        appendByte(&out, '-')?;
    } else {
        let i: usize = 0;
        while (i < msg.structured_data.len) : (i += 1) {
            let elem = msg.structured_data[i];
            appendByte(&out, '[')?;
            appendSlice(&out, elem.id)?;
            let j: usize = 0;
            while (j < elem.params.len) : (j += 1) {
                let p = elem.params[j];
                appendByte(&out, ' ')?;
                appendSlice(&out, p.name)?;
                appendSlice(&out, "=\"")?;
                appendEscapedSdValue(&out, p.value)?;
                appendByte(&out, '"')?;
            }
            appendByte(&out, ']')?;
        }
    }

    if (msg.message.len > 0) {
        appendByte(&out, ' ')?;
        appendSlice(&out, msg.message)?;
    }

    return out.toOwnedSlice() catch return SyslogError.OutOfMemory;
}

pub fn formatRfc3164(alloc: std.mem.Allocator, msg: SyslogMessage): ([]u8) ! SyslogError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let pri: u8 = msg.facility.toCode() * 8 + msg.severity.toCode();
    appendByte(&out, '<')?;
    appendU8Decimal(&out, pri)?;
    appendByte(&out, '>')?;

    if (ts := msg.timestamp) {
        appendSlice(&out, ts)?;
    } else {
        appendSlice(&out, "Jan  1 00:00:00")?;
    }
    appendByte(&out, ' ')?;

    if (h := msg.hostname) {
        appendSlice(&out, h)?;
    } else {
        appendSlice(&out, "localhost")?;
    }
    appendByte(&out, ' ')?;

    if (app := msg.app_name) {
        appendSlice(&out, app)?;
        if (pid := msg.proc_id) {
            appendByte(&out, '[')?;
            appendSlice(&out, pid)?;
            appendByte(&out, ']')?;
        }
        appendSlice(&out, ": ")?;
    }

    appendSlice(&out, msg.message)?;
    return out.toOwnedSlice() catch return SyslogError.OutOfMemory;
}
