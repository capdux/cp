// Source: cp/lib/selector/selector.cp (CSS3 Selector Compiler & XML/DOM Query Engine)
// Source: Absorbed from _ref/playwright/packages/playwright-core/src/utils/isomorphic/locatorGenerators.ts & _ref/puppeteer/packages/puppeteer-core/src/common/PSelectorParser.ts | Synced: 2026-12-01
// Pure CP, zero-C-dependency CSS3 selector compiler, XML/DOM query engine & unified extended browser selector engine (cap:web/selector).
// Supports: tag, #id, .class, *, [attr], [attr=v], [attr^=v], [attr$=v], [attr*=v], [attr~=v],
// combinators (' ', '>', '+', '~'), :first-child, :last-child, :only-child, :empty,
// :nth-child(odd/even/an+b), :not(...), and comma-separated selector lists in document order.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { XmlNode, XmlNodeKind, XmlDocument, XmlParser } from "cap:xml";

pub err SelectorError {
    EmptySelector,
    UnexpectedToken,
    UnclosedBracket,
    UnclosedParen,
    InvalidNthExpr,
    UnsupportedPseudo,
    OutOfMemory,
}

pub enum AttrOp {
    Exists,
    Equals,
    Prefix,
    Suffix,
    Substring,
    Word,
}

pub enum Combinator {
    Descendant,
    Child,
    AdjacentSibling,
    GeneralSibling,
}

pub type NodePtr = &XmlNode;

pub struct AttrSelector {
    name: []const u8 = "",
    op: AttrOp = .Exists,
    value: []const u8 = "",
    case_insensitive: bool = false,
}

pub enum PseudoKind {
    FirstChild,
    LastChild,
    OnlyChild,
    Empty,
    NthChild,
    Not,
}

pub struct PseudoSelector {
    kind: PseudoKind = .FirstChild,
    nth_a: i32 = 0,
    nth_b: i32 = 0,
    not_sel: (*CompoundSelector!)? = null,
}

pub struct CompoundSelector {
    tag: ([]const u8)? = null,
    has_universal: bool = false,
    ids: [][]const u8 = [],
    classes: [][]const u8 = [],
    attrs: []AttrSelector = [],
    pseudos: []PseudoSelector = [],
}

pub struct ComplexPart {
    combinator: Combinator = .Descendant,
    compound: CompoundSelector = CompoundSelector{},
}

pub struct ComplexSelector {
    parts: []ComplexPart = [],
}

struct ElemPosInfo {
    pos: usize = 1,
    total: usize = 1,
}

struct NthPair {
    a: i32 = 0,
    b: i32 = 0,
}

struct ElemFrame {
    node: NodePtr,
    parent_children: []XmlNode = [],
    child_idx: usize = 0,
}

pub struct CssSelector {
    selectors: []ComplexSelector = [],
    owned_arena: (*std.heap.ArenaAllocator!)? = null,
    parent_alloc: std.mem.Allocator? = null,

    /// Compiles a CSS3 selector expression (supporting comma-separated lists) into an AST.
    pub static fn compile(alloc: std.mem.Allocator, expr: []const u8): CssSelector ! SelectorError {
        let sel_arena = unsafe { alloc.create(std.heap.ArenaAllocator) } catch {
            return SelectorError.OutOfMemory;
        };
        unsafe {
            sel_arena.* = std.heap.ArenaAllocator.init(alloc);
        }
        errdefer {
            sel_arena.deinit();
            unsafe { alloc.destroy(sel_arena); }
        }

        const arena_alloc = sel_arena.allocator();
        let p = SelectorParser{
            src: expr,
            pos: 0,
            alloc: arena_alloc,
        };
        const sels = p.parseSelectorList()?;

        return CssSelector{
            selectors: sels,
            owned_arena: sel_arena,
            parent_alloc: alloc,
        };
    }

    /// Releases all memory owned by the compiled selector AST in O(1).
    pub fn deinit(*_) {
        if (owned := _.owned_arena) {
            owned.deinit();
            if (p := _.parent_alloc) {
                unsafe { p.destroy(owned); }
            }
            _.owned_arena = null;
            _.parent_alloc = null;
        }
        _.selectors = [];
    }

    /// Returns true if `node` (located within `root`) matches any selector in this list.
    pub fn matches(node: NodePtr, root: NodePtr): bool {
        if (node.kind != .Element) {
            return false;
        }
        let stack: [128]ElemFrame = undefined;
        let depth: usize = 0;
        let cur_frame = ElemFrame{
            node: root,
            parent_children: [],
            child_idx: 0,
        };
        if (!CssSelector.findNodePath(node, root, &stack, *depth, *cur_frame)) {
            return false;
        }
        const anc = stack[0..depth];
        for (complex of _.selectors) {
            if (complex.parts.len > 0) {
                if (CssSelector.matchComplexAt(complex.parts, complex.parts.len - 1, anc, anc.len, cur_frame)) {
                    return true;
                }
            }
        }
        return false;
    }

    /// Queries all matching element nodes in `root` in document order, deduplicated across `,` lists.
    /// Caller owns the returned slice and must free it with `alloc.free(...)`.
    pub fn queryAll(alloc: std.mem.Allocator, root: NodePtr): ([]NodePtr) ! SelectorError {
        let out = ManagedVec<NodePtr>.init(alloc);
        defer out.deinit();

        if (root.kind != .Element) {
            return unsafe { alloc.alloc(NodePtr, 0) } catch {
                return SelectorError.OutOfMemory;
            };
        }

        let stack: [128]ElemFrame = undefined;
        const root_frame = ElemFrame{
            node: root,
            parent_children: [],
            child_idx: 0,
        };
        * = _.collectMatches(root_frame, &stack, 0, &out)?;

        const res = unsafe { alloc.alloc(NodePtr, out.length()) } catch {
            return SelectorError.OutOfMemory;
        };
        if (out.length() > 0) {
            @memcpy(res, out.asSlice());
        }
        return res;
    }

    /// Queries the first matching element node in `root` in document order, or `null` if none match.
    pub fn queryFirst(root: NodePtr): NodePtr? {
        if (root.kind != .Element) {
            return null;
        }
        let stack: [128]ElemFrame = undefined;
        const root_frame = ElemFrame{
            node: root,
            parent_children: [],
            child_idx: 0,
        };
        return _.findFirstMatch(root_frame, &stack, 0);
    }

    /// Parses `xml_text` via `cap:xml` and returns `innerText` for each element matching `css_expr` in document order.
    /// Caller owns each string and the outer slice; free with `CssSelector.freeTexts(alloc, list)`.
    pub static fn selectXml(alloc: std.mem.Allocator, xml_text: []const u8, css_expr: []const u8): ([][]u8)! {
        let doc = XmlParser.parse(alloc, xml_text)?;
        defer doc.deinit();

        let sel = CssSelector.compile(alloc, css_expr)?;
        defer sel.deinit();

        const nodes = sel.queryAll(alloc, &doc.root)?;
        defer unsafe { alloc.free(nodes); }

        let texts = ManagedVec<[]u8>.init(alloc);
        errdefer {
            unsafe {
                for (t of texts.asSlice()) {
                    alloc.free(t);
                }
            }
            texts.deinit();
        }

        for (n of nodes) {
            const txt = n.innerText(alloc)?;
            texts.push(txt) catch {
                unsafe { alloc.free(txt); }
                return error.OutOfMemory;
            };
        }
        const res = unsafe { alloc.alloc([]u8, texts.length()) } catch return error.OutOfMemory;
        if (texts.length() > 0) {
            @memcpy(res, texts.asSlice());
        }
        texts.deinit();
        return res;
    }

    /// Parses `xml_text` via `cap:xml` and returns `innerText` of the first element matching `css_expr`, or `null`.
    /// Caller owns the returned slice and must free it with `alloc.free(...)`.
    pub static fn selectXmlFirst(alloc: std.mem.Allocator, xml_text: []const u8, css_expr: []const u8): ([]u8)?! {
        let doc = XmlParser.parse(alloc, xml_text)?;
        defer doc.deinit();

        let sel = CssSelector.compile(alloc, css_expr)?;
        defer sel.deinit();

        if (first := sel.queryFirst(&doc.root)) {
            return first.innerText(alloc)?;
        }
        return null;
    }

    /// Frees a slice of strings returned by `selectXml`.
    pub static fn freeTexts(alloc: std.mem.Allocator, texts: [][]u8) {
        unsafe {
            for (t of texts) {
                alloc.free(t);
            }
            alloc.free(texts);
        }
    }

    fn collectMatches(
        cur: ElemFrame,
        stack: *[128]ElemFrame,
        depth: usize,
        out: *ManagedVec<NodePtr>,
    ): bool ! SelectorError {
        const anc = stack[0..depth];
        for (complex of _.selectors) {
            if (complex.parts.len > 0) {
                if (CssSelector.matchComplexAt(complex.parts, complex.parts.len - 1, anc, depth, cur)) {
                    out.push(cur.node) catch {
                        return SelectorError.OutOfMemory;
                    };
                    break;
                }
            }
        }

        if (depth >= 127) {
            return true;
        }
        stack[depth] = cur;
        let i: usize = 0;
        while (i < cur.node.children.len) : (i += 1) {
            const child_ptr: NodePtr = &cur.node.children[i];
            if (child_ptr.kind == .Element) {
                const next_frame = ElemFrame{
                    node: child_ptr,
                    parent_children: cur.node.children,
                    child_idx: i,
                };
                * = _.collectMatches(next_frame, stack, depth + 1, out)?;
            }
        }
        return true;
    }

    fn findFirstMatch(cur: ElemFrame, stack: *[128]ElemFrame, depth: usize): NodePtr? {
        const anc = stack[0..depth];
        for (complex of _.selectors) {
            if (complex.parts.len > 0) {
                if (CssSelector.matchComplexAt(complex.parts, complex.parts.len - 1, anc, depth, cur)) {
                    return cur.node;
                }
            }
        }

        if (depth >= 127) {
            return null;
        }
        stack[depth] = cur;
        let i: usize = 0;
        while (i < cur.node.children.len) : (i += 1) {
            const child_ptr: NodePtr = &cur.node.children[i];
            if (child_ptr.kind == .Element) {
                const next_frame = ElemFrame{
                    node: child_ptr,
                    parent_children: cur.node.children,
                    child_idx: i,
                };
                if (hit := _.findFirstMatch(next_frame, stack, depth + 1)) {
                    return hit;
                }
            }
        }
        return null;
    }

    static fn findNodePath(
        target: NodePtr,
        cur: NodePtr,
        stack: *[128]ElemFrame,
        depth: *usize,
        out_frame: *ElemFrame,
    ): bool {
        const is_same = unsafe { @intFromPtr(cur) == @intFromPtr(target) };
        if (is_same) {
            return true;
        }
        if (depth.* >= 127) {
            return false;
        }
        const saved_depth = depth.*;
        const parent_frame = out_frame.*;
        let i: usize = 0;
        while (i < cur.children.len) : (i += 1) {
            const child_ptr: NodePtr = &cur.children[i];
            if (child_ptr.kind == .Element) {
                stack[saved_depth] = parent_frame;
                depth.* = saved_depth + 1;
                out_frame.* = ElemFrame{
                    node: child_ptr,
                    parent_children: cur.children,
                    child_idx: i,
                };
                if (CssSelector.findNodePath(target, child_ptr, stack, depth, out_frame)) {
                    return true;
                }
            }
        }
        depth.* = saved_depth;
        out_frame.* = parent_frame;
        return false;
    }

    static fn matchComplexAt(
        parts: []ComplexPart,
        part_idx: usize,
        anc: []const ElemFrame,
        anc_len: usize,
        cur: ElemFrame,
    ): bool {
        if (!CssSelector.matchCompound(parts[part_idx].compound, cur)) {
            return false;
        }
        if (part_idx == 0) {
            return true;
        }

        const comb = parts[part_idx].combinator;
        const prev_part = part_idx - 1;

        switch (comb) {
            .Child => {
                if (anc_len == 0) {
                    return false;
                }
                const parent_frame = anc[anc_len - 1];
                return CssSelector.matchComplexAt(parts, prev_part, anc, anc_len - 1, parent_frame);
            },
            .Descendant => {
                let idx = anc_len;
                while (idx > 0) {
                    idx -= 1;
                    const anc_frame = anc[idx];
                    if (CssSelector.matchComplexAt(parts, prev_part, anc, idx, anc_frame)) {
                        return true;
                    }
                }
                return false;
            },
            .AdjacentSibling => {
                if (cur.parent_children.len == 0 || cur.child_idx == 0) {
                    return false;
                }
                let si = cur.child_idx;
                while (si > 0) {
                    si -= 1;
                    const sib_ptr: NodePtr = &cur.parent_children[si];
                    if (sib_ptr.kind == .Element) {
                        const sib_frame = ElemFrame{
                            node: sib_ptr,
                            parent_children: cur.parent_children,
                            child_idx: si,
                        };
                        return CssSelector.matchComplexAt(parts, prev_part, anc, anc_len, sib_frame);
                    }
                }
                return false;
            },
            .GeneralSibling => {
                if (cur.parent_children.len == 0 || cur.child_idx == 0) {
                    return false;
                }
                let si = cur.child_idx;
                while (si > 0) {
                    si -= 1;
                    const sib_ptr: NodePtr = &cur.parent_children[si];
                    if (sib_ptr.kind == .Element) {
                        const sib_frame = ElemFrame{
                            node: sib_ptr,
                            parent_children: cur.parent_children,
                            child_idx: si,
                        };
                        if (CssSelector.matchComplexAt(parts, prev_part, anc, anc_len, sib_frame)) {
                            return true;
                        }
                    }
                }
                return false;
            },
        }
    }

    static fn matchCompound(comp: CompoundSelector, frame: ElemFrame): bool {
        const node = frame.node;
        if (node.kind != .Element) {
            return false;
        }

        if (expected_tag := comp.tag) {
            if (!std.mem.eql(u8, node.tag, expected_tag)) {
                return false;
            }
        }

        for (expected_id of comp.ids) {
            if (actual_id := node.getAttr("id")) {
                if (!std.mem.eql(u8, actual_id, expected_id)) {
                    return false;
                }
            } else {
                return false;
            }
        }

        if (comp.classes.len > 0) {
            const class_attr = node.getAttr("class") orelse return false;
            for (expected_cls of comp.classes) {
                if (!CssSelector.containsWhitespaceWord(class_attr, expected_cls)) {
                    return false;
                }
            }
        }

        for (attr of comp.attrs) {
            if (!CssSelector.matchAttr(attr, node)) {
                return false;
            }
        }

        for (pseudo of comp.pseudos) {
            if (!CssSelector.matchPseudo(pseudo, frame)) {
                return false;
            }
        }

        return true;
    }

    static fn containsWhitespaceWord(haystack: []const u8, needle: []const u8): bool {
        if (needle.len == 0) {
            return false;
        }
        let i: usize = 0;
        while (i < haystack.len) {
            while (i < haystack.len && isAsciiSpace(haystack[i])) {
                i += 1;
            }
            if (i >= haystack.len) {
                break;
            }
            const start = i;
            while (i < haystack.len && !isAsciiSpace(haystack[i])) {
                i += 1;
            }
            if (std.mem.eql(u8, haystack[start..i], needle)) {
                return true;
            }
        }
        return false;
    }

    static fn eqlSlice(a: []const u8, b: []const u8, case_insensitive: bool): bool {
        if (a.len != b.len) {
            return false;
        }
        if (!case_insensitive) {
            return std.mem.eql(u8, a, b);
        }
        return std.ascii.eqlIgnoreCase(a, b);
    }

    static fn matchAttr(attr: AttrSelector, node: NodePtr): bool {
        const actual = node.getAttr(attr.name) orelse return false;
        switch (attr.op) {
            .Exists => return true,
            .Equals => return CssSelector.eqlSlice(actual, attr.value, attr.case_insensitive),
            .Prefix => {
                if (attr.value.len == 0 || actual.len < attr.value.len) {
                    return false;
                }
                return CssSelector.eqlSlice(actual[0..attr.value.len], attr.value, attr.case_insensitive);
            },
            .Suffix => {
                if (attr.value.len == 0 || actual.len < attr.value.len) {
                    return false;
                }
                const start = actual.len - attr.value.len;
                return CssSelector.eqlSlice(actual[start..], attr.value, attr.case_insensitive);
            },
            .Substring => {
                if (attr.value.len == 0 || actual.len < attr.value.len) {
                    return false;
                }
                if (!attr.case_insensitive) {
                    return std.mem.indexOf(u8, actual, attr.value) != null;
                }
                const limit = actual.len - attr.value.len;
                let i: usize = 0;
                while (i <= limit) : (i += 1) {
                    if (std.ascii.eqlIgnoreCase(actual[i..(i + attr.value.len)], attr.value)) {
                        return true;
                    }
                }
                return false;
            },
            .Word => {
                if (attr.value.len == 0) {
                    return false;
                }
                for (c of attr.value) {
                    if (isAsciiSpace(c)) {
                        return false;
                    }
                }
                if (!attr.case_insensitive) {
                    return CssSelector.containsWhitespaceWord(actual, attr.value);
                }
                let i: usize = 0;
                while (i < actual.len) {
                    while (i < actual.len && isAsciiSpace(actual[i])) {
                        i += 1;
                    }
                    if (i >= actual.len) {
                        break;
                    }
                    const start = i;
                    while (i < actual.len && !isAsciiSpace(actual[i])) {
                        i += 1;
                    }
                    if (std.ascii.eqlIgnoreCase(actual[start..i], attr.value)) {
                        return true;
                    }
                }
                return false;
            },
        }
    }

    static fn elementPositionInfo(frame: ElemFrame): ElemPosInfo {
        if (frame.parent_children.len == 0) {
            return ElemPosInfo{ pos: 1, total: 1 };
        }
        let pos: usize = 0;
        let total: usize = 0;
        let i: usize = 0;
        while (i < frame.parent_children.len) : (i += 1) {
            if (frame.parent_children[i].kind == .Element) {
                total += 1;
                if (i == frame.child_idx) {
                    pos = total;
                }
            }
        }
        return ElemPosInfo{ pos: pos, total: total };
    }

    static fn matchPseudo(pseudo: PseudoSelector, frame: ElemFrame): bool {
        switch (pseudo.kind) {
            .FirstChild => {
                const info = CssSelector.elementPositionInfo(frame);
                return info.pos == 1;
            },
            .LastChild => {
                const info = CssSelector.elementPositionInfo(frame);
                return info.pos == info.total && info.total > 0;
            },
            .OnlyChild => {
                const info = CssSelector.elementPositionInfo(frame);
                return info.pos == 1 && info.total == 1;
            },
            .Empty => {
                for (c of frame.node.children) {
                    switch (c.kind) {
                        .Element => return false,
                        .Text | .CData => {
                            if (c.text.len > 0) {
                                return false;
                            }
                        },
                    }
                }
                return true;
            },
            .NthChild => {
                const info = CssSelector.elementPositionInfo(frame);
                const idx: i32 = @intCast(info.pos);
                const a = pseudo.nth_a;
                const b = pseudo.nth_b;
                if (a == 0) {
                    return b >= 1 && idx == b;
                }
                if (a > 0) {
                    return idx >= b && @rem(idx - b, a) == 0;
                }
                return idx <= b && @rem(b - idx, -a) == 0;
            },
            .Not => {
                if (not_ptr := pseudo.not_sel) {
                    unsafe {
                        return !CssSelector.matchCompound(not_ptr.*, frame);
                    }
                }
                return true;
            },
        }
    }
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == 0x0C;
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-' || c >= 0x80;
}

fn isIdentChar(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

struct SelectorParser {
    src: []const u8 = "",
    pos: usize = 0,
    alloc: std.mem.Allocator = undefined,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isAsciiSpace(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn parseSelectorList(*_): ([]ComplexSelector) ! SelectorError {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return SelectorError.EmptySelector;
        }

        let list = ManagedVec<ComplexSelector>.init(_.alloc);
        defer list.deinit();
        while (true) {
            _.skipWs();
            if (_.pos >= _.src.len) {
                return SelectorError.EmptySelector;
            }
            if (_.src[_.pos] == ',') {
                return SelectorError.EmptySelector;
            }

            const complex = _.parseComplexSelector()?;
            list.push(complex) catch {
                return SelectorError.OutOfMemory;
            };

            _.skipWs();
            if (_.pos >= _.src.len) {
                break;
            }
            if (_.src[_.pos] == ',') {
                _.pos += 1;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return SelectorError.EmptySelector;
                }
                continue;
            }
            return SelectorError.UnexpectedToken;
        }

        const out = unsafe { _.alloc.alloc(ComplexSelector, list.length()) } catch {
            return SelectorError.OutOfMemory;
        };
        if (list.length() > 0) {
            @memcpy(out, list.asSlice());
        }
        return out;
    }

    fn parseComplexSelector(*_): ComplexSelector ! SelectorError {
        let parts = ManagedVec<ComplexPart>.init(_.alloc);
        defer parts.deinit();

        const first = _.parseCompoundSelector()?;
        parts.push(ComplexPart{
            combinator: .Descendant,
            compound: first,
        }) catch {
            return SelectorError.OutOfMemory;
        };

        while (_.pos < _.src.len) {
            let had_ws = false;
            while (_.pos < _.src.len && isAsciiSpace(_.src[_.pos])) {
                had_ws = true;
                _.pos += 1;
            }
            if (_.pos >= _.src.len || _.src[_.pos] == ',') {
                break;
            }

            let comb: Combinator = .Descendant;
            let explicit_comb = false;
            const c = _.src[_.pos];
            if (c == '>') {
                comb = .Child;
                explicit_comb = true;
                _.pos += 1;
            } else if (c == '+') {
                comb = .AdjacentSibling;
                explicit_comb = true;
                _.pos += 1;
            } else if (c == '~') {
                comb = .GeneralSibling;
                explicit_comb = true;
                _.pos += 1;
            } else if (!had_ws) {
                return SelectorError.UnexpectedToken;
            }

            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] == ',') {
                if (explicit_comb) {
                    return SelectorError.UnexpectedToken;
                }
                break;
            }
            const next_c = _.src[_.pos];
            if (next_c == '>' || next_c == '+' || next_c == '~') {
                return SelectorError.UnexpectedToken;
            }

            const comp = _.parseCompoundSelector()?;
            parts.push(ComplexPart{
                combinator: comb,
                compound: comp,
            }) catch {
                return SelectorError.OutOfMemory;
            };
        }

        const owned = unsafe { _.alloc.alloc(ComplexPart, parts.length()) } catch {
            return SelectorError.OutOfMemory;
        };
        if (parts.length() > 0) {
            @memcpy(owned, parts.asSlice());
        }
        return ComplexSelector{ parts: owned };
    }

    fn parseCompoundSelector(*_): CompoundSelector ! SelectorError {
        let comp = CompoundSelector{};
        let ids = ManagedVec<string>.init(_.alloc);
        defer ids.deinit();
        let classes = ManagedVec<string>.init(_.alloc);
        defer classes.deinit();
        let attrs = ManagedVec<AttrSelector>.init(_.alloc);
        defer attrs.deinit();
        let pseudos = ManagedVec<PseudoSelector>.init(_.alloc);
        defer pseudos.deinit();

        let parsed_any = false;

        if (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '*') {
                comp.has_universal = true;
                _.pos += 1;
                parsed_any = true;
            } else if (isIdentStart(c)) {
                comp.tag = _.readIdent();
                parsed_any = true;
            }
        }

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (isAsciiSpace(c) || c == ',' || c == '>' || c == '+' || c == '~' || c == ')') {
                break;
            }
            if (c == '#') {
                _.pos += 1;
                if (_.pos >= _.src.len || !isIdentStart(_.src[_.pos])) {
                    return SelectorError.UnexpectedToken;
                }
                const id_name = _.readIdent();
                ids.push(id_name) catch {
                    return SelectorError.OutOfMemory;
                };
                parsed_any = true;
            } else if (c == '.') {
                _.pos += 1;
                if (_.pos >= _.src.len || !isIdentStart(_.src[_.pos])) {
                    return SelectorError.UnexpectedToken;
                }
                const cls_name = _.readIdent();
                classes.push(cls_name) catch {
                    return SelectorError.OutOfMemory;
                };
                parsed_any = true;
            } else if (c == '[') {
                const attr = _.parseAttrSelector()?;
                attrs.push(attr) catch {
                    return SelectorError.OutOfMemory;
                };
                parsed_any = true;
            } else if (c == ':') {
                const pseudo = _.parsePseudoSelector()?;
                pseudos.push(pseudo) catch {
                    return SelectorError.OutOfMemory;
                };
                parsed_any = true;
            } else {
                return SelectorError.UnexpectedToken;
            }
        }

        if (!parsed_any) {
            return SelectorError.UnexpectedToken;
        }

        const owned_ids = unsafe { _.alloc.alloc(string, ids.length()) } catch {
            return SelectorError.OutOfMemory;
        };
        if (ids.length() > 0) @memcpy(owned_ids, ids.asSlice());
        comp.ids = owned_ids;

        const owned_classes = unsafe { _.alloc.alloc(string, classes.length()) } catch {
            return SelectorError.OutOfMemory;
        };
        if (classes.length() > 0) @memcpy(owned_classes, classes.asSlice());
        comp.classes = owned_classes;

        const owned_attrs = unsafe { _.alloc.alloc(AttrSelector, attrs.length()) } catch {
            return SelectorError.OutOfMemory;
        };
        if (attrs.length() > 0) @memcpy(owned_attrs, attrs.asSlice());
        comp.attrs = owned_attrs;

        const owned_pseudos = unsafe { _.alloc.alloc(PseudoSelector, pseudos.length()) } catch {
            return SelectorError.OutOfMemory;
        };
        if (pseudos.length() > 0) @memcpy(owned_pseudos, pseudos.asSlice());
        comp.pseudos = owned_pseudos;
        return comp;
    }

    fn readIdent(*_): []const u8 {
        const start = _.pos;
        while (_.pos < _.src.len && isIdentChar(_.src[_.pos])) {
            _.pos += 1;
        }
        return _.src[start.._.pos];
    }

    fn parseAttrSelector(*_): AttrSelector ! SelectorError {
        _.pos += 1; // skip '['
        _.skipWs();
        if (_.pos >= _.src.len) {
            return SelectorError.UnclosedBracket;
        }
        if (!isIdentStart(_.src[_.pos])) {
            return SelectorError.UnexpectedToken;
        }
        const name = _.readIdent();
        _.skipWs();
        if (_.pos >= _.src.len) {
            return SelectorError.UnclosedBracket;
        }
        if (_.src[_.pos] == ']') {
            _.pos += 1;
            return AttrSelector{ name: name, op: .Exists, value: "" };
        }

        let op: AttrOp = .Equals;
        const c = _.src[_.pos];
        if (c == '=') {
            op = .Equals;
            _.pos += 1;
        } else if (c == '^' || c == '$' || c == '*' || c == '~') {
            if (_.pos + 1 >= _.src.len) {
                return SelectorError.UnclosedBracket;
            }
            if (_.src[_.pos + 1] != '=') {
                return SelectorError.UnexpectedToken;
            }
            if (c == '^') op = .Prefix;
            else if (c == '$') op = .Suffix;
            else if (c == '*') op = .Substring;
            else op = .Word;
            _.pos += 2;
        } else {
            return SelectorError.UnexpectedToken;
        }

        _.skipWs();
        if (_.pos >= _.src.len) {
            return SelectorError.UnclosedBracket;
        }

        let val: []const u8 = "";
        const vc = _.src[_.pos];
        if (vc == '"' || vc == '\'') {
            const quote = vc;
            _.pos += 1;
            const vstart = _.pos;
            while (_.pos < _.src.len && _.src[_.pos] != quote) {
                _.pos += 1;
            }
            if (_.pos >= _.src.len) {
                return SelectorError.UnclosedBracket;
            }
            val = _.src[vstart.._.pos];
            _.pos += 1; // skip closing quote
        } else {
            if (vc == ']') {
                return SelectorError.UnexpectedToken;
            }
            const vstart = _.pos;
            while (_.pos < _.src.len && !isAsciiSpace(_.src[_.pos]) && _.src[_.pos] != ']') {
                _.pos += 1;
            }
            val = _.src[vstart.._.pos];
            if (val.len == 0) {
                return SelectorError.UnexpectedToken;
            }
        }

        _.skipWs();
        let ci = false;
        if (_.pos < _.src.len && (_.src[_.pos] == 'i' || _.src[_.pos] == 'I')) {
            ci = true;
            _.pos += 1;
            _.skipWs();
        } else if (_.pos < _.src.len && (_.src[_.pos] == 's' || _.src[_.pos] == 'S')) {
            _.pos += 1;
            _.skipWs();
        }

        if (_.pos >= _.src.len) {
            return SelectorError.UnclosedBracket;
        }
        if (_.src[_.pos] != ']') {
            return SelectorError.UnexpectedToken;
        }
        _.pos += 1;

        return AttrSelector{
            name: name,
            op: op,
            value: val,
            case_insensitive: ci,
        };
    }

    fn parsePseudoSelector(*_): PseudoSelector ! SelectorError {
        _.pos += 1; // skip ':'
        if (_.pos >= _.src.len || !isIdentStart(_.src[_.pos])) {
            return SelectorError.UnexpectedToken;
        }
        const name = _.readIdent();

        if (_.pos < _.src.len && _.src[_.pos] == '(') {
            _.pos += 1; // skip '('
            if (std.mem.eql(u8, name, "nth-child")) {
                const start = _.pos;
                while (_.pos < _.src.len && _.src[_.pos] != ')') {
                    _.pos += 1;
                }
                if (_.pos >= _.src.len) {
                    return SelectorError.UnclosedParen;
                }
                const arg = std.mem.trim(u8, _.src[start.._.pos], " \t\r\n");
                _.pos += 1; // skip ')'
                const ab = SelectorParser.parseNthExpr(arg)?;
                return PseudoSelector{
                    kind: .NthChild,
                    nth_a: ab.a,
                    nth_b: ab.b,
                };
            } else if (std.mem.eql(u8, name, "not")) {
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return SelectorError.UnclosedParen;
                }
                if (_.src[_.pos] == ')') {
                    return SelectorError.EmptySelector;
                }
                const inner = _.parseCompoundSelector()?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return SelectorError.UnclosedParen;
                }
                if (_.src[_.pos] != ')') {
                    return SelectorError.UnexpectedToken;
                }
                _.pos += 1; // skip ')'
                let ptr = unsafe { _.alloc.create(CompoundSelector) } catch {
                    return SelectorError.OutOfMemory;
                };
                unsafe {
                    ptr.* = inner;
                }
                return PseudoSelector{
                    kind: .Not,
                    not_sel: ptr,
                };
            } else {
                // Consume until ')' to check for UnclosedParen vs UnsupportedPseudo
                while (_.pos < _.src.len && _.src[_.pos] != ')') {
                    _.pos += 1;
                }
                if (_.pos >= _.src.len) {
                    return SelectorError.UnclosedParen;
                }
                return SelectorError.UnsupportedPseudo;
            }
        }

        if (std.mem.eql(u8, name, "first-child")) {
            return PseudoSelector{ kind: .FirstChild };
        }
        if (std.mem.eql(u8, name, "last-child")) {
            return PseudoSelector{ kind: .LastChild };
        }
        if (std.mem.eql(u8, name, "only-child")) {
            return PseudoSelector{ kind: .OnlyChild };
        }
        if (std.mem.eql(u8, name, "empty")) {
            return PseudoSelector{ kind: .Empty };
        }
        return SelectorError.UnsupportedPseudo;
    }

    static fn parseNthExpr(raw: []const u8): NthPair ! SelectorError {
        if (raw.len == 0) {
            return SelectorError.InvalidNthExpr;
        }
        if (std.ascii.eqlIgnoreCase(raw, "odd")) {
            return NthPair{ a: 2, b: 1 };
        }
        if (std.ascii.eqlIgnoreCase(raw, "even")) {
            return NthPair{ a: 2, b: 0 };
        }

        // Find 'n' or 'N'
        let n_pos: usize? = null;
        let i: usize = 0;
        while (i < raw.len) : (i += 1) {
            if (raw[i] == 'n' || raw[i] == 'N') {
                if (n_pos != null) {
                    return SelectorError.InvalidNthExpr;
                }
                n_pos = i;
            }
        }

        if (np := n_pos) {
            const a_str = std.mem.trim(u8, raw[0..np], " \t");
            let a: i32 = 1;
            if (a_str.len == 0 || std.mem.eql(u8, a_str, "+")) {
                a = 1;
            } else if (std.mem.eql(u8, a_str, "-")) {
                a = -1;
            } else {
                a = std.fmt.parseInt(i32, a_str, 10) catch {
                    return SelectorError.InvalidNthExpr;
                };
            }

            const rest = std.mem.trim(u8, raw[(np + 1)..], " \t");
            if (rest.len == 0) {
                return NthPair{ a: a, b: 0 };
            }
            if (rest[0] != '+' && rest[0] != '-') {
                return SelectorError.InvalidNthExpr;
            }
            const sign: i32 = if (rest[0] == '-') -1 else 1;
            const b_str = std.mem.trim(u8, rest[1..], " \t");
            if (b_str.len == 0) {
                return SelectorError.InvalidNthExpr;
            }
            const b_mag = std.fmt.parseInt(i32, b_str, 10) catch {
                return SelectorError.InvalidNthExpr;
            };
            if (b_mag < 0) {
                return SelectorError.InvalidNthExpr;
            }
            return NthPair{ a: a, b: sign * b_mag };
        }

        const b_only = std.fmt.parseInt(i32, raw, 10) catch {
            return SelectorError.InvalidNthExpr;
        };
        return NthPair{ a: 0, b: b_only };
    }
}

// ============================================================================
// Unified Extended Selector Engine (Playwright + Puppeteer P-Selector)
// Zero-heap-allocation parser & JS query compiler with @Vector(16, u8) SIMD
// Supports: css=, xpath=, //, text=, role=, aria/, pierce/, >>>, >>>>, >>,
//           testid=, ::-p-text(...), ::-p-xpath(...), ::-p-aria(...)
// ============================================================================

pub err ExtSelectorError {
    BufferTooSmall,
    EmptySelector,
    InvalidSelector,
}

pub enum ExtSelectorKind {
    Css,
    XPath,
    Text,
    Role,
    Aria,
    Pierce,
    TestId,
    Custom,
}

pub enum ExtSelectorCombinator {
    None,
    Descendent, // >>> (Deep Shadow DOM descendent)
    Child,      // >>>> (Deep Shadow DOM direct child)
    Chain,      // >> (Playwright chained engine)
}

pub struct ExtSelectorSegment {
    kind: ExtSelectorKind = ExtSelectorKind.Css,
    combinator: ExtSelectorCombinator = ExtSelectorCombinator.None,
    name: []const u8 = "",
    value: []const u8 = "",
    exact: bool = false,
}

pub struct ExtRoleOptions {
    name: []const u8 = "",
    exact: bool = false,
    checked: bool? = null,
    disabled: bool? = null,
    pressed: bool? = null,
    selected: bool? = null,
    level: i32 = 0,
}

pub struct ParsedExtSelector {
    segments: [16]ExtSelectorSegment = undefined,
    count: usize = 0,
    is_pure_css: bool = true,
    has_xpath: bool = false,
    has_aria: bool = false,
    has_pierce: bool = false,
    has_role: bool = false,
    has_testid: bool = false,
    unquote_buf: [512]u8 = undefined,
    unquote_used: usize = 0,

    pub fn slice(): []const ExtSelectorSegment {
        return _.segments[0.._.count];
    }

    pub fn pushSegment(*_, seg: ExtSelectorSegment) {
        if (_.count < 16) {
            _.segments[_.count] = seg;
            _.count += 1;
        }
    }

    fn allocUnquoted(*_, raw: []const u8): []const u8 {
        if (raw.len == 0) return "";
        let src = raw;
        if (src.len >= 2) {
            const first = src[0];
            const last = src[src.len - 1];
            if ((first == '"' || first == '\'') && last == first) {
                src = src[1 .. src.len - 1];
            }
        }
        const avail = _.unquote_buf.len - _.unquote_used;
        if (avail == 0) return src;
        const start = _.unquote_used;
        let i: usize = 0;
        while (i < src.len && (_.unquote_used - start) < avail) {
            if (src[i] == '\\' && i + 1 < src.len) {
                i += 1;
            }
            _.unquote_buf[_.unquote_used] = src[i];
            _.unquote_used += 1;
            i += 1;
        }
        return _.unquote_buf[start.._.unquote_used];
    }
}

/// 16-lane @Vector(16, u8) SIMD scan checking if selector contains combinator or pseudo markers (`>`, `:`, `[`).
pub fn hasComplexSelectorSimd(sel: []const u8): bool {
    if (sel.len == 0) return false;
    let found = false;
    zig {
        const Vec = @Vector(16, u8);
        const v_gt: Vec = @splat('>');
        const v_colon: Vec = @splat(':');
        const v_lbr: Vec = @splat('[');
        var i: usize = 0;
        while (i + 16 <= sel.len) : (i += 16) {
            var buf: [16]u8 align(16) = undefined;
            @memcpy(&buf, sel[i .. i + 16]);
            const chunk: Vec = buf;
            const m1 = chunk == v_gt;
            const m2 = chunk == v_colon;
            const m3 = chunk == v_lbr;
            if (@reduce(.Or, m1) or @reduce(.Or, m2) or @reduce(.Or, m3)) {
                found = true;
                break;
            }
        }
        if (!found) {
            while (i < sel.len) : (i += 1) {
                const b = sel[i];
                if (b == '>' or b == ':' or b == '[') {
                    found = true;
                    break;
                }
            }
        }
    }
    return found;
}

/// 16-lane @Vector(16, u8) SIMD pre-check detecting whether a selector contains any extended engine prefix
/// (`css=`, `xpath=`, `//`, `text=`, `role=`, `aria/`, `pierce/`, `testid=`, `>>>`, `>>`, `::-p-`).
pub fn hasCustomPrefixSimd(sel: []const u8): bool {
    if (sel.len == 0) return false;
    let has_trigger = false;
    zig {
        const Vec = @Vector(16, u8);
        const v_eq: Vec = @splat('=');
        const v_slash: Vec = @splat('/');
        const v_gt: Vec = @splat('>');
        const v_colon: Vec = @splat(':');
        var i: usize = 0;
        while (i + 16 <= sel.len) : (i += 16) {
            var buf: [16]u8 align(16) = undefined;
            @memcpy(&buf, sel[i .. i + 16]);
            const chunk: Vec = buf;
            const m1 = chunk == v_eq;
            const m2 = chunk == v_slash;
            const m3 = chunk == v_gt;
            const m4 = chunk == v_colon;
            if (@reduce(.Or, m1) or @reduce(.Or, m2) or @reduce(.Or, m3) or @reduce(.Or, m4)) {
                has_trigger = true;
                break;
            }
        }
        if (!has_trigger) {
            while (i < sel.len) : (i += 1) {
                const ch = sel[i];
                if (ch == '=' or ch == '/' or ch == '>' or ch == ':') {
                    has_trigger = true;
                    break;
                }
            }
        }
    }
    if (!has_trigger) return false;

    if (std.mem.startsWith(u8, sel, "css=")) return true;
    if (std.mem.startsWith(u8, sel, "xpath=")) return true;
    if (std.mem.startsWith(u8, sel, "xpath/")) return true;
    if (std.mem.startsWith(u8, sel, "//") || std.mem.startsWith(u8, sel, "(//")) return true;
    if (std.mem.startsWith(u8, sel, "text=")) return true;
    if (std.mem.startsWith(u8, sel, "text/")) return true;
    if (std.mem.startsWith(u8, sel, "role=")) return true;
    if (std.mem.startsWith(u8, sel, "aria/")) return true;
    if (std.mem.startsWith(u8, sel, "pierce/")) return true;
    if (std.mem.startsWith(u8, sel, "testid=")) return true;
    if (std.mem.startsWith(u8, sel, "data-testid=")) return true;
    if (std.mem.startsWith(u8, sel, "internal:")) return true;
    if (std.mem.indexOf(u8, sel, ">>>") != null) return true;
    if (std.mem.indexOf(u8, sel, ">>") != null) return true;
    if (std.mem.indexOf(u8, sel, "::-p-") != null) return true;
    return false;
}

/// 16-lane @Vector(16, u8) SIMD byte search for fast delimiter scanning in selectors.
pub fn indexOfByteSimd(haystack: []const u8, needle: u8): usize? {
    let found: usize? = null;
    zig {
        const Vec = @Vector(16, u8);
        const v_needle: Vec = @splat(needle);
        var i: usize = 0;
        while (i + 16 <= haystack.len) : (i += 16) {
            var buf: [16]u8 align(16) = undefined;
            @memcpy(&buf, haystack[i .. i + 16]);
            const chunk: Vec = buf;
            const mask = chunk == v_needle;
            if (@reduce(.Or, mask)) {
                var lane: usize = 0;
                while (lane < 16) : (lane += 1) {
                    if (haystack[i + lane] == needle) {
                        found = i + lane;
                        break;
                    }
                }
                break;
            }
        }
        if (found == null) {
            while (i < haystack.len) : (i += 1) {
                if (haystack[i] == needle) {
                    found = i;
                    break;
                }
            }
        }
    }
    return found;
}

pub struct ExtSelectorParser {
    static fn parseAtomicSegment(res: *ParsedExtSelector, raw_part: []const u8, comb: ExtSelectorCombinator) {
        const part = std.mem.trim(u8, raw_part, " \t\r\n");
        if (part.len == 0) return;

        if (std.mem.startsWith(u8, part, "css=")) {
            const val = std.mem.trim(u8, part[4..], " \t");
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.Css,
                combinator: comb,
                name: "css",
                value: val,
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "xpath=")) {
            res.is_pure_css = false;
            res.has_xpath = true;
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.XPath,
                combinator: comb,
                name: "xpath",
                value: std.mem.trim(u8, part[6..], " \t"),
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "xpath/")) {
            res.is_pure_css = false;
            res.has_xpath = true;
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.XPath,
                combinator: comb,
                name: "xpath",
                value: std.mem.trim(u8, part[6..], " \t"),
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "//") || std.mem.startsWith(u8, part, "(//")) {
            res.is_pure_css = false;
            res.has_xpath = true;
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.XPath,
                combinator: comb,
                name: "xpath",
                value: part,
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "text=")) {
            res.is_pure_css = false;
            const raw_val = std.mem.trim(u8, part[5..], " \t");
            const is_quoted = raw_val.len >= 2 && ((raw_val[0] == '"' && raw_val[raw_val.len - 1] == '"') || (raw_val[0] == '\'' && raw_val[raw_val.len - 1] == '\''));
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.Text,
                combinator: comb,
                name: "text",
                value: res.allocUnquoted(raw_val),
                exact: is_quoted,
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "text/")) {
            res.is_pure_css = false;
            const raw_val = std.mem.trim(u8, part[5..], " \t");
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.Text,
                combinator: comb,
                name: "text",
                value: res.allocUnquoted(raw_val),
                exact: false,
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "role=")) {
            res.is_pure_css = false;
            res.has_role = true;
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.Role,
                combinator: comb,
                name: "role",
                value: std.mem.trim(u8, part[5..], " \t"),
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "internal:role=")) {
            res.is_pure_css = false;
            res.has_role = true;
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.Role,
                combinator: comb,
                name: "role",
                value: std.mem.trim(u8, part[14..], " \t"),
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "aria/")) {
            res.is_pure_css = false;
            res.has_aria = true;
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.Aria,
                combinator: comb,
                name: "aria",
                value: res.allocUnquoted(std.mem.trim(u8, part[5..], " \t")),
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "pierce/")) {
            res.is_pure_css = false;
            res.has_pierce = true;
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.Pierce,
                combinator: comb,
                name: "pierce",
                value: std.mem.trim(u8, part[7..], " \t"),
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "testid=")) {
            res.is_pure_css = false;
            res.has_testid = true;
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.TestId,
                combinator: comb,
                name: "testid",
                value: res.allocUnquoted(std.mem.trim(u8, part[7..], " \t")),
                exact: true,
            });
            return;
        }
        if (std.mem.startsWith(u8, part, "data-testid=")) {
            res.is_pure_css = false;
            res.has_testid = true;
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.TestId,
                combinator: comb,
                name: "testid",
                value: res.allocUnquoted(std.mem.trim(u8, part[12..], " \t")),
                exact: true,
            });
            return;
        }

        res.pushSegment(ExtSelectorSegment{
            kind: ExtSelectorKind.Css,
            combinator: comb,
            name: "css",
            value: part,
        });
    }

    pub static fn parse(selector: []const u8): ParsedExtSelector {
        let res = ParsedExtSelector{};
        const trimmed = std.mem.trim(u8, selector, " \t\r\n");
        if (trimmed.len == 0) return res;

        // Fast-path: pure CSS (checked with @Vector(16, u8) SIMD)
        if (!hasCustomPrefixSimd(trimmed)) {
            res.pushSegment(ExtSelectorSegment{
                kind: ExtSelectorKind.Css,
                name: "css",
                value: trimmed,
            });
            return res;
        }

        // Single-prefix XPath fast-path so `//div[@a='>>']` isn't split by combinators
        if (std.mem.startsWith(u8, trimmed, "xpath=") || std.mem.startsWith(u8, trimmed, "xpath/") || std.mem.startsWith(u8, trimmed, "//") || std.mem.startsWith(u8, trimmed, "(//")) {
            ExtSelectorParser.parseAtomicSegment(&res, trimmed, ExtSelectorCombinator.None);
            return res;
        }

        // General tokenizer: supports >>>>, >>>, >>, ::-p-<name>(<arg>), and per-segment prefixes
        let pos: usize = 0;
        let seg_start: usize = 0;
        let pending_comb = ExtSelectorCombinator.None;
        let in_quote: u8 = 0;

        while (pos < trimmed.len) {
            const ch = trimmed[pos];
            if (in_quote != 0) {
                if (ch == '\\' && pos + 1 < trimmed.len) {
                    pos += 2;
                    continue;
                }
                if (ch == in_quote) in_quote = 0;
                pos += 1;
                continue;
            }
            if (ch == '"' || ch == '\'') {
                in_quote = ch;
                pos += 1;
                continue;
            }

            // Check for >>>>, >>>, or >>
            if (pos + 2 <= trimmed.len && trimmed[pos] == '>' && trimmed[pos + 1] == '>') {
                const prefix = std.mem.trim(u8, trimmed[seg_start..pos], " \t");
                if (prefix.len > 0) {
                    ExtSelectorParser.parseAtomicSegment(&res, prefix, pending_comb);
                }
                res.is_pure_css = false;
                if (pos + 4 <= trimmed.len && trimmed[pos + 2] == '>' && trimmed[pos + 3] == '>') {
                    res.has_pierce = true;
                    res.pushSegment(ExtSelectorSegment{
                        kind: ExtSelectorKind.Pierce,
                        combinator: ExtSelectorCombinator.Child,
                        name: "pierce-child",
                    });
                    pending_comb = ExtSelectorCombinator.Child;
                    pos += 4;
                } else if (pos + 3 <= trimmed.len && trimmed[pos + 2] == '>') {
                    res.has_pierce = true;
                    res.pushSegment(ExtSelectorSegment{
                        kind: ExtSelectorKind.Pierce,
                        combinator: ExtSelectorCombinator.Descendent,
                        name: "pierce-descendent",
                    });
                    pending_comb = ExtSelectorCombinator.Descendent;
                    pos += 3;
                } else {
                    pending_comb = ExtSelectorCombinator.Chain;
                    pos += 2;
                }
                while (pos < trimmed.len && (trimmed[pos] == ' ' || trimmed[pos] == '\t')) {
                    pos += 1;
                }
                seg_start = pos;
                continue;
            }

            // Check for ::-p-<name>(<arg>)
            if (pos + 5 <= trimmed.len && std.mem.eql(u8, trimmed[pos .. pos + 5], "::-p-")) {
                const css_prefix = std.mem.trim(u8, trimmed[seg_start..pos], " \t");
                if (css_prefix.len > 0) {
                    ExtSelectorParser.parseAtomicSegment(&res, css_prefix, pending_comb);
                    pending_comb = ExtSelectorCombinator.None;
                }
                res.is_pure_css = false;
                const name_start = pos + 5;
                let name_end = name_start;
                while (name_end < trimmed.len && trimmed[name_end] != '(' && trimmed[name_end] != ' ') {
                    name_end += 1;
                }
                const pname = trimmed[name_start..name_end];
                let arg_val: []const u8 = "";
                if (name_end < trimmed.len && trimmed[name_end] == '(') {
                    let depth: i32 = 1;
                    let arg_pos = name_end + 1;
                    let arg_quote: u8 = 0;
                    while (arg_pos < trimmed.len && depth > 0) {
                        const c = trimmed[arg_pos];
                        if (arg_quote != 0) {
                            if (c == '\\' && arg_pos + 1 < trimmed.len) {
                                arg_pos += 2;
                                continue;
                            }
                            if (c == arg_quote) arg_quote = 0;
                        } else {
                            if (c == '"' || c == '\'') {
                                arg_quote = c;
                            } else if (c == '(') {
                                depth += 1;
                            } else if (c == ')') {
                                depth -= 1;
                                if (depth == 0) break;
                            }
                        }
                        arg_pos += 1;
                    }
                    arg_val = res.allocUnquoted(trimmed[name_end + 1 .. arg_pos]);
                    pos = if (arg_pos < trimmed.len) arg_pos + 1 else arg_pos;
                } else {
                    pos = name_end;
                }

                let kind = ExtSelectorKind.Custom;
                if (std.mem.eql(u8, pname, "text")) {
                    kind = ExtSelectorKind.Text;
                } else if (std.mem.eql(u8, pname, "xpath")) {
                    kind = ExtSelectorKind.XPath;
                    res.has_xpath = true;
                } else if (std.mem.eql(u8, pname, "aria")) {
                    kind = ExtSelectorKind.Aria;
                    res.has_aria = true;
                }
                res.pushSegment(ExtSelectorSegment{
                    kind: kind,
                    combinator: pending_comb,
                    name: pname,
                    value: arg_val,
                });
                pending_comb = ExtSelectorCombinator.None;
                while (pos < trimmed.len && (trimmed[pos] == ' ' || trimmed[pos] == '\t')) {
                    pos += 1;
                }
                seg_start = pos;
                continue;
            }
            pos += 1;
        }

        if (seg_start < trimmed.len) {
            const tail = std.mem.trim(u8, trimmed[seg_start..], " \t");
            if (tail.len > 0) {
                ExtSelectorParser.parseAtomicSegment(&res, tail, pending_comb);
            }
        }
        return res;
    }
}

pub struct ExtSelectorCompiler {
    /// Safely escape single quotes, double quotes, backslashes and control newlines for JS string literals.
    pub static fn escapeJsString(input: []const u8, out_buf: []u8): ([]const u8)!ExtSelectorError {
        let pos: usize = 0;
        let i: usize = 0;
        while (i < input.len) : (i += 1) {
            const c = input[i];
            if (c == '\\' || c == '\'' || c == '"') {
                if (pos + 2 > out_buf.len) return ExtSelectorError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = c;
                pos += 2;
            } else if (c == '\n') {
                if (pos + 2 > out_buf.len) return ExtSelectorError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = 'n';
                pos += 2;
            } else if (c == '\r') {
                if (pos + 2 > out_buf.len) return ExtSelectorError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = 'r';
                pos += 2;
            } else if (c == '\t') {
                if (pos + 2 > out_buf.len) return ExtSelectorError.BufferTooSmall;
                out_buf[pos] = '\\';
                out_buf[pos + 1] = 't';
                pos += 2;
            } else {
                if (pos + 1 > out_buf.len) return ExtSelectorError.BufferTooSmall;
                out_buf[pos] = c;
                pos += 1;
            }
        }
        return out_buf[0..pos];
    }

    pub static fn buildRole(role: []const u8, opts: ExtRoleOptions, out_buf: []u8): ([]const u8)!ExtSelectorError {
        let pos: usize = 0;
        const head = std.fmt.bufPrint(out_buf[pos..], "role={s}", .{role}) catch return ExtSelectorError.BufferTooSmall;
        pos += head.len;
        if (opts.name.len > 0) {
            const exact_str: []const u8 = if (opts.exact) "s" else "i";
            const part = std.fmt.bufPrint(out_buf[pos..], "[name=\"{s}\"{s}]", .{ opts.name, exact_str }) catch return ExtSelectorError.BufferTooSmall;
            pos += part.len;
        }
        if (c := opts.checked) {
            const cs: []const u8 = if (c) "true" else "false";
            const part = std.fmt.bufPrint(out_buf[pos..], "[checked={s}]", .{cs}) catch return ExtSelectorError.BufferTooSmall;
            pos += part.len;
        }
        if (d := opts.disabled) {
            const ds: []const u8 = if (d) "true" else "false";
            const part = std.fmt.bufPrint(out_buf[pos..], "[disabled={s}]", .{ds}) catch return ExtSelectorError.BufferTooSmall;
            pos += part.len;
        }
        if (opts.level > 0) {
            const part = std.fmt.bufPrint(out_buf[pos..], "[level={d}]", .{opts.level}) catch return ExtSelectorError.BufferTooSmall;
            pos += part.len;
        }
        return out_buf[0..pos];
    }

    pub static fn buildText(text: []const u8, exact: bool, out_buf: []u8): ([]const u8)!ExtSelectorError {
        if (exact) {
            return std.fmt.bufPrint(out_buf, "text=\"{s}\"", .{text}) catch return ExtSelectorError.BufferTooSmall;
        }
        return std.fmt.bufPrint(out_buf, "text={s}", .{text}) catch return ExtSelectorError.BufferTooSmall;
    }

    pub static fn buildTestId(test_id: []const u8, out_buf: []u8): ([]const u8)!ExtSelectorError {
        return std.fmt.bufPrint(out_buf, "testid={s}", .{test_id}) catch return ExtSelectorError.BufferTooSmall;
    }

    pub static fn chain(base: []const u8, sub: []const u8, out_buf: []u8): ([]const u8)!ExtSelectorError {
        if (base.len == 0) {
            return std.fmt.bufPrint(out_buf, "{s}", .{sub}) catch return ExtSelectorError.BufferTooSmall;
        }
        return std.fmt.bufPrint(out_buf, "{s} >> {s}", .{ base, sub }) catch return ExtSelectorError.BufferTooSmall;
    }

    /// Compile any extended selector (`css=`, `xpath=`, `//`, `text=`, `role=`, `aria/`, `pierce/`, `>>>`, `testid=`)
    /// into a self-contained executable DOM query JS IIFE expression with safe string escaping.
    pub static fn toJsQuery(selector: []const u8, action_js: []const u8, out_buf: []u8): ([]const u8)!ExtSelectorError {
        const parsed = ExtSelectorParser.parse(selector);
        if (parsed.count == 0) return ExtSelectorError.EmptySelector;

        let esc_buf: [1024]u8 = undefined;
        let esc_buf2: [1024]u8 = undefined;

        // Deep shadow DOM pierce via `>>>` or `>>>>` (e.g. `my-host >>> button.ok`)
        if (parsed.has_pierce && parsed.count >= 2) {
            const first = parsed.segments[0];
            const last = parsed.segments[parsed.count - 1];
            if (first.kind == ExtSelectorKind.Css && last.kind == ExtSelectorKind.Css && last.value.len > 0) {
                const esc_host = ExtSelectorCompiler.escapeJsString(first.value, &esc_buf)?;
                const esc_inner = ExtSelectorCompiler.escapeJsString(last.value, &esc_buf2)?;
                return std.fmt.bufPrint(
                    out_buf,
                    "(() => {{ const walk = (r, s) => {{ if (!r) return null; const hit = r.querySelector ? r.querySelector(s) : null; if (hit) return hit; const w = document.createTreeWalker(r, NodeFilter.SHOW_ELEMENT); let n; while ((n = w.nextNode())) {{ if (n.shadowRoot) {{ const f = walk(n.shadowRoot, s); if (f) return f; }} }} return null; }}; const host = document.querySelector('{s}'); const el = host ? walk(host.shadowRoot || host, '{s}') : null; {s} }})()",
                    .{ esc_host, esc_inner, action_js },
                ) catch return ExtSelectorError.BufferTooSmall;
            }
        }

        const seg = parsed.segments[0];
        switch (seg.kind) {
            ExtSelectorKind.Css => {
                const esc = ExtSelectorCompiler.escapeJsString(seg.value, &esc_buf)?;
                return std.fmt.bufPrint(
                    out_buf,
                    "(() => {{ const el = document.querySelector('{s}'); {s} }})()",
                    .{ esc, action_js },
                ) catch return ExtSelectorError.BufferTooSmall;
            },
            ExtSelectorKind.TestId => {
                const esc = ExtSelectorCompiler.escapeJsString(seg.value, &esc_buf)?;
                return std.fmt.bufPrint(
                    out_buf,
                    "(() => {{ const el = document.querySelector('[data-testid=\"{s}\"]'); {s} }})()",
                    .{ esc, action_js },
                ) catch return ExtSelectorError.BufferTooSmall;
            },
            ExtSelectorKind.XPath => {
                const esc = ExtSelectorCompiler.escapeJsString(seg.value, &esc_buf)?;
                return std.fmt.bufPrint(
                    out_buf,
                    "(() => {{ const el = document.evaluate('{s}', document, null, XPathResult.FIRST_ORDERED_NODE_TYPE, null).singleNodeValue; {s} }})()",
                    .{ esc, action_js },
                ) catch return ExtSelectorError.BufferTooSmall;
            },
            ExtSelectorKind.Text => {
                const esc = ExtSelectorCompiler.escapeJsString(seg.value, &esc_buf)?;
                if (seg.exact) {
                    return std.fmt.bufPrint(
                        out_buf,
                        "(() => {{ const w = document.createTreeWalker(document.body || document, NodeFilter.SHOW_ELEMENT); let el = null, n; while ((n = w.nextNode())) {{ if ((n.textContent || '').trim() === '{s}') {{ el = n; break; }} }} {s} }})()",
                        .{ esc, action_js },
                    ) catch return ExtSelectorError.BufferTooSmall;
                }
                return std.fmt.bufPrint(
                    out_buf,
                    "(() => {{ const w = document.createTreeWalker(document.body || document, NodeFilter.SHOW_ELEMENT); let el = null, n; while ((n = w.nextNode())) {{ if ((n.textContent || '').includes('{s}')) {{ el = n; break; }} }} {s} }})()",
                    .{ esc, action_js },
                ) catch return ExtSelectorError.BufferTooSmall;
            },
            ExtSelectorKind.Role => {
                // Split optional `[name="..."]` suffix from base role name
                const bracket_idx = indexOfByteSimd(seg.value, '[');
                const role_name = if (bi := bracket_idx) seg.value[0..bi] else seg.value;
                const esc_role = ExtSelectorCompiler.escapeJsString(role_name, &esc_buf)?;
                return std.fmt.bufPrint(
                    out_buf,
                    "(() => {{ const el = document.querySelector('[role=\"{s}\"]'); {s} }})()",
                    .{ esc_role, action_js },
                ) catch return ExtSelectorError.BufferTooSmall;
            },
            ExtSelectorKind.Aria => {
                const esc = ExtSelectorCompiler.escapeJsString(seg.value, &esc_buf)?;
                return std.fmt.bufPrint(
                    out_buf,
                    "(() => {{ const el = document.querySelector('[aria-label=\"{s}\"]'); {s} }})()",
                    .{ esc, action_js },
                ) catch return ExtSelectorError.BufferTooSmall;
            },
            ExtSelectorKind.Pierce => {
                const esc = ExtSelectorCompiler.escapeJsString(seg.value, &esc_buf)?;
                return std.fmt.bufPrint(
                    out_buf,
                    "(() => {{ const walk = (r, s) => {{ const hit = r.querySelector ? r.querySelector(s) : null; if (hit) return hit; const w = document.createTreeWalker(r, NodeFilter.SHOW_ELEMENT); let n; while ((n = w.nextNode())) {{ if (n.shadowRoot) {{ const f = walk(n.shadowRoot, s); if (f) return f; }} }} return null; }}; const el = walk(document, '{s}'); {s} }})()",
                    .{ esc, action_js },
                ) catch return ExtSelectorError.BufferTooSmall;
            },
            ExtSelectorKind.Custom => {
                const esc = ExtSelectorCompiler.escapeJsString(seg.value, &esc_buf)?;
                return std.fmt.bufPrint(
                    out_buf,
                    "(() => {{ const el = document.querySelector('{s}'); {s} }})()",
                    .{ esc, action_js },
                ) catch return ExtSelectorError.BufferTooSmall;
            },
        }
    }
}
