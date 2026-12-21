// RFC 1035 SOA & TXT RDATA codecs and RFC 2308 negative caching TTL computation.

const std = @import("std");
import { DnsNetErr } from "./error.cp";
import {
    encodeDnsName, decodeDnsName, normalizeDnsName, writeU32Be, readU32Be,
} from "./wire_dns.cp";

/// RFC 1035 Section 3.3.13 SOA (Start of Authority) RDATA.
pub struct RDataSOA {
    mname: []u8 = [],
    rname: []u8 = [],
    serial: u32 = 1,
    refresh: i32 = 7200,
    retry: i32 = 900,
    expire: i32 = 1209600,
    minimum: u32 = 300,

    pub static fn init(
        alloc: std.mem.Allocator,
        mname: []const u8,
        rname: []const u8,
        serial: u32,
        refresh: i32,
        retry: i32,
        expire: i32,
        minimum: u32,
    ): RDataSOA! {
        const mn = normalizeDnsName(alloc, mname)?;
        errdefer { unsafe { alloc.free(mn); } }
        return RDataSOA{
            mname: mn,
            rname: normalizeDnsName(alloc, rname)?,
            serial: serial,
            refresh: refresh,
            retry: retry,
            expire: expire,
            minimum: minimum,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.mname.len > 0) unsafe { alloc.free(_.mname); }
        if (_.rname.len > 0) unsafe { alloc.free(_.rname); }
    }

    /// RFC 2308 Section 5 negative caching TTL = `min(soa_record_ttl, soa.minimum)`.
    pub fn negativeCacheTtl(soa_record_ttl: u32): u32 {
        return if (soa_record_ttl < _.minimum) soa_record_ttl else _.minimum;
    }

    pub fn encode(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        encodeDnsName(&buf, alloc, _.mname)?;
        encodeDnsName(&buf, alloc, _.rname)?;
        writeU32Be(&buf, alloc, _.serial)?;
        writeU32Be(&buf, alloc, @bitCast(_.refresh))?;
        writeU32Be(&buf, alloc, @bitCast(_.retry))?;
        writeU32Be(&buf, alloc, @bitCast(_.expire))?;
        writeU32Be(&buf, alloc, _.minimum)?;
        return buf.toOwnedSlice(alloc);
    }

    pub static fn decode(alloc: std.mem.Allocator, rdata: []const u8): RDataSOA! {
        let pos: usize = 0;
        const mn = decodeDnsName(alloc, rdata, &pos)?;
        errdefer { unsafe { alloc.free(mn); } }
        const rn = decodeDnsName(alloc, rdata, &pos)?;
        errdefer { unsafe { alloc.free(rn); } }
        if (pos + 20 > rdata.len) return DnsNetErr.MessageTooShort;
        return RDataSOA{
            mname: mn,
            rname: rn,
            serial: readU32Be(rdata, pos),
            refresh: @bitCast(readU32Be(rdata, pos + 4)),
            retry: @bitCast(readU32Be(rdata, pos + 8)),
            expire: @bitCast(readU32Be(rdata, pos + 12)),
            minimum: readU32Be(rdata, pos + 16),
        };
    }
}

/// RFC 1035 Section 3.3.14 TXT RDATA supporting multiple <=255-byte character strings.
pub struct RDataTXT {
    strings: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn init(): RDataTXT { return RDataTXT{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.strings.items) unsafe { alloc.free(s); }
        _.strings.deinit(alloc);
    }

    pub fn addString(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        // Split strings > 255 bytes into valid RFC 1035 chunks
        if (text.len == 0) {
            _.strings.append(alloc, unsafe { alloc.dupe(u8, "") }?)?;
            return;
        }
        let pos: usize = 0;
        while (pos < text.len) {
            const chunk_len = if (text.len - pos > 255) 255 else text.len - pos;
            _.strings.append(alloc, unsafe { alloc.dupe(u8, text[pos .. pos + chunk_len]) }?)?;
            pos += chunk_len;
        }
    }

    pub fn encode(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        for (s of _.strings.items) {
            buf.append(alloc, @intCast(s.len))?;
            buf.appendSlice(alloc, s)?;
        }
        return buf.toOwnedSlice(alloc);
    }

    pub static fn decode(alloc: std.mem.Allocator, rdata: []const u8): RDataTXT! {
        let txt = RDataTXT.init();
        errdefer txt.deinit(alloc);
        let pos: usize = 0;
        while (pos < rdata.len) {
            const len: usize = rdata[pos];
            pos += 1;
            if (pos + len > rdata.len) return DnsNetErr.MessageTooShort;
            txt.strings.append(alloc, unsafe { alloc.dupe(u8, rdata[pos .. pos + len]) }?)?;
            pos += len;
        }
        return txt;
    }

    pub fn joinText(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        for (s of _.strings.items) out.appendSlice(alloc, s)?;
        return out.toOwnedSlice(alloc);
    }
}
