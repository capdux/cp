// `npm query` CSS-style dependency selector parser and tree evaluator.
// Ported from npm@12.2.3 (lib/commands/query.js, @npmcli/arborist querySelectorAll).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    trimAscii,
    eqlIgnoreCase,
} from "./types.cp";
import { satisfies } from "./semver_util.cp";
import { ArboristTree, ArboristNode, MAX_TREE_NODES } from "./arborist.cp";

pub const MAX_SELECTOR_TERMS: usize = 16;

pub enum SelectorKind {
    universal,
    id_name,
    class_dep,
    pseudo,
    attr,
}

pub enum AttrOp {
    exists,
    eq,
    prefix,
    suffix,
    contains,
}

pub struct SelectorTerm {
    pub kind: SelectorKind = .universal,
    pub negated: bool = false,
    pub key: SmallStr = SmallStr{},
    pub value: MedStr = MedStr{},
    pub attr_op: AttrOp = .exists,
}

pub struct ParsedSelector {
    pub terms: [MAX_SELECTOR_TERMS]SelectorTerm = std.mem.zeroes([MAX_SELECTOR_TERMS]SelectorTerm),
    pub count: usize = 0,
    pub valid: bool = false,

    pub fn addTerm(*_, term: SelectorTerm): bool {
        if (_.count >= MAX_SELECTOR_TERMS) return false;
        _.terms[_.count] = term;
        _.count += 1;
        return true;
    }
}

pub struct QueryResult {
    pub node_ids: [MAX_TREE_NODES]usize = std.mem.zeroes([MAX_TREE_NODES]usize),
    pub count: usize = 0,
    pub valid: bool = true,
    pub error_msg: MedStr = MedStr{},

    pub fn add(*_, id: usize) {
        if (_.count < MAX_TREE_NODES) {
            _.node_ids[_.count] = id;
            _.count += 1;
        }
    }
}

/// Parses a CSS-style npm query selector (e.g. `.prod`, `#lodash`, `:root`, `:private`, `:semver(^4.0.0)`, `[license=MIT]`, `:not(.dev)`).
pub fn parseQuerySelector(raw: []const u8): ParsedSelector {
    const s = trimAscii(raw);
    let sel = ParsedSelector{};
    if (s.len == 0) return sel;

    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len and (s[i] == ' ' or s[i] == '\t' or s[i] == ',' or s[i] == '>')) i += 1;
        if (i >= s.len) break;

        const c = s[i];
        if (c == '*') {
            let t = SelectorTerm{ .kind = .universal };
            * = sel.addTerm(t);
            i += 1;
        } else if (c == '#') {
            i += 1;
            const start = i;
            while (i < s.len and !isSelStop(s[i])) i += 1;
            if (i == start) return sel;
            let t = SelectorTerm{ .kind = .id_name };
            t.value.set(s[start..i]);
            * = sel.addTerm(t);
        } else if (c == '.') {
            i += 1;
            const start = i;
            while (i < s.len and !isSelStop(s[i])) i += 1;
            if (i == start) return sel;
            let t = SelectorTerm{ .kind = .class_dep };
            t.key.set(s[start..i]);
            * = sel.addTerm(t);
        } else if (c == ':') {
            i += 1;
            const start = i;
            while (i < s.len and !isSelStop(s[i]) and s[i] != '(') i += 1;
            if (i == start) return sel;
            const pname = s[start..i];
            let arg: []const u8 = "";
            if (i < s.len and s[i] == '(') {
                i += 1;
                const astart = i;
                let depth: usize = 1;
                while (i < s.len and depth > 0) {
                    if (s[i] == '(') depth += 1;
                    if (s[i] == ')') depth -= 1;
                    if (depth > 0) i += 1;
                }
                arg = trimAscii(s[astart..i]);
                if (i < s.len and s[i] == ')') i += 1;
            }
            if (std.mem.eql(u8, pname, "not") and arg.len > 0) {
                const inner = parseQuerySelector(arg);
                if (!inner.valid or inner.count == 0) return sel;
                let nt = inner.terms[0];
                nt.negated = !nt.negated;
                * = sel.addTerm(nt);
            } else {
                let t = SelectorTerm{ .kind = .pseudo };
                t.key.set(pname);
                t.value.set(stripOptionalQuotes(arg));
                * = sel.addTerm(t);
            }
        } else if (c == '[') {
            i += 1;
            const kstart = i;
            while (i < s.len and s[i] != ']' and s[i] != '=' and s[i] != '^' and s[i] != '$' and s[i] != '*') i += 1;
            const attr_key = trimAscii(s[kstart..i]);
            if (attr_key.len == 0) return sel;
            let t = SelectorTerm{ .kind = .attr };
            t.key.set(attr_key);
            if (i < s.len and s[i] == ']') {
                t.attr_op = .exists;
                i += 1;
            } else {
                if (i + 1 < s.len and s[i] == '^' and s[i + 1] == '=') {
                    t.attr_op = .prefix;
                    i += 2;
                } else if (i + 1 < s.len and s[i] == '$' and s[i + 1] == '=') {
                    t.attr_op = .suffix;
                    i += 2;
                } else if (i + 1 < s.len and s[i] == '*' and s[i + 1] == '=') {
                    t.attr_op = .contains;
                    i += 2;
                } else if (i < s.len and s[i] == '=') {
                    t.attr_op = .eq;
                    i += 1;
                } else {
                    return sel;
                }
                const vstart = i;
                while (i < s.len and s[i] != ']') i += 1;
                t.value.set(stripOptionalQuotes(trimAscii(s[vstart..i])));
                if (i < s.len and s[i] == ']') i += 1;
            }
            * = sel.addTerm(t);
        } else {
            return sel;
        }
    }

    sel.valid = sel.count > 0;
    return sel;
}

fn isSelStop(c: u8): bool {
    return c == ' ' or c == '\t' or c == '.' or c == '#' or c == ':' or c == '[' or c == ']' or c == ',' or c == '>' or c == ')';
}

fn stripOptionalQuotes(s: []const u8): []const u8 {
    if (s.len >= 2 and ((s[0] == '"' and s[s.len - 1] == '"') or (s[0] == '\'' and s[s.len - 1] == '\''))) {
        return s[1 .. s.len - 1];
    }
    return s;
}

fn matchSingleTerm(node: ArboristNode, term: SelectorTerm): bool {
    let matched = false;
    switch (term.kind) {
        .universal => matched = true,
        .id_name => matched = node.name.eql(term.value.slice()),
        .class_dep => {
            const cls = term.key.slice();
            if (std.mem.eql(u8, cls, "prod")) matched = node.isProd() and !node.is_root;
            else if (std.mem.eql(u8, cls, "dev")) matched = node.is_dev;
            else if (std.mem.eql(u8, cls, "optional")) matched = node.is_optional;
            else if (std.mem.eql(u8, cls, "peer")) matched = node.is_peer;
            else if (std.mem.eql(u8, cls, "bundled")) matched = node.is_bundled;
            else if (std.mem.eql(u8, cls, "workspace")) matched = node.is_workspace;
            else if (std.mem.eql(u8, cls, "extraneous")) matched = node.is_extraneous;
            else if (std.mem.eql(u8, cls, "overridden")) matched = node.is_overridden;
        },
        .pseudo => {
            const p = term.key.slice();
            if (std.mem.eql(u8, p, "root") or std.mem.eql(u8, p, "scope")) matched = node.is_root;
            else if (std.mem.eql(u8, p, "private")) matched = node.is_private;
            else if (std.mem.eql(u8, p, "link")) matched = node.is_link;
            else if (std.mem.eql(u8, p, "deprecated")) matched = !node.deprecated.isEmpty();
            else if (std.mem.eql(u8, p, "semver")) matched = satisfies(node.version.slice(), term.value.slice());
            else if (std.mem.eql(u8, p, "scripts")) matched = node.has_install_script;
        },
        .attr => {
            const actual = getNodeAttr(node, term.key.slice());
            switch (term.attr_op) {
                .exists => matched = actual.len > 0,
                .eq => matched = std.mem.eql(u8, actual, term.value.slice()),
                .prefix => matched = std.mem.startsWith(u8, actual, term.value.slice()),
                .suffix => matched = std.mem.endsWith(u8, actual, term.value.slice()),
                .contains => matched = std.mem.indexOf(u8, actual, term.value.slice()) != null,
            }
        },
    }
    return if (term.negated) !matched else matched;
}

fn getNodeAttr(node: ArboristNode, key: []const u8): []const u8 {
    if (std.mem.eql(u8, key, "name")) return node.name.slice();
    if (std.mem.eql(u8, key, "version")) return node.version.slice();
    if (std.mem.eql(u8, key, "license")) return node.license.slice();
    if (std.mem.eql(u8, key, "location")) return node.location.slice();
    if (std.mem.eql(u8, key, "resolved")) return node.resolved.slice();
    if (std.mem.eql(u8, key, "integrity")) return node.integrity.slice();
    if (std.mem.eql(u8, key, "deprecated")) return node.deprecated.slice();
    return "";
}

/// Evaluates a parsed selector against all nodes in an `ArboristTree`.
pub fn executeQuery(tree: ArboristTree, selector_str: []const u8): QueryResult {
    let res = QueryResult{};
    const sel = parseQuerySelector(selector_str);
    if (!sel.valid) {
        res.valid = false;
        res.error_msg.set("Invalid npm query selector syntax");
        return res;
    }

    let i: usize = 0;
    while (i < tree.node_count) {
        const node = tree.nodes[i];
        let all_ok = true;
        let t: usize = 0;
        while (t < sel.count) {
            if (!matchSingleTerm(node, sel.terms[t])) {
                all_ok = false;
                break;
            }
            t += 1;
        }
        if (all_ok) res.add(i);
        i += 1;
    }
    return res;
}

/// Formats query matches as a JSON array of package objects.
pub fn formatQueryJson(tree: ArboristTree, qres: QueryResult, out: *HugeStr) {
    out.clear();
    out.appendByte('[');
    let i: usize = 0;
    while (i < qres.count) {
        if (i > 0) out.appendByte(',');
        const n = tree.nodes[qres.node_ids[i]];
        out.append("{\"name\":\"");
        out.append(n.name.slice());
        out.append("\",\"version\":\"");
        out.append(n.version.slice());
        out.append("\",\"location\":\"");
        out.append(n.location.slice());
        out.append("\"}");
        i += 1;
    }
    out.appendByte(']');
}
