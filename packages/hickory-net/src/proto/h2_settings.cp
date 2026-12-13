// RFC 9113 HTTP/2 SETTINGS frame parameters and DoH flow-control window manager.

const std = @import("std");
import { writeU16Be, writeU32Be, readU16Be, readU32Be } from "../wire_dns.cp";
import { DnsNetErr } from "../error.cp";

pub const H2_SETTING_HEADER_TABLE_SIZE: u16 = 0x1;
pub const H2_SETTING_ENABLE_PUSH: u16 = 0x2;
pub const H2_SETTING_MAX_CONCURRENT_STREAMS: u16 = 0x3;
pub const H2_SETTING_INITIAL_WINDOW_SIZE: u16 = 0x4;
pub const H2_SETTING_MAX_FRAME_SIZE: u16 = 0x5;

pub struct H2DohSettings {
    header_table_size: u32 = 4096,
    enable_push: bool = false,
    max_concurrent_streams: u32 = 100,
    initial_window_size: u32 = 65535,
    max_frame_size: u32 = 16384,

    pub static fn defaultDoh(): H2DohSettings { return H2DohSettings{}; }

    pub fn encodePayload(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        writeU16Be(&buf, alloc, H2_SETTING_ENABLE_PUSH)?;
        writeU32Be(&buf, alloc, if (_.enable_push) 1 else 0)?;
        writeU16Be(&buf, alloc, H2_SETTING_MAX_CONCURRENT_STREAMS)?;
        writeU32Be(&buf, alloc, _.max_concurrent_streams)?;
        writeU16Be(&buf, alloc, H2_SETTING_INITIAL_WINDOW_SIZE)?;
        writeU32Be(&buf, alloc, _.initial_window_size)?;
        writeU16Be(&buf, alloc, H2_SETTING_MAX_FRAME_SIZE)?;
        writeU32Be(&buf, alloc, _.max_frame_size)?;
        return buf.toOwnedSlice(alloc);
    }

    pub static fn decodePayload(data: []const u8): H2DohSettings! {
        if ((data.len % 6) != 0) return DnsNetErr.InvalidHttpHeader;
        let out = H2DohSettings.defaultDoh();
        let pos: usize = 0;
        while (pos + 6 <= data.len) : (pos += 6) {
            const id = readU16Be(data, pos);
            const val = readU32Be(data, pos + 2);
            switch (id) {
                H2_SETTING_HEADER_TABLE_SIZE => { out.header_table_size = val; },
                H2_SETTING_ENABLE_PUSH => { out.enable_push = (val != 0); },
                H2_SETTING_MAX_CONCURRENT_STREAMS => { out.max_concurrent_streams = val; },
                H2_SETTING_INITIAL_WINDOW_SIZE => { out.initial_window_size = val; },
                H2_SETTING_MAX_FRAME_SIZE => { out.max_frame_size = val; },
                else => {},
            }
        }
        return out;
    }
}
