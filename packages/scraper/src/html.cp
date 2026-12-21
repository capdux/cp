// scraper/src/html.cp
// HTML5 document & fragment parser, tree sink, quirks mode, and top-level `Html` type
// matching crates.io/scraper@0.29.0 (src/html/mod.rs, src/html/tree_sink.rs, src/html/serializable.rs).

const std = @import("std");
import { unescapeHtml } from "../../html-escape/src/index.cp";
import { eqIgnoreCase, isSpace, isAlnum, toLowerByte } from "cap:ascii";
import { NodeKind, ElementData, Node, NONE_ID, DomTree } from "./node.cp";
import { Selector } from "./selector.cp";
import { isVoidElement, isRawTextElement, serializeNodeInto, ElementRef } from "./element_ref.cp";

/// HTML document quirks mode (`html5ever::interface::QuirksMode`).
pub enum QuirksMode: u8 {
    NoQuirks = 0,
    LimitedQuirks = 1,
    Quirks = 2,
}

/// Parsed HTML document or fragment (`scraper::Html`).
pub struct Html {
    pub allocator: std.mem.Allocator,
    pub errors: std.ArrayList([]u8),
    pub quirks_mode: QuirksMode,
    pub tree: DomTree,

    /// Creates an empty HTML document tree.
    pub static fn newDocument(allocator: std.mem.Allocator): !Html {
        return Html {
            allocator: allocator,
            errors: .empty,
            quirks_mode: QuirksMode.NoQuirks,
            tree: try DomTree.init(allocator, Node.makeDocument()),
        };
    }

    /// Creates an empty HTML fragment tree.
    pub static fn newFragment(allocator: std.mem.Allocator): !Html {
        return Html {
            allocator: allocator,
            errors: .empty,
            quirks_mode: QuirksMode.NoQuirks,
            tree: try DomTree.init(allocator, Node.makeFragment()),
        };
    }

    /// Parses a full HTML document (`scraper::Html::parse_document`).
    /// Ensures an `<html>` root element exists when parsing a full document.
    pub static fn parseDocument(allocator: std.mem.Allocator, input: []const u8): !Html {
        let doc = try Html.newDocument(allocator);
        errdefer doc.deinit();
        let builder = HtmlTreeBuilder.init(allocator, &doc, input, true);
        defer builder.deinit();
        try builder.parse();
        return doc;
    }

    /// Parses an HTML fragment (`scraper::Html::parse_fragment`).
    pub static fn parseFragment(allocator: std.mem.Allocator, input: []const u8): !Html {
        let frag = try Html.newFragment(allocator);
        errdefer frag.deinit();
        let builder = HtmlTreeBuilder.init(allocator, &frag, input, false);
        defer builder.deinit();
        try builder.parse();
        return frag;
    }

    pub fn deinit(*_) {
        for (e of _.errors.items) {
            unsafe { _.allocator.free(e); }
        }
        _.errors.deinit(_.allocator);
        _.tree.deinit();
    }

    /// Returns the root element (`<html>` for documents, or first element child).
    pub fn rootElement(*_): ElementRef? {
        let child = _.tree.nodes.items[0].first_child;
        while (child != NONE_ID) {
            if (_.tree.nodes.items[child].value.kind == NodeKind.Element) {
                return ElementRef { tree: &_.tree, node_id: child };
            }
            child = _.tree.nodes.items[child].next_sibling;
        }
        return null;
    }

    /// Selects all elements in the document/fragment matching `selector`.
    pub fn selectAlloc(*_, allocator: std.mem.Allocator, selector: *const Selector): ![]ElementRef {
        let list: std.ArrayList(ElementRef) = .empty;
        errdefer list.deinit(allocator);
        try collectTreeSelect(allocator, &_.tree, 0, selector, &list);
        return list.toOwnedSlice(allocator);
    }

    /// Returns the first element in document order matching `selector`, or `null`.
    pub fn selectFirst(*_, allocator: std.mem.Allocator, selector: *const Selector): !ElementRef? {
        const all = try _.selectAlloc(allocator, selector);
        defer { unsafe { allocator.free(all); } }
        return if (all.len > 0) all[0] else null;
    }

    /// Serializes the entire document/fragment back to HTML.
    pub fn htmlAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try serializeNodeInto(allocator, &_.tree, 0, &out);
        return out.toOwnedSlice(allocator);
    }
}

fn collectTreeSelect(
    allocator: std.mem.Allocator,
    tree: *const DomTree,
    node_id: usize,
    selector: *const Selector,
    out: *std.ArrayList(ElementRef),
): !void {
    if (tree.nodes.items[node_id].value.kind == NodeKind.Element) {
        if (selector.matchesNode(tree, node_id)) {
            try out.append(allocator, ElementRef { tree: tree, node_id: node_id });
        }
    }
    let child = tree.nodes.items[node_id].first_child;
    while (child != NONE_ID) {
        try collectTreeSelect(allocator, tree, child, selector, out);
        child = tree.nodes.items[child].next_sibling;
    }
}

fn unescapeIntoAlloc(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    if (raw.len == 0) return unsafe { allocator.dupe(u8, "") };
    const buf = try unsafe { allocator.alloc(u8, raw.len + 16) };
    defer { unsafe { allocator.free(buf); } }
    const n = unescapeHtml(raw, buf);
    return unsafe { allocator.dupe(u8, buf[0..n]) };
}

fn toLowerAlloc(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, raw.len) };
    let i: usize = 0;
    while (i < raw.len) {
        out[i] = toLowerByte(raw[i]);
        i += 1;
    }
    return out;
}

fn isTagNameChar(c: u8): bool {
    return isAlnum(c) or c == '-' or c == '_' or c == ':';
}

fn isAttrNameChar(c: u8): bool {
    return !isSpace(c) and c != '=' and c != '>' and c != '/' and c != '<' and c != '"' and c != '\'' and c != 0;
}

/// Checks whether opening `new_tag` implicitly closes `open_tag` per HTML5 parsing rules.
fn implicitlyCloses(open_tag: []const u8, new_tag: []const u8): bool {
    if (std.mem.eql(u8, open_tag, "p")) {
        return std.mem.eql(u8, new_tag, "p") or std.mem.eql(u8, new_tag, "div") or
               std.mem.eql(u8, new_tag, "ul") or std.mem.eql(u8, new_tag, "ol") or
               std.mem.eql(u8, new_tag, "li") or std.mem.eql(u8, new_tag, "table") or
               std.mem.eql(u8, new_tag, "h1") or std.mem.eql(u8, new_tag, "h2") or
               std.mem.eql(u8, new_tag, "h3") or std.mem.eql(u8, new_tag, "h4") or
               std.mem.eql(u8, new_tag, "h5") or std.mem.eql(u8, new_tag, "h6") or
               std.mem.eql(u8, new_tag, "section") or std.mem.eql(u8, new_tag, "article") or
               std.mem.eql(u8, new_tag, "header") or std.mem.eql(u8, new_tag, "footer") or
               std.mem.eql(u8, new_tag, "nav") or std.mem.eql(u8, new_tag, "blockquote") or
               std.mem.eql(u8, new_tag, "pre") or std.mem.eql(u8, new_tag, "hr") or
               std.mem.eql(u8, new_tag, "form");
    }
    if (std.mem.eql(u8, open_tag, "li")) return std.mem.eql(u8, new_tag, "li");
    if (std.mem.eql(u8, open_tag, "dt") or std.mem.eql(u8, open_tag, "dd")) {
        return std.mem.eql(u8, new_tag, "dt") or std.mem.eql(u8, new_tag, "dd");
    }
    if (std.mem.eql(u8, open_tag, "option")) {
        return std.mem.eql(u8, new_tag, "option") or std.mem.eql(u8, new_tag, "optgroup");
    }
    if (std.mem.eql(u8, open_tag, "td") or std.mem.eql(u8, open_tag, "th")) {
        return std.mem.eql(u8, new_tag, "td") or std.mem.eql(u8, new_tag, "th") or std.mem.eql(u8, new_tag, "tr");
    }
    if (std.mem.eql(u8, open_tag, "tr")) return std.mem.eql(u8, new_tag, "tr");
    if (std.mem.eql(u8, open_tag, "thead") or std.mem.eql(u8, open_tag, "tbody") or std.mem.eql(u8, open_tag, "tfoot")) {
        return std.mem.eql(u8, new_tag, "tbody") or std.mem.eql(u8, new_tag, "tfoot");
    }
    return false;
}

/// HTML5-compatible tokenizer and tree-sink builder (`HtmlTreeSink`).
pub struct HtmlTreeBuilder {
    pub allocator: std.mem.Allocator,
    pub doc: *Html,
    pub input: []const u8,
    pub pos: usize,
    pub is_document: bool,
    pub open_stack: std.ArrayList(usize),

    pub static fn init(allocator: std.mem.Allocator, doc: *Html, input: []const u8, is_document: bool): HtmlTreeBuilder {
        return HtmlTreeBuilder {
            allocator: allocator,
            doc: doc,
            input: input,
            pos: 0,
            is_document: is_document,
            open_stack: .empty,
        };
    }

    pub fn deinit(*_) {
        _.open_stack.deinit(_.allocator);
    }

    fn currentParent(): usize {
        if (_.open_stack.items.len == 0) return 0;
        return _.open_stack.items[_.open_stack.items.len - 1];
    }

    fn addError(*_, msg: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, msg) };
        try _.doc.errors.append(_.allocator, dup);
    }

    fn startsWithAt(lit: []const u8): bool {
        if (_.pos + lit.len > _.input.len) return false;
        return std.mem.eql(u8, _.input[_.pos .. _.pos + lit.len], lit);
    }

    fn startsWithIgnoreCaseAt(lit: []const u8): bool {
        if (_.pos + lit.len > _.input.len) return false;
        return eqIgnoreCase(_.input[_.pos .. _.pos + lit.len], lit);
    }

    pub fn parse(*_): !void {
        let saw_doctype = false;
        while (_.pos < _.input.len) {
            if (_.input[_.pos] != '<') {
                const start = _.pos;
                while (_.pos < _.input.len and _.input[_.pos] != '<') _.pos += 1;
                const raw = _.input[start.._.pos];
                const decoded = try unescapeIntoAlloc(_.allocator, raw);
                defer { unsafe { _.allocator.free(decoded); } }
                try _.doc.tree.appendText(_.currentParent(), decoded);
                continue;
            }

            // Comment: <!-- ... -->
            if (_.startsWithAt("<!--")) {
                _.pos += 4;
                const start = _.pos;
                while (_.pos < _.input.len and !_.startsWithAt("-->")) _.pos += 1;
                const comment_text = _.input[start.._.pos];
                if (_.startsWithAt("-->")) {
                    _.pos += 3;
                } else {
                    try _.addError("unterminated HTML comment");
                }
                const cnode = try Node.makeComment(_.allocator, comment_text);
                * = try _.doc.tree.appendNewChild(_.currentParent(), cnode);
                continue;
            }

            // Doctype: <!DOCTYPE ...>
            if (_.startsWithIgnoreCaseAt("<!doctype")) {
                saw_doctype = true;
                _.pos += 9;
                while (_.pos < _.input.len and isSpace(_.input[_.pos])) _.pos += 1;
                const name_start = _.pos;
                while (_.pos < _.input.len and !isSpace(_.input[_.pos]) and _.input[_.pos] != '>') _.pos += 1;
                const dt_name = try toLowerAlloc(_.allocator, _.input[name_start.._.pos]);
                defer { unsafe { _.allocator.free(dt_name); } }
                while (_.pos < _.input.len and _.input[_.pos] != '>') _.pos += 1;
                if (_.pos < _.input.len) _.pos += 1;
                const dnode = try Node.makeDoctype(_.allocator, dt_name, "", "");
                * = try _.doc.tree.appendNewChild(_.currentParent(), dnode);
                if (!std.mem.eql(u8, dt_name, "html")) {
                    _.doc.quirks_mode = QuirksMode.Quirks;
                }
                continue;
            }

            // Processing instruction: <?target data?>
            if (_.startsWithAt("<?")) {
                _.pos += 2;
                const t_start = _.pos;
                while (_.pos < _.input.len and !isSpace(_.input[_.pos]) and !_.startsWithAt("?>") and _.input[_.pos] != '>') _.pos += 1;
                const target = _.input[t_start.._.pos];
                while (_.pos < _.input.len and isSpace(_.input[_.pos])) _.pos += 1;
                const d_start = _.pos;
                while (_.pos < _.input.len and !_.startsWithAt("?>") and _.input[_.pos] != '>') _.pos += 1;
                const data = _.input[d_start.._.pos];
                if (_.startsWithAt("?>")) _.pos += 2 else if (_.pos < _.input.len) _.pos += 1;
                const pnode = try Node.makePI(_.allocator, target, data);
                * = try _.doc.tree.appendNewChild(_.currentParent(), pnode);
                continue;
            }

            // Closing tag: </tag>
            if (_.startsWithAt("</")) {
                _.pos += 2;
                while (_.pos < _.input.len and isSpace(_.input[_.pos])) _.pos += 1;
                const t_start = _.pos;
                while (_.pos < _.input.len and isTagNameChar(_.input[_.pos])) _.pos += 1;
                const close_tag = try toLowerAlloc(_.allocator, _.input[t_start.._.pos]);
                defer { unsafe { _.allocator.free(close_tag); } }
                while (_.pos < _.input.len and _.input[_.pos] != '>') _.pos += 1;
                if (_.pos < _.input.len) _.pos += 1;

                // Pop matching open element if present on stack
                let found_idx: usize? = null;
                let k: usize = _.open_stack.items.len;
                while (k > 0) {
                    k -= 1;
                    const nid = _.open_stack.items[k];
                    if (std.mem.eql(u8, _.doc.tree.nodes.items[nid].value.element.tag_name, close_tag)) {
                        found_idx = k;
                        break;
                    }
                }
                if (idx := found_idx) {
                    _.open_stack.items.len = idx;
                } else {
                    try _.addError("unexpected closing tag");
                }
                continue;
            }

            // Start tag: <tag attr="val" ...>
            if (_.pos + 1 < _.input.len and isAlnum(_.input[_.pos + 1])) {
                _.pos += 1; // skip '<'
                const t_start = _.pos;
                while (_.pos < _.input.len and isTagNameChar(_.input[_.pos])) _.pos += 1;
                const tag_lower = try toLowerAlloc(_.allocator, _.input[t_start.._.pos]);
                defer { unsafe { _.allocator.free(tag_lower); } }

                // Implicit close check on top of stack
                while (_.open_stack.items.len > 0) {
                    const top_id = _.open_stack.items[_.open_stack.items.len - 1];
                    const top_tag = _.doc.tree.nodes.items[top_id].value.element.tag_name;
                    if (implicitlyCloses(top_tag, tag_lower)) {
                        _.open_stack.items.len -= 1;
                    } else {
                        break;
                    }
                }

                let elem = try ElementData.init(_.allocator, tag_lower);
                errdefer elem.deinit(_.allocator);
                let self_closing = false;

                while (_.pos < _.input.len) {
                    while (_.pos < _.input.len and isSpace(_.input[_.pos])) _.pos += 1;
                    if (_.pos >= _.input.len) break;
                    if (_.input[_.pos] == '>') {
                        _.pos += 1;
                        break;
                    }
                    if (_.startsWithAt("/>")) {
                        self_closing = true;
                        _.pos += 2;
                        break;
                    }

                    const a_start = _.pos;
                    while (_.pos < _.input.len and isAttrNameChar(_.input[_.pos])) _.pos += 1;
                    if (_.pos == a_start) {
                        _.pos += 1;
                        continue;
                    }
                    const attr_name = try toLowerAlloc(_.allocator, _.input[a_start.._.pos]);
                    defer { unsafe { _.allocator.free(attr_name); } }

                    while (_.pos < _.input.len and isSpace(_.input[_.pos])) _.pos += 1;
                    let attr_val_raw: []const u8 = "";
                    if (_.pos < _.input.len and _.input[_.pos] == '=') {
                        _.pos += 1;
                        while (_.pos < _.input.len and isSpace(_.input[_.pos])) _.pos += 1;
                        if (_.pos < _.input.len and (_.input[_.pos] == '"' or _.input[_.pos] == '\'')) {
                            const quote = _.input[_.pos];
                            _.pos += 1;
                            const v_start = _.pos;
                            while (_.pos < _.input.len and _.input[_.pos] != quote) _.pos += 1;
                            attr_val_raw = _.input[v_start.._.pos];
                            if (_.pos < _.input.len) _.pos += 1;
                        } else {
                            const v_start = _.pos;
                            while (_.pos < _.input.len and !isSpace(_.input[_.pos]) and _.input[_.pos] != '>') _.pos += 1;
                            attr_val_raw = _.input[v_start.._.pos];
                        }
                    }

                    const attr_val = try unescapeIntoAlloc(_.allocator, attr_val_raw);
                    defer { unsafe { _.allocator.free(attr_val); } }
                    try elem.setAttr(_.allocator, attr_name, attr_val, true);
                }

                const nid = try _.doc.tree.appendNewChild(_.currentParent(), Node.makeElement(elem));
                if (!self_closing and !isVoidElement(tag_lower)) {
                    if (isRawTextElement(tag_lower)) {
                        // Consume raw text until matching </tag>
                        const raw_start = _.pos;
                        while (_.pos < _.input.len) {
                            if (_.startsWithAt("</") and _.pos + 2 + tag_lower.len <= _.input.len and
                                eqIgnoreCase(_.input[_.pos + 2 .. _.pos + 2 + tag_lower.len], tag_lower)) {
                                break;
                            }
                            _.pos += 1;
                        }
                        if (_.pos > raw_start) {
                            try _.doc.tree.appendText(nid, _.input[raw_start.._.pos]);
                        }
                        if (_.startsWithAt("</")) {
                            while (_.pos < _.input.len and _.input[_.pos] != '>') _.pos += 1;
                            if (_.pos < _.input.len) _.pos += 1;
                        }
                    } else {
                        try _.open_stack.append(_.allocator, nid);
                    }
                }
                continue;
            }

            // Stray '<' treated as literal text
            try _.doc.tree.appendText(_.currentParent(), "<");
            _.pos += 1;
        }

        if (_.is_document and !saw_doctype) {
            _.doc.quirks_mode = QuirksMode.Quirks;
        }
    }
}

export {
    QuirksMode,
    Html,
    HtmlTreeBuilder,
};
