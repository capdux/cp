// packages/google-gax/src/streaming.cp
// Pure-CP port of `google-gax@6.18.0` `streamingCalls/` and `streamArrayParser.js`.

const std = @import("std");
import { Status } from "./status.cp";

/// gRPC streaming mode (`StreamType` in `streamingCalls/streaming.js`).
pub enum StreamType {
    ServerStreaming = 1,
    ClientStreaming = 2,
    BidiStreaming = 3,
}

/// Stream descriptor (`StreamDescriptor`).
pub struct StreamDescriptor {
    pub streamType: StreamType = StreamType.ServerStreaming;
    pub rest: bool = false;
}

/// Lifecycle state of a `StreamProxy`.
pub enum StreamState {
    Init = 0,
    Open = 1,
    HalfClosed = 2,
    Ended = 3,
    Cancelled = 4,
    Errored = 5,
}

/// Buffered streaming call proxy (`StreamProxy` in `streamingCalls/streaming.js`).
pub struct StreamProxy {
    pub streamType: StreamType;
    pub state: StreamState;
    pub corked: bool;
    pub outboundQueue: std.ArrayListUnmanaged(string);
    pub inboundQueue: std.ArrayListUnmanaged(string);
    pub lastStatus: Status;
    pub retryAttempts: u32;

    pub static fn init(streamType: StreamType): StreamProxy {
        return StreamProxy{
            streamType: streamType,
            state: StreamState.Init,
            corked: true,
            outboundQueue: .empty,
            inboundQueue: .empty,
            lastStatus: Status.OK,
            retryAttempts: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.outboundQueue.deinit(alloc);
        _.inboundQueue.deinit(alloc);
    }

    pub fn open(*_) {
        _.state = StreamState.Open;
        _.corked = false;
    }

    pub fn write(*_, alloc: std.mem.Allocator, msg: string): bool! {
        if (_.state == StreamState.Cancelled || _.state == StreamState.Errored || _.state == StreamState.HalfClosed || _.state == StreamState.Ended) {
            return false;
        }
        try _.outboundQueue.append(alloc, msg);
        return true;
    }

    pub fn pushInbound(*_, alloc: std.mem.Allocator, msg: string): void! {
        try _.inboundQueue.append(alloc, msg);
    }

    pub fn readInbound(*_): string? {
        if (_.inboundQueue.items.len == 0) return null;
        return _.inboundQueue.orderedRemove(0);
    }

    pub fn halfClose(*_) {
        if (_.state == StreamState.Open) _.state = StreamState.HalfClosed;
    }

    pub fn end(*_) {
        _.state = StreamState.Ended;
        _.lastStatus = Status.OK;
    }

    pub fn cancel(*_) {
        _.state = StreamState.Cancelled;
        _.lastStatus = Status.CANCELLED;
    }

    pub fn fail(*_, code: Status) {
        _.state = StreamState.Errored;
        _.lastStatus = code;
    }
}

/// Incremental JSON array streaming parser (`StreamArrayParser` in `src/streamArrayParser.js`).
/// Splits an arbitrary chunked JSON array `[ { ... }, { ... } ]` into individual complete JSON object slices.
pub struct StreamArrayParser {
    pub buf: std.ArrayListUnmanaged(u8);
    pub depth: i32;
    pub inString: bool;
    pub escaped: bool;
    pub insideArray: bool;
    pub objStart: usize?;
    pub objectsEmitted: u64;

    pub static fn init(): StreamArrayParser {
        return StreamArrayParser{
            buf: .empty,
            depth: 0,
            inString: false,
            escaped: false,
            insideArray: false,
            objStart: null,
            objectsEmitted: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    /// Feed a chunk of bytes and extract any complete top-level JSON objects from the array.
    pub fn feed(*_, alloc: std.mem.Allocator, chunk: []const u8): std.ArrayListUnmanaged([]u8)! {
        let emitted: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < emitted.items.len) {
                unsafe { alloc.free(emitted.items[k]); }
                k += 1;
            }
            emitted.deinit(alloc);
        }

        const scanStart = _.buf.items.len;
        try _.buf.appendSlice(alloc, chunk);

        let i = scanStart;
        while (i < _.buf.items.len) {
            const ch = _.buf.items[i];
            if (_.inString) {
                if (_.escaped) {
                    _.escaped = false;
                } else if (ch == '\\') {
                    _.escaped = true;
                } else if (ch == '"') {
                    _.inString = false;
                }
                i += 1;
                continue;
            }

            if (ch == '"') {
                _.inString = true;
            } else if (!_.insideArray) {
                if (ch == '[') _.insideArray = true;
            } else if (ch == '{') {
                if (_.depth == 0) _.objStart = i;
                _.depth += 1;
            } else if (ch == '}') {
                _.depth -= 1;
                if (_.depth == 0) {
                    if (s := _.objStart) {
                        const objCopy = try unsafe { alloc.dupe(u8, _.buf.items[s .. i + 1]) };
                        try emitted.append(alloc, objCopy);
                        _.objectsEmitted += 1;
                        _.objStart = null;
                    }
                }
            } else if (ch == ']' && _.depth == 0) {
                _.insideArray = false;
            }
            i += 1;
        }
        return emitted;
    }
}
