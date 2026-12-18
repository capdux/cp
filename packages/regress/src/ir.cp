// packages/regress/src/ir.cp — Regex Intermediate Representation (IR) AST & bracket class storage (mirrors regress::ir)
const std = @import("std");
import {
    Interval,
    CodePointSet,
} from "./codepointset.cp";
import {
    Flags,
    NamedGroupEntry,
} from "./types.cp";

/// Handle index into `IrArena`.
pub const IrId = usize;

/// Kind of IR node (mirrors `regress::ir::Node`).
pub enum IrKind {
    Empty,
    Char,
    Any,
    Bracket,
    UnicodeProp,
    BuiltinClass,
    Cat,
    Alt,
    Loop,
    Capture,
    BackRef,
    Anchor,
    WordBoundary,
    Lookaround,
}

/// Built-in shorthand character class (`\d`, `\D`, `\w`, `\W`, `\s`, `\S`).
pub enum BuiltinClassKind {
    Digit,
    NotDigit,
    Word,
    NotWord,
    Space,
    NotSpace,
}

/// Anchor kind (`^`, `$`).
pub enum AnchorKind {
    StartOfLine,
    EndOfLine,
}

/// Lookaround assertion kind (`(?=...)`, `(?!...)`, `(?<=...)`, `(?<!...)`).
pub enum LookaroundKind {
    PosAhead,
    NegAhead,
    PosBehind,
    NegBehind,

    pub fn isPositive(): bool {
        return _ == .PosAhead or _ == .PosBehind;
    }

    pub fn isBehind(): bool {
        return _ == .PosBehind or _ == .NegBehind;
    }
}

/// A compiled bracket character class (`[a-z0-9\p{Greek}]` or `[^...]`).
pub struct BracketClass {
    pub invert: bool,
    pub intervalsStart: usize,
    pub intervalsLen: usize,
    pub icase: bool,
    pub unicode: bool,
}

/// Arena-allocated IR node.
pub struct IrNode {
    pub kind: IrKind,
    pub cp: u32,
    pub invert: bool,
    pub greedy: bool,
    pub minCount: usize,
    pub maxCount: usize?,
    pub groupIndex: usize,
    pub bracketId: usize,
    pub child: IrId?,
    pub childrenStart: usize,
    pub childrenLen: usize,
    pub builtinClass: BuiltinClassKind,
    pub anchorKind: AnchorKind,
    pub lookaroundKind: LookaroundKind,
    pub propName: []const u8,
    pub icase: bool,

    pub static fn init(kind: IrKind): IrNode {
        return IrNode {
            kind: kind,
            cp: 0,
            invert: false,
            greedy: true,
            minCount: 0,
            maxCount: null,
            groupIndex: 0,
            bracketId: 0,
            child: null,
            childrenStart: 0,
            childrenLen: 0,
            builtinClass: .Digit,
            anchorKind: .StartOfLine,
            lookaroundKind: .PosAhead,
            propName: "",
            icase: false,
        };
    }
}

/// Arena owning all IR nodes, child lists, bracket character classes, and named capture groups.
pub struct IrArena {
    pub nodes: std.ArrayListUnmanaged(IrNode),
    pub children: std.ArrayListUnmanaged(IrId),
    pub brackets: std.ArrayListUnmanaged(BracketClass),
    pub bracketIntervals: std.ArrayListUnmanaged(Interval),
    pub namedGroups: std.ArrayListUnmanaged(NamedGroupEntry),
    pub groupCount: usize,
    pub root: IrId,
    pub flags: Flags,
    pub allocator: std.mem.Allocator,

    pub static fn init(flags: Flags, allocator: std.mem.Allocator): IrArena {
        return IrArena {
            nodes: std.ArrayListUnmanaged(IrNode).empty,
            children: std.ArrayListUnmanaged(IrId).empty,
            brackets: std.ArrayListUnmanaged(BracketClass).empty,
            bracketIntervals: std.ArrayListUnmanaged(Interval).empty,
            namedGroups: std.ArrayListUnmanaged(NamedGroupEntry).empty,
            groupCount: 0,
            root: 0,
            flags: flags,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.children.deinit(_.allocator);
        _.brackets.deinit(_.allocator);
        _.bracketIntervals.deinit(_.allocator);
        _.namedGroups.deinit(_.allocator);
    }

    pub fn pushNode(*_, node: IrNode): IrId? {
        const id = _.nodes.items.len;
        _.nodes.append(_.allocator, node) catch return null;
        return id;
    }

    pub fn pushBracket(*_, invert: bool, set: *const CodePointSet, icase: bool, unicode: bool): usize? {
        const start = _.bracketIntervals.items.len;
        _.bracketIntervals.appendSlice(_.allocator, set.intervals.items) catch return null;
        const id = _.brackets.items.len;
        _.brackets.append(_.allocator, BracketClass {
            invert: invert,
            intervalsStart: start,
            intervalsLen: set.intervals.items.len,
            icase: icase,
            unicode: unicode,
        }) catch return null;
        return id;
    }

    pub fn get(id: IrId): IrNode {
        return _.nodes.items[id];
    }

    pub fn childrenOf(id: IrId): []const IrId {
        const n = _.nodes.items[id];
        return _.children.items[n.childrenStart..n.childrenStart + n.childrenLen];
    }

    pub fn bracketOf(bracketId: usize): BracketClass {
        return _.brackets.items[bracketId];
    }

    pub fn bracketIntervalsOf(b: BracketClass): []const Interval {
        return _.bracketIntervals.items[b.intervalsStart..b.intervalsStart + b.intervalsLen];
    }

    pub fn lookupNamedGroup(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.namedGroups.items.len) {
            if (std.mem.eql(u8, _.namedGroups.items[i].name, name)) {
                return _.namedGroups.items[i].groupIndex;
            }
            i += 1;
        }
        return null;
    }

    /// Return the static required leading literal code point if the pattern must start with one
    /// (start-predicate optimization for fast skipping).
    pub fn requiredStartChar(): u32? {
        if (_.flags.noOpt or _.flags.icase) return null;
        const copy = _;
        return findStartChar(&copy, _.root, 0);
    }
}

fn findStartChar(arena: *const IrArena, id: IrId, depth: usize): u32? {
    if (depth > 16 or id >= arena.nodes.items.len) return null;
    const n = arena.nodes.items[id];
    return switch (n.kind) {
        .Char => if (!n.icase) n.cp else null,
        .Capture => if (c := n.child) findStartChar(arena, c, depth + 1) else null,
        .Cat => {
            const ch = arena.childrenOf(id);
            if (ch.len == 0) return null;
            return findStartChar(arena, ch[0], depth + 1);
        },
        .Loop => {
            if (n.minCount >= 1) {
                if (c := n.child) return findStartChar(arena, c, depth + 1);
            }
            return null;
        },
        else => null,
    };
}
