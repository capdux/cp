// Source: npm/svg-parser@2.1.0 (https://github.com/Rich-Harris/svg-parser, MIT) | Upstream LOC: 239 -> CP LOC: 282 (118.0%)
const std = @import("std");
pub const MAX_SNIPPET_WIDTH: usize = 80;
pub const SNIPPET_CONTEXT_LINES: usize = 1;
pub struct Location { pub line: usize, pub column: usize, pub character: usize }
pub struct LocateOptions { pub start_index: usize = 0, pub offset_line: usize = 0, pub offset_column: usize = 0 }
pub struct CroppedLine { pub line: []u8, pub column: usize }
pub const SvgParseError = error {
    EmptyInput, ExpectedCloseBracket, ExpectedCommentEnd, ExpectedCdataEnd,
    ExpectedTagName, MismatchedClosingTag, UnexpectedCharacter, UnexpectedEndOfInput, OutOfMemory,
};
pub type PropertyValue = union(enum) { boolean: bool, number: f64, text: []u8 };
pub struct Property { pub name: []u8, pub value: PropertyValue }
pub const NodeKind = enum { root, element, text, cdata };

/// HAST-compatible SVG AST node returned by `parse`.
pub struct Node {
    pub kind: NodeKind, pub tag_name: ([]u8)?, pub value: ([]u8)?, pub metadata: ([]u8)?,
    pub properties: std.ArrayListUnmanaged(Property), pub children: std.ArrayListUnmanaged(*Node),

    pub static fn create(alloc: std.mem.Allocator, kind: NodeKind, tag_name: ([]const u8)?, val: ([]const u8)?): SvgParseError!*Node {
        let node = try alloc.create(Node);
        errdefer alloc.destroy(node);
        const tn: ([]u8)? = if (t := tag_name) try alloc.dupe(u8, t) else null;
        errdefer if (t := tn) alloc.free(t);
        const v: ([]u8)? = if (s := val) try alloc.dupe(u8, s) else null;
        node.* = Node {
            kind: kind, tag_name: tn, value: v, metadata: null,
            properties: std.ArrayListUnmanaged(Property).empty, children: std.ArrayListUnmanaged(*Node).empty,
        };
        return node;
    }
    pub fn getProperty(name: []const u8): PropertyValue? {
        for (prop of _.properties.items) { if (std.mem.eql(u8, prop.name, name)) return prop.value; }
        return null;
    }
    pub fn destroy(*_, alloc: std.mem.Allocator) {
        if (tn := _.tag_name) alloc.free(tn);
        if (v := _.value) alloc.free(v);
        if (m := _.metadata) alloc.free(m);
        for (prop of _.properties.items) { alloc.free(prop.name); switch (prop.value) { .text => |s| alloc.free(s), else => {} } }
        _.properties.deinit(alloc);
        for (child of _.children.items) child.destroy(alloc);
        _.children.deinit(alloc);
        alloc.destroy(_);
    }
}

fn isValidNameChar(c: u8): bool { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ':' || c == '_' || c == '-'; }
fn isWhitespace(c: u8): bool { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == 0x0b || c == 0x0c; }
fn isQuoteMark(c: u8): bool { return c == '\'' || c == '"'; }
fn hasNonWhitespace(s: []const u8): bool { for (c of s) if (!isWhitespace(c)) return true; return false; }
fn isDoctype(s: []const u8): bool {
    if (s.len < 7) return false;
    const exp: []const u8 = "doctype";
    let k: usize = 0;
    while (k < 7) { const ch = s[k]; if ((if (ch >= 'A' && ch <= 'Z') ch + 32 else ch) != exp[k]) return false; k += 1; }
    return true;
}

/// Locate the line and column for byte offset `index` in `source` (mirrors `locate-character`).
pub fn locate(source: []const u8, index: usize, options: LocateOptions): Location? {
    if (index > source.len) return null;
    let line: usize = 0;
    let line_start: usize = 0;
    let idx: usize = 0;
    while (idx < index && idx < source.len) {
        if (source[idx] == '\n') { line += 1; line_start = idx + 1; }
        idx += 1;
    }
    return Location { line: options.offset_line + line, column: options.offset_column + (index - line_start), character: index };
}

/// Expand tabs to two spaces and crop long lines around `column` for error snippets.
pub fn cropLine(alloc: std.mem.Allocator, line: []const u8, column: usize): !CroppedLine {
    let exp = std.ArrayListUnmanaged(u8).empty;
    defer exp.deinit(alloc);
    let exp_col: usize = 0;
    let idx: usize = 0;
    while (idx < line.len) {
        if (line[idx] == '\t') { try exp.appendSlice(alloc, "  "); if (idx < column) exp_col += 2; }
        else { try exp.append(alloc, line[idx]); if (idx < column) exp_col += 1; }
        idx += 1;
    }
    if (exp.items.len <= MAX_SNIPPET_WIDTH && exp_col < MAX_SNIPPET_WIDTH) {
        return CroppedLine { line: try alloc.dupe(u8, exp.items), column: exp_col };
    }
    const cw: usize = 78;
    const max_s: usize = if (exp.items.len > cw) exp.items.len - cw else 0;
    const des: usize = if (exp_col > cw / 2) exp_col - cw / 2 else 0;
    const start: usize = if (des < max_s) des else max_s;
    const end: usize = if (start + cw < exp.items.len) start + cw else exp.items.len;
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    if (start > 0) try out.appendSlice(alloc, "\xe2\x80\xa6");
    try out.appendSlice(alloc, exp.items[start..end]);
    if (end < exp.items.len) try out.appendSlice(alloc, "\xe2\x80\xa6");
    return CroppedLine { line: try out.toOwnedSlice(alloc), column: (if (start > 0) @as(usize, 1) else @as(usize, 0)) + (exp_col - start) };
}

/// Build a contextual code snippet with a `^` caret pointing at `(line, column)`.
pub fn getSnippet(alloc: std.mem.Allocator, source: []const u8, line: usize, column: usize): ![]u8 {
    let lines = std.ArrayListUnmanaged([]const u8).empty;
    defer lines.deinit(alloc);
    let start: usize = 0;
    let idx: usize = 0;
    while (idx < source.len) {
        if (source[idx] == '\n') { try lines.append(alloc, source[start..idx]); start = idx + 1; }
        idx += 1;
    }
    try lines.append(alloc, source[start..source.len]);

    const first: usize = if (line > SNIPPET_CONTEXT_LINES) line - SNIPPET_CONTEXT_LINES else 0;
    const last: usize = if (line + SNIPPET_CONTEXT_LINES < lines.items.len - 1) line + SNIPPET_CONTEXT_LINES else lines.items.len - 1;
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    if (first > 0) try out.appendSlice(alloc, "\xe2\x80\xa6\n");
    let li: usize = first;
    while (li <= last) {
        let raw = lines.items[li];
        if (raw.len > 0 && raw[raw.len - 1] == '\r') raw = raw[0..(raw.len - 1)];
        const cropped = try cropLine(alloc, raw, if (li == line) column else 0);
        defer alloc.free(cropped.line);
        try out.appendSlice(alloc, cropped.line);
        if (li == line) {
            try out.append(alloc, '\n');
            let sp: usize = 0;
            while (sp < cropped.column) { try out.append(alloc, ' '); sp += 1; }
            try out.append(alloc, '^');
        }
        if (li < last || last < lines.items.len - 1) try out.append(alloc, '\n');
        li += 1;
    }
    if (last < lines.items.len - 1) try out.appendSlice(alloc, "\xe2\x80\xa6");
    return try out.toOwnedSlice(alloc);
}

const ParserState = enum { metadata, neutral, tag, comment, cdata, closing_tag, none };

struct Parser {
    alloc: std.mem.Allocator,
    source: []const u8,
    pos: usize,
    header: std.ArrayListUnmanaged(u8),
    stack: std.ArrayListUnmanaged(*Node),
    current: (*Node)?,
    root: (*Node)?,

    fn allowSpaces(*_) { while (_.pos < _.source.len && isWhitespace(_.source[_.pos])) _.pos += 1; }
    fn getName(*_): []const u8 {
        const s = _.pos;
        while (_.pos < _.source.len && isValidNameChar(_.source[_.pos])) _.pos += 1;
        return _.source[s.._.pos];
    }
    fn getAttributeValue(*_): SvgParseError![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.alloc);
        if (_.pos < _.source.len && isQuoteMark(_.source[_.pos])) {
            const q = _.source[_.pos];
            _.pos += 1;
            let escaped = false;
            while (_.pos < _.source.len) {
                const ch = _.source[_.pos];
                _.pos += 1;
                if (ch == q && !escaped) return try out.toOwnedSlice(_.alloc);
                if (ch == '\\' && !escaped) escaped = true;
                if (escaped) { try out.append(_.alloc, '\\'); try out.append(_.alloc, ch); } else try out.append(_.alloc, ch);
                escaped = false;
            }
        } else {
            while (_.pos < _.source.len && _.source[_.pos] != ' ' && _.source[_.pos] != '>' && _.source[_.pos] != '/') {
                try out.append(_.alloc, _.source[_.pos]);
                _.pos += 1;
            }
        }
        return try out.toOwnedSlice(_.alloc);
    }
    fn getAttribute(*_): SvgParseError!(Property?) {
        if (_.pos >= _.source.len || !isWhitespace(_.source[_.pos])) return null;
        _.allowSpaces();
        const name = _.getName();
        if (name.len == 0) return null;
        const owned_name = try _.alloc.dupe(u8, name);
        errdefer _.alloc.free(owned_name);
        let val: PropertyValue = PropertyValue { boolean: true };
        _.allowSpaces();
        if (_.pos < _.source.len && _.source[_.pos] == '=') {
            _.pos += 1;
            _.allowSpaces();
            const raw = try _.getAttributeValue();
            const trimmed = std.mem.trim(u8, raw, " \t\r\n");
            const parsed: f64? = if (trimmed.len > 0) (std.fmt.parseFloat(f64, trimmed) catch null) else null;
            if (num := parsed) {
                if (!std.math.isNan(num) && !std.math.isInf(num)) { _.alloc.free(raw); val = PropertyValue { number: num }; }
                else val = PropertyValue { text: raw };
            } else val = PropertyValue { text: raw };
        }
        return Property { name: owned_name, value: val };
    }
    fn stepNeutral(*_): SvgParseError!ParserState {
        const s = _.pos;
        while (_.pos < _.source.len && _.source[_.pos] != '<') _.pos += 1;
        const txt = _.source[s.._.pos];
        if (hasNonWhitespace(txt)) { if (cur := _.current) try cur.children.append(_.alloc, try Node.create(_.alloc, .text, null, txt)); }
        return if (_.pos < _.source.len && _.source[_.pos] == '<') .tag else .neutral;
    }
    fn stepTag(*_): SvgParseError!ParserState {
        const ch = _.source[_.pos];
        if (ch == '?') return .neutral;
        if (ch == '!') {
            if (_.pos + 3 <= _.source.len && std.mem.eql(u8, _.source[(_.pos + 1)..(_.pos + 3)], "--")) return .comment;
            if (_.pos + 8 <= _.source.len && std.mem.eql(u8, _.source[(_.pos + 1)..(_.pos + 8)], "[CDATA[")) return .cdata;
            if (_.pos + 8 <= _.source.len && isDoctype(_.source[(_.pos + 1)..(_.pos + 8)])) return .neutral;
        }
        if (ch == '/') return .closing_tag;
        let el = try Node.create(_.alloc, .element, _.getName(), null);
        while (_.pos < _.source.len) { if (attr := try _.getAttribute()) try el.properties.append(_.alloc, attr) else break; }
        let self_closing = false;
        if (_.pos < _.source.len && _.source[_.pos] == '/') { _.pos += 1; self_closing = true; }
        if (_.pos >= _.source.len || _.source[_.pos] != '>') return SvgParseError.ExpectedCloseBracket;
        const el_child: *Node = unsafe { @ptrCast(el) };
        if (cur := _.current) try cur.children.append(_.alloc, el_child) else _.root = el_child;
        if (!self_closing) { _.current = unsafe { @ptrCast(el) }; try _.stack.append(_.alloc, el); }
        return .neutral;
    }
}

/// Parse an SVG string into a HAST-compatible AST rooted at a `.root` `Node`.
/// Mirrors `parse(source)` from `svg-parser@2.1.0`.
pub fn parse(alloc: std.mem.Allocator, source: []const u8): SvgParseError!*Node {
    if (!hasNonWhitespace(source)) return SvgParseError.EmptyInput;
    let p = Parser {
        alloc: alloc, source: source, pos: 0, header: std.ArrayListUnmanaged(u8).empty,
        stack: std.ArrayListUnmanaged(*Node).empty, current: null, root: null,
    };
    defer p.header.deinit(alloc);
    defer p.stack.deinit(alloc);
    errdefer if (r := p.root) r.destroy(alloc);
    let state: ParserState = .metadata;
    while (p.pos < source.len) {
        state = switch (state) {
            .metadata => blk: {
                while (p.pos < source.len && (source[p.pos] != '<' || p.pos + 1 >= source.len || !isValidNameChar(source[p.pos + 1]))) {
                    try p.header.append(alloc, source[p.pos]); p.pos += 1;
                }
                break :blk try p.stepNeutral();
            },
            .neutral => try p.stepNeutral(),
            .tag => try p.stepTag(),
            .comment => blk: {
                const idx = std.mem.indexOfPos(u8, source, p.pos, "-->") ?? return SvgParseError.ExpectedCommentEnd;
                p.pos = idx + 2; break :blk .neutral;
            },
            .cdata => blk: {
                const idx = std.mem.indexOfPos(u8, source, p.pos, "]]>") ?? return SvgParseError.ExpectedCdataEnd;
                if (cur := p.current) try cur.children.append(alloc, try Node.create(alloc, .cdata, null, source[(p.pos + 7)..idx]));
                p.pos = idx + 2; break :blk .neutral;
            },
            .closing_tag => blk: {
                const tn = p.getName();
                if (tn.len == 0) return SvgParseError.ExpectedTagName;
                if (cur := p.current) { if (cn := cur.tag_name) if (!std.mem.eql(u8, tn, cn)) return SvgParseError.MismatchedClosingTag; } else return SvgParseError.MismatchedClosingTag;
                p.allowSpaces();
                if (p.pos >= source.len || source[p.pos] != '>') return SvgParseError.ExpectedCloseBracket;
                if (p.stack.items.len > 0) * = p.stack.pop();
                p.current = if (p.stack.items.len > 0) p.stack.items[p.stack.items.len - 1] else null;
                break :blk .neutral;
            },
            .none => return SvgParseError.UnexpectedCharacter,
        };
        p.pos += 1;
    }
    if (state != .neutral) return SvgParseError.UnexpectedEndOfInput;
    let root_node = try Node.create(alloc, .root, null, null);
    errdefer root_node.destroy(alloc);
    if (el := p.root) {
        if (tn := el.tag_name) if (std.mem.eql(u8, tn, "svg")) { el.metadata = try alloc.dupe(u8, p.header.items); }
        try root_node.children.append(alloc, el);
        p.root = null;
    }
    return root_node;
}
