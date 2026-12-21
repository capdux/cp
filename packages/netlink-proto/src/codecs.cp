// Netlink datagram codec (mirrors src/codecs.rs).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    NetlinkBuffer,
    NetlinkMessage,
    NETLINK_HEADER_LEN,
} from "netlink-packet-core";

/// Mutable byte buffer with head-consumption support (mirrors `bytes::BytesMut` semantics).
pub struct ByteBuffer {
    allocator: std.mem.Allocator;
    storage: std.ArrayListUnmanaged(u8);
    offset: usize;

    pub static fn init(allocator: std.mem.Allocator): ByteBuffer {
        return .{
            .allocator = allocator,
            .storage = .empty,
            .offset = 0,
        };
    }

    pub static fn initCapacity(allocator: std.mem.Allocator, cap: usize): ByteBuffer! {
        let storage = OwnedBytes.init(allocator);
        try storage.reserve(cap);
        return .{
            .allocator = allocator,
            .storage = storage,
            .offset = 0,
        };
    }

    pub fn deinit(*_) {
        _.storage.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.storage.items.len - _.offset;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.storage.items[_.offset..];
    }

    pub fn asMutSlice(*_): []u8 {
        return _.storage.items[_.offset..];
    }

    pub fn clear(*_) {
        _.storage.clearRetainingCapacity();
        _.offset = 0;
    }

    pub fn reserve(*_, additional: usize): void! {
        if (_.offset > 0 && _.offset == _.storage.items.len) {
            _.storage.clearRetainingCapacity();
            _.offset = 0;
        }
        try _.storage.ensureUnusedCapacity(_.allocator, additional);
    }

    pub fn extendFromSlice(*_, data: []const u8): void! {
        try _.storage.appendSlice(_.allocator, data);
    }

    pub fn resizeZeroed(*_, new_len: usize): void! {
        if (_.offset > 0) {
            _.compact();
        }
        const old_len = _.storage.items.len;
        try _.storage.resize(_.allocator, new_len);
        if (new_len > old_len) {
            @memset(_.storage.items[old_len..new_len], 0);
        }
    }

    /// Consume `at` bytes from the front and return a copy slice owned by `allocator`.
    pub fn splitTo(*_, at: usize): []u8! {
        if (at > _.len()) {
            return error.BufferTooSmall;
        }
        const start = _.offset;
        const end = start + at;
        const out = try unsafe { _.allocator.dupe(u8, _.storage.items[start..end]) };
        _.offset = end;
        if (_.offset == _.storage.items.len) {
            _.storage.clearRetainingCapacity();
            _.offset = 0;
        }
        return out;
    }

    /// Advance the front cursor by `count` bytes without allocating.
    pub fn advance(*_, count: usize) {
        const avail = _.len();
        if (count >= avail) {
            _.clear();
        } else {
            _.offset += count;
        }
    }

    /// Compact unconsumed bytes back to index 0.
    pub fn compact(*_) {
        if (_.offset == 0) {
            return;
        }
        const remaining = _.len();
        if (remaining > 0) {
            std.mem.copyForwards(u8, _.storage.items[0..remaining], _.storage.items[_.offset..]);
        }
        _.storage.items.len = remaining;
        _.offset = 0;
    }
}

/// Statistics tracked by NetlinkCodec for diagnostics.
pub struct CodecStats {
    decoded_messages: u64 = 0;
    encoded_messages: u64 = 0;
    dropped_malformed_datagrams: u64 = 0;
    skipped_decode_errors: u64 = 0;
}

/// Standard Netlink datagram codec matching upstream `netlink_proto::NetlinkCodec`.
pub fn NetlinkCodec(comptime I: type): type {
    return struct {
        const Self = @This();
        pub const Msg = NetlinkMessage(I);

        /// Decode the next NetlinkMessage from a datagram buffer.
        /// Returns null when the buffer is empty or cleared due to malformed framing.
        pub static fn decode(allocator: std.mem.Allocator, src: *ByteBuffer, stats: (*CodecStats)?): Msg?! {
            while (true) {
                if (src.isEmpty()) {
                    return null;
                }

                const slice = src.asSlice();
                const pkt = NetlinkBuffer.initChecked(slice) catch {
                    // Truncated or malformed datagram: clear buffer so next datagram can proceed.
                    if (st := stats) {
                        st.dropped_malformed_datagrams += 1;
                    }
                    src.clear();
                    return null;
                };

                const msg_len: usize = @as(usize, pkt.length());
                if (msg_len < NETLINK_HEADER_LEN || msg_len > slice.len) {
                    if (st := stats) {
                        st.dropped_malformed_datagrams += 1;
                    }
                    src.clear();
                    return null;
                }

                const frame_bytes = try src.splitTo(msg_len);
                defer { unsafe { allocator.free(frame_bytes); } }

                const parsed = Msg.deserialize(allocator, frame_bytes) catch {
                    if (st := stats) {
                        st.skipped_decode_errors += 1;
                    }
                    // Continue scanning subsequent messages in the same datagram.
                    continue;
                };

                if (st := stats) {
                    st.decoded_messages += 1;
                }
                return parsed;
            }
        }

        /// Encode a NetlinkMessage into the tail of `buf`.
        pub static fn encode(msg: *const Msg, buf: *ByteBuffer, stats: (*CodecStats)?): void! {
            const msg_len = msg.bufferLen();
            const old_len = buf.len();
            const new_len = old_len + msg_len;
            try buf.resizeZeroed(new_len);
            try msg.serialize(buf.asMutSlice()[old_len..new_len]);
            if (st := stats) {
                st.encoded_messages += 1;
            }
        }
    };
}
