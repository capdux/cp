// RFC 5936 AXFR and RFC 1995 IXFR zone transfer stream state machine.

const std = @import("std");
import { DnsNetErr } from "./error.cp";
import { DnsRecord, RecordType } from "./wire_dns.cp";
import { RDataSOA } from "./rdata_soa_txt.cp";

pub enum ZoneTransferState: u8 {
    AwaitingOpeningSoa,
    ReceivingRecords,
    Completed,
    Failed,
}

/// Accumulates AXFR zone transfer messages, verifying opening & closing SOA records match.
pub struct AxfrTransferSession {
    zone_name: []u8 = [],
    state: ZoneTransferState = .AwaitingOpeningSoa,
    opening_serial: u32? = null,
    records: std.ArrayList(DnsRecord) = std.ArrayList(DnsRecord).empty,

    pub static fn init(alloc: std.mem.Allocator, zone_name: []const u8): AxfrTransferSession! {
        return AxfrTransferSession{ zone_name: unsafe { alloc.dupe(u8, zone_name) }? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.zone_name.len > 0) unsafe { alloc.free(_.zone_name); }
        for (*r of _.records.items) r.deinit(alloc);
        _.records.deinit(alloc);
    }

    pub fn ingestRecord(*_, alloc: std.mem.Allocator, rec: DnsRecord): !void {
        if (_.state == .Completed || _.state == .Failed) return DnsNetErr.InvalidResponse;

        if (_.state == .AwaitingOpeningSoa) {
            if (rec.rr_type != .SOA) {
                _.state = .Failed;
                return DnsNetErr.InvalidResponse;
            }
            let soa = RDataSOA.decode(alloc, rec.rdata)?;
            defer soa.deinit(alloc);
            _.opening_serial = soa.serial;
            _.records.append(alloc, rec)?;
            _.state = .ReceivingRecords;
            return;
        }

        if (rec.rr_type == .SOA) {
            let soa = RDataSOA.decode(alloc, rec.rdata)?;
            defer soa.deinit(alloc);
            if (os := _.opening_serial) {
                if (soa.serial == os) {
                    if (rec.name.len > 0) unsafe { alloc.free(rec.name); }
                    if (rec.rdata.len > 0) unsafe { alloc.free(rec.rdata); }
                    _.state = .Completed;
                    return;
                }
            }
            _.state = .Failed;
            return DnsNetErr.InvalidResponse;
        }

        _.records.append(alloc, rec)?;
    }

    pub fn isComplete(): bool { return _.state == .Completed; }
    pub fn recordCount(): usize { return _.records.items.len; }
}
