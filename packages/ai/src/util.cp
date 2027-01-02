// Core utilities for AI SDK (1:1 port of ai@7.1.1 src/util/*).
// Includes ID generation, Base64/UTF-8, data URLs, media-type detection,
// SSE parser/formatter, stream buffers/controllers, header normalization,
// token estimation, URL utilities, and timing helpers.

import { strEq, startsWith, endsWith } from "cap:ascii";
export { startsWith, endsWith } from "cap:ascii";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub const DEFAULT_ID_ALPHABET: string = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
pub const DEFAULT_ID_SIZE: usize = 16;

// ============================================================================
// ID Generation (createIdGenerator / generateId)
// ============================================================================

pub struct IdGeneratorOptions {
    prefix: string = "",
    separator: string = "-",
    size: usize = DEFAULT_ID_SIZE,
    alphabet: string = DEFAULT_ID_ALPHABET,
    seed: u64? = null,
}

pub struct IdGenerator {
    prefix: string = "",
    separator: string = "-",
    size: usize = DEFAULT_ID_SIZE,
    alphabet: string = DEFAULT_ID_ALPHABET,
    state: u64 = 0x9E3779B97F4A7C15,
    counter: u64 = 0,

    pub static fn init(opts: IdGeneratorOptions): IdGenerator {
        let initial_state: u64 = 0x9E3779B97F4A7C15;
        if (s := opts.seed) {
            initial_state = if (s == 0) 0x9E3779B97F4A7C15 else s;
        } else {
            let ts: i128 = currentTimeNs();
            let raw: u64 = @truncate(@as(u128, @bitCast(ts)));
            initial_state = if (raw == 0) 0x9E3779B97F4A7C15 else raw;
        }
        return IdGenerator{
            prefix: opts.prefix,
            separator: opts.separator,
            size: if (opts.size == 0) DEFAULT_ID_SIZE else opts.size,
            alphabet: if (opts.alphabet.len == 0) DEFAULT_ID_ALPHABET else opts.alphabet,
            state: initial_state,
            counter: 0,
        };
    }

    pub fn nextU64(*_): u64 {
        _.counter += 1;
        let x: u64 = _.state ^ (_.counter *% 0xBF58476D1CE4E5B9);
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        _.state = x;
        return x *% 0x2545F4914F6CDD1D;
    }

    pub fn next(*_, allocator: std.mem.Allocator): !string {
        let total_len: usize = _.size;
        if (_.prefix.len > 0) {
            total_len += _.prefix.len + _.separator.len;
        }
        let buf = try unsafe { allocator.alloc(u8, total_len) };
        let pos: usize = 0;
        if (_.prefix.len > 0) {
            @memcpy(buf[pos .. pos + _.prefix.len], _.prefix);
            pos += _.prefix.len;
            if (_.separator.len > 0) {
                @memcpy(buf[pos .. pos + _.separator.len], _.separator);
                pos += _.separator.len;
            }
        }
        let alpha_len: u64 = @intCast(_.alphabet.len);
        let i: usize = 0;
        while (i < _.size) {
            let r: u64 = _.nextU64();
            let idx: usize = @intCast(r % alpha_len);
            buf[pos + i] = _.alphabet[idx];
            i += 1;
        }
        return buf;
    }
}

pub fn createIdGenerator(opts: IdGeneratorOptions): IdGenerator {
    return IdGenerator.init(opts);
}

let g_id_counter: u64 = 1;

pub fn generateId(allocator: std.mem.Allocator): !string {
    g_id_counter +%= 1;
    let ts: i128 = currentTimeNs();
    let seed: u64 = @truncate(@as(u128, @bitCast(ts)));
    let gen = IdGenerator.init(IdGeneratorOptions{
        size: DEFAULT_ID_SIZE,
        seed: seed ^ (g_id_counter *% 0x9E3779B97F4A7C15),
    });
    return try gen.next(allocator);
}

pub fn generatePrefixedId(allocator: std.mem.Allocator, prefix: string, size: usize): !string {
    g_id_counter +%= 1;
    let ts: i128 = currentTimeNs();
    let seed: u64 = @truncate(@as(u128, @bitCast(ts)));
    let gen = IdGenerator.init(IdGeneratorOptions{
        prefix: prefix,
        separator: "-",
        size: if (size == 0) DEFAULT_ID_SIZE else size,
        seed: seed ^ (g_id_counter *% 0x9E3779B97F4A7C15),
    });
    return try gen.next(allocator);
}

pub fn generateUuidV4(allocator: std.mem.Allocator, seed_opt: u64?): !string {
    let gen = IdGenerator.init(IdGeneratorOptions{ seed: seed_opt });
    let bytes: [16]u8 = undefined;
    let a = gen.nextU64();
    let b = gen.nextU64();
    std.mem.writeInt(u64, bytes[0..8], a, .big);
    std.mem.writeInt(u64, bytes[8..16], b, .big);
    bytes[6] = (bytes[6] & 0x0F) | 0x40;
    bytes[8] = (bytes[8] & 0x3F) | 0x80;
    return try std.fmt.allocPrint(
        allocator,
        "{x:0>2}{x:0>2}{x:0>2}{x:0>2}-{x:0>2}{x:0>2}-{x:0>2}{x:0>2}-{x:0>2}{x:0>2}-{x:0>2}{x:0>2}{x:0>2}{x:0>2}{x:0>2}{x:0>2}",
        .{
            bytes[0], bytes[1], bytes[2], bytes[3],
            bytes[4], bytes[5], bytes[6], bytes[7],
            bytes[8], bytes[9], bytes[10], bytes[11],
            bytes[12], bytes[13], bytes[14], bytes[15],
        }
    );
}

// ============================================================================
// Base64 & Data URL Utilities
// ============================================================================

const B64_STD: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const B64_URL: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

pub fn encodeBase64(allocator: std.mem.Allocator, input: []const u8): !string {
    return try encodeBase64WithAlphabet(allocator, input, B64_STD, true);
}

pub fn encodeBase64Url(allocator: std.mem.Allocator, input: []const u8): !string {
    return try encodeBase64WithAlphabet(allocator, input, B64_URL, false);
}

fn encodeBase64WithAlphabet(
    allocator: std.mem.Allocator,
    input: []const u8,
    alphabet: string,
    pad: bool
): !string {
    if (input.len == 0) return try unsafe { allocator.dupe(u8, "") };
    let full_groups = input.len / 3;
    let rem = input.len % 3;
    let out_len = full_groups * 4;
    if (rem == 1) {
        out_len += if (pad) @as(usize, 4) else @as(usize, 2);
    } else if (rem == 2) {
        out_len += if (pad) @as(usize, 4) else @as(usize, 3);
    }
    let out = try unsafe { allocator.alloc(u8, out_len) };
    let in_idx: usize = 0;
    let out_idx: usize = 0;
    while (in_idx + 3 <= input.len) {
        let b0: u32 = input[in_idx];
        let b1: u32 = input[in_idx + 1];
        let b2: u32 = input[in_idx + 2];
        let triple: u32 = (b0 << 16) | (b1 << 8) | b2;
        out[out_idx] = alphabet[(triple >> 18) & 0x3F];
        out[out_idx + 1] = alphabet[(triple >> 12) & 0x3F];
        out[out_idx + 2] = alphabet[(triple >> 6) & 0x3F];
        out[out_idx + 3] = alphabet[triple & 0x3F];
        in_idx += 3;
        out_idx += 4;
    }
    if (rem == 1) {
        let b0: u32 = input[in_idx];
        out[out_idx] = alphabet[(b0 >> 2) & 0x3F];
        out[out_idx + 1] = alphabet[(b0 << 4) & 0x3F];
        if (pad) {
            out[out_idx + 2] = '=';
            out[out_idx + 3] = '=';
        }
    } else if (rem == 2) {
        let b0: u32 = input[in_idx];
        let b1: u32 = input[in_idx + 1];
        out[out_idx] = alphabet[(b0 >> 2) & 0x3F];
        out[out_idx + 1] = alphabet[((b0 << 4) | (b1 >> 4)) & 0x3F];
        out[out_idx + 2] = alphabet[(b1 << 2) & 0x3F];
        if (pad) {
            out[out_idx + 3] = '=';
        }
    }
    return out;
}

fn decodeB64Char(c: u8): u8? {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return null;
}

pub fn decodeBase64(allocator: std.mem.Allocator, input: string): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let quad: [4]u8 = [0, 0, 0, 0];
    let q_len: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        let c = input[i];
        i += 1;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        if (c == '=') break;
        if (v := decodeB64Char(c)) {
            quad[q_len] = v;
            q_len += 1;
            if (q_len == 4) {
                try out.appendByte((quad[0] << 2) | (quad[1] >> 4));
                try out.appendByte((quad[1] << 4) | (quad[2] >> 2));
                try out.appendByte((quad[2] << 6) | quad[3]);
                q_len = 0;
            }
        } else {
            return error.InvalidBase64;
        }
    }
    if (q_len == 2) {
        try out.appendByte((quad[0] << 2) | (quad[1] >> 4));
    } else if (q_len == 3) {
        try out.appendByte((quad[0] << 2) | (quad[1] >> 4));
        try out.appendByte((quad[1] << 4) | (quad[2] >> 2));
    } else if (q_len == 1) {
        return error.InvalidBase64;
    }
    return try out.toOwnedSlice();
}

pub fn isValidBase64(input: string): bool {
    let valid_chars: usize = 0;
    let seen_pad: bool = false;
    for (c of input) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        if (c == '=') {
            seen_pad = true;
            continue;
        }
        if (seen_pad) return false;
        if (decodeB64Char(c) == null) return false;
        valid_chars += 1;
    }
    return valid_chars % 4 != 1;
}

pub struct ParsedDataUrl {
    media_type: string = "application/octet-stream",
    is_base64: bool = false,
    data: string = "",
}

pub fn parseDataUrl(url: string): ParsedDataUrl? {
    if (!startsWith(url, "data:")) return null;
    let rest = url[5..];
    let comma_idx = indexOfChar(rest, ',');
    if (comma_idx == null) return null;
    let ci = comma_idx.?;
    let header = rest[0..ci];
    let payload = rest[ci + 1 ..];
    let is_b64 = endsWith(header, ";base64");
    let mt = if (is_b64) header[0 .. header.len - 7] else header;
    if (mt.len == 0) mt = "text/plain;charset=US-ASCII";
    return ParsedDataUrl{
        media_type: mt,
        is_base64: is_b64,
        data: payload,
    };
}

pub fn formatDataUrl(
    allocator: std.mem.Allocator,
    media_type: string,
    bytes: []const u8
): !string {
    let b64 = try encodeBase64(allocator, bytes);
    defer { unsafe { allocator.free(b64); } }
    let mt = if (media_type.len > 0) media_type else detectMediaType(bytes);
    return try std.fmt.allocPrint(allocator, "data:{s};base64,{s}", .{ mt, b64 });
}

// ============================================================================
// Media Type Detection (Magic Bytes & Extensions)
// ============================================================================

pub fn detectMediaType(bytes: []const u8): string {
    if (bytes.len >= 8) {
        if (bytes[0] == 0x89 && bytes[1] == 'P' && bytes[2] == 'N' && bytes[3] == 'G' &&
            bytes[4] == 0x0D && bytes[5] == 0x0A && bytes[6] == 0x1A && bytes[7] == 0x0A) {
            return "image/png";
        }
    }
    if (bytes.len >= 3) {
        if (bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF) {
            return "image/jpeg";
        }
    }
    if (bytes.len >= 6) {
        if (bytes[0] == 'G' && bytes[1] == 'I' && bytes[2] == 'F' && bytes[3] == '8' &&
            (bytes[4] == '7' || bytes[4] == '9') && bytes[5] == 'a') {
            return "image/gif";
        }
    }
    if (bytes.len >= 12) {
        if (bytes[0] == 'R' && bytes[1] == 'I' && bytes[2] == 'F' && bytes[3] == 'F' &&
            bytes[8] == 'W' && bytes[9] == 'E' && bytes[10] == 'B' && bytes[11] == 'P') {
            return "image/webp";
        }
        if (bytes[0] == 'R' && bytes[1] == 'I' && bytes[2] == 'F' && bytes[3] == 'F' &&
            bytes[8] == 'W' && bytes[9] == 'A' && bytes[10] == 'V' && bytes[11] == 'E') {
            return "audio/wav";
        }
        if (bytes[4] == 'f' && bytes[5] == 't' && bytes[6] == 'y' && bytes[7] == 'p') {
            return "video/mp4";
        }
    }
    if (bytes.len >= 4) {
        if (bytes[0] == '%' && bytes[1] == 'P' && bytes[2] == 'D' && bytes[3] == 'F') {
            return "application/pdf";
        }
        if (bytes[0] == 'O' && bytes[1] == 'g' && bytes[2] == 'g' && bytes[3] == 'S') {
            return "audio/ogg";
        }
        if (bytes[0] == 'f' && bytes[1] == 'L' && bytes[2] == 'a' && bytes[3] == 'C') {
            return "audio/flac";
        }
        if (bytes[0] == 0x1A && bytes[1] == 0x45 && bytes[2] == 0xDF && bytes[3] == 0xA3) {
            return "video/webm";
        }
    }
    if (bytes.len >= 3) {
        if (bytes[0] == 'I' && bytes[1] == 'D' && bytes[2] == '3') {
            return "audio/mpeg";
        }
    }
    if (bytes.len >= 2) {
        if (bytes[0] == 0xFF && (bytes[1] == 0xFB || bytes[1] == 0xF3 || bytes[1] == 0xF2)) {
            return "audio/mpeg";
        }
        if (bytes[0] == 'B' && bytes[1] == 'M') {
            return "image/bmp";
        }
    }
    return "application/octet-stream";
}

pub fn mediaTypeFromExtension(ext_raw: string): string {
    let ext = if (ext_raw.len > 0 && ext_raw[0] == '.') ext_raw[1..] else ext_raw;
    if (eqlIgnoreCase(ext, "png")) return "image/png";
    if (eqlIgnoreCase(ext, "jpg") || eqlIgnoreCase(ext, "jpeg")) return "image/jpeg";
    if (eqlIgnoreCase(ext, "gif")) return "image/gif";
    if (eqlIgnoreCase(ext, "webp")) return "image/webp";
    if (eqlIgnoreCase(ext, "svg")) return "image/svg+xml";
    if (eqlIgnoreCase(ext, "bmp")) return "image/bmp";
    if (eqlIgnoreCase(ext, "mp3")) return "audio/mpeg";
    if (eqlIgnoreCase(ext, "wav")) return "audio/wav";
    if (eqlIgnoreCase(ext, "ogg")) return "audio/ogg";
    if (eqlIgnoreCase(ext, "opus")) return "audio/opus";
    if (eqlIgnoreCase(ext, "flac")) return "audio/flac";
    if (eqlIgnoreCase(ext, "aac")) return "audio/aac";
    if (eqlIgnoreCase(ext, "m4a")) return "audio/mp4";
    if (eqlIgnoreCase(ext, "mp4")) return "video/mp4";
    if (eqlIgnoreCase(ext, "webm")) return "video/webm";
    if (eqlIgnoreCase(ext, "mov")) return "video/quicktime";
    if (eqlIgnoreCase(ext, "pdf")) return "application/pdf";
    if (eqlIgnoreCase(ext, "json")) return "application/json";
    if (eqlIgnoreCase(ext, "txt")) return "text/plain";
    if (eqlIgnoreCase(ext, "md")) return "text/markdown";
    if (eqlIgnoreCase(ext, "html") || eqlIgnoreCase(ext, "htm")) return "text/html";
    if (eqlIgnoreCase(ext, "csv")) return "text/csv";
    if (eqlIgnoreCase(ext, "xml")) return "application/xml";
    return "application/octet-stream";
}

pub fn extensionFromMediaType(mt: string): string {
    if (eqlIgnoreCase(mt, "image/png")) return "png";
    if (eqlIgnoreCase(mt, "image/jpeg")) return "jpg";
    if (eqlIgnoreCase(mt, "image/gif")) return "gif";
    if (eqlIgnoreCase(mt, "image/webp")) return "webp";
    if (eqlIgnoreCase(mt, "image/svg+xml")) return "svg";
    if (eqlIgnoreCase(mt, "audio/mpeg")) return "mp3";
    if (eqlIgnoreCase(mt, "audio/wav")) return "wav";
    if (eqlIgnoreCase(mt, "audio/ogg")) return "ogg";
    if (eqlIgnoreCase(mt, "audio/opus")) return "opus";
    if (eqlIgnoreCase(mt, "audio/flac")) return "flac";
    if (eqlIgnoreCase(mt, "audio/aac")) return "aac";
    if (eqlIgnoreCase(mt, "video/mp4")) return "mp4";
    if (eqlIgnoreCase(mt, "video/webm")) return "webm";
    if (eqlIgnoreCase(mt, "application/pdf")) return "pdf";
    if (eqlIgnoreCase(mt, "application/json")) return "json";
    if (eqlIgnoreCase(mt, "text/plain")) return "txt";
    if (eqlIgnoreCase(mt, "text/markdown")) return "md";
    return "bin";
}

// ============================================================================
// Server-Sent Events (SSE) Parser & Formatter
// ============================================================================

pub struct SseEvent {
    event: string = "",
    data: string = "",
    id: string = "",
    retry_ms: u64? = null,
}

pub struct SseParser {
    line_buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    cur_event: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    cur_data: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    cur_id: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    cur_retry: u64? = null,
    has_data: bool = false,
    events: ManagedVec<SseEvent> = ManagedVec<SseEvent>.init(std.heap.page_allocator),

    pub static fn init(): SseParser {
        return SseParser{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.line_buf.deinit();
        _.cur_event.deinit();
        _.cur_data.deinit();
        _.cur_id.deinit();
        for (ev of _.events.items) {
            if (ev.event.len > 0) unsafe { allocator.free(ev.event); }
            if (ev.data.len > 0) unsafe { allocator.free(ev.data); }
            if (ev.id.len > 0) unsafe { allocator.free(ev.id); }
        }
        _.events.deinit();
    }

    pub fn feed(*_, allocator: std.mem.Allocator, chunk: string)! {
        if (_.line_buf.capacity() == 0) _.line_buf.alloc = allocator;
        if (_.cur_event.capacity() == 0) _.cur_event.alloc = allocator;
        if (_.cur_data.capacity() == 0) _.cur_data.alloc = allocator;
        if (_.cur_id.capacity() == 0) _.cur_id.alloc = allocator;
        if (_.events.capacity() == 0) _.events.alloc = allocator;
        let i: usize = 0;
        while (i < chunk.len) {
            let c = chunk[i];
            if (c == '\n') {
                let line = _.line_buf.items;
                if (line.len > 0 && line[line.len - 1] == '\r') {
                    line = line[0 .. line.len - 1];
                }
                try _.processLine(allocator, line);
                _.line_buf.clearRetainingCapacity();
            } else {
                try _.line_buf.appendByte(c);
            }
            i += 1;
        }
    }

    pub fn flush(*_, allocator: std.mem.Allocator)! {
        if (_.events.capacity() == 0) _.events.alloc = allocator;
        if (_.line_buf.items.len > 0) {
            let line = _.line_buf.items;
            if (line[line.len - 1] == '\r') {
                line = line[0 .. line.len - 1];
            }
            try _.processLine(allocator, line);
            _.line_buf.clearRetainingCapacity();
        }
        if (_.has_data) {
            try _.dispatchEvent(allocator);
        }
    }

    fn processLine(*_, allocator: std.mem.Allocator, line: string)! {
        if (line.len == 0) {
            if (_.has_data) {
                try _.dispatchEvent(allocator);
            }
            return;
        }
        if (line[0] == ':') {
            return;
        }
        let colon = indexOfChar(line, ':');
        let field: string = line;
        let value: string = "";
        if (ci := colon) {
            field = line[0..ci];
            value = line[ci + 1 ..];
            if (value.len > 0 && value[0] == ' ') {
                value = value[1..];
            }
        }
        if (strEq(field, "data")) {
            if (_.cur_data.capacity() == 0) _.cur_data.alloc = allocator;
            if (_.has_data) {
                try _.cur_data.appendByte('\n');
            }
            try _.cur_data.appendSlice(value);
            _.has_data = true;
        } else if (strEq(field, "event")) {
            if (_.cur_event.capacity() == 0) _.cur_event.alloc = allocator;
            _.cur_event.clearRetainingCapacity();
            try _.cur_event.appendSlice(value);
        } else if (strEq(field, "id")) {
            if (_.cur_id.capacity() == 0) _.cur_id.alloc = allocator;
            _.cur_id.clearRetainingCapacity();
            try _.cur_id.appendSlice(value);
        } else if (strEq(field, "retry")) {
            let parsed = std.fmt.parseInt(u64, value, 10) catch null;
            if (r := parsed) {
                _.cur_retry = r;
            }
        }
    }

    fn dispatchEvent(*_, allocator: std.mem.Allocator)! {
        if (_.events.capacity() == 0) _.events.alloc = allocator;
        let ev_str = if (_.cur_event.items.len > 0) try unsafe { allocator.dupe(u8, _.cur_event.items) } else "";
        let data_str = if (_.cur_data.items.len > 0) try unsafe { allocator.dupe(u8, _.cur_data.items) } else "";
        let id_str = if (_.cur_id.items.len > 0) try unsafe { allocator.dupe(u8, _.cur_id.items) } else "";
        try _.events.push(SseEvent{
            event: ev_str,
            data: data_str,
            id: id_str,
            retry_ms: _.cur_retry,
        });
        _.cur_event.clearRetainingCapacity();
        _.cur_data.clearRetainingCapacity();
        _.cur_id.clearRetainingCapacity();
        _.cur_retry = null;
        _.has_data = false;
    }

    pub fn items(): []const SseEvent {
        return _.events.items;
    }
}

pub fn parseSseStream(allocator: std.mem.Allocator, raw: string): ![]SseEvent {
    let parser = SseParser.init();
    parser.line_buf.alloc = allocator;
    parser.cur_event.alloc = allocator;
    parser.cur_data.alloc = allocator;
    parser.cur_id.alloc = allocator;
    parser.events.alloc = allocator;
    defer {
        parser.line_buf.deinit();
        parser.cur_event.deinit();
        parser.cur_data.deinit();
        parser.cur_id.deinit();
    }
    try parser.feed(allocator, raw);
    try parser.flush(allocator);
    return try parser.events.toOwnedSlice();
}

pub fn formatSseEvent(allocator: std.mem.Allocator, ev: SseEvent): !string {
    let buf = OwnedBytes.init(allocator);
    if (ev.id.len > 0) {
        try buf.appendSlice("id: ");
        try buf.appendSlice(ev.id);
        try buf.appendByte('\n');
    }
    if (ev.event.len > 0) {
        try buf.appendSlice("event: ");
        try buf.appendSlice(ev.event);
        try buf.appendByte('\n');
    }
    if (r := ev.retry_ms) {
        let line = try std.fmt.allocPrint(allocator, "retry: {d}\n", .{r});
        defer { unsafe { allocator.free(line); } }
        try buf.appendSlice(line);
    }
    let start: usize = 0;
    let i: usize = 0;
    while (i <= ev.data.len) {
        if (i == ev.data.len || ev.data[i] == '\n') {
            try buf.appendSlice("data: ");
            try buf.appendSlice(ev.data[start..i]);
            try buf.appendByte('\n');
            start = i + 1;
        }
        i += 1;
    }
    try buf.appendByte('\n');
    return try buf.toOwnedSlice();
}

pub fn formatSseData(allocator: std.mem.Allocator, data: string): !string {
    return try formatSseEvent(allocator, SseEvent{ data: data });
}

pub fn formatSseComment(allocator: std.mem.Allocator, comment: string): !string {
    return try std.fmt.allocPrint(allocator, ": {s}\n\n", .{comment});
}

// ============================================================================
// String Stream Buffer (Async-Iterable / ReadableStream Equivalent)
// ============================================================================

pub struct StringStream {
    chunks: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    cursor: usize = 0,
    closed: bool = false,

    pub static fn init(): StringStream {
        return StringStream{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.chunks.deinit();
    }

    pub fn push(*_, allocator: std.mem.Allocator, chunk: string)! {
        if (_.closed) return error.StreamClosed;
        if (_.chunks.capacity() == 0) _.chunks.alloc = allocator;
        try _.chunks.push(chunk);
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn next(*_): string? {
        if (_.cursor >= _.chunks.items.len) return null;
        let item = _.chunks.items[_.cursor];
        _.cursor += 1;
        return item;
    }

    pub fn reset(*_) {
        _.cursor = 0;
    }

    pub fn len(): usize {
        return _.chunks.items.len;
    }

    pub fn remaining(): usize {
        if (_.cursor >= _.chunks.items.len) return 0;
        return _.chunks.items.len - _.cursor;
    }

    pub fn collectAll(allocator: std.mem.Allocator): !string {
        let buf = OwnedBytes.init(allocator);
        for (c of _.chunks.items) {
            try buf.appendSlice(c);
        }
        return try buf.toOwnedSlice();
    }

    pub fn tee(*_, allocator: std.mem.Allocator): !StringStream {
        let copy = StringStream.init();
        copy.chunks.alloc = allocator;
        errdefer copy.deinit(allocator);
        for (c of _.chunks.items) {
            try copy.chunks.push(c);
        }
        copy.cursor = _.cursor;
        copy.closed = _.closed;
        return copy;
    }
}

// ============================================================================
// Header Normalization & Combination (combineHeaders)
// ============================================================================

pub struct HeaderPair {
    name: string,
    value: string,
}

pub struct HeadersMap {
    entries: ManagedVec<HeaderPair> = ManagedVec<HeaderPair>.init(std.heap.page_allocator),

    pub static fn init(): HeadersMap {
        return HeadersMap{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    pub fn set(*_, allocator: std.mem.Allocator, name: string, value: string)! {
        if (_.entries.capacity() == 0) _.entries.alloc = allocator;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (eqlIgnoreCase(_.entries.items[i].name, name)) {
                _.entries.items[i].value = value;
                return;
            }
            i += 1;
        }
        try _.entries.push(HeaderPair{ name: name, value: value });
    }

    pub fn get(name: string): string? {
        for (e of _.entries.items) {
            if (eqlIgnoreCase(e.name, name)) return e.value;
        }
        return null;
    }

    pub fn has(name: string): bool {
        return _.get(name) != null;
    }

    pub fn delete(*_, name: string): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (eqlIgnoreCase(_.entries.items[i].name, name)) {
                * = _.entries.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn items(): []const HeaderPair {
        return _.entries.items;
    }
}

pub fn combineHeaders(
    allocator: std.mem.Allocator,
    base: []const HeaderPair,
    override_headers: []const HeaderPair
): !HeadersMap {
    let map = HeadersMap.init();
    errdefer map.deinit(allocator);
    for (h of base) {
        if (h.value.len > 0) {
            try map.set(allocator, h.name, h.value);
        }
    }
    for (h of override_headers) {
        if (h.value.len > 0) {
            try map.set(allocator, h.name, h.value);
        }
    }
    return map;
}

// ============================================================================
// Token Estimation & Text Helpers
// ============================================================================

pub fn estimateTokens(text: string): u64 {
    if (text.len == 0) return 0;
    let ascii_chars: u64 = 0;
    let non_ascii_bytes: u64 = 0;
    let words: u64 = 0;
    let in_word: bool = false;
    for (c of text) {
        if (c < 0x80) {
            ascii_chars += 1;
            let is_ws = (c == ' ' || c == '\t' || c == '\n' || c == '\r');
            if (!is_ws && !in_word) {
                words += 1;
                in_word = true;
            } else if (is_ws) {
                in_word = false;
            }
        } else {
            non_ascii_bytes += 1;
            in_word = false;
        }
    }
    let ascii_est = (ascii_chars + 3) / 4;
    let non_ascii_est = (non_ascii_bytes + 1) / 2;
    let est = ascii_est + non_ascii_est;
    if (est < words) est = words;
    if (est == 0) est = 1;
    return est;
}

pub fn truncateToTokenBudget(text: string, max_tokens: u64): string {
    if (max_tokens == 0) return "";
    if (estimateTokens(text) <= max_tokens) return text;
    let approx_bytes: usize = @intCast(max_tokens * 4);
    if (approx_bytes >= text.len) return text;
    // Back off to a valid UTF-8 leading byte boundary
    let end: usize = approx_bytes;
    while (end > 0 && (text[end] & 0xC0) == 0x80) {
        end -= 1;
    }
    return text[0..end];
}

// ============================================================================
// URL, String & Timing Utilities
// ============================================================================

pub fn isHttpUrl(s: string): bool {
    return startsWith(s, "http://") || startsWith(s, "https://");
}

pub fn isDataUrl(s: string): bool {
    return startsWith(s, "data:");
}

pub fn joinUrl(allocator: std.mem.Allocator, base: string, path: string): !string {
    let b = std.mem.trimEnd(u8, base, "/");
    let p = std.mem.trimStart(u8, path, "/");
    if (b.len == 0) return try unsafe { allocator.dupe(u8, p) };
    if (p.len == 0) return try unsafe { allocator.dupe(u8, b) };
    return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ b, p });
}

pub fn containsStr(haystack: string, needle: string): bool {
    if (needle.len == 0) return true;
    return std.mem.indexOf(u8, haystack, needle) != null;
}

pub fn indexOfChar(s: string, ch: u8): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == ch) return i;
        i += 1;
    }
    return null;
}

pub fn lastIndexOfChar(s: string, ch: u8): usize? {
    let i: usize = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == ch) return i;
    }
    return null;
}

pub fn eqlIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        let la = if (ca >= 'A' && ca <= 'Z') ca + 32 else ca;
        let lb = if (cb >= 'A' && cb <= 'Z') cb + 32 else cb;
        if (la != lb) return false;
        i += 1;
    }
    return true;
}

pub fn trimWhitespace(s: string): string {
    return std.mem.trim(u8, s, " \t\r\n");
}

pub fn toLowerAlloc(allocator: std.mem.Allocator, s: string): !string {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        out[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
        i += 1;
    }
    return out;
}

pub fn toUpperAlloc(allocator: std.mem.Allocator, s: string): !string {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        out[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
        i += 1;
    }
    return out;
}

pub fn escapeJsonString(allocator: std.mem.Allocator, s: string): !string {
    let buf = OwnedBytes.init(allocator);
    try appendEscapedJsonOwned(&buf, s);
    return try buf.toOwnedSlice();
}

pub fn appendEscapedJsonOwned(buf: *OwnedBytes, s: string)! {
    try buf.appendByte('"');
    for (c of s) {
        switch (c) {
            '"' => try buf.appendSlice("\\\""),
            '\\' => try buf.appendSlice("\\\\"),
            '\n' => try buf.appendSlice("\\n"),
            '\r' => try buf.appendSlice("\\r"),
            '\t' => try buf.appendSlice("\\t"),
            0x08 => try buf.appendSlice("\\b"),
            0x0C => try buf.appendSlice("\\f"),
            else => {
                if (c < 0x20) {
                    try buf.appendFmt("\\u{x:0>4}", .{@as(u16, c)});
                } else {
                    try buf.appendByte(c);
                }
            },
        }
    }
    try buf.appendByte('"');
}

pub fn appendEscapedJsonString(
    allocator: std.mem.Allocator,
    buf: auto,
    s: string
)! {
    if (comptime (@TypeOf(buf.*) == OwnedBytes)) {
        try buf.appendByte('"');
        for (c of s) {
            switch (c) {
                '"' => try buf.appendSlice("\\\""),
                '\\' => try buf.appendSlice("\\\\"),
                '\n' => try buf.appendSlice("\\n"),
                '\r' => try buf.appendSlice("\\r"),
                '\t' => try buf.appendSlice("\\t"),
                0x08 => try buf.appendSlice("\\b"),
                0x0C => try buf.appendSlice("\\f"),
                else => {
                    if (c < 0x20) {
                        try buf.appendFmt("\\u{x:0>4}", .{@as(u16, c)});
                    } else {
                        try buf.appendByte(c);
                    }
                },
            }
        }
        try buf.appendByte('"');
        return;
    }
    try buf.append(allocator, '"');
    for (c of s) {
        switch (c) {
            '"' => try buf.appendSlice(allocator, "\\\""),
            '\\' => try buf.appendSlice(allocator, "\\\\"),
            '\n' => try buf.appendSlice(allocator, "\\n"),
            '\r' => try buf.appendSlice(allocator, "\\r"),
            '\t' => try buf.appendSlice(allocator, "\\t"),
            0x08 => try buf.appendSlice(allocator, "\\b"),
            0x0C => try buf.appendSlice(allocator, "\\f"),
            else => {
                if (c < 0x20) {
                    let esc = try std.fmt.allocPrint(allocator, "\\u{x:0>4}", .{@as(u16, c)});
                    defer { unsafe { allocator.free(esc); } }
                    try buf.appendSlice(allocator, esc);
                } else {
                    try buf.append(allocator, c);
                }
            },
        }
    }
    try buf.append(allocator, '"');
}

pub fn fnv1aHash64(data: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    for (b of data) {
        h ^= @as(u64, b);
        h *%= 1099511628211;
    }
    return h;
}

pub fn currentTimeNs(): i128 {
    let ts: std.os.linux.timespec = std.mem.zeroes(std.os.linux.timespec);
    * = std.os.linux.clock_gettime(.REALTIME, &ts);
    return @as(i128, ts.sec) * 1_000_000_000 + @as(i128, ts.nsec);
}

pub fn currentTimeMs(): i64 {
    let ts: std.os.linux.timespec = std.mem.zeroes(std.os.linux.timespec);
    * = std.os.linux.clock_gettime(.REALTIME, &ts);
    return @as(i64, ts.sec) * 1000 + @divTrunc(@as(i64, ts.nsec), 1_000_000);
}

pub fn isUtf8Valid(bytes: []const u8): bool {
    return std.unicode.utf8ValidateSlice(bytes);
}

pub fn stripMarkdownCodeFence(s: string): string {
    let trimmed = trimWhitespace(s);
    if (!startsWith(trimmed, "```")) return trimmed;
    let first_nl = indexOfChar(trimmed, '\n');
    if (first_nl == null) return trimmed;
    let body = trimmed[first_nl.? + 1 ..];
    if (endsWith(body, "```")) {
        body = body[0 .. body.len - 3];
    }
    return trimWhitespace(body);
}
