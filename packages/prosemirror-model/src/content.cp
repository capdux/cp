import { ModelError } from "./attrs.cp";
const std = @import("std");

pub struct MatchEdge {
    pub type_name: []u8 = "",
    pub next_state: usize = 0,
}

pub struct ContentState {
    pub valid_end: bool = false,
    pub edges: std.ArrayList(MatchEdge) = std.ArrayList(MatchEdge).empty,

    pub static fn init(valid_end: bool): ContentState {
        return ContentState{
            valid_end: valid_end,
            edges: std.ArrayList(MatchEdge).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.edges.items.len) {
            const idx = @as(usize, @intCast(i));
            if (_.edges.items[idx].type_name.len > 0) {
                allocator.free(_.edges.items[idx].type_name);
            }
        }
        _.edges.deinit(allocator);
    }
}

pub struct TypeGroupEntry {
    pub name: []const u8 = "",
    pub members: []const []const u8 = [],
    pub is_text: bool = false,
    pub is_inline: bool = false,
    pub has_required_attrs: bool = false,
}

pub struct ContentAutomaton {
    pub states: std.ArrayList(ContentState) = std.ArrayList(ContentState).empty,
    pub inline_content: bool = false,

    pub static fn init(): ContentAutomaton {
        return ContentAutomaton{
            states: std.ArrayList(ContentState).empty,
            inline_content: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.states.items.len) {
            _.states.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.states.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !ContentAutomaton {
        let out = ContentAutomaton.init();
        errdefer out.deinit(allocator);
        out.inline_content = _.inline_content;
        for (st of _.states.items) {
            let nst = ContentState.init(st.valid_end);
            errdefer nst.deinit(allocator);
            for (e of st.edges.items) {
                try nst.edges.append(allocator, MatchEdge{
                    type_name: try allocator.dupe(u8, e.type_name),
                    next_state: e.next_state,
                });
            }
            try out.states.append(allocator, nst);
        }
        return out;
    }

    pub static fn startMatch(automaton: *const ContentAutomaton): ContentMatch {
        return ContentMatch{
            automaton: automaton,
            state_idx: 0,
        };
    }

    pub static fn parse(
        allocator: std.mem.Allocator,
        expr: []const u8,
        groups: []const TypeGroupEntry,
    ): !ContentAutomaton {
        const trimmed = std.mem.trim(u8, expr, " \t\r\n");
        if (trimmed.len == 0) {
            let dfa = ContentAutomaton.init();
            try dfa.states.append(allocator, ContentState.init(true));
            return dfa;
        }
        let parser = ExprParser.init(allocator, trimmed, groups);
        defer parser.deinit();
        const root = try parser.parseChoice();
        if (parser.peekToken() != null) {
            return ModelError.InvalidSyntax;
        }
        let nfa = NfaBuilder.init(allocator);
        defer nfa.deinit();
        const accept = try nfa.compile(&parser, root, 0);
        let dfa = try dfaFromNfa(allocator, &nfa, accept);
        // Determine inline_content from_pos edges
        for (st of dfa.states.items) {
            for (e of st.edges.items) {
                if (isInlineTypeName(e.type_name, groups)) {
                    dfa.inline_content = true;
                    break;
                }
            }
            if (dfa.inline_content) break;
        }
        return dfa;
    }
}

fn isInlineTypeName(name: []const u8, groups: []const TypeGroupEntry): bool {
    if (std.mem.eql(u8, name, "text")) return true;
    for (g of groups) {
        if (std.mem.eql(u8, g.name, name)) {
            return g.is_inline || g.is_text;
        }
    }
    return false;
}

pub struct ContentMatch {
    pub automaton: *const ContentAutomaton,
    pub state_idx: usize = 0,

    pub fn validEnd(): bool {
        if (_.state_idx >= _.automaton.states.items.len) return false;
        return _.automaton.states.items[_.state_idx].valid_end;
    }

    pub fn inlineContent(): bool {
        return _.automaton.inline_content;
    }

    pub fn edgeCount(): usize {
        if (_.state_idx >= _.automaton.states.items.len) return 0;
        return _.automaton.states.items[_.state_idx].edges.items.len;
    }

    pub fn edgeTypeName(idx: usize): ([]const u8)? {
        if (_.state_idx >= _.automaton.states.items.len) return null;
        const edges = _.automaton.states.items[_.state_idx].edges.items;
        if (idx >= edges.len) return null;
        return edges[idx].type_name;
    }

    pub fn edgeNext(idx: usize): ContentMatch? {
        if (_.state_idx >= _.automaton.states.items.len) return null;
        const edges = _.automaton.states.items[_.state_idx].edges.items;
        if (idx >= edges.len) return null;
        return ContentMatch{
            automaton: _.automaton,
            state_idx: edges[idx].next_state,
        };
    }

    pub fn matchType(type_name: []const u8): ContentMatch? {
        if (_.state_idx >= _.automaton.states.items.len) return null;
        const edges = _.automaton.states.items[_.state_idx].edges.items;
        for (e of edges) {
            if (std.mem.eql(u8, e.type_name, type_name)) {
                return ContentMatch{
                    automaton: _.automaton,
                    state_idx: e.next_state,
                };
            }
        }
        return null;
    }

    pub fn matchTypeSequence(type_names: []const []const u8): ContentMatch? {
        let cur = ContentMatch{ automaton: _.automaton, state_idx: _.state_idx };
        for (name of type_names) {
            cur = cur.matchType(name) orelse return null;
        }
        return cur;
    }

    pub fn defaultType(): ([]const u8)? {
        if (_.state_idx >= _.automaton.states.items.len) return null;
        const edges = _.automaton.states.items[_.state_idx].edges.items;
        for (e of edges) {
            if (!std.mem.eql(u8, e.type_name, "text")) {
                return e.type_name;
            }
        }
        return null;
    }

    pub fn compatible(other: ContentMatch): bool {
        if (_.state_idx >= _.automaton.states.items.len) return false;
        if (other.state_idx >= other.automaton.states.items.len) return false;
        const a_edges = _.automaton.states.items[_.state_idx].edges.items;
        const b_edges = other.automaton.states.items[other.state_idx].edges.items;
        for (ea of a_edges) {
            for (eb of b_edges) {
                if (std.mem.eql(u8, ea.type_name, eb.type_name)) return true;
            }
        }
        return false;
    }

    /// Find shortest sequence of node type names needed to fill before matching `after_types`
    /// and optionally reaching a valid end state.
    pub fn fillBeforeTypes(
        allocator: std.mem.Allocator,
        after_types: []const []const u8,
        to_end: bool,
    ): !([][]u8)? {
        let seen = std.ArrayList(usize).empty;
        defer seen.deinit(allocator);
        let acc = std.ArrayList([]const u8).empty;
        defer acc.deinit(allocator);

        if (try _.searchFill(allocator, _.state_idx, after_types, to_end, &seen, &acc)) {
            let res = try allocator.alloc([]u8, acc.items.len);
            for (i of 0..acc.items.len) {
                const idx = @as(usize, @intCast(i));
                res[idx] = try allocator.dupe(u8, acc.items[idx]);
            }
            return res;
        }
        return null;
    }

    fn searchFill(
        allocator: std.mem.Allocator,
        state: usize,
        after_types: []const []const u8,
        to_end: bool,
        seen: *std.ArrayList(usize),
        acc: *std.ArrayList([]const u8),
    ): !bool {
        const cur = ContentMatch{ automaton: _.automaton, state_idx: state };
        if (after_match := cur.matchTypeSequence(after_types)) {
            if (!to_end || after_match.validEnd()) {
                return true;
            }
        }
        for (s of seen.items) {
            if (s == state) return false;
        }
        try seen.append(allocator, state);

        if (state >= _.automaton.states.items.len) return false;
        const edges = _.automaton.states.items[state].edges.items;
        for (e of edges) {
            if (std.mem.eql(u8, e.type_name, "text")) continue;
            try acc.append(allocator, e.type_name);
            if (try _.searchFill(allocator, e.next_state, after_types, to_end, seen, acc)) {
                return true;
            }
            * = acc.pop();
        }
        return false;
    }
}

// ============================================================================
// Content Expression Parser -> AST -> NFA -> DFA
// ============================================================================

enum ExprKind {
    Choice,
    Seq,
    Plus,
    Star,
    Opt,
    Range,
    Name,
}

struct ExprNode {
    kind: ExprKind,
    children: std.ArrayList(usize) = std.ArrayList(usize).empty,
    name: []const u8 = "",
    min_count: usize = 0,
    max_count: i64 = -1,
}

struct ExprParser {
    allocator: std.mem.Allocator,
    tokens: std.ArrayList([]const u8),
    pos: usize,
    nodes: std.ArrayList(ExprNode),
    groups: []const TypeGroupEntry,

    static fn init(allocator: std.mem.Allocator, input: []const u8, groups: []const TypeGroupEntry): ExprParser {
        let p = ExprParser{
            allocator: allocator,
            tokens: std.ArrayList([]const u8).empty,
            pos: 0,
            nodes: std.ArrayList(ExprNode).empty,
            groups: groups,
        };
        p.tokenize(input) catch {};
        return p;
    }

    fn deinit(*_) {
        _.tokens.deinit(_.allocator);
        for (i of 0.._.nodes.items.len) {
            _.nodes.items[@as(usize, @intCast(i))].children.deinit(_.allocator);
        }
        _.nodes.deinit(_.allocator);
    }

    fn tokenize(*_, input: []const u8): !void {
        let i: usize = 0;
        while (i < input.len) {
            const c = input[i];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                i += 1;
                continue;
            }
            if (c == '(' || c == ')' || c == '|' || c == '+' || c == '*' || c == '?' || c == '{' || c == '}' || c == ',') {
                try _.tokens.append(_.allocator, input[i .. i + 1]);
                i += 1;
                continue;
            }
            const start = i;
            while (i < input.len) {
                const ch = input[i];
                if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' ||
                    ch == '(' || ch == ')' || ch == '|' || ch == '+' || ch == '*' || ch == '?' || ch == '{' || ch == '}' || ch == ',')
                {
                    break;
                }
                i += 1;
            }
            try _.tokens.append(_.allocator, input[start..i]);
        }
    }

    fn peekToken(): ([]const u8)? {
        if (_.pos >= _.tokens.items.len) return null;
        return _.tokens.items[_.pos];
    }

    fn eat(*_, tok: []const u8): bool {
        if (t := _.peekToken()) {
            if (std.mem.eql(u8, t, tok)) {
                _.pos += 1;
                return true;
            }
        }
        return false;
    }

    fn addNode(*_, node: ExprNode): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(_.allocator, node);
        return id;
    }

    fn parseChoice(*_): !usize {
        let exprs = std.ArrayList(usize).empty;
        errdefer exprs.deinit(_.allocator);
        while (true) {
            try exprs.append(_.allocator, try _.parseSeq());
            if (!_.eat("|")) break;
        }
        if (exprs.items.len == 1) {
            const single = exprs.items[0];
            exprs.deinit(_.allocator);
            return single;
        }
        return try _.addNode(ExprNode{ kind: ExprKind.Choice, children: exprs });
    }

    fn parseSeq(*_): !usize {
        let exprs = std.ArrayList(usize).empty;
        errdefer exprs.deinit(_.allocator);
        while (true) {
            const next = _.peekToken();
            if (next == null) break;
            if (std.mem.eql(u8, next.?, "|") || std.mem.eql(u8, next.?, ")")) break;
            try exprs.append(_.allocator, try _.parseSubscript());
        }
        if (exprs.items.len == 1) {
            const single = exprs.items[0];
            exprs.deinit(_.allocator);
            return single;
        }
        return try _.addNode(ExprNode{ kind: ExprKind.Seq, children: exprs });
    }

    fn parseSubscript(*_): !usize {
        let expr = try _.parseAtom();
        while (true) {
            if (_.eat("+")) {
                let ch = std.ArrayList(usize).empty;
                try ch.append(_.allocator, expr);
                expr = try _.addNode(ExprNode{ kind: ExprKind.Plus, children: ch });
            } else if (_.eat("*")) {
                let ch = std.ArrayList(usize).empty;
                try ch.append(_.allocator, expr);
                expr = try _.addNode(ExprNode{ kind: ExprKind.Star, children: ch });
            } else if (_.eat("?")) {
                let ch = std.ArrayList(usize).empty;
                try ch.append(_.allocator, expr);
                expr = try _.addNode(ExprNode{ kind: ExprKind.Opt, children: ch });
            } else if (_.eat("{")) {
                expr = try _.parseRange(expr);
            } else {
                break;
            }
        }
        return expr;
    }

    fn parseRange(*_, inner: usize): !usize {
        const min_tok = _.peekToken() orelse return ModelError.InvalidSyntax;
        _.pos += 1;
        const min_val = std.fmt.parseInt(usize, min_tok, 10) catch return ModelError.InvalidSyntax;
        let max_val: i64 = @as(i64, @intCast(min_val));
        if (_.eat(",")) {
            if (t := _.peekToken()) {
                if (!std.mem.eql(u8, t, "}")) {
                    _.pos += 1;
                    max_val = std.fmt.parseInt(i64, t, 10) catch return ModelError.InvalidSyntax;
                } else {
                    max_val = -1;
                }
            } else {
                return ModelError.InvalidSyntax;
            }
        }
        if (!_.eat("}")) return ModelError.InvalidSyntax;
        let ch = std.ArrayList(usize).empty;
        try ch.append(_.allocator, inner);
        return try _.addNode(ExprNode{
            kind: ExprKind.Range,
            children: ch,
            min_count: min_val,
            max_count: max_val,
        });
    }

    fn parseAtom(*_): !usize {
        if (_.eat("(")) {
            const inner = try _.parseChoice();
            if (!_.eat(")")) return ModelError.InvalidSyntax;
            return inner;
        }
        const tok = _.peekToken() orelse return ModelError.InvalidSyntax;
        _.pos += 1;
        // Resolve group if present
        for (g of _.groups) {
            if (std.mem.eql(u8, g.name, tok) && g.members.len > 0) {
                if (g.members.len == 1) {
                    return try _.addNode(ExprNode{ kind: ExprKind.Name, name: g.members[0] });
                }
                let ch = std.ArrayList(usize).empty;
                errdefer ch.deinit(_.allocator);
                for (m of g.members) {
                    try ch.append(_.allocator, try _.addNode(ExprNode{ kind: ExprKind.Name, name: m }));
                }
                return try _.addNode(ExprNode{ kind: ExprKind.Choice, children: ch });
            }
        }
        return try _.addNode(ExprNode{ kind: ExprKind.Name, name: tok });
    }
}

struct NfaEdge {
    term: ([]const u8)? = null,
    to: usize = 0,
}

struct NfaBuilder {
    allocator: std.mem.Allocator,
    states: std.ArrayList(std.ArrayList(NfaEdge)),

    static fn init(allocator: std.mem.Allocator): NfaBuilder {
        let b = NfaBuilder{
            allocator: allocator,
            states: std.ArrayList(std.ArrayList(NfaEdge)).empty,
        };
        b.states.append(allocator, std.ArrayList(NfaEdge).empty) catch {};
        return b;
    }

    fn deinit(*_) {
        for (i of 0.._.states.items.len) {
            _.states.items[@as(usize, @intCast(i))].deinit(_.allocator);
        }
        _.states.deinit(_.allocator);
    }

    fn newState(*_): !usize {
        const id = _.states.items.len;
        try _.states.append(_.allocator, std.ArrayList(NfaEdge).empty);
        return id;
    }

    fn connect(*_, from_pos: usize, to: usize, term: ([]const u8)?): !void {
        try _.states.items[from_pos].append(_.allocator, NfaEdge{ term: term, to: to });
    }

    fn compile(*_, parser: *const ExprParser, expr_id: usize, from_pos: usize): !usize {
        const node = parser.nodes.items[expr_id];
        switch (node.kind) {
            .Choice => {
                const out = try _.newState();
                for (ch of node.children.items) {
                    const end = try _.compile(parser, ch, from_pos);
                    try _.connect(end, out, null);
                }
                return out;
            }
            .Seq => {
                let cur = from_pos;
                for (ch of node.children.items) {
                    cur = try _.compile(parser, ch, cur);
                }
                return cur;
            }
            .Star => {
                const loop = try _.newState();
                try _.connect(from_pos, loop, null);
                const end = try _.compile(parser, node.children.items[0], loop);
                try _.connect(end, loop, null);
                return loop;
            }
            .Plus => {
                const loop = try _.newState();
                const first = try _.compile(parser, node.children.items[0], from_pos);
                try _.connect(first, loop, null);
                const again = try _.compile(parser, node.children.items[0], loop);
                try _.connect(again, loop, null);
                return loop;
            }
            .Opt => {
                const end = try _.compile(parser, node.children.items[0], from_pos);
                try _.connect(from_pos, end, null);
                return end;
            }
            .Range => {
                let cur = from_pos;
                const inner = node.children.items[0];
                for (i of 0..node.min_count) {
                    * = i;
                    cur = try _.compile(parser, inner, cur);
                }
                if (node.max_count < 0) {
                    const loop = try _.newState();
                    try _.connect(cur, loop, null);
                    const end = try _.compile(parser, inner, loop);
                    try _.connect(end, loop, null);
                    return loop;
                } else {
                    const extra = @as(usize, @intCast(node.max_count)) - node.min_count;
                    if (extra == 0) return cur;
                    const out = try _.newState();
                    try _.connect(cur, out, null);
                    for (j of 0..extra) {
                        * = j;
                        cur = try _.compile(parser, inner, cur);
                        try _.connect(cur, out, null);
                    }
                    return out;
                }
            }
            .Name => {
                const out = try _.newState();
                try _.connect(from_pos, out, node.name);
                return out;
            }
        }
    }
}

fn epsilonClosure(allocator: std.mem.Allocator, nfa: *const NfaBuilder, seeds: []const usize): ![]usize {
    let set = std.ArrayList(usize).empty;
    errdefer set.deinit(allocator);
    let stack = std.ArrayList(usize).empty;
    defer stack.deinit(allocator);

    for (s of seeds) {
        if (!containsUsize(set.items, s)) {
            try set.append(allocator, s);
            try stack.append(allocator, s);
        }
    }
    while (stack.items.len > 0) {
        const cur = stack.pop().?;
        for (e of nfa.states.items[cur].items) {
            if (e.term == null) {
                if (!containsUsize(set.items, e.to)) {
                    try set.append(allocator, e.to);
                    try stack.append(allocator, e.to);
                }
            }
        }
    }
    // Sort for canonical key comparison
    sortUsizeSlice(set.items);
    return try set.toOwnedSlice(allocator);
}

fn containsUsize(slice: []const usize, val: usize): bool {
    for (v of slice) {
        if (v == val) return true;
    }
    return false;
}

fn sortUsizeSlice(slice: []usize) {
    let i: usize = 1;
    while (i < slice.len) {
        const key = slice[i];
        let j = i;
        while (j > 0 && slice[j - 1] > key) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
        i += 1;
    }
}

fn equalUsizeSlices(a: []const usize, b: []const usize): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        const idx = @as(usize, @intCast(i));
        if (a[idx] != b[idx]) return false;
    }
    return true;
}

fn dfaFromNfa(allocator: std.mem.Allocator, nfa: *const NfaBuilder, accept_state: usize): !ContentAutomaton {
    let dfa = ContentAutomaton.init();
    errdefer dfa.deinit(allocator);

    let dfa_sets = std.ArrayList([]usize).empty;
    defer {
        for (s of dfa_sets.items) allocator.free(s);
        dfa_sets.deinit(allocator);
    }

    const start_seed: [1]usize = [0];
    const start_set = try epsilonClosure(allocator, nfa, &start_seed);
    try dfa_sets.append(allocator, start_set);
    try dfa.states.append(allocator, ContentState.init(containsUsize(start_set, accept_state)));

    let cursor: usize = 0;
    while (cursor < dfa_sets.items.len) {
        const cur_set = dfa_sets.items[cursor];
        // Gather distinct edge labels from_pos cur_set
        let labels = std.ArrayList([]const u8).empty;
        defer labels.deinit(allocator);
        for (st of cur_set) {
            for (e of nfa.states.items[st].items) {
                if (t := e.term) {
                    let found = false;
                    for (l of labels.items) {
                        if (std.mem.eql(u8, l, t)) {
                            found = true;
                            break;
                        }
                    }
                    if (!found) try labels.append(allocator, t);
                }
            }
        }

        for (label of labels.items) {
            let targets = std.ArrayList(usize).empty;
            defer targets.deinit(allocator);
            for (st of cur_set) {
                for (e of nfa.states.items[st].items) {
                    if (t := e.term) {
                        if (std.mem.eql(u8, t, label)) {
                            try targets.append(allocator, e.to);
                        }
                    }
                }
            }
            const next_set = try epsilonClosure(allocator, nfa, targets.items);
            let target_idx: usize? = null;
            for (i of 0..dfa_sets.items.len) {
                const idx = @as(usize, @intCast(i));
                if (equalUsizeSlices(dfa_sets.items[idx], next_set)) {
                    target_idx = idx;
                    break;
                }
            }
            if (tid := target_idx) {
                allocator.free(next_set);
                try dfa.states.items[cursor].edges.append(allocator, MatchEdge{
                    type_name: try allocator.dupe(u8, label),
                    next_state: tid,
                });
            } else {
                const new_id = dfa_sets.items.len;
                try dfa_sets.append(allocator, next_set);
                try dfa.states.append(allocator, ContentState.init(containsUsize(next_set, accept_state)));
                try dfa.states.items[cursor].edges.append(allocator, MatchEdge{
                    type_name: try allocator.dupe(u8, label),
                    next_state: new_id,
                });
            }
        }
        cursor += 1;
    }

    return dfa;
}
