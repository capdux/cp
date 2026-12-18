// askama/src/template_parser.cp — Jinja2/Askama template lexer and AST parser.
// Supports {{ expr | filter(args) }}, {% if/elif/else/endif %}, {% for x in xs %},
// {% let/set x = expr %}, {% include "name" %}, {# comments #}, and {{- / -}} whitespace control.

import { CpVec } from "cap:collections";
import {
    AskamaError,
    AskamaResult,
    strEq,
    strStartsWith,
    isAsciiWhitespace,
    trimAsciiSlice,
    parseI64Slice,
} from "./error.cp";

pub enum TplTokenKind {
    Text,
    VarTag,
    BlockTag,
    Comment,
}

pub struct TplToken {
    kind: TplTokenKind = TplTokenKind.Text;
    content: []const u8 = "";
    trim_left: bool = false;
    trim_right: bool = false;
    pos: usize = 0;
}

pub type TplTokenList = CpVec<TplToken>;

pub fn tokenizeTemplate(src: []const u8): AskamaResult<TplTokenList> {
    let tokens = CpVec<TplToken>.new();
    let i: usize = 0;
    let text_start: usize = 0;

    while (i < src.len) {
        if (i + 1 < src.len && src[i] == '{' && (src[i + 1] == '{' || src[i + 1] == '%' || src[i + 1] == '#')) {
            if (i > text_start) {
                tokens.push(TplToken{
                    kind: TplTokenKind.Text,
                    content: src[text_start .. i],
                    trim_left: false,
                    trim_right: false,
                    pos: text_start,
                });
            }
            const tag_start = i;
            const kind_ch = src[i + 1];
            i += 2;
            let trim_l = false;
            if (i < src.len && src[i] == '-') {
                trim_l = true;
                i += 1;
            }
            const inner_start = i;
            let close_ch: u8 = '}';
            if (kind_ch == '%') {
                close_ch = '%';
            } else if (kind_ch == '#') {
                close_ch = '#';
            }

            let found = false;
            let inner_end: usize = i;
            let trim_r = false;
            let in_str: u8 = 0;
            while (i + 1 < src.len) {
                const c = src[i];
                if (kind_ch != '#') {
                    if (in_str != 0) {
                        if (c == '\\' && i + 1 < src.len) {
                            i += 2;
                            continue;
                        }
                        if (c == in_str) {
                            in_str = 0;
                        }
                        i += 1;
                        continue;
                    } else if (c == '"' || c == '\'') {
                        in_str = c;
                        i += 1;
                        continue;
                    }
                }
                if (c == '-' && i + 2 < src.len && src[i + 1] == close_ch && src[i + 2] == '}') {
                    inner_end = i;
                    trim_r = true;
                    i += 3;
                    found = true;
                    break;
                }
                if (c == close_ch && src[i + 1] == '}') {
                    inner_end = i;
                    i += 2;
                    found = true;
                    break;
                }
                i += 1;
            }
            if (!found) {
                return AskamaResult<TplTokenList>.fail(AskamaError.unclosedTag(tag_start));
            }
            let tkind = TplTokenKind.VarTag;
            if (kind_ch == '%') {
                tkind = TplTokenKind.BlockTag;
            } else if (kind_ch == '#') {
                tkind = TplTokenKind.Comment;
            }
            tokens.push(TplToken{
                kind: tkind,
                content: trimAsciiSlice(src[inner_start .. inner_end]),
                trim_left: trim_l,
                trim_right: trim_r,
                pos: tag_start,
            });
            text_start = i;
        } else {
            i += 1;
        }
    }

    if (text_start < src.len) {
        tokens.push(TplToken{
            kind: TplTokenKind.Text,
            content: src[text_start .. src.len],
            trim_left: false,
            trim_right: false,
            pos: text_start,
        });
    }

    // Apply whitespace trimming from {{- / -}} and {%- / -%}
    let ti: usize = 0;
    while (ti < tokens.len) {
        const tok = tokens.at(ti);
        if (tok.kind != TplTokenKind.Text) {
            if (tok.trim_left && ti > 0) {
                let prev = tokens.at(ti - 1);
                if (prev.kind == TplTokenKind.Text) {
                    prev.content = trimRightWs(prev.content);
                    tokens.set(ti - 1, prev);
                }
            }
            if (tok.trim_right && ti + 1 < tokens.len) {
                let next = tokens.at(ti + 1);
                if (next.kind == TplTokenKind.Text) {
                    next.content = trimLeftWs(next.content);
                    tokens.set(ti + 1, next);
                }
            }
        }
        ti += 1;
    }

    return AskamaResult<TplTokenList>.success(tokens);
}

fn trimLeftWs(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isAsciiWhitespace(s[i])) {
        i += 1;
    }
    return s[i .. s.len];
}

fn trimRightWs(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[0 .. end];
}

// ============================================================================
// AST Representation (Arena-backed Nodes + Filter Calls)
// ============================================================================

pub enum NodeKind {
    Text,
    Var,
    If,
    For,
    Let,
    Include,
}

pub struct FilterArg {
    is_str: bool = false;
    is_int: bool = false;
    is_bool: bool = false;
    str_val: []const u8 = "";
    int_val: i64 = 0;
    bool_val: bool = false;
}

pub struct FilterCall {
    name: []const u8 = "";
    args_start: usize = 0;
    args_len: usize = 0;
}

pub struct CondBranch {
    cond_expr: []const u8 = "";
    body_start: usize = 0;
    body_len: usize = 0;
    is_else: bool = false;
}

pub struct AstNode {
    kind: NodeKind = NodeKind.Text;
    // Text / Var / Let / Include payload
    text: []const u8 = "";
    // Var / Let expression
    expr: []const u8 = "";
    filters_start: usize = 0;
    filters_len: usize = 0;
    // For loop: var_name in iter_expr, body in children[body_start..body_start+body_len]
    var_name: []const u8 = "";
    body_start: usize = 0;
    body_len: usize = 0;
    // If: branches in branches[branches_start..branches_start+branches_len]
    branches_start: usize = 0;
    branches_len: usize = 0;
}

pub struct TemplateAst {
    nodes: CpVec<AstNode> = CpVec<AstNode>.new();
    children: CpVec<usize> = CpVec<usize>.new();
    branches: CpVec<CondBranch> = CpVec<CondBranch>.new();
    filters: CpVec<FilterCall> = CpVec<FilterCall>.new();
    filter_args: CpVec<FilterArg> = CpVec<FilterArg>.new();
    root_start: usize = 0;
    root_len: usize = 0;

    pub static fn new(): TemplateAst {
        return TemplateAst{
            nodes: CpVec<AstNode>.new(),
            children: CpVec<usize>.new(),
            branches: CpVec<CondBranch>.new(),
            filters: CpVec<FilterCall>.new(),
            filter_args: CpVec<FilterArg>.new(),
            root_start: 0,
            root_len: 0,
        };
    }

    pub fn addNode(*_, n: AstNode): usize {
        const id = _.nodes.len;
        _.nodes.push(n);
        return id;
    }

    pub fn addChildren(*_, ids: []const usize): [usize, usize] {
        const start = _.children.len;
        let i: usize = 0;
        while (i < ids.len) {
            _.children.push(ids[i]);
            i += 1;
        }
        return [start, ids.len];
    }

    pub fn addBranches(*_, bs: []const CondBranch): [usize, usize] {
        const start = _.branches.len;
        let i: usize = 0;
        while (i < bs.len) {
            _.branches.push(bs[i]);
            i += 1;
        }
        return [start, bs.len];
    }

    pub fn parseFilterPipeline(*_, raw_expr: []const u8): [ []const u8, usize, usize ] {
        // Split top-level `|` outside quotes and parentheses
        let segments = CpVec<[]const u8>.new();
        let seg_start: usize = 0;
        let paren_depth: usize = 0;
        let in_str: u8 = 0;
        let i: usize = 0;
        while (i < raw_expr.len) {
            const c = raw_expr[i];
            if (in_str != 0) {
                if (c == '\\' && i + 1 < raw_expr.len) {
                    i += 2;
                    continue;
                }
                if (c == in_str) {
                    in_str = 0;
                }
            } else {
                if (c == '"' || c == '\'') {
                    in_str = c;
                } else if (c == '(') {
                    paren_depth += 1;
                } else if (c == ')' && paren_depth > 0) {
                    paren_depth -= 1;
                } else if (c == '|' && paren_depth == 0) {
                    // Skip `||`
                    if (i + 1 < raw_expr.len && raw_expr[i + 1] == '|') {
                        i += 2;
                        continue;
                    }
                    segments.push(trimAsciiSlice(raw_expr[seg_start .. i]));
                    seg_start = i + 1;
                }
            }
            i += 1;
        }
        segments.push(trimAsciiSlice(raw_expr[seg_start .. raw_expr.len]));

        const base_expr = segments.at(0);
        if (segments.len <= 1) {
            return [base_expr, 0, 0];
        }
        const f_start = _.filters.len;
        let si: usize = 1;
        while (si < segments.len) {
            const fcall = _.parseSingleFilter(segments.at(si));
            _.filters.push(fcall);
            si += 1;
        }
        return [base_expr, f_start, segments.len - 1];
    }

    fn parseSingleFilter(*_, seg: []const u8): FilterCall {
        const s = trimAsciiSlice(seg);
        let lp: usize = s.len;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == '(') {
                lp = i;
                break;
            }
            i += 1;
        }
        if (lp == s.len) {
            return FilterCall{ name: s, args_start: 0, args_len: 0 };
        }
        const fname = trimAsciiSlice(s[0 .. lp]);
        let rp = s.len;
        if (s.len > 0 && s[s.len - 1] == ')') {
            rp = s.len - 1;
        }
        const args_slice = trimAsciiSlice(s[lp + 1 .. rp]);
        if (args_slice.len == 0) {
            return FilterCall{ name: fname, args_start: 0, args_len: 0 };
        }
        const a_start = _.filter_args.len;
        let count: usize = 0;
        let a_seg_start: usize = 0;
        let in_str: u8 = 0;
        let k: usize = 0;
        while (k <= args_slice.len) {
            let split_here = false;
            if (k == args_slice.len) {
                split_here = true;
            } else {
                const c = args_slice[k];
                if (in_str != 0) {
                    if (c == '\\' && k + 1 < args_slice.len) {
                        k += 2;
                        continue;
                    }
                    if (c == in_str) {
                        in_str = 0;
                    }
                } else {
                    if (c == '"' || c == '\'') {
                        in_str = c;
                    } else if (c == ',') {
                        split_here = true;
                    }
                }
            }
            if (split_here) {
                const raw_arg = trimAsciiSlice(args_slice[a_seg_start .. k]);
                if (raw_arg.len > 0) {
                    _.filter_args.push(parseFilterArg(raw_arg));
                    count += 1;
                }
                a_seg_start = k + 1;
            }
            k += 1;
        }
        return FilterCall{ name: fname, args_start: a_start, args_len: count };
    }
}

fn parseFilterArg(raw: []const u8): FilterArg {
    if (raw.len >= 2 && ((raw[0] == '"' && raw[raw.len - 1] == '"') || (raw[0] == '\'' && raw[raw.len - 1] == '\''))) {
        return FilterArg{
            is_str: true,
            str_val: raw[1 .. raw.len - 1],
        };
    }
    if (strEq(raw, "true")) {
        return FilterArg{ is_bool: true, bool_val: true };
    }
    if (strEq(raw, "false")) {
        return FilterArg{ is_bool: true, bool_val: false };
    }
    if (iv := parseI64Slice(raw)) {
        return FilterArg{ is_int: true, int_val: iv };
    }
    return FilterArg{ is_str: true, str_val: raw };
}

// ============================================================================
// Recursive-Descent Template Block Parser
// ============================================================================

struct ParserState {
    tokens: []const TplToken = [];
    pos: usize = 0;
}

pub fn parseTemplate(src: []const u8): AskamaResult<TemplateAst> {
    const tok_res = tokenizeTemplate(src);
    if (!tok_res.ok) {
        return AskamaResult<TemplateAst>.fail(tok_res.err);
    }
    let ast = TemplateAst.new();
    let st = ParserState{ tokens: tok_res.value.asSlice(), pos: 0 };
    const body_res = parseBlock(*ast, *st, "");
    if (!body_res.ok) {
        return AskamaResult<TemplateAst>.fail(body_res.err);
    }
    const [rs, rl] = ast.addChildren(body_res.value.asSlice());
    ast.root_start = rs;
    ast.root_len = rl;
    return AskamaResult<TemplateAst>.success(ast);
}

type NodeIdList = CpVec<usize>;

fn parseBlock(ast: *TemplateAst, st: *ParserState, stop_tag: []const u8): AskamaResult<NodeIdList> {
    let nodes = CpVec<usize>.new();
    while (st.pos < st.tokens.len) {
        const tok = st.tokens[st.pos];
        if (tok.kind == TplTokenKind.Comment) {
            st.pos += 1;
            continue;
        }
        if (tok.kind == TplTokenKind.Text) {
            st.pos += 1;
            if (tok.content.len > 0) {
                nodes.push(ast.addNode(AstNode{
                    kind: NodeKind.Text,
                    text: tok.content,
                }));
            }
            continue;
        }
        if (tok.kind == TplTokenKind.VarTag) {
            st.pos += 1;
            const [base_expr, fs, fl] = ast.parseFilterPipeline(tok.content);
            nodes.push(ast.addNode(AstNode{
                kind: NodeKind.Var,
                expr: base_expr,
                filters_start: fs,
                filters_len: fl,
            }));
            continue;
        }
        // BlockTag
        const content = tok.content;
        if (stop_tag.len > 0) {
            if (strEq(stop_tag, "endif") && (strEq(content, "endif") || strEq(content, "else") || strStartsWith(content, "elif ") || strStartsWith(content, "else if "))) {
                return AskamaResult<NodeIdList>.success(nodes);
            }
            if (strEq(stop_tag, "endfor") && strEq(content, "endfor")) {
                return AskamaResult<NodeIdList>.success(nodes);
            }
        }
        if (strStartsWith(content, "if ")) {
            const if_res = parseIfNode(ast, st);
            if (!if_res.ok) {
                return AskamaResult<NodeIdList>.fail(if_res.err);
            }
            nodes.push(if_res.value);
            continue;
        }
        if (strStartsWith(content, "for ")) {
            const for_res = parseForNode(ast, st);
            if (!for_res.ok) {
                return AskamaResult<NodeIdList>.fail(for_res.err);
            }
            nodes.push(for_res.value);
            continue;
        }
        if (strStartsWith(content, "let ") || strStartsWith(content, "set ")) {
            st.pos += 1;
            const rest = trimAsciiSlice(content[4 .. content.len]);
            let eq_pos: usize = rest.len;
            let k: usize = 0;
            while (k < rest.len) {
                if (rest[k] == '=') {
                    eq_pos = k;
                    break;
                }
                k += 1;
            }
            if (eq_pos == rest.len) {
                return AskamaResult<NodeIdList>.fail(AskamaError.parseError("expected '=' in let/set", tok.pos));
            }
            const vname = trimAsciiSlice(rest[0 .. eq_pos]);
            const rhs = trimAsciiSlice(rest[eq_pos + 1 .. rest.len]);
            const [base_expr, fs, fl] = ast.parseFilterPipeline(rhs);
            nodes.push(ast.addNode(AstNode{
                kind: NodeKind.Let,
                var_name: vname,
                expr: base_expr,
                filters_start: fs,
                filters_len: fl,
            }));
            continue;
        }
        if (strStartsWith(content, "include ")) {
            st.pos += 1;
            const raw_name = trimAsciiSlice(content[8 .. content.len]);
            let inc_name = raw_name;
            if (raw_name.len >= 2 && ((raw_name[0] == '"' && raw_name[raw_name.len - 1] == '"') || (raw_name[0] == '\'' && raw_name[raw_name.len - 1] == '\''))) {
                inc_name = raw_name[1 .. raw_name.len - 1];
            }
            nodes.push(ast.addNode(AstNode{
                kind: NodeKind.Include,
                text: inc_name,
            }));
            continue;
        }
        return AskamaResult<NodeIdList>.fail(AskamaError.unexpectedTag(content, tok.pos));
    }
    if (stop_tag.len > 0) {
        return AskamaResult<NodeIdList>.fail(AskamaError.parseError("missing closing block tag", 0));
    }
    return AskamaResult<NodeIdList>.success(nodes);
}

fn parseIfNode(ast: *TemplateAst, st: *ParserState): AskamaResult<usize> {
    let branches = CpVec<CondBranch>.new();
    const first_tok = st.tokens[st.pos];
    const first_cond = trimAsciiSlice(first_tok.content[3 .. first_tok.content.len]);
    st.pos += 1;

    const b0 = parseBlock(ast, st, "endif");
    if (!b0.ok) {
        return AskamaResult<usize>.fail(b0.err);
    }
    const [s0, l0] = ast.addChildren(b0.value.asSlice());
    branches.push(CondBranch{
        cond_expr: first_cond,
        body_start: s0,
        body_len: l0,
        is_else: false,
    });

    while (st.pos < st.tokens.len) {
        const tok = st.tokens[st.pos];
        const c = tok.content;
        if (strEq(c, "endif")) {
            st.pos += 1;
            const [bs, bl] = ast.addBranches(branches.asSlice());
            const nid = ast.addNode(AstNode{
                kind: NodeKind.If,
                branches_start: bs,
                branches_len: bl,
            });
            return AskamaResult<usize>.success(nid);
        }
        if (strStartsWith(c, "elif ") || strStartsWith(c, "else if ")) {
            const offset: usize = if (strStartsWith(c, "elif ")) 5 else 8;
            const cond = trimAsciiSlice(c[offset .. c.len]);
            st.pos += 1;
            const bi = parseBlock(ast, st, "endif");
            if (!bi.ok) {
                return AskamaResult<usize>.fail(bi.err);
            }
            const [si, li] = ast.addChildren(bi.value.asSlice());
            branches.push(CondBranch{
                cond_expr: cond,
                body_start: si,
                body_len: li,
                is_else: false,
            });
            continue;
        }
        if (strEq(c, "else")) {
            st.pos += 1;
            const be = parseBlock(ast, st, "endif");
            if (!be.ok) {
                return AskamaResult<usize>.fail(be.err);
            }
            const [se, le] = ast.addChildren(be.value.asSlice());
            branches.push(CondBranch{
                cond_expr: "",
                body_start: se,
                body_len: le,
                is_else: true,
            });
            continue;
        }
        return AskamaResult<usize>.fail(AskamaError.unexpectedTag(c, tok.pos));
    }
    return AskamaResult<usize>.fail(AskamaError.parseError("unclosed if block", first_tok.pos));
}

fn parseForNode(ast: *TemplateAst, st: *ParserState): AskamaResult<usize> {
    const first_tok = st.tokens[st.pos];
    const rest = trimAsciiSlice(first_tok.content[4 .. first_tok.content.len]);
    st.pos += 1;

    // Split "<var> in <expr>"
    let in_pos: usize = rest.len;
    let i: usize = 0;
    while (i + 4 <= rest.len) {
        if (strEq(rest[i .. i + 4], " in ")) {
            in_pos = i;
            break;
        }
        i += 1;
    }
    if (in_pos == rest.len) {
        return AskamaResult<usize>.fail(AskamaError.parseError("expected 'in' in for loop", first_tok.pos));
    }
    const vname = trimAsciiSlice(rest[0 .. in_pos]);
    const iter_expr = trimAsciiSlice(rest[in_pos + 4 .. rest.len]);

    const body_res = parseBlock(ast, st, "endfor");
    if (!body_res.ok) {
        return AskamaResult<usize>.fail(body_res.err);
    }
    if (st.pos >= st.tokens.len || !strEq(st.tokens[st.pos].content, "endfor")) {
        return AskamaResult<usize>.fail(AskamaError.parseError("unclosed for block", first_tok.pos));
    }
    st.pos += 1;
    const [bs, bl] = ast.addChildren(body_res.value.asSlice());
    const nid = ast.addNode(AstNode{
        kind: NodeKind.For,
        var_name: vname,
        expr: iter_expr,
        body_start: bs,
        body_len: bl,
    });
    return AskamaResult<usize>.success(nid);
}
