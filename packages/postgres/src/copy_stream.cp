// packages/postgres/src/copy_stream.cp
// PostgreSQL COPY IN / COPY OUT streaming codecs, multi-host failover, and exponential backoff.

const std = @import("std");
import { readU16BE, readU32BE, writeU16BE, writeU32BE } from "cap:bin";
import { WireWriter } from "./protocol.cp";

/// 11-byte PostgreSQL binary COPY file signature (`PGCOPY\n\xff\r\n\0`).
pub const PGCOPY_SIGNATURE: string = "PGCOPY\n\xff\r\n\x00";

/// COPY wire format: 0 = text, 1 = binary.
pub enum CopyFormat {
    Text = 0,
    Binary = 1,
}

/// Parsed `CopyInResponse` ('G') or `CopyOutResponse` ('H') metadata.
pub struct CopyResponseMeta {
    pub overallFormat: CopyFormat = CopyFormat.Text;
    pub columnCount: u16 = 0;
    pub columnFormats: std.ArrayListUnmanaged(CopyFormat) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.columnFormats.deinit(alloc);
    }
}

/// Parse `CopyInResponse` / `CopyOutResponse` payload.
pub fn parseCopyResponse(alloc: std.mem.Allocator, payload: []const u8): CopyResponseMeta! {
    let meta = CopyResponseMeta{};
    errdefer meta.deinit(alloc);
    if (payload.len < 3) return meta;
    meta.overallFormat = if (payload[0] == 1) CopyFormat.Binary else CopyFormat.Text;
    meta.columnCount = (readU16BE(payload, 1) ?? 0);
    let i: usize = 0;
    while (i < usize(meta.columnCount) && 3 + i * 2 + 2 <= payload.len) {
        const cf = (readU16BE(payload, 3 + i * 2) ?? 0);
        try meta.columnFormats.append(alloc, if (cf == 1) CopyFormat.Binary else CopyFormat.Text);
        i += 1;
    }
    return meta;
}

/// Encode a single text-mode COPY row (tab-delimited, `\N` for NULL, escaped special chars, trailing `\n`).
pub fn encodeCopyTextRow(alloc: std.mem.Allocator, fields: []const string?): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < fields.len) {
        if (i > 0) try out.append(alloc, '\t');
        if (val := fields[i]) {
            let j: usize = 0;
            while (j < val.len) {
                const ch = val[j];
                switch (ch) {
                    '\\' => try out.appendSlice(alloc, "\\\\"),
                    '\n' => try out.appendSlice(alloc, "\\n"),
                    '\r' => try out.appendSlice(alloc, "\\r"),
                    '\t' => try out.appendSlice(alloc, "\\t"),
                    else => try out.append(alloc, ch),
                }
                j += 1;
            }
        } else {
            try out.appendSlice(alloc, "\\N");
        }
        i += 1;
    }
    try out.append(alloc, '\n');
    return out.toOwnedSlice(alloc);
}

/// Decode a single text-mode COPY row into optional unescaped strings.
pub fn decodeCopyTextRow(alloc: std.mem.Allocator, lineIn: string): std.ArrayListUnmanaged(([]u8)?)! {
    let out: std.ArrayListUnmanaged(([]u8)?) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            if (s := out.items[k]) unsafe { alloc.free(s); }
            k += 1;
        }
        out.deinit(alloc);
    }

    let line = lineIn;
    if (line.len > 0 && line[line.len - 1] == '\n') line = line[0 .. line.len - 1];
    if (line.len > 0 && line[line.len - 1] == '\r') line = line[0 .. line.len - 1];

    let it = std.mem.splitScalar(u8, line, '\t');
    while (raw := it.next()) {
        if (std.mem.eql(u8, raw, "\\N")) {
            try out.append(alloc, null);
            continue;
        }
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(alloc);
        let i: usize = 0;
        while (i < raw.len) {
            if (raw[i] == '\\' && i + 1 < raw.len) {
                i += 1;
                switch (raw[i]) {
                    'n' => try buf.append(alloc, '\n'),
                    'r' => try buf.append(alloc, '\r'),
                    't' => try buf.append(alloc, '\t'),
                    '\\' => try buf.append(alloc, '\\'),
                    else => try buf.append(alloc, raw[i]),
                }
            } else {
                try buf.append(alloc, raw[i]);
            }
            i += 1;
        }
        try out.append(alloc, try buf.toOwnedSlice(alloc));
    }
    return out;
}

/// Write the 19-byte binary COPY header (11-byte signature + 4-byte flags + 4-byte ext len).
pub fn writeCopyBinaryHeader(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): void! {
    try out.appendSlice(alloc, PGCOPY_SIGNATURE);
    try out.appendSlice(alloc, "\x00\x00\x00\x00"); // flags
    try out.appendSlice(alloc, "\x00\x00\x00\x00"); // header extension length
}

/// Validate the 19-byte binary COPY header.
pub fn isValidCopyBinaryHeader(data: []const u8): bool {
    if (data.len < 19) return false;
    return std.mem.eql(u8, data[0..11], PGCOPY_SIGNATURE);
}

/// Append one binary COPY tuple (`int16 field_count` + `int32 len / bytes` per field).
pub fn writeCopyBinaryTuple(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), fields: []const ([]const u8)?): void! {
    let cntBuf: [2]u8 = undefined;
    writeU16BE(&cntBuf, 0, u16(fields.len));
    try out.appendSlice(alloc, &cntBuf);
    let i: usize = 0;
    while (i < fields.len) {
        let lenBuf: [4]u8 = undefined;
        if (f := fields[i]) {
            writeU32BE(&lenBuf, 0, u32(f.len));
            try out.appendSlice(alloc, &lenBuf);
            try out.appendSlice(alloc, f);
        } else {
            const neg: u32 = @bitCast(@as(i32, -1));
            writeU32BE(&lenBuf, 0, neg);
            try out.appendSlice(alloc, &lenBuf);
        }
        i += 1;
    }
}

/// Append the 2-byte binary COPY trailer (`-1` as int16 = `0xFFFF`).
pub fn writeCopyBinaryTrailer(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): void! {
    try out.appendSlice(alloc, "\xff\xff");
}

/// Stateful COPY IN stream session helper wrapping `WireWriter`.
pub struct CopyInSession {
    pub format: CopyFormat;
    pub rowsWritten: u64;
    pub bytesWritten: u64;
    pub finished: bool;
    pub failed: bool;

    pub static fn init(format: CopyFormat): CopyInSession {
        return CopyInSession{
            format: format,
            rowsWritten: 0,
            bytesWritten: 0,
            finished: false,
            failed: false,
        };
    }

    pub fn sendTextRow(*_, alloc: std.mem.Allocator, writer: *WireWriter, fields: []const string?): void! {
        const encoded = try encodeCopyTextRow(alloc, fields);
        defer { unsafe { alloc.free(encoded); } }
        try writer.writeCopyData(alloc, encoded);
        _.rowsWritten += 1;
        _.bytesWritten += u64(encoded.len);
    }

    pub fn finish(*_, alloc: std.mem.Allocator, writer: *WireWriter): void! {
        try writer.writeCopyDone(alloc);
        _.finished = true;
    }

    pub fn abort(*_, alloc: std.mem.Allocator, writer: *WireWriter, reason: string): void! {
        try writer.writeCopyFail(alloc, reason);
        _.failed = true;
    }
}

/// Host:port endpoint for multi-host failover (`host=h1,h2 port=5432,5433` in `src/socket.js`).
pub struct HostEndpoint {
    pub host: string = "localhost";
    pub port: u16 = 5432;
}

/// Multi-host round-robin / failover selector with exponential backoff.
pub struct HostFailoverSelector {
    pub endpoints: std.ArrayListUnmanaged(HostEndpoint);
    pub currentIdx: usize;
    pub attemptCount: u32;
    pub baseBackoffMs: u32;
    pub maxBackoffMs: u32;

    pub static fn init(baseBackoffMs: u32, maxBackoffMs: u32): HostFailoverSelector {
        return HostFailoverSelector{
            endpoints: .{},
            currentIdx: 0,
            attemptCount: 0,
            baseBackoffMs: if (baseBackoffMs > 0) baseBackoffMs else 250,
            maxBackoffMs: if (maxBackoffMs > 0) maxBackoffMs else 30000,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.endpoints.deinit(alloc);
    }

    pub fn addEndpoint(*_, alloc: std.mem.Allocator, host: string, port: u16): void! {
        try _.endpoints.append(alloc, HostEndpoint{ host: host, port: port });
    }

    pub fn nextEndpoint(*_): HostEndpoint? {
        if (_.endpoints.items.len == 0) return null;
        const ep = _.endpoints.items[_.currentIdx % _.endpoints.items.len];
        _.currentIdx = (_.currentIdx + 1) % _.endpoints.items.len;
        _.attemptCount += 1;
        return ep;
    }

    pub fn currentBackoffMs(): u32 {
        const shift: u5 = if (_.attemptCount > 10) 10 else u5(_.attemptCount);
        const raw = u64(_.baseBackoffMs) * (@as(u64, 1) << shift);
        return if (raw > u64(_.maxBackoffMs)) _.maxBackoffMs else u32(raw);
    }

    pub fn reset(*_) {
        _.attemptCount = 0;
    }
}
