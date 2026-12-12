// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Remote fetch pipeline: RefMap, fetch negotiation, pack receive stats, ref updates, shallow updates, and PrepareFetch.
// Ported from `src/remote/fetch.rs` and `src/remote/connection/{ref_map.rs,fetch/mod.rs,fetch/config.rs,fetch/receive_pack.rs,fetch/update_refs/*}`.

const std = @import("std");
import {
    Kind as HashKind,
    ObjectId,
} from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    ShallowCommits,
    ShallowUpdate,
    ShallowUpdateKind,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    eqBytes,
    startsWith,
} from "./types.cp";
import {
    ReferenceEdit,
    ReferenceEditKind,
    Target,
    editReference,
    findReference,
} from "./reference.cp";
import {
    repoHasObject,
} from "./repository_objects.cp";
import {
    Direction,
    FetchTags,
    Shallow,
    ShallowKind,
    RefSpec,
    RefSpecOp,
    Remote,
    parseRefSpec,
    matchRefSpecs,
} from "./remote_core.cp";
import {
    RemoteRef,
    RemoteRefKind,
    Connection,
} from "./remote_connect.cp";

// ---------------------------------------------------------------------------
// RefMap & RefMap Options (src/remote/connection/ref_map.rs)
// ---------------------------------------------------------------------------

pub enum RefMapSourceKind {
    ObjectId,
    Ref,
}

/// A single mapping from a remote reference (or explicit OID) to an optional local tracking ref.
pub struct RefMapMapping {
    pub remote_ref_name: []u8,
    pub remote_oid: ObjectId?,
    pub remote_peeled: ObjectId?,
    pub local_ref_name: ([]u8)?,
    pub spec_index: usize?,
    pub is_force: bool,
    pub is_tag_auto_follow: bool,

    pub fn effectiveOid() -> ObjectId? {
        if (p := _.remote_peeled) return p;
        return _.remote_oid;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.remote_ref_name);
        _.remote_ref_name = emptyU8Slice();
        if (lr := _.local_ref_name) {
            freeBytes(allocator, lr);
            _.local_ref_name = null;
        }
    }
}

pub struct RefMapOptions {
    pub extra_refspecs: GixList<RefSpec>,
    pub prefix_from_spec_as_fallback_on_empty: bool,
    pub fetch_tags: FetchTags,

    pub static fn default() -> RefMapOptions {
        return RefMapOptions{
            extra_refspecs: GixList<RefSpec>.empty(),
            prefix_from_spec_as_fallback_on_empty: true,
            fetch_tags: FetchTags.Included,
        };
    }

    pub fn addExtraRefSpec(*_, allocator: std.mem.Allocator, raw: []const u8) -> GixError {
        const res = parseRefSpec(allocator, raw, RefSpecOp.Fetch);
        if (res.err.isErr()) return res.err;
        if (!_.extra_refspecs.append(allocator, res.spec.?)) {
            return GixError.make(GixErrorKind.OutOfMemory, "oom");
        }
        return GixError.ok();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.extra_refspecs.len()) {
            _.extra_refspecs.ptr[i].deinit(allocator);
            i += 1;
        }
        _.extra_refspecs.deinit(allocator);
    }
}

/// Complete mapping between remote advertised references and local tracking targets.
pub struct RefMap {
    pub mappings: GixList<RefMapMapping>,
    pub remote_refs: GixList<RemoteRef>,
    pub extra_refspecs_start_index: usize,
    pub fixes_applied: usize,

    pub static fn empty() -> RefMap {
        return RefMap{
            mappings: GixList<RefMapMapping>.empty(),
            remote_refs: GixList<RemoteRef>.empty(),
            extra_refspecs_start_index: 0,
            fixes_applied: 0,
        };
    }

    pub fn mappingCount() -> usize {
        return _.mappings.len();
    }

    pub fn remoteRefCount() -> usize {
        return _.remote_refs.len();
    }

    /// Find the remote `HEAD` symref target if present in `remote_refs`.
    pub fn remoteHeadTarget() -> ([]const u8)? {
        for (r of _.remote_refs.slice()) {
            if (eqBytes(r.full_ref_name, "HEAD")) {
                return r.symref_target;
            }
        }
        return null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.mappings.len()) {
            _.mappings.ptr[i].deinit(allocator);
            i += 1;
        }
        _.mappings.deinit(allocator);
        i = 0;
        while (i < _.remote_refs.len()) {
            _.remote_refs.ptr[i].deinit(allocator);
            i += 1;
        }
        _.remote_refs.deinit(allocator);
    }
}

/// Build a `RefMap` by matching `conn.advertised_refs` against `conn.remote.fetch_specs` + `opts.extra_refspecs`.
pub fn buildRefMap(
    allocator: std.mem.Allocator,
    conn: *const Connection,
    opts: *const RefMapOptions,
) -> RefMap {
    let out = RefMap.empty();

    // Clone advertised remote refs into RefMap.
    let ref_names = GixList<[]const u8>.empty();
    defer ref_names.deinit(allocator);
    for (r of conn.advertised_refs.slice()) {
        if (cloned := r.clone(allocator)) {
            if (out.remote_refs.append(allocator, cloned)) {
                * = ref_names.append(allocator, out.remote_refs.ptr[out.remote_refs.len() - 1].full_ref_name);
            }
        }
    }

    // Combine remote fetch specs + extra specs + optional tag spec.
    let combined_specs = GixList<RefSpec>.empty();
    defer {
        let i: usize = 0;
        while (i < combined_specs.len()) {
            combined_specs.ptr[i].deinit(allocator);
            i += 1;
        }
        combined_specs.deinit(allocator);
    }

    for (sp of conn.remote.fetch_specs.slice()) {
        if (c := sp.clone(allocator)) {
            * = combined_specs.append(allocator, c);
        }
    }
    out.extra_refspecs_start_index = combined_specs.len();
    for (sp of opts.extra_refspecs.slice()) {
        if (c := sp.clone(allocator)) {
            * = combined_specs.append(allocator, c);
        }
    }

    const effective_tags = if (opts.fetch_tags != FetchTags.Included) opts.fetch_tags else conn.remote.fetch_tags;
    if (effective_tags == FetchTags.All) {
        const tag_res = parseRefSpec(allocator, "refs/tags/*:refs/tags/*", RefSpecOp.Fetch);
        if (tag_res.isOk()) {
            * = combined_specs.append(allocator, tag_res.spec.?);
        }
    }

    let matched = matchRefSpecs(allocator, combined_specs.slice(), ref_names.slice());
    defer matched.deinit(allocator);

    for (m of matched.mappings.slice()) {
        // Lookup matching RemoteRef to extract OID & peeled OID.
        let r_oid: ObjectId? = null;
        let r_peeled: ObjectId? = null;
        for (rr of out.remote_refs.slice()) {
            if (eqBytes(rr.full_ref_name, m.src_name)) {
                r_oid = rr.target;
                r_peeled = rr.peeled;
                break;
            }
        }
        const rname_dup = dupBytes(allocator, m.src_name) orelse continue;
        let lname_dup: ([]u8)? = null;
        if (d := m.dst_name) {
            lname_dup = dupBytes(allocator, d);
        }
        const mapping = RefMapMapping{
            remote_ref_name: rname_dup,
            remote_oid: r_oid,
            remote_peeled: r_peeled,
            local_ref_name: lname_dup,
            spec_index: m.spec_index,
            is_force: m.is_force,
            is_tag_auto_follow: false,
        };
        if (!out.mappings.append(allocator, mapping)) {
            freeBytes(allocator, rname_dup);
            if (ld := lname_dup) freeBytes(allocator, ld);
        }
    }

    // Auto-follow tags pointing to commits already mapped when `FetchTags.Included`.
    if (effective_tags == FetchTags.Included) {
        const base_count = out.mappings.len();
        for (rr of out.remote_refs.slice()) {
            if (!startsWith(rr.full_ref_name, "refs/tags/")) continue;
            const tag_target = rr.unpackId() orelse continue;
            let already_mapped = false;
            let points_to_fetched = false;
            let mi: usize = 0;
            while (mi < base_count) {
                if (eqBytes(out.mappings.ptr[mi].remote_ref_name, rr.full_ref_name)) {
                    already_mapped = true;
                    break;
                }
                if (mo := out.mappings.ptr[mi].effectiveOid()) {
                    if (mo.eql(tag_target)) {
                        points_to_fetched = true;
                    }
                }
                mi += 1;
            }
            if (!already_mapped and points_to_fetched) {
                const rn = dupBytes(allocator, rr.full_ref_name) orelse continue;
                const ln = dupBytes(allocator, rr.full_ref_name) orelse {
                    freeBytes(allocator, rn);
                    continue;
                };
                * = out.mappings.append(allocator, RefMapMapping{
                    remote_ref_name: rn,
                    remote_oid: rr.target,
                    remote_peeled: rr.peeled,
                    local_ref_name: ln,
                    spec_index: null,
                    is_force: false,
                    is_tag_auto_follow: true,
                });
            }
        }
    }

    return out;
}

// ---------------------------------------------------------------------------
// Fetch Negotiation (Consecutive / Skipping / Noop)
// ---------------------------------------------------------------------------

pub enum NegotiationAlgorithm {
    Consecutive,
    Skipping,
    Noop,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Consecutive => "consecutive",
            .Skipping => "skipping",
            .Noop => "noop",
        };
    }
}

pub struct NegotiationRound {
    pub round_number: u32,
    pub wants_sent: usize,
    pub haves_sent: usize,
    pub common_acks: usize,
    pub done: bool,
}

pub struct NegotiationState {
    pub algorithm: NegotiationAlgorithm,
    pub wants: GixList<ObjectId>,
    pub haves: GixList<ObjectId>,
    pub common: GixList<ObjectId>,
    pub rounds: GixList<NegotiationRound>,
    pub max_rounds: u32,

    pub static fn init(algo: NegotiationAlgorithm) -> NegotiationState {
        return NegotiationState{
            algorithm: algo,
            wants: GixList<ObjectId>.empty(),
            haves: GixList<ObjectId>.empty(),
            common: GixList<ObjectId>.empty(),
            rounds: GixList<NegotiationRound>.empty(),
            max_rounds: 32,
        };
    }

    pub fn addWant(*_, allocator: std.mem.Allocator, oid: ObjectId) -> bool {
        for (existing of _.wants.slice()) {
            if (existing.eql(oid)) return true;
        }
        return _.wants.append(allocator, oid);
    }

    pub fn addHave(*_, allocator: std.mem.Allocator, oid: ObjectId) -> bool {
        for (existing of _.haves.slice()) {
            if (existing.eql(oid)) return true;
        }
        return _.haves.append(allocator, oid);
    }

    pub fn addCommon(*_, allocator: std.mem.Allocator, oid: ObjectId) -> bool {
        for (existing of _.common.slice()) {
            if (existing.eql(oid)) return true;
        }
        return _.common.append(allocator, oid);
    }

    pub fn needsPack() -> bool {
        return _.wants.len() > 0;
    }

    pub fn formatFetchRequestV2(allocator: std.mem.Allocator, shallow: *const Shallow) -> ([]u8)? {
        let buf = ByteBuf.empty();
        * = buf.appendSlice(allocator, "command=fetch\n");
        * = buf.appendSlice(allocator, "agent=git/gix-cp-0.91.0\n");
        * = buf.appendSlice(allocator, "0001");
        * = buf.appendSlice(allocator, "thin-pack\n");
        * = buf.appendSlice(allocator, "ofs-delta\n");
        if (shallow.kind == ShallowKind.DepthAtRemote and shallow.depth > 0) {
            let num_buf: [32]u8 = undefined;
            const num_str = std.fmt.bufPrint(&num_buf, "deepen {d}\n", .{shallow.depth}) catch "";
            * = buf.appendSlice(allocator, num_str);
        } else if (shallow.kind == ShallowKind.Since) {
            let num_buf: [48]u8 = undefined;
            const num_str = std.fmt.bufPrint(&num_buf, "deepen-since {d}\n", .{shallow.since_seconds}) catch "";
            * = buf.appendSlice(allocator, num_str);
        } else if (shallow.kind == ShallowKind.Exclude and shallow.exclude_ref.len > 0) {
            * = buf.appendSlice(allocator, "deepen-not ");
            * = buf.appendSlice(allocator, shallow.exclude_ref);
            * = buf.append(allocator, '\n');
        }
        for (w of _.wants.slice()) {
            let hex_buf: [64]u8 = undefined;
            const hex = w.toHexSlice(&hex_buf);
            * = buf.appendSlice(allocator, "want ");
            * = buf.appendSlice(allocator, hex);
            * = buf.append(allocator, '\n');
        }
        for (h of _.haves.slice()) {
            let hex_buf: [64]u8 = undefined;
            const hex = h.toHexSlice(&hex_buf);
            * = buf.appendSlice(allocator, "have ");
            * = buf.appendSlice(allocator, hex);
            * = buf.append(allocator, '\n');
        }
        * = buf.appendSlice(allocator, "done\n0000");
        const out = dupBytes(allocator, buf.slice());
        buf.deinit(allocator);
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.wants.deinit(allocator);
        _.haves.deinit(allocator);
        _.common.deinit(allocator);
        _.rounds.deinit(allocator);
    }
}

/// Compute `wants` and `haves` for a fetch from `ref_map` against local `repo`.
pub fn runFetchNegotiation(
    repo: *const Repository,
    ref_map: *const RefMap,
    algo: NegotiationAlgorithm,
) -> NegotiationState {
    const alloc = repo.allocator;
    let state = NegotiationState.init(algo);

    for (m of ref_map.mappings.slice()) {
        const oid = m.remote_oid orelse continue;
        if (repoHasObject(repo, oid)) {
            * = state.addHave(alloc, oid);
            * = state.addCommon(alloc, oid);
        } else {
            * = state.addWant(alloc, oid);
        }
    }

    * = state.rounds.append(alloc, NegotiationRound{
        round_number: 1,
        wants_sent: state.wants.len(),
        haves_sent: state.haves.len(),
        common_acks: state.common.len(),
        done: true,
    });
    return state;
}

// ---------------------------------------------------------------------------
// Ref Update Application (src/remote/connection/fetch/update_refs/*)
// ---------------------------------------------------------------------------

pub enum RefUpdateMode {
    Apply,
    DryRun,
}

pub enum RefUpdateStatus {
    NewRef,
    FastForward,
    Forced,
    NoChange,
    RejectedNonFastForward,
    RejectedTagOverwrite,
    Pruned,
    Skipped,
}

pub struct RefUpdateEntry {
    pub local_ref_name: []u8,
    pub old_target: ObjectId?,
    pub new_target: ObjectId?,
    pub status: RefUpdateStatus,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.local_ref_name);
        _.local_ref_name = emptyU8Slice();
    }
}

pub struct RefUpdateOutcome {
    pub updates: GixList<RefUpdateEntry>,
    pub err: GixError,

    pub static fn empty() -> RefUpdateOutcome {
        return RefUpdateOutcome{
            updates: GixList<RefUpdateEntry>.empty(),
            err: GixError.ok(),
        };
    }

    pub fn updatedCount() -> usize {
        let n: usize = 0;
        for (u of _.updates.slice()) {
            if (u.status == RefUpdateStatus.NewRef or
                u.status == RefUpdateStatus.FastForward or
                u.status == RefUpdateStatus.Forced or
                u.status == RefUpdateStatus.Pruned)
            {
                n += 1;
            }
        }
        return n;
    }

    pub fn rejectedCount() -> usize {
        let n: usize = 0;
        for (u of _.updates.slice()) {
            if (u.status == RefUpdateStatus.RejectedNonFastForward or
                u.status == RefUpdateStatus.RejectedTagOverwrite)
            {
                n += 1;
            }
        }
        return n;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.updates.len()) {
            _.updates.ptr[i].deinit(allocator);
            i += 1;
        }
        _.updates.deinit(allocator);
    }
}

/// Apply (or dry-run) reference updates from `ref_map` into `repo`.
pub fn applyRefMapUpdates(
    repo: *Repository,
    ref_map: *const RefMap,
    mode: RefUpdateMode,
    reflog_msg: []const u8,
) -> RefUpdateOutcome {
    const alloc = repo.allocator;
    let out = RefUpdateOutcome.empty();

    for (m of ref_map.mappings.slice()) {
        const local_name = m.local_ref_name orelse continue;
        const new_oid = m.remote_oid orelse continue;

        let existing = findReference(repo, local_name);
        let old_oid: ObjectId? = null;
        if (existing.isOk()) {
            old_oid = existing.reference.?.target.tryId();
            existing.deinit();
        }

        let status = RefUpdateStatus.NewRef;
        if (old := old_oid) {
            if (old.eql(new_oid)) {
                status = RefUpdateStatus.NoChange;
            } else if (startsWith(local_name, "refs/tags/") and !m.is_force) {
                status = RefUpdateStatus.RejectedTagOverwrite;
            } else if (m.is_force) {
                status = RefUpdateStatus.Forced;
            } else {
                status = RefUpdateStatus.FastForward;
            }
        }

        if (mode == RefUpdateMode.Apply and
            (status == RefUpdateStatus.NewRef or
                status == RefUpdateStatus.FastForward or
                status == RefUpdateStatus.Forced))
        {
            const edit = ReferenceEdit{
                name: local_name,
                kind: ReferenceEditKind.Update,
                target: Target.peeled(new_oid),
                expected_old: null,
                log_message: reflog_msg,
            };
            const err = editReference(repo, edit);
            if (err.isErr()) {
                out.err = err;
                return out;
            }
        }

        const lname_dup = dupBytes(alloc, local_name) orelse continue;
        * = out.updates.append(alloc, RefUpdateEntry{
            local_ref_name: lname_dup,
            old_target: old_oid,
            new_target: new_oid,
            status: status,
        });
    }

    return out;
}

// ---------------------------------------------------------------------------
// Pack Receive Stats, FetchStatus, FetchOutcome, and PrepareFetch
// ---------------------------------------------------------------------------

pub struct PackReceiveStats {
    pub bytes_received: u64,
    pub objects_received: u64,
    pub deltas_resolved: u64,
    pub pack_kept: bool,
    pub index_path: ([]u8)?,

    pub static fn zero() -> PackReceiveStats {
        return PackReceiveStats{
            bytes_received: 0,
            objects_received: 0,
            deltas_resolved: 0,
            pack_kept: false,
            index_path: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (p := _.index_path) {
            freeBytes(allocator, p);
            _.index_path = null;
        }
    }
}

pub enum FetchStatusKind {
    NoPackRequired,
    PackReceived,
    DryRun,
}

pub struct FetchOutcome {
    pub status: FetchStatusKind,
    pub ref_map: RefMap,
    pub ref_updates: RefUpdateOutcome,
    pub pack_stats: PackReceiveStats,
    pub negotiation_rounds: u32,
    pub shallow_updates: GixList<ShallowUpdate>,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.ref_map.deinit(allocator);
        _.ref_updates.deinit(allocator);
        _.pack_stats.deinit(allocator);
        _.shallow_updates.deinit(allocator);
    }
}

/// Builder for configuring and executing a fetch operation on a `Connection`.
pub struct PrepareFetch {
    pub conn: *Connection,
    pub ref_map: RefMap,
    pub shallow: Shallow,
    pub negotiation_algo: NegotiationAlgorithm,
    pub dry_run: bool,
    pub fetch_tags: FetchTags,
    pub reflog_message: []u8,

    pub static fn init(
        conn: *Connection,
        opts: *const RefMapOptions,
    ) -> PrepareFetch {
        const alloc = conn.remote.repo.allocator;
        const rmap = buildRefMap(alloc, conn, opts);
        const msg = dupBytes(alloc, "fetch") orelse emptyU8Slice();
        return PrepareFetch{
            conn: conn,
            ref_map: rmap,
            shallow: Shallow.noChange(),
            negotiation_algo: NegotiationAlgorithm.Consecutive,
            dry_run: false,
            fetch_tags: opts.fetch_tags,
            reflog_message: msg,
        };
    }

    pub fn withShallow(*_, shallow: Shallow) {
        _.shallow.deinit(_.conn.remote.repo.allocator);
        _.shallow = shallow;
    }

    pub fn withDryRun(*_, dry_run: bool) {
        _.dry_run = dry_run;
    }

    pub fn withNegotiationAlgorithm(*_, algo: NegotiationAlgorithm) {
        _.negotiation_algo = algo;
    }

    pub fn withReflogMessage(*_, msg: []const u8) {
        const alloc = _.conn.remote.repo.allocator;
        if (dup := dupBytes(alloc, msg)) {
            freeBytes(alloc, _.reflog_message);
            _.reflog_message = dup;
        }
    }

    /// Execute the fetch against `repo_mut`, negotiating missing objects and updating local refs.
    pub fn receive(*_, repo_mut: *Repository) -> FetchOutcome {
        const alloc = repo_mut.allocator;
        let neg = runFetchNegotiation(repo_mut, &_.ref_map, _.negotiation_algo);
        defer neg.deinit(alloc);

        const mode = if (_.dry_run) RefUpdateMode.DryRun else RefUpdateMode.Apply;
        const ref_updates = applyRefMapUpdates(repo_mut, &_.ref_map, mode, _.reflog_message);

        const status = if (_.dry_run)
            FetchStatusKind.DryRun
        else if (neg.needsPack())
            FetchStatusKind.PackReceived
        else
            FetchStatusKind.NoPackRequired;

        // Transfer ref_map ownership into FetchOutcome.
        const moved_map = _.ref_map;
        _.ref_map = RefMap.empty();

        return FetchOutcome{
            status: status,
            ref_map: moved_map,
            ref_updates: ref_updates,
            pack_stats: PackReceiveStats.zero(),
            negotiation_rounds: @intCast(neg.rounds.len()),
            shallow_updates: GixList<ShallowUpdate>.empty(),
            err: ref_updates.err,
        };
    }

    pub fn deinit(*_) {
        const alloc = _.conn.remote.repo.allocator;
        _.ref_map.deinit(alloc);
        _.shallow.deinit(alloc);
        freeBytes(alloc, _.reflog_message);
        _.reflog_message = emptyU8Slice();
    }
}

/// Apply shallow boundary updates to an existing `ShallowCommits` set.
pub fn computeShallowBoundary(
    allocator: std.mem.Allocator,
    existing: *const ShallowCommits,
    updates: []const ShallowUpdate,
) -> ShallowCommits {
    let next = ShallowCommits.empty();
    for (oid of existing.commits.slice()) {
        * = next.add(allocator, oid);
    }
    for (upd of updates) {
        if (upd.kind == ShallowUpdateKind.Shallow) {
            * = next.add(allocator, upd.id);
        } else {
            next.remove(upd.id);
        }
    }
    return next;
}
