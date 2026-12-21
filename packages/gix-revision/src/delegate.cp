// Delegate types and callback vtable for `gix-revision` revspec parsing.
// Ported from `gix-revision/src/spec/parse/delegate.rs`.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { ObjectId, Kind as HashKind, PREFIX_MIN_HEX_LEN, hexDecode } from "../../gix-hash/src/index.cp";
import { ObjectKind } from "../../gix-object/src/index.cp";
import { SpecKind, RevisionError } from "./spec.cp";

/// Timestamp + timezone offset in seconds (mirrors `gix_date::Time`).
pub struct GitTime {
    pub seconds: i64 = 0,
    pub offset: i32 = 0,

    pub static fn new(seconds: i64, offset: i32): GitTime {
        return GitTime { seconds: seconds, offset: offset };
    }

    pub fn eql(other: GitTime): bool { return _.seconds == other.seconds && _.offset == other.offset; }
}

/// Abbreviated object ID prefix parsed from hexadecimal characters.
pub struct HexPrefix {
    pub bytes: ObjectId = ObjectId {},
    pub hex_len: usize = 0,

    pub static fn fromHex(value: []const u8): HexPrefix? {
        if (value.len < PREFIX_MIN_HEX_LEN || value.len > 64) return null;
        const hash_kind = if (value.len <= 40) HashKind.Sha1 else HashKind.Sha256;
        let obj = ObjectId.nullId(hash_kind);
        let dst = obj.asMutSlice();
        const full_bytes = value.len / 2;
        if (full_bytes > 0) if (!hexDecode(value[0..(full_bytes * 2)], dst[0..full_bytes])) return null;
        if (value.len % 2 == 1) {
            let pair: [2]u8 = [value[value.len - 1], '0'];
            let single: [1]u8 = [0];
            if (!hexDecode(&pair, &single)) return null;
            dst[full_bytes] = single[0] & 0xf0;
        }
        return HexPrefix { bytes: obj, hex_len: value.len };
    }
}

pub struct DescribeAnchor {
    pub ref_name: []const u8,
    pub generation: usize,
}

pub enum PrefixHintTag { MustBeCommit, DescribeAnchor }

pub const PrefixHint = union(PrefixHintTag) {
    MustBeCommit: u8,
    DescribeAnchor: DescribeAnchor,

    pub static fn mustBeCommit(): PrefixHint { return PrefixHint { MustBeCommit: 0 }; }

    pub fn eql(other: PrefixHint): bool {
        return switch (_) {
            .MustBeCommit => switch (other) { .MustBeCommit => true, .DescribeAnchor => false },
            .DescribeAnchor => |a| switch (other) {
                .MustBeCommit => false,
                .DescribeAnchor => |b| a.generation == b.generation && std.mem.eql(u8, a.ref_name, b.ref_name),
            },
        };
    }
};

pub struct PrefixHintOwned {
    pub is_describe: bool = false,
    pub ref_name: []u8 = &.{},
    pub generation: usize = 0,

    pub static fn fromHint(alloc: std.mem.Allocator, hint: PrefixHint): !PrefixHintOwned {
        return switch (hint) {
            .MustBeCommit => PrefixHintOwned {},
            .DescribeAnchor => |a| PrefixHintOwned {
                is_describe: true,
                ref_name: try unsafe { alloc.dupe(u8, a.ref_name) },
                generation: a.generation,
            },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.is_describe && _.ref_name.len > 0) {
            unsafe { alloc.free(_.ref_name); }
            _.ref_name = &.{};
        }
    }

    pub fn toRef(): PrefixHint {
        if (_.is_describe) return PrefixHint { DescribeAnchor: DescribeAnchor { ref_name: _.ref_name, generation: _.generation } };
        return PrefixHint.mustBeCommit();
    }
}

pub enum ReflogLookupTag { Entry, Date }
pub const ReflogLookup = union(ReflogLookupTag) {
    Entry: usize,
    Date: GitTime,

    pub fn eql(other: ReflogLookup): bool {
        return switch (_) {
            .Entry => |a| switch (other) { .Entry => |b| a == b, .Date => false },
            .Date => |a| switch (other) { .Entry => false, .Date => |b| a.eql(b) },
        };
    }
};

pub enum TraversalTag { NthParent, NthAncestor }
pub const Traversal = union(TraversalTag) {
    NthParent: usize,
    NthAncestor: usize,

    pub fn eql(other: Traversal): bool {
        return switch (_) {
            .NthParent => |a| switch (other) { .NthParent => |b| a == b, .NthAncestor => false },
            .NthAncestor => |a| switch (other) { .NthParent => false, .NthAncestor => |b| a == b },
        };
    }
};

pub enum PeelToTag { ObjectKind, ValidObject, RecursiveTagObject, Path }
pub const PeelTo = union(PeelToTag) {
    ObjectKind: ObjectKind,
    ValidObject: u8,
    RecursiveTagObject: u8,
    Path: []const u8,

    pub static fn validObject(): PeelTo { return PeelTo { ValidObject: 0 }; }
    pub static fn recursiveTagObject(): PeelTo { return PeelTo { RecursiveTagObject: 0 }; }

    pub fn eql(other: PeelTo): bool {
        return switch (_) {
            .ObjectKind => |a| switch (other) { .ObjectKind => |b| a == b, else => false },
            .ValidObject => switch (other) { .ValidObject => true, else => false },
            .RecursiveTagObject => switch (other) { .RecursiveTagObject => true, else => false },
            .Path => |a| switch (other) { .Path => |b| std.mem.eql(u8, a, b), else => false },
        };
    }
};

pub enum SiblingBranch {
    Upstream,
    Push,

    pub static fn parse(input: []const u8): SiblingBranch? {
        if (eqIgnoreCase(input, "u") || eqIgnoreCase(input, "upstream")) return SiblingBranch.Upstream;
        if (eqIgnoreCase(input, "push")) return SiblingBranch.Push;
        return null;
    }
}

/// Vtable interface for receiving parsed revspec callbacks.
pub struct Delegate {
    pub ctx: *anyopaque,
    pub find_ref_fn: fn (*anyopaque, []const u8): RevisionError,
    pub disambiguate_prefix_fn: fn (*anyopaque, HexPrefix, PrefixHint?): RevisionError,
    pub reflog_fn: fn (*anyopaque, ReflogLookup): RevisionError,
    pub nth_checked_out_branch_fn: fn (*anyopaque, usize): RevisionError,
    pub sibling_branch_fn: fn (*anyopaque, SiblingBranch): RevisionError,
    pub kind_fn: fn (*anyopaque, SpecKind): RevisionError,
    pub traverse_fn: fn (*anyopaque, Traversal): RevisionError,
    pub peel_until_fn: fn (*anyopaque, PeelTo): RevisionError,
    pub find_fn: fn (*anyopaque, []const u8, bool): RevisionError,
    pub index_lookup_fn: fn (*anyopaque, []const u8, u8): RevisionError,
    pub done_fn: fn (*anyopaque): RevisionError,

    pub fn findRef(name: []const u8): RevisionError { return _.find_ref_fn(_.ctx, name); }
    pub fn disambiguatePrefix(prefix: HexPrefix, hint: PrefixHint?): RevisionError { return _.disambiguate_prefix_fn(_.ctx, prefix, hint); }
    pub fn reflog(query: ReflogLookup): RevisionError { return _.reflog_fn(_.ctx, query); }
    pub fn nthCheckedOutBranch(branch_no: usize): RevisionError { return _.nth_checked_out_branch_fn(_.ctx, branch_no); }
    pub fn siblingBranch(kind_val: SiblingBranch): RevisionError { return _.sibling_branch_fn(_.ctx, kind_val); }
    pub fn setKind(kind_val: SpecKind): RevisionError { return _.kind_fn(_.ctx, kind_val); }
    pub fn traverse(traversal: Traversal): RevisionError { return _.traverse_fn(_.ctx, traversal); }
    pub fn peelUntil(target: PeelTo): RevisionError { return _.peel_until_fn(_.ctx, target); }
    pub fn find(regex: []const u8, negated: bool): RevisionError { return _.find_fn(_.ctx, regex, negated); }
    pub fn indexLookup(path: []const u8, stage: u8): RevisionError { return _.index_lookup_fn(_.ctx, path, stage); }
    pub fn done(): RevisionError { return _.done_fn(_.ctx); }
}

pub enum DelegateEventKind {
    FindRef, DisambiguatePrefix, Reflog, NthCheckedOutBranch,
    SiblingBranch, Kind, Traverse, PeelUntil, Find, IndexLookup, Done,
}

pub struct DelegateEvent {
    pub event_kind: DelegateEventKind,
    pub text: []u8 = &.{},
    pub number: usize = 0,
    pub flag: bool = false,
    pub stage: u8 = 0,
    pub spec_kind: SpecKind = SpecKind.IncludeReachable,
    pub sibling: SiblingBranch = SiblingBranch.Upstream,
    pub peel_tag: PeelToTag = PeelToTag.ValidObject,
    pub object_kind: ObjectKind = ObjectKind.Commit,
    pub prefix_val: HexPrefix? = null,
    pub has_hint: bool = false,
    pub hint_is_describe: bool = false,
    pub reflog_is_date: bool = false,
    pub reflog_time: GitTime = GitTime.new(0, 0),
    pub traversal_is_parent: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) { if (_.text.len > 0) unsafe { alloc.free(_.text); } }
}

pub struct RecordingDelegate {
    pub alloc: std.mem.Allocator,
    pub events: std.ArrayList(DelegateEvent),
    pub reject_prefixes: bool = false,
    pub reject_refs: bool = false,
    pub done_calls: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): RecordingDelegate {
        return RecordingDelegate { alloc: alloc, events: .empty };
    }

    pub fn deinit(*_) {
        for (i of 0.._.events.items.len) _.events.items[i].deinit(_.alloc);
        _.events.deinit(_.alloc);
    }

    pub fn clear(*_) {
        for (i of 0.._.events.items.len) _.events.items[i].deinit(_.alloc);
        _.events.clearRetainingCapacity();
        _.done_calls = 0;
    }

    pub fn asDelegate(*_): Delegate {
        return Delegate {
            ctx: unsafe { @ptrCast(_) },
            find_ref_fn: recFindRef,
            disambiguate_prefix_fn: recDisambiguatePrefix,
            reflog_fn: recReflog,
            nth_checked_out_branch_fn: recNthCheckedOutBranch,
            sibling_branch_fn: recSiblingBranch,
            kind_fn: recKind,
            traverse_fn: recTraverse,
            peel_until_fn: recPeelUntil,
            find_fn: recFind,
            index_lookup_fn: recIndexLookup,
            done_fn: recDone,
        };
    }
}

fn recFindRef(ctx: *anyopaque, name: []const u8): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    if (self.reject_refs) return RevisionError.notFound("ref rejected");
    const dup = unsafe { self.alloc.dupe(u8, name) } catch return RevisionError.outOfMemory();
    self.events.append(self.alloc, DelegateEvent { event_kind: DelegateEventKind.FindRef, text: dup }) catch {
        unsafe { self.alloc.free(dup); }
        return RevisionError.outOfMemory();
    };
    return RevisionError.ok();
}

fn recDisambiguatePrefix(ctx: *anyopaque, prefix: HexPrefix, hint: PrefixHint?): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    if (self.reject_prefixes) return RevisionError.notFound("prefix rejected");
    let ev = DelegateEvent { event_kind: DelegateEventKind.DisambiguatePrefix, prefix_val: prefix, has_hint: hint != null };
    if (h := hint) {
        switch (h) {
            .MustBeCommit => { ev.hint_is_describe = false; },
            .DescribeAnchor => |a| {
                ev.hint_is_describe = true;
                ev.number = a.generation;
                ev.text = unsafe { self.alloc.dupe(u8, a.ref_name) } catch return RevisionError.outOfMemory();
            },
        }
    }
    self.events.append(self.alloc, ev) catch { ev.deinit(self.alloc); return RevisionError.outOfMemory(); };
    return RevisionError.ok();
}

fn recReflog(ctx: *anyopaque, query: ReflogLookup): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    let ev = DelegateEvent { event_kind: DelegateEventKind.Reflog };
    switch (query) {
        .Entry => |n| { ev.reflog_is_date = false; ev.number = n; },
        .Date => |t| { ev.reflog_is_date = true; ev.reflog_time = t; },
    }
    self.events.append(self.alloc, ev) catch return RevisionError.outOfMemory();
    return RevisionError.ok();
}

fn recNthCheckedOutBranch(ctx: *anyopaque, branch_no: usize): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    self.events.append(self.alloc, DelegateEvent { event_kind: DelegateEventKind.NthCheckedOutBranch, number: branch_no }) catch return RevisionError.outOfMemory();
    return RevisionError.ok();
}

fn recSiblingBranch(ctx: *anyopaque, kind_val: SiblingBranch): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    self.events.append(self.alloc, DelegateEvent { event_kind: DelegateEventKind.SiblingBranch, sibling: kind_val }) catch return RevisionError.outOfMemory();
    return RevisionError.ok();
}

fn recKind(ctx: *anyopaque, kind_val: SpecKind): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    self.events.append(self.alloc, DelegateEvent { event_kind: DelegateEventKind.Kind, spec_kind: kind_val }) catch return RevisionError.outOfMemory();
    return RevisionError.ok();
}

fn recTraverse(ctx: *anyopaque, traversal: Traversal): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    let ev = DelegateEvent { event_kind: DelegateEventKind.Traverse };
    switch (traversal) {
        .NthParent => |n| { ev.traversal_is_parent = true; ev.number = n; },
        .NthAncestor => |n| { ev.traversal_is_parent = false; ev.number = n; },
    }
    self.events.append(self.alloc, ev) catch return RevisionError.outOfMemory();
    return RevisionError.ok();
}

fn recPeelUntil(ctx: *anyopaque, target: PeelTo): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    let ev = DelegateEvent { event_kind: DelegateEventKind.PeelUntil };
    switch (target) {
        .ObjectKind => |k| { ev.peel_tag = PeelToTag.ObjectKind; ev.object_kind = k; },
        .ValidObject => { ev.peel_tag = PeelToTag.ValidObject; },
        .RecursiveTagObject => { ev.peel_tag = PeelToTag.RecursiveTagObject; },
        .Path => |p| {
            ev.peel_tag = PeelToTag.Path;
            ev.text = unsafe { self.alloc.dupe(u8, p) } catch return RevisionError.outOfMemory();
        },
    }
    self.events.append(self.alloc, ev) catch { ev.deinit(self.alloc); return RevisionError.outOfMemory(); };
    return RevisionError.ok();
}

fn recFind(ctx: *anyopaque, regex: []const u8, negated: bool): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    const dup = unsafe { self.alloc.dupe(u8, regex) } catch return RevisionError.outOfMemory();
    self.events.append(self.alloc, DelegateEvent { event_kind: DelegateEventKind.Find, text: dup, flag: negated }) catch {
        unsafe { self.alloc.free(dup); }
        return RevisionError.outOfMemory();
    };
    return RevisionError.ok();
}

fn recIndexLookup(ctx: *anyopaque, path: []const u8, stage: u8): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    const dup = unsafe { self.alloc.dupe(u8, path) } catch return RevisionError.outOfMemory();
    self.events.append(self.alloc, DelegateEvent { event_kind: DelegateEventKind.IndexLookup, text: dup, stage: stage }) catch {
        unsafe { self.alloc.free(dup); }
        return RevisionError.outOfMemory();
    };
    return RevisionError.ok();
}

fn recDone(ctx: *anyopaque): RevisionError {
    let self: *RecordingDelegate = unsafe { @ptrCast(@alignCast(ctx)) };
    self.done_calls += 1;
    self.events.append(self.alloc, DelegateEvent { event_kind: DelegateEventKind.Done }) catch return RevisionError.outOfMemory();
    return RevisionError.ok();
}
