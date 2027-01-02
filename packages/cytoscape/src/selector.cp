// Cytoscape CSS-like Selector Lexer, AST, Parser, and Specificity Calculator
// Ported from cytoscape/src/selector/{index.mjs, parse.mjs, expressions.mjs, tokens.mjs, type.mjs}
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { trimAscii, isAsciiSpace, isAsciiDigit, isAsciiAlnum, eqlIgnoreCase, parseFloatLoose, Value } from "./util.cp";

pub enum GroupFilter {
    Any,
    Node,
    Edge,
}

pub enum DataOp {
    Exists,      // [attr]
    NotExists,   // [!attr]
    Truthy,      // [?attr]
    Falsy,       // [^attr]
    Eq,          // [attr = val]
    NotEq,       // [attr != val]
    Gt,          // [attr > val]
    Gte,         // [attr >= val]
    Lt,          // [attr < val]
    Lte,         // [attr <= val]
    Contains,    // [attr *= val]
    NotContains, // [attr !*= val]
    StartsWith,  // [attr ^= val]
    NotStartsWith, // [attr !^= val]
    EndsWith,    // [attr $= val]
    NotEndsWith, // [attr !$= val]
}

pub enum StateKind {
    Selected,
    Unselected,
    Selectable,
    Unselectable,
    Locked,
    Unlocked,
    Grabbable,
    Ungrabbable,
    Grabbed,
    Free,
    Active,
    Inactive,
    Visible,
    Hidden,
    Displayed,
    Transparent,
    Parent,
    Childless,
    Child,
    Nonorphan,
    Orphan,
    Compound,
    Simple,
    Loop,
    Directed,
    Undirected,
    Animated,
    Unanimated,
    Inside,
    Removed,
    Pannable,
    Unpannable,
    Backgrounding,
    Nonbackgrounding,
    Touch,
}

pub enum Combinator {
    None,
    Child,      // parent > child
    Descendant, // ancestor descendant
}

pub struct DataFilter {
    pub field: []u8 = "",
    pub op: DataOp = DataOp.Exists,
    pub value: Value = Value.makeNull(),
    pub caseInsensitive: bool = false,
    pub isMetadata: bool = false, // [[degree > 2]]

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.field.len > 0) unsafe { allocator.free(_.field); }
        _.value.deinit(allocator);
        _.field = "";
    }

    pub fn clone(allocator: std.mem.Allocator): !DataFilter {
        return DataFilter{
            field: try unsafe { allocator.dupe(u8, _.field) },
            op: _.op,
            value: try _.value.clone(allocator),
            caseInsensitive: _.caseInsensitive,
            isMetadata: _.isMetadata,
        };
    }
}

pub struct StateFilter {
    pub kind: StateKind,
    pub negated: bool = false,
}

pub struct ClassFilter {
    pub name: []u8 = "",
    pub negated: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        _.name = "";
    }
}

pub struct IdFilter {
    pub id: []u8 = "",
    pub negated: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { allocator.free(_.id); }
        _.id = "";
    }
}

/// A single simple selector segment (e.g. `node#a.important[weight > 5]:selected`).
pub struct SimpleSelector {
    pub group: GroupFilter = GroupFilter.Any,
    pub isSubject: bool = false, // `$node` subject indicator
    pub ids: ManagedVec<IdFilter> = ManagedVec<IdFilter>.init(std.heap.page_allocator),
    pub classes: ManagedVec<ClassFilter> = ManagedVec<ClassFilter>.init(std.heap.page_allocator),
    pub states: ManagedVec<StateFilter> = ManagedVec<StateFilter>.init(std.heap.page_allocator),
    pub dataFilters: ManagedVec<DataFilter> = ManagedVec<DataFilter>.init(std.heap.page_allocator),

    pub static fn init(): SimpleSelector {
        return SimpleSelector{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.ids.items.len) {
            _.ids.items[i].deinit(allocator);
            i += 1;
        }
        _.ids.deinit();

        i = 0;
        while (i < _.classes.items.len) {
            _.classes.items[i].deinit(allocator);
            i += 1;
        }
        _.classes.deinit();

        _.states.deinit();

        i = 0;
        while (i < _.dataFilters.items.len) {
            _.dataFilters.items[i].deinit(allocator);
            i += 1;
        }
        _.dataFilters.deinit();
    }

    pub fn isEmpty(): bool {
        return _.group == GroupFilter.Any
            && _.ids.items.len == 0
            && _.classes.items.len == 0
            && _.states.items.len == 0
            && _.dataFilters.items.len == 0;
    }

    /// Cytoscape selector specificity score (IDs: 1000, classes/attrs/states: 100, group: 1).
    pub fn specificity(): u32 {
        let s: u32 = 0;
        if (_.group != GroupFilter.Any) s += 1;
        s += @as(u32, @intCast(_.ids.items.len)) * 1000;
        s += @as(u32, @intCast(_.classes.items.len)) * 100;
        s += @as(u32, @intCast(_.states.items.len)) * 100;
        s += @as(u32, @intCast(_.dataFilters.items.len)) * 100;
        return s;
    }
}

/// A compound selector chain (e.g. `node.group > node.item` or `$node.parent > node:selected`).
pub struct CompoundSelector {
    pub segments: ManagedVec<SimpleSelector> = ManagedVec<SimpleSelector>.init(std.heap.page_allocator),
    pub combinators: ManagedVec<Combinator> = ManagedVec<Combinator>.init(std.heap.page_allocator),
    pub subjectIndex: usize = 0, // Index of the segment that is matched (defaults to last segment unless `$` is used)

    pub static fn init(): CompoundSelector {
        return CompoundSelector{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.segments.items.len) {
            _.segments.items[i].deinit(allocator);
            i += 1;
        }
        _.segments.deinit();
        _.combinators.deinit();
    }

    pub fn specificity(): u32 {
        let total: u32 = 0;
        for (seg of _.segments.items) {
            total += seg.specificity();
        }
        return total;
    }
}

/// Full parsed Cytoscape selector (comma-separated union of compound selectors).
pub struct Selector {
    pub raw: []u8 = "",
    pub compounds: ManagedVec<CompoundSelector> = ManagedVec<CompoundSelector>.init(std.heap.page_allocator),
    pub isUniversal: bool = false,
    pub isInvalid: bool = false,

    pub static fn init(): Selector {
        return Selector{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.raw.len > 0) unsafe { allocator.free(_.raw); }
        let i: usize = 0;
        while (i < _.compounds.items.len) {
            _.compounds.items[i].deinit(allocator);
            i += 1;
        }
        _.compounds.deinit();
        _.raw = "";
    }

    pub fn specificity(): u32 {
        let best: u32 = 0;
        for (c of _.compounds.items) {
            const s = c.specificity();
            if (s > best) best = s;
        }
        return best;
    }

    pub fn text(): []const u8 {
        return _.raw;
    }
}

fn parseStateName(name: []const u8): StateKind? {
    if (eqlIgnoreCase(name, "selected")) return StateKind.Selected;
    if (eqlIgnoreCase(name, "unselected")) return StateKind.Unselected;
    if (eqlIgnoreCase(name, "selectable")) return StateKind.Selectable;
    if (eqlIgnoreCase(name, "unselectable")) return StateKind.Unselectable;
    if (eqlIgnoreCase(name, "locked")) return StateKind.Locked;
    if (eqlIgnoreCase(name, "unlocked")) return StateKind.Unlocked;
    if (eqlIgnoreCase(name, "grabbable")) return StateKind.Grabbable;
    if (eqlIgnoreCase(name, "ungrabbable")) return StateKind.Ungrabbable;
    if (eqlIgnoreCase(name, "grabbed")) return StateKind.Grabbed;
    if (eqlIgnoreCase(name, "free")) return StateKind.Free;
    if (eqlIgnoreCase(name, "active")) return StateKind.Active;
    if (eqlIgnoreCase(name, "inactive")) return StateKind.Inactive;
    if (eqlIgnoreCase(name, "visible")) return StateKind.Visible;
    if (eqlIgnoreCase(name, "hidden")) return StateKind.Hidden;
    if (eqlIgnoreCase(name, "displayed")) return StateKind.Displayed;
    if (eqlIgnoreCase(name, "transparent")) return StateKind.Transparent;
    if (eqlIgnoreCase(name, "parent")) return StateKind.Parent;
    if (eqlIgnoreCase(name, "childless")) return StateKind.Childless;
    if (eqlIgnoreCase(name, "child")) return StateKind.Child;
    if (eqlIgnoreCase(name, "nonorphan")) return StateKind.Nonorphan;
    if (eqlIgnoreCase(name, "orphan")) return StateKind.Orphan;
    if (eqlIgnoreCase(name, "compound")) return StateKind.Compound;
    if (eqlIgnoreCase(name, "simple")) return StateKind.Simple;
    if (eqlIgnoreCase(name, "loop")) return StateKind.Loop;
    if (eqlIgnoreCase(name, "directed")) return StateKind.Directed;
    if (eqlIgnoreCase(name, "undirected")) return StateKind.Undirected;
    if (eqlIgnoreCase(name, "animated")) return StateKind.Animated;
    if (eqlIgnoreCase(name, "unanimated")) return StateKind.Unanimated;
    if (eqlIgnoreCase(name, "inside")) return StateKind.Inside;
    if (eqlIgnoreCase(name, "removed")) return StateKind.Removed;
    if (eqlIgnoreCase(name, "pannable")) return StateKind.Pannable;
    if (eqlIgnoreCase(name, "unpannable")) return StateKind.Unpannable;
    if (eqlIgnoreCase(name, "backgrounding")) return StateKind.Backgrounding;
    if (eqlIgnoreCase(name, "nonbackgrounding")) return StateKind.Nonbackgrounding;
    if (eqlIgnoreCase(name, "touch")) return StateKind.Touch;
    return null;
}

fn isIdentChar(ch: u8): bool {
    return isAsciiAlnum(ch) || ch == '_' || ch == '-';
}

struct SelectorParser {
    src: []const u8,
    pos: usize = 0,

    fn eof(): bool {
        return _.pos >= _.src.len;
    }

    fn peek(): u8 {
        if (_.pos >= _.src.len) return 0;
        return _.src[_.pos];
    }

    fn peekAt(offset: usize): u8 {
        if (_.pos + offset >= _.src.len) return 0;
        return _.src[_.pos + offset];
    }

    fn skipSpaces(*_): bool {
        const start = _.pos;
        while (_.pos < _.src.len && isAsciiSpace(_.src[_.pos])) {
            _.pos += 1;
        }
        return _.pos > start;
    }

    fn readIdent(*_): []const u8 {
        const start = _.pos;
        while (_.pos < _.src.len && isIdentChar(_.src[_.pos])) {
            _.pos += 1;
        }
        return _.src[start.._.pos];
    }

    fn readQuotedOrWord(*_, allocator: std.mem.Allocator): !Value {
        * = _.skipSpaces();
        if (_.eof()) return Value.makeNull();
        const ch = _.peek();
        if (ch == '"' || ch == '\'') {
            const quote = ch;
            _.pos += 1;
            let buf = OwnedBytes.init(allocator);
            while (!_.eof()) {
                const c = _.src[_.pos];
                _.pos += 1;
                if (c == '\\' && !_.eof()) {
                    try buf.appendByte(_.src[_.pos]);
                    _.pos += 1;
                } else if (c == quote) {
                    break;
                } else {
                    try buf.appendByte(c);
                }
            }
            const owned = try buf.toOwnedSlice();
            return Value{ tag: @import("./util.cp").ValueTag.Str, strVal: owned };
        }

        const start = _.pos;
        while (!_.eof()) {
            const c = _.peek();
            if (c == ']' || isAsciiSpace(c)) break;
            _.pos += 1;
        }
        const raw = trimAscii(_.src[start.._.pos]);
        if (eqlIgnoreCase(raw, "true")) return Value.makeBool(true);
        if (eqlIgnoreCase(raw, "false")) return Value.makeBool(false);
        if (eqlIgnoreCase(raw, "null")) return Value.makeNull();
        if (num := parseFloatLoose(raw)) {
            return Value.makeFloat(num);
        }
        return try Value.makeStr(allocator, raw);
    }

    fn parseBracketFilter(*_, allocator: std.mem.Allocator): !DataFilter? {
        // Already at '['
        _.pos += 1;
        let isMetadata = false;
        if (!_.eof() && _.peek() == '[') {
            isMetadata = true;
            _.pos += 1;
        }
        * = _.skipSpaces();

        let prefixOp: DataOp? = null;
        if (!_.eof()) {
            const c = _.peek();
            if (c == '!') {
                prefixOp = DataOp.NotExists;
                _.pos += 1;
            } else if (c == '?') {
                prefixOp = DataOp.Truthy;
                _.pos += 1;
            } else if (c == '^') {
                prefixOp = DataOp.Falsy;
                _.pos += 1;
            }
        }
        * = _.skipSpaces();

        // Read attribute path (may contain dots like `a.b`)
        const fieldStart = _.pos;
        while (!_.eof()) {
            const c = _.peek();
            if (isIdentChar(c) || c == '.') {
                _.pos += 1;
            } else {
                break;
            }
        }
        const fieldSlice = _.src[fieldStart.._.pos];
        if (fieldSlice.len == 0) return null;

        * = _.skipSpaces();

        let op = prefixOp orelse DataOp.Exists;
        let caseInsensitive = false;
        let val = Value.makeNull();
        errdefer val.deinit(allocator);

        if (!_.eof() && _.peek() != ']') {
            // Optional case-insensitive `@` prefix before operator
            if (_.peek() == '@') {
                caseInsensitive = true;
                _.pos += 1;
            }
            const c0 = _.peek();
            const c1 = _.peekAt(1);
            const c2 = _.peekAt(2);
            if (c0 == '!' && c1 == '*' && c2 == '=') {
                op = DataOp.NotContains;
                _.pos += 3;
            } else if (c0 == '!' && c1 == '^' && c2 == '=') {
                op = DataOp.NotStartsWith;
                _.pos += 3;
            } else if (c0 == '!' && c1 == '$' && c2 == '=') {
                op = DataOp.NotEndsWith;
                _.pos += 3;
            } else if (c0 == '!' && c1 == '=') {
                op = DataOp.NotEq;
                _.pos += 2;
            } else if (c0 == '>' && c1 == '=') {
                op = DataOp.Gte;
                _.pos += 2;
            } else if (c0 == '<' && c1 == '=') {
                op = DataOp.Lte;
                _.pos += 2;
            } else if (c0 == '*' && c1 == '=') {
                op = DataOp.Contains;
                _.pos += 2;
            } else if (c0 == '^' && c1 == '=') {
                op = DataOp.StartsWith;
                _.pos += 2;
            } else if (c0 == '$' && c1 == '=') {
                op = DataOp.EndsWith;
                _.pos += 2;
            } else if (c0 == '=') {
                op = DataOp.Eq;
                _.pos += 1;
            } else if (c0 == '>') {
                op = DataOp.Gt;
                _.pos += 1;
            } else if (c0 == '<') {
                op = DataOp.Lt;
                _.pos += 1;
            }
            val = try _.readQuotedOrWord(allocator);
            * = _.skipSpaces();
        }

        if (!_.eof() && _.peek() == ']') _.pos += 1;
        if (isMetadata && !_.eof() && _.peek() == ']') _.pos += 1;

        const fieldCopy = try unsafe { allocator.dupe(u8, fieldSlice) };
        return DataFilter{
            field: fieldCopy,
            op: op,
            value: val,
            caseInsensitive: caseInsensitive,
            isMetadata: isMetadata,
        };
    }

    fn parseSimple(*_, allocator: std.mem.Allocator): !SimpleSelector {
        let seg = SimpleSelector{
            ids: ManagedVec<IdFilter>.init(allocator),
            classes: ManagedVec<ClassFilter>.init(allocator),
            states: ManagedVec<StateFilter>.init(allocator),
            dataFilters: ManagedVec<DataFilter>.init(allocator),
        };
        errdefer seg.deinit(allocator);

        if (!_.eof() && _.peek() == '$') {
            seg.isSubject = true;
            _.pos += 1;
        }

        // Optional group token: node, edge, *
        if (!_.eof()) {
            const c = _.peek();
            if (c == '*') {
                seg.group = GroupFilter.Any;
                _.pos += 1;
            } else if (isIdentChar(c)) {
                const save = _.pos;
                const word = _.readIdent();
                if (eqlIgnoreCase(word, "node")) {
                    seg.group = GroupFilter.Node;
                } else if (eqlIgnoreCase(word, "edge")) {
                    seg.group = GroupFilter.Edge;
                } else {
                    _.pos = save;
                }
            }
        }

        while (!_.eof()) {
            let negated = false;
            const c = _.peek();
            if (c == '!' && (_.peekAt(1) == '.' || _.peekAt(1) == '#' || _.peekAt(1) == ':')) {
                negated = true;
                _.pos += 1;
            }
            const cur = _.peek();
            if (cur == '#') {
                _.pos += 1;
                const idStart = _.pos;
                while (!_.eof()) {
                    const ic = _.peek();
                    if (isAsciiSpace(ic) || ic == ',' || ic == '>' || ic == '.' || ic == ':' || ic == '[' || ic == '#') break;
                    _.pos += 1;
                }
                const idSlice = _.src[idStart.._.pos];
                if (idSlice.len > 0) {
                    const copy = try unsafe { allocator.dupe(u8, idSlice) };
                    try seg.ids.push(IdFilter{ id: copy, negated: negated });
                }
            } else if (cur == '.') {
                _.pos += 1;
                const cls = _.readIdent();
                if (cls.len > 0) {
                    const copy = try unsafe { allocator.dupe(u8, cls) };
                    try seg.classes.push(ClassFilter{ name: copy, negated: negated });
                }
            } else if (cur == ':') {
                _.pos += 1;
                const stName = _.readIdent();
                if (st := parseStateName(stName)) {
                    try seg.states.push(StateFilter{ kind: st, negated: negated });
                }
            } else if (cur == '[') {
                if (df := try _.parseBracketFilter(allocator)) {
                    try seg.dataFilters.push(df);
                }
            } else {
                break;
            }
        }
        return seg;
    }
}

/// Parse a Cytoscape selector string into a `Selector` AST.
pub fn parseSelector(allocator: std.mem.Allocator, raw: []const u8): !Selector {
    const trimmed = trimAscii(raw);
    let sel = Selector{
        compounds: ManagedVec<CompoundSelector>.init(allocator),
    };
    errdefer sel.deinit(allocator);
    sel.raw = try unsafe { allocator.dupe(u8, trimmed) };

    if (trimmed.len == 0 || std.mem.eql(u8, trimmed, "*")) {
        sel.isUniversal = true;
        let comp = CompoundSelector{
            segments: ManagedVec<SimpleSelector>.init(allocator),
            combinators: ManagedVec<Combinator>.init(allocator),
        };
        errdefer comp.deinit(allocator);
        try comp.segments.push(SimpleSelector{
            ids: ManagedVec<IdFilter>.init(allocator),
            classes: ManagedVec<ClassFilter>.init(allocator),
            states: ManagedVec<StateFilter>.init(allocator),
            dataFilters: ManagedVec<DataFilter>.init(allocator),
        });
        comp.subjectIndex = 0;
        try sel.compounds.push(comp);
        return sel;
    }

    let parser = SelectorParser{ src: trimmed, pos: 0 };
    while (!parser.eof()) {
        * = parser.skipSpaces();
        if (parser.eof()) break;

        let comp = CompoundSelector{
            segments: ManagedVec<SimpleSelector>.init(allocator),
            combinators: ManagedVec<Combinator>.init(allocator),
        };
        errdefer comp.deinit(allocator);
        let explicitSubject: usize? = null;

        while (!parser.eof()) {
            const before = parser.pos;
            const seg = try parser.parseSimple(allocator);
            if (seg.isSubject) explicitSubject = comp.segments.items.len;
            try comp.segments.push(seg);

            const hadSpace = parser.skipSpaces();
            if (parser.eof() || parser.peek() == ',') {
                break;
            }
            if (parser.peek() == '>') {
                parser.pos += 1;
                * = parser.skipSpaces();
                try comp.combinators.push(Combinator.Child);
            } else if (hadSpace) {
                try comp.combinators.push(Combinator.Descendant);
            } else if (parser.pos == before) {
                // Prevent infinite loop on unrecognized character
                parser.pos += 1;
                sel.isInvalid = true;
                break;
            } else {
                break;
            }
        }

        if (comp.segments.items.len > 0) {
            comp.subjectIndex = explicitSubject orelse (comp.segments.items.len - 1);
            try sel.compounds.push(comp);
        } else {
            comp.deinit(allocator);
        }

        * = parser.skipSpaces();
        if (!parser.eof() && parser.peek() == ',') {
            parser.pos += 1;
        }
    }

    return sel;
}
