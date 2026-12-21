// packages/fontconfig-parser/src/parser.cp — Fontconfig XML parser & `FontConfig` document accumulator
// 1:1 port of crates.io/fontconfig-parser@0.5.9 `src/parser.rs` & `src/types/document.rs`

import { trim } from "cap:ascii";
import { XmlParser, XmlDocument, XmlNode, XmlNodeKind } from "cap:xml";
import { ParseError, ParseErrorKind } from "./error.cp";
import { Constant } from "./constant.cp";
import { PropertyKind } from "./property.cp";
import {
    IntOrRange,
    ListOp,
    UnaryOp,
    BinaryOp,
    TernaryOp,
    PropertyTarget,
    Value,
    Expression,
    Property,
} from "./value.cp";
import {
    Alias,
    Config,
    DirPrefix,
    Dir,
    CacheDir,
    Include,
    RemapDir,
    DirData,
    RemapDirData,
    FontMatchKind,
    FontMatch,
    SelectFont,
    MatchTarget,
    TestTarget,
    TestCompare,
    TestQual,
    TestRule,
    EditBinding,
    EditMode,
    EditRule,
    MatchRule,
    ConfigPartKind,
    ConfigPart,
} from "./types.cp";

const std = @import("std");

/// Result of parsing a single XML Fontconfig document into `ConfigPart` items.
pub struct ParsePartsResult {
    ok: bool = false;
    err: ParseError = ParseError.ok();
    parts: []const ConfigPart = [];
    arena: (*std.heap.ArenaAllocator)? = null;
    parent_alloc: std.mem.Allocator? = null;

    pub fn deinit(*_) {
        if (a := _.arena) {
            a.deinit();
            if (p := _.parent_alloc) {
                p.destroy(a);
            }
            _.arena = null;
            _.parent_alloc = null;
        }
        _.parts = [];
    }
}

/// Strips `<!DOCTYPE ...>` declarations before passing XML to `cap:xml` (`XmlParser.parse`),
/// matching `roxmltree::ParsingOptions { allow_dtd: true }`.
fn stripDoctype(alloc: std.mem.Allocator, xml: []const u8): ![]const u8 {
    const marker = "<!DOCTYPE";
    if (start := std.mem.indexOf(u8, xml, marker)) {
        if (end_rel := std.mem.indexOfScalar(u8, xml[start..], '>')) {
            const end_idx = start + end_rel + 1;
            let out = try unsafe { alloc.alloc(u8, start + (xml.len - end_idx)) };
            let pos: usize = 0;
            let i: usize = 0;
            while (i < start) : (i += 1) {
                out[pos] = xml[i];
                pos += 1;
            }
            let j: usize = end_idx;
            while (j < xml.len) : (j += 1) {
                out[pos] = xml[j];
                pos += 1;
            }
            return out;
        }
    }
    return xml;
}

fn nodeText(alloc: std.mem.Allocator, node: XmlNode): ([]const u8)? {
    for (c of node.children) {
        if (c.kind == XmlNodeKind.Text || c.kind == XmlNodeKind.CData) {
            return unsafe { alloc.dupe(u8, c.text) } catch null;
        }
    }
    return null;
}

fn firstElementChild(node: XmlNode): XmlNode? {
    for (c of node.children) {
        if (c.kind == XmlNodeKind.Element) return c;
    }
    return null;
}

fn parseBoolVal(s: []const u8): bool? {
    const t = trim(s);
    if (std.mem.eql(u8, t, "true")) return true;
    if (std.mem.eql(u8, t, "false")) return false;
    return null;
}

fn parseU32Val(s: []const u8): u32? {
    const t = trim(s);
    if (std.mem.startsWith(u8, t, "0x") || std.mem.startsWith(u8, t, "0X")) {
        return std.fmt.parseInt(u32, t[2..], 16) catch null;
    }
    return std.fmt.parseInt(u32, t, 10) catch null;
}

fn parseF64Val(s: []const u8): f64? {
    return std.fmt.parseFloat(f64, trim(s)) catch null;
}

fn collectChildTexts(alloc: std.mem.Allocator, node: XmlNode): ![]const []const u8 {
    let list: std.ArrayList([]const u8) = .empty;
    for (c of node.children) {
        if (c.kind == XmlNodeKind.Element) {
            if (t := nodeText(alloc, c)) {
                try list.append(alloc, t);
            }
        }
    }
    return try list.toOwnedSlice(alloc);
}

fn parseIntOrRangeNode(alloc: std.mem.Allocator, node: XmlNode, err_out: *ParseError): IntOrRange? {
    if (std.mem.eql(u8, node.tag, "int")) {
        if (txt := nodeText(alloc, node)) {
            if (v := parseU32Val(txt)) return IntOrRange.single(v);
            err_out.* = ParseError.parseInt(txt);
            return null;
        }
        err_out.* = ParseError.invalidFormat("Empty <int> element");
        return null;
    }
    if (std.mem.eql(u8, node.tag, "range")) {
        const texts = collectChildTexts(alloc, node) catch {
            err_out.* = ParseError.outOfMemory();
            return null;
        };
        if (texts.len < 2) {
            err_out.* = ParseError.invalidFormat("Expect two <int> elements in <range>");
            return null;
        }
        const lo_opt = parseU32Val(texts[0]);
        if (lo := lo_opt) {
            if (hi := parseU32Val(texts[1])) return IntOrRange.range(lo, hi);
            err_out.* = ParseError.parseInt(texts[1]);
            return null;
        }
        err_out.* = ParseError.parseInt(texts[0]);
        return null;
    }
    err_out.* = ParseError.invalidFormat("Expect IntOrRange");
    return null;
}

fn parseExprNode(alloc: std.mem.Allocator, node: XmlNode, err_out: *ParseError): Expression? {
    const tag = node.tag;
    if (std.mem.eql(u8, tag, "string")) {
        return Expression.simple(Value.fromString(nodeText(alloc, node) ?? ""));
    }
    if (std.mem.eql(u8, tag, "langset")) {
        return Expression.simple(Value.fromLangSet(nodeText(alloc, node) ?? ""));
    }
    if (std.mem.eql(u8, tag, "double")) {
        if (txt := nodeText(alloc, node)) {
            if (v := parseF64Val(txt)) return Expression.simple(Value.fromDouble(v));
            err_out.* = ParseError.parseFloat(txt);
            return null;
        }
        err_out.* = ParseError.invalidFormat("Empty <double>");
        return null;
    }
    if (std.mem.eql(u8, tag, "int")) {
        if (txt := nodeText(alloc, node)) {
            if (v := parseU32Val(txt)) return Expression.simple(Value.fromInt(v));
            err_out.* = ParseError.parseInt(txt);
            return null;
        }
        err_out.* = ParseError.invalidFormat("Empty <int>");
        return null;
    }
    if (std.mem.eql(u8, tag, "bool")) {
        if (txt := nodeText(alloc, node)) {
            if (b := parseBoolVal(txt)) return Expression.simple(Value.fromBool(b));
            err_out.* = ParseError.parseBool(txt);
            return null;
        }
        err_out.* = ParseError.invalidFormat("Empty <bool>");
        return null;
    }
    if (std.mem.eql(u8, tag, "const")) {
        if (txt := nodeText(alloc, node)) {
            if (c := Constant.fromStr(trim(txt))) return Expression.simple(Value.fromConstant(c));
            err_out.* = ParseError.parseEnum("Constant", txt);
            return null;
        }
        err_out.* = ParseError.invalidFormat("Empty <const>");
        return null;
    }
    if (std.mem.eql(u8, tag, "range")) {
        const texts = collectChildTexts(alloc, node) catch {
            err_out.* = ParseError.outOfMemory();
            return null;
        };
        if (texts.len < 2) {
            err_out.* = ParseError.invalidFormat("Expect two elements in <range>");
            return null;
        }
        if (lo := parseU32Val(texts[0])) {
            if (hi := parseU32Val(texts[1])) return Expression.simple(Value.fromRange(lo, hi));
            err_out.* = ParseError.parseInt(texts[1]);
            return null;
        }
        err_out.* = ParseError.parseInt(texts[0]);
        return null;
    }
    if (std.mem.eql(u8, tag, "charset")) {
        let cs: std.ArrayList(IntOrRange) = .empty;
        for (c of node.children) {
            if (c.kind == XmlNodeKind.Element) {
                let tmp_err = ParseError.ok();
                if (item := parseIntOrRangeNode(alloc, c, &tmp_err)) {
                    cs.append(alloc, item) catch {
                        err_out.* = ParseError.outOfMemory();
                        return null;
                    };
                }
            }
        }
        const slice = cs.toOwnedSlice(alloc) catch {
            err_out.* = ParseError.outOfMemory();
            return null;
        };
        return Expression.simple(Value.fromCharSet(slice));
    }
    if (std.mem.eql(u8, tag, "name")) {
        let target = PropertyTarget.Default;
        if (t_attr := node.getAttr("target")) {
            if (pt := PropertyTarget.fromStr(t_attr)) {
                target = pt;
            } else {
                err_out.* = ParseError.parseEnum("PropertyTarget", t_attr);
                return null;
            }
        }
        const txt = nodeText(alloc, node) ?? "";
        return Expression.simple(Value.fromProperty(target, PropertyKind.fromStr(trim(txt))));
    }

    let exprs: std.ArrayList(Expression) = .empty;
    for (c of node.children) {
        if (c.kind == XmlNodeKind.Element) {
            if (sub := parseExprNode(alloc, c, err_out)) {
                exprs.append(alloc, sub) catch {
                    err_out.* = ParseError.outOfMemory();
                    return null;
                };
            } else {
                return null;
            }
        }
    }
    const items = exprs.toOwnedSlice(alloc) catch {
        err_out.* = ParseError.outOfMemory();
        return null;
    };

    if (std.mem.eql(u8, tag, "matrix")) {
        if (items.len < 4) {
            err_out.* = ParseError.invalidFormat("<matrix> requires 4 expressions");
            return null;
        }
        return Expression.matrix(items[0..4]);
    }
    if (lop := ListOp.fromStr(tag)) return Expression.list(lop, items);
    if (uop := UnaryOp.fromStr(tag)) {
        if (items.len < 1) {
            err_out.* = ParseError.invalidFormat("Unary expression requires 1 child");
            return null;
        }
        return Expression.unary(uop, items[0..1]);
    }
    if (bop := BinaryOp.fromStr(tag)) {
        if (items.len < 2) {
            err_out.* = ParseError.invalidFormat("Binary expression requires 2 children");
            return null;
        }
        return Expression.binary(bop, items[0..2]);
    }
    if (top := TernaryOp.fromStr(tag)) {
        if (items.len < 3) {
            err_out.* = ParseError.invalidFormat("Ternary expression requires 3 children");
            return null;
        }
        return Expression.ternary(top, items[0..3]);
    }
    err_out.* = ParseError.invalidFormat(tag);
    return null;
}

fn collectAliasFamilies(alloc: std.mem.Allocator, node: XmlNode): ![]const []const u8 {
    let list: std.ArrayList([]const u8) = .empty;
    for (c of node.children) {
        if (c.kind == XmlNodeKind.Element && std.mem.eql(u8, c.tag, "family")) {
            if (t := nodeText(alloc, c)) try list.append(alloc, t);
        }
    }
    return try list.toOwnedSlice(alloc);
}

fn collectFontMatches(alloc: std.mem.Allocator, node: XmlNode): ![]const FontMatch {
    let list: std.ArrayList(FontMatch) = .empty;
    for (c of node.children) {
        if (c.kind != XmlNodeKind.Element) continue;
        if (std.mem.eql(u8, c.tag, "pattern")) {
            let patelts: std.ArrayList(Property) = .empty;
            for (pe of c.children) {
                if (pe.kind == XmlNodeKind.Element && std.mem.eql(u8, pe.tag, "patelt")) {
                    let pk = PropertyKind.default();
                    if (nm := pe.getAttr("name")) pk = PropertyKind.fromStr(try unsafe { alloc.dupe(u8, nm) });
                    if (fc := firstElementChild(pe)) {
                        let tmp_err = ParseError.ok();
                        if (ex := parseExprNode(alloc, fc, &tmp_err)) {
                            try patelts.append(alloc, Property.make(pk, ex));
                        }
                    }
                }
            }
            try list.append(alloc, FontMatch{
                kind: FontMatchKind.Pattern,
                pattern: try patelts.toOwnedSlice(alloc),
            });
        } else if (std.mem.eql(u8, c.tag, "glob")) {
            if (g := nodeText(alloc, c)) {
                try list.append(alloc, FontMatch{ kind: FontMatchKind.Glob, glob: g });
            }
        }
    }
    return try list.toOwnedSlice(alloc);
}

fn parsePrefixAttr(node: XmlNode, err_out: *ParseError): DirPrefix? {
    if (p := node.getAttr("prefix")) {
        if (dp := DirPrefix.fromStr(p)) return dp;
        err_out.* = ParseError.parseEnum("DirPrefix", p);
        return null;
    }
    return DirPrefix.Default;
}

fn parseConfigPartNode(alloc: std.mem.Allocator, child: XmlNode, err_out: *ParseError): ConfigPart? {
    const tag = child.tag;
    if (std.mem.eql(u8, tag, "description")) {
        return ConfigPart{ kind: ConfigPartKind.Description, description: nodeText(alloc, child) ?? "" };
    }
    if (std.mem.eql(u8, tag, "alias")) {
        let al = Alias{};
        for (c of child.children) {
            if (c.kind != XmlNodeKind.Element) continue;
            if (std.mem.eql(u8, c.tag, "family")) {
                al.alias = nodeText(alloc, c) ?? "";
            } else if (std.mem.eql(u8, c.tag, "prefer")) {
                al.prefer = collectAliasFamilies(alloc, c) catch [];
            } else if (std.mem.eql(u8, c.tag, "accept")) {
                al.accept = collectAliasFamilies(alloc, c) catch [];
            } else if (std.mem.eql(u8, c.tag, "default")) {
                al.default_families = collectAliasFamilies(alloc, c) catch [];
            }
        }
        return ConfigPart{ kind: ConfigPartKind.Alias, alias: al };
    }
    if (std.mem.eql(u8, tag, "dir")) {
        let d = Dir{};
        if (dp := parsePrefixAttr(child, err_out)) { d.prefix = dp; } else { return null; }
        if (s := child.getAttr("salt")) d.salt = unsafe { alloc.dupe(u8, s) } catch "";
        d.path = nodeText(alloc, child) ?? "";
        return ConfigPart{ kind: ConfigPartKind.Dir, dir: d };
    }
    if (std.mem.eql(u8, tag, "reset-dirs")) {
        return ConfigPart{ kind: ConfigPartKind.ResetDirs };
    }
    if (std.mem.eql(u8, tag, "remap-dir")) {
        let rd = RemapDir{};
        if (dp := parsePrefixAttr(child, err_out)) { rd.prefix = dp; } else { return null; }
        if (s := child.getAttr("salt")) rd.salt = unsafe { alloc.dupe(u8, s) } catch "";
        if (ap := child.getAttr("as-path")) rd.as_path = unsafe { alloc.dupe(u8, ap) } catch "";
        rd.path = nodeText(alloc, child) ?? "";
        return ConfigPart{ kind: ConfigPartKind.RemapDir, remap_dir: rd };
    }
    if (std.mem.eql(u8, tag, "cachedir")) {
        let cd = CacheDir{};
        if (dp := parsePrefixAttr(child, err_out)) { cd.prefix = dp; } else { return null; }
        cd.path = nodeText(alloc, child) ?? "";
        return ConfigPart{ kind: ConfigPartKind.CacheDir, cache_dir: cd };
    }
    if (std.mem.eql(u8, tag, "include")) {
        let inc = Include{};
        if (dp := parsePrefixAttr(child, err_out)) { inc.prefix = dp; } else { return null; }
        if (ig := child.getAttr("ignore_missing")) inc.ignore_missing = std.mem.eql(u8, ig, "yes");
        inc.path = nodeText(alloc, child) ?? "";
        return ConfigPart{ kind: ConfigPartKind.Include, include: inc };
    }
    if (std.mem.eql(u8, tag, "config")) {
        let rescans: std.ArrayList(u32) = .empty;
        let blanks: std.ArrayList(IntOrRange) = .empty;
        for (c of child.children) {
            if (c.kind != XmlNodeKind.Element) continue;
            if (std.mem.eql(u8, c.tag, "rescan")) {
                if (int_el := firstElementChild(c)) {
                    if (std.mem.eql(u8, int_el.tag, "int")) {
                        const txt = nodeText(alloc, int_el) ?? "";
                        if (v := parseU32Val(txt)) {
                            rescans.append(alloc, v) catch {
                                err_out.* = ParseError.outOfMemory();
                                return null;
                            };
                        } else {
                            err_out.* = ParseError.parseInt(txt);
                            return null;
                        }
                    }
                }
            } else if (std.mem.eql(u8, c.tag, "blank")) {
                if (b_el := firstElementChild(c)) {
                    if (ir := parseIntOrRangeNode(alloc, b_el, err_out)) {
                        blanks.append(alloc, ir) catch {
                            err_out.* = ParseError.outOfMemory();
                            return null;
                        };
                    } else {
                        return null;
                    }
                }
            }
        }
        return ConfigPart{
            kind: ConfigPartKind.Config,
            config: Config{
                rescans: rescans.toOwnedSlice(alloc) catch [],
                blanks: blanks.toOwnedSlice(alloc) catch [],
            },
        };
    }
    if (std.mem.eql(u8, tag, "selectfont")) {
        let sf = SelectFont{};
        for (c of child.children) {
            if (c.kind != XmlNodeKind.Element) continue;
            if (std.mem.eql(u8, c.tag, "acceptfont")) sf.accepts = collectFontMatches(alloc, c) catch [];
            else if (std.mem.eql(u8, c.tag, "rejectfont")) sf.rejects = collectFontMatches(alloc, c) catch [];
        }
        return ConfigPart{ kind: ConfigPartKind.SelectFont, select_font: sf };
    }
    if (std.mem.eql(u8, tag, "match")) {
        let target = MatchTarget.Pattern;
        if (t := child.getAttr("target")) {
            if (mt := MatchTarget.fromStr(t)) { target = mt; } else {
                err_out.* = ParseError.parseEnum("MatchTarget", t);
                return null;
            }
        }
        let tests: std.ArrayList(TestRule) = .empty;
        let edits: std.ArrayList(EditRule) = .empty;
        for (c of child.children) {
            if (c.kind != XmlNodeKind.Element) continue;
            if (std.mem.eql(u8, c.tag, "test")) {
                let tr = TestRule{};
                let pk = PropertyKind.default();
                if (nm := c.getAttr("name")) pk = PropertyKind.fromStr(unsafe { alloc.dupe(u8, nm) } catch nm);
                if (q := c.getAttr("qual")) {
                    if (tq := TestQual.fromStr(q)) { tr.qual = tq; } else {
                        err_out.* = ParseError.parseEnum("TestQual", q);
                        return null;
                    }
                }
                if (tt := c.getAttr("target")) {
                    if (tv := TestTarget.fromStr(tt)) { tr.target = tv; } else {
                        err_out.* = ParseError.parseEnum("TestTarget", tt);
                        return null;
                    }
                }
                if (cmp := c.getAttr("compare")) {
                    if (tc := TestCompare.fromStr(cmp)) { tr.compare = tc; } else {
                        err_out.* = ParseError.parseEnum("TestCompare", cmp);
                        return null;
                    }
                }
                if (fc := firstElementChild(c)) {
                    if (ex := parseExprNode(alloc, fc, err_out)) {
                        tr.value = Property.make(pk, ex);
                        tests.append(alloc, tr) catch {
                            err_out.* = ParseError.outOfMemory();
                            return null;
                        };
                    } else {
                        return null;
                    }
                } else {
                    err_out.* = ParseError.invalidFormat("Empty test value");
                    return null;
                }
            } else if (std.mem.eql(u8, c.tag, "edit")) {
                let er = EditRule{};
                let pk = PropertyKind.default();
                if (nm := c.getAttr("name")) pk = PropertyKind.fromStr(unsafe { alloc.dupe(u8, nm) } catch nm);
                if (md := c.getAttr("mode")) {
                    if (em := EditMode.fromStr(md)) { er.mode = em; } else {
                        err_out.* = ParseError.parseEnum("EditMode", md);
                        return null;
                    }
                }
                if (bd := c.getAttr("binding")) {
                    if (eb := EditBinding.fromStr(bd)) { er.binding = eb; } else {
                        err_out.* = ParseError.parseEnum("EditBinding", bd);
                        return null;
                    }
                }
                if (fc := firstElementChild(c)) {
                    if (ex := parseExprNode(alloc, fc, err_out)) {
                        er.value = Property.make(pk, ex);
                        edits.append(alloc, er) catch {
                            err_out.* = ParseError.outOfMemory();
                            return null;
                        };
                    } else {
                        return null;
                    }
                } else {
                    err_out.* = ParseError.invalidFormat("Empty edit value");
                    return null;
                }
            }
        }
        return ConfigPart{
            kind: ConfigPartKind.Match,
            match_rule: MatchRule{
                target: target,
                tests: tests.toOwnedSlice(alloc) catch [],
                edits: edits.toOwnedSlice(alloc) catch [],
            },
        };
    }
    return null;
}

/// Parses a Fontconfig XML string into a slice of `ConfigPart` items backed by an internal arena.
pub fn parseConfigParts(parent_alloc: std.mem.Allocator, xml_str: []const u8): ParsePartsResult {
    let arena_ptr = parent_alloc.create(std.heap.ArenaAllocator) catch {
        return ParsePartsResult{ ok: false, err: ParseError.outOfMemory() };
    };
    arena_ptr.* = std.heap.ArenaAllocator.init(parent_alloc);
    const alloc = arena_ptr.allocator();

    const cleaned = stripDoctype(alloc, xml_str) catch {
        arena_ptr.deinit();
        parent_alloc.destroy(arena_ptr);
        return ParsePartsResult{ ok: false, err: ParseError.outOfMemory() };
    };

    let xml_doc = XmlParser.parse(parent_alloc, cleaned) catch {
        arena_ptr.deinit();
        parent_alloc.destroy(arena_ptr);
        return ParsePartsResult{ ok: false, err: ParseError.xml("Failed to parse XML document") };
    };
    defer xml_doc.deinit();

    if (!std.mem.eql(u8, xml_doc.root.tag, "fontconfig")) {
        arena_ptr.deinit();
        parent_alloc.destroy(arena_ptr);
        return ParsePartsResult{ ok: false, err: ParseError.noFontconfig() };
    }

    let parts: std.ArrayList(ConfigPart) = .empty;
    for (child of xml_doc.root.children) {
        if (child.kind != XmlNodeKind.Element) continue;
        let err = ParseError.ok();
        if (part := parseConfigPartNode(alloc, child, &err)) {
            parts.append(alloc, part) catch {
                arena_ptr.deinit();
                parent_alloc.destroy(arena_ptr);
                return ParsePartsResult{ ok: false, err: ParseError.outOfMemory() };
            };
        } else if (!err.isOk()) {
            arena_ptr.deinit();
            parent_alloc.destroy(arena_ptr);
            return ParsePartsResult{ ok: false, err: err };
        }
    }

    return ParsePartsResult{
        ok: true,
        err: ParseError.ok(),
        parts: parts.toOwnedSlice(alloc) catch [],
        arena: arena_ptr,
        parent_alloc: parent_alloc,
    };
}

/// Accumulated Fontconfig configuration (`fontconfig_parser::FontConfig`).
pub struct FontConfig {
    select_fonts: std.ArrayList(SelectFont) = .empty;
    dirs: std.ArrayList(DirData) = .empty;
    cache_dirs: std.ArrayList([]const u8) = .empty;
    remap_dirs: std.ArrayList(RemapDirData) = .empty;
    matches: std.ArrayList(MatchRule) = .empty;
    rescans: std.ArrayList(u32) = .empty;
    blanks: std.ArrayList(IntOrRange) = .empty;
    aliases: std.ArrayList(Alias) = .empty;
    arena: (*std.heap.ArenaAllocator)? = null;
    parent_alloc: std.mem.Allocator? = null;

    pub static fn init(parent_alloc: std.mem.Allocator): !FontConfig {
        let arena_ptr = try parent_alloc.create(std.heap.ArenaAllocator);
        arena_ptr.* = std.heap.ArenaAllocator.init(parent_alloc);
        return FontConfig{ arena: arena_ptr, parent_alloc: parent_alloc };
    }

    pub fn deinit(*_) {
        if (a := _.arena) {
            a.deinit();
            if (p := _.parent_alloc) {
                p.destroy(a);
            }
            _.arena = null;
            _.parent_alloc = null;
        }
    }

    /// Merges a Fontconfig XML string into this `FontConfig` as if loaded from `config_path`.
    pub fn mergeXmlString(*_, xml_str: []const u8, config_path: []const u8): ParseError {
        const arena_ptr = _.arena ?? return ParseError.outOfMemory();
        const alloc = arena_ptr.allocator();

        const p_alloc = _.parent_alloc ?? alloc;
        const cleaned = stripDoctype(alloc, xml_str) catch return ParseError.outOfMemory();
        let xml_doc = XmlParser.parse(p_alloc, cleaned) catch return ParseError.xml("Failed to parse XML");
        defer xml_doc.deinit();

        if (!std.mem.eql(u8, xml_doc.root.tag, "fontconfig")) {
            return ParseError.noFontconfig();
        }

        for (child of xml_doc.root.children) {
            if (child.kind != XmlNodeKind.Element) continue;
            let err = ParseError.ok();
            if (part := parseConfigPartNode(alloc, child, &err)) {
                _.applyPart(alloc, part, config_path) catch return ParseError.outOfMemory();
            } else if (!err.isOk()) {
                return err;
            }
        }
        return ParseError.ok();
    }

    fn applyPart(*_, alloc: std.mem.Allocator, part: ConfigPart, config_path: []const u8): !void {
        switch (part.kind) {
            .Alias => try _.aliases.append(alloc, part.alias),
            .Config => {
                for (r of part.config.rescans) try _.rescans.append(alloc, r);
                for (b of part.config.blanks) try _.blanks.append(alloc, b);
            },
            .Description => {},
            .Dir => {
                const resolved = try part.dir.calculatePath(alloc, config_path);
                try _.dirs.append(alloc, DirData{ path: resolved, salt: part.dir.salt });
            },
            .CacheDir => {
                const resolved = try part.cache_dir.calculatePath(alloc, config_path);
                try _.cache_dirs.append(alloc, resolved);
            },
            .Match => try _.matches.append(alloc, part.match_rule),
            .ResetDirs => _.dirs.clearRetainingCapacity(),
            .SelectFont => try _.select_fonts.append(alloc, part.select_font),
            .RemapDir => {
                const resolved = try part.remap_dir.calculatePath(alloc, config_path);
                try _.remap_dirs.append(alloc, RemapDirData{
                    path: resolved,
                    salt: part.remap_dir.salt,
                    as_path: part.remap_dir.as_path,
                });
            },
            .Include => {},
        }
    }
}
