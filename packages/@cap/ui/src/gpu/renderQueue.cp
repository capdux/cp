// Origin: Ported from _ref/blood/pkg/ui/gpu/render_queue.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Resident generational external-texture ledger (`LeaseTracker`), ordered device-independent
// 2-layer pass graph (`RenderPlan` / `Pass` / `validatePlan`), and `RenderQueue` submission/fence
// lifecycle manager with exact out-of-order completion and FIFO reclamation.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { ExternalSlot, FrameBuffers, IMAGE_EXTERNAL, MAX_EXTERNAL, QUAD_OVERLAY } from "./abi.cp";

// --- Generational Resource Handles & Exact Fence Tokens ---

const LEASE_EMPTY: u32 = 0xFFFF_FFFF;
const LEASE_NOT_FOUND: usize = 0xFFFF_FFFF_FFFF_FFFF;
const LEASE_TABLE_MAX: usize = 0x2000_0000;

let g_lease_epoch: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);
fn nextLeaseEpoch(): u64 { return g_lease_epoch.fetchAdd(1, .monotonic); }

fn mix64(z_in: u64): u64 {
    let z = (z_in ^ (z_in >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

pub struct ResourceId {
    slot: u32 = 0,
    epoch: u64 = 0,
    gen: u64 = 0,
    device_gen: u64 = 0,

    fn slotIndex(): u32 { return _.slot; }
    fn deviceGen(): u64 { return _.device_gen; }
    fn eql(other: ResourceId): bool {
        return _.slot == other.slot && _.epoch == other.epoch && _.gen == other.gen && _.device_gen == other.device_gen;
    }
}

pub struct Fence {
    epoch: u64 = 0,
    device_gen: u64 = 0,
    serial: u64 = 0,

    fn eql(other: Fence): bool { return _.epoch == other.epoch && _.device_gen == other.device_gen && _.serial == other.serial; }
}

pub err LeaseError { StaleResource, Capacity }

pub err PlanError {
    MissingPass, Feedback, ForwardRead, BadBackdrop, BadAtlas,
    DepthMismatch, Unresolved, BadPresent, StaleTexture, Capacity, OutOfMemory,
}

struct LeaseBinding { id: ResourceId, retired: bool, held: u64 }
struct LeaseFlight { fence: Fence, head: u32 }
struct LeaseUse { id: ResourceId, next: u32 }

fn leaseHash(id: ResourceId): u64 {
    return mix64(mix64(mix64(mix64(id.epoch ^ 0x9e37_79b9_7f4a_7c15) ^ id.device_gen) ^ id.gen) ^ (id.slot as u64));
}
fn fenceHash(f: Fence): u64 {
    return mix64(mix64(mix64(f.epoch ^ 0xbf58_476d_1ce4_e5b9) ^ f.device_gen) ^ f.serial);
}
fn liveSlotHash(slot: u32): u64 { return mix64(slot as u64); }

fn leaseTableCap(entries: usize): usize {
    if (entries == 0) return 0;
    const needed = entries * 2;
    let cap: usize = 4;
    while (cap < needed && cap < LEASE_TABLE_MAX) { cap *= 2; }
    return cap;
}

/// Generational GPU resource lease tracker with open-addressed backward-shift tables,
/// atomic submissions, out-of-order fence completion, and FIFO ready-queue reclamation.
pub struct LeaseTracker {
    epoch: u64,
    bindings: ManagedVec<LeaseBinding>,
    flights: ManagedVec<LeaseFlight>,
    uses: ManagedVec<LeaseUse>,
    slot_table: ManagedVec<u32>,
    live_slot_table: ManagedVec<u32>,
    live_len: usize = 0,
    flight_table: ManagedVec<u32>,
    ready: ManagedVec<ResourceId>,
    ready_head: usize = 0,
    ready_len: usize = 0,
    seen_stamp: ManagedVec<u64>,
    scratch: ManagedVec<ResourceId>,
    free_head: u32 = LEASE_EMPTY,
    use_used: usize = 0,
    resource_cap: usize = 0,
    flight_cap: usize = 0,
    use_cap: usize = 0,
    next_gen: u64 = 1,
    next_serial: u64 = 1,

    static fn init(alloc: std.mem.Allocator, resources: usize, flights_cap: usize, uses_cap: usize): LeaseTracker ! RaiiColError {
        const slot_cap = leaseTableCap(resources);
        const flight_cap_tbl = leaseTableCap(flights_cap);
        let t = LeaseTracker{
            epoch: nextLeaseEpoch(),
            bindings: ManagedVec<LeaseBinding>.init(alloc), flights: ManagedVec<LeaseFlight>.init(alloc),
            uses: ManagedVec<LeaseUse>.init(alloc), slot_table: ManagedVec<u32>.init(alloc),
            live_slot_table: ManagedVec<u32>.init(alloc), flight_table: ManagedVec<u32>.init(alloc),
            ready: ManagedVec<ResourceId>.init(alloc), seen_stamp: ManagedVec<u64>.init(alloc),
            scratch: ManagedVec<ResourceId>.init(alloc),
            resource_cap: resources, flight_cap: flights_cap, use_cap: uses_cap,
        };
        t.bindings.reserve(resources)?;
        t.flights.reserve(flights_cap)?;
        t.uses.reserve(uses_cap)?;
        t.scratch.reserve(uses_cap)?;
        t.slot_table.reserve(slot_cap)?;
        t.live_slot_table.reserve(slot_cap)?;
        let i: usize = 0;
        while (i < slot_cap) : (i += 1) {
            t.slot_table.appendAssumeCapacity(LEASE_EMPTY);
            t.live_slot_table.appendAssumeCapacity(LEASE_EMPTY);
        }
        t.flight_table.reserve(flight_cap_tbl)?;
        i = 0;
        while (i < flight_cap_tbl) : (i += 1) { t.flight_table.appendAssumeCapacity(LEASE_EMPTY); }
        t.ready.reserve(resources)?;
        t.seen_stamp.reserve(resources)?;
        i = 0;
        while (i < resources) : (i += 1) {
            t.ready.appendAssumeCapacity(ResourceId{});
            t.seen_stamp.appendAssumeCapacity(0);
        }
        return t;
    }

    fn probeBinding(id: ResourceId): usize {
        const tbl = _.slot_table.asSlice();
        const entries = _.bindings.asSlice();
        if (tbl.len == 0) return LEASE_NOT_FOUND;
        const mask = tbl.len - 1;
        const start: usize = (leaseHash(id) as usize) & mask;
        let step: usize = 0;
        while (step < tbl.len) : (step += 1) {
            const b = (start + step) & mask;
            const e = tbl[b];
            if (e == LEASE_EMPTY) return LEASE_NOT_FOUND;
            if (entries[e as usize].id.eql(id)) return b;
        }
        return LEASE_NOT_FOUND;
    }

    fn probeLiveSlot(slot: u32): usize {
        const tbl = _.live_slot_table.asSlice();
        const entries = _.bindings.asSlice();
        if (tbl.len == 0) return LEASE_NOT_FOUND;
        const mask = tbl.len - 1;
        const start: usize = (liveSlotHash(slot) as usize) & mask;
        let step: usize = 0;
        while (step < tbl.len) : (step += 1) {
            const b = (start + step) & mask;
            const e = tbl[b];
            if (e == LEASE_EMPTY) return LEASE_NOT_FOUND;
            if (entries[e as usize].id.slot == slot) return b;
        }
        return LEASE_NOT_FOUND;
    }

    fn probeFlight(fence: Fence): usize {
        const tbl = _.flight_table.asSlice();
        const entries = _.flights.asSlice();
        if (tbl.len == 0) return LEASE_NOT_FOUND;
        const mask = tbl.len - 1;
        const start: usize = (fenceHash(fence) as usize) & mask;
        let step: usize = 0;
        while (step < tbl.len) : (step += 1) {
            const b = (start + step) & mask;
            const e = tbl[b];
            if (e == LEASE_EMPTY) return LEASE_NOT_FOUND;
            if (entries[e as usize].fence.eql(fence)) return b;
        }
        return LEASE_NOT_FOUND;
    }

    fn slotFind(id: ResourceId): u32 { const b = _.probeBinding(id); return if (b == LEASE_NOT_FOUND) LEASE_EMPTY else _.slot_table.asSlice()[b]; }
    fn flightFind(f: Fence): u32 { const b = _.probeFlight(f); return if (b == LEASE_NOT_FOUND) LEASE_EMPTY else _.flight_table.asSlice()[b]; }

    fn insertIntoTable(tbl: *ManagedVec<u32>, hash: u64, at: usize) {
        let s = tbl.asMutSlice();
        if (s.len == 0) return;
        const mask = s.len - 1;
        const start: usize = (hash as usize) & mask;
        let step: usize = 0;
        while (step < s.len) : (step += 1) {
            const b = (start + step) & mask;
            if (s[b] == LEASE_EMPTY) { s[b] = at as u32; return; }
        }
    }

    fn backwardShiftRemove(*_, kind: u8, bucket: usize) {
        let tbl = if (kind == 0) _.slot_table.asMutSlice() else if (kind == 1) _.live_slot_table.asMutSlice() else _.flight_table.asMutSlice();
        const n = tbl.len;
        const mask = n - 1;
        let hole = bucket;
        let scan = (hole + 1) & mask;
        let remaining: usize = 1;
        while (remaining < n) : (remaining += 1) {
            const entry = tbl[scan];
            if (entry == LEASE_EMPTY) break;
            const home_h: u64 = if (kind == 0) leaseHash(_.bindings.asSlice()[entry as usize].id)
                else if (kind == 1) liveSlotHash(_.bindings.asSlice()[entry as usize].id.slot)
                else fenceHash(_.flights.asSlice()[entry as usize].fence);
            const home: usize = (home_h as usize) & mask;
            if (((hole + n - home) & mask) < ((scan + n - home) & mask)) {
                tbl[hole] = entry;
                hole = scan;
            }
            scan = (scan + 1) & mask;
        }
        tbl[hole] = LEASE_EMPTY;
    }

    fn dropBindingAt(*_, at: usize) {
        const last = _.bindings.len - 1;
        const removed_b = _.bindings.asSlice()[at];
        const sb0 = _.probeBinding(removed_b.id);
        if (sb0 != LEASE_NOT_FOUND) _.backwardShiftRemove(0, sb0);
        if (!removed_b.retired) {
            const lb0 = _.probeLiveSlot(removed_b.id.slot);
            if (lb0 != LEASE_NOT_FOUND) _.backwardShiftRemove(1, lb0);
            _.live_len -= 1;
        }
        if (at < last) {
            const moved_b = _.bindings.asSlice()[last];
            const sb = _.probeBinding(moved_b.id);
            if (sb != LEASE_NOT_FOUND) { let stbl = _.slot_table.asMutSlice(); stbl[sb] = at as u32; }
            if (!moved_b.retired) {
                const lb = _.probeLiveSlot(moved_b.id.slot);
                if (lb != LEASE_NOT_FOUND) { let ltbl = _.live_slot_table.asMutSlice(); ltbl[lb] = at as u32; }
            }
            let bs = _.bindings.asMutSlice();
            bs[at] = moved_b;
        }
        _.bindings.truncate(last);
    }

    fn dropFlightAt(*_, at: usize) {
        const last = _.flights.len - 1;
        const fb0 = _.probeFlight(_.flights.asSlice()[at].fence);
        if (fb0 != LEASE_NOT_FOUND) _.backwardShiftRemove(2, fb0);
        if (at < last) {
            const moved = _.flights.asSlice()[last];
            const fb = _.probeFlight(moved.fence);
            if (fb != LEASE_NOT_FOUND) { let ftbl = _.flight_table.asMutSlice(); ftbl[fb] = at as u32; }
            let fs = _.flights.asMutSlice();
            fs[at] = moved;
        }
        _.flights.truncate(last);
    }

    fn allocUse(*_, id: ResourceId, next: u32): u32 {
        if (_.free_head != LEASE_EMPTY) {
            const node = _.free_head;
            let us = _.uses.asMutSlice();
            _.free_head = us[node as usize].next;
            us[node as usize] = LeaseUse{ id: id, next: next };
            _.use_used += 1;
            return node;
        }
        const node: u32 = _.uses.len as u32;
        _.uses.appendAssumeCapacity(LeaseUse{ id: id, next: next });
        _.use_used += 1;
        return node;
    }

    fn clearSeen(*_, used: []const ResourceId, count: usize) {
        let stamps = _.seen_stamp.asMutSlice();
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const slot = _.slotFind(used[i]);
            if (slot != LEASE_EMPTY) stamps[slot as usize] = 0;
        }
    }

    fn readyPush(*_, id: ResourceId) {
        if (_.ready_len >= _.resource_cap || _.resource_cap == 0) return;
        const raw = _.ready_head + _.ready_len;
        let r = _.ready.asMutSlice();
        r[if (raw >= _.resource_cap) raw - _.resource_cap else raw] = id;
        _.ready_len += 1;
    }

    fn readyPop(*_): ResourceId? {
        if (_.ready_len == 0) return null;
        const id = _.ready.asSlice()[_.ready_head];
        _.ready_head += 1;
        if (_.ready_head == _.resource_cap) _.ready_head = 0;
        _.ready_len -= 1;
        return id;
    }

    fn bind(*_, slot: u32, device_gen: u64): ResourceId? {
        if (_.bindings.len >= _.resource_cap || _.next_gen == 0xFFFF_FFFF_FFFF_FFFF) return null;
        if (_.probeLiveSlot(slot) != LEASE_NOT_FOUND) return null;
        const id = ResourceId{ slot: slot, epoch: _.epoch, gen: _.next_gen, device_gen: device_gen };
        const at = _.bindings.len;
        _.next_gen += 1;
        _.bindings.appendAssumeCapacity(LeaseBinding{ id: id, retired: false, held: 0 });
        _.insertIntoTable(*_.slot_table, leaseHash(id), at);
        _.insertIntoTable(*_.live_slot_table, liveSlotHash(slot), at);
        _.live_len += 1;
        return id;
    }

    fn isLive(id: ResourceId): bool {
        if (id.epoch != _.epoch) return false;
        const slot = _.slotFind(id);
        return slot != LEASE_EMPTY && !_.bindings.asSlice()[slot as usize].retired;
    }

    fn retire(*_, id: ResourceId): bool {
        if (id.epoch != _.epoch) return false;
        const slot = _.slotFind(id);
        if (slot == LEASE_EMPTY) return false;
        const at: usize = slot as usize;
        let bs = _.bindings.asMutSlice();
        const b = bs[at];
        if (b.retired) return false;
        bs[at] = LeaseBinding{ id: b.id, retired: true, held: b.held };
        const lb = _.probeLiveSlot(b.id.slot);
        if (lb != LEASE_NOT_FOUND) _.backwardShiftRemove(1, lb);
        _.live_len -= 1;
        if (b.held == 0) _.readyPush(b.id);
        return true;
    }

    fn retireDevice(*_, device_gen: u64): usize {
        if (_.live_len == 0) return 0;
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.bindings.len) : (i += 1) {
            let bs = _.bindings.asMutSlice();
            const b = bs[i];
            if (!b.retired && b.id.device_gen == device_gen) {
                bs[i] = LeaseBinding{ id: b.id, retired: true, held: b.held };
                const lb = _.probeLiveSlot(b.id.slot);
                if (lb != LEASE_NOT_FOUND) _.backwardShiftRemove(1, lb);
                _.live_len -= 1;
                if (b.held == 0) _.readyPush(b.id);
                count += 1;
                if (_.live_len == 0) break;
            }
        }
        return count;
    }

    fn reclaim(*_): ResourceId? {
        const id = _.readyPop() ?? return null;
        const slot = _.slotFind(id);
        if (slot == LEASE_EMPTY) return null;
        const out_id = _.bindings.asSlice()[slot as usize].id;
        _.dropBindingAt(slot as usize);
        return out_id;
    }

    fn submitRaw(*_, device_gen: u64, used: []const ResourceId): Fence ! LeaseError {
        if (_.flights.len >= _.flight_cap || _.next_serial == 0xFFFF_FFFF_FFFF_FFFF) return LeaseError.Capacity;
        let unique: usize = 0;
        let i: usize = 0;
        while (i < used.len) : (i += 1) {
            const id = used[i];
            const slot: u32 = if (id.epoch == _.epoch && id.device_gen == device_gen) _.slotFind(id) else LEASE_EMPTY;
            if (slot == LEASE_EMPTY || _.bindings.asSlice()[slot as usize].retired) {
                _.clearSeen(used, i);
                return LeaseError.StaleResource;
            }
            const at: usize = slot as usize;
            let stamps = _.seen_stamp.asMutSlice();
            if (stamps[at] == 0) { stamps[at] = 1; unique += 1; }
        }
        if (unique > _.use_cap - _.use_used) {
            _.clearSeen(used, used.len);
            return LeaseError.Capacity;
        }
        const fence = Fence{ epoch: _.epoch, device_gen: device_gen, serial: _.next_serial };
        const flight_at = _.flights.len;
        _.next_serial += 1;
        _.flights.appendAssumeCapacity(LeaseFlight{ fence: fence, head: LEASE_EMPTY });
        _.insertIntoTable(*_.flight_table, fenceHash(fence), flight_at);
        let head: u32 = LEASE_EMPTY;
        i = 0;
        while (i < used.len) : (i += 1) {
            const id = used[i];
            const at: usize = _.slotFind(id) as usize;
            let stamps = _.seen_stamp.asMutSlice();
            if (stamps[at] != 0) {
                stamps[at] = 0;
                let bs = _.bindings.asMutSlice();
                bs[at].held += 1;
                head = _.allocUse(id, head);
            }
        }
        let fs = _.flights.asMutSlice();
        fs[flight_at].head = head;
        return fence;
    }

    fn complete(*_, fence: Fence): bool {
        if (fence.epoch != _.epoch) return false;
        const slot = _.flightFind(fence);
        if (slot == LEASE_EMPTY) return false;
        let node = _.flights.asSlice()[slot as usize].head;
        while (node != LEASE_EMPTY) {
            const u = _.uses.asSlice()[node as usize];
            const b_slot = _.slotFind(u.id);
            if (b_slot != LEASE_EMPTY) {
                let bs = _.bindings.asMutSlice();
                bs[b_slot as usize].held -= 1;
                if (bs[b_slot as usize].retired && bs[b_slot as usize].held == 0) _.readyPush(bs[b_slot as usize].id);
            }
            let us = _.uses.asMutSlice();
            us[node as usize] = LeaseUse{ id: u.id, next: _.free_head };
            _.free_head = node;
            _.use_used -= 1;
            node = u.next;
        }
        _.dropFlightAt(slot as usize);
        return true;
    }

    fn inFlight(): usize { return _.flights.len; }
    fn liveCount(): usize { return _.live_len; }
    fn retiredCount(): usize { return _.bindings.len - _.live_len; }

    fn deinit(*_) {
        _.bindings.deinit(); _.flights.deinit(); _.uses.deinit();
        _.slot_table.deinit(); _.live_slot_table.deinit(); _.flight_table.deinit();
        _.ready.deinit(); _.seen_stamp.deinit(); _.scratch.deinit();
    }
    ~init() { _.deinit(); }
}

// --- Ordered Device-Independent Pass Graph ---

pub struct PassId { index: u32 = 0, fn eql(other: PassId): bool { return _.index == other.index; } }
pub struct ScenePass { depth: PassId, samples: u32 }
pub struct GlassPass { color: PassId, backdrop: PassId }
pub struct GlyphsPass { color: PassId, atlas: PassId }
pub struct ExternalPass { color: PassId, texture: ResourceId }
pub struct CompositePass { color: PassId, source: PassId }

pub enum Pass {
    Color, Atlas, Depth: u32, Scene: ScenePass, Resolve: PassId,
    Backdrop: PassId, Glass: GlassPass, Glyphs: GlyphsPass,
    External: ExternalPass, Composite: CompositePass, Present: PassId,
}

pub struct RenderPlan {
    device_gen: u64 = 0,
    passes: ManagedVec<Pass>,

    static fn init(alloc: std.mem.Allocator, device_gen: u64, cap: usize): RenderPlan ! RaiiColError {
        let p = RenderPlan{ device_gen: device_gen, passes: ManagedVec<Pass>.init(alloc) };
        p.passes.reserve(cap)?;
        return p;
    }
    fn deinit(*_) { _.passes.deinit(); }
    ~init() { _.deinit(); }
}

fn checkEdge(origin: usize, target: usize, n: usize): void ! PlanError {
    if (target >= n) return PlanError.MissingPass;
    if (target == origin) return PlanError.Feedback;
    if (target > origin) return PlanError.ForwardRead;
}

fn requireColor(passes: []const Pass, idx: usize): void ! PlanError {
    switch (passes[idx]) {
        .Color => { return; }, .Glass => { return; }, .Glyphs => { return; },
        .External => { return; }, .Composite => { return; }, .Resolve => { return; },
        .Scene sc => { if (sc.samples != 1) return PlanError.Unresolved; },
        .Atlas => { return PlanError.Unresolved; }, .Depth => { return PlanError.Unresolved; },
        .Backdrop => { return PlanError.Unresolved; }, .Present => { return PlanError.Unresolved; },
    }
}

fn checkPass(passes: []const Pass, at: usize, device_gen: u64, leases: &LeaseTracker): void ! PlanError {
    switch (passes[at]) {
        .Color => { return; },
        .Atlas => { return; },
        .Depth samples => { if (samples == 0) return PlanError.DepthMismatch; },
        .Scene sc => {
            const d: usize = sc.depth.index as usize;
            checkEdge(at, d, passes.len)?;
            if (sc.samples == 0) return PlanError.DepthMismatch;
            switch (passes[d]) {
                .Depth actual => { if (actual != sc.samples) return PlanError.DepthMismatch; },
                else => return PlanError.DepthMismatch,
            }
        },
        .Resolve scene_id => {
            const s: usize = scene_id.index as usize;
            checkEdge(at, s, passes.len)?;
            switch (passes[s]) {
                .Scene sc => { if (sc.samples < 2) return PlanError.Unresolved; },
                else => return PlanError.Unresolved,
            }
            let k: usize = 0;
            while (k < at) : (k += 1) {
                switch (passes[k]) {
                    .Resolve earlier => { if ((earlier.index as usize) == s) return PlanError.Unresolved; },
                    else => {},
                }
            }
        },
        .Backdrop col => {
            const inp: usize = col.index as usize;
            checkEdge(at, inp, passes.len)?;
            requireColor(passes, inp)?;
        },
        .Glass g => {
            const c: usize = g.color.index as usize;
            const b: usize = g.backdrop.index as usize;
            checkEdge(at, c, passes.len)?;
            checkEdge(at, b, passes.len)?;
            requireColor(passes, c)?;
            switch (passes[b]) {
                .Backdrop captured => { if ((captured.index as usize) != c) return PlanError.BadBackdrop; },
                else => return PlanError.BadBackdrop,
            }
        },
        .Glyphs g => {
            const c: usize = g.color.index as usize;
            const a: usize = g.atlas.index as usize;
            checkEdge(at, c, passes.len)?;
            checkEdge(at, a, passes.len)?;
            requireColor(passes, c)?;
            switch (passes[a]) { .Atlas => {}, else => return PlanError.BadAtlas, }
        },
        .External e => {
            const inp: usize = e.color.index as usize;
            checkEdge(at, inp, passes.len)?;
            requireColor(passes, inp)?;
            if (e.texture.device_gen != device_gen || !leases.isLive(e.texture)) return PlanError.StaleTexture;
        },
        .Composite comp => {
            const c: usize = comp.color.index as usize;
            const s: usize = comp.source.index as usize;
            checkEdge(at, c, passes.len)?;
            checkEdge(at, s, passes.len)?;
            requireColor(passes, c)?;
            requireColor(passes, s)?;
        },
        .Present col => {
            const inp: usize = col.index as usize;
            checkEdge(at, inp, passes.len)?;
            requireColor(passes, inp)?;
        },
    }
}

pub fn validatePlan(plan: &RenderPlan, leases: &LeaseTracker): void ! PlanError {
    const passes = plan.passes.asSlice();
    const n = passes.len;
    if (n == 0) return PlanError.BadPresent;
    let present_count: usize = 0;
    let i: usize = 0;
    while (i < n) : (i += 1) { switch (passes[i]) { .Present => present_count += 1, else => {}, } }
    if (present_count != 1) return PlanError.BadPresent;
    switch (passes[n - 1]) { .Present => {}, else => return PlanError.BadPresent, }
    i = 0;
    while (i < n) : (i += 1) { checkPass(passes, i, plan.device_gen, leases)?; }
    i = 0;
    while (i < n) : (i += 1) {
        switch (passes[i]) {
            .Depth => {
                let count: usize = 0;
                let k: usize = i + 1;
                while (k < n) : (k += 1) {
                    switch (passes[k]) { .Scene sc => { if ((sc.depth.index as usize) == i) count += 1; }, else => {}, }
                }
                if (count != 1) return PlanError.DepthMismatch;
            },
            .Scene sc => {
                if (sc.samples > 1) {
                    let resolved: usize = 0;
                    let k: usize = i + 1;
                    while (k < n) : (k += 1) {
                        switch (passes[k]) { .Resolve target => { if ((target.index as usize) == i) resolved = 1; }, else => {}, }
                    }
                    if (resolved != 1) return PlanError.Unresolved;
                }
            },
            else => {},
        }
    }
}

pub fn submitPlan(leases: *LeaseTracker, plan: &RenderPlan): Fence ! PlanError {
    validatePlan(plan, leases)?;
    const passes = plan.passes.asSlice();
    leases.scratch.clearRetainingCapacity();
    let i: usize = 0;
    while (i < passes.len) : (i += 1) {
        switch (passes[i]) {
            .External ext => {
                let dup = false;
                let k: usize = 0;
                const sc = leases.scratch.asSlice();
                while (k < sc.len) : (k += 1) { if (sc[k].eql(ext.texture)) { dup = true; break; } }
                if (!dup) {
                    if (leases.scratch.len >= leases.use_cap) {
                        leases.scratch.clearRetainingCapacity();
                        return PlanError.Capacity;
                    }
                    leases.scratch.appendAssumeCapacity(ext.texture);
                }
            },
            else => {},
        }
    }
    const fence = leases.submitRaw(plan.device_gen, leases.scratch.asSlice()) catch e => {
        leases.scratch.clearRetainingCapacity();
        if (e == LeaseError.StaleResource) return PlanError.StaleTexture;
        return PlanError.Capacity;
    };
    leases.scratch.clearRetainingCapacity();
    return fence;
}

// --- RenderQueue (2-Layer Pass Planner & Native Flight Lifecycle) ---

pub const FLIGHTS: usize = 8;
pub struct NativeFlight { fence: Fence, token: u64 }
fn slotMask(slot: ExternalSlot): u64 { return (1 as u64) << ((slot.raw - 1) as u6); }

pub struct RenderQueue {
    plan: RenderPlan,
    leases: LeaseTracker,
    slots: ManagedVec<ResourceId?>,
    native: ManagedVec<NativeFlight>,
    last_error: PlanError? = null,
    empty_slots: u64 = 0,
    build_error: PlanError? = null,
    auto_plan: bool = false,

    static fn init(alloc: std.mem.Allocator, device_gen: u64): RenderQueue ! RaiiColError {
        const slot_count: usize = MAX_EXTERNAL as usize;
        let q = RenderQueue{
            plan: RenderPlan.init(alloc, device_gen, 2 * slot_count + 9)?,
            leases: LeaseTracker.init(alloc, slot_count * (FLIGHTS + 1), FLIGHTS, slot_count * FLIGHTS)?,
            slots: ManagedVec<ResourceId?>.init(alloc),
            native: ManagedVec<NativeFlight>.init(alloc),
        };
        q.slots.reserve(slot_count + 1)?;
        let i: usize = 0;
        while (i <= slot_count) : (i += 1) { q.slots.appendAssumeCapacity(null); }
        q.native.reserve(FLIGHTS)?;
        return q;
    }

    fn bindExternal(*_, slot: ExternalSlot): ResourceId? {
        if (ExternalSlot.init(slot.raw) == null) return null;
        const texture = _.leases.bind(slot.raw, _.plan.device_gen) ?? return null;
        let ss = _.slots.asMutSlice();
        ss[slot.raw as usize] = texture;
        if ((_.empty_slots & slotMask(slot)) != 0) _.build_error = PlanError.StaleTexture;
        return texture;
    }

    fn retireExternal(*_, texture: ResourceId): bool {
        if (!_.leases.retire(texture)) return false;
        let ss = _.slots.asMutSlice();
        ss[texture.slot as usize] = null;
        return true;
    }

    fn retireSlot(*_, slot: ExternalSlot): bool {
        if (ExternalSlot.init(slot.raw) == null) return false;
        if (old := _.slots.asSlice()[slot.raw as usize]) return _.retireExternal(old);
        return true;
    }

    fn reclaimExternal(*_): ResourceId? { return _.leases.reclaim(); }

    fn appendPass(*_, pass: Pass): PassId ! PlanError {
        const idx: u32 = _.plan.passes.len as u32;
        _.plan.passes.push(pass) catch return PlanError.OutOfMemory;
        return PassId{ index: idx };
    }

    fn buildLayer(*_, fb: &FrameBuffers, bit: u8, input: PassId, atlas: PassId): PassId ! PlanError {
        let color = input;
        if ((fb.glass_layers & bit) != 0) {
            const backdrop = _.appendPass(Pass{ .Backdrop = color })?;
            color = _.appendPass(Pass{ .Glass = GlassPass{ color: color, backdrop: backdrop } })?;
        }
        let used: u64 = 0;
        const imgs = fb.images.asSlice();
        let i: usize = 0;
        while (i < imgs.len) : (i += 1) {
            const im = imgs[i];
            if (((im.flags & QUAD_OVERLAY) != 0) != (bit == 2) || (im.image & IMAGE_EXTERNAL) == 0) continue;
            const slot = ExternalSlot.init(im.image ^ IMAGE_EXTERNAL) ?? return PlanError.StaleTexture;
            const mask = slotMask(slot);
            if ((used & mask) != 0) continue;
            used |= mask;
            if (texture := _.slots.asSlice()[slot.raw as usize]) {
                color = _.appendPass(Pass{ .External = ExternalPass{ color: color, texture: texture } })?;
            } else {
                _.empty_slots |= mask;
            }
        }
        if ((fb.glyph_layers & bit) != 0) {
            color = _.appendPass(Pass{ .Glyphs = GlyphsPass{ color: color, atlas: atlas } })?;
        }
        return color;
    }

    fn clearPlan(*_) { _.plan.passes.clearRetainingCapacity(); _.empty_slots = 0; _.build_error = null; }

    fn build(*_, fb: &FrameBuffers): void ! PlanError {
        _.clearPlan();
        const base = _.appendPass(Pass.Color)?;
        const atlas = if (fb.glyph_layers == 0) base else _.appendPass(Pass.Atlas)?;
        const under = _.buildLayer(fb, 1, base, atlas)?;
        const over = _.buildLayer(fb, 2, under, atlas)?;
        * = _.appendPass(Pass{ .Present = over })?;
        validatePlan(&_.plan, &_.leases)?;
    }

    fn planFrom(*_, fb: &FrameBuffers) {
        _.build(fb) catch e => { _.build_error = e; _.last_error = e; return; };
        _.build_error = null;
        _.last_error = null;
    }

    fn submit(*_): Fence ! PlanError {
        if (err_val := _.build_error) { _.last_error = err_val; return err_val; }
        const fence = submitPlan(*_.leases, &_.plan) catch e => { _.last_error = e; return e; };
        _.last_error = null;
        return fence;
    }

    fn complete(*_, fence: Fence): bool { return _.leases.complete(fence); }

    fn land(*_, token: u64): bool {
        let i: usize = 0;
        while (i < _.native.len) : (i += 1) {
            if (_.native.asSlice()[i].token == token) {
                const fence = _.native.asSlice()[i].fence;
                * = _.native.orderedRemove(i);
                return _.complete(fence);
            }
        }
        return false;
    }

    fn beginFrame(*_, fb: &FrameBuffers): Fence? {
        const own = _.plan.passes.len == 0;
        if (own) _.planFrom(fb);
        _.auto_plan = own;
        const fence = _.submit() catch {
            if (own) _.endAuto();
            return null;
        };
        return fence;
    }

    fn endAuto(*_) { if (_.auto_plan) _.clearPlan(); _.auto_plan = false; }

    fn settle(*_, fence: Fence, prev_token: u64, token: u64) {
        if (token == 0 || token == prev_token) {
            * = _.complete(fence);
        } else {
            _.native.push(NativeFlight{ fence: fence, token: token }) catch { * = _.complete(fence); };
        }
        _.endAuto();
    }

    fn passCount(): usize { return _.plan.passes.len; }
    fn inFlightCount(): usize { return _.leases.inFlight(); }
    fn deinit(*_) { _.plan.deinit(); _.leases.deinit(); _.slots.deinit(); _.native.deinit(); }
    ~init() { _.deinit(); }
}
