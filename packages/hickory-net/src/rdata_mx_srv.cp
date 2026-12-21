// RFC 1035 MX and RFC 2782 SRV RDATA codecs with priority/weight ordering and target selection.

const std = @import("std");
import { DnsNetErr } from "./error.cp";
import {
    encodeDnsName, decodeDnsName, normalizeDnsName, writeU16Be, readU16Be,
} from "./wire_dns.cp";

/// RFC 1035 MX (Mail Exchange) RDATA.
pub struct RDataMX {
    preference: u16 = 10,
    exchange: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, pref: u16, exchange: []const u8): RDataMX! {
        return RDataMX{
            preference: pref,
            exchange: normalizeDnsName(alloc, exchange)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.exchange.len > 0) { unsafe { alloc.free(_.exchange); } _.exchange = []; }
    }

    pub fn encode(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        writeU16Be(&buf, alloc, _.preference)?;
        encodeDnsName(&buf, alloc, _.exchange)?;
        return buf.toOwnedSlice(alloc);
    }

    pub static fn decode(alloc: std.mem.Allocator, rdata: []const u8): RDataMX! {
        if (rdata.len < 3) return DnsNetErr.MessageTooShort;
        const pref = readU16Be(rdata, 0);
        let pos: usize = 2;
        const exch = decodeDnsName(alloc, rdata, &pos)?;
        return RDataMX{ preference: pref, exchange: exch };
    }
}

/// RFC 2782 SRV (Service Locator) RDATA.
pub struct RDataSRV {
    priority: u16 = 0,
    weight: u16 = 0,
    port: u16 = 0,
    target: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, priority: u16, weight: u16, port: u16, target: []const u8): RDataSRV! {
        return RDataSRV{
            priority: priority,
            weight: weight,
            port: port,
            target: normalizeDnsName(alloc, target)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target.len > 0) { unsafe { alloc.free(_.target); } _.target = []; }
    }

    pub fn encode(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        writeU16Be(&buf, alloc, _.priority)?;
        writeU16Be(&buf, alloc, _.weight)?;
        writeU16Be(&buf, alloc, _.port)?;
        encodeDnsName(&buf, alloc, _.target)?;
        return buf.toOwnedSlice(alloc);
    }

    pub static fn decode(alloc: std.mem.Allocator, rdata: []const u8): RDataSRV! {
        if (rdata.len < 7) return DnsNetErr.MessageTooShort;
        const prio = readU16Be(rdata, 0);
        const w = readU16Be(rdata, 2);
        const p = readU16Be(rdata, 4);
        let pos: usize = 6;
        const tgt = decodeDnsName(alloc, rdata, &pos)?;
        return RDataSRV{ priority: prio, weight: w, port: p, target: tgt };
    }

    pub fn isServiceUnavailable(): bool {
        return _.target.len == 1 && _.target[0] == '.';
    }
}

/// Select the index of the best SRV record according to RFC 2782 (lowest priority,
/// then highest weight tie-break / deterministic weighted selection).
pub fn selectBestSrv(records: []const RDataSRV): usize? {
    if (records.len == 0) return null;
    let best_idx: usize? = null;
    for (i of 0..records.len) {
        if (records[i].isServiceUnavailable()) continue;
        if (bi := best_idx) {
            if (records[i].priority < records[bi].priority ||
                (records[i].priority == records[bi].priority && records[i].weight > records[bi].weight))
            {
                best_idx = @intCast(i);
            }
        } else {
            best_idx = @intCast(i);
        }
    }
    return best_idx;
}

/// Sort an array of MX records in-place by ascending `preference`.
pub fn sortMxByPreference(records: []RDataMX) {
    if (records.len < 2) return;
    for (i of 1..records.len) {
        const key = records[i];
        let j = i;
        while (j > 0 && records[j - 1].preference > key.preference) {
            records[j] = records[j - 1];
            j -= 1;
        }
        records[j] = key;
    }
}
