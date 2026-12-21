// Extended Unix domain socket helpers: UnixIncoming, UnixFramedChannel, and UnixPeerCred.
const std = @import("std");
import { CapIoError } from "cap-primitives";
import { UnixListener, UnixStream } from "./os_unix_net.cp";

/// Iterator over incoming Unix domain socket connections (`cap_std::os::unix::net::Incoming`).
pub struct UnixIncoming {
    listener: *UnixListener;

    pub static fn init(listener: *UnixListener): UnixIncoming {
        return .{ .listener = listener };
    }

    pub fn next(*_): UnixStream! {
        return _.listener.accept();
    }
}

/// Peer process credentials for Unix domain sockets (`SO_PEERCRED` model).
pub struct UnixPeerCred {
    pid: i32 = 0;
    uid: u32 = 0;
    gid: u32 = 0;

    pub static fn init(pid: i32, uid: u32, gid: u32): UnixPeerCred {
        return .{ .pid = pid, .uid = uid, .gid = gid };
    }

    pub fn isRoot(): bool {
        return _.uid == 0;
    }

    pub fn eql(other: UnixPeerCred): bool {
        return _.pid == other.pid && _.uid == other.uid && _.gid == other.gid;
    }
}

/// Length-prefixed binary framing channel over a capability `UnixStream`.
pub struct UnixFramedChannel {
    stream: UnixStream;
    max_frame_size: usize = 4 * 1024 * 1024;
    frames_sent: u64 = 0;
    frames_received: u64 = 0;

    pub static fn init(stream: UnixStream, max_frame_size: usize): UnixFramedChannel {
        return .{
            .stream = stream,
            .max_frame_size = if (max_frame_size == 0) 4 * 1024 * 1024 else max_frame_size,
            .frames_sent = 0,
            .frames_received = 0,
        };
    }

    pub fn close(*_) {
        _.stream.close();
    }

    pub fn sendFrame(*_, payload: []const u8): void! {
        if (payload.len > _.max_frame_size) {
            return CapIoError.InvalidInput;
        }
        const len_u32: u32 = @intCast(payload.len);
        const hdr: [4]u8 = [
            @intCast((len_u32 >> 24) & 0xFF),
            @intCast((len_u32 >> 16) & 0xFF),
            @intCast((len_u32 >> 8) & 0xFF),
            @intCast(len_u32 & 0xFF),
        ];
        try _.stream.writeAll(&hdr);
        if (payload.len > 0) {
            try _.stream.writeAll(payload);
        }
        _.frames_sent += 1;
    }

    fn readExact(*_, buf: []u8): void! {
        let filled: usize = 0;
        while (filled < buf.len) {
            const n = try _.stream.read(buf[filled..]);
            if (n == 0) return CapIoError.UnexpectedEof;
            filled += n;
        }
    }

    pub fn recvFrameAlloc(*_, allocator: std.mem.Allocator): ([]u8)! {
        let hdr: [4]u8 = [0, 0, 0, 0];
        try _.readExact(&hdr);
        const len_u32: u32 = (@as(u32, hdr[0]) << 24) |
            (@as(u32, hdr[1]) << 16) |
            (@as(u32, hdr[2]) << 8) |
            @as(u32, hdr[3]);
        const frame_len: usize = @intCast(len_u32);
        if (frame_len > _.max_frame_size) {
            return CapIoError.InvalidData;
        }
        let body = try unsafe { allocator.alloc(u8, frame_len) };
        errdefer { unsafe { allocator.free(body); } }
        if (frame_len > 0) {
            try _.readExact(body);
        }
        _.frames_received += 1;
        return body;
    }
}
