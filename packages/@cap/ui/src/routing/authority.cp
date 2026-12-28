// Origin: Ported from _ref/blood/pkg/ui/routing/authority.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Resident control authority ledger (`AuthorityRegistry`, `DisplayedLatch`, `RouteTable`,
// `Region`, `Lane`, `Pick`, `Stamp`, `Submission`, `Presentation`, `pick`, `pickBelow`, `lookup`,
// `admit`) and control membership reconciler (`Action`, `Membership`, `AuthorityChange`,
// `EditorTarget`, `DragGrip`, `InputTarget`, `InputGrip`, `applyBlocks`). Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { Id, NO_KEY, NO_NODE, Rect, isFiniteF32, } from "../gpu/abi.cp";
import { Decl, Hit, KeyBind, Mark, NO_SLOT, NodeKind, Shown, } from "../slab/slab.cp";
import { IdIndex } from "../slab/motion.cp";
import { Button, FieldBinding, FieldKind, InputMask } from "../view/events.cp";
import { DISABLED } from "../view/node.cp";
import { GlyphStop } from "../field/textField.cp";
import {
    RouteMeta, isButtonKind, isDraggableNode, isInputHandlerNode, isRightClickNode,
    isScrollKind, isSecondaryOnlyNode, nodeFieldFlags,
} from "./projectionHit.cp";

// ============================================================================
// Resident Authority Contract (`Owner`, `Mount`, `Target`, `Right`, `Ticket`)
// ============================================================================

pub const NO_IDX: u32 = 0xFFFF_FFFF;
const MAX_SLOTS: usize = 0xFFFF_FFFF;
const MAX_BUCKETS: usize = 1 << 28;

@inline
fn mix64(v: u64): u64 {
    let x = v;
    x ^= x >> 30;
    x *%= 0xBF58_476D_1CE4_E5B9;
    x ^= x >> 27;
    x *%= 0x94D0_49BB_1331_11EB;
    return x ^ (x >> 31);
}

/// Resident control incarnation `(key, gen)`. Generations never repeat within a registry.
pub struct Owner {
    key: u64 = 0, gen: u64 = 0,
    fn eql(other: Owner): bool { return _.key == other.key && _.gen == other.gen; }
}

/// Where an owner is mounted in the authority hierarchy.
pub struct Mount {
    window: u64 = 0, parent: Owner? = null,
    fn eql(other: Mount): bool {
        if (_.window != other.window) return false;
        if (a := _.parent) { if (b := other.parent) return a.eql(b); return false; } return other.parent == null;
    }
}

/// Action is a stable data tag. Neither a node index nor a code pointer is an address.
pub struct Target {
    owner: Owner = Owner{},
    window: u64 = 0, epoch: u64 = 0, action: u32 = 0,
    fn eql(other: Target): bool {
        return _.owner.eql(other.owner)
            && _.window == other.window
            && _.epoch == other.epoch
            && _.action == other.action;
    }
}

pub struct Right {
    target: Target = Target{},
    enabled: bool = false,
    fn eql(other: Right): bool { return _.target.eql(other.target) && _.enabled == other.enabled; }
}

/// Only one request is current per `(owner, id)`, even across schema changes.
pub struct Slot {
    id: u32 = 0, schema_ver: u32 = 0,
    fn eql(other: Slot): bool { return _.id == other.id && _.schema_ver == other.schema_ver; }
}

/// Outstanding async service ticket bound to a specific `(owner, slot, rev)`.
pub struct Ticket {
    owner: Owner = Owner{},
    slot: Slot = Slot{},
    rev: u64 = 0,
    fn eql(other: Ticket): bool { return _.owner.eql(other.owner) && _.slot.eql(other.slot) && _.rev == other.rev; }
}

pub struct Stamp {
    window: u64 = 0, rev: u64 = 0,
    fn eql(other: Stamp): bool { return _.window == other.window && _.rev == other.rev; }
}

pub struct Pick {
    stamp: Stamp = Stamp{},
    target: Target = Target{},
    fn eql(other: Pick): bool { return _.stamp.eql(other.stamp) && _.target.eql(other.target); }
}

pub struct PickRow {
    pick: Pick = Pick{},
    row_idx: usize = 0,
}

pub enum Lane: u8 {
    Control = 0, Scroll = 1,
}

/// Already clipped, back to front. `target == null` is a modal blocker in both lanes.
pub struct Region {
    degrees: f32 = 0.0, pivot_x: f32 = 0.0, pivot_y: f32 = 0.0, x: f32 = 0.0, y: f32 = 0.0, w: f32 = 0.0,
    h: f32 = 0.0, lane: Lane = Lane.Control, target: Target? = null, clip_x: f32 = 0.0, clip_y: f32 = 0.0,
    clip_w: f32 = 0.0, clip_h: f32 = 0.0, r_tl: f32 = 0.0, r_tr: f32 = 0.0, r_br: f32 = 0.0, r_bl: f32 = 0.0,
}

/// Confirmed field route belonging to a `RouteTable` snapshot.
pub struct AuthorityFieldRoute {
    target: Target = Target{},
    kind: FieldKind = FieldKind.SingleLine, text_rev: u64 = 0, first_stop: u32 = 0, stop_count: u32 = 0,
    fn eql(other: AuthorityFieldRoute): bool {
        return _.target.eql(other.target)
            && _.kind == other.kind
            && _.text_rev == other.text_rev
            && _.first_stop == other.first_stop
            && _.stop_count == other.stop_count;
    }
}

/// One frame's sealed routing projection: hit regions, field routes, and glyph stops.
pub struct RouteTable {
    stamp: Stamp = Stamp{},
    rows: ManagedVec<Region>, fields: ManagedVec<AuthorityFieldRoute>, stops: ManagedVec<GlyphStop>,
    static fn init(alloc: std.mem.Allocator, window: u64, routes_cap: usize, stops_cap: usize): RouteTable ! RaiiColError {
        let rt = RouteTable{
            stamp: Stamp{ window: window, rev: 0 },
            rows: ManagedVec<Region>.init(alloc), fields: ManagedVec<AuthorityFieldRoute>.init(alloc),
            stops: ManagedVec<GlyphStop>.init(alloc),
        };
        let ok = false; defer if (!ok) rt.~init();
        if (routes_cap > 0) { rt.rows.reserve(routes_cap)?; rt.fields.reserve(routes_cap)?; }
            if (stops_cap > 0) { rt.stops.reserve(stops_cap)?; } ok = true;
        return rt;
    }
    fn reserveCaps(*_, routes_cap: usize, stops_cap: usize): void ! RaiiColError {
        if (routes_cap > _.rows.capacity()) _.rows.reserve(routes_cap)?;
        if (routes_cap > _.fields.capacity()) _.fields.reserve(routes_cap)?;
        if (stops_cap > _.stops.capacity()) _.stops.reserve(stops_cap)?;
    }
    fn clearFrame(*_) {
        const win = _.stamp.window;
        _.rows.clearRetainingCapacity(); _.fields.clearRetainingCapacity(); _.stops.clearRetainingCapacity();
        _.stamp = Stamp{ window: win, rev: 0 };
    }
    fn copyFrom(*_, src: &RouteTable): void ! RaiiColError {
        _.stamp = src.stamp;
        _.rows.clearRetainingCapacity();
        _.rows.appendSlice(src.rows.asSlice())?;
        _.fields.clearRetainingCapacity();
        _.fields.appendSlice(src.fields.asSlice())?;
        _.stops.clearRetainingCapacity();
        _.stops.appendSlice(src.stops.asSlice())?;
    }
    fn deinit(*_) { _.~init(); }
    ~init() { _.rows.~init(); _.fields.~init(); _.stops.~init(); }
}

pub struct Submission {
    stamp: Stamp = Stamp{},
    device_gen: u64 = 0, fence: u64 = 0,
    fn eql(other: Submission): bool {
        return _.stamp.eql(other.stamp) && _.device_gen == other.device_gen && _.fence == other.fence;
    }
}

pub enum Presentation: u8 {
    Displayed = 0, Dropped = 1,
}

// ============================================================================
// Resident `AuthorityRegistry` (O(1) Hash + Intrusive Tree + Job Tickets)
// ============================================================================

struct RegistryMember {
    target: Target = Target{},
    parent: u32 = NO_IDX, enabled: bool = true, eligible: bool = true, first_job: u32 = NO_IDX,
}

struct RegistryJob {
    ticket: Ticket = Ticket{},
    next: u32 = NO_IDX,
}

fn clampSlotCap(n: usize): usize { return if (n > MAX_SLOTS) MAX_SLOTS else n; }
fn bucketCapacity(owners: usize, floor: usize): usize {
    const want = clampSlotCap(owners);
    let size: usize = if (16 > floor) 16 else floor;
    const need: u64 = (want as u64) *| 10;
    while (size < MAX_BUCKETS && need > ((size as u64) *| 7)) { size *= 2; } return size;
}

/// One resident authority registry across windows. Mutate synchronously in the update turn,
/// before the next input or reply, including between two draws.
pub struct AuthorityRegistry {
    members: ManagedVec<RegistryMember>, buckets: ManagedVec<u32>, first_child: ManagedVec<u32>,
    prev_sib: ManagedVec<u32>, next_sib: ManagedVec<u32>, free_slot: u32 = NO_IDX,
    jobs: ManagedVec<RegistryJob>, free_job: u32 = NO_IDX, owner_cap: usize = 0, job_cap: usize = 0,
    next_gen: u64 = 0, next_epoch: u64 = 0, next_rev: u64 = 0,
    static fn init(alloc: std.mem.Allocator, owners: usize, jobs_max: usize): AuthorityRegistry ! RaiiColError {
        const owner_cap = clampSlotCap(owners);
        const job_cap = clampSlotCap(jobs_max);
        const b_cap = bucketCapacity(owner_cap, 16);
        let r = AuthorityRegistry{
            members: ManagedVec<RegistryMember>.init(alloc), buckets: ManagedVec<u32>.init(alloc),
            first_child: ManagedVec<u32>.init(alloc), prev_sib: ManagedVec<u32>.init(alloc),
            next_sib: ManagedVec<u32>.init(alloc), jobs: ManagedVec<RegistryJob>.init(alloc),
            owner_cap: owner_cap, job_cap: job_cap,
        };
        let ok = false; defer if (!ok) r.~init();
        if (owner_cap > 0) {
            r.members.reserve(owner_cap)?; r.first_child.reserve(owner_cap)?; r.prev_sib.reserve(owner_cap)?;
            r.next_sib.reserve(owner_cap)?;
        }
        r.buckets.reserve(b_cap)?;
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.buckets.appendAssumeCapacity(NO_IDX); }
        if (job_cap > 0) r.jobs.reserve(job_cap)?;
        ok = true;
        return r;
    }
    fn reserveCaps(*_, owners: usize, jobs_max: usize): void ! RaiiColError {
        const owner_cap = clampSlotCap(owners);
        const job_cap = clampSlotCap(jobs_max);
        if (owner_cap > _.owner_cap) {
            const b_cap = bucketCapacity(owner_cap, _.buckets.len);
            _.members.reserve(owner_cap)?; _.buckets.reserve(b_cap)?; _.first_child.reserve(owner_cap)?;
            _.prev_sib.reserve(owner_cap)?; _.next_sib.reserve(owner_cap)?;
            _.owner_cap = owner_cap;
        }
        if (job_cap > _.job_cap) { _.jobs.reserve(job_cap)?; _.job_cap = job_cap; } } 
            fn bucketOf(key_val: u64): usize {
        const mask = _.buckets.len - 1;
        let b: usize = (mix64(key_val) as usize) & mask;
        while (true) {
            const at = _.buckets.buf[b];
            if (at == NO_IDX || _.members.buf[at as usize].target.owner.key == key_val) return b;
            b = (b + 1) & mask;
        }
    }
    fn memberIndex(key_val: u64): u32? {
        const at = _.buckets.buf[_.bucketOf(key_val)];
        return if (at == NO_IDX) null else at;
    }
    fn ownerIndex(owner: Owner): u32? {
        const idx = _.memberIndex(owner.key) ?? return null;
        return if (_.members.buf[idx as usize].target.owner.eql(owner)) idx else null;
    }
    fn growIndex(*_) {
        const n = _.buckets.len; let b: usize = 0;
        while (b < n) : (b += 1) { _.buckets.buf[b] = NO_IDX; _.buckets.appendAssumeCapacity(NO_IDX); }
        let i: usize = 0;
        while (i < _.members.len) : (i += 1) {
            const bi = _.bucketOf(_.members.buf[i].target.owner.key);
            _.buckets.buf[bi] = i as u32;
        }
    }
    fn removeKey(*_, key_val: u64) {
        const n = _.buckets.len; const mask = n - 1; let hole = _.bucketOf(key_val); let b = (hole + 1) & mask;
        while (_.buckets.buf[b] != NO_IDX) {
            const at = _.buckets.buf[b];
            const home: usize = (mix64(_.members.buf[at as usize].target.owner.key) as usize) & mask;
            if (((hole + n - home) & mask) < ((b + n - home) & mask)) { _.buckets.buf[hole] = at; hole = b; }
            b = (b + 1) & mask;
        }
        _.buckets.buf[hole] = NO_IDX;
    }
    fn linkChild(*_, child: u32, parent: u32) {
        const i: usize = child as usize;
        _.members.buf[i].parent = parent;
        _.prev_sib.buf[i] = NO_IDX;
        _.next_sib.buf[i] = NO_IDX;
        if (parent == NO_IDX) return;
        const first = _.first_child.buf[parent as usize];
        _.next_sib.buf[i] = first;
        if (first != NO_IDX) _.prev_sib.buf[first as usize] = child;
        _.first_child.buf[parent as usize] = child;
    }
    fn unlinkChild(*_, i: usize) {
        const parent = _.members.buf[i].parent;
        if (parent == NO_IDX) return;
        const prev = _.prev_sib.buf[i]; const next = _.next_sib.buf[i];
        if (prev == NO_IDX) {
            _.first_child.buf[parent as usize] = next;
        } else { _.next_sib.buf[prev as usize] = next; }
        if (next != NO_IDX) _.prev_sib.buf[next as usize] = prev;
    }
    fn parentEnabled(parent: u32): bool { return parent == NO_IDX || _.members.buf[parent as usize].eligible; }
    fn rotateSubtree(*_, root: u32, window: u64) {
        let cur = root;
        while (true) {
            const i: usize = cur as usize;
            const ok = _.members.buf[i].enabled && _.parentEnabled(_.members.buf[i].parent);
            _.next_epoch += 1;
            _.members.buf[i].target.epoch = _.next_epoch;
            _.members.buf[i].target.window = window;
            _.members.buf[i].eligible = ok;
            if (_.first_child.buf[i] != NO_IDX) { cur = _.first_child.buf[i]; continue; }
            while (cur != root && _.next_sib.buf[cur as usize] == NO_IDX) {
                cur = _.members.buf[cur as usize].parent;
            }
            if (cur == root) return;
            cur = _.next_sib.buf[cur as usize];
        }
    }

    /// Attach issues a fresh incarnation; a live key is never replaced in place.
    fn attach(*_, key_val: u64, at: Mount, action: u32): Owner? {
        let b = _.bucketOf(key_val);
        if (_.buckets.buf[b] != NO_IDX) return null;
        let parent: u32 = NO_IDX;
        if (p := at.parent) {
            const pi = _.ownerIndex(p) ?? return null;
            if (_.members.buf[pi as usize].target.window != at.window) return null;
            parent = pi;
        }
        let slot = _.free_slot;
        if (slot == NO_IDX) {
            if (_.members.len >= _.owner_cap) return null;
            if ((_.members.len + 1) * 10 > _.buckets.len * 7) {
                if (_.buckets.len * 2 > _.buckets.capacity()) return null;
                _.growIndex();
                b = _.bucketOf(key_val);
            }
            slot = _.members.len as u32;
        }
        _.next_gen += 1; _.next_epoch += 1;
        const owner = Owner{ key: key_val, gen: _.next_gen };
        const entry = RegistryMember{
            target: Target{ owner: owner, window: at.window, epoch: _.next_epoch, action: action },
            parent: parent, enabled: true, eligible: _.parentEnabled(parent), first_job: NO_IDX,
        };
        if (_.free_slot == NO_IDX) {
            _.members.appendAssumeCapacity(entry); _.first_child.appendAssumeCapacity(NO_IDX);
            _.prev_sib.appendAssumeCapacity(NO_IDX); _.next_sib.appendAssumeCapacity(NO_IDX);
        } else {
            _.free_slot = _.next_sib.buf[slot as usize];
            _.members.buf[slot as usize] = entry;
            _.first_child.buf[slot as usize] = NO_IDX;
        }
        _.buckets.buf[b] = slot;
        _.linkChild(slot, parent);
        return owner;
    }

    /// Reparents or moves `owner` to `to`, rotating subtree epochs. Rejects cycles and cross-window parents.
    fn moveOwner(*_, owner: Owner, to: Mount): bool {
        const root = _.ownerIndex(owner) ?? return false;
        let parent: u32 = NO_IDX;
        if (p := to.parent) {
            const pi = _.ownerIndex(p) ?? return false;
            if (_.members.buf[pi as usize].target.window != to.window) return false;
            parent = pi;
        }
        const i: usize = root as usize;
        if (_.members.buf[i].target.window == to.window && _.members.buf[i].parent == parent) return true;
        let anc = parent;
        while (anc != NO_IDX) { if (anc == root) return false; anc = _.members.buf[anc as usize].parent; }
        _.unlinkChild(i);
        _.linkChild(root, parent);
        _.rotateSubtree(root, to.window);
        return true;
    }
    fn releaseJob(*_, job: u32): u32 {
        const next = _.jobs.buf[job as usize].next;
        _.jobs.buf[job as usize].next = _.free_job;
        _.free_job = job;
        return next;
    }

    /// Retires `owner` and its entire descendant subtree plus outstanding jobs in postorder.
    fn retire(*_, owner: Owner): bool {
        const root = _.ownerIndex(owner) ?? return false;
        let cur = root;
        while (true) {
            const i: usize = cur as usize;
            if (_.first_child.buf[i] != NO_IDX) { cur = _.first_child.buf[i]; continue; }
            const parent = _.members.buf[i].parent;
            let job = _.members.buf[i].first_job;
            while (job != NO_IDX) { job = _.releaseJob(job); } _.members.buf[i].first_job = NO_IDX;
            _.unlinkChild(i);
            const key_val = _.members.buf[i].target.owner.key;
            _.removeKey(key_val);
            _.next_sib.buf[i] = _.free_slot;
            _.free_slot = cur;
            if (cur == root) return true;
            cur = parent;
        }
    }

    /// Updates enablement for `owner` and rotates its subtree's epochs and inherited eligibility.
    fn setEnabled(*_, owner: Owner, enabled: bool): bool {
        const root = _.ownerIndex(owner) ?? return false;
        const i: usize = root as usize;
        if (_.members.buf[i].enabled == enabled) return true;
        _.members.buf[i].enabled = enabled;
        const window = _.members.buf[i].target.window;
        _.rotateSubtree(root, window);
        return true;
    }

    /// Rotates epochs across `owner`'s subtree without altering enablement.
    fn revoke(*_, owner: Owner): bool {
        const root = _.ownerIndex(owner) ?? return false;
        const window = _.members.buf[root as usize].target.window;
        _.rotateSubtree(root, window);
        return true;
    }

    /// Looks up live right (including inherited eligibility) for `key_val`.
    fn right(key_val: u64): Right? {
        const idx = _.memberIndex(key_val) ?? return null;
        const m = _.members.buf[idx as usize];
        return Right{ target: m.target, enabled: m.eligible };
    }

    /// Starts or supersedes async service ticket on `(owner, slot)`.
    fn start(*_, owner: Owner, slot: Slot): Ticket? {
        const idx = _.ownerIndex(owner) ?? return null;
        const i: usize = idx as usize;
        const ticket = Ticket{ owner: owner, slot: slot, rev: _.next_rev + 1 };
        let pos = _.members.buf[i].first_job;
        while (pos != NO_IDX) {
            const k: usize = pos as usize;
            if (_.jobs.buf[k].ticket.slot.id == slot.id) {
                _.jobs.buf[k].ticket = ticket;
                _.next_rev = ticket.rev;
                return ticket;
            }
            pos = _.jobs.buf[k].next;
        }
        const job = RegistryJob{ ticket: ticket, next: _.members.buf[i].first_job };
        if (_.free_job == NO_IDX) {
            if (_.jobs.len >= _.job_cap) return null;
            pos = _.jobs.len as u32;
            _.jobs.appendAssumeCapacity(job);
        } else { pos = _.free_job; _.free_job = _.jobs.buf[pos as usize].next; _.jobs.buf[pos as usize] = job; }
        _.members.buf[i].first_job = pos;
        _.next_rev = ticket.rev;
        return ticket;
    }

    /// Consumes an exact live ticket once, releasing its job slot.
    fn consume(*_, ticket: Ticket): bool {
        const slot = _.ownerIndex(ticket.owner) ?? return false;
        const i: usize = slot as usize; let pos = _.members.buf[i].first_job; let prev: u32 = NO_IDX;
        while (pos != NO_IDX) {
            const k: usize = pos as usize;
            if (_.jobs.buf[k].ticket.eql(ticket)) {
                const next = _.releaseJob(pos);
                if (prev == NO_IDX) {
                    _.members.buf[i].first_job = next;
                } else { _.jobs.buf[prev as usize].next = next; }
                return true;
            }
            prev = pos;
            pos = _.jobs.buf[k].next;
        }
        return false;
    }
    fn deinit(*_) { _.~init(); }
    ~init() {
        _.members.~init(); _.buckets.~init(); _.first_child.~init(); _.prev_sib.~init(); _.next_sib.~init();
        _.jobs.~init();
    }
}

// ============================================================================
// DisplayedLatch (3-Slot Visible / Prepared / Submitted Confirmation Pipeline)
// ============================================================================

fn fieldProjected(f: &RouteTable, target: Target): bool {
    const rs = f.rows.asSlice(); let i: usize = 0;
    while (i < rs.len) : (i += 1) {
        if (rs[i].lane == Lane.Control) {
            if (found := rs[i].target) { if (found.eql(target)) return true; } } } return false;
}

fn frameOk(f: &RouteTable): bool {
    const rs = f.rows.asSlice(); let i: usize = 0;
    while (i < rs.len) : (i += 1) {
        if (t := rs[i].target) { if (t.window != f.stamp.window) return false; } }
            let row_cursor: usize = 0; const fs = f.fields.asSlice(); let j: usize = 0;
    while (j < fs.len) : (j += 1) {
        const fd = fs[j];
        if (fd.target.window != f.stamp.window) return false;
        const first: usize = fd.first_stop as usize;
        const count: usize = fd.stop_count as usize;
        if (first > f.stops.len || count > f.stops.len - first) return false;
        let matched = false; let k = row_cursor;
        while (k < rs.len) : (k += 1) {
            if (rs[k].lane == Lane.Control) {
                if (found := rs[k].target) {
                    if (found.eql(fd.target)) {
                        row_cursor = k;
                        matched = true;
                        break;
                    }
                }
            }
        }
        if (!matched && !fieldProjected(f, fd.target)) return false;
    }
    return true;
}

/// Triple-buffered route publication latch (`visible`, `prepared`, `submitted`).
/// An empty rev 0 is visible until the first `confirm(..., Presentation.Displayed)`.
pub struct DisplayedLatch {
    visible: RouteTable, prepared: RouteTable, submitted: RouteTable, receipt: Submission? = null,
    static fn init(alloc: std.mem.Allocator, window: u64, routes_cap: usize, stops_cap: usize): DisplayedLatch ! RaiiColError {
        let vis = RouteTable.init(alloc, window, routes_cap, stops_cap)?;
        let ok_v = false;
        defer if (!ok_v) vis.~init();
        let prep = RouteTable.init(alloc, window, routes_cap, stops_cap)?;
        let ok_p = false;
        defer if (!ok_p) prep.~init();
        let sub = RouteTable.init(alloc, window, routes_cap, stops_cap)?;
        ok_v = true;
        ok_p = true;
        return DisplayedLatch{ visible: move vis, prepared: move prep, submitted: move sub, receipt: null };
    }
    fn reserveCaps(*_, routes_cap: usize, stops_cap: usize): void ! RaiiColError {
        _.visible.reserveCaps(routes_cap, stops_cap)?;
        _.prepared.reserveCaps(routes_cap, stops_cap)?;
        _.submitted.reserveCaps(routes_cap, stops_cap)?;
    }
    fn newestRev(): u64 {
        let newest = _.visible.stamp.rev;
        if (_.prepared.stamp.rev > newest) newest = _.prepared.stamp.rev;
        if (_.submitted.stamp.rev > newest) newest = _.submitted.stamp.rev;
        return newest;
    }

    /// Stages a strictly newer revision by swapping ownership with `prepared`.
    fn prepare(*_, frame: *RouteTable): bool {
        if (frame.stamp.window != _.visible.stamp.window) return false;
        if (frame.stamp.rev == 0) return false;
        if (frame.stamp.rev <= _.newestRev()) return false;
        if (!frameOk(frame)) return false;
        const held = move _.prepared;
        _.prepared = move frame.*;
        frame.* = move held;
        frame.clearFrame();
        return true;
    }

    /// Promotes `prepared` to `submitted` under `receipt`. Backpressure rejects concurrent submissions.
    fn submit(*_, receipt: Submission): bool {
        if (_.receipt != null) return false;
        if (!receipt.stamp.eql(_.prepared.stamp)) return false;
        if (receipt.stamp.window != _.visible.stamp.window) return false;
        if (receipt.stamp.rev == 0) return false;
        const staged = move _.prepared;
        _.prepared = move _.submitted; _.submitted = move staged; _.receipt = receipt;
        return true;
    }

    /// Confirms an exact submitted receipt; `.Displayed` swaps `submitted` into `visible`.
    fn confirm(*_, receipt: Submission, result: Presentation): bool {
        const held = _.receipt ?? return false;
        if (!held.eql(receipt)) return false;
        _.receipt = null;
        if (result == Presentation.Displayed) {
            const shown = move _.submitted;
            _.submitted = move _.visible; _.visible = move shown;
        }
        _.submitted.clearFrame();
        return true;
    }
    fn visibleStamp(): Stamp { return _.visible.stamp; }
    fn visibleRows(): []const Region { return _.visible.rows.asSlice(); }
    fn visibleFields(): []const AuthorityFieldRoute { return _.visible.fields.asSlice(); }
    fn visibleStops(): []const GlyphStop { return _.visible.stops.asSlice(); }
    fn routesMut(*_): *RouteTable { return *_.visible; }
    fn deinit(*_) { _.~init(); }
    ~init() { _.visible.~init(); _.prepared.~init(); _.submitted.~init(); }
}

// ============================================================================
// Region Picking, Direct Lookup & Live Authority Admission
// ============================================================================

/// A rectangle a caller may only use when it has a finite origin and positive extent.
@inline
pub fn rectOk(r: Region): bool {
    return isFiniteF32(r.x) && isFiniteF32(r.y) && isFiniteF32(r.w) && isFiniteF32(r.h)
        && r.w > 0.0 && r.h > 0.0;
}

@inline
fn cornerRadius(v: f32): f32 { return if (isFiniteF32(v) && v > 0.01 && v < 1.0e9) v else 0.0; }

/// Exact half-open AABB containment intersected with each active corner-local circle,
/// including inverse rotation around `(pivot_x, pivot_y)` when `r.degrees != 0.0`.
pub fn rectHolds(r: Region, px: f32, py: f32): bool {
    let x = px; let y = py;
    if (r.degrees != 0.0) {
        const rad: f32 = r.degrees * 0.01745329252;
        const c: f32 = @cos(rad); const s: f32 = @sin(rad);
        x = r.pivot_x + c * (px - r.pivot_x) + s * (py - r.pivot_y);
        y = r.pivot_y - s * (px - r.pivot_x) + c * (py - r.pivot_y);
    }
    if (!(x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h)) return false;
    const tl = cornerRadius(r.r_tl); const tr = cornerRadius(r.r_tr); const br = cornerRadius(r.r_br);
    const bl = cornerRadius(r.r_bl);
    if (tl == 0.0 && tr == 0.0 && br == 0.0 && bl == 0.0) return true;
    const use_clip = isFiniteF32(r.clip_x) && isFiniteF32(r.clip_y)
        && isFiniteF32(r.clip_w) && isFiniteF32(r.clip_h)
        && r.clip_w > 0.0 && r.clip_h > 0.0 && r.clip_w < 1.0e9 && r.clip_h < 1.0e9;
    const x0 = if (use_clip) r.clip_x else r.x;
    const y0 = if (use_clip) r.clip_y else r.y;
    const x1 = x0 + (if (use_clip) r.clip_w else r.w);
    const y1 = y0 + (if (use_clip) r.clip_h else r.h);
    if (!(x >= x0 && x < x1 && y >= y0 && y < y1)) return false;
    if (tl > 0.0 && x < x0 + tl && y < y0 + tl) {
        const dx = x - (x0 + tl); const dy = y - (y0 + tl);
        if (dx * dx + dy * dy > tl * tl) return false;
    }
    if (tr > 0.0 && x > x1 - tr && y < y0 + tr) {
        const dx = x - (x1 - tr); const dy = y - (y0 + tr);
        if (dx * dx + dy * dy > tr * tr) return false;
    }
    if (br > 0.0 && x > x1 - br && y > y1 - br) {
        const dx = x - (x1 - br); const dy = y - (y1 - br);
        if (dx * dx + dy * dy > br * br) return false;
    }
    if (bl > 0.0 && x < x0 + bl && y > y1 - bl) {
        const dx = x - (x0 + bl); const dy = y - (y1 - bl);
        if (dx * dx + dy * dy > bl * bl) return false;
    }
    return true;
}

/// Front-to-back pick strictly below `before`. A blocker (`target == null`) in any lane stops the search.
pub fn pickRegionBelow(
    stamp: Stamp, rows: []const Region, lane: Lane, x: f32, y: f32, before: usize,
): PickRow? {
    if (!isFiniteF32(x) || !isFiniteF32(y)) return null;
    let i: usize = if (before < rows.len) before else rows.len;
    while (i > 0) {
        i -= 1;
        const row = rows[i];
        if (!rectOk(row)) continue;
        if (!rectHolds(row, x, y)) continue;
        const target = row.target ?? return null;
        if (row.lane != lane) continue;
        return PickRow{ pick: Pick{ stamp: stamp, target: target }, row_idx: i };
    }
    return null;
}

/// Front-to-back pick across `rows`. A blocker stops the search; other lanes are skipped.
pub fn pickRegion(stamp: Stamp, rows: []const Region, lane: Lane, x: f32, y: f32): Pick? {
    const res = pickRegionBelow(stamp, rows, lane, x, y, rows.len) ?? return null;
    return res.pick;
}

pub fn pickBelow(routes: &RouteTable, lane: Lane, x: f32, y: f32, before: usize): PickRow? {
    return pickRegionBelow(routes.stamp, routes.rows.asSlice(), lane, x, y, before);
}

pub fn pick(routes: &RouteTable, lane: Lane, x: f32, y: f32): Pick? {
    return pickRegion(routes.stamp, routes.rows.asSlice(), lane, x, y);
}

pub fn findInLane(stamp: Stamp, rows: []const Region, lane: Lane, key_val: u64): Pick? {
    let i = rows.len;
    while (i > 0) {
        i -= 1;
        const row = rows[i];
        if (row.lane != lane) continue;
        if (!rectOk(row)) continue;
        if (target := row.target) {
            if (target.owner.key == key_val) return Pick{ stamp: stamp, target: target };
        }
    }
    return null;
}

pub fn lookup(routes: &RouteTable, key_val: u64, lane: Lane): Pick? {
    return findInLane(routes.stamp, routes.rows.asSlice(), lane, key_val);
}

pub fn lookupControl(routes: &RouteTable, key_val: u64): Pick? {
    return findInLane(routes.stamp, routes.rows.asSlice(), Lane.Control, key_val);
}

pub fn findField(stamp: Stamp, fields: []const AuthorityFieldRoute, p: Pick): AuthorityFieldRoute? {
    if (!p.stamp.eql(stamp)) return null;
    let i: usize = 0;
    while (i < fields.len) : (i += 1) { if (fields[i].target.eql(p.target)) return fields[i]; } return null;
}

pub fn fieldRouteFromTable(routes: &RouteTable, p: Pick): AuthorityFieldRoute? {
    return findField(routes.stamp, routes.fields.asSlice(), p);
}

/// Live authority decides, never the projection: window, whole target, and enablement.
pub fn checkRight(p: Pick, live: Right?): Target? {
    if (p.stamp.window != p.target.window) return null;
    const right = live ?? return null;
    if (!right.enabled) return null;
    if (!right.target.eql(p.target)) return null;
    return p.target;
}

/// Re-reads live authority at dispatch. No cached grant can outlive an update.
pub fn admit(a: &AuthorityRegistry, p: Pick): Target? { return checkRight(p, a.right(p.target.owner.key)); }

// ============================================================================
// Routing Action Tags, Grips, Targets & `Membership` Reconciler
// ============================================================================

pub enum Action: u8 {
    Scope = 0, Press = 1, Field = 2, Scroll = 3, Shortcut = 4, Secondary = 5,
    fn toU32(): u32 {
        switch (_) {
            .Scope => return 0,
            .Press => return 1,
            .Field => return 2,
            .Scroll => return 3,
            .Shortcut => return 4,
            .Secondary => return 5,
        }
    }
}

/// The editor's lifetime belongs to its document, separate from the presenting control.
pub struct EditorTarget {
    field: Id = NO_KEY,
    document: Owner = Owner{},
    target: Target = Target{},
    fn eql(other: EditorTarget): bool {
        return _.field.eql(other.field) && _.document.eql(other.document) && _.target.eql(other.target);
    }
}

/// Active pointer-drag gesture latched on `Input.Down`, capturing owner and start geometry.
pub struct DragGrip {
    owner: Owner = Owner{},
    window: u64 = 0, epoch: u64 = 0,
    rect: Rect = Rect{},
    start_x: f32 = 0.0, start_y: f32 = 0.0,
    fn eql(other: DragGrip): bool {
        return _.owner.eql(other.owner)
            && _.window == other.window
            && _.epoch == other.epoch
            && _.rect.eql(other.rect)
            && _.start_x == other.start_x
            && _.start_y == other.start_y;
    }
}

/// Window- and epoch-qualified owner identity for `View.on_input` hover, focus, and leave tracking.
pub struct InputTarget {
    owner: Owner = Owner{},
    window: u64 = 0, epoch: u64 = 0,
    fn eql(other: InputTarget): bool {
        return _.owner.eql(other.owner) && _.window == other.window && _.epoch == other.epoch;
    }
}

/// Active `View.on_input` pointer capture latched when a `Down` returns `.Send` or `.Take`.
pub struct InputGrip {
    owner: Owner = Owner{},
    window: u64 = 0, epoch: u64 = 0, button: Button = Button.Left, started_on_top: bool = true, serial: u64 = 0,
    rect: Rect = Rect{},
    fn eql(other: InputGrip): bool {
        return _.owner.eql(other.owner)
            && _.window == other.window
            && _.epoch == other.epoch
            && _.button == other.button
            && _.started_on_top == other.started_on_top
            && _.serial == other.serial
            && _.rect.eql(other.rect);
    }
}

/// Live mounted control state tracked in `Membership.live`.
pub struct Managed {
    owner: Owner = Owner{},
    action: Action = Action.Scope, editor: EditorTarget? = null, disabled: bool = false, blocked: bool = false,
    draggable: bool = false, input_mask: u16 = 0, right_click: bool = false,
    /// The resolved parent this incarnation was last bound under.
    parent: Owner? = null,
}

const MOUNT_WANTED: u8 = 1;
const MOUNT_DISABLED: u8 = 2;
const MOUNT_BLOCKED: u8 = 4;
const MOUNT_KEPT: u8 = 8;
const MOUNT_DRAGGABLE: u8 = 16;
const MOUNT_INPUT_HANDLER: u8 = 32;
const MOUNT_RIGHT_CLICK: u8 = 64;

/// Cold per-node mount state allocated only for nodes with non-default fields.
struct MountCold {
    was_parent: Owner? = null, owner: Owner? = null, target_ix: u32 = NO_SLOT, editor_ix: u32 = NO_SLOT,
    input_mask: u16 = 0,
}

enum ParentHint: u8 { Unchanged = 0, Check = 1 }

/// Maps a declared node `i` to its routing `Action`.
pub fn roleTag(d: &Decl, meta: &RouteMeta, i: usize): Action {
    const k = d.kind.buf[i];
    if (isScrollKind(k)) return Action.Scroll;
    if (d.msg.buf[i] != null) return Action.Press;
    if (isButtonKind(k)) {
        const ff = nodeFieldFlags(d, meta, i);
        if (isDraggableNode(meta, i) || (isInputHandlerNode(meta, i) && !ff.is_field)) { return Action.Press; }
        if (isSecondaryOnlyNode(d, meta, i)) return Action.Secondary;
        return Action.Field;
    }
    if (isDraggableNode(meta, i) || isInputHandlerNode(meta, i)) return Action.Press;
    if (isRightClickNode(meta, i)) return Action.Secondary;
    return Action.Scope;
}

/// First earlier slot in `keys[0..i]` matching `id`, if any (duplicate shortcut detection).
pub fn firstKeySlot(keys: []const KeyBind, i: usize, id: Id): usize? {
    let j: usize = 0;
    while (j < i) : (j += 1) { if (keys[j].id.eql(id)) return j; } return null;
}

fn resetSlots(v: *ManagedVec<u32>, n: usize): void ! RaiiColError {
    const have = v.len;
    const keep: usize = if (have < n) have else n;
    let i: usize = 0;
    while (i < keep) : (i += 1) { v.buf[i] = NO_SLOT; } if (have > n) {
        v.truncate(n);
    } else if (n > have) {
        v.reserve(n)?;
        let j = have;
        while (j < n) : (j += 1) { v.appendAssumeCapacity(NO_SLOT); }
    }
}

/// A pane move transfers its entire subtree; the source window forgets foreign owners without retiring them.
pub fn retireLocal(a: *AuthorityRegistry, window: u64, owner: Owner) {
    if (r := a.right(owner.key)) {
        if (r.target.window == window) { * = a.retire(owner); } } } 
            fn retireShortcut(a: *AuthorityRegistry, window: u64, key_val: u64): Owner? {
    if (r := a.right(key_val)) {
        if (r.target.window == window && r.target.action == Action.Shortcut.toU32()) {
            * = a.retire(r.target.owner);
            return r.target.owner;
        }
    }
    return null;
}

fn reconcileOwner(
    a: *AuthorityRegistry,
    key_val: u64, at: Mount, action: u32, hint: ParentHint,
): Owner? {
    if (r := a.right(key_val)) {
        if (r.target.window != at.window || r.target.action != action) return null;
        if (hint == ParentHint.Unchanged || a.moveOwner(r.target.owner, at)) return r.target.owner;
        * = a.retire(r.target.owner);
    }
    return a.attach(key_val, at, action);
}

fn optOwnerEql(a: Owner?, b: Owner?): bool {
    if (va := a) { if (vb := b) return va.eql(vb); return false; } return b == null;
}

/// Reconciles declared controls, shortcuts, and ancestry against a resident `AuthorityRegistry`.
pub struct Membership {
    live: ManagedVec<Managed>, shortcuts: ManagedVec<Owner>, flags: ManagedVec<u8>, mark: ManagedVec<u32>,
    live_at: ManagedVec<u32>, cold_ix: ManagedVec<u32>, cold: ManagedVec<MountCold>,
    cold_targets: ManagedVec<Target>, cold_editors: ManagedVec<EditorTarget>, ids: ManagedVec<Id>,
    index: IdIndex, has_key_dups: bool = false, has_right_click: bool = false,
    static fn init(alloc: std.mem.Allocator, cap: usize): Membership ! RaiiColError {
        const min32: usize = if (32 > cap) 32 else cap;
        let ix = IdIndex.init(alloc, min32)?; let ok_ix = false;
        defer if (!ok_ix) ix.~init();
        let m = Membership{
            live: ManagedVec<Managed>.init(alloc), shortcuts: ManagedVec<Owner>.init(alloc),
            flags: ManagedVec<u8>.init(alloc), mark: ManagedVec<u32>.init(alloc),
            live_at: ManagedVec<u32>.init(alloc), cold_ix: ManagedVec<u32>.init(alloc),
            cold: ManagedVec<MountCold>.init(alloc), cold_targets: ManagedVec<Target>.init(alloc),
            cold_editors: ManagedVec<EditorTarget>.init(alloc), ids: ManagedVec<Id>.init(alloc), index: move ix,
        };
        ok_ix = true;
        let ok = false; defer if (!ok) m.~init();
        if (cap > 0) {
            m.live.reserve(cap)?; m.flags.reserve(cap)?; m.mark.reserve(cap)?; m.live_at.reserve(cap)?;
            m.cold_ix.reserve(cap)?; m.cold.reserve(cap)?; m.cold_targets.reserve(cap)?;
            m.cold_editors.reserve(cap)?;
        }
        m.shortcuts.reserve(min32)?; m.ids.reserve(min32)?;
        ok = true;
        return m;
    }
    fn ensureCold(*_, i: usize): usize ! RaiiColError {
        const existing = _.cold_ix.buf[i];
        if (existing != NO_SLOT) return existing as usize;
        const at = _.cold.len;
        _.cold.push(MountCold{})?;
        _.cold_ix.buf[i] = at as u32;
        return at;
    }
    fn nodeOwner(i: usize): Owner? {
        const cx = _.cold_ix.buf[i];
        if (cx == NO_SLOT) return null;
        return _.cold.buf[cx as usize].owner;
    }
    fn editorMatches(i: usize, expected: EditorTarget?): bool {
        const cx = _.cold_ix.buf[i];
        const ex: u32 = if (cx == NO_SLOT) NO_SLOT else _.cold.buf[cx as usize].editor_ix;
        if (want := expected) { return ex != NO_SLOT && _.cold_editors.buf[ex as usize].eql(want); }
        return ex == NO_SLOT;
    }
    fn setNodeEditor(*_, i: usize, ed: EditorTarget): void ! RaiiColError {
        const cx = _.ensureCold(i)?; const ex = _.cold.buf[cx].editor_ix;
        if (ex != NO_SLOT) {
            _.cold_editors.buf[ex as usize] = ed;
        } else { const at = _.cold_editors.len; _.cold_editors.push(ed)?; _.cold.buf[cx].editor_ix = at as u32; }
    }

    /// Looks up a live, enabled, unblocked `Managed` record for `owner`.
    fn member(owner: Owner): Managed? {
        if (_.ids.len == 0) return null;
        const i = _.index.find(_.ids.asSlice(), Id{ bits: owner.key }) ?? return null;
        if (i >= _.live_at.len) return null;
        const slot = _.live_at.buf[i];
        if (slot == NO_SLOT || (slot as usize) >= _.live.len) return null;
        const item = _.live.buf[slot as usize];
        return if (item.owner.eql(owner) && !item.disabled && !item.blocked) item else null;
    }
    fn memberInputMask(owner: Owner): u16 { if (item := _.member(owner)) return item.input_mask; return 0; }
    fn isMemberDraggable(owner: Owner): bool { if (item := _.member(owner)) return item.draggable; return false; }
    fn isMemberInputHandler(owner: Owner): bool { return _.memberInputMask(owner) != 0; }
    fn memberWantsInput(owner: Owner, mask: InputMask): bool { return (_.memberInputMask(owner) & mask.bits()) != 0; }
    fn memberHasRightClick(owner: Owner): bool { if (item := _.member(owner)) return item.right_click; return false; }

    /// True if `child` equals `root` or walks up mounted `parent` links to `root`.
    fn inSubtree(child: Owner, root: Owner): bool {
        let cur = child;
        while (!cur.eql(root)) {
            const item = _.member(cur) ?? return false;
            const parent = item.parent ?? return false;
            cur = parent;
        }
        return true;
    }
    fn markPaths(*_, d: &Decl, meta: &RouteMeta, editors: []const EditorTarget): void ! RaiiColError {
        _.cold.clearRetainingCapacity(); _.cold_targets.clearRetainingCapacity();
        _.cold_editors.clearRetainingCapacity(); _.ids.clearRetainingCapacity();
        if (!d.has_routes) {
            _.flags.clearRetainingCapacity(); _.mark.clearRetainingCapacity();
            _.live_at.clearRetainingCapacity(); _.cold_ix.clearRetainingCapacity();
            return;
        }
        _.ids.appendSlice(d.id.asSlice())?;
        _.index.fill(_.ids.asSlice())?;
        const n = d.len(); const have = _.flags.len;
        const keep: usize = if (have < n) have else n;
        let i: usize = 0;
        while (i < keep) : (i += 1) {
            const want = isButtonKind(d.kind.buf[i]) || isScrollKind(d.kind.buf[i]) || d.msg.buf[i] != null;
            _.flags.buf[i] = if (want) MOUNT_WANTED else 0;
        }
        if (have > n) {
            _.flags.truncate(n);
        } else if (n > have) {
            _.flags.reserve(n)?;
            let j = have;
            while (j < n) : (j += 1) {
                const want = isButtonKind(d.kind.buf[j]) || isScrollKind(d.kind.buf[j]) || d.msg.buf[j] != null;
                _.flags.appendAssumeCapacity(if (want) MOUNT_WANTED else 0);
            }
        }
        resetSlots(*_.mark, n)?;
        resetSlots(*_.live_at, n)?;
        resetSlots(*_.cold_ix, n)?;
        i = 0;
        while (i < editors.len) : (i += 1) {
            const ed = editors[i];
            if (idx := _.index.find(_.ids.asSlice(), ed.field)) { _.setNodeEditor(idx, ed)?; } }
                const ks = d.keys.asSlice();
        i = 0;
        while (i < ks.len) : (i += 1) {
            if (idx := _.index.find(_.ids.asSlice(), ks[i].scope)) { _.flags.buf[idx] |= MOUNT_WANTED; } }
                const dms = d.marks.asSlice();
        i = 0;
        while (i < dms.len) : (i += 1) {
            const mk = dms[i]; const at: usize = mk.node as usize;
            if (at >= n) continue;
            if (_.mark.buf[at] == NO_SLOT) _.mark.buf[at] = i as u32;
            if ((mk.flags & DISABLED) != 0) _.flags.buf[at] |= MOUNT_DISABLED;
        }
        const rms = meta.marks.asSlice();
        i = 0;
        while (i < rms.len) : (i += 1) {
            const mk = rms[i]; const at: usize = mk.node as usize;
            if (at >= n) continue;
            if ((mk.flags & DISABLED) != 0) _.flags.buf[at] |= MOUNT_DISABLED;
            if (mk.draggable) _.flags.buf[at] |= MOUNT_WANTED | MOUNT_DRAGGABLE;
            if (mk.input_mask != 0) {
                _.flags.buf[at] |= MOUNT_WANTED | MOUNT_INPUT_HANDLER;
                const cx = _.ensureCold(at)?;
                if (_.cold.buf[cx].input_mask == 0) { _.cold.buf[cx].input_mask = mk.input_mask; } }
                    if (mk.right_click != null) _.flags.buf[at] |= MOUNT_WANTED | MOUNT_RIGHT_CLICK;
        }
        let offset: usize = 0;
        while (offset < n) : (offset += 1) {
            const idx = n - offset - 1; const p = d.parent.buf[idx];
            if (p != NO_NODE && (_.flags.buf[idx] & MOUNT_WANTED) != 0) { _.flags.buf[p as usize] |= MOUNT_WANTED; } }
                }  fn prune(*_, a: *AuthorityRegistry, window: u64, d: &Decl, meta: &RouteMeta): void ! RaiiColError {
        const ls = _.live.asSlice(); let idx: usize = 0;
        while (idx < ls.len) : (idx += 1) {
            const old = ls[idx]; let kept = false;
            if (d.has_routes) {
                if (i := _.index.find(_.ids.asSlice(), Id{ bits: old.owner.key })) {
                    if ((_.flags.buf[i] & MOUNT_WANTED) != 0 && roleTag(d, meta, i) == old.action
                        && _.editorMatches(i, old.editor)) {
                        if (old.blocked) {
                            if (r := a.right(old.owner.key)) {
                                if (r.target.owner.eql(old.owner)) _.flags.buf[i] |= MOUNT_BLOCKED;
                            }
                        }
                        _.flags.buf[i] |= MOUNT_KEPT;
                        if (old.parent != null) {
                            const cx = _.ensureCold(i)?;
                            _.cold.buf[cx].was_parent = old.parent;
                        } else if (_.cold_ix.buf[i] != NO_SLOT) {
                            _.cold.buf[_.cold_ix.buf[i] as usize].was_parent = null;
                        }
                        kept = true;
                    }
                }
            }
            if (!kept) retireLocal(a, window, old.owner);
        }
        _.live.clearRetainingCapacity();
    }
    fn pruneShortcuts(*_, a: *AuthorityRegistry, window: u64, d: &Decl): bool ! RaiiColError {
        const n = d.keys.len;
        if (_.shortcuts.len == 0) {
            if (n <= 1) return false;
            if (n <= 64) return true;
            _.ids.clearRetainingCapacity();
            const ks = d.keys.asSlice(); let i: usize = 0;
            while (i < ks.len) : (i += 1) { _.ids.push(ks[i].id)?; } _.index.fill(_.ids.asSlice())?;
            return _.index.duplicates;
        }
        _.ids.clearRetainingCapacity();
        const ks = d.keys.asSlice(); let i: usize = 0;
        while (i < ks.len) : (i += 1) { _.ids.push(ks[i].id)?; } if (_.ids.len > 0) _.index.fill(_.ids.asSlice())?;
        const has_dups = n > 1 && _.index.duplicates;
        const scs = _.shortcuts.asSlice();
        i = 0;
        while (i < scs.len) : (i += 1) {
            const old = scs[i];
            if (_.ids.len == 0 || _.index.find(_.ids.asSlice(), Id{ bits: old.key }) == null) {
                retireLocal(a, window, old);
            }
        }
        _.shortcuts.clearRetainingCapacity();
        return has_dups;
    }
    fn syncKeys(*_, a: *AuthorityRegistry, window: u64, d: &Decl, check_dups: bool): void ! RaiiColError {
        const ks = d.keys.asSlice(); let i: usize = 0;
        while (i < ks.len) : (i += 1) {
            const k = ks[i];
            if (check_dups) {
                if (prev := firstKeySlot(ks, i, k.id)) {
                    if (ks[prev].key_code != k.key_code || ks[prev].mods != k.mods || !ks[prev].owner.eql(k.owner)) {
                        if (owner := retireShortcut(a, window, k.id.bits)) {
                            let si: usize = 0;
                            while (si < _.shortcuts.len) : (si += 1) {
                                if (_.shortcuts.buf[si].eql(owner)) {
                                    const last = _.shortcuts.len - 1;
                                    _.shortcuts.buf[si] = _.shortcuts.buf[last];
                                    _.shortcuts.truncate(last);
                                    break;
                                }
                            }
                        }
                    }
                    continue;
                }
            }
            let parent: Owner? = null;
            if (!k.scope.isNone()) {
                if (node := _.index.find(_.ids.asSlice(), k.scope)) { parent = _.nodeOwner(node); }
                    if (parent == null) { * = retireShortcut(a, window, k.id.bits); continue; } }
                    const at = Mount{ window: window, parent: parent };
            if (owner := reconcileOwner(a, k.id.bits, at, Action.Shortcut.toU32(), ParentHint.Check)) {
                _.shortcuts.push(owner)?;
            }
        }
    }

    /// Reconciles all live controls and shortcuts for `window` against `d`, `meta`, and `editors`.
    fn sync(
        *_,
        a: *AuthorityRegistry, window: u64, d: &Decl, meta: &RouteMeta, editors: []const EditorTarget,
    ): void ! RaiiColError {
        if (!d.has_routes && _.flags.len == 0 && _.shortcuts.len == 0) {
            _.has_key_dups = false; _.has_right_click = false;
            return;
        }
        const check_key_dups = _.pruneShortcuts(a, window, d)?;
        _.markPaths(d, meta, editors)?;
        _.prune(a, window, d, meta)?;
        let any_right_click = false; const n = _.flags.len; let i: usize = 0;
        while (i < n) : (i += 1) {
            const f = _.flags.buf[i];
            if ((f & MOUNT_WANTED) == 0) continue;
            const p = d.parent.buf[i];
            const parent: Owner? = if (p == NO_NODE) null else _.nodeOwner(p as usize);
            if (p != NO_NODE && parent == null) continue;
            const at = Mount{ window: window, parent: parent };
            const key_val = d.id.buf[i].bits; const action = roleTag(d, meta, i); const action_u32 = action.toU32();
            const kept = (f & MOUNT_KEPT) != 0; const cx0 = _.cold_ix.buf[i];
            const was_parent: Owner? = if (kept && cx0 != NO_SLOT) _.cold.buf[cx0 as usize].was_parent else null;
            const hint: ParentHint = if (kept && optOwnerEql(was_parent, parent)) ParentHint.Unchanged else ParentHint.Check;
            const owner = reconcileOwner(a, key_val, at, action_u32, hint) ?? continue;
            const disabled = (f & MOUNT_DISABLED) != 0;
            const blocked = (f & MOUNT_BLOCKED) != 0;
            const draggable = (f & MOUNT_DRAGGABLE) != 0;
            const input_mask: u16 = if ((f & MOUNT_INPUT_HANDLER) != 0 && cx0 != NO_SLOT) _.cold.buf[cx0 as usize].input_mask else 0;
            const right_click = (f & MOUNT_RIGHT_CLICK) != 0;
            if (right_click) any_right_click = true;
            * = a.setEnabled(owner, !disabled && !blocked);
            const cx: usize = if (cx0 != NO_SLOT) (cx0 as usize) else (_.ensureCold(i)?);
            _.cold.buf[cx].owner = owner;
            if (action != Action.Scope) {
                if (right := a.right(key_val)) {
                    if (right.enabled) {
                        const tx = _.cold_targets.len;
                        _.cold_targets.push(right.target)?;
                        _.cold.buf[cx].target_ix = tx as u32;
                    }
                }
            }
            _.live_at.buf[i] = _.live.len as u32;
            const ex = _.cold.buf[cx].editor_ix;
            const editor: EditorTarget? = if (ex == NO_SLOT) null else _.cold_editors.buf[ex as usize];
            _.live.push(Managed{
                owner: owner, action: action, editor: editor, disabled: disabled, blocked: blocked,
                draggable: draggable, input_mask: input_mask, right_click: right_click, parent: parent,
            })?;
        }
        _.has_right_click = any_right_click; _.has_key_dups = check_key_dups;
        _.syncKeys(a, window, d, check_key_dups)?;
    }

    /// Pairs a projected `Hit` with the live `Target` cached for its declaration row.
    fn projected(hit: Hit): Target? {
        const i: usize = hit.node as usize;
        if (i >= _.flags.len) return null;
        const cx = _.cold_ix.buf[i];
        if (cx == NO_SLOT) return null;
        const tx = _.cold.buf[cx as usize].target_ix;
        if (tx == NO_SLOT) return null;
        const t = _.cold_targets.buf[tx as usize];
        return if (t.owner.key == hit.id.bits) t else null;
    }

    /// Folds explicit command disables into `d.marks` and stamps `d.owner_gen` once per declaration.
    fn applyBlocks(d: *Decl): void ! RaiiColError {
        const old = d.marks.len;
        const disabled_mk = Mark{ node: 0, flags: DISABLED, value_at: 0, value_len: 0 };
        const n = _.flags.len; let i: usize = 0;
        while (i < n) : (i += 1) {
            const cx = _.cold_ix.buf[i];
            if (cx == NO_SLOT) { d.owner_gen.push(0)?; continue; } if (owner := _.cold.buf[cx as usize].owner) {
                d.owner_gen.push(owner.gen)?;
            } else { d.owner_gen.push(0)?; continue; }
            if ((_.flags.buf[i] & (MOUNT_BLOCKED | MOUNT_DISABLED)) != MOUNT_BLOCKED) continue;
            const mk = _.mark.buf[i];
            if (mk == NO_SLOT) {
                d.marks.push(disabled_mk)?;
            } else { d.marks.buf[mk as usize].flags |= DISABLED; }
        }
        // Merge newly appended marks into the sorted column from the back, moving each mark <= 1 time.
        let src = old; let dst = d.marks.len; let offset: usize = 0;
        while (offset < n) : (offset += 1) {
            if (dst == src) break;
            const idx = n - offset - 1;
            if ((_.flags.buf[idx] & (MOUNT_BLOCKED | MOUNT_DISABLED)) != MOUNT_BLOCKED) continue;
            if (_.mark.buf[idx] != NO_SLOT) continue;
            const cx = _.cold_ix.buf[idx];
            if (cx == NO_SLOT || _.cold.buf[cx as usize].owner == null) continue;
            while (src > 0 && (d.marks.buf[src - 1].node as usize) > idx) {
                src -= 1;
                dst -= 1;
                d.marks.buf[dst] = d.marks.buf[src];
            }
            dst -= 1;
            let ins = disabled_mk;
            ins.node = idx as u32;
            d.marks.buf[dst] = ins;
        }
    }
    fn deinit(*_) { _.~init(); }
    ~init() {
        _.live.~init(); _.shortcuts.~init(); _.flags.~init(); _.mark.~init(); _.live_at.~init();
        _.cold_ix.~init(); _.cold.~init(); _.cold_targets.~init(); _.cold_editors.~init(); _.ids.~init();
        _.index.~init();
    }
}

// ============================================================================
// Live Grip Validators & Explicit Authority Commands (`AuthorityChange`)
// ============================================================================

/// Checks owner, window, epoch, Press action, enablement, and live draggable membership.
pub fn dragGripLive(a: &AuthorityRegistry, m: &Membership, dg: DragGrip): bool {
    const r = a.right(dg.owner.key) ?? return false;
    return r.enabled
        && r.target.owner.eql(dg.owner)
        && r.target.window == dg.window
        && r.target.epoch == dg.epoch
        && r.target.action == Action.Press.toU32()
        && m.isMemberDraggable(dg.owner);
}

/// Checks owner, window, epoch, Press/Field action, enablement, and live input mask membership.
pub fn inputOwnerWants(a: &AuthorityRegistry, m: &Membership, tgt: InputTarget, mask: InputMask): bool {
    const r = a.right(tgt.owner.key) ?? return false;
    return r.enabled
        && r.target.owner.eql(tgt.owner)
        && r.target.window == tgt.window
        && r.target.epoch == tgt.epoch
        && (r.target.action == Action.Press.toU32() || r.target.action == Action.Field.toU32())
        && m.memberWantsInput(tgt.owner, mask);
}

pub fn inputOwnerLive(a: &AuthorityRegistry, m: &Membership, tgt: InputTarget): bool {
    return inputOwnerWants(a, m, tgt, InputMask.all());
}

pub fn inputGripLive(a: &AuthorityRegistry, m: &Membership, ig: InputGrip): bool {
    return inputOwnerLive(a, m, InputTarget{ owner: ig.owner, window: ig.window, epoch: ig.epoch });
}

/// Payload for `AuthorityChange.Enable`.
pub struct EnableChange { id: Id = NO_KEY, enabled: bool = true, }

/// Explicit lifetime commands applied synchronously in the update turn before subsequent input.
pub enum AuthorityChange {
    Enable: EnableChange,
    Revoke: Id,
    Retire: Id,
    static fn enable(id: Id, enabled: bool): AuthorityChange {
        return AuthorityChange{ .Enable = EnableChange{ id: id, enabled: enabled } };
    }
    static fn revoke(id: Id): AuthorityChange { return AuthorityChange{ .Revoke = id }; }
    static fn retire(id: Id): AuthorityChange { return AuthorityChange{ .Retire = id }; }
}

/// Applies `change` to the exact current incarnation in `window`. A command's disable survives
/// later declarations until explicitly lifted, and enable cannot override a declared disabled mark.
pub fn applyAuthorityChange(
    a: *AuthorityRegistry, m: *Membership,
    window: u64, change: AuthorityChange,
): bool {
    let id = NO_KEY;
    switch (change) {
        .Enable e => { id = e.id; },
        .Retire rid => { id = rid; },
        .Revoke vid => { id = vid; },
    }
    const right = a.right(id.bits) ?? return false;
    if (right.target.window != window) return false;
    const owner = right.target.owner;
    switch (change) {
        .Enable e => {
            let allowed = e.enabled;
            if (m.ids.len > 0) {
                if (i := m.index.find(m.ids.asSlice(), id)) {
                    const at = m.live_at.buf[i];
                    if (at != NO_SLOT && m.live.buf[at as usize].owner.eql(owner)) {
                        m.live.buf[at as usize].blocked = !e.enabled;
                        if (m.live.buf[at as usize].disabled) allowed = false;
                    }
                }
            }
            return a.setEnabled(owner, allowed);
        },
        .Retire _ => return a.retire(owner),
        .Revoke _ => return a.revoke(owner),
    }
}
