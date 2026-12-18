// Source: crates.io/gix-negotiate@0.39.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 517 -> CP LOC: 569 (110.1%)
// Git fetch pack negotiation algorithms: Consecutive, Skipping, Noop, Algorithm, Action, Negotiator.
const std = @import("std");
import { ObjectId } from "gix-hash";
import { Commit, Graph as RevwalkGraph, IdMap as RevwalkIdMap, PriorityQueue, RevwalkError, SecondsSinceUnixEpoch } from "gix-revwalk";
import { Consecutive } from "./consecutive";
import { Skipping } from "./skipping";

/// Multi-purpose shared flags used by negotiation algorithms and callers.
pub struct Flags {
    raw: u8 = 0,

    pub const COMPLETE: u8 = 1 << 0;
    pub const ALTERNATE: u8 = 1 << 1;
    pub const COMMON: u8 = 1 << 2;
    pub const SEEN: u8 = 1 << 3;
    pub const POPPED: u8 = 1 << 4;
    pub const COMMON_REF: u8 = 1 << 5;
    pub const ADVERTISED: u8 = 1 << 6;

    pub static fn empty(): Flags { return Flags { raw: 0 }; }
    pub static fn fromBits(bits_val: u8): Flags { return Flags { raw: bits_val }; }
    pub fn bits(): u8 { return _.raw; }
    pub fn isEmpty(): bool { return _.raw == 0; }
    pub fn contains(other: Flags): bool { return (_.raw & other.raw) == other.raw; }
    pub fn containsBits(mask: u8): bool { return (_.raw & mask) == mask; }
    pub fn intersects(other: Flags): bool { return (_.raw & other.raw) != 0; }
    pub fn intersectsBits(mask: u8): bool { return (_.raw & mask) != 0; }
    pub fn insert(*_, other: Flags) { _.raw |= other.raw; }
    pub fn insertBits(*_, mask: u8) { _.raw |= mask; }
    pub fn remove(*_, other: Flags) { _.raw &= ~other.raw; }
    pub fn unionWith(other: Flags): Flags { return Flags { raw: _.raw | other.raw }; }
    pub fn eql(other: Flags): bool { return _.raw == other.raw; }
}

/// Additional per-commit metadata stored in the negotiation graph.
pub struct Metadata {
    original_ttl: u16 = 0,
    ttl: u16 = 0,
    flags: Flags = Flags.empty(),

    pub static fn defaultValue(): Metadata {
        return Metadata { original_ttl: 0, ttl: 0, flags: Flags.empty() };
    }
}

pub type NegotiateCommit = Commit(Metadata);
pub type Graph = RevwalkGraph(NegotiateCommit);
pub type IdMap = RevwalkIdMap(NegotiateCommit);
pub type CommitQueue = PriorityQueue(SecondsSinceUnixEpoch, ObjectId);

/// The way pack negotiation is performed.
pub enum Algorithm {
    Noop,
    Consecutive,
    Skipping,

    pub fn display(): []const u8 {
        return switch (_) {
            .Noop => "noop",
            .Consecutive => "consecutive",
            .Skipping => "skipping",
        };
    }

    pub fn intoNegotiator(): Negotiator {
        return Negotiator.fromAlgorithm(_);
    }
}

/// High-level negotiation step action.
pub enum Action {
    Continue,
    Done,
    Have,
}

pub const NegotiateError = error {
    OutOfMemory,
    CorruptCommit,
    CorruptCommitGraph,
    TimestampOverflow,
    LookupFailed,
    UnseenAck,
};

fn mapRevwalkErr(e: RevwalkError): NegotiateError {
    return switch (e) {
        .OutOfMemory => error.OutOfMemory,
        .CorruptCommit => error.CorruptCommit,
        .CorruptCommitGraph => error.CorruptCommitGraph,
        .TimestampOverflow => error.TimestampOverflow,
        else => error.LookupFailed,
    };
}

/// Look up `id` in `graph` or load it from the backing object database and insert it with default `Metadata`.
pub fn getOrInsertCommit(graph: *Graph, alloc: std.mem.Allocator, id: ObjectId): !(*NegotiateCommit)? {
    if (existing := graph.getMut(id)) return existing;
    const lookup = graph.tryLookup(alloc, id.asOid());
    switch (lookup) {
        .err => |e| return mapRevwalkErr(e),
        .ok => |maybe_lazy| {
            if (maybe_lazy == null) return null;
            const owned = maybe_lazy.?.toOwned(Metadata, alloc, Metadata.defaultValue()) catch return error.OutOfMemory;
            * = graph.insert(alloc, id, owned) catch return error.OutOfMemory;
            return graph.getMut(id);
        },
    }
}

/// Calculate how many `HAVE` lines to send in one round.
pub fn window_size(transport_is_stateless: bool, current_window: usize?): usize {
    if (current_window == null) return 16;
    const current_size = current_window.?;
    const PIPESAFE_FLUSH: usize = 32;
    const LARGE_FLUSH: usize = 16384;
    if (transport_is_stateless) {
        return if (current_size < LARGE_FLUSH) current_size * 2 else current_size * 11 / 10;
    }
    return if (current_size < PIPESAFE_FLUSH) current_size * 2 else current_size + PIPESAFE_FLUSH;
}

pub fn windowSize(transport_is_stateless: bool, current_window: usize?): usize {
    return window_size(transport_is_stateless, current_window);
}

/// A negotiator that never emits any `HAVE` lines.
pub struct Noop {
    _unused: u8 = 0,
    pub static fn new(): Noop { return Noop { _unused: 0 }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { * = alloc; }
    pub fn knownCommon(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !void { * = alloc; * = id; * = graph; }
    pub fn addTip(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !void { * = alloc; * = id; * = graph; }
    pub fn nextHave(*_, alloc: std.mem.Allocator, graph: *Graph): !ObjectId? { * = alloc; * = graph; return null; }
    pub fn inCommonWithRemote(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !bool { * = alloc; * = id; * = graph; return false; }
}

/// Unified negotiator delegating to `Noop`, `Consecutive`, or `Skipping`.
pub union(enum) Negotiator {
    Noop: Noop,
    Consecutive: Consecutive,
    Skipping: Skipping,

    pub static fn fromAlgorithm(algo: Algorithm): Negotiator {
        return switch (algo) {
            .Noop => Negotiator { .Noop = Noop.new() },
            .Consecutive => Negotiator { .Consecutive = Consecutive.new() },
            .Skipping => Negotiator { .Skipping = Skipping.new() },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .Noop => |*n| n.deinit(alloc),
            .Consecutive => |*c| c.deinit(alloc),
            .Skipping => |*s| s.deinit(alloc),
        }
    }

    pub fn knownCommon(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !void {
        return switch (_.*) {
            .Noop => |*n| n.knownCommon(alloc, id, graph),
            .Consecutive => |*c| c.knownCommon(alloc, id, graph),
            .Skipping => |*s| s.knownCommon(alloc, id, graph),
        };
    }

    pub fn addTip(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !void {
        return switch (_.*) {
            .Noop => |*n| n.addTip(alloc, id, graph),
            .Consecutive => |*c| c.addTip(alloc, id, graph),
            .Skipping => |*s| s.addTip(alloc, id, graph),
        };
    }

    pub fn nextHave(*_, alloc: std.mem.Allocator, graph: *Graph): !ObjectId? {
        return switch (_.*) {
            .Noop => |*n| n.nextHave(alloc, graph),
            .Consecutive => |*c| c.nextHave(alloc, graph),
            .Skipping => |*s| s.nextHave(alloc, graph),
        };
    }

    pub fn inCommonWithRemote(*_, alloc: std.mem.Allocator, id: ObjectId, graph: *Graph): !bool {
        return switch (_.*) {
            .Noop => |*n| n.inCommonWithRemote(alloc, id, graph),
            .Consecutive => |*c| c.inCommonWithRemote(alloc, id, graph),
            .Skipping => |*s| s.inCommonWithRemote(alloc, id, graph),
        };
    }
}

export {
    Flags, Metadata, NegotiateCommit, Graph, IdMap, CommitQueue,
    Algorithm, Action, NegotiateError, getOrInsertCommit,
    window_size, windowSize, Noop, Consecutive, Skipping, Negotiator,
};
