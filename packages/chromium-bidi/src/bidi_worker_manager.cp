// packages/chromium-bidi/src/bidi_worker_manager.cp
// Dedicated, Shared, and Service Worker target & realm lifecycle manager (`WorkerRealm.js`).

const std = @import("std");
import { RealmType } from "./script_realm.cp";

/// Tracked browser Web Worker record.
pub struct WorkerRecord {
    pub targetId: string = "";
    pub sessionId: string = "";
    pub realmId: string = "";
    pub url: string = "";
    pub origin: string = "null";
    pub workerType: RealmType = RealmType.DedicatedWorker;
    pub ownerRealmIds: std.ArrayListUnmanaged(string) = .empty,
    pub terminated: bool = false;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ownerRealmIds.deinit(alloc);
    }

    pub fn addOwner(*_, alloc: std.mem.Allocator, ownerRealmId: string): void! {
        let i: usize = 0;
        while (i < _.ownerRealmIds.items.len) {
            if (std.mem.eql(u8, _.ownerRealmIds.items[i], ownerRealmId)) return;
            i += 1;
        }
        try _.ownerRealmIds.append(alloc, ownerRealmId);
    }
}

/// Manages Web Worker realms and their owner-window realm associations (`WorkerRealm.js`).
pub struct WorkerRealmManager {
    pub workers: std.ArrayListUnmanaged(WorkerRecord);

    pub static fn init(): WorkerRealmManager {
        return WorkerRealmManager{ workers: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.workers.items.len) {
            _.workers.items[i].deinit(alloc);
            i += 1;
        }
        _.workers.deinit(alloc);
    }

    pub fn registerWorker(
        *_,
        alloc: std.mem.Allocator,
        targetId: string,
        sessionId: string,
        realmId: string,
        url: string,
        origin: string,
        wType: RealmType,
        ownerRealmId: string,
    ): void! {
        let rec = WorkerRecord{
            targetId: targetId,
            sessionId: sessionId,
            realmId: realmId,
            url: url,
            origin: origin,
            workerType: wType,
        };
        errdefer rec.deinit(alloc);
        if (ownerRealmId.len > 0) try rec.addOwner(alloc, ownerRealmId);
        try _.workers.append(alloc, rec);
    }

    pub fn terminateByTarget(*_, targetId: string): bool {
        let i: usize = 0;
        while (i < _.workers.items.len) {
            if (!_.workers.items[i].terminated && std.mem.eql(u8, _.workers.items[i].targetId, targetId)) {
                _.workers.items[i].terminated = true;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn terminateByOwnerRealm(*_, ownerRealmId: string): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.workers.items.len) {
            if (!_.workers.items[i].terminated && _.workers.items[i].workerType == RealmType.DedicatedWorker) {
                let oi: usize = 0;
                while (oi < _.workers.items[i].ownerRealmIds.items.len) {
                    if (std.mem.eql(u8, _.workers.items[i].ownerRealmIds.items[oi], ownerRealmId)) {
                        _.workers.items[i].terminated = true;
                        count += 1;
                        break;
                    }
                    oi += 1;
                }
            }
            i += 1;
        }
        return count;
    }

    pub fn activeWorkerCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.workers.items.len) {
            if (!_.workers.items[i].terminated) cnt += 1;
            i += 1;
        }
        return cnt;
    }

    pub fn countByType(wType: RealmType): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.workers.items.len) {
            if (!_.workers.items[i].terminated && _.workers.items[i].workerType == wType) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}
