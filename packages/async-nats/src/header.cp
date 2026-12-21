// NATS/1.0 Message Headers (`HeaderMap`, standard NATS & JetStream header constants, wire codec)
// Ported from crates.io/async-nats@0.53.0 src/header.rs
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { NatsErr, StatusCode } from "./errors.cp";

pub const NATS_HEADER_VERSION: string = "NATS/1.0";

// Standard NATS & JetStream Header Names
pub const HDR_NATS_MSG_ID: string = "Nats-Msg-Id";
pub const HDR_NATS_EXPECTED_STREAM: string = "Nats-Expected-Stream";
pub const HDR_NATS_EXPECTED_LAST_SEQ: string = "Nats-Expected-Last-Sequence";
pub const HDR_NATS_EXPECTED_LAST_SUBJECT_SEQ: string = "Nats-Expected-Last-Subject-Sequence";
pub const HDR_NATS_EXPECTED_LAST_MSG_ID: string = "Nats-Expected-Last-Msg-Id";
pub const HDR_NATS_ROLLUP: string = "Nats-Rollup";
pub const HDR_NATS_MSG_TTL: string = "Nats-TTL";
pub const HDR_KV_OPERATION: string = "KV-Operation";
pub const HDR_NATS_SERVICE_ERROR: string = "Nats-Service-Error";
pub const HDR_NATS_SERVICE_ERROR_CODE: string = "Nats-Service-Error-Code";
pub const HDR_NATS_SUBJECT: string = "Nats-Subject";
pub const HDR_NATS_SEQUENCE: string = "Nats-Sequence";
pub const HDR_NATS_TIMESTAMP: string = "Nats-Time-Stamp";

pub struct HeaderEntry {
    pub name: []u8;
    pub value: []u8;
}

pub struct HeaderMap {
    pub alloc: std.mem.Allocator;
    pub entries: std.ArrayListUnmanaged(HeaderEntry);
    pub status: StatusCode? = null;
    pub description: ([]u8)? = null;

    pub static fn init(alloc: std.mem.Allocator): HeaderMap {
        return HeaderMap{
            alloc: alloc,
            entries: std.ArrayListUnmanaged(HeaderEntry).empty,
            status: null,
            description: null,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe { _.alloc.free(_.entries.items[i].name); }
            unsafe { _.alloc.free(_.entries.items[i].value); }
            i += 1;
        }
        _.entries.deinit(_.alloc);
        if (d := _.description) { unsafe { _.alloc.free(d); } }
    }

    pub fn clone(alloc: std.mem.Allocator): !HeaderMap {
        let out = HeaderMap.init(alloc);
        errdefer out.deinit();
        out.status = _.status;
        if (d := _.description) {
            out.description = unsafe { alloc.dupe(u8, d) }?;
        }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            out.append(_.entries.items[i].name, _.entries.items[i].value)?;
            i += 1;
        }
        return out;
    }

    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0 && _.status == null; }

    pub fn insert(*_, name: string, value: string): !void {
        // Replace first existing entry or append
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                const vdup = unsafe { _.alloc.dupe(u8, value) }?;
                unsafe { _.alloc.free(_.entries.items[i].value); }
                _.entries.items[i].value = vdup;
                return;
            }
            i += 1;
        }
        _.append(name, value)?;
    }

    pub fn append(*_, name: string, value: string): !void {
        const ndup = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(ndup); } }
        const vdup = unsafe { _.alloc.dupe(u8, value) }?;
        _.entries.append(_.alloc, HeaderEntry{ name: ndup, value: vdup })?;
    }

    pub fn get(name: string): string? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn contains(name: string): bool {
        return _.get(name) != null;
    }

    pub fn remove(*_, name: string): bool {
        let removed = false;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                unsafe { _.alloc.free(_.entries.items[i].name); }
                unsafe { _.alloc.free(_.entries.items[i].value); }
                * = _.entries.orderedRemove(i);
                removed = true;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    // Encode headers into NATS/1.0 wire format:
    // "NATS/1.0[ <code>[ <desc>]]\r\nKey: Value\r\n...\r\n"
    pub fn encode(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendSlice(NATS_HEADER_VERSION)?;
        if (st := _.status) {
            let sbuf: [16]u8 = [0; 16];
            const ss = std.fmt.bufPrint(&sbuf, " {d}", .{st.code}) catch return NatsErr.OutOfMemory;
            out.appendSlice(ss)?;
            if (d := _.description) {
                out.appendByte(' ')?;
                out.appendSlice(d)?;
            }
        }
        out.appendSlice("\r\n")?;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            out.appendSlice(_.entries.items[i].name)?;
            out.appendSlice(": ")?;
            out.appendSlice(_.entries.items[i].value)?;
            out.appendSlice("\r\n")?;
            i += 1;
        }
        out.appendSlice("\r\n")?;
        return out.toOwnedSlice();
    }

    // Parse NATS/1.0 wire header block
    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !HeaderMap {
        if (!std.mem.startsWith(u8, raw, NATS_HEADER_VERSION)) {
            return NatsErr.InvalidHeader;
        }
        let hm = HeaderMap.init(alloc);
        errdefer hm.deinit();

        const first_crlf = std.mem.indexOf(u8, raw, "\r\n") orelse return NatsErr.InvalidHeader;
        const first_line = std.mem.trim(u8, raw[NATS_HEADER_VERSION.len..first_crlf], " \t");
        if (first_line.len >= 3) {
            if (code := std.fmt.parseInt(u16, first_line[0..3], 10) catch null) {
                hm.status = StatusCode.fromU16(code);
                if (first_line.len > 3) {
                    const desc = std.mem.trim(u8, first_line[3..], " \t");
                    if (desc.len > 0) {
                        hm.description = unsafe { alloc.dupe(u8, desc) }?;
                    }
                }
            }
        }

        let pos = first_crlf + 2;
        while (pos < raw.len) {
            const next_crlf = std.mem.indexOfPos(u8, raw, pos, "\r\n") orelse break;
            if (next_crlf == pos) {
                break; // Blank line terminates headers
            }
            const line = raw[pos..next_crlf];
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                const k = std.mem.trim(u8, line[0..colon], " \t");
                const v = std.mem.trim(u8, line[(colon + 1)..], " \t");
                hm.append(k, v)?;
            }
            pos = next_crlf + 2;
        }
        return hm;
    }
}

fn eqIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') { ca += 32; }
        if (cb >= 'A' && cb <= 'Z') { cb += 32; }
        if (ca != cb) { return false; }
        i += 1;
    }
    return true;
}
