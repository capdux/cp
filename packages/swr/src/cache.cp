const std = @import("std");
import { RevalidateEvent } from "./constants";

pub const CacheState = struct {
    pub data: ([]u8)? = null,
    pub errorMsg: ([]u8)? = null,
    pub isValidating: bool = false,
    pub isLoading: bool = false,
    pub updatedAtMs: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (d := _.data) unsafe { alloc.free(d); }
        if (e := _.errorMsg) unsafe { alloc.free(e); }
        _.data = null;
        _.errorMsg = null;
    }

    pub fn clone(alloc: std.mem.Allocator): !CacheState {
        let dCopy: ([]u8)? = null;
        if (d := _.data) dCopy = try unsafe { alloc.dupe(u8, d) };
        errdefer {
            if (dc := dCopy) unsafe { alloc.free(dc); }
        }
        let eCopy: ([]u8)? = null;
        if (e := _.errorMsg) eCopy = try unsafe { alloc.dupe(u8, e) };
        return CacheState{
            data: dCopy,
            errorMsg: eCopy,
            isValidating: _.isValidating,
            isLoading: _.isLoading,
            updatedAtMs: _.updatedAtMs,
        };
    }
};

pub const CacheEntry = struct {
    pub key: []u8,
    pub state: CacheState,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        _.state.deinit(alloc);
    }
};

pub const MutationStamp = struct {
    pub key: []u8,
    pub startTs: u64,
    pub endTs: u64,
};

pub const FetchFlight = struct {
    pub key: []u8,
    pub startedAtMs: u64,
    pub dedupeUntilMs: u64,
    pub inFlight: bool,
    pub data: ([]u8)?,
    pub errorMsg: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        if (d := _.data) unsafe { alloc.free(d); }
        if (e := _.errorMsg) unsafe { alloc.free(e); }
    }
};

pub const CacheSubscriberFn = *const fn ([]const u8, CacheState) void;

pub const CacheSubscriber = struct {
    pub id: usize,
    pub key: []u8,
    pub active: bool,
    pub cb: CacheSubscriberFn,
};

pub const SWRCache = struct {
    pub alloc: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(CacheEntry),
    pub flights: std.ArrayListUnmanaged(FetchFlight),
    pub mutationStamps: std.ArrayListUnmanaged(MutationStamp),
    pub subscribers: std.ArrayListUnmanaged(CacheSubscriber),
    pub nextSubId: usize,
    pub tsCounter: u64,
    pub eventCount: usize,
    pub lastEvent: RevalidateEvent?,

    pub static fn init(alloc: std.mem.Allocator): SWRCache {
        return SWRCache{
            alloc: alloc,
            entries: std.ArrayListUnmanaged(CacheEntry).empty,
            flights: std.ArrayListUnmanaged(FetchFlight).empty,
            mutationStamps: std.ArrayListUnmanaged(MutationStamp).empty,
            subscribers: std.ArrayListUnmanaged(CacheSubscriber).empty,
            nextSubId: 1,
            tsCounter: 1,
            eventCount: 0,
            lastEvent: null,
        };
    }

    pub fn deinit(*_) {
        for (*e of _.entries.items) {
            e.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
        for (*f of _.flights.items) {
            f.deinit(_.alloc);
        }
        _.flights.deinit(_.alloc);
        for (m of _.mutationStamps.items) {
            unsafe { _.alloc.free(m.key); }
        }
        _.mutationStamps.deinit(_.alloc);
        for (s of _.subscribers.items) {
            unsafe { _.alloc.free(s.key); }
        }
        _.subscribers.deinit(_.alloc);
    }

    pub fn nextTimestamp(*_): u64 {
        const ts = _.tsCounter;
        _.tsCounter += 1;
        return ts;
    }

    pub fn findEntryIndex(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) return i;
        }
        return null;
    }

    pub fn has(key: []const u8): bool {
        return _.findEntryIndex(key) != null;
    }

    pub fn size(): usize {
        return _.entries.items.len;
    }

    pub fn get(key: []const u8): CacheState? {
        if (idx := _.findEntryIndex(key)) {
            return _.entries.items[idx].state;
        }
        return null;
    }

    pub fn getData(key: []const u8): ([]const u8)? {
        if (idx := _.findEntryIndex(key)) {
            if (d := _.entries.items[idx].state.data) return d;
        }
        return null;
    }

    pub fn getError(key: []const u8): ([]const u8)? {
        if (idx := _.findEntryIndex(key)) {
            if (e := _.entries.items[idx].state.errorMsg) return e;
        }
        return null;
    }

    pub fn set(*_, key: []const u8, data: ([]const u8)?, errorMsg: ([]const u8)?, isValidating: bool, isLoading: bool, nowMs: u64): !void {
        let dDup: ([]u8)? = null;
        if (d := data) dDup = try unsafe { _.alloc.dupe(u8, d) };
        errdefer {
            if (dd := dDup) unsafe { _.alloc.free(dd); }
        }
        let eDup: ([]u8)? = null;
        if (e := errorMsg) eDup = try unsafe { _.alloc.dupe(u8, e) };
        errdefer {
            if (ed := eDup) unsafe { _.alloc.free(ed); }
        }

        if (idx := _.findEntryIndex(key)) {
            _.entries.items[idx].state.deinit(_.alloc);
            _.entries.items[idx].state = CacheState{
                data: dDup,
                errorMsg: eDup,
                isValidating: isValidating,
                isLoading: isLoading,
                updatedAtMs: nowMs,
            };
            _.notifySubscribers(key, _.entries.items[idx].state);
            return;
        }

        const keyDup = try unsafe { _.alloc.dupe(u8, key) };
        const st = CacheState{
            data: dDup,
            errorMsg: eDup,
            isValidating: isValidating,
            isLoading: isLoading,
            updatedAtMs: nowMs,
        };
        try _.entries.append(_.alloc, CacheEntry{
            key: keyDup,
            state: st,
        });
        _.notifySubscribers(key, st);
    }

    pub fn delete(*_, key: []const u8): bool {
        if (idx := _.findEntryIndex(key)) {
            _.entries.items[idx].deinit(_.alloc);
            * = _.entries.orderedRemove(idx);
            return true;
        }
        return false;
    }

    pub fn clear(*_) {
        for (*e of _.entries.items) {
            e.deinit(_.alloc);
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn setMutationStamp(*_, key: []const u8, startTs: u64, endTs: u64): !void {
        for (*m of _.mutationStamps.items) {
            if (std.mem.eql(u8, m.key, key)) {
                m.startTs = startTs;
                m.endTs = endTs;
                return;
            }
        }
        try _.mutationStamps.append(_.alloc, MutationStamp{
            key: try unsafe { _.alloc.dupe(u8, key) },
            startTs: startTs,
            endTs: endTs,
        });
    }

    pub fn getMutationStamp(key: []const u8): MutationStamp? {
        for (m of _.mutationStamps.items) {
            if (std.mem.eql(u8, m.key, key)) return m;
        }
        return null;
    }

    pub fn setFlight(*_, key: []const u8, startedAtMs: u64, dedupeUntilMs: u64, inFlight: bool, data: ([]const u8)?, errorMsg: ([]const u8)?): !void {
        let dDup: ([]u8)? = null;
        if (d := data) dDup = try unsafe { _.alloc.dupe(u8, d) };
        let eDup: ([]u8)? = null;
        if (e := errorMsg) eDup = try unsafe { _.alloc.dupe(u8, e) };

        for (*f of _.flights.items) {
            if (std.mem.eql(u8, f.key, key)) {
                if (od := f.data) unsafe { _.alloc.free(od); }
                if (oe := f.errorMsg) unsafe { _.alloc.free(oe); }
                f.startedAtMs = startedAtMs;
                f.dedupeUntilMs = dedupeUntilMs;
                f.inFlight = inFlight;
                f.data = dDup;
                f.errorMsg = eDup;
                return;
            }
        }

        try _.flights.append(_.alloc, FetchFlight{
            key: try unsafe { _.alloc.dupe(u8, key) },
            startedAtMs: startedAtMs,
            dedupeUntilMs: dedupeUntilMs,
            inFlight: inFlight,
            data: dDup,
            errorMsg: eDup,
        });
    }

    pub fn getFlight(key: []const u8): FetchFlight? {
        for (f of _.flights.items) {
            if (std.mem.eql(u8, f.key, key)) return f;
        }
        return null;
    }

    pub fn clearFlight(*_, key: []const u8) {
        let i: usize = 0;
        while (i < _.flights.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.flights.items[i].key, key)) {
                _.flights.items[i].deinit(_.alloc);
                * = _.flights.orderedRemove(i);
                return;
            }
        }
    }

    pub fn subscribe(*_, key: []const u8, cb: CacheSubscriberFn): !usize {
        const id = _.nextSubId;
        _.nextSubId += 1;
        try _.subscribers.append(_.alloc, CacheSubscriber{
            id: id,
            key: try unsafe { _.alloc.dupe(u8, key) },
            active: true,
            cb: cb,
        });
        return id;
    }

    pub fn unsubscribe(*_, id: usize): bool {
        for (*s of _.subscribers.items) {
            if (s.id == id && s.active) {
                s.active = false;
                return true;
            }
        }
        return false;
    }

    pub fn notifySubscribers(key: []const u8, state: CacheState) {
        for (s of _.subscribers.items) {
            if (s.active && std.mem.eql(u8, s.key, key)) {
                s.cb(key, state);
            }
        }
    }

    pub fn broadcastEvent(*_, ev: RevalidateEvent) {
        _.eventCount += 1;
        _.lastEvent = ev;
    }
};
