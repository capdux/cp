// packages/soup3/src/message_body.cp — MessageBody, MessageMetrics, Multipart, ContentSniffer & ContentDecoder

const std = @import("std");
import { MessageHeadersType, SoupErr } from "./enums_flags.cp";
import { appendSlice } from "./uri_functions.cp";
import { MessageHeaders } from "./message_headers.cp";

pub struct MessageBody {
    pub data: []u8;
    pub len: usize;
    pub cap: usize;
    pub allocator: std.mem.Allocator;
    pub accumulate: bool;
    pub completed: bool;

    pub static fn init(allocator: std.mem.Allocator): MessageBody {
        return MessageBody {
            data: &.{},
            len: 0,
            cap: 0,
            allocator: allocator,
            accumulate: true,
            completed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.cap > 0) {
            unsafe { _.allocator.free(_.data); }
        }
        _.data = &.{};
        _.len = 0;
        _.cap = 0;
    }

    pub fn setAccumulate(*_, acc: bool) {
        _.accumulate = acc;
    }

    pub fn getAccumulate(): bool {
        return _.accumulate;
    }

    pub fn truncate(*_) {
        _.len = 0;
        _.completed = false;
    }

    pub fn complete(*_) {
        _.completed = true;
    }

    pub fn append(*_, chunk: []const u8): !void {
        if (!_.accumulate || chunk.len == 0) { return; }
        const needed = _.len + chunk.len;
        if (needed > _.cap) {
            let new_cap = if (_.cap == 0) @as(usize, 256) else _.cap * 2;
            while (new_cap < needed) { new_cap = new_cap * 2; }
            let new_buf = try unsafe { _.allocator.alloc(u8, new_cap) };
            if (_.len > 0) {
                @memcpy(new_buf[0.._.len], _.data[0.._.len]);
            }
            if (_.cap > 0) {
                unsafe { _.allocator.free(_.data); }
            }
            _.data = new_buf;
            _.cap = new_cap;
        }
        @memcpy(_.data[_.len..(needed)], chunk);
        _.len = needed;
    }

    pub fn flatten(): []const u8 {
        return _.data[0.._.len];
    }

    pub fn getChunk(offset: usize, max_len: usize): []const u8 {
        if (offset >= _.len) { return ""; }
        const avail = _.len - offset;
        const n = if (max_len < avail) max_len else avail;
        return _.data[offset..(offset + n)];
    }

    pub fn length(): usize {
        return _.len;
    }
}

pub struct MessageMetrics {
    pub fetch_start: u64;
    pub dns_start: u64;
    pub dns_end: u64;
    pub connect_start: u64;
    pub connect_end: u64;
    pub tls_start: u64;
    pub request_start: u64;
    pub response_start: u64;
    pub response_end: u64;
    pub request_header_bytes_sent: u64;
    pub request_body_bytes_sent: u64;
    pub request_body_size: u64;
    pub response_header_bytes_received: u64;
    pub response_body_bytes_received: u64;
    pub response_body_size: u64;

    pub static fn init(): MessageMetrics {
        return MessageMetrics {
            fetch_start: 0,
            dns_start: 0,
            dns_end: 0,
            connect_start: 0,
            connect_end: 0,
            tls_start: 0,
            request_start: 0,
            response_start: 0,
            response_end: 0,
            request_header_bytes_sent: 0,
            request_body_bytes_sent: 0,
            request_body_size: 0,
            response_header_bytes_received: 0,
            response_body_bytes_received: 0,
            response_body_size: 0,
        };
    }

    pub fn totalDurationUs(): u64 {
        if (_.response_end >= _.fetch_start) {
            return _.response_end - _.fetch_start;
        }
        return 0;
    }

    pub fn dnsDurationUs(): u64 {
        if (_.dns_end >= _.dns_start) { return _.dns_end - _.dns_start; }
        return 0;
    }

    pub fn connectDurationUs(): u64 {
        if (_.connect_end >= _.connect_start) { return _.connect_end - _.connect_start; }
        return 0;
    }

    pub fn ttfbUs(): u64 {
        if (_.response_start >= _.request_start) { return _.response_start - _.request_start; }
        return 0;
    }
}

pub const MAX_MULTIPART_PARTS: usize = 32;

pub struct MultipartPart {
    pub headers: MessageHeaders;
    pub body: []const u8;

    pub static fn init(): MultipartPart {
        return MultipartPart {
            headers: MessageHeaders.init(MessageHeadersType.Multipart),
            body: "",
        };
    }
}

pub struct Multipart {
    pub mime_type: []const u8;
    pub boundary: []const u8;
    pub parts: [MAX_MULTIPART_PARTS]MultipartPart;
    pub part_count: usize;

    pub static fn init(mime_type: []const u8, boundary: []const u8): Multipart {
        let mp = Multipart {
            mime_type: mime_type,
            boundary: if (boundary.len > 0) boundary else "----Soup3Boundary7MA4YWxkTrZu0gW",
            parts: undefined,
            part_count: 0,
        };
        let i: usize = 0;
        while (i < MAX_MULTIPART_PARTS) {
            mp.parts[i] = MultipartPart.init();
            i = i + 1;
        }
        return mp;
    }

    pub fn getLength(): usize {
        return _.part_count;
    }

    pub fn appendPart(*_, hdrs: MessageHeaders, body: []const u8): !void {
        if (_.part_count >= MAX_MULTIPART_PARTS) { return SoupErr.CapacityExceeded; }
        _.parts[_.part_count] = MultipartPart { headers: hdrs, body: body };
        _.part_count = _.part_count + 1;
    }

    pub fn appendFormString(*_, control_name: []const u8, data: []const u8, disp_buf: []u8): !void {
        let hdrs = MessageHeaders.init(MessageHeadersType.Multipart);
        const disp = std.fmt.bufPrint(disp_buf, "form-data; name=\"{s}\"", .{control_name}) catch return SoupErr.InvalidMultipart;
        try hdrs.setHeader("Content-Disposition", disp);
        try _.appendPart(hdrs, data);
    }

    pub fn appendFormFile(
        *_,
        control_name: []const u8,
        filename: []const u8,
        content_type: []const u8,
        data: []const u8,
        disp_buf: []u8,
    ): !void {
        let hdrs = MessageHeaders.init(MessageHeadersType.Multipart);
        const disp = std.fmt.bufPrint(
            disp_buf,
            "form-data; name=\"{s}\"; filename=\"{s}\"",
            .{ control_name, filename },
        ) catch return SoupErr.InvalidMultipart;
        try hdrs.setHeader("Content-Disposition", disp);
        if (content_type.len > 0) {
            try hdrs.setHeader("Content-Type", content_type);
        }
        try _.appendPart(hdrs, data);
    }

    pub fn getPart(idx: usize): (MultipartPart)? {
        if (idx >= _.part_count) { return null; }
        return _.parts[idx];
    }

    pub fn serialize(allocator: std.mem.Allocator): ![]u8 {
        let body = MessageBody.init(allocator);
        let hbuf: [2048]u8 = std.mem.zeroes([2048]u8);
        let i: usize = 0;
        while (i < _.part_count) {
            try body.append("--");
            try body.append(_.boundary);
            try body.append("\r\n");
            const hstr = _.parts[i].headers.serialize(hbuf[0..]);
            try body.append(hstr);
            try body.append("\r\n");
            try body.append(_.parts[i].body);
            try body.append("\r\n");
            i = i + 1;
        }
        try body.append("--");
        try body.append(_.boundary);
        try body.append("--\r\n");
        let out = try unsafe { allocator.alloc(u8, body.len) };
        @memcpy(out, body.flatten());
        body.deinit();
        return out;
    }

    pub static fn parse(boundary: []const u8, raw_body: []const u8): !Multipart {
        if (boundary.len == 0) { return SoupErr.InvalidMultipart; }
        let mp = Multipart.init("multipart/form-data", boundary);
        let delim_buf: [128]u8 = std.mem.zeroes([128]u8);
        const delim = std.fmt.bufPrint(delim_buf[0..], "--{s}", .{boundary}) catch return SoupErr.InvalidMultipart;

        let pos: usize = 0;
        while (pos < raw_body.len) {
            const found = std.mem.indexOfPos(u8, raw_body, pos, delim) orelse break;
            const after = found + delim.len;
            if (after + 2 <= raw_body.len && raw_body[after] == '-' && raw_body[after + 1] == '-') {
                break;
            }
            let part_start = after;
            if (part_start + 2 <= raw_body.len && raw_body[part_start] == '\r' && raw_body[part_start + 1] == '\n') {
                part_start = part_start + 2;
            } else if (part_start < raw_body.len && raw_body[part_start] == '\n') {
                part_start = part_start + 1;
            }
            const next_delim = std.mem.indexOfPos(u8, raw_body, part_start, delim) orelse raw_body.len;
            let part_end = next_delim;
            if (part_end >= 2 && raw_body[part_end - 2] == '\r' && raw_body[part_end - 1] == '\n') {
                part_end = part_end - 2;
            } else if (part_end >= 1 && raw_body[part_end - 1] == '\n') {
                part_end = part_end - 1;
            }
            const slice = raw_body[part_start..part_end];
            let hdrs = MessageHeaders.init(MessageHeadersType.Multipart);
            let pbody: []const u8 = slice;
            if (sep := std.mem.indexOf(u8, slice, "\r\n\r\n")) {
                try hdrs.parseHeaderBlock(slice[0..sep]);
                pbody = slice[(sep + 4)..];
            } else if (sep2 := std.mem.indexOf(u8, slice, "\n\n")) {
                try hdrs.parseHeaderBlock(slice[0..sep2]);
                pbody = slice[(sep2 + 2)..];
            }
            try mp.appendPart(hdrs, pbody);
            pos = next_delim;
        }
        return mp;
    }
}

// WHATWG / libsoup3 ContentSniffer
pub struct ContentSniffer {
    pub enabled: bool;

    pub static fn init(): ContentSniffer {
        return ContentSniffer { enabled: true };
    }

    pub fn sniff(declared_type: []const u8, payload: []const u8): []const u8 {
        if (!_.enabled) {
            return if (declared_type.len > 0) declared_type else "application/octet-stream";
        }
        if (declared_type.len > 0
            && !std.ascii.eqlIgnoreCase(declared_type, "application/octet-stream")
            && !std.ascii.eqlIgnoreCase(declared_type, "unknown/unknown")
            && !std.ascii.eqlIgnoreCase(declared_type, "application/unknown")
            && !std.ascii.eqlIgnoreCase(declared_type, "*/*"))
        {
            return declared_type;
        }
        if (payload.len >= 8 && payload[0] == 0x89 && payload[1] == 'P' && payload[2] == 'N' && payload[3] == 'G') {
            return "image/png";
        }
        if (payload.len >= 3 && payload[0] == 0xFF && payload[1] == 0xD8 && payload[2] == 0xFF) {
            return "image/jpeg";
        }
        if (payload.len >= 6 && (std.mem.startsWith(u8, payload, "GIF87a") || std.mem.startsWith(u8, payload, "GIF89a"))) {
            return "image/gif";
        }
        if (payload.len >= 12 && std.mem.startsWith(u8, payload, "RIFF") && std.mem.eql(u8, payload[8..12], "WEBP")) {
            return "image/webp";
        }
        if (payload.len >= 5 && std.mem.startsWith(u8, payload, "%PDF-")) {
            return "application/pdf";
        }
        if (payload.len >= 4 && payload[0] == 0x50 && payload[1] == 0x4B && payload[2] == 0x03 && payload[3] == 0x04) {
            return "application/zip";
        }
        if (payload.len >= 2 && payload[0] == 0x1F && payload[1] == 0x8B) {
            return "application/gzip";
        }
        const trimmed = std.mem.trimStart(u8, payload, " \t\r\n");
        if (trimmed.len >= 5) {
            if (std.ascii.startsWithIgnoreCase(trimmed, "<!doctype html")
                || std.ascii.startsWithIgnoreCase(trimmed, "<html")
                || std.ascii.startsWithIgnoreCase(trimmed, "<head")
                || std.ascii.startsWithIgnoreCase(trimmed, "<body"))
            {
                return "text/html";
            }
            if (std.ascii.startsWithIgnoreCase(trimmed, "<?xml")) {
                return "application/xml";
            }
        }
        if (trimmed.len >= 2 && (trimmed[0] == '{' || trimmed[0] == '[')) {
            return "application/json";
        }
        if (isMostlyText(payload)) {
            return "text/plain";
        }
        return "application/octet-stream";
    }
}

pub fn isMostlyText(data: []const u8): bool {
    if (data.len == 0) { return true; }
    const check_len = if (data.len < 512) data.len else 512;
    let i: usize = 0;
    while (i < check_len) {
        const b = data[i];
        if (b == 0 || (b < 0x09) || (b > 0x0D && b < 0x20 && b != 0x1B)) {
            return false;
        }
        i = i + 1;
    }
    return true;
}

pub struct ContentDecoder {
    pub accept_gzip: bool;
    pub accept_deflate: bool;
    pub accept_br: bool;

    pub static fn init(): ContentDecoder {
        return ContentDecoder { accept_gzip: true, accept_deflate: true, accept_br: true };
    }

    pub fn acceptEncodingHeader(): []const u8 {
        if (_.accept_gzip && _.accept_deflate && _.accept_br) { return "gzip, deflate, br"; }
        if (_.accept_gzip && _.accept_deflate) { return "gzip, deflate"; }
        if (_.accept_gzip) { return "gzip"; }
        return "identity";
    }

    pub fn supportsEncoding(enc: []const u8): bool {
        if (std.ascii.eqlIgnoreCase(enc, "identity")) { return true; }
        if (std.ascii.eqlIgnoreCase(enc, "gzip")) { return _.accept_gzip; }
        if (std.ascii.eqlIgnoreCase(enc, "deflate")) { return _.accept_deflate; }
        if (std.ascii.eqlIgnoreCase(enc, "br")) { return _.accept_br; }
        return false;
    }
}
