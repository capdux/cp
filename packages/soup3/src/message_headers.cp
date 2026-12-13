// packages/soup3/src/message_headers.cp — HTTP MessageHeaders, Ranges, Content-Type/Disposition & Serialization

const std = @import("std");
import { Encoding, Expectation, MessageHeadersType, SoupErr } from "./enums_flags.cp";
import { headerContains, appendSlice } from "./uri_functions.cp";

pub const MAX_HEADERS: usize = 96;
pub const MAX_HEADER_PARAMS: usize = 16;
pub const MAX_RANGES: usize = 16;

pub struct HeaderEntry {
    pub name: []const u8;
    pub value: []const u8;
}

pub struct HeaderParam {
    pub key: []const u8;
    pub value: []const u8;
}

pub struct ByteRange {
    pub start: i64;
    pub end: i64;

    pub static fn init(start: i64, end: i64): ByteRange {
        return ByteRange { start: start, end: end };
    }

    pub fn length(): i64 {
        if (_.end < _.start) { return 0; }
        return _.end - _.start + 1;
    }
}

pub struct ContentRangeInfo {
    pub start: i64;
    pub end: i64;
    pub total_length: i64;
}

pub struct ContentTypeInfo {
    pub mime_type: []const u8;
    pub charset: []const u8;
    pub boundary: []const u8;
}

pub struct ContentDispositionInfo {
    pub disposition: []const u8;
    pub name: []const u8;
    pub filename: []const u8;
}

pub struct MessageHeaders {
    pub headers_type: MessageHeadersType;
    pub entries: [MAX_HEADERS]HeaderEntry;
    pub len: usize;
    pub encoding_override: Encoding;
    pub content_length_override: (i64)?;

    pub static fn init(htype: MessageHeadersType): MessageHeaders {
        let mh = MessageHeaders {
            headers_type: htype,
            entries: undefined,
            len: 0,
            encoding_override: Encoding.Unrecognized,
            content_length_override: null,
        };
        let i: usize = 0;
        while (i < MAX_HEADERS) {
            mh.entries[i] = HeaderEntry { name: "", value: "" };
            i = i + 1;
        }
        return mh;
    }

    pub fn headersType(): MessageHeadersType {
        return _.headers_type;
    }

    pub fn count(): usize {
        return _.len;
    }

    pub fn clear(*_) {
        _.len = 0;
        _.encoding_override = Encoding.Unrecognized;
        _.content_length_override = null;
    }

    pub fn append(*_, name: []const u8, value: []const u8): !void {
        if (name.len == 0) { return SoupErr.InvalidHeader; }
        if (_.len >= MAX_HEADERS) { return SoupErr.CapacityExceeded; }
        _.entries[_.len] = HeaderEntry { name: name, value: value };
        _.len = _.len + 1;
    }

    pub fn remove(*_, name: []const u8) {
        let w: usize = 0;
        let i: usize = 0;
        while (i < _.len) {
            if (!std.ascii.eqlIgnoreCase(_.entries[i].name, name)) {
                _.entries[w] = _.entries[i];
                w = w + 1;
            }
            i = i + 1;
        }
        _.len = w;
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
        _.remove(name);
        try _.append(name, value);
    }

    pub fn getOne(name: []const u8): ([]const u8)? {
        let i: usize = _.len;
        while (i > 0) {
            i = i - 1;
            if (std.ascii.eqlIgnoreCase(_.entries[i].name, name)) {
                return _.entries[i].value;
            }
        }
        return null;
    }

    pub fn getFirst(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.len) {
            if (std.ascii.eqlIgnoreCase(_.entries[i].name, name)) {
                return _.entries[i].value;
            }
            i = i + 1;
        }
        return null;
    }

    pub fn getList(name: []const u8, buf: []u8): ([]const u8)? {
        let w: usize = 0;
        let found = false;
        let i: usize = 0;
        while (i < _.len) {
            if (std.ascii.eqlIgnoreCase(_.entries[i].name, name)) {
                if (found) {
                    w = appendSlice(buf, w, ", ");
                }
                w = appendSlice(buf, w, _.entries[i].value);
                found = true;
            }
            i = i + 1;
        }
        if (!found) { return null; }
        return buf[0..w];
    }

    pub fn contains(name: []const u8): bool {
        return _.getOne(name) != null;
    }

    pub fn headerContainsToken(name: []const u8, token: []const u8): bool {
        let i: usize = 0;
        while (i < _.len) {
            if (std.ascii.eqlIgnoreCase(_.entries[i].name, name)) {
                if (headerContains(_.entries[i].value, token)) {
                    return true;
                }
            }
            i = i + 1;
        }
        return false;
    }

    pub fn getEncoding(): Encoding {
        if (_.encoding_override != Encoding.Unrecognized) {
            return _.encoding_override;
        }
        if (te := _.getOne("Transfer-Encoding")) {
            if (headerContains(te, "chunked")) {
                return Encoding.Chunked;
            }
            return Encoding.Unrecognized;
        }
        if (_.getOne("Content-Length") != null || _.content_length_override != null) {
            return Encoding.ContentLength;
        }
        if (_.headers_type == MessageHeadersType.Response) {
            return Encoding.Eof;
        }
        return Encoding.None;
    }

    pub fn setEncoding(*_, enc: Encoding) {
        _.encoding_override = enc;
        if (enc == Encoding.Chunked) {
            _.remove("Content-Length");
            _.setHeader("Transfer-Encoding", "chunked") catch {};
        } else if (enc == Encoding.None) {
            _.remove("Transfer-Encoding");
            _.remove("Content-Length");
        }
    }

    pub fn getContentLength(): i64 {
        if (ov := _.content_length_override) {
            return ov;
        }
        if (cl := _.getOne("Content-Length")) {
            return std.fmt.parseInt(i64, std.mem.trim(u8, cl, " \t"), 10) catch 0;
        }
        return 0;
    }

    pub fn setContentLength(*_, len_val: i64) {
        _.content_length_override = len_val;
        _.encoding_override = Encoding.ContentLength;
    }

    pub fn getExpectations(): Expectation {
        let exp = Expectation.empty();
        if (hdr := _.getOne("Expect")) {
            if (headerContains(hdr, "100-continue")) {
                exp = exp.withFlag(Expectation.CONTINUE);
            } else if (hdr.len > 0) {
                exp = exp.withFlag(Expectation.UNRECOGNIZED);
            }
        }
        return exp;
    }

    pub fn setExpectations(*_, exp: Expectation): !void {
        if (exp.contains(Expectation.CONTINUE)) {
            try _.setHeader("Expect", "100-continue");
        } else {
            _.remove("Expect");
        }
    }

    pub fn getContentType(): ContentTypeInfo {
        let info = ContentTypeInfo { mime_type: "", charset: "", boundary: "" };
        const hdr = _.getOne("Content-Type") orelse return info;
        if (semi := std.mem.indexOfScalar(u8, hdr, ';')) {
            info.mime_type = std.mem.trim(u8, hdr[0..semi], " \t");
            let pos = semi + 1;
            while (pos < hdr.len) {
                const next_semi = std.mem.indexOfScalarPos(u8, hdr, pos, ';') orelse hdr.len;
                const part = std.mem.trim(u8, hdr[pos..next_semi], " \t");
                if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                    const k = std.mem.trim(u8, part[0..eq], " \t");
                    const v = std.mem.trim(u8, part[(eq + 1)..], " \t\"");
                    if (std.ascii.eqlIgnoreCase(k, "charset")) {
                        info.charset = v;
                    } else if (std.ascii.eqlIgnoreCase(k, "boundary")) {
                        info.boundary = v;
                    }
                }
                if (next_semi >= hdr.len) { break; }
                pos = next_semi + 1;
            }
        } else {
            info.mime_type = std.mem.trim(u8, hdr, " \t");
        }
        return info;
    }

    pub fn setContentType(*_, content_type: []const u8): !void {
        try _.setHeader("Content-Type", content_type);
    }

    pub fn getContentDisposition(): ContentDispositionInfo {
        let info = ContentDispositionInfo { disposition: "", name: "", filename: "" };
        const hdr = _.getOne("Content-Disposition") orelse return info;
        if (semi := std.mem.indexOfScalar(u8, hdr, ';')) {
            info.disposition = std.mem.trim(u8, hdr[0..semi], " \t");
            let pos = semi + 1;
            while (pos < hdr.len) {
                const next_semi = std.mem.indexOfScalarPos(u8, hdr, pos, ';') orelse hdr.len;
                const part = std.mem.trim(u8, hdr[pos..next_semi], " \t");
                if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                    const k = std.mem.trim(u8, part[0..eq], " \t");
                    const v = std.mem.trim(u8, part[(eq + 1)..], " \t\"");
                    if (std.ascii.eqlIgnoreCase(k, "name")) {
                        info.name = v;
                    } else if (std.ascii.eqlIgnoreCase(k, "filename")) {
                        info.filename = v;
                    }
                }
                if (next_semi >= hdr.len) { break; }
                pos = next_semi + 1;
            }
        } else {
            info.disposition = std.mem.trim(u8, hdr, " \t");
        }
        return info;
    }

    pub fn setContentDisposition(*_, disp: []const u8): !void {
        try _.setHeader("Content-Disposition", disp);
    }

    pub fn getRanges(total_length: i64, out_buf: []ByteRange): usize {
        const hdr = _.getOne("Range") orelse return 0;
        if (!std.mem.startsWith(u8, hdr, "bytes=")) { return 0; }
        const spec = hdr[6..];
        let cnt: usize = 0;
        let pos: usize = 0;
        while (pos < spec.len && cnt < out_buf.len) {
            const comma = std.mem.indexOfScalarPos(u8, spec, pos, ',') orelse spec.len;
            const part = std.mem.trim(u8, spec[pos..comma], " \t");
            if (dash := std.mem.indexOfScalar(u8, part, '-')) {
                const left = part[0..dash];
                const right = part[(dash + 1)..];
                if (left.len == 0 && right.len > 0) {
                    const suffix = std.fmt.parseInt(i64, right, 10) catch 0;
                    const s = if (total_length > suffix) total_length - suffix else 0;
                    out_buf[cnt] = ByteRange.init(s, total_length - 1);
                    cnt = cnt + 1;
                } else if (left.len > 0) {
                    const s = std.fmt.parseInt(i64, left, 10) catch 0;
                    const default_end = total_length - 1;
                    const e = if (right.len > 0)
                        (std.fmt.parseInt(i64, right, 10) catch default_end)
                    else
                        default_end;
                    if (s <= e) {
                        out_buf[cnt] = ByteRange.init(s, e);
                        cnt = cnt + 1;
                    }
                }
            }
            if (comma >= spec.len) { break; }
            pos = comma + 1;
        }
        return cnt;
    }

    pub fn getContentRange(): (ContentRangeInfo)? {
        const hdr = _.getOne("Content-Range") orelse return null;
        if (!std.mem.startsWith(u8, hdr, "bytes ")) { return null; }
        const rest = hdr[6..];
        const slash = std.mem.indexOfScalar(u8, rest, '/') orelse return null;
        const range_part = rest[0..slash];
        const total_part = rest[(slash + 1)..];
        const total_len: i64 = if (std.mem.eql(u8, total_part, "*"))
            -1
        else
            (std.fmt.parseInt(i64, total_part, 10) catch return null);
        const dash = std.mem.indexOfScalar(u8, range_part, '-') orelse return null;
        const s = std.fmt.parseInt(i64, range_part[0..dash], 10) catch return null;
        const e = std.fmt.parseInt(i64, range_part[(dash + 1)..], 10) catch return null;
        return ContentRangeInfo { start: s, end: e, total_length: total_len };
    }

    pub fn parseHeaderBlock(*_, block: []const u8): !void {
        let pos: usize = 0;
        while (pos < block.len) {
            const nl = std.mem.indexOfScalarPos(u8, block, pos, '\n') orelse block.len;
            const line = std.mem.trim(u8, block[pos..nl], "\r");
            if (line.len == 0) { break; }
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                const k = std.mem.trim(u8, line[0..colon], " \t");
                const v = std.mem.trim(u8, line[(colon + 1)..], " \t");
                try _.append(k, v);
            }
            if (nl >= block.len) { break; }
            pos = nl + 1;
        }
    }

    pub fn serialize(buf: []u8): []const u8 {
        let w: usize = 0;
        let i: usize = 0;
        let wrote_cl = false;
        while (i < _.len) {
            if (std.ascii.eqlIgnoreCase(_.entries[i].name, "Content-Length")) {
                wrote_cl = true;
            }
            w = appendSlice(buf, w, _.entries[i].name);
            w = appendSlice(buf, w, ": ");
            w = appendSlice(buf, w, _.entries[i].value);
            w = appendSlice(buf, w, "\r\n");
            i = i + 1;
        }
        if (!wrote_cl) {
            if (cl := _.content_length_override) {
                w = appendSlice(buf, w, "Content-Length: ");
                const s = std.fmt.bufPrint(buf[w..], "{d}", .{cl}) catch "";
                w = w + s.len;
                w = appendSlice(buf, w, "\r\n");
            }
        }
        return buf[0..w];
    }
}
