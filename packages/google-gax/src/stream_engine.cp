// packages/google-gax/src/stream_engine.cp
// Extended gRPC & REST streaming sessions (`streamingCalls/` + `streamArrayParser.js`):
// ServerStreamSession with resume tokens, ClientStreamSession with flow-control credits,
// BidiStreamSession duplex pump, and HTTP chunked-transfer + JSON-array stream decoder.

const std = @import("std");
import { trim } from "cap:ascii";
import { Status } from "./status.cp";
import { StreamType, StreamState, StreamArrayParser } from "./streaming.cp";
import { GrpcFrameStreamDecoder, encodeGrpcFrame } from "./grpc_framing.cp";

/// Server-streaming session with automatic reconnect & resume token tracking.
pub struct ServerStreamSession {
    pub state: StreamState;
    pub resumeToken: string;
    pub messagesReceived: u64;
    pub reconnectCount: u32;
    pub maxReconnects: u32;
    pub lastStatus: Status;
    pub frameDecoder: GrpcFrameStreamDecoder;

    pub static fn init(maxReconnects: u32): ServerStreamSession {
        return ServerStreamSession{
            state: StreamState.Open,
            resumeToken: "",
            messagesReceived: 0,
            reconnectCount: 0,
            maxReconnects: maxReconnects,
            lastStatus: Status.OK,
            frameDecoder: GrpcFrameStreamDecoder.init(16 * 1024 * 1024),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.frameDecoder.deinit(alloc);
    }

    pub fn onBytes(*_, alloc: std.mem.Allocator, chunk: []const u8): void! {
        try _.frameDecoder.pushBytes(alloc, chunk);
    }

    pub fn nextMessage(*_, alloc: std.mem.Allocator): ([]u8)?! {
        if (msg := try _.frameDecoder.popFrame(alloc)) {
            _.messagesReceived += 1;
            return msg;
        }
        return null;
    }

    pub fn updateResumeToken(*_, token: string) {
        _.resumeToken = token;
    }

    /// Evaluate whether stream should reconnect after an error status (e.g. UNAVAILABLE).
    pub fn onStreamError(*_, code: Status): bool {
        _.lastStatus = code;
        const retryable = (code == Status.UNAVAILABLE || code == Status.INTERNAL || code == Status.RESOURCE_EXHAUSTED);
        if (retryable && _.reconnectCount < _.maxReconnects) {
            _.reconnectCount += 1;
            _.state = StreamState.Open;
            return true;
        }
        _.state = StreamState.Errored;
        return false;
    }

    pub fn finish(*_) {
        _.state = StreamState.Ended;
        _.lastStatus = Status.OK;
    }
}

/// Client-streaming session with flow-control credit window and wire frame batching.
pub struct ClientStreamSession {
    pub state: StreamState;
    pub maxPendingFrames: usize;
    pub encodedFrames: std.ArrayListUnmanaged([]u8);
    pub totalBytesQueued: u64;
    pub totalFramesSent: u64;

    pub static fn init(maxPendingFrames: usize): ClientStreamSession {
        return ClientStreamSession{
            state: StreamState.Open,
            maxPendingFrames: if (maxPendingFrames > 0) maxPendingFrames else 64,
            encodedFrames: .empty,
            totalBytesQueued: 0,
            totalFramesSent: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.encodedFrames.items.len) {
            unsafe { alloc.free(_.encodedFrames.items[i]); }
            i += 1;
        }
        _.encodedFrames.deinit(alloc);
    }

    pub fn hasWriteCredit(): bool {
        return _.state == StreamState.Open && _.encodedFrames.items.len < _.maxPendingFrames;
    }

    pub fn sendPayload(*_, alloc: std.mem.Allocator, payload: []const u8, compressed: bool): bool! {
        if (!_.hasWriteCredit()) return false;
        const frame = try encodeGrpcFrame(alloc, payload, compressed);
        try _.encodedFrames.append(alloc, frame);
        _.totalBytesQueued += u64(frame.len);
        _.totalFramesSent += 1;
        return true;
    }

    pub fn drainNextFrame(*_): ([]u8)? {
        if (_.encodedFrames.items.len == 0) return null;
        return _.encodedFrames.orderedRemove(0);
    }

    pub fn halfClose(*_) {
        if (_.state == StreamState.Open) _.state = StreamState.HalfClosed;
    }
}

/// Full-duplex bidirectional streaming session (`StreamType.BidiStreaming`).
pub struct BidiStreamSession {
    pub clientSide: ClientStreamSession;
    pub serverSide: ServerStreamSession;

    pub static fn init(maxPendingFrames: usize, maxReconnects: u32): BidiStreamSession {
        return BidiStreamSession{
            clientSide: ClientStreamSession.init(maxPendingFrames),
            serverSide: ServerStreamSession.init(maxReconnects),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.clientSide.deinit(alloc);
        _.serverSide.deinit(alloc);
    }

    pub fn write(*_, alloc: std.mem.Allocator, payload: []const u8): bool! {
        return _.clientSide.sendPayload(alloc, payload, false);
    }

    pub fn feedInbound(*_, alloc: std.mem.Allocator, wireBytes: []const u8): void! {
        try _.serverSide.onBytes(alloc, wireBytes);
    }

    pub fn readInbound(*_, alloc: std.mem.Allocator): ([]u8)?! {
        return _.serverSide.nextMessage(alloc);
    }
}

/// Incremental HTTP/1.1 Transfer-Encoding: chunked decoder feeding `StreamArrayParser` (REST streaming fallback).
pub struct RestChunkedArrayStream {
    pub arrayParser: StreamArrayParser;
    pub totalDecodedBytes: u64;
    pub done: bool;

    pub static fn init(): RestChunkedArrayStream {
        return RestChunkedArrayStream{
            arrayParser: StreamArrayParser.init(),
            totalDecodedBytes: 0,
            done: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.arrayParser.deinit(alloc);
    }

    /// Decode a complete or partial HTTP/1.1 chunked body (`<hex>\r\n<bytes>\r\n...0\r\n\r\n`)
    /// and extract all completed JSON objects from the streamed array.
    pub fn feedChunkedBody(*_, alloc: std.mem.Allocator, raw: []const u8): std.ArrayListUnmanaged([]u8)! {
        let allObjs: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < allObjs.items.len) {
                unsafe { alloc.free(allObjs.items[k]); }
                k += 1;
            }
            allObjs.deinit(alloc);
        }

        let pos: usize = 0;
        while (pos < raw.len) {
            const crlf = std.mem.indexOfPos(u8, raw, pos, "\r\n") orelse break;
            const sizeStr = trim(raw[pos..crlf]);
            const chunkLen = std.fmt.parseInt(usize, sizeStr, 16) catch break;
            pos = crlf + 2;
            if (chunkLen == 0) {
                _.done = true;
                break;
            }
            if (pos + chunkLen > raw.len) break;
            const chunkData = raw[pos .. pos + chunkLen];
            _.totalDecodedBytes += u64(chunkLen);
            let objs = try _.arrayParser.feed(alloc, chunkData);
            defer objs.deinit(alloc);
            let i: usize = 0;
            while (i < objs.items.len) {
                try allObjs.append(alloc, objs.items[i]);
                i += 1;
            }
            pos += chunkLen;
            if (pos + 2 <= raw.len && raw[pos] == '\r' && raw[pos + 1] == '\n') {
                pos += 2;
            }
        }
        return allObjs;
    }
}
