// askama/src/template_eval.cp — Template evaluator, filter pipeline dispatcher, Template & TemplateRegistry.
// Ported from crates.io/askama@0.16.1 (`src/lib.rs`, `src/filters/mod.rs`).

import { CpVec } from "cap:collections";
import {
    AskamaError,
    AskamaResult,
    ByteBuf,
    strEq,
    strStartsWith,
    appendStr,
    trimAsciiSlice,
    parseI64Slice,
} from "./error.cp";
import { ValuesStore, ValueKind } from "./values.cp";
import { LoopItem } from "./helpers.cp";
import { EscaperKind, escapeInto } from "./filters_escape.cp";
import {
    truncate,
    truncateWith,
    join,
    center,
    pluralize,
    wordcount,
    linebreaks,
    linebreaksbr,
    paragraphbreaks,
    assignedOrStr,
    uniqueStrs,
    rejectStrs,
} from "./filters_core.cp";
import {
    lower,
    upper,
    capitalize,
    title,
    trim,
    trimStart,
    trimEnd,
    replace,
    reverseStr,
    absI64,
    stripTags,
} from "./filters_alloc.cp";
import {
    indent,
    indentWithPrefix,
    filesizeformat,
    urlencode,
    urlencodeStrict,
    jsonFilter,
    jsonPrettyFilter,
} from "./filters_format.cp";
import {
    NodeKind,
    FilterCall,
    FilterArg,
    AstNode,
    TemplateAst,
    parseTemplate,
} from "./template_parser.cp";

pub struct TemplateConfig {
    escaper: EscaperKind = EscaperKind.Html;
    strict_keys: bool = false;

    pub static fn html(): TemplateConfig {
        return TemplateConfig{ escaper: EscaperKind.Html, strict_keys: false };
    }

    pub static fn text(): TemplateConfig {
        return TemplateConfig{ escaper: EscaperKind.Text, strict_keys: false };
    }

    pub fn withStrictKeys(strict: bool): TemplateConfig {
        return TemplateConfig{ escaper: _.escaper, strict_keys: strict };
    }
}

pub struct PartialEntry {
    name: []const u8 = "";
    source: []const u8 = "";
}

pub struct TemplateRegistry {
    partials: CpVec<PartialEntry> = CpVec<PartialEntry>.new();
    config: TemplateConfig = TemplateConfig.html();

    pub static fn new(): TemplateRegistry {
        return TemplateRegistry{
            partials: CpVec<PartialEntry>.new(),
            config: TemplateConfig.html(),
        };
    }

    pub fn withConfig(*_, cfg: TemplateConfig) {
        _.config = cfg;
    }

    pub fn register(*_, name: []const u8, source: []const u8) {
        let i: usize = 0;
        while (i < _.partials.len) {
            if (strEq(_.partials.at(i).name, name)) {
                _.partials.set(i, PartialEntry{ name: name, source: source });
                return;
            }
            i += 1;
        }
        _.partials.push(PartialEntry{ name: name, source: source });
    }

    pub fn getPartial(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.partials.len) {
            const p = _.partials.at(i);
            if (strEq(p.name, name)) {
                return p.source;
            }
            i += 1;
        }
        return null;
    }

    pub fn render(name: []const u8, values: *ValuesStore): AskamaResult<ByteBuf> {
        if (src := _.getPartial(name)) {
            return renderTemplateInternal(src, values, _.config, _);
        }
        return AskamaResult<ByteBuf>.fail(AskamaError.keyMissing(name));
    }
}

pub struct Template {
    source: []const u8 = "";
    ast: TemplateAst = TemplateAst.new();
    config: TemplateConfig = TemplateConfig.html();

    pub static fn compile(src: []const u8): AskamaResult<Template> {
        return Template.compileWithConfig(src, TemplateConfig.html());
    }

    pub static fn compileWithConfig(src: []const u8, cfg: TemplateConfig): AskamaResult<Template> {
        const ast_res = parseTemplate(src);
        if (!ast_res.ok) {
            return AskamaResult<Template>.fail(ast_res.err);
        }
        return AskamaResult<Template>.success(Template{
            source: src,
            ast: ast_res.value,
            config: cfg,
        });
    }

    pub fn render(values: *ValuesStore): AskamaResult<ByteBuf> {
        const empty_reg = TemplateRegistry.new();
        let out = CpVec<u8>.withCapacity(_.source.len);
        const r = evalNodeList(_.ast, _.ast.root_start, _.ast.root_len, values, _.config, empty_reg, *out);
        if (!r.ok) {
            return AskamaResult<ByteBuf>.fail(r.err);
        }
        return AskamaResult<ByteBuf>.success(out);
    }

    pub fn renderWithRegistry(values: *ValuesStore, reg: TemplateRegistry): AskamaResult<ByteBuf> {
        let out = CpVec<u8>.withCapacity(_.source.len);
        const r = evalNodeList(_.ast, _.ast.root_start, _.ast.root_len, values, _.config, reg, *out);
        if (!r.ok) {
            return AskamaResult<ByteBuf>.fail(r.err);
        }
        return AskamaResult<ByteBuf>.success(out);
    }
}

pub fn renderTemplate(src: []const u8, values: *ValuesStore): AskamaResult<ByteBuf> {
    const empty_reg = TemplateRegistry.new();
    return renderTemplateInternal(src, values, TemplateConfig.html(), empty_reg);
}

pub fn renderTemplateWithConfig(
    src: []const u8,
    values: *ValuesStore,
    cfg: TemplateConfig,
): AskamaResult<ByteBuf> {
    const empty_reg = TemplateRegistry.new();
    return renderTemplateInternal(src, values, cfg, empty_reg);
}

fn renderTemplateInternal(
    src: []const u8,
    values: *ValuesStore,
    cfg: TemplateConfig,
    reg: TemplateRegistry,
): AskamaResult<ByteBuf> {
    const tpl_res = Template.compileWithConfig(src, cfg);
    if (!tpl_res.ok) {
        return AskamaResult<ByteBuf>.fail(tpl_res.err);
    }
    return tpl_res.value.renderWithRegistry(values, reg);
}

fn evalNodeList(
    ast: TemplateAst,
    start: usize,
    len: usize,
    values: *ValuesStore,
    cfg: TemplateConfig,
    reg: TemplateRegistry,
    out: *CpVec<u8>,
): AskamaResult<bool> {
    let i: usize = 0;
    while (i < len) {
        const nid = ast.children.at(start + i);
        const node = ast.nodes.at(nid);
        match (node.kind) {
            NodeKind.Text => appendStr(out, node.text),
            NodeKind.Var => {
                const vres = evalExprWithFilters(ast, node.expr, node.filters_start, node.filters_len, values, cfg.strict_keys);
                if (!vres.ok) {
                    return AskamaResult<bool>.fail(vres.err);
                }
                const val_id = vres.value;
                const vnode = values.get(val_id);
                const rendered = values.displayToString(val_id);
                if (vnode.isSafeStr()) {
                    appendStr(out, rendered.asSlice());
                } else {
                    escapeInto(out, rendered.asSlice(), cfg.escaper);
                }
            },
            NodeKind.Let => {
                const vres = evalExprWithFilters(ast, node.expr, node.filters_start, node.filters_len, values, cfg.strict_keys);
                if (!vres.ok) {
                    return AskamaResult<bool>.fail(vres.err);
                }
                values.setRoot(node.var_name, vres.value);
            },
            NodeKind.If => {
                let bi: usize = 0;
                while (bi < node.branches_len) {
                    const br = ast.branches.at(node.branches_start + bi);
                    let take = br.is_else;
                    if (!take) {
                        const cres = evalCondition(br.cond_expr, values);
                        if (!cres.ok) {
                            return AskamaResult<bool>.fail(cres.err);
                        }
                        take = cres.value;
                    }
                    if (take) {
                        const er = evalNodeList(ast, br.body_start, br.body_len, values, cfg, reg, out);
                        if (!er.ok) {
                            return er;
                        }
                        break;
                    }
                    bi += 1;
                }
            },
            NodeKind.For => {
                const iter_res = evalAtomExpr(node.expr, values, cfg.strict_keys);
                if (!iter_res.ok) {
                    return AskamaResult<bool>.fail(iter_res.err);
                }
                const list_id = iter_res.value;
                const total = values.listLen(list_id);
                let idx: usize = 0;
                while (idx < total) {
                    if (item_id := values.listGet(list_id, idx)) {
                        values.setRoot(node.var_name, item_id);
                        const lp = LoopItem.at(idx, total);
                        const loop_map = buildLoopMap(values, lp);
                        values.setRoot("loop", loop_map);
                        const er = evalNodeList(ast, node.body_start, node.body_len, values, cfg, reg, out);
                        if (!er.ok) {
                            return er;
                        }
                    }
                    idx += 1;
                }
            },
            NodeKind.Include => {
                if (src := reg.getPartial(node.text)) {
                    const inc_res = renderTemplateInternal(src, values, cfg, reg);
                    if (!inc_res.ok) {
                        return AskamaResult<bool>.fail(inc_res.err);
                    }
                    appendStr(out, inc_res.value.asSlice());
                } else {
                    return AskamaResult<bool>.fail(AskamaError.keyMissing(node.text));
                }
            },
        }
        i += 1;
    }
    return AskamaResult<bool>.success(true);
}

fn buildLoopMap(values: *ValuesStore, lp: LoopItem): usize {
    let ks: [6][]const u8 = ["index", "index0", "first", "last", "length", "revindex"];
    let vs: [6]usize = [
        values.addUint(u64(lp.index)),
        values.addUint(u64(lp.index0)),
        values.addBool(lp.first),
        values.addBool(lp.last),
        values.addUint(u64(lp.length)),
        values.addUint(u64(lp.revindex)),
    ];
    return values.addMap(ks[0 .. 6], vs[0 .. 6]);
}

// ============================================================================
// Expression & Condition Evaluator
// ============================================================================

fn evalCondition(raw: []const u8, values: *ValuesStore): AskamaResult<bool> {
    const s = trimAsciiSlice(raw);
    if (strStartsWith(s, "not ")) {
        const inner = evalCondition(s[4 .. s.len], values);
        if (!inner.ok) {
            return inner;
        }
        return AskamaResult<bool>.success(!inner.value);
    }
    if (s.len > 1 && s[0] == '!') {
        const inner = evalCondition(s[1 .. s.len], values);
        if (!inner.ok) {
            return inner;
        }
        return AskamaResult<bool>.success(!inner.value);
    }

    // Binary logical or / ||
    if (pos := findKeywordOp(s, " or ")) {
        const l = evalCondition(s[0 .. pos], values);
        if (!l.ok) {
            return l;
        }
        if (l.value) {
            return AskamaResult<bool>.success(true);
        }
        return evalCondition(s[pos + 4 .. s.len], values);
    }
    if (pos := findKeywordOp(s, " and ")) {
        const l = evalCondition(s[0 .. pos], values);
        if (!l.ok) {
            return l;
        }
        if (!l.value) {
            return AskamaResult<bool>.success(false);
        }
        return evalCondition(s[pos + 5 .. s.len], values);
    }

    // Comparison operators ==, !=, <=, >=, <, >
    if (pos := findKeywordOp(s, "==")) {
        const l = evalAtomExpr(s[0 .. pos], values, false);
        const r = evalAtomExpr(s[pos + 2 .. s.len], values, false);
        if (!l.ok) {
            return AskamaResult<bool>.fail(l.err);
        }
        if (!r.ok) {
            return AskamaResult<bool>.fail(r.err);
        }
        return AskamaResult<bool>.success(values.equalValues(l.value, r.value));
    }
    if (pos := findKeywordOp(s, "!=")) {
        const l = evalAtomExpr(s[0 .. pos], values, false);
        const r = evalAtomExpr(s[pos + 2 .. s.len], values, false);
        if (!l.ok) {
            return AskamaResult<bool>.fail(l.err);
        }
        if (!r.ok) {
            return AskamaResult<bool>.fail(r.err);
        }
        return AskamaResult<bool>.success(!values.equalValues(l.value, r.value));
    }
    if (pos := findKeywordOp(s, "<=")) {
        return evalIntCmp(s[0 .. pos], s[pos + 2 .. s.len], values, 1);
    }
    if (pos := findKeywordOp(s, ">=")) {
        return evalIntCmp(s[0 .. pos], s[pos + 2 .. s.len], values, 2);
    }
    if (pos := findKeywordOp(s, "<")) {
        return evalIntCmp(s[0 .. pos], s[pos + 1 .. s.len], values, 3);
    }
    if (pos := findKeywordOp(s, ">")) {
        return evalIntCmp(s[0 .. pos], s[pos + 1 .. s.len], values, 4);
    }

    const vres = evalAtomExpr(s, values, false);
    if (!vres.ok) {
        return AskamaResult<bool>.fail(vres.err);
    }
    return AskamaResult<bool>.success(values.get(vres.value).isTruthy());
}

fn evalIntCmp(lhs: []const u8, rhs: []const u8, values: *ValuesStore, op: u8): AskamaResult<bool> {
    const l = evalAtomExpr(lhs, values, false);
    const r = evalAtomExpr(rhs, values, false);
    if (!l.ok) {
        return AskamaResult<bool>.fail(l.err);
    }
    if (!r.ok) {
        return AskamaResult<bool>.fail(r.err);
    }
    if (li := values.asI64(l.value)) {
        if (ri := values.asI64(r.value)) {
            if (op == 1) {
                return AskamaResult<bool>.success(li <= ri);
            }
            if (op == 2) {
                return AskamaResult<bool>.success(li >= ri);
            }
            if (op == 3) {
                return AskamaResult<bool>.success(li < ri);
            }
            return AskamaResult<bool>.success(li > ri);
        }
    }
    return AskamaResult<bool>.success(false);
}

fn findKeywordOp(s: []const u8, op: []const u8): usize? {
    let in_str: u8 = 0;
    let i: usize = 0;
    while (i + op.len <= s.len) {
        const c = s[i];
        if (in_str != 0) {
            if (c == '\\' && i + 1 < s.len) {
                i += 2;
                continue;
            }
            if (c == in_str) {
                in_str = 0;
            }
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            in_str = c;
            i += 1;
            continue;
        }
        if (strEq(s[i .. i + op.len], op)) {
            return i;
        }
        i += 1;
    }
    return null;
}

fn evalAtomExpr(raw: []const u8, values: *ValuesStore, strict: bool): AskamaResult<usize> {
    const s = trimAsciiSlice(raw);
    if (s.len == 0) {
        return AskamaResult<usize>.success(values.addNull());
    }
    if (s.len >= 2 && ((s[0] == '"' && s[s.len - 1] == '"') || (s[0] == '\'' && s[s.len - 1] == '\''))) {
        return AskamaResult<usize>.success(values.addStr(s[1 .. s.len - 1]));
    }
    if (strEq(s, "true")) {
        return AskamaResult<usize>.success(values.addBool(true));
    }
    if (strEq(s, "false")) {
        return AskamaResult<usize>.success(values.addBool(false));
    }
    if (strEq(s, "null") || strEq(s, "none")) {
        return AskamaResult<usize>.success(values.addNull());
    }
    if (iv := parseI64Slice(s)) {
        return AskamaResult<usize>.success(values.addInt(iv));
    }
    if (id := values.resolvePath(s)) {
        return AskamaResult<usize>.success(id);
    }
    if (strict) {
        return AskamaResult<usize>.fail(AskamaError.keyMissing(s));
    }
    return AskamaResult<usize>.success(values.addNull());
}

fn evalExprWithFilters(
    ast: TemplateAst,
    base_expr: []const u8,
    f_start: usize,
    f_len: usize,
    values: *ValuesStore,
    strict: bool,
): AskamaResult<usize> {
    const base_res = evalAtomExpr(base_expr, values, strict);
    if (!base_res.ok) {
        return base_res;
    }
    let cur_id = base_res.value;
    let i: usize = 0;
    while (i < f_len) {
        const fc = ast.filters.at(f_start + i);
        const f_res = applyFilter(ast, fc, cur_id, values);
        if (!f_res.ok) {
            return f_res;
        }
        cur_id = f_res.value;
        i += 1;
    }
    return AskamaResult<usize>.success(cur_id);
}

fn applyFilter(
    ast: TemplateAst,
    fc: FilterCall,
    val_id: usize,
    values: *ValuesStore,
): AskamaResult<usize> {
    const fname = fc.name;
    if (strEq(fname, "safe")) {
        const rendered = values.displayToString(val_id);
        return AskamaResult<usize>.success(values.addSafeStr(rendered.asSlice()));
    }
    if (strEq(fname, "upper") || strEq(fname, "uppercase")) {
        const rendered = values.displayToString(val_id);
        const u = upper(rendered.asSlice());
        return AskamaResult<usize>.success(values.addStr(u.asSlice()));
    }
    if (strEq(fname, "lower") || strEq(fname, "lowercase")) {
        const rendered = values.displayToString(val_id);
        const l = lower(rendered.asSlice());
        return AskamaResult<usize>.success(values.addStr(l.asSlice()));
    }
    if (strEq(fname, "capitalize")) {
        const rendered = values.displayToString(val_id);
        const c = capitalize(rendered.asSlice());
        return AskamaResult<usize>.success(values.addStr(c.asSlice()));
    }
    if (strEq(fname, "title")) {
        const rendered = values.displayToString(val_id);
        const t = title(rendered.asSlice());
        return AskamaResult<usize>.success(values.addStr(t.asSlice()));
    }
    if (strEq(fname, "trim")) {
        const rendered = values.displayToString(val_id);
        return AskamaResult<usize>.success(values.addStr(trim(rendered.asSlice())));
    }
    if (strEq(fname, "reverse")) {
        const rendered = values.displayToString(val_id);
        const r = reverseStr(rendered.asSlice());
        return AskamaResult<usize>.success(values.addStr(r.asSlice()));
    }
    if (strEq(fname, "wordcount")) {
        const rendered = values.displayToString(val_id);
        return AskamaResult<usize>.success(values.addUint(u64(wordcount(rendered.asSlice()))));
    }
    if (strEq(fname, "length") || strEq(fname, "len")) {
        const n = values.get(val_id);
        if (n.isList() || n.isMap()) {
            return AskamaResult<usize>.success(values.addUint(u64(n.len)));
        }
        const rendered = values.displayToString(val_id);
        return AskamaResult<usize>.success(values.addUint(u64(rendered.len)));
    }
    if (strEq(fname, "truncate")) {
        if (fc.args_len < 1) {
            return AskamaResult<usize>.fail(AskamaError.invalidFilterArgs(fname));
        }
        const a0 = ast.filter_args.at(fc.args_start);
        const rendered = values.displayToString(val_id);
        const limit = if (a0.int_val > 0) usize(a0.int_val) else 0;
        if (fc.args_len >= 2) {
            const a1 = ast.filter_args.at(fc.args_start + 1);
            const t = truncateWith(rendered.asSlice(), limit, a1.str_val);
            return AskamaResult<usize>.success(values.addStr(t.asSlice()));
        }
        const t = truncate(rendered.asSlice(), limit);
        return AskamaResult<usize>.success(values.addStr(t.asSlice()));
    }
    if (strEq(fname, "center")) {
        if (fc.args_len < 1) {
            return AskamaResult<usize>.fail(AskamaError.invalidFilterArgs(fname));
        }
        const a0 = ast.filter_args.at(fc.args_start);
        const width = if (a0.int_val > 0) usize(a0.int_val) else 0;
        const rendered = values.displayToString(val_id);
        const c = center(rendered.asSlice(), width);
        return AskamaResult<usize>.success(values.addStr(c.asSlice()));
    }
    if (strEq(fname, "replace")) {
        if (fc.args_len < 2) {
            return AskamaResult<usize>.fail(AskamaError.invalidFilterArgs(fname));
        }
        const a0 = ast.filter_args.at(fc.args_start);
        const a1 = ast.filter_args.at(fc.args_start + 1);
        const rendered = values.displayToString(val_id);
        const r = replace(rendered.asSlice(), a0.str_val, a1.str_val);
        return AskamaResult<usize>.success(values.addStr(r.asSlice()));
    }
    if (strEq(fname, "indent")) {
        if (fc.args_len < 1) {
            return AskamaResult<usize>.fail(AskamaError.invalidFilterArgs(fname));
        }
        const a0 = ast.filter_args.at(fc.args_start);
        const first = if (fc.args_len >= 2) ast.filter_args.at(fc.args_start + 1).bool_val else false;
        const blank = if (fc.args_len >= 3) ast.filter_args.at(fc.args_start + 2).bool_val else false;
        const rendered = values.displayToString(val_id);
        if (a0.is_str) {
            const ind = indentWithPrefix(rendered.asSlice(), a0.str_val, first, blank);
            return AskamaResult<usize>.success(values.addStr(ind.asSlice()));
        }
        const w = if (a0.int_val > 0) usize(a0.int_val) else 0;
        const ind = indent(rendered.asSlice(), w, first, blank);
        return AskamaResult<usize>.success(values.addStr(ind.asSlice()));
    }
    if (strEq(fname, "filesizeformat")) {
        const prec: u8 = if (fc.args_len >= 1) u8(ast.filter_args.at(fc.args_start).int_val) else 2;
        const bytes = values.asU64(val_id) ?? 0;
        const fs = filesizeformat(bytes, prec);
        return AskamaResult<usize>.success(values.addSafeStr(fs.asSlice()));
    }
    if (strEq(fname, "urlencode")) {
        const rendered = values.displayToString(val_id);
        const u = urlencode(rendered.asSlice());
        return AskamaResult<usize>.success(values.addSafeStr(u.asSlice()));
    }
    if (strEq(fname, "urlencode_strict")) {
        const rendered = values.displayToString(val_id);
        const u = urlencodeStrict(rendered.asSlice());
        return AskamaResult<usize>.success(values.addSafeStr(u.asSlice()));
    }
    if (strEq(fname, "json")) {
        const j = jsonFilter(values.*, val_id);
        return AskamaResult<usize>.success(values.addSafeStr(j.asSlice()));
    }
    if (strEq(fname, "json_pretty")) {
        const ind = if (fc.args_len >= 1) ast.filter_args.at(fc.args_start).str_val else "  ";
        const j = jsonPrettyFilter(values.*, val_id, ind);
        return AskamaResult<usize>.success(values.addSafeStr(j.asSlice()));
    }
    if (strEq(fname, "linebreaks")) {
        const rendered = values.displayToString(val_id);
        const lb = linebreaks(rendered.asSlice());
        return AskamaResult<usize>.success(values.addSafeStr(lb.asSlice()));
    }
    if (strEq(fname, "linebreaksbr")) {
        const rendered = values.displayToString(val_id);
        const lb = linebreaksbr(rendered.asSlice());
        return AskamaResult<usize>.success(values.addSafeStr(lb.asSlice()));
    }
    if (strEq(fname, "paragraphbreaks")) {
        const rendered = values.displayToString(val_id);
        const pb = paragraphbreaks(rendered.asSlice());
        return AskamaResult<usize>.success(values.addSafeStr(pb.asSlice()));
    }
    if (strEq(fname, "pluralize")) {
        const cnt = values.asI64(val_id) ?? 0;
        const sing = if (fc.args_len >= 1) ast.filter_args.at(fc.args_start).str_val else "";
        const plur = if (fc.args_len >= 2) ast.filter_args.at(fc.args_start + 1).str_val else "s";
        return AskamaResult<usize>.success(values.addStr(pluralize(cnt, sing, plur)));
    }
    if (strEq(fname, "abs")) {
        const v = values.asI64(val_id) ?? 0;
        return AskamaResult<usize>.success(values.addInt(absI64(v)));
    }
    if (strEq(fname, "default") || strEq(fname, "assigned_or")) {
        if (fc.args_len < 1) {
            return AskamaResult<usize>.fail(AskamaError.invalidFilterArgs(fname));
        }
        const n = values.get(val_id);
        if (!n.isNull() && n.isTruthy()) {
            return AskamaResult<usize>.success(val_id);
        }
        const a0 = ast.filter_args.at(fc.args_start);
        if (a0.is_int) {
            return AskamaResult<usize>.success(values.addInt(a0.int_val));
        }
        if (a0.is_bool) {
            return AskamaResult<usize>.success(values.addBool(a0.bool_val));
        }
        return AskamaResult<usize>.success(values.addStr(a0.str_val));
    }
    if (strEq(fname, "join")) {
        const sep = if (fc.args_len >= 1) ast.filter_args.at(fc.args_start).str_val else "";
        const n = values.get(val_id);
        if (!n.isList()) {
            return AskamaResult<usize>.success(val_id);
        }
        let out = CpVec<u8>.new();
        let idx: usize = 0;
        while (idx < n.len) {
            if (idx > 0) {
                appendStr(*out, sep);
            }
            if (cid := values.listGet(val_id, idx)) {
                values.displayInto(cid, *out);
            }
            idx += 1;
        }
        return AskamaResult<usize>.success(values.addStr(out.asSlice()));
    }
    if (strEq(fname, "striptags")) {
        const rendered = values.displayToString(val_id);
        const st = stripTags(rendered.asSlice());
        return AskamaResult<usize>.success(values.addStr(st.asSlice()));
    }
    return AskamaResult<usize>.fail(AskamaError.unknownFilter(fname));
}
