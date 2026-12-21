const std = @import("std");

pub const DEFAULT_HIGH_WATER_MARK: usize = 16384;

pub error StreamError {
    StreamDestroyed,
    StreamLocked,
    StreamEnded,
    StreamErrored,
    Aborted,
    OutOfMemory,
}

pub struct StreamState {
    pub readable: bool = false,
    pub writable: bool = false,
    pub ending: bool = false,
    pub ended: bool = false,
    pub finishing: bool = false,
    pub finished: bool = false,
    pub destroying: bool = false,
    pub destroyed: bool = false,
    pub disturbed: bool = false,
    pub error_msg: string? = null,
    pub high_water_mark: usize = DEFAULT_HIGH_WATER_MARK,
    pub buffered_bytes: usize = 0,
}

pub fn isStream(state: *const StreamState): bool {
    return state.readable or state.writable;
}

pub fn isEnding(state: *const StreamState): bool {
    return state.ending;
}

pub fn isEnded(state: *const StreamState): bool {
    return state.ended;
}

pub fn isFinishing(state: *const StreamState): bool {
    return state.finishing;
}

pub fn isFinished(state: *const StreamState): bool {
    return state.finished;
}

pub fn isDisturbed(state: *const StreamState): bool {
    return state.disturbed;
}

pub fn getStreamError(state: *const StreamState): string? {
    return state.error_msg;
}

pub fn isErrored(state: *const StreamState): bool {
    return state.error_msg != null;
}

pub fn isReadable(state: *const StreamState): bool {
    return state.readable and !state.destroying and !state.ended;
}

pub fn isWritable(state: *const StreamState): bool {
    return state.writable and !state.destroying and !state.finishing;
}

pub struct AbortSignal {
    pub aborted: bool = false,
    pub reason: string? = null,

    pub static fn init(): AbortSignal {
        return AbortSignal{};
    }

    pub fn abort(*_, reason: string?) {
        _.aborted = true;
        _.reason = reason ?? "AbortError";
    }
}

pub struct ChunkQueue {
    allocator: std.mem.Allocator,
    chunks: std.ArrayListUnmanaged([]u8),
    pub buffered_bytes: usize = 0,

    pub static fn init(allocator: std.mem.Allocator): ChunkQueue {
        return ChunkQueue{ .allocator = allocator, .chunks = .empty };
    }

    pub fn deinit(*_) {
        for (c in _.chunks.items) {
            unsafe { _.allocator.free(c); }
        }
        _.chunks.deinit(_.allocator);
        _.buffered_bytes = 0;
    }

    pub fn pushBack(*_, data: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, data) };
        try _.chunks.append(_.allocator, dup);
        _.buffered_bytes += dup.len;
    }

    pub fn pushFront(*_, data: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, data) };
        try _.chunks.insert(_.allocator, 0, dup);
        _.buffered_bytes += dup.len;
    }

    pub fn popFront(*_): ([]u8)? {
        if (_.chunks.items.len == 0) return null;
        const item = _.chunks.orderedRemove(0);
        if (_.buffered_bytes >= item.len) {
            _.buffered_bytes -= item.len;
        } else {
            _.buffered_bytes = 0;
        }
        return item;
    }

    pub fn len(): usize {
        return _.chunks.items.len;
    }

    pub fn clear(*_) {
        for (c in _.chunks.items) {
            unsafe { _.allocator.free(c); }
        }
        _.chunks.clearRetainingCapacity();
        _.buffered_bytes = 0;
    }
}
