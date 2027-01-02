// packages/chromium-bidi/src/network_data_store.cp
// Pure-CP port of `src/bidiMapper/modules/network/CollectorsStorage.js` and `network.getData`/`disownData`:
// Quota-enforced network request/response body collector with per-collector ownership and eviction.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BidiException } from "./protocol_errors.cp";

/// Network data body kind (`network.DataType`: `request` | `response`).
pub enum NetworkBodyType {
    Request = 0,
    Response = 1,
}

/// Stored network body entry with collector ownership tracking.
pub struct StoredNetworkBody {
    pub requestId: string = "";
    pub bodyType: NetworkBodyType = NetworkBodyType.Response;
    pub collectorId: string = "";
    pub isBase64: bool = false;
    pub data: []u8 = "",
    pub disowned: bool = false;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
    }
}

/// Collector quota state record.
pub struct CollectorQuotaState {
    pub collectorId: string = "";
    pub maxBytes: usize = 10 * 1024 * 1024;
    pub usedBytes: usize = 0;
    pub collectRequest: bool = false;
    pub collectResponse: bool = true;
    pub removed: bool = false;
}

/// Quota-managed store for collected network request/response payloads (`CollectorsStorage.js`).
pub struct NetworkDataStore {
    pub collectors: ManagedVec<CollectorQuotaState>;
    pub bodies: ManagedVec<StoredNetworkBody>;
    pub evictedCount: u64;

    pub static fn init(): NetworkDataStore {
        return NetworkDataStore{
            collectors: ManagedVec<CollectorQuotaState>.init(std.heap.page_allocator),
            bodies: ManagedVec<StoredNetworkBody>.init(std.heap.page_allocator),
            evictedCount: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.collectors.deinit();
        let i: usize = 0;
        while (i < _.bodies.items.len) {
            _.bodies.items[i].deinit(alloc);
            i += 1;
        }
        _.bodies.deinit();
    }

    pub fn registerCollector(
        *_,
        alloc: std.mem.Allocator,
        collectorId: string,
        maxBytes: usize,
        collectRequest: bool,
        collectResponse: bool,
    ): void! {
        if (_.collectors.capacity() == 0) _.collectors.alloc = alloc;
        try _.collectors.push(CollectorQuotaState{
            collectorId: collectorId,
            maxBytes: maxBytes,
            collectRequest: collectRequest,
            collectResponse: collectResponse,
        });
    }

    fn findCollectorIndex(collectorId: string): usize? {
        let i: usize = 0;
        while (i < _.collectors.items.len) {
            if (!_.collectors.items[i].removed && std.mem.eql(u8, _.collectors.items[i].collectorId, collectorId)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Store a captured request/response body for `collectorId`, evicting oldest entries if needed.
    pub fn storeBody(
        *_,
        alloc: std.mem.Allocator,
        collectorId: string,
        requestId: string,
        bodyType: NetworkBodyType,
        payload: []const u8,
        isBase64: bool,
    ): bool! {
        const cIdx = _.findCollectorIndex(collectorId) orelse return false;
        const col = _.collectors.items[cIdx];
        if (bodyType == NetworkBodyType.Request && !col.collectRequest) return false;
        if (bodyType == NetworkBodyType.Response && !col.collectResponse) return false;
        if (payload.len > col.maxBytes) return false;

        // Evict oldest bodies belonging to this collector until quota fits
        while (_.collectors.items[cIdx].usedBytes + payload.len > _.collectors.items[cIdx].maxBytes) {
            let evicted = false;
            let bi: usize = 0;
            while (bi < _.bodies.items.len) {
                if (!_.bodies.items[bi].disowned && std.mem.eql(u8, _.bodies.items[bi].collectorId, collectorId)) {
                    const sz = _.bodies.items[bi].data.len;
                    _.bodies.items[bi].disowned = true;
                    _.collectors.items[cIdx].usedBytes = if (_.collectors.items[cIdx].usedBytes >= sz)
                        _.collectors.items[cIdx].usedBytes - sz
                    else
                        0;
                    _.evictedCount += 1;
                    evicted = true;
                    break;
                }
                bi += 1;
            }
            if (!evicted) break;
        }

        const copy = try unsafe { alloc.dupe(u8, payload) };
        if (_.bodies.capacity() == 0) _.bodies.alloc = alloc;
        try _.bodies.push(StoredNetworkBody{
            requestId: requestId,
            bodyType: bodyType,
            collectorId: collectorId,
            isBase64: isBase64,
            data: copy,
        });
        _.collectors.items[cIdx].usedBytes += copy.len;
        return true;
    }

    /// Retrieve collected body (`network.getData`) and optionally disown it.
    pub fn getData(*_, requestId: string, bodyType: NetworkBodyType, collectorId: string, disown: bool): ([]const u8)? {
        let i: usize = 0;
        while (i < _.bodies.items.len) {
            const b = _.bodies.items[i];
            if (!b.disowned &&
                std.mem.eql(u8, b.requestId, requestId) &&
                b.bodyType == bodyType &&
                (collectorId.len == 0 || std.mem.eql(u8, b.collectorId, collectorId))) {
                const slice = b.data;
                if (disown) {
                    _.bodies.items[i].disowned = true;
                    if (cIdx := _.findCollectorIndex(b.collectorId)) {
                        const sz = b.data.len;
                        _.collectors.items[cIdx].usedBytes = if (_.collectors.items[cIdx].usedBytes >= sz)
                            _.collectors.items[cIdx].usedBytes - sz
                        else
                            0;
                    }
                }
                return slice;
            }
            i += 1;
        }
        return null;
    }

    /// Disown collected data for `(collectorId, requestId, bodyType)` (`network.disownData`).
    pub fn disownData(*_, collectorId: string, requestId: string, bodyType: NetworkBodyType): BidiException? {
        const cIdx = _.findCollectorIndex(collectorId) orelse {
            return BidiException{ errorCode: .NoSuchNetworkCollector, message: "Network collector not found" };
        };
        let i: usize = 0;
        while (i < _.bodies.items.len) {
            const b = _.bodies.items[i];
            if (!b.disowned &&
                std.mem.eql(u8, b.collectorId, collectorId) &&
                std.mem.eql(u8, b.requestId, requestId) &&
                b.bodyType == bodyType) {
                _.bodies.items[i].disowned = true;
                const sz = b.data.len;
                _.collectors.items[cIdx].usedBytes = if (_.collectors.items[cIdx].usedBytes >= sz)
                    _.collectors.items[cIdx].usedBytes - sz
                else
                    0;
                return null;
            }
            i += 1;
        }
        return BidiException{ errorCode: .NoSuchNetworkData, message: "No collected network data for request" };
    }

    /// Remove a collector and release all bodies owned by it (`network.removeDataCollector`).
    pub fn removeCollector(*_, collectorId: string): BidiException? {
        const cIdx = _.findCollectorIndex(collectorId) orelse {
            return BidiException{ errorCode: .NoSuchNetworkCollector, message: "Network collector not found" };
        };
        _.collectors.items[cIdx].removed = true;
        _.collectors.items[cIdx].usedBytes = 0;
        let i: usize = 0;
        while (i < _.bodies.items.len) {
            if (std.mem.eql(u8, _.bodies.items[i].collectorId, collectorId)) {
                _.bodies.items[i].disowned = true;
            }
            i += 1;
        }
        return null;
    }
}
