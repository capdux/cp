const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { Headers } from "./headers.cp";

pub enum HttpParserMode {
    request,
    response,
}

pub enum HttpParseError {
    none,
    malformed_start_line,
    malformed_header,
    invalid_status,
}

pub struct HttpParser {
    pub mode: HttpParserMode,
    pub complete: bool = false,
    pub parse_err: HttpParseError = HttpParseError.none,
    pub method: []u8 = "",
    pub url: []u8 = "",
    pub version: []u8 = "",
    pub status_code: u16 = 0,
    pub status_message: []u8 = "",
    pub headers: Headers = .{},
    pub body: std.ArrayListUnmanaged(u8) = .empty,
    pub raw_buf: std.ArrayListUnmanaged(u8) = .empty,

    pub static fn init(mode: HttpParserMode): HttpParser {
        return HttpParser { mode: mode };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.method.len > 0) unsafe { alloc.free(_.method); }
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.version.len > 0) unsafe { alloc.free(_.version); }
        if (_.status_message.len > 0) unsafe { alloc.free(_.status_message); }
        _.headers.deinit(alloc);
        _.body.deinit(alloc);
        _.raw_buf.deinit(alloc);
    }

    pub fn isComplete(): bool {
        return _.complete;
    }

    pub fn hasError(): bool {
        return _.parse_err != HttpParseError.none;
    }

    pub fn parse(*_, alloc: std.mem.Allocator, chunk: []const u8): !void {
        if (_.complete || _.hasError()) {
            if (_.complete && chunk.len > 0) {
                try _.body.appendSlice(alloc, chunk);
            }
            return;
        }
        try _.raw_buf.appendSlice(alloc, chunk);

        const data = _.raw_buf.items;
        const sep_opt = std.mem.indexOf(u8, data, "\r\n\r\n");
        if (sep_opt == null) return;
        const sep = sep_opt.?;

        const head = data[0..sep];
        const rest = data[sep + 4..data.len];

        let line_it = std.mem.splitSequence(u8, head, "\r\n");
        const first_line = line_it.next() orelse {
            _.parse_err = HttpParseError.malformed_start_line;
            return;
        };

        if (_.mode == HttpParserMode.request) {
            if (!try _.parseRequestLine(alloc, first_line)) return;
        } else {
            if (!try _.parseStatusLine(alloc, first_line)) return;
        }

        while (line := line_it.next()) {
            if (line.len == 0) continue;
            const colon = std.mem.indexOfScalar(u8, line, ':') orelse {
                _.parse_err = HttpParseError.malformed_header;
                return;
            };
            const h_name = trim(line[0..colon]);
            const h_val = trim(line[colon + 1..line.len]);
            if (h_name.len == 0) {
                _.parse_err = HttpParseError.malformed_header;
                return;
            }
            try _.headers.append(alloc, h_name, h_val);
        }

        if (rest.len > 0) {
            try _.body.appendSlice(alloc, rest);
        }
        _.complete = true;
    }

    fn parseRequestLine(*_, alloc: std.mem.Allocator, line: []const u8): !bool {
        const sp1 = std.mem.indexOfScalar(u8, line, ' ') orelse {
            _.parse_err = HttpParseError.malformed_start_line;
            return false;
        };
        const after1 = line[sp1 + 1..line.len];
        const sp2 = std.mem.indexOfScalar(u8, after1, ' ') orelse {
            _.parse_err = HttpParseError.malformed_start_line;
            return false;
        };
        _.method = try unsafe { alloc.dupe(u8, line[0..sp1]) };
        _.url = try unsafe { alloc.dupe(u8, after1[0..sp2]) };
        _.version = try unsafe { alloc.dupe(u8, after1[sp2 + 1..after1.len]) };
        return true;
    }

    fn parseStatusLine(*_, alloc: std.mem.Allocator, line: []const u8): !bool {
        const sp1 = std.mem.indexOfScalar(u8, line, ' ') orelse {
            _.parse_err = HttpParseError.malformed_start_line;
            return false;
        };
        _.version = try unsafe { alloc.dupe(u8, line[0..sp1]) };
        const after1 = trim(line[sp1 + 1..line.len]);
        let code_end: usize = 0;
        while (code_end < after1.len && after1[code_end] >= '0' && after1[code_end] <= '9') {
            code_end += 1;
        }
        if (code_end != 3) {
            _.parse_err = HttpParseError.invalid_status;
            return false;
        }
        _.status_code = std.fmt.parseInt(u16, after1[0..code_end], 10) catch {
            _.parse_err = HttpParseError.invalid_status;
            return false;
        };
        const msg_raw = if (code_end < after1.len) trim(after1[code_end..after1.len]) else "";
        _.status_message = try unsafe { alloc.dupe(u8, msg_raw) };
        return true;
    }

    pub fn isWebSocketUpgrade(): bool {
        if (!_.complete || _.mode != HttpParserMode.request) return false;
        if (!eqIgnoreCase(_.method, "GET")) return false;
        const upg = _.headers.get("upgrade") orelse return false;
        const conn = _.headers.get("connection") orelse return false;
        if (!eqIgnoreCase(upg, "websocket")) return false;
        return headerContainsToken(conn, "upgrade");
    }
}

pub fn headerContainsToken(header_val: []const u8, token: []const u8): bool {
    let it = std.mem.splitScalar(u8, header_val, ',');
    while (part := it.next()) {
        if (eqIgnoreCase(trim(part), token)) return true;
    }
    return false;
}
