// Type definitions for CP

import { Pattern } from "./pattern.cp";
import { parsePattern } from "./parse.cp";
export enum Case {
    Sensitive,
    Fold
}

export class MagicSignature {
    bits: u32,
    fn empty(): MagicSignature;
    fn fromBits(raw: u32): MagicSignature;
    fn contains(flag: u32): bool;
    fn insert(_: auto, flag: u32);
    fn unionWith(other: MagicSignature): MagicSignature;
    fn isEmpty(): bool;
    fn eql(other: MagicSignature): bool;
}

export enum SearchMode {
    ShellGlob,
    Literal,
    PathAwareGlob
}

export class Defaults {
    signature: MagicSignature,
    search_mode: SearchMode,
    literal: bool,
    fn default(): Defaults;
    fn eql(other: Defaults): bool;
}

export union(enum) AttrState {
    Set: void,
    Unset: void,
    Unspecified: void,
    Value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !AttrState;
    fn eql(other: AttrState): bool;
}

export class AttrAssignment {
    name: []u8,
    state: AttrState,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !AttrAssignment;
    fn eql(other: AttrAssignment): bool;
    fn formatInto(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class AttrOutcome {
    assignments: std.ArrayList(AttrAssignment),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): AttrOutcome;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn push(_: auto, name: &[]u8, state: AttrState): !void;
}

export fn parse(allocator: std.mem.Allocator, input: &[]u8, default: Defaults): Pattern ! PathspecError;
