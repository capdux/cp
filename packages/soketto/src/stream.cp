// Incremental buffered WebSocket frame stream, Storage wrapper, and streaming UTF-8 validator.
// Mirrors Storage/Parsing in soketto/src/lib.rs and buffered I/O loop in connection.rs.
const std = @import("std");
import { OpCode, Header, BaseCodec, BaseError, DecodedFrame } from "./base.cp";
import { Data, DataKind, Incoming, ByteSlice125, CloseReason } from "./data.cp";
import { Mode, ConnectionConfig, ConnectionError, Sender, Receiver } from "./connection.cp";

/// Storage mode mirroring `soketto::Storage` (unique owned vs shared borrowed buffer).
pub enum StorageKind {
    Unique,
    Shared,
}

/// Wrapper over a byte buffer indicating whether it may be mutated in place (for unmasking).
pub struct Storage {
    pub kind: StorageKind,
    pub mut_slice: ([]u8)?,
    pub const_slice: []const u8,

    pub static fn unique(buf: []u8): Storage {
        return Storage {
            kind: .Unique,
            mut_slice: buf,
            const_slice: buf,
        };
    }

    pub static fn shared(buf: []const u8): Storage {
        return Storage {
            kind: .Shared,
            mut_slice: null,
            const_slice: buf,
        };
    }

    pub fn asBytes(): []const u8 {
        return _.const_slice;
    }

    pub fn len(): usize {
        return _.const_slice.len;
    }

    pub fn isUnique(): bool {
        return _.kind == .Unique;
    }
}

/// Incremental UTF-8 validator for fragmented WebSocket text frames (RFC 6455 Section 5.6).
/// Allows checking partial chunks across frame boundaries while rejecting invalid byte sequences early.
pub struct IncrementalUtf8Validator {
    pub pending: [4]u8,
    pub pending_len: usize,

    pub static fn init(): IncrementalUtf8Validator {
        return IncrementalUtf8Validator {
            pending: [ 0, 0, 0, 0 ],
            pending_len: 0,
        };
    }

    pub fn reset(*_) {
        _.pending_len = 0;
    }

    fn expectedSeqLen(lead: u8): usize {
        if (lead < 0x80) return 1;
        if (lead >= 0xC2 && lead <= 0xDF) return 2;
        if (lead >= 0xE0 && lead <= 0xEF) return 3;
        if (lead >= 0xF0 && lead <= 0xF4) return 4;
        return 0;
    }

    /// Feeds the next chunk of a fragmented text message.
    /// Returns `false` immediately if an invalid UTF-8 sequence is encountered.
    pub fn push(*_, chunk: []const u8): bool {
        let offset: usize = 0;
        // Complete any pending multi-byte sequence from the previous fragment
        if (_.pending_len > 0) {
            const need = expectedSeqLen(_.pending[0]);
            if (need == 0) return false;
            while (_.pending_len < need && offset < chunk.len) {
                _.pending[_.pending_len] = chunk[offset];
                _.pending_len += 1;
                offset += 1;
            }
            if (_.pending_len < need) {
                return true;
            }
            if (!std.unicode.utf8ValidateSlice(_.pending[0..need])) {
                return false;
            }
            _.pending_len = 0;
        }

        const rem = chunk[offset..];
        if (rem.len == 0) return true;

        // Find the last potentially incomplete multi-byte start at the tail (up to 3 bytes)
        let tail_start = rem.len;
        let back: usize = 1;
        while (back <= 3 && back <= rem.len) {
            const b = rem[rem.len - back];
            if ((b & 0xC0) != 0x80) {
                const seq_len = expectedSeqLen(b);
                if (seq_len == 0) return false;
                if (seq_len > back) {
                    tail_start = rem.len - back;
                }
                break;
            }
            back += 1;
        }

        if (!std.unicode.utf8ValidateSlice(rem[0..tail_start])) {
            return false;
        }
        const trailing = rem[tail_start..];
        if (trailing.len > 0) {
            if (trailing.len > 3) return false;
            @memcpy(_.pending[0..trailing.len], trailing);
            _.pending_len = trailing.len;
        }
        return true;
    }

    /// Must be called on the final fragment (`FIN=1`); returns `false` if a trailing sequence is incomplete.
    pub fn finish(*_): bool {
        const ok = _.pending_len == 0;
        _.pending_len = 0;
        return ok;
    }
}

/// Incremental buffered WebSocket stream combining an internal read buffer with `Receiver`.
/// Supports feeding arbitrary chunk sizes (even 1 byte at a time) and compacting consumed data.
pub struct BufferedReceiver {
    pub receiver: Receiver,
    pub read_buf: std.ArrayListUnmanaged(u8),
    pub read_pos: usize,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, cfg: ConnectionConfig): BufferedReceiver {
        return BufferedReceiver {
            receiver: Receiver.init(alloc, cfg),
            read_buf: .empty,
            read_pos: 0,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.receiver.deinit();
        _.read_buf.deinit(_.alloc);
    }

    /// Appends newly arrived bytes from the transport into the internal receive buffer.
    pub fn feed(*_, bytes: []const u8): !void {
        if (_.read_pos > 0 && _.read_pos == _.read_buf.items.len) {
            _.read_buf.clearRetainingCapacity();
            _.read_pos = 0;
        }
        try _.read_buf.appendSlice(_.alloc, bytes);
    }

    /// Attempts to decode the next complete `Incoming` event from buffered bytes.
    /// Returns `null` if more bytes are needed from the transport.
    pub fn nextEvent(*_): !Incoming? {
        const ev = try _.receiver.receiveFromSlice(_.read_buf.items, &_.read_pos);
        if (_.read_pos >= 4096 && _.read_pos * 2 >= _.read_buf.items.len) {
            _.compact();
        }
        return ev;
    }

    /// Compacts unconsumed bytes to the front of `read_buf`.
    pub fn compact(*_) {
        if (_.read_pos == 0) return;
        const remaining = _.read_buf.items.len - _.read_pos;
        if (remaining > 0) {
            std.mem.copyForwards(u8, _.read_buf.items[0..remaining], _.read_buf.items[_.read_pos..]);
        }
        _.read_buf.items.len = remaining;
        _.read_pos = 0;
    }

    /// Number of unconsumed bytes currently buffered.
    pub fn bufferedLen(): usize {
        return _.read_buf.items.len - _.read_pos;
    }

    /// Returns true if the receiver has received a Close frame.
    pub fn isClosed(): bool {
        return _.receiver.isClosed();
    }
}

/// Convenience helper: sends a UTF-8 text message fragmented into chunks of `chunk_size` bytes.
pub fn sendTextFragmented(sender: *Sender, text: []const u8, chunk_size: usize): !usize {
    if (sender.closed) return ConnectionError.Closed;
    if (!std.unicode.utf8ValidateSlice(text)) return ConnectionError.InvalidUtf8;
    const step: usize = if (chunk_size == 0) 1 else chunk_size;
    let written: usize = 0;
    let offset: usize = 0;
    let first = true;
    while (offset < text.len || first) {
        const end = @min(offset + step, text.len);
        const fin = end >= text.len;
        const op: OpCode = if (first) .Text else .Continue;
        let hdr = Header.new(op);
        hdr.setFin(fin);
        hdr.setLen(end - offset);
        if (sender.mode == .Client) {
            sender.mask_state ^= sender.mask_state << 13;
            sender.mask_state ^= sender.mask_state >> 17;
            sender.mask_state ^= sender.mask_state << 5;
            hdr.setMask(sender.mask_state);
        }
        written += try sender.codec.encodeFrame(hdr, text[offset..end], &sender.out_buf, sender.alloc);
        offset = end;
        first = false;
        if (text.len == 0) break;
    }
    return written;
}

/// Convenience helper: builds an automatic Pong response for any pending Ping in `receiver`.
pub fn flushPendingPong(receiver: *Receiver, sender: *Sender): !usize {
    if (receiver.pending_pongs.items.len == 0) return 0;
    const slice125 = try ByteSlice125.new(receiver.pending_pongs.items);
    const n = try sender.sendPong(slice125);
    receiver.pending_pongs.clearRetainingCapacity();
    return n;
}
