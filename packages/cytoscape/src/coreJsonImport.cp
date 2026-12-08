// Cytoscape Pure-CP JSON Parser & Importer (`cy.json(jsonStr)`), GEXF XML Exporter, CSV Edge-List, and Adjacency Matrix
// Ported from cytoscape/src/core/export.mjs & src/collection/data.mjs
const std = @import("std");
import { GraphStore, ElementGroup, NO_ELEM } from "./element.cp";
import { Point } from "./math.cp";
import { Value, ValueTag, MapEntry, isAsciiSpace, isAsciiDigit, parseFloatLoose, appendXmlEscapedString, trimAscii } from "./util.cp";
import { Viewport } from "./coreViewport.cp";

// ---------------------------------------------------------------------------
// Recursive-Descent Pure-CP JSON Parser -> `Value`
// ---------------------------------------------------------------------------

struct JsonParser {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isAsciiSpace(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn peek(): u8 {
        if (_.pos >= _.src.len) return 0;
        return _.src[_.pos];
    }

    fn parseValue(*_, allocator: std.mem.Allocator, depth: usize): !Value {
        if (depth > 64) return error.JsonNestingTooDeep;
        _.skipWs();
        if (_.pos >= _.src.len) return error.UnexpectedEof;
        const ch = _.peek();
        if (ch == '{') return try _.parseObject(allocator, depth + 1);
        if (ch == '[') return try _.parseArray(allocator, depth + 1);
        if (ch == '"') {
            const s = try _.parseString(allocator);
            return Value{ tag: ValueTag.Str, strVal: s };
        }
        if (ch == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos.._.pos + 4], "true")) {
                _.pos += 4;
                return Value.makeBool(true);
            }
            return error.InvalidJsonToken;
        }
        if (ch == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos.._.pos + 5], "false")) {
                _.pos += 5;
                return Value.makeBool(false);
            }
            return error.InvalidJsonToken;
        }
        if (ch == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos.._.pos + 4], "null")) {
                _.pos += 4;
                return Value.makeNull();
            }
            return error.InvalidJsonToken;
        }
        if (ch == '-' || isAsciiDigit(ch)) {
            return try _.parseNumber();
        }
        return error.InvalidJsonToken;
    }

    fn parseString(*_, allocator: std.mem.Allocator): ![]u8 {
        if (_.peek() != '"') return error.ExpectedQuote;
        _.pos += 1;
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return try out.toOwnedSlice(allocator);
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) return error.UnterminatedEscape;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') try out.append(allocator, '"')
                else if (esc == '\\') try out.append(allocator, '\\')
                else if (esc == '/') try out.append(allocator, '/')
                else if (esc == 'n') try out.append(allocator, '\n')
                else if (esc == 'r') try out.append(allocator, '\r')
                else if (esc == 't') try out.append(allocator, '\t')
                else try out.append(allocator, esc);
            } else {
                try out.append(allocator, c);
            }
        }
        return error.UnterminatedString;
    }

    fn parseNumber(*_): !Value {
        const start = _.pos;
        let isFloat = false;
        if (_.pos < _.src.len && _.src[_.pos] == '-') _.pos += 1;
        while (_.pos < _.src.len && isAsciiDigit(_.src[_.pos])) _.pos += 1;
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            isFloat = true;
            _.pos += 1;
            while (_.pos < _.src.len && isAsciiDigit(_.src[_.pos])) _.pos += 1;
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            isFloat = true;
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) _.pos += 1;
            while (_.pos < _.src.len && isAsciiDigit(_.src[_.pos])) _.pos += 1;
        }
        const slice = _.src[start.._.pos];
        if (!isFloat) {
            if (iv := std.fmt.parseInt(i64, slice, 10) catch null) {
                return Value.makeInt(iv);
            }
        }
        const fv = parseFloatLoose(slice) orelse return error.InvalidNumber;
        return Value.makeFloat(fv);
    }

    fn parseArray(*_, allocator: std.mem.Allocator, depth: usize): !Value {
        _.pos += 1; // '['
        let list = Value.makeList();
        errdefer list.deinit(allocator);
        _.skipWs();
        if (_.peek() == ']') {
            _.pos += 1;
            return list;
        }
        while (_.pos < _.src.len) {
            const elem = try _.parseValue(allocator, depth);
            try list.listVal.append(allocator, elem);
            _.skipWs();
            if (_.peek() == ',') {
                _.pos += 1;
            } else if (_.peek() == ']') {
                _.pos += 1;
                return list;
            } else {
                return error.ExpectedCommaOrBracket;
            }
        }
        return error.UnterminatedArray;
    }

    fn parseObject(*_, allocator: std.mem.Allocator, depth: usize): !Value {
        _.pos += 1; // '{'
        let obj = Value.makeMap();
        errdefer obj.deinit(allocator);
        _.skipWs();
        if (_.peek() == '}') {
            _.pos += 1;
            return obj;
        }
        while (_.pos < _.src.len) {
            _.skipWs();
            const key = try _.parseString(allocator);
            errdefer allocator.free(key);
            _.skipWs();
            if (_.peek() != ':') return error.ExpectedColon;
            _.pos += 1;
            const val = try _.parseValue(allocator, depth);
            try obj.mapVal.append(allocator, MapEntry{ key: key, value: val });
            _.skipWs();
            if (_.peek() == ',') {
                _.pos += 1;
            } else if (_.peek() == '}') {
                _.pos += 1;
                return obj;
            } else {
                return error.ExpectedCommaOrBrace;
            }
        }
        return error.UnterminatedObject;
    }
}

pub fn parseJson(allocator: std.mem.Allocator, src: []const u8): !Value {
    let p = JsonParser{ src: src, pos: 0 };
    return try p.parseValue(allocator, 0);
}

/// Import Cytoscape JSON (`{ elements: { nodes: [...], edges: [...] }, zoom, pan }`) into `store` and `viewport`.
pub fn importCytoscapeJson(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    viewport: *Viewport,
    jsonStr: []const u8,
): !usize {
    let root = try parseJson(allocator, jsonStr);
    defer root.deinit(allocator);
    if (root.tag != ValueTag.Map) return error.ExpectedJsonObject;

    let added: usize = 0;

    if (zVal := root.mapGet("zoom")) {
        if (zf := zVal.asFloat()) {
            * = viewport.setZoom(zf, null);
        }
    }
    if (panVal := root.mapGet("pan")) {
        if (panVal.tag == ValueTag.Map) {
            const px = if (xv := panVal.mapGet("x")) (xv.asFloat() orelse 0.0) else 0.0;
            const py = if (yv := panVal.mapGet("y")) (yv.asFloat() orelse 0.0) else 0.0;
            * = viewport.setPan(Point{ x: px, y: py });
        }
    }

    if (elesVal := root.mapGet("elements")) {
        if (elesVal.tag == ValueTag.Map) {
            if (nodesVal := elesVal.mapGet("nodes")) {
                if (nodesVal.tag == ValueTag.List) {
                    for (nodeObj of nodesVal.listVal.items) {
                        if (try importSingleNode(allocator, store, nodeObj)) added += 1;
                    }
                }
            }
            if (edgesVal := elesVal.mapGet("edges")) {
                if (edgesVal.tag == ValueTag.List) {
                    for (edgeObj of edgesVal.listVal.items) {
                        if (try importSingleEdge(allocator, store, edgeObj)) added += 1;
                    }
                }
            }
        } else if (elesVal.tag == ValueTag.List) {
            // Flat array of elements: import nodes first, then edges
            for (item of elesVal.listVal.items) {
                if (item.tag != ValueTag.Map) continue;
                const dataVal = item.mapGet("data") orelse continue;
                if (dataVal.mapGet("source") == null) {
                    if (try importSingleNode(allocator, store, item)) added += 1;
                }
            }
            for (item of elesVal.listVal.items) {
                if (item.tag != ValueTag.Map) continue;
                const dataVal = item.mapGet("data") orelse continue;
                if (dataVal.mapGet("source") != null) {
                    if (try importSingleEdge(allocator, store, item)) added += 1;
                }
            }
        }
    }

    return added;
}

fn importSingleNode(allocator: std.mem.Allocator, store: *GraphStore, obj: Value): !bool {
    if (obj.tag != ValueTag.Map) return false;
    const dataObj = obj.mapGet("data") orelse return false;
    const id = if (v := dataObj.mapGet("id")) (v.asStr() orelse "") else "";
    const parentId = if (v := dataObj.mapGet("parent")) (v.asStr() orelse "") else "";
    const classes = if (v := obj.mapGet("classes")) (v.asStr() orelse "") else "";

    let pos = Point.zero();
    if (pObj := obj.mapGet("position")) {
        if (pObj.tag == ValueTag.Map) {
            pos.x = if (xv := pObj.mapGet("x")) (xv.asFloat() orelse 0.0) else 0.0;
            pos.y = if (yv := pObj.mapGet("y")) (yv.asFloat() orelse 0.0) else 0.0;
        }
    }

    const idx = try store.addNode(allocator, id, pos, parentId, classes);
    if (dataObj.tag == ValueTag.Map) {
        for (entry of dataObj.mapVal.items) {
            const cloned = try entry.value.clone(allocator);
            try store.elements.items[idx].data.set(allocator, entry.key, cloned);
        }
    }
    if (sel := obj.mapGet("selected")) {
        if (sel.tag == ValueTag.Bool) store.elements.items[idx].selected = sel.boolVal;
    }
    if (lck := obj.mapGet("locked")) {
        if (lck.tag == ValueTag.Bool) store.elements.items[idx].locked = lck.boolVal;
    }
    return true;
}

fn importSingleEdge(allocator: std.mem.Allocator, store: *GraphStore, obj: Value): !bool {
    if (obj.tag != ValueTag.Map) return false;
    const dataObj = obj.mapGet("data") orelse return false;
    const id = if (v := dataObj.mapGet("id")) (v.asStr() orelse "") else "";
    const src = if (v := dataObj.mapGet("source")) (v.asStr() orelse "") else "";
    const tgt = if (v := dataObj.mapGet("target")) (v.asStr() orelse "") else "";
    if (src.len == 0 || tgt.len == 0) return false;
    const classes = if (v := obj.mapGet("classes")) (v.asStr() orelse "") else "";

    const idx = store.addEdge(allocator, id, src, tgt, classes) catch return false;
    if (dataObj.tag == ValueTag.Map) {
        for (entry of dataObj.mapVal.items) {
            const cloned = try entry.value.clone(allocator);
            try store.elements.items[idx].data.set(allocator, entry.key, cloned);
        }
    }
    if (sel := obj.mapGet("selected")) {
        if (sel.tag == ValueTag.Bool) store.elements.items[idx].selected = sel.boolVal;
    }
    return true;
}

// ---------------------------------------------------------------------------
// GEXF 1.3 XML Export & CSV Edge-List Export / Import
// ---------------------------------------------------------------------------

pub fn exportGexf(allocator: std.mem.Allocator, store: *const GraphStore, directed: bool): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    try out.appendSlice(allocator, "<gexf xmlns=\"http://gexf.net/1.3\" version=\"1.3\">\n");
    try out.appendSlice(allocator, if (directed) "  <graph defaultedgetype=\"directed\">\n" else "  <graph defaultedgetype=\"undirected\">\n");

    try out.appendSlice(allocator, "    <nodes>\n");
    for (elem of store.elements.items) {
        if (elem.removed || !elem.isNode()) continue;
        try out.appendSlice(allocator, "      <node id=\"");
        try appendXmlEscapedString(allocator, &out, elem.id);
        try out.appendSlice(allocator, "\" label=\"");
        try appendXmlEscapedString(allocator, &out, if (elem.style.label.len > 0) elem.style.label else elem.id);
        try out.appendSlice(allocator, "\"/>\n");
    }
    try out.appendSlice(allocator, "    </nodes>\n    <edges>\n");
    for (elem of store.elements.items) {
        if (elem.removed || !elem.isEdge() || elem.sourceIdx == NO_ELEM || elem.targetIdx == NO_ELEM) continue;
        try out.appendSlice(allocator, "      <edge id=\"");
        try appendXmlEscapedString(allocator, &out, elem.id);
        try out.appendSlice(allocator, "\" source=\"");
        try appendXmlEscapedString(allocator, &out, store.elements.items[elem.sourceIdx].id);
        try out.appendSlice(allocator, "\" target=\"");
        try appendXmlEscapedString(allocator, &out, store.elements.items[elem.targetIdx].id);
        try out.appendSlice(allocator, "\"/>\n");
    }
    try out.appendSlice(allocator, "    </edges>\n  </graph>\n</gexf>\n");
    return try out.toOwnedSlice(allocator);
}

/// Export edges as `source,target,weight` CSV lines.
pub fn exportEdgeListCsv(allocator: std.mem.Allocator, store: *const GraphStore): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "source,target,weight\n");
    for (elem of store.elements.items) {
        if (elem.removed || !elem.isEdge() || elem.sourceIdx == NO_ELEM || elem.targetIdx == NO_ELEM) continue;
        const w = elem.data.getFloat("weight") orelse 1.0;
        const line = try std.fmt.allocPrint(allocator, "{s},{s},{d:.4}\n", .{
            store.elements.items[elem.sourceIdx].id,
            store.elements.items[elem.targetIdx].id,
            w,
        });
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
    }
    return try out.toOwnedSlice(allocator);
}

/// Import a CSV edge list (`source,target[,weight]`) into `store`, auto-creating nodes as needed.
pub fn importEdgeListCsv(allocator: std.mem.Allocator, store: *GraphStore, csv: []const u8): !usize {
    let edgesAdded: usize = 0;
    let start: usize = 0;
    let lineNum: usize = 0;
    while (start < csv.len) {
        let end = start;
        while (end < csv.len && csv[end] != '\n') end += 1;
        const line = trimAscii(csv[start..end]);
        start = if (end < csv.len) end + 1 else csv.len;
        if (line.len == 0) continue;
        lineNum += 1;
        // Skip header row if it says "source,target"
        if (lineNum == 1 && std.mem.startsWith(u8, line, "source,")) continue;

        const c1 = std.mem.indexOfScalar(u8, line, ',') orelse continue;
        const srcId = trimAscii(line[0..c1]);
        const rest = line[c1 + 1..];
        let tgtId = trimAscii(rest);
        let weightOpt: f64? = null;
        if (c2 := std.mem.indexOfScalar(u8, rest, ',')) {
            tgtId = trimAscii(rest[0..c2]);
            weightOpt = parseFloatLoose(rest[c2 + 1..]);
        }
        if (srcId.len == 0 || tgtId.len == 0) continue;

        if (store.getIndexById(srcId) == null) {
            * = try store.addNode(allocator, srcId, Point.zero(), "", "");
        }
        if (store.getIndexById(tgtId) == null) {
            * = try store.addNode(allocator, tgtId, Point.zero(), "", "");
        }
        const eIdx = try store.addEdge(allocator, "", srcId, tgtId, "");
        if (w := weightOpt) {
            try store.elements.items[eIdx].data.setFloat(allocator, "weight", w);
        }
        edgesAdded += 1;
    }
    return edgesAdded;
}
