const std = @import("std");
import { Headers } from "./headers.cp";
import { DriverState, DriverEvent, DriverEventKind } from "./hybi.cp";

pub fn spacesInKey(key: []const u8): u32 {
    let count: u32 = 0;
    for (i of 0..key.len) {
        if (key[i] == ' ') count += 1;
    }
    return count;
}

pub fn numberFromKey(key: []const u8): u64 {
    let val: u64 = 0;
    for (i of 0..key.len) {
        if (key[i] >= '0' && key[i] <= '9') {
            val = val * 10 + @as(u64, key[i] - '0');
        }
    }
    return val;
}

pub fn computeDraft76Digest(key1: []const u8, key2: []const u8, head8: [8]u8): ([16]u8)? {
    const s1 = spacesInKey(key1);
    const s2 = spacesInKey(key2);
    if (s1 == 0 || s2 == 0) return null;
    const n1 = numberFromKey(key1);
    const n2 = numberFromKey(key2);
    if ((n1 % @as(u64, s1)) != 0 || (n2 % @as(u64, s2)) != 0) return null;
    const v1: u32 = @truncate(n1 / @as(u64, s1));
    const v2: u32 = @truncate(n2 / @as(u64, s2));

    let buf: [16]u8 = undefined;
    buf[0] = @truncate(v1 >> 24);
    buf[1] = @truncate(v1 >> 16);
    buf[2] = @truncate(v1 >> 8);
    buf[3] = @truncate(v1 & 0xFF);
    buf[4] = @truncate(v2 >> 24);
    buf[5] = @truncate(v2 >> 16);
    buf[6] = @truncate(v2 >> 8);
    buf[7] = @truncate(v2 & 0xFF);
    @memcpy(buf[8..16], &head8);

    let out: [16]u8 = undefined;
    std.crypto.hash.Md5.hash(&buf, &out, .{});
    return out;
}

pub struct Draft75Driver {
    pub allocator: std.mem.Allocator,
    pub state: DriverState = DriverState.connecting,
    pub version: []const u8 = "hixie-75",
    pub origin: []const u8 = "",
    pub url: []const u8 = "",
    pub headers: Headers = .{},
    pub out_buf: std.ArrayListUnmanaged(u8) = .empty,
    pub events: std.ArrayListUnmanaged(DriverEvent) = .empty,
    pub stage: u8 = 0,
    pub cur_buf: std.ArrayListUnmanaged(u8) = .empty,
    pub skip_len: usize = 0,
    pub max_length: usize = 0x3FFFFFF,

    pub static fn init(allocator: std.mem.Allocator, url: []const u8, origin: []const u8): Draft75Driver {
        return Draft75Driver {
            allocator: allocator,
            url: url,
            origin: origin,
        };
    }

    pub fn deinit(*_) {
        _.headers.deinit(_.allocator);
        _.out_buf.deinit(_.allocator);
        for (i of 0.._.events.items.len) {
            _.events.items[i].deinit(_.allocator);
        }
        _.events.deinit(_.allocator);
        _.cur_buf.deinit(_.allocator);
    }

    pub fn start(*_): !bool {
        if (_.state != DriverState.connecting) return false;
        try _.out_buf.appendSlice(_.allocator, "HTTP/1.1 101 Web Socket Protocol Handshake\r\n");
        try _.out_buf.appendSlice(_.allocator, "Upgrade: WebSocket\r\n");
        try _.out_buf.appendSlice(_.allocator, "Connection: Upgrade\r\n");
        try _.out_buf.appendSlice(_.allocator, "WebSocket-Origin: ");
        try _.out_buf.appendSlice(_.allocator, _.origin);
        try _.out_buf.appendSlice(_.allocator, "\r\nWebSocket-Location: ");
        try _.out_buf.appendSlice(_.allocator, _.url);
        try _.out_buf.appendSlice(_.allocator, "\r\n\r\n");
        _.state = DriverState.open;
        try _.events.append(_.allocator, DriverEvent { kind: DriverEventKind.open });
        return true;
    }

    pub fn frame(*_, msg: []const u8): !bool {
        if (_.state != DriverState.open) return false;
        try _.out_buf.append(_.allocator, 0x00);
        try _.out_buf.appendSlice(_.allocator, msg);
        try _.out_buf.append(_.allocator, 0xFF);
        return true;
    }

    pub fn parse(*_, chunk: []const u8): !void {
        if (_.state == DriverState.closed) return;
        for (i of 0..chunk.len) {
            const b = chunk[i];
            if (_.stage == 0) {
                if ((b & 0x80) == 0x80) {
                    _.stage = 2;
                    _.skip_len = 0;
                } else {
                    _.stage = 1;
                    _.cur_buf.clearRetainingCapacity();
                }
            } else if (_.stage == 1) {
                if (b == 0xFF) {
                    _.stage = 0;
                    const ddup = try unsafe { _.allocator.dupe(u8, _.cur_buf.items) };
                    _.cur_buf.clearRetainingCapacity();
                    try _.events.append(_.allocator, DriverEvent {
                        kind: DriverEventKind.message,
                        data: ddup,
                        is_binary: false,
                    });
                } else {
                    if (_.cur_buf.items.len >= _.max_length) {
                        _.state = DriverState.closed;
                        return;
                    }
                    try _.cur_buf.append(_.allocator, b);
                }
            } else if (_.stage == 2) {
                _.skip_len = (_.skip_len << 7) | @as(usize, b & 0x7F);
                if ((b & 0x80) == 0) {
                    if (_.skip_len == 0) {
                        _.stage = 0;
                    } else {
                        _.stage = 3;
                    }
                }
            } else if (_.stage == 3) {
                if (_.skip_len > 0) _.skip_len -= 1;
                if (_.skip_len == 0) _.stage = 0;
            }
        }
    }

    pub fn close(*_): !bool {
        if (_.state == DriverState.closed) return false;
        _.state = DriverState.closed;
        try _.events.append(_.allocator, DriverEvent { kind: DriverEventKind.close, code: 1000 });
        return true;
    }

    pub fn takeOutput(*_, alloc: std.mem.Allocator): ![]u8 {
        const out = try unsafe { alloc.dupe(u8, _.out_buf.items) };
        _.out_buf.clearRetainingCapacity();
        return out;
    }
}

pub struct Draft76Driver {
    pub inner: Draft75Driver,
    pub key1: []const u8 = "",
    pub key2: []const u8 = "",
    pub head_buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],
    pub head_len: usize = 0,
    pub handshake_done: bool = false,

    pub static fn init(allocator: std.mem.Allocator, url: []const u8, origin: []const u8, key1: []const u8, key2: []const u8): Draft76Driver {
        let d = Draft75Driver.init(allocator, url, origin);
        d.version = "hixie-76";
        return Draft76Driver {
            inner: d,
            key1: key1,
            key2: key2,
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn parse(*_, chunk: []const u8): !void {
        if (!_.handshake_done) {
            const need = 8 - _.head_len;
            const take = if (chunk.len < need) chunk.len else need;
            @memcpy(_.head_buf[_.head_len.._.head_len + take], chunk[0..take]);
            _.head_len += take;
            if (_.head_len == 8) {
                const digest_opt = computeDraft76Digest(_.key1, _.key2, _.head_buf);
                if (digest_opt == null) {
                    _.inner.state = DriverState.closed;
                    return;
                }
                const digest = digest_opt.?;
                try _.inner.out_buf.appendSlice(_.inner.allocator, "HTTP/1.1 101 WebSocket Protocol Handshake\r\n");
                try _.inner.out_buf.appendSlice(_.inner.allocator, "Upgrade: WebSocket\r\n");
                try _.inner.out_buf.appendSlice(_.inner.allocator, "Connection: Upgrade\r\n");
                try _.inner.out_buf.appendSlice(_.inner.allocator, "Sec-WebSocket-Origin: ");
                try _.inner.out_buf.appendSlice(_.inner.allocator, _.inner.origin);
                try _.inner.out_buf.appendSlice(_.inner.allocator, "\r\nSec-WebSocket-Location: ");
                try _.inner.out_buf.appendSlice(_.inner.allocator, _.inner.url);
                try _.inner.out_buf.appendSlice(_.inner.allocator, "\r\n\r\n");
                try _.inner.out_buf.appendSlice(_.inner.allocator, &digest);
                _.handshake_done = true;
                _.inner.state = DriverState.open;
                try _.inner.events.append(_.inner.allocator, DriverEvent { kind: DriverEventKind.open });
                if (take < chunk.len) {
                    try _.inner.parse(chunk[take..chunk.len]);
                }
            }
            return;
        }
        try _.inner.parse(chunk);
    }

    pub fn close(*_): !bool {
        if (_.inner.state == DriverState.closed) return false;
        if (_.inner.state == DriverState.open) {
            try _.inner.out_buf.append(_.inner.allocator, 0xFF);
            try _.inner.out_buf.append(_.inner.allocator, 0x00);
        }
        return try _.inner.close();
    }
}
