// packages/google-gax/src/streaming.cp
// Pure-CP port of `google-gax@6.18.0` `streamingCalls/` and `streamArrayParser.js`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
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
    pub outboundQueue: ManagedVec<string>? = null;
    pub inboundQueue: ManagedVec<string>? = null;
    pub lastStatus: Status;
    pub retryAttempts: u32;

    pub static fn init(streamType: StreamType): StreamProxy {
        return StreamProxy{
            streamType: streamType,
            state: StreamState.Init,
            corked: true,
            outboundQueue: null,
            inboundQueue: null,
            lastStatus: Status.OK,
            retryAttempts: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.outboundQueue != null) {
            const v = &_.outboundQueue.?;
            v.deinit();
            _.outboundQueue = null;
        }
        if (_.inboundQueue != null) {
            const v = &_.inboundQueue.?;
            v.deinit();
            _.inboundQueue = null;
        }
    }

    pub fn open(*_) {
        _.state = StreamState.Open;
        _.corked = false;
    }

    pub fn write(*_, alloc: std.mem.Allocator, msg: string): bool! {
        if (_.state == StreamState.Cancelled || _.state == StreamState.Errored || _.state == StreamState.HalfClosed || _.state == StreamState.Ended) {
            return false;
        }
        if (_.outboundQueue == null) {
            _.outboundQueue = ManagedVec<string>.init(alloc);
        }
        const v = &_.outboundQueue.?;
        try v.push(msg);
        return true;
    }

    pub fn pushInbound(*_, alloc: std.mem.Allocator, msg: string): void! {
        if (_.inboundQueue == null) {
            _.inboundQueue = ManagedVec<string>.init(alloc);
        }
        const v = &_.inboundQueue.?;
        try v.push(msg);
    }

    pub fn readInbound(*_): string? {
        if (_.inboundQueue == null) return null;
        const v = &_.inboundQueue.?;
        if (v.length() == 0) return null;
        return v.orderedRemove(0);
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
    pub buf: OwnedBytes? = null;
    pub depth: i32;
    pub inString: bool;
    pub escaped: bool;
    pub insideArray: bool;
    pub objStart: usize?;
    pub objectsEmitted: u64;

    pub static fn init(): StreamArrayParser {
        return StreamArrayParser{
            buf: null,
            depth: 0,
            inString: false,
            escaped: false,
            insideArray: false,
            objStart: null,
            objectsEmitted: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.buf != null) {
            const b = &_.buf.?;
            b.deinit();
            _.buf = null;
        }
    }

    /// Feed a chunk of bytes and extract any complete top-level JSON objects from the array.
    pub fn feed(*_, alloc: std.mem.Allocator, chunk: []const u8): ManagedVec<[]u8>! {
        let emitted = ManagedVec<[]u8>.init(alloc);
        errdefer {
            const es = emitted.asSlice();
            let k: usize = 0;
            while (k < es.len) {
                unsafe { alloc.free(es[k]); }
                k += 1;
            }
            emitted.deinit();
        }

        if (_.buf == null) {
            _.buf = OwnedBytes.init(alloc);
        }
        const b = &_.buf.?;
        const scanStart = b.length();
        try b.appendSlice(chunk);
        const bslice = b.asSlice();

        let i = scanStart;
        while (i < bslice.len) {
            const ch = bslice[i];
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
                        const objCopy = try unsafe { alloc.dupe(u8, bslice[s .. i + 1]) };
                        try emitted.push(objCopy);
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
