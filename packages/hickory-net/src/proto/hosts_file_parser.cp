// POSIX /etc/hosts file parser with forward hostname lookup and reverse IP lookup.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { Ipv4Addr } from "../runtime.cp";

pub struct HostsEntry {
    ip: Ipv4Addr,
    hostname: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.hostname.len > 0) unsafe { alloc.free(_.hostname); }
    }
}

pub struct HostsTable {
    entries: ManagedVec<HostsEntry> = ManagedVec<HostsEntry>.init(std.heap.page_allocator),

    pub static fn parse(alloc: std.mem.Allocator, content: []const u8): HostsTable! {
        let tbl = HostsTable{ entries: ManagedVec<HostsEntry>.init(alloc) };
        errdefer tbl.deinit(alloc);

        let pos: usize = 0;
        while (pos < content.len) {
            let end = pos;
            while (end < content.len && content[end] != '\n') : (end += 1) {}
            let line = content[pos..end];
            pos = if (end < content.len) end + 1 else content.len;
            if (hash := std.mem.indexOfScalar(u8, line, '#')) {
                line = line[0..hash];
            }
            line = std.mem.trim(u8, line, " \t\r");
            if (line.len == 0) continue;

            // First token = IPv4 address
            let p: usize = 0;
            while (p < line.len && line[p] != ' ' && line[p] != '\t') : (p += 1) {}
            const ip = Ipv4Addr.parse(line[0..p]) catch continue;

            // Remaining tokens = hostnames/aliases
            while (p < line.len) {
                while (p < line.len && (line[p] == ' ' || line[p] == '\t')) : (p += 1) {}
                if (p >= line.len) break;
                const s = p;
                while (p < line.len && line[p] != ' ' && line[p] != '\t') : (p += 1) {}
                tbl.entries.push(HostsEntry{
                    ip: ip,
                    hostname: unsafe { alloc.dupe(u8, line[s..p]) }?,
                })?;
            }
        }
        return tbl;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit();
    }

    pub fn lookupIpv4(hostname: []const u8): Ipv4Addr? {
        const clean = std.mem.trimEnd(u8, hostname, ".");
        for (e of _.entries.items) {
            if (eqIgnoreCase(e.hostname, clean)) return e.ip;
        }
        return null;
    }

    pub fn reverseLookup(ip: Ipv4Addr): ([]const u8)? {
        for (e of _.entries.items) {
            if (e.ip.eql(ip)) return e.hostname;
        }
        return null;
    }

    pub fn len(): usize { return _.entries.items.len; }
}
