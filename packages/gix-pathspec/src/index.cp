// Source: crates.io/gix-pathspec@0.23.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1223 -> CP LOC: 1005 (82.2%)
const std = @import("std");
export { Pattern } from "./pattern.cp";
export { parsePattern, fromLiteral, parseAttributes, isValidAttrValue } from "./parse.cp";
export { defaultsFromEnvironment, defaultsFromProcessEnv, parseGitBool, PathspecEnv } from "./defaults.cp";
export { Search, Match, MatchKind, wildmatch, firstWildcardPos } from "./search.cp";
import { Pattern } from "./pattern.cp";
import { parsePattern } from "./parse.cp";

pub const PathspecError = error {
    EmptyPathspec, UnimplementedShortKeyword, MissingClosingParen,
    ConflictingLiteralAndGlob, DuplicateAttrSpec, InvalidKeyword,
    EmptyAttributeSpec, InvalidAttributeValue, TrailingEscapeInAttrValue,
    InvalidAttributeName, PathOutsideWorktree, PathLeavesRepository,
    InvalidEnvBoolean, ConflictingGlobEnv, OutOfMemory,
};

pub enum Case { Sensitive, Fold }

pub struct MagicSignature {
    pub bits: u32 = 0,
    pub const TOP: u32 = 0x0000_0001;
    pub const ICASE: u32 = 0x0000_0002;
    pub const EXCLUDE: u32 = 0x0000_0004;
    pub const MUST_BE_DIR: u32 = 0x0000_0008;

    pub static fn empty() -> MagicSignature { return MagicSignature { bits: 0 }; }
    pub static fn fromBits(raw: u32) -> MagicSignature { return MagicSignature { bits: raw }; }
    pub fn contains(flag: u32) -> bool { return (_.bits & flag) == flag; }
    pub fn insert(*_, flag: u32) { _.bits |= flag; }
    pub fn unionWith(other: MagicSignature) -> MagicSignature { return MagicSignature { bits: _.bits | other.bits }; }
    pub fn isEmpty() -> bool { return _.bits == 0; }
    pub fn eql(other: MagicSignature) -> bool { return _.bits == other.bits; }
}

pub enum SearchMode { ShellGlob, Literal, PathAwareGlob }

pub struct Defaults {
    pub signature: MagicSignature = MagicSignature { bits: 0 },
    pub search_mode: SearchMode = SearchMode.ShellGlob,
    pub literal: bool = false,

    pub static fn default() -> Defaults { return Defaults {}; }
    pub fn eql(other: Defaults) -> bool {
        return _.signature.eql(other.signature) and _.search_mode == other.search_mode and _.literal == other.literal;
    }
}

pub union(enum) AttrState {
    Set, Unset, Unspecified, Value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) { .Value => |v| unsafe { allocator.free(v) }, else => {} }
    }
    pub fn clone(allocator: std.mem.Allocator) -> !AttrState {
        return switch (_) {
            .Set => AttrState { .Set = {} },
            .Unset => AttrState { .Unset = {} },
            .Unspecified => AttrState { .Unspecified = {} },
            .Value => |v| AttrState { .Value = try unsafe { allocator.dupe(u8, v) } },
        };
    }
    pub fn eql(other: AttrState) -> bool {
        return switch (_) {
            .Set => switch (other) { .Set => true, else => false },
            .Unset => switch (other) { .Unset => true, else => false },
            .Unspecified => switch (other) { .Unspecified => true, else => false },
            .Value => |a| switch (other) { .Value => |b| std.mem.eql(u8, a, b), else => false },
        };
    }
}

pub struct AttrAssignment {
    pub name: []u8,
    pub state: AttrState,

    pub fn deinit(*_, allocator: std.mem.Allocator) { unsafe { allocator.free(_.name); } _.state.deinit(allocator); }
    pub fn clone(allocator: std.mem.Allocator) -> !AttrAssignment {
        const nc = try unsafe { allocator.dupe(u8, _.name) }; errdefer unsafe { allocator.free(nc); }
        return AttrAssignment { name: nc, state: try _.state.clone(allocator) };
    }
    pub fn eql(other: AttrAssignment) -> bool { return std.mem.eql(u8, _.name, other.name) and _.state.eql(other.state); }
    pub fn formatInto(allocator: std.mem.Allocator, out: *std.ArrayList(u8)) -> !void {
        switch (_.state) {
            .Set => try out.appendSlice(allocator, _.name),
            .Unset => { try out.append(allocator, '-'); try out.appendSlice(allocator, _.name); },
            .Unspecified => { try out.append(allocator, '!'); try out.appendSlice(allocator, _.name); },
            .Value => |val| {
                try out.appendSlice(allocator, _.name);
                try out.append(allocator, '=');
                for (b of val) { if (b == ',') try out.append(allocator, '\\'); try out.append(allocator, b); }
            },
        }
    }
}

pub struct AttrOutcome {
    pub assignments: std.ArrayList(AttrAssignment),
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator) -> AttrOutcome { return AttrOutcome { assignments: .empty, allocator: allocator }; }
    pub fn deinit(*_) {
        for (a of _.assignments.items) { let item = a; item.deinit(_.allocator); }
        _.assignments.deinit(_.allocator);
    }
    pub fn clear(*_) {
        for (a of _.assignments.items) { let item = a; item.deinit(_.allocator); }
        _.assignments.clearRetainingCapacity();
    }
    pub fn push(*_, name: []const u8, state: AttrState) -> !void {
        const nc = try unsafe { _.allocator.dupe(u8, name) }; errdefer unsafe { _.allocator.free(nc); }
        try _.assignments.append(_.allocator, AttrAssignment { name: nc, state: try state.clone(_.allocator) });
    }
}

pub fn parse(allocator: std.mem.Allocator, input: []const u8, default: Defaults) -> PathspecError!Pattern {
    return parsePattern(allocator, input, default);
}
