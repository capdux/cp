// Type definitions for CP

import { ObjectId } from "gix-hash";
import { Commit, Graph as RevwalkGraph, IdMap as RevwalkIdMap, PriorityQueue, RevwalkError, SecondsSinceUnixEpoch } from "gix-revwalk";
import { Consecutive } from "./consecutive";
import { Skipping } from "./skipping";
export class Flags {
    raw: u8,
    fn empty(): Flags;
    fn fromBits(bits_val: u8): Flags;
    fn bits(): u8;
    fn isEmpty(): bool;
    fn contains(other: Flags): bool;
    fn containsBits(mask: u8): bool;
    fn intersects(other: Flags): bool;
    fn intersectsBits(mask: u8): bool;
    fn insert(_: auto, other: Flags);
    fn insertBits(_: auto, mask: u8);
    fn remove(_: auto, other: Flags);
    fn unionWith(other: Flags): Flags;
    fn eql(other: Flags): bool;
}

export class Metadata {
    original_ttl: u16,
    ttl: u16,
    flags: Flags,
    fn defaultValue(): Metadata;
}

export enum Algorithm {
    Noop,
    Consecutive,
    Skipping
}

export enum Action {
    Continue,
    Done,
    Have
}

export fn mapRevwalkErr(e: RevwalkError): NegotiateError;
export fn getOrInsertCommit(graph: &mut Graph, alloc: std.mem.Allocator, id: ObjectId): !(&mut NegotiateCommit)?;
export fn window_size(transport_is_stateless: bool, current_window: usize?): usize;
export fn windowSize(transport_is_stateless: bool, current_window: usize?): usize;
export class Noop {
    _unused: u8,
    fn new(): Noop;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn knownCommon(_: auto, alloc: std.mem.Allocator, id: ObjectId, graph: &mut Graph): !void;
    fn addTip(_: auto, alloc: std.mem.Allocator, id: ObjectId, graph: &mut Graph): !void;
    fn nextHave(_: auto, alloc: std.mem.Allocator, graph: &mut Graph): !ObjectId?;
    fn inCommonWithRemote(_: auto, alloc: std.mem.Allocator, id: ObjectId, graph: &mut Graph): !bool;
}

export union(enum) Negotiator {
    Noop: Noop,
    Consecutive: Consecutive,
    Skipping: Skipping,
    fn fromAlgorithm(algo: Algorithm): Negotiator;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn knownCommon(_: auto, alloc: std.mem.Allocator, id: ObjectId, graph: &mut Graph): !void;
    fn addTip(_: auto, alloc: std.mem.Allocator, id: ObjectId, graph: &mut Graph): !void;
    fn nextHave(_: auto, alloc: std.mem.Allocator, graph: &mut Graph): !ObjectId?;
    fn inCommonWithRemote(_: auto, alloc: std.mem.Allocator, id: ObjectId, graph: &mut Graph): !bool;
}

