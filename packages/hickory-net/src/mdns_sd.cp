// RFC 6763 DNS-SD service discovery and RFC 6762 mDNS Known-Answer Suppression helpers.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { DnsRecord, RecordType } from "./wire_dns.cp";

pub const DNS_SD_SERVICES_ENUM_NAME: []const u8 = "_services._dns-sd._udp.local.";

/// RFC 6763 Service Instance Name decomposed into `(instance, service_type, domain)`.
pub struct ServiceInstanceName {
    instance: []u8 = [],
    service_type: []u8 = [],
    domain: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, instance: []const u8, service_type: []const u8, domain: []const u8): ServiceInstanceName! {
        const inst = unsafe { alloc.dupe(u8, instance) }?;
        errdefer { unsafe { alloc.free(inst); } }
        const st = unsafe { alloc.dupe(u8, service_type) }?;
        errdefer { unsafe { alloc.free(st); } }
        return ServiceInstanceName{
            instance: inst,
            service_type: st,
            domain: unsafe { alloc.dupe(u8, if (domain.len > 0) domain else "local.") }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.instance.len > 0) unsafe { alloc.free(_.instance); }
        if (_.service_type.len > 0) unsafe { alloc.free(_.service_type); }
        if (_.domain.len > 0) unsafe { alloc.free(_.domain); }
    }

    pub fn formatFull(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s}.{s}.{s}", .{ _.instance, _.service_type, _.domain });
    }
}

/// RFC 6762 Section 7.1 Known-Answer Suppression check:
/// suppress sending `candidate` if the querier already listed a matching record
/// with at least half of the candidate's TTL.
pub fn shouldSuppressKnownAnswer(candidate: *const DnsRecord, known_answers: []const DnsRecord): bool {
    for (ka of known_answers) {
        if (ka.rr_type == candidate.rr_type &&
            eqIgnoreCase(ka.name, candidate.name) &&
            std.mem.eql(u8, ka.rdata, candidate.rdata))
        {
            if (ka.ttl >= candidate.ttl / 2) return true;
        }
    }
    return false;
}
