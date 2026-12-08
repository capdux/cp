// Source: npm/query-selector-shadow-dom@1.0.1 (https://github.com/webdriverio/query-selector-shadow-dom, MIT) | Upstream LOC: 342 -> CP LOC: 334 (97.7%)
const std = @import("std");

pub enum DomNodeType {
    element = 1,
    document = 9,
    document_fragment = 11,
}

pub struct ShadowElement {
    pub nodeType: DomNodeType = .element,
    pub tagName: []const u8,
    pub id: []const u8 = "",
    pub classList: []const []const u8 = &.{},
    pub attrs: []const AttrPair = &.{},
    pub parent: (*ShadowElement)? = null,
    pub host: (*ShadowElement)? = null,
    pub shadowRoot: (*ShadowElement)? = null,
    pub children: std.ArrayList(*ShadowElement) = std.ArrayList(*ShadowElement).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.children.deinit(allocator);
    }

    pub fn matches(selector: []const u8): bool {
        const trimmed = std.mem.trim(u8, selector, " \t\r\n");
        if (trimmed.len == 0) return false;
        if (std.mem.eql(u8, trimmed, "*")) return _.nodeType == .element;
        if (_.nodeType != .element) return false;

        let i: usize = 0;
        let expectedTag: ([]const u8)? = null;
        if (trimmed[0] != '#' && trimmed[0] != '.' && trimmed[0] != '[') {
            while (i < trimmed.len && trimmed[i] != '#' && trimmed[i] != '.' && trimmed[i] != '[') : (i += 1) {}
            expectedTag = trimmed[0..i];
        }
        if (tag := expectedTag) {
            if (!std.ascii.eqlIgnoreCase(_.tagName, tag)) return false;
        }
        while (i < trimmed.len) {
            const ch = trimmed[i];
            if (ch == '#') {
                i += 1;
                const start = i;
                while (i < trimmed.len && trimmed[i] != '#' && trimmed[i] != '.' && trimmed[i] != '[') : (i += 1) {}
                if (!std.mem.eql(u8, _.id, trimmed[start..i])) return false;
            } else if (ch == '.') {
                i += 1;
                const start = i;
                while (i < trimmed.len && trimmed[i] != '#' && trimmed[i] != '.' && trimmed[i] != '[') : (i += 1) {}
                const cls = trimmed[start..i];
                let hasCls = false;
                for (c of _.classList) {
                    if (std.mem.eql(u8, c, cls)) { hasCls = true; break; }
                }
                if (!hasCls) return false;
            } else if (ch == '[') {
                i += 1;
                const start = i;
                while (i < trimmed.len && trimmed[i] != ']') : (i += 1) {}
                const expr = trimmed[start..i];
                if (i < trimmed.len && trimmed[i] == ']') i += 1;
                if (!_.matchesAttr(expr)) return false;
            } else {
                i += 1;
            }
        }
        return true;
    }

    fn matchesAttr(expr: []const u8): bool {
        if (eqPos := std.mem.indexOfScalar(u8, expr, '=')) {
            let op: u8 = '=';
            let nameEnd = eqPos;
            if (eqPos > 0 && (expr[eqPos - 1] == '^' || expr[eqPos - 1] == '$' || expr[eqPos - 1] == '*')) {
                op = expr[eqPos - 1];
                nameEnd = eqPos - 1;
            }
            const name = std.mem.trim(u8, expr[0..nameEnd], " ");
            let val = std.mem.trim(u8, expr[eqPos + 1..], " ");
            if (val.len >= 2 && ((val[0] == '"' && val[val.len - 1] == '"') || (val[0] == '\'' && val[val.len - 1] == '\''))) {
                val = val[1..val.len - 1];
            }
            for (a of _.attrs) {
                if (!std.mem.eql(u8, a.name, name)) continue;
                if (op == '=') return std.mem.eql(u8, a.value, val);
                if (op == '^') return std.mem.startsWith(u8, a.value, val);
                if (op == '$') return std.mem.endsWith(u8, a.value, val);
                if (op == '*') return std.mem.indexOf(u8, a.value, val) != null;
            }
            return false;
        }
        const name = std.mem.trim(u8, expr, " ");
        for (a of _.attrs) {
            if (std.mem.eql(u8, a.name, name)) return true;
        }
        return false;
    }
}

pub struct AttrPair {
    pub name: []const u8,
    pub value: []const u8,
}

fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

fn isCombinator(c: u8): bool {
    return c == '>' || c == '+' || c == '~';
}

pub fn normalizeSelector(allocator: std.mem.Allocator, rawSel: []const u8): ![]u8 {
    const sel = std.mem.trim(u8, rawSel, " \t\n\r");
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    let bracketDepth: usize = 0;
    let parenDepth: usize = 0;
    let quote: u8 = 0;
    let pendingSpace = false;

    while (i < sel.len) {
        const c = sel[i];
        if (quote != 0) {
            try out.append(allocator, c);
            if (c == '\\' && i + 1 < sel.len) {
                i += 1;
                try out.append(allocator, sel[i]);
            } else if (c == quote) {
                quote = 0;
            }
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < sel.len && sel[i + 1] == '*') {
            i += 2;
            while (i + 1 < sel.len && !(sel[i] == '*' && sel[i + 1] == '/')) : (i += 1) {}
            if (i + 1 < sel.len) i += 2;
            if (out.items.len > 0 && bracketDepth == 0 && parenDepth == 0) pendingSpace = true;
            continue;
        }
        if (c == '"' || c == '\'') {
            if (pendingSpace) { try out.append(allocator, ' '); pendingSpace = false; }
            quote = c;
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        if (c == '[') {
            if (pendingSpace) { try out.append(allocator, ' '); pendingSpace = false; }
            bracketDepth += 1;
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        if (c == ']') {
            if (bracketDepth > 0) bracketDepth -= 1;
            pendingSpace = false;
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        if (c == '(') {
            parenDepth += 1;
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        if (c == ')') {
            if (parenDepth > 0) parenDepth -= 1;
            pendingSpace = false;
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        if (isWs(c)) {
            if (bracketDepth == 0 && parenDepth == 0 && out.items.len > 0) pendingSpace = true;
            while (i < sel.len && isWs(sel[i])) : (i += 1) {}
            continue;
        }
        if (bracketDepth == 0 && parenDepth == 0 && isCombinator(c)) {
            if (out.items.len > 0 && out.items[out.items.len - 1] != ' ') try out.append(allocator, ' ');
            try out.append(allocator, c);
            pendingSpace = true;
            i += 1;
            continue;
        }
        if (pendingSpace) {
            try out.append(allocator, ' ');
            pendingSpace = false;
        }
        try out.append(allocator, c);
        i += 1;
    }
    const trimmed = std.mem.trim(u8, out.items, " ");
    const res = try allocator.dupe(u8, trimmed);
    out.deinit(allocator);
    return res;
}

pub fn splitByCharacterUnlessQuoted(allocator: std.mem.Allocator, selector: []const u8, ch: u8): ![][]u8 {
    let parts = std.ArrayList([]u8).empty;
    errdefer {
        for (p of parts.items) allocator.free(p);
        parts.deinit(allocator);
    }
    let cur = std.ArrayList(u8).empty;
    defer cur.deinit(allocator);
    let dQuote = false;
    let sQuote = false;
    let i: usize = 0;
    while (i < selector.len) {
        const c = selector[i];
        if (c == '\\' && i + 1 < selector.len) {
            try cur.append(allocator, c);
            try cur.append(allocator, selector[i + 1]);
            i += 2;
            continue;
        }
        if (c == '"' && !sQuote) {
            dQuote = !dQuote;
            try cur.append(allocator, c);
        } else if (c == '\'' && !dQuote) {
            sQuote = !sQuote;
            try cur.append(allocator, c);
        } else if (!dQuote && !sQuote && c == ch) {
            try parts.append(allocator, try cur.toOwnedSlice(allocator));
        } else {
            try cur.append(allocator, c);
        }
        i += 1;
    }
    try parts.append(allocator, try cur.toOwnedSlice(allocator));
    return try parts.toOwnedSlice(allocator);
}

fn isDocumentNode(node: *const ShadowElement): bool {
    return node.nodeType == .document || node.nodeType == .document_fragment;
}

fn findParentOrHost(element: *const ShadowElement, root: *const ShadowElement): (*const ShadowElement)? {
    const p = element.parent orelse return null;
    if (p.nodeType == .document_fragment) {
        if (h := p.host) return h;
    }
    if (p == root) return null;
    return p;
}

fn collectRec(allocator: std.mem.Allocator, node: *const ShadowElement, out: *std.ArrayList(*const ShadowElement)): !void {
    for (ch of node.children.items) {
        try out.append(allocator, ch);
        if (sr := ch.shadowRoot) try collectRec(allocator, sr, out);
        try collectRec(allocator, ch, out);
    }
}

pub fn collectAllElementsDeep(allocator: std.mem.Allocator, selector: ([]const u8)?, root: *const ShadowElement): ![]*const ShadowElement {
    let all = std.ArrayList(*const ShadowElement).empty;
    errdefer all.deinit(allocator);
    if (sr := root.shadowRoot) try collectRec(allocator, sr, &all);
    try collectRec(allocator, root, &all);
    const sel = selector orelse return try all.toOwnedSlice(allocator);
    let filtered = std.ArrayList(*const ShadowElement).empty;
    errdefer filtered.deinit(allocator);
    for (el of all.items) {
        if (el.matches(sel)) try filtered.append(allocator, el);
    }
    all.deinit(allocator);
    return try filtered.toOwnedSlice(allocator);
}

fn elementMatchesChain(el: *const ShadowElement, parts: []const []const u8, root: *const ShadowElement): bool {
    if (parts.len == 0) return false;
    let pos: isize = @as(isize, @intCast(parts.len)) - 1;
    let cur: (*const ShadowElement)? = el;
    while (cur != null) {
        const node = cur.?;
        if (isDocumentNode(node)) break;
        const part = parts[@as(usize, @intCast(pos))];
        if (node.matches(part)) {
            if (pos == 0) return true;
            pos -= 1;
        }
        cur = findParentOrHost(node, root);
    }
    return false;
}

pub fn querySelectorAllDeep(allocator: std.mem.Allocator, rawSelector: []const u8, root: *const ShadowElement): ![]*const ShadowElement {
    const norm = try normalizeSelector(allocator, rawSelector);
    defer allocator.free(norm);
    const groups = try splitByCharacterUnlessQuoted(allocator, norm, ',');
    defer {
        for (g of groups) allocator.free(g);
        allocator.free(groups);
    }
    let results = std.ArrayList(*const ShadowElement).empty;
    errdefer results.deinit(allocator);

    for (grp of groups) {
        const trimmedGrp = std.mem.trim(u8, grp, " ");
        if (trimmedGrp.len == 0) continue;
        const rawTokens = try splitByCharacterUnlessQuoted(allocator, trimmedGrp, ' ');
        defer {
            for (t of rawTokens) allocator.free(t);
            allocator.free(rawTokens);
        }
        let tokens = std.ArrayList([]const u8).empty;
        defer tokens.deinit(allocator);
        for (t of rawTokens) {
            if (t.len > 0 && !std.mem.eql(u8, t, ">")) try tokens.append(allocator, t);
        }
        if (tokens.items.len == 0) continue;
        const last = tokens.items[tokens.items.len - 1];
        const candidates = try collectAllElementsDeep(allocator, last, root);
        defer allocator.free(candidates);
        for (c of candidates) {
            if (elementMatchesChain(c, tokens.items, root)) {
                try results.append(allocator, c);
            }
        }
    }
    return try results.toOwnedSlice(allocator);
}

pub fn querySelectorDeep(allocator: std.mem.Allocator, rawSelector: []const u8, root: *const ShadowElement): !(*const ShadowElement)? {
    const all = try querySelectorAllDeep(allocator, rawSelector, root);
    defer allocator.free(all);
    if (all.len == 0) return null;
    return all[0];
}
