// Stack frame representation (Symbol, RawFrame, UnresolvedFrames, Frames).
// Mirrors crates.io/pprof src/frames.rs.

const std = @import("std");

pub const MAX_DEPTH: usize = 128;
pub const MAX_THREAD_NAME: usize = 16;

/// Resolved symbol metadata for a single stack frame (inline or regular function).
pub struct Symbol {
    pub name: string;
    pub addr: usize;
    pub lineno: u32?;
    pub filename: string?;

    pub static fn init(name: string, addr: usize, lineno: u32?, filename: string?): Symbol {
        return Symbol{
            .name = name,
            .addr = addr,
            .lineno = lineno,
            .filename = filename,
        };
    }

    pub static fn unknown(addr: usize): Symbol {
        return Symbol{
            .name = "Unknown",
            .addr = addr,
            .lineno = null,
            .filename = null,
        };
    }

    pub fn displayName(): string {
        if (_.name.len == 0) {
            return "Unknown";
        }
        return _.name;
    }

    pub fn eql(other: Symbol): bool {
        if (_.addr != other.addr) {
            return false;
        }
        if (!std.mem.eql(u8, _.name, other.name)) {
            return false;
        }
        if (la := _.lineno) {
            if (lb := other.lineno) {
                if (la != lb) {
                    return false;
                }
            } else {
                return false;
            }
        } else if (other.lineno != null) {
            return false;
        }
        if (fa := _.filename) {
            if (fb := other.filename) {
                return std.mem.eql(u8, fa, fb);
            }
            return false;
        }
        return other.filename == null;
    }

    pub fn hash64(): u64 {
        let h: u64 = 14695981039346656037;
        h = fnvMixU64(h, @as(u64, _.addr));
        h = fnvMixBytes(h, _.name);
        if (ln := _.lineno) {
            h = fnvMixU64(h, @as(u64, ln));
        }
        if (fnm := _.filename) {
            h = fnvMixBytes(h, fnm);
        }
        return h;
    }
}

/// Raw unresolved instruction pointer frame captured during sampling.
pub struct RawFrame {
    pub ip: usize;
    pub symbolAddr: usize;

    pub static fn init(ip: usize): RawFrame {
        return RawFrame{ .ip = ip, .symbolAddr = ip };
    }

    pub static fn withSymbolAddr(ip: usize, symbolAddr: usize): RawFrame {
        return RawFrame{ .ip = ip, .symbolAddr = symbolAddr };
    }

    pub fn eql(other: RawFrame): bool {
        return _.ip == other.ip;
    }
}

/// Fixed-size, signal-safe unresolved stack capture (no heap allocation on capture).
pub struct UnresolvedFrames {
    pub frames: [MAX_DEPTH]RawFrame;
    pub depth: usize;
    pub threadName: [MAX_THREAD_NAME]u8;
    pub threadNameLen: usize;
    pub threadId: u64;

    pub static fn empty(): UnresolvedFrames {
        return UnresolvedFrames{
            .frames = undefined,
            .depth = 0,
            .threadName = undefined,
            .threadNameLen = 0,
            .threadId = 0,
        };
    }

    pub static fn init(threadName: string, threadId: u64): UnresolvedFrames {
        let uf = UnresolvedFrames.empty();
        uf.setThreadName(threadName);
        uf.threadId = threadId;
        return uf;
    }

    pub fn setThreadName(*_, name: string) {
        const n = @min(name.len, MAX_THREAD_NAME);
        std.mem.copyForwards(u8, _.threadName[0..n], name[0..n]);
        _.threadNameLen = n;
    }

    pub fn threadNameStr(): string {
        return _.threadName[0.._.threadNameLen];
    }

    pub fn pushIp(*_, ip: usize): bool {
        if (_.depth >= MAX_DEPTH) {
            return false;
        }
        _.frames[_.depth] = RawFrame.init(ip);
        _.depth += 1;
        return true;
    }

    pub fn pushFrame(*_, frame: RawFrame): bool {
        if (_.depth >= MAX_DEPTH) {
            return false;
        }
        _.frames[_.depth] = frame;
        _.depth += 1;
        return true;
    }

    pub fn slice(): []const RawFrame {
        return _.frames[0.._.depth];
    }

    pub fn eql(other: UnresolvedFrames): bool {
        if (_.depth != other.depth or _.threadId != other.threadId or _.threadNameLen != other.threadNameLen) {
            return false;
        }
        if (!std.mem.eql(u8, _.threadName[0.._.threadNameLen], other.threadName[0..other.threadNameLen])) {
            return false;
        }
        let i: usize = 0;
        while (i < _.depth) : (i += 1) {
            if (!_.frames[i].eql(other.frames[i])) {
                return false;
            }
        }
        return true;
    }

    pub fn hash64(): u64 {
        let h: u64 = 14695981039346656037;
        h = fnvMixU64(h, _.threadId);
        h = fnvMixBytes(h, _.threadName[0.._.threadNameLen]);
        h = fnvMixU64(h, @as(u64, _.depth));
        let i: usize = 0;
        while (i < _.depth) : (i += 1) {
            h = fnvMixU64(h, @as(u64, _.frames[i].ip));
        }
        return h;
    }
}

/// Resolved stack trace with symbol names, file/line info, and thread metadata.
pub struct Frames {
    pub symbols: std.ArrayListUnmanaged(Symbol);
    pub threadName: [MAX_THREAD_NAME]u8;
    pub threadNameLen: usize;
    pub threadId: u64;

    pub static fn init(threadName: string, threadId: u64): Frames {
        let f = Frames{
            .symbols = std.ArrayListUnmanaged(Symbol).empty,
            .threadName = undefined,
            .threadNameLen = 0,
            .threadId = threadId,
        };
        f.setThreadName(threadName);
        return f;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.symbols.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !Frames {
        let out = Frames{
            .symbols = std.ArrayListUnmanaged(Symbol).empty,
            .threadName = _.threadName,
            .threadNameLen = _.threadNameLen,
            .threadId = _.threadId,
        };
        errdefer out.deinit(allocator);
        try out.symbols.appendSlice(allocator, _.symbols.items);
        return out;
    }

    pub fn setThreadName(*_, name: string) {
        const n = @min(name.len, MAX_THREAD_NAME);
        std.mem.copyForwards(u8, _.threadName[0..n], name[0..n]);
        _.threadNameLen = n;
    }

    pub fn threadNameStr(): string {
        return _.threadName[0.._.threadNameLen];
    }

    pub fn pushSymbol(*_, allocator: std.mem.Allocator, sym: Symbol): !void {
        try _.symbols.append(allocator, sym);
    }

    pub fn depth(): usize {
        return _.symbols.items.len;
    }

    pub fn eql(other: Frames): bool {
        if (_.threadId != other.threadId or _.threadNameLen != other.threadNameLen) {
            return false;
        }
        if (!std.mem.eql(u8, _.threadName[0.._.threadNameLen], other.threadName[0..other.threadNameLen])) {
            return false;
        }
        if (_.symbols.items.len != other.symbols.items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.symbols.items.len) : (i += 1) {
            if (!_.symbols.items[i].eql(other.symbols.items[i])) {
                return false;
            }
        }
        return true;
    }

    pub fn hash64(): u64 {
        let h: u64 = 14695981039346656037;
        h = fnvMixU64(h, _.threadId);
        h = fnvMixBytes(h, _.threadName[0.._.threadNameLen]);
        let i: usize = 0;
        while (i < _.symbols.items.len) : (i += 1) {
            h = fnvMixU64(h, _.symbols.items[i].hash64());
        }
        return h;
    }

    /// Formats the stack as a folded flamegraph line (root-to-leaf, semicolon-separated).
    pub fn formatFoldedAlloc(allocator: std.mem.Allocator, includeThread: bool): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let wroteAny = false;
        if (includeThread and _.threadNameLen > 0) {
            try out.appendSlice(allocator, _.threadName[0.._.threadNameLen]);
            wroteAny = true;
        }
        // Frames are stored leaf-first (like backtrace); flamegraph expects root-first
        let i = _.symbols.items.len;
        while (i > 0) {
            i -= 1;
            if (wroteAny) {
                try out.append(allocator, ';');
            }
            try out.appendSlice(allocator, _.symbols.items[i].displayName());
            wroteAny = true;
        }
        return out.toOwnedSlice(allocator);
    }
}

pub fn fnvMixBytes(seed: u64, bytes: []const u8): u64 {
    let h = seed;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        h ^= @as(u64, bytes[i]);
        h = h *% 1099511628211;
    }
    return h;
}

pub fn fnvMixU64(seed: u64, v: u64): u64 {
    let h = seed ^ v;
    h = h *% 1099511628211;
    return h;
}
