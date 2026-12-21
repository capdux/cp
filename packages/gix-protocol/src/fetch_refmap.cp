// Fetch types: Shallow, Tags, RefMap, Mapping, Source, SpecIndex, and negotiation state/rounds.
// Ported from `crates.io/gix-protocol@0.69.0`
// (`src/fetch/types.rs`, `src/fetch/refmap/mod.rs`, `src/fetch/refmap/init.rs`,
//  `src/fetch/negotiate.rs`, `src/fetch/function.rs`).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { ObjectId, Kind as HashKind } from "gix-hash";
import { Time as GitTime } from "gix-date";
import { Capabilities } from "gix-transport";
import { ProtocolError } from "./error.cp";
import { Ref, RefKind } from "./handshake.cp";
import { Response, AcknowledgementKind } from "./fetch_response.cp";

/// Discriminant for `Shallow` boundary handling during fetch.
pub enum ShallowKind {
    /// Do not change the shallow boundary.
    NoChange,
    /// Fetch up to `depth` commits from remote tips (`--depth`).
    DepthAtRemote,
    /// Deepen existing shallow boundary by `depth` commits (`--deepen`).
    Deepen,
    /// Set shallow boundary at `cutoff` timestamp (`--shallow-since`).
    Since,
    /// Exclude commits reachable from `remote_refs` (`--shallow-exclude`).
    Exclude,
}

/// Describe how shallow clones are handled when fetching (`gix_protocol::fetch::Shallow`).
pub struct Shallow {
    pub kind: ShallowKind = ShallowKind.NoChange;
    pub depth: u32 = 0;
    pub cutoff: GitTime? = null;
    pub exclude_refs: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;

    /// Construct `Shallow.NoChange`.
    pub static fn noChange(): Shallow {
        return Shallow { kind: ShallowKind.NoChange };
    }

    /// Construct `Shallow.DepthAtRemote(depth)` (requires `depth >= 1`).
    pub static fn depthAtRemote(depth: u32): Shallow? {
        if (depth == 0) return null;
        return Shallow { kind: ShallowKind.DepthAtRemote, depth: depth };
    }

    /// Construct `Shallow.Deepen(depth)`.
    pub static fn deepen(depth: u32): Shallow {
        return Shallow { kind: ShallowKind.Deepen, depth: depth };
    }

    /// Construct `Shallow.Since(cutoff)`.
    pub static fn since(cutoff: GitTime): Shallow {
        return Shallow { kind: ShallowKind.Since, cutoff: cutoff };
    }

    /// Construct `Shallow.Exclude` with optional `since_cutoff`.
    pub static fn exclude(since_cutoff: GitTime?): Shallow {
        return Shallow { kind: ShallowKind.Exclude, cutoff: since_cutoff };
    }

    /// Produce a `Shallow` that removes the shallow boundary (`DepthAtRemote(i32::MAX)`).
    pub static fn undo(): Shallow {
        return Shallow { kind: ShallowKind.DepthAtRemote, depth: 2147483647 };
    }

    /// Append an excluded ref name for `Shallow.Exclude`.
    pub fn addExcludeRef(*_, alloc: std.mem.Allocator, ref_name: []const u8): bool {
        const copy = unsafe { alloc.dupe(u8, ref_name) } catch return false;
        _.exclude_refs.append(alloc, copy) catch {
            unsafe { alloc.free(copy); }
            return false;
        };
        return true;
    }

    /// Free owned excluded ref strings.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (r of _.exclude_refs.items) unsafe { alloc.free(r); }
        _.exclude_refs.deinit(alloc);
    }
}

/// Describe how to handle tags when fetching (`gix_protocol::fetch::Tags`).
pub enum Tags {
    /// Fetch all tags from the remote.
    All,
    /// Fetch only tags pointing to fetched objects (default).
    Included,
    /// Do not fetch any tags.
    None,

    /// Return the default tag policy (`Tags.Included`).
    pub static fn defaultPolicy(): Tags {
        return Tags.Included;
    }

    /// Return the default fetch refspec string for tags (`"refs/tags/*:refs/tags/*"`), or `null` for `Tags.None`.
    pub fn toRefspecStr(): ([]const u8)? {
        return switch (_) {
            .All, .Included => "refs/tags/*:refs/tags/*",
            .None => null,
        };
    }
}

/// Discriminant for `Source` in a `RefMap` `Mapping`.
pub enum SourceKind {
    ObjectId,
    Ref,
}

/// Either a direct `ObjectId` or a matched remote `Ref` (`fetch::refmap::Source`).
pub struct Source {
    pub kind: SourceKind = SourceKind.ObjectId;
    pub object_id: ObjectId = ObjectId {},
    pub ref_item: Ref = Ref {},

    /// Construct `Source.ObjectId(id)`.
    pub static fn fromObjectId(id: ObjectId): Source {
        return Source { kind: SourceKind.ObjectId, object_id: id };
    }

    /// Construct `Source.Ref(r)`.
    pub static fn fromRef(r: Ref): Source {
        return Source { kind: SourceKind.Ref, ref_item: r };
    }

    /// Return the direct object ID or the ref's target ID, or `null` if unborn.
    pub fn asId(): ObjectId? {
        return switch (_.kind) {
            .ObjectId => _.object_id,
            .Ref => _.ref_item.targetId(),
        };
    }

    /// Return the symbolic target name if this is a symbolic or unborn ref, else `null`.
    pub fn asTarget(): ([]const u8)? {
        return switch (_.kind) {
            .ObjectId => null,
            .Ref => _.ref_item.symbolicTarget(),
        };
    }

    /// Return the peeled object ID (or direct ID if not a tag), or `null` if unborn.
    pub fn peeledId(): ObjectId? {
        return switch (_.kind) {
            .ObjectId => _.object_id,
            .Ref => _.ref_item.peeledId(),
        };
    }

    /// Return the full reference name if this source is a `Ref`, else `null`.
    pub fn asName(): ([]const u8)? {
        return switch (_.kind) {
            .ObjectId => null,
            .Ref => _.ref_item.full_ref_name,
        };
    }

    /// Free owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == .Ref) {
            _.ref_item.deinit(alloc);
        }
    }
}

/// Discriminant for `SpecIndex`.
pub enum SpecIndexKind {
    ExplicitInRemote,
    Implicit,
}

/// Index into either `RefMap.refspecs` (`ExplicitInRemote`) or `RefMap.extra_refspecs` (`Implicit`).
pub struct SpecIndex {
    pub kind: SpecIndexKind = SpecIndexKind.ExplicitInRemote;
    pub index: usize = 0;

    /// Construct `SpecIndex.ExplicitInRemote(idx)`.
    pub static fn explicit(idx: usize): SpecIndex {
        return SpecIndex { kind: SpecIndexKind.ExplicitInRemote, index: idx };
    }

    /// Construct `SpecIndex.Implicit(idx)`.
    pub static fn implicit(idx: usize): SpecIndex {
        return SpecIndex { kind: SpecIndexKind.Implicit, index: idx };
    }

    /// Return `index` if `Implicit`, else `null`.
    pub fn implicitIndex(): usize? {
        if (_.kind == .Implicit) return _.index;
        return null;
    }

    /// Check equality with another `SpecIndex`.
    pub fn eql(other: SpecIndex): bool {
        return _.kind == other.kind && _.index == other.index;
    }
}

/// A mapping between a remote reference/object and its optional local tracking destination.
pub struct Mapping {
    pub remote: Source = Source {},
    pub local: ([]u8)? = null;
    pub spec_index: SpecIndex = SpecIndex {};

    /// Construct a `Mapping` with optional cloned `local` tracking ref name.
    pub static fn init(
        alloc: std.mem.Allocator,
        remote: Source,
        local: ([]const u8)?,
        spec_index: SpecIndex,
    ): Mapping? {
        let local_copy: ([]u8)? = null;
        if (l := local) {
            local_copy = unsafe { alloc.dupe(u8, l) } catch return null;
        }
        return Mapping {
            remote: remote,
            local: local_copy,
            spec_index: spec_index,
        };
    }

    /// Free owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.remote.deinit(alloc);
        if (l := _.local) {
            unsafe { alloc.free(l); }
            _.local = null;
        }
    }
}

/// Result of extracting the server's `object-format` capability as a `gix-hash` `Kind`.
pub struct ObjectHashResult {
    pub ok: bool = false;
    pub kind: HashKind = HashKind.Sha1;
    pub err: ProtocolError = ProtocolError {};
}

/// Extract the `gix_hash::Kind` advertised by `capabilities`'s `object-format` entry,
/// defaulting to `Kind.Sha1` when absent.
/// Mirrors `fetch::refmap::init::extract_object_hash`.
pub fn extractObjectHash(capabilities: Capabilities): ObjectHashResult {
    const format_str: []const u8 = if (cap := capabilities.capability("object-format"))
        (cap.value() ?? "sha1")
    else
        "sha1";

    if (kind := HashKind.fromStr(format_str)) {
        return ObjectHashResult { ok: true, kind: kind, err: ProtocolError.ok() };
    }
    return ObjectHashResult {
        ok: false,
        kind: HashKind.Sha1,
        err: ProtocolError.unsupported("The object format used by the remote is unsupported", format_str),
    };
}

/// Return `true` if a refspec string contains glob/pattern metacharacters (`*`, `?`, `[`, `]`, `\`).
fn hasGlobChars(s: []const u8): bool {
    for (b of s) {
        if (b == '*' || b == '?' || b == '[' || b == ']' || b == '\\') return true;
    }
    return false;
}

/// Return `true` if any explicit fetch refspec requires an actual remote ref match
/// (non-negative, non-glob, non-hex-oid source).
pub fn explicitFetchRefspecsRequireMatch(refspecs: []const []const u8): bool {
    for (raw of refspecs) {
        if (raw.len == 0 || raw[0] == '^') continue;
        let spec = if (raw[0] == '+') raw[1..] else raw;
        if (colon := std.mem.indexOfScalar(u8, spec, ':')) {
            spec = spec[0..colon];
        }
        if (spec.len == 0) continue;
        if (hasGlobChars(spec)) continue;
        if (ObjectId.fromHex(spec).ok) continue;
        return true;
    }
    return false;
}

/// Mapping between fetch refspecs, remote references, and their local tracking counterparts (`fetch::RefMap`).
pub struct RefMap {
    pub mappings: std.ArrayListUnmanaged(Mapping) = std.ArrayListUnmanaged(Mapping).empty;
    pub refspecs: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;
    pub extra_refspecs: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;
    pub remote_refs: std.ArrayListUnmanaged(Ref) = std.ArrayListUnmanaged(Ref).empty;
    pub object_hash: HashKind = HashKind.Sha1;

    /// Construct an empty `RefMap`.
    pub static fn init(object_hash: HashKind): RefMap {
        return RefMap { object_hash: object_hash };
    }

    /// Return `true` if explicit refspecs failed to match the remote refs in a way that
    /// should be reported as "no mapping".
    /// Mirrors `RefMap::is_missing_required_mapping`.
    pub fn isMissingRequiredMapping(alloc: std.mem.Allocator): bool {
        let has_explicit_mapping = false;
        for (m of _.mappings.items) {
            if (m.spec_index.kind == .ExplicitInRemote) {
                has_explicit_mapping = true;
                break;
            }
        }

        if (_.mappings.items.len == 0 && _.remote_refs.items.len > 0) return true;
        if (!has_explicit_mapping) {
            let slices = ManagedVec<[]const u8>.init(alloc);
            for (r of _.refspecs.items) {
                slices.push(r) catch return false;
            }
            return explicitFetchRefspecsRequireMatch(slices.items);
        }
        return false;
    }

    /// Free all owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (m of _.mappings.items) {
            let mut_m = m;
            mut_m.deinit(alloc);
        }
        _.mappings.deinit(alloc);
        for (s of _.refspecs.items) unsafe { alloc.free(s); }
        _.refspecs.deinit(alloc);
        for (s of _.extra_refspecs.items) unsafe { alloc.free(s); }
        _.extra_refspecs.deinit(alloc);
        for (r of _.remote_refs.items) {
            let mut_r = r;
            mut_r.deinit(alloc);
        }
        _.remote_refs.deinit(alloc);
    }
}

/// Determines what to do after marking complete/common commits (`fetch::negotiate::Action`).
pub enum NegotiateActionKind {
    /// No remote refs changed; nothing to do.
    NoChange,
    /// All target objects exist locally; skip pack negotiation and update refs directly.
    SkipToRefUpdate,
    /// Pack negotiation is required.
    MustNegotiate,
}

/// Outcome of `mark_complete_and_common_ref` (`fetch::negotiate::Action`).
pub struct NegotiateAction {
    pub kind: NegotiateActionKind = NegotiateActionKind.NoChange;
    pub remote_ref_target_known: std.ArrayListUnmanaged(bool) = std.ArrayListUnmanaged(bool).empty;

    /// Construct `NoChange`.
    pub static fn noChange(): NegotiateAction {
        return NegotiateAction { kind: NegotiateActionKind.NoChange };
    }

    /// Construct `SkipToRefUpdate`.
    pub static fn skipToRefUpdate(): NegotiateAction {
        return NegotiateAction { kind: NegotiateActionKind.SkipToRefUpdate };
    }

    /// Construct `MustNegotiate` with `target_known` flags.
    pub static fn mustNegotiate(target_known: std.ArrayListUnmanaged(bool)): NegotiateAction {
        return NegotiateAction {
            kind: NegotiateActionKind.MustNegotiate,
            remote_ref_target_known: target_known,
        };
    }

    /// Free owned flags list.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.remote_ref_target_known.deinit(alloc);
    }
}

/// Metrics recorded for each round of fetch negotiation (`fetch::negotiate::Round`).
pub struct NegotiateRound {
    /// Number of `have` lines actually sent in this round.
    pub haves_sent: usize = 0;
    /// Cumulative `have` lines sent without seeing any common acknowledgement.
    pub in_vain: usize = 0;
    /// Target number of `have` lines for this round.
    pub haves_to_send: usize = 0;
    /// Whether the previous server response acknowledged at least one common commit.
    pub previous_response_had_at_least_one_in_common: bool = false;
}

/// State persisted across negotiation rounds (`fetch::negotiate::one_round::State`).
pub struct OneRoundState {
    pub haves_to_send: usize = 0;
    pub in_vain: usize = 0;
    pub seen_common: bool = false;
    pub rounds_completed: usize = 0;

    /// Initialize round state.
    pub static fn init(): OneRoundState {
        return OneRoundState {};
    }

    /// Compute the next batch size of `have` lines to send (`next_flush` algorithm in Git):
    /// starts at 16 (stateless) or 32 (stateful) and doubles up to `max_haves` (256 in stateless).
    pub fn nextHavesToSend(*_, is_stateless: bool): usize {
        const min_haves: usize = if (is_stateless) 16 else 32;
        if (_.haves_to_send == 0) {
            _.haves_to_send = min_haves;
        } else if (is_stateless) {
            const doubled = _.haves_to_send * 2;
            _.haves_to_send = if (doubled > 256) 256 else doubled;
        } else {
            _.haves_to_send = 32;
        }
        return _.haves_to_send;
    }

    /// Update state after a negotiation round given `haves_sent` and optional `previous_response`.
    /// Returns the `NegotiateRound` summary and whether negotiation should conclude (`is_done`).
    pub fn recordRound(
        *_,
        haves_sent: usize,
        previous_response: (*const Response)?,
    ): struct { round: NegotiateRound, is_done: bool } {
        let had_common = false;
        let saw_ready = false;
        if (resp := previous_response) {
            for (ack of resp.acknowledgements()) {
                if (ack.kind == .Common) had_common = true;
                if (ack.kind == .Ready) saw_ready = true;
            }
        }

        if (had_common) {
            _.seen_common = true;
            _.in_vain = 0;
        } else {
            _.in_vain += haves_sent;
        }

        _.rounds_completed += 1;
        const ran_out = haves_sent < _.haves_to_send;
        const too_many_in_vain = _.seen_common && _.in_vain >= 256;
        const is_done = saw_ready || ran_out || too_many_in_vain;

        return .{
            .round = NegotiateRound {
                haves_sent: haves_sent,
                in_vain: _.in_vain,
                haves_to_send: _.haves_to_send,
                previous_response_had_at_least_one_in_common: had_common,
            },
            .is_done = is_done,
        };
    }
}

/// Options controlling `fetch()` (`gix_protocol::fetch::Options`).
pub struct FetchOptions {
    pub shallow_file: []const u8 = "";
    pub shallow: Shallow = Shallow.noChange();
    pub tags: Tags = Tags.Included;
    pub reject_shallow_remote: bool = false;

    /// Construct default `FetchOptions`.
    pub static fn defaultOptions(): FetchOptions {
        return FetchOptions {};
    }
}

/// Negotiation summary returned inside `FetchOutcome`.
pub struct NegotiateOutcome {
    pub action: NegotiateActionKind = NegotiateActionKind.NoChange;
    pub rounds: std.ArrayListUnmanaged(NegotiateRound) = std.ArrayListUnmanaged(NegotiateRound).empty;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.rounds.deinit(alloc);
    }
}

/// Final outcome of a `fetch()` operation (`gix_protocol::fetch::Outcome`).
pub struct FetchOutcome {
    pub last_response: Response = Response.init();
    pub negotiate: NegotiateOutcome = NegotiateOutcome {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.last_response.deinit(alloc);
        _.negotiate.deinit(alloc);
    }
}
