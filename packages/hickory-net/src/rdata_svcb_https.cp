// RFC 9460 SVCB / HTTPS Service Binding RDATA codec and SvcParam parser.

const std = @import("std");
import { DnsNetErr } from "./error.cp";
import {
    encodeDnsName, decodeDnsName, normalizeDnsName, writeU16Be, readU16Be,
} from "./wire_dns.cp";

/// RFC 9460 SvcParamKey registry values.
pub enum SvcParamKey: u16 {
    Mandatory = 0,
    Alpn = 1,
    NoDefaultAlpn = 2,
    Port = 3,
    Ipv4Hint = 4,
    Ech = 5,
    Ipv6Hint = 6,
    DohPath = 7,
    Unknown = 65535,

    pub static fn fromU16(v: u16): SvcParamKey {
        return switch (v) {
            0 => .Mandatory,
            1 => .Alpn,
            2 => .NoDefaultAlpn,
            3 => .Port,
            4 => .Ipv4Hint,
            5 => .Ech,
            6 => .Ipv6Hint,
            7 => .DohPath,
            else => .Unknown,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Mandatory => "mandatory",
            .Alpn => "alpn",
            .NoDefaultAlpn => "no-default-alpn",
            .Port => "port",
            .Ipv4Hint => "ipv4hint",
            .Ech => "ech",
            .Ipv6Hint => "ipv6hint",
            .DohPath => "dohpath",
            .Unknown => "unknown",
        };
    }
}

pub struct SvcParam {
    key_raw: u16 = 0,
    key: SvcParamKey = .Unknown,
    value: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, key: SvcParamKey, val: []const u8): SvcParam! {
        return SvcParam{
            key_raw: @intFromEnum(key),
            key: key,
            value: unsafe { alloc.dupe(u8, val) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
    }
}

/// RFC 9460 SVCB / HTTPS RDATA (AliasMode when priority == 0, ServiceMode when priority > 0).
pub struct RDataSVCB {
    priority: u16 = 1,
    target_name: []u8 = [],
    params: std.ArrayList(SvcParam) = std.ArrayList(SvcParam).empty,

    pub static fn init(alloc: std.mem.Allocator, priority: u16, target: []const u8): RDataSVCB! {
        return RDataSVCB{
            priority: priority,
            target_name: normalizeDnsName(alloc, target)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target_name.len > 0) unsafe { alloc.free(_.target_name); }
        for (*p of _.params.items) p.deinit(alloc);
        _.params.deinit(alloc);
    }

    pub fn isAliasMode(): bool { return _.priority == 0; }
    pub fn isServiceMode(): bool { return _.priority > 0; }

    pub fn addParam(*_, alloc: std.mem.Allocator, key: SvcParamKey, val: []const u8): !void {
        _.params.append(alloc, SvcParam.init(alloc, key, val)?)?;
    }

    pub fn addPortParam(*_, alloc: std.mem.Allocator, port: u16): !void {
        const b: [2]u8 = [@truncate(port >> 8), @truncate(port & 0xff)];
        _.addParam(alloc, .Port, &b)?;
    }

    pub fn getPort(): u16? {
        for (p of _.params.items) {
            if (p.key == .Port && p.value.len == 2) {
                return readU16Be(p.value, 0);
            }
        }
        return null;
    }

    pub fn encode(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        writeU16Be(&buf, alloc, _.priority)?;
        encodeDnsName(&buf, alloc, _.target_name)?;
        for (p of _.params.items) {
            writeU16Be(&buf, alloc, p.key_raw)?;
            writeU16Be(&buf, alloc, @intCast(p.value.len))?;
            buf.appendSlice(alloc, p.value)?;
        }
        return buf.toOwnedSlice(alloc);
    }

    pub static fn decode(alloc: std.mem.Allocator, rdata: []const u8): RDataSVCB! {
        if (rdata.len < 3) return DnsNetErr.MessageTooShort;
        const prio = readU16Be(rdata, 0);
        let pos: usize = 2;
        const tgt = decodeDnsName(alloc, rdata, &pos)?;
        let out = RDataSVCB{ priority: prio, target_name: tgt };
        errdefer out.deinit(alloc);

        while (pos + 4 <= rdata.len) {
            const k = readU16Be(rdata, pos);
            const vlen: usize = readU16Be(rdata, pos + 2);
            pos += 4;
            if (pos + vlen > rdata.len) return DnsNetErr.MessageTooShort;
            out.params.append(alloc, SvcParam{
                key_raw: k,
                key: SvcParamKey.fromU16(k),
                value: unsafe { alloc.dupe(u8, rdata[pos .. pos + vlen]) }?,
            })?;
            pos += vlen;
        }
        return out;
    }
}
