// packages/chromium-bidi/src/utils_core.cp
// Pure-CP port of `chromium-bidi@161.0.8208-0` `src/utils/`:
// Buffer, Deferred, EventEmitter, IdWrapper, Mutex, ProcessingQueue, uuid, unitConversions,
// graphemeTools, urlHelpers, cdpErrorConstants, and log.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase, trim } from "cap:ascii";

/// CDP protocol error constants (`src/utils/cdpErrorConstants.js`).
pub const CDP_ERR_INVALID_PARAMS: i32 = -32602;
pub const CDP_ERR_INTERNAL: i32 = -32603;
pub const CDP_ERR_METHOD_NOT_FOUND: i32 = -32601;
pub const CDP_ERR_SESSION_CLOSED: i32 = -32001;

/// Bounded FIFO ring buffer (`src/utils/Buffer.js`).
pub struct BoundedStringBuffer {
    pub capacity: usize;
    pub items: ManagedVec<string>;
    pub evictedCount: u64;

    pub static fn init(capacity: usize): BoundedStringBuffer {
        return BoundedStringBuffer{
            capacity: if (capacity > 0) capacity else 100,
            items: ManagedVec<string>.init(std.heap.page_allocator),
            evictedCount: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.items.deinit();
    }

    pub fn add(*_, alloc: std.mem.Allocator, value: string): void! {
        if (_.items.items.len >= _.capacity) {
            * = _.items.orderedRemove(0);
            _.evictedCount += 1;
        }
        if (_.items.capacity() == 0) _.items.alloc = alloc;
        try _.items.push(value);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }
}

/// Deferred promise-like state container (`src/utils/Deferred.js`).
pub enum DeferredState {
    Pending = 0,
    Resolved = 1,
    Rejected = 2,
}

pub struct DeferredString {
    pub state: DeferredState;
    pub value: string;
    pub errorMessage: string;

    pub static fn init(): DeferredString {
        return DeferredString{
            state: DeferredState.Pending,
            value: "",
            errorMessage: "",
        };
    }

    pub fn resolve(*_, val: string) {
        if (_.state != DeferredState.Pending) return;
        _.value = val;
        _.state = DeferredState.Resolved;
    }

    pub fn reject(*_, errMsg: string) {
        if (_.state != DeferredState.Pending) return;
        _.errorMessage = errMsg;
        _.state = DeferredState.Rejected;
    }

    pub fn isFinished(): bool {
        return _.state != DeferredState.Pending;
    }
}

/// Monotonic unique ID generator (`src/utils/IdWrapper.js`).
pub struct IdWrapper {
    pub counter: u64;

    pub static fn init(): IdWrapper {
        return IdWrapper{ counter: 0 };
    }

    pub fn nextId(*_): u64 {
        _.counter += 1;
        return _.counter;
    }
}

/// Cooperative async mutex state tracker (`src/utils/Mutex.js`).
pub struct CooperativeMutex {
    pub locked: bool;
    pub ownerId: u64;
    pub waiterCount: usize;
    pub acquisitions: u64;

    pub static fn init(): CooperativeMutex {
        return CooperativeMutex{
            locked: false,
            ownerId: 0,
            waiterCount: 0,
            acquisitions: 0,
        };
    }

    pub fn tryLock(*_, ownerId: u64): bool {
        if (_.locked) {
            _.waiterCount += 1;
            return false;
        }
        _.locked = true;
        _.ownerId = ownerId;
        _.acquisitions += 1;
        return true;
    }

    pub fn unlock(*_, ownerId: u64): bool {
        if (!_.locked || _.ownerId != ownerId) return false;
        _.locked = false;
        _.ownerId = 0;
        if (_.waiterCount > 0) _.waiterCount -= 1;
        return true;
    }
}

/// Sequential event processing queue (`src/utils/ProcessingQueue.js`).
pub struct ProcessingQueue {
    pub pending: ManagedVec<string>;
    pub processed: u64;
    pub isProcessing: bool;

    pub static fn init(): ProcessingQueue {
        return ProcessingQueue{
            pending: ManagedVec<string>.init(std.heap.page_allocator),
            processed: 0,
            isProcessing: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.pending.deinit();
    }

    pub fn enqueue(*_, alloc: std.mem.Allocator, item: string): void! {
        if (_.pending.capacity() == 0) _.pending.alloc = alloc;
        try _.pending.push(item);
    }

    pub fn drainNext(*_): string? {
        if (_.pending.items.len == 0) {
            _.isProcessing = false;
            return null;
        }
        _.isProcessing = true;
        _.processed += 1;
        return _.pending.orderedRemove(0);
    }

    pub fn pendingCount(): usize {
        return _.pending.items.len;
    }
}

/// Unit conversion helpers for `browsingContext.print` (`src/utils/unitConversions.js`).
pub const CM_TO_INCHES: f64 = 1.0 / 2.54;

pub fn cmToInches(cm: f64): f64 {
    return cm * CM_TO_INCHES;
}

pub fn inchesToCm(inches: f64): f64 {
    return inches * 2.54;
}

pub fn pxToInches(px: f64): f64 {
    return px / 96.0;
}

/// Count UTF-8 code points (grapheme approximation for `src/utils/graphemeTools.js`).
pub fn countUtf8Codepoints(s: string): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if ((b & 0xc0) != 0x80) count += 1;
        i += 1;
    }
    return count;
}

/// Deterministic UUIDv4 generator (`src/utils/uuid.js`).
pub struct UuidGenerator {
    pub state: u64;

    pub static fn init(seed: u64): UuidGenerator {
        return UuidGenerator{ state: if (seed != 0) seed else 0xabcdef0123456789 };
    }

    fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        _.state = x;
        return x;
    }

    pub fn generate(*_, alloc: std.mem.Allocator): []u8! {
        let bytes: [16]u8 = undefined;
        std.mem.writeInt(u64, bytes[0..8], _.nextU64(), .big);
        std.mem.writeInt(u64, bytes[8..16], _.nextU64(), .big);
        bytes[6] = (bytes[6] & 0x0f) | 0x40;
        bytes[8] = (bytes[8] & 0x3f) | 0x80;
        const hex = "0123456789abcdef";
        let out = try unsafe { alloc.alloc(u8, 36) };
        let p: usize = 0;
        let i: usize = 0;
        while (i < 16) {
            if (i == 4 || i == 6 || i == 8 || i == 10) {
                out[p] = '-';
                p += 1;
            }
            out[p] = hex[(bytes[i] >> 4) & 0x0f];
            out[p + 1] = hex[bytes[i] & 0x0f];
            p += 2;
            i += 1;
        }
        return out;
    }
}

/// Parse URL components (`protocol`, `hostname`, `port`, `pathname`, `search`) for `urlHelpers.js`.
pub struct ParsedBidiUrl {
    pub protocol: string = "";
    pub hostname: string = "";
    pub port: string = "";
    pub pathname: string = "/";
    pub search: string = "";
    pub valid: bool = false;
}

pub fn parseBidiUrl(raw: string): ParsedBidiUrl {
    const s = trim(raw);
    const schemeEnd = std.mem.indexOf(u8, s, "://") orelse return ParsedBidiUrl{};
    const proto = s[0..schemeEnd];
    let rest = s[schemeEnd + 3 ..];

    // Strip fragment `#...`
    if (hash := std.mem.indexOfScalar(u8, rest, '#')) {
        rest = rest[0..hash];
    }

    let search: string = "";
    if (q := std.mem.indexOfScalar(u8, rest, '?')) {
        search = rest[q + 1 ..];
        rest = rest[0..q];
    }

    let authority = rest;
    let pathname: string = "/";
    if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
        authority = rest[0..slash];
        pathname = rest[slash..];
    }

    // Strip userinfo if present
    if (at := std.mem.lastIndexOfScalar(u8, authority, '@')) {
        authority = authority[at + 1 ..];
    }

    let host = authority;
    let port: string = "";
    if (colon := std.mem.lastIndexOfScalar(u8, authority, ':')) {
        host = authority[0..colon];
        port = authority[colon + 1 ..];
    }

    return ParsedBidiUrl{
        protocol: proto,
        hostname: host,
        port: port,
        pathname: pathname,
        search: search,
        valid: proto.len > 0 && host.len > 0,
    };
}

/// Default port for `http` / `https` / `ws` / `wss` (`urlHelpers.js`).
pub fn defaultPortForProtocol(proto: string): string {
    if (eqIgnoreCase(proto, "http") || eqIgnoreCase(proto, "ws")) return "80";
    if (eqIgnoreCase(proto, "https") || eqIgnoreCase(proto, "wss")) return "443";
    return "";
}

/// Event subscription listener record (`src/utils/EventEmitter.js`).
pub struct EmitterListener {
    pub id: u64 = 0;
    pub eventName: string = "";
    pub once: bool = false;
    pub active: bool = true;
    pub fireCount: u64 = 0;
}

pub struct BidiEventEmitter {
    pub listeners: ManagedVec<EmitterListener>;
    pub nextId: u64;

    pub static fn init(): BidiEventEmitter {
        return BidiEventEmitter{
            listeners: ManagedVec<EmitterListener>.init(std.heap.page_allocator),
            nextId: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.listeners.deinit();
    }

    pub fn on(*_, alloc: std.mem.Allocator, eventName: string): u64! {
        const id = _.nextId;
        _.nextId += 1;
        if (_.listeners.capacity() == 0) _.listeners.alloc = alloc;
        try _.listeners.push(EmitterListener{ id: id, eventName: eventName });
        return id;
    }

    pub fn once(*_, alloc: std.mem.Allocator, eventName: string): u64! {
        const id = _.nextId;
        _.nextId += 1;
        if (_.listeners.capacity() == 0) _.listeners.alloc = alloc;
        try _.listeners.push(EmitterListener{ id: id, eventName: eventName, once: true });
        return id;
    }

    pub fn off(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i].id == id) {
                _.listeners.items[i].active = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn emit(*_, eventName: string): usize {
        let fired: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i].active &&
                (std.mem.eql(u8, _.listeners.items[i].eventName, eventName) ||
                 std.mem.eql(u8, _.listeners.items[i].eventName, "*"))) {
                _.listeners.items[i].fireCount += 1;
                if (_.listeners.items[i].once) _.listeners.items[i].active = false;
                fired += 1;
            }
            i += 1;
        }
        return fired;
    }
}
