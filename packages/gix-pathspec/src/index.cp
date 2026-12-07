// Source: crates.io/gix-pathspec@0.23.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1223 -> CP LOC: 1738 (142.1%)

//! Parse git path specifications (pathspecs) and test whether paths match.
//!
//! 1:1 pure CP port of `crates.io/gix-pathspec@0.23.0`.

const std = @import("std");
export { Pattern } from "./pattern.cp";
export {
    parsePattern,
    fromLiteral,
    parseAttributes,
    isValidAttrValue,
} from "./parse.cp";
export {
    defaultsFromEnvironment,
    defaultsFromProcessEnv,
    parseGitBool,
    PathspecEnv,
} from "./defaults.cp";
export {
    Search,
    Match,
    MatchKind,
    wildmatch,
    firstWildcardPos,
} from "./search.cp";
import { Pattern } from "./pattern.cp";
import { parsePattern } from "./parse.cp";

/// Errors produced when parsing, normalizing, or configuring pathspecs.
pub const PathspecError = error {
    /// An empty string is not a valid pathspec.
    EmptyPathspec,
    /// Encountered an unimplemented short magic keyword.
    UnimplementedShortKeyword,
    /// Missing closing `)` in long pathspec signature.
    MissingClosingParen,
    /// Both `literal` and `glob` keywords were specified together.
    ConflictingLiteralAndGlob,
    /// More than one `attr:` specification in the same pathspec.
    DuplicateAttrSpec,
    /// Unknown long keyword in pathspec signature.
    InvalidKeyword,
    /// Empty `attr:` specification.
    EmptyAttributeSpec,
    /// Invalid character in attribute name or value.
    InvalidAttributeValue,
    /// Trailing `\` escape at end of attribute value.
    TrailingEscapeInAttrValue,
    /// Invalid attribute name.
    InvalidAttributeName,
    /// Absolute pathspec is outside the repository worktree root.
    PathOutsideWorktree,
    /// Relative pathspec escapes above repository root (`..`).
    PathLeavesRepository,
    /// Invalid boolean value in `GIT_*_PATHSPECS` environment variable.
    InvalidEnvBoolean,
    /// Both `GIT_GLOB_PATHSPECS` and `GIT_NOGLOB_PATHSPECS` were enabled.
    ConflictingGlobEnv,
    /// Memory allocation failed.
    OutOfMemory,
};

/// Case sensitivity mode for pathspec and glob matching.
pub enum Case {
    /// Case-sensitive byte comparison.
    Sensitive,
    /// ASCII case-insensitive comparison.
    Fold,
}

/// Bitflags representing magic signatures parsed behind colons, like `:(top,icase)`.
pub struct MagicSignature {
    pub bits: u32 = 0,

    /// Matches patterns from the root of the repository.
    pub const TOP: u32 = 0x0000_0001;
    /// Matches patterns in case-insensitive mode.
    pub const ICASE: u32 = 0x0000_0002;
    /// Excludes the matching patterns from the previous results.
    pub const EXCLUDE: u32 = 0x0000_0004;
    /// The pattern must match a directory, and not a file.
    pub const MUST_BE_DIR: u32 = 0x0000_0008;

    /// Returns an empty `MagicSignature` with no flags set.
    pub static fn empty() -> MagicSignature {
        return MagicSignature { bits: 0 };
    }

    /// Creates a `MagicSignature` from raw bitflags.
    pub static fn fromBits(raw: u32) -> MagicSignature {
        return MagicSignature { bits: raw };
    }

    /// Returns `true` if all bits in `flag` are set.
    pub fn contains(flag: u32) -> bool {
        return (_.bits & flag) == flag;
    }

    /// Inserts `flag` bits into this signature.
    pub fn insert(*_, flag: u32) {
        _.bits |= flag;
    }

    /// Returns the union of two signatures.
    pub fn unionWith(other: MagicSignature) -> MagicSignature {
        return MagicSignature { bits: _.bits | other.bits };
    }

    /// Returns `true` if no flags are set.
    pub fn isEmpty() -> bool {
        return _.bits == 0;
    }

    /// Returns `true` if two signatures have identical flags.
    pub fn eql(other: MagicSignature) -> bool {
        return _.bits == other.bits;
    }
}

/// Parts of magic signatures which do not stack as they configure how pathspecs are matched.
pub enum SearchMode {
    /// Expand special characters like `*` similar to how the shell does it.
    ShellGlob,
    /// Special characters in the pattern, like `*` or `?`, are treated literally.
    Literal,
    /// A single `*` will not match a `/` in the pattern, but `**` will.
    PathAwareGlob,
}

/// Default settings for fields of a [`Pattern`].
///
/// Used to represent `GIT_*_PATHSPECS` environment variables.
pub struct Defaults {
    /// The default signature.
    pub signature: MagicSignature = MagicSignature { bits: 0 },
    /// The default search mode.
    pub search_mode: SearchMode = SearchMode.ShellGlob,
    /// If set, the pathspec will not be parsed but used verbatim.
    pub literal: bool = false,

    /// Returns the default `Defaults` (`ShellGlob`, empty signature, `literal = false`).
    pub static fn default() -> Defaults {
        return Defaults {};
    }

    /// Returns `true` if two `Defaults` values are equal.
    pub fn eql(other: Defaults) -> bool {
        return _.signature.eql(other.signature) and
            _.search_mode == other.search_mode and
            _.literal == other.literal;
    }
}

/// State of a git attribute in a pathspec `:(attr:...)` requirement.
pub union(enum) AttrState {
    /// Attribute is set (`attr`).
    Set,
    /// Attribute is unset (`-attr`).
    Unset,
    /// Attribute is unspecified (`!attr`).
    Unspecified,
    /// Attribute has a specific value (`attr=value`).
    Value: []u8,

    /// Frees owned memory if `.Value`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .Value => |v| allocator.free(v),
            else => {},
        }
    }

    /// Clones this `AttrState` using `allocator`.
    pub fn clone(allocator: std.mem.Allocator) -> !AttrState {
        return switch (_) {
            .Set => AttrState { .Set = {} },
            .Unset => AttrState { .Unset = {} },
            .Unspecified => AttrState { .Unspecified = {} },
            .Value => |v| AttrState { .Value = try allocator.dupe(u8, v) },
        };
    }

    /// Returns `true` if two `AttrState` values are equal.
    pub fn eql(other: AttrState) -> bool {
        return switch (_) {
            .Set => switch (other) { .Set => true, else => false },
            .Unset => switch (other) { .Unset => true, else => false },
            .Unspecified => switch (other) { .Unspecified => true, else => false },
            .Value => |a| switch (other) {
                .Value => |b| std.mem.eql(u8, a, b),
                else => false,
            },
        };
    }
}

/// A parsed attribute assignment from `:(attr:name=val -flag !unspec)`.
pub struct AttrAssignment {
    pub name: []u8,
    pub state: AttrState,

    /// Frees owned name and value buffers.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.name);
        _.state.deinit(allocator);
    }

    /// Deep-clones this assignment.
    pub fn clone(allocator: std.mem.Allocator) -> !AttrAssignment {
        const name_copy = try allocator.dupe(u8, _.name);
        errdefer allocator.free(name_copy);
        const state_copy = try _.state.clone(allocator);
        return AttrAssignment { name: name_copy, state: state_copy };
    }

    /// Returns `true` if `other` has the same name and state.
    pub fn eql(other: AttrAssignment) -> bool {
        return std.mem.eql(u8, _.name, other.name) and _.state.eql(other.state);
    }

    /// Formats the assignment as `name`, `-name`, `!name`, or `name=value` into `out`.
    pub fn formatInto(allocator: std.mem.Allocator, out: *std.ArrayList(u8)) -> !void {
        switch (_.state) {
            .Set => {
                try out.appendSlice(allocator, _.name);
            },
            .Unset => {
                try out.append(allocator, '-');
                try out.appendSlice(allocator, _.name);
            },
            .Unspecified => {
                try out.append(allocator, '!');
                try out.appendSlice(allocator, _.name);
            },
            .Value => |val| {
                try out.appendSlice(allocator, _.name);
                try out.append(allocator, '=');
                for (b of val) {
                    if (b == ',') {
                        try out.append(allocator, '\\');
                    }
                    try out.append(allocator, b);
                }
            },
        }
    }
}

/// Outcome container populated by an attribute lookup callback during `Search` matching.
pub struct AttrOutcome {
    pub assignments: std.ArrayList(AttrAssignment),
    allocator: std.mem.Allocator,

    /// Creates an empty `AttrOutcome`.
    pub static fn init(allocator: std.mem.Allocator) -> AttrOutcome {
        return AttrOutcome {
            assignments: .empty,
            allocator: allocator,
        };
    }

    /// Releases all stored assignments.
    pub fn deinit(*_) {
        for (a of _.assignments.items) {
            let item = a;
            item.deinit(_.allocator);
        }
        _.assignments.deinit(_.allocator);
    }

    /// Clears stored assignments for reuse.
    pub fn clear(*_) {
        for (a of _.assignments.items) {
            let item = a;
            item.deinit(_.allocator);
        }
        _.assignments.clearRetainingCapacity();
    }

    /// Appends an attribute state to the outcome.
    pub fn push(*_, name: []const u8, state: AttrState) -> !void {
        const name_copy = try _.allocator.dupe(u8, name);
        errdefer _.allocator.free(name_copy);
        const state_copy = try state.clone(_.allocator);
        try _.assignments.append(_.allocator, AttrAssignment {
            name: name_copy,
            state: state_copy,
        });
    }
}

/// Parse a git-style pathspec into a [`Pattern`], setting the given `default`
/// values in case these are not specified in `input`.
pub fn parse(allocator: std.mem.Allocator, input: []const u8, default: Defaults) -> PathspecError!Pattern {
    return parsePattern(allocator, input, default);
}
