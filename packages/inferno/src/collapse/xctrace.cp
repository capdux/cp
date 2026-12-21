// packages/inferno/src/collapse/xctrace.cp
// Stack collapser for macOS Xcode Instruments `xctrace` XML export,
// mirroring `inferno::collapse::xctrace`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isSpace } from "cap:ascii";
import { unescapeXml } from "cap:xml";
import {
    LineReader,
    Occurrences,
    trimAscii,
    parseU64,
    fixPartiallyDemangledRustSymbol,
} from "./common.cp";

const XCT_TRACE_QUERY_RESULT: []const u8 = "trace-query-result";
const XCT_NODE: []const u8 = "node";
const XCT_ROW: []const u8 = "row";
const XCT_BACKTRACE: []const u8 = "backtrace";
const XCT_FRAME: []const u8 = "frame";

const XCT_ATTR_REF: []const u8 = "ref";
const XCT_ATTR_ID: []const u8 = "id";
const XCT_ATTR_NAME: []const u8 = "name";

enum XctTagKind {
    TraceQueryResult,
    Node,
    Row,
    Backtrace,
    Frame,
}

fn tagKindFromName(name: []const u8): XctTagKind? {
    if (std.mem.eql(u8, name, XCT_TRACE_QUERY_RESULT)) return XctTagKind.TraceQueryResult;
    if (std.mem.eql(u8, name, XCT_NODE)) return XctTagKind.Node;
    if (std.mem.eql(u8, name, XCT_ROW)) return XctTagKind.Row;
    if (std.mem.eql(u8, name, XCT_BACKTRACE)) return XctTagKind.Backtrace;
    if (std.mem.eql(u8, name, XCT_FRAME)) return XctTagKind.Frame;
    return null;
}

struct XctAttr {
    key: []const u8,
    value: []const u8,
}

struct XctBacktrace {
    id: u64,
    frames: std.ArrayListUnmanaged(u64),
}

struct XctFrame {
    id: u64,
    name: []u8,
}

struct XctTagFrame {
    kind: XctTagKind,
    id: u64,
    name: []u8,
    row_backtrace: u64?,
    frames: std.ArrayListUnmanaged(u64),
}

enum XmlTokenKind {
    Start,
    End,
    Empty,
}

struct XmlTagToken {
    kind: XmlTokenKind,
    name: []const u8,
    attrs_raw: []const u8,
}

/// Lightweight streaming XML tag scanner for xctrace XML exports.
struct XctXmlScanner {
    data: []const u8,
    pos: usize,

    static fn init(data: []const u8): XctXmlScanner {
        return XctXmlScanner { data: data, pos: 0 };
    }

    fn nextTag(*_): (XmlTagToken?)! {
        while (_.pos < _.data.len) {
            const lt_opt = std.mem.indexOfScalarPos(u8, _.data, _.pos, '<');
            if (lt_opt == null) {
                _.pos = _.data.len;
                return null;
            }
            const lt_rel = lt_opt.?;
            _.pos = lt_rel + 1;
            if (_.pos >= _.data.len) return error.InvalidData;

            const c = _.data[_.pos];
            // Skip XML declaration / processing instructions `<?...?>`
            if (c == '?') {
                const end_pi = std.mem.indexOfPos(u8, _.data, _.pos + 1, "?>") ?? return error.InvalidData;
                _.pos = end_pi + 2;
                continue;
            }
            // Skip comments `<!--...-->`, CDATA `<![CDATA[...]]>`, DOCTYPE `<!...>`
            if (c == '!') {
                if (std.mem.startsWith(u8, _.data[_.pos..], "!--")) {
                    const end_c = std.mem.indexOfPos(u8, _.data, _.pos + 3, "-->") ?? return error.InvalidData;
                    _.pos = end_c + 3;
                    continue;
                }
                if (std.mem.startsWith(u8, _.data[_.pos..], "![CDATA[")) {
                    const end_cd = std.mem.indexOfPos(u8, _.data, _.pos + 8, "]]>") ?? return error.InvalidData;
                    _.pos = end_cd + 3;
                    continue;
                }
                const end_dt = std.mem.indexOfScalarPos(u8, _.data, _.pos + 1, '>') ?? return error.InvalidData;
                _.pos = end_dt + 1;
                continue;
            }

            // Find closing `>`, respecting quoted attribute values
            let gt_idx: usize? = null;
            let in_quote: u8 = 0;
            let i = _.pos;
            while (i < _.data.len) : (i += 1) {
                const b = _.data[i];
                if (in_quote != 0) {
                    if (b == in_quote) in_quote = 0;
                } else {
                    if (b == '"' || b == '\'') {
                        in_quote = b;
                    } else if (b == '>') {
                        gt_idx = i;
                        break;
                    }
                }
            }
            const gt = gt_idx ?? return error.InvalidData;
            const inner = trimAscii(_.data[_.pos..gt]);
            _.pos = gt + 1;

            if (inner.len == 0) return error.InvalidData;

            if (inner[0] == '/') {
                const tag_name = trimAscii(inner[1..]);
                return XmlTagToken {
                    kind: XmlTokenKind.End,
                    name: tag_name,
                    attrs_raw: "",
                };
            }

            let is_empty = false;
            let body = inner;
            if (body[body.len - 1] == '/') {
                is_empty = true;
                body = trimAscii(body[0 .. body.len - 1]);
            }

            let name_end: usize = 0;
            while (name_end < body.len && !isSpace(body[name_end])) {
                name_end += 1;
            }
            const tag_name = body[0..name_end];
            const attrs_raw = trimAscii(body[name_end..]);

            return XmlTagToken {
                kind: if (is_empty) XmlTokenKind.Empty else XmlTokenKind.Start,
                name: tag_name,
                attrs_raw: attrs_raw,
            };
        }
        return null;
    }
}

/// Extract the raw value of attribute `target_key` from an XML tag's attribute string.
fn findXmlAttr(attrs_raw: []const u8, target_key: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < attrs_raw.len) {
        while (i < attrs_raw.len && isSpace(attrs_raw[i])) : (i += 1) {}
        if (i >= attrs_raw.len) break;

        const key_start = i;
        while (i < attrs_raw.len && attrs_raw[i] != '=' && !isSpace(attrs_raw[i])) : (i += 1) {}
        const key = attrs_raw[key_start..i];

        while (i < attrs_raw.len && isSpace(attrs_raw[i])) : (i += 1) {}
        if (i >= attrs_raw.len || attrs_raw[i] != '=') break;
        i += 1; // skip '='
        while (i < attrs_raw.len && isSpace(attrs_raw[i])) : (i += 1) {}
        if (i >= attrs_raw.len) break;

        const quote = attrs_raw[i];
        if (quote != '"' && quote != '\'') break;
        i += 1;
        const val_start = i;
        while (i < attrs_raw.len && attrs_raw[i] != quote) : (i += 1) {}
        const val = attrs_raw[val_start..i];
        if (i < attrs_raw.len) i += 1;

        if (std.mem.eql(u8, key, target_key)) {
            return val;
        }
    }
    return null;
}

fn getU64Attr(attrs_raw: []const u8, key: []const u8): u64! {
    const val = findXmlAttr(attrs_raw, key) ?? return error.InvalidData;
    return parseU64(val) ?? return error.InvalidData;
}

fn unescapeXctraceText(alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    // Use cap:xml unescapeXml into stack/dynamic buffer
    let cap_needed = raw.len + 16;
    const tmp = try unsafe { alloc.alloc(u8, cap_needed) };
    defer { unsafe { alloc.free(tmp); } }
    const decoded = unescapeXml(raw, tmp) orelse {
        // Fallback: copy raw if entity cannot be unescaped
        return unsafe { alloc.dupe(u8, raw) };
    };
    return unsafe { alloc.dupe(u8, decoded) };
}

fn getNameAttr(alloc: std.mem.Allocator, attrs_raw: []const u8): ([]u8)! {
    const val = findXmlAttr(attrs_raw, XCT_ATTR_NAME) ?? return error.InvalidData;
    return unescapeXctraceText(alloc, val);
}

/// Stack collapser for macOS Xcode Instruments `xctrace` XML exports.
pub struct XctraceFolder {
    pub alloc: std.mem.Allocator,
    pub backtraces: std.AutoHashMapUnmanaged(u64, XctBacktrace),
    pub frames: std.AutoHashMapUnmanaged(u64, XctFrame),

    pub static fn init(alloc: std.mem.Allocator): XctraceFolder {
        return XctraceFolder {
            alloc: alloc,
            backtraces: .empty,
            frames: .empty,
        };
    }

    pub fn deinit(*_) {
        _.clearCaches();
        _.backtraces.deinit(_.alloc);
        _.frames.deinit(_.alloc);
    }

    fn clearCaches(*_) {
        let bt_it = _.backtraces.valueIterator();
        while (bt := bt_it.next()) {
            bt.frames.deinit(_.alloc);
        }
        _.backtraces.clearRetainingCapacity();

        let fr_it = _.frames.valueIterator();
        while (fr := fr_it.next()) {
            unsafe { _.alloc.free(fr.name); }
        }
        _.frames.clearRetainingCapacity();
    }

    /// Check whether `input` looks like an `xctrace` XML export.
    pub fn isApplicable(input: []const u8): bool? {
        let reader = LineReader.init(input);
        let is_xml = false;
        let is_xctrace = false;
        while (raw_line := reader.readLine()) {
            const trimmed = trimAscii(raw_line);
            if (trimmed.len > 0) {
                if (std.mem.indexOf(u8, trimmed, "<?xml version=\"1.0\"") != null) {
                    is_xml = true;
                }
                if (std.mem.indexOf(u8, trimmed, "<trace-query-result") != null) {
                    is_xctrace = true;
                }
                if (is_xml && is_xctrace) {
                    return true;
                }
            }
        }
        return null;
    }

    fn resolveBacktrace(bt_id: u64): ([]u8)! {
        const bt = _.backtraces.get(bt_id) ?? return error.InvalidData;
        let folded = OwnedBytes.init(_.alloc);

        // xctrace frames are ordered top-to-bottom (leaf-first), so iterate in reverse.
        let first = true;
        let idx = bt.frames.items.len;
        while (idx > 0) {
            idx -= 1;
            if (!first) {
                try folded.appendByte(';');
            }
            first = false;
            const frame_id = bt.frames.items[idx];
            const frame = _.frames.get(frame_id) ?? return error.InvalidData;
            let fixed = try fixPartiallyDemangledRustSymbol(_.alloc, frame.name);
            defer fixed.deinit(_.alloc);
            try folded.appendSlice(fixed.slice);
        }
        return folded.toOwnedSlice();
    }

    /// Collapse `xctrace` XML export into folded stacks appended to `out`.
    pub fn collapse(*_, input: []const u8, out: *std.ArrayListUnmanaged(u8))! {
        _.clearCaches();

        let scanner = XctXmlScanner.init(input);
        let tag_stack: std.ArrayListUnmanaged(XctTagFrame) = .empty;
        defer {
            for (*tf of tag_stack.items) {
                if (tf.name.len > 0) unsafe { _.alloc.free(tf.name); }
                tf.frames.deinit(_.alloc);
            }
            tag_stack.deinit(_.alloc);
        }

        let row_backtraces: std.ArrayListUnmanaged(u64) = .empty;
        defer row_backtraces.deinit(_.alloc);

        let finished_root = false;

        while (tok := try scanner.nextTag()) {
            if (tok.kind == XmlTokenKind.Start) {
                const top_kind: XctTagKind? = if (tag_stack.items.len > 0)
                    tag_stack.items[tag_stack.items.len - 1].kind
                else
                    null;

                if (top_kind == null) {
                    if (std.mem.eql(u8, tok.name, XCT_TRACE_QUERY_RESULT)) {
                        try tag_stack.append(_.alloc, XctTagFrame {
                            kind: XctTagKind.TraceQueryResult,
                            id: 0,
                            name: "",
                            row_backtrace: null,
                            frames: .empty,
                        });
                    }
                } else {
                    const tk = top_kind.?;
                    if (tk == XctTagKind.TraceQueryResult && std.mem.eql(u8, tok.name, XCT_NODE)) {
                        try tag_stack.append(_.alloc, XctTagFrame {
                            kind: XctTagKind.Node,
                            id: 0,
                            name: "",
                            row_backtrace: null,
                            frames: .empty,
                        });
                    } else if (tk == XctTagKind.Node && std.mem.eql(u8, tok.name, XCT_ROW)) {
                        try tag_stack.append(_.alloc, XctTagFrame {
                            kind: XctTagKind.Row,
                            id: 0,
                            name: "",
                            row_backtrace: null,
                            frames: .empty,
                        });
                    } else if (tk == XctTagKind.Row && std.mem.eql(u8, tok.name, XCT_BACKTRACE)) {
                        const id = try getU64Attr(tok.attrs_raw, XCT_ATTR_ID);
                        try tag_stack.append(_.alloc, XctTagFrame {
                            kind: XctTagKind.Backtrace,
                            id: id,
                            name: "",
                            row_backtrace: null,
                            frames: .empty,
                        });
                    } else if (tk == XctTagKind.Backtrace && std.mem.eql(u8, tok.name, XCT_FRAME)) {
                        const id = try getU64Attr(tok.attrs_raw, XCT_ATTR_ID);
                        const name = try getNameAttr(_.alloc, tok.attrs_raw);
                        try tag_stack.append(_.alloc, XctTagFrame {
                            kind: XctTagKind.Frame,
                            id: id,
                            name: name,
                            row_backtrace: null,
                            frames: .empty,
                        });
                    }
                }
            } else if (tok.kind == XmlTokenKind.End) {
                const expected_kind = tagKindFromName(tok.name) ?? continue;
                if (tag_stack.items.len == 0) return error.InvalidData;
                if (tag_stack.items[tag_stack.items.len - 1].kind != expected_kind) {
                    return error.InvalidData;
                }
                let popped = tag_stack.pop().?;

                if (popped.kind == XctTagKind.TraceQueryResult) {
                    finished_root = true;
                    break;
                } else if (popped.kind == XctTagKind.Node) {
                    // Nothing extra needed; rows already collected in `row_backtraces`.
                } else if (popped.kind == XctTagKind.Row) {
                    if (bt_id := popped.row_backtrace) {
                        try row_backtraces.append(_.alloc, bt_id);
                    }
                } else if (popped.kind == XctTagKind.Backtrace) {
                    if (_.backtraces.contains(popped.id)) {
                        popped.frames.deinit(_.alloc);
                        return error.InvalidData;
                    }
                    try _.backtraces.put(_.alloc, popped.id, XctBacktrace {
                        id: popped.id,
                        frames: popped.frames,
                    });
                    if (tag_stack.items.len > 0) {
                        tag_stack.items[tag_stack.items.len - 1].row_backtrace = popped.id;
                    }
                } else if (popped.kind == XctTagKind.Frame) {
                    if (_.frames.contains(popped.id)) {
                        unsafe { _.alloc.free(popped.name); }
                        return error.InvalidData;
                    }
                    try _.frames.put(_.alloc, popped.id, XctFrame {
                        id: popped.id,
                        name: popped.name,
                    });
                    if (tag_stack.items.len > 0) {
                        try tag_stack.items[tag_stack.items.len - 1].frames.append(_.alloc, popped.id);
                    }
                }
            } else {
                // Empty self-closing tag `<.../>`
                if (tag_stack.items.len == 0) continue;
                const top_idx = tag_stack.items.len - 1;
                const tk = tag_stack.items[top_idx].kind;

                if (tk == XctTagKind.Row && std.mem.eql(u8, tok.name, XCT_BACKTRACE)) {
                    if (ref_str := findXmlAttr(tok.attrs_raw, XCT_ATTR_REF)) {
                        const ref_id = parseU64(ref_str) ?? return error.InvalidData;
                        if (!_.backtraces.contains(ref_id)) return error.InvalidData;
                        tag_stack.items[top_idx].row_backtrace = ref_id;
                    } else {
                        const id = try getU64Attr(tok.attrs_raw, XCT_ATTR_ID);
                        if (_.backtraces.contains(id)) return error.InvalidData;
                        try _.backtraces.put(_.alloc, id, XctBacktrace {
                            id: id,
                            frames: .empty,
                        });
                        tag_stack.items[top_idx].row_backtrace = id;
                    }
                } else if (tk == XctTagKind.Backtrace && std.mem.eql(u8, tok.name, XCT_FRAME)) {
                    if (ref_str := findXmlAttr(tok.attrs_raw, XCT_ATTR_REF)) {
                        const ref_id = parseU64(ref_str) ?? return error.InvalidData;
                        if (!_.frames.contains(ref_id)) return error.InvalidData;
                        try tag_stack.items[top_idx].frames.append(_.alloc, ref_id);
                    } else {
                        const id = try getU64Attr(tok.attrs_raw, XCT_ATTR_ID);
                        const name = try getNameAttr(_.alloc, tok.attrs_raw);
                        if (_.frames.contains(id)) {
                            unsafe { _.alloc.free(name); }
                            return error.InvalidData;
                        }
                        try _.frames.put(_.alloc, id, XctFrame {
                            id: id,
                            name: name,
                        });
                        try tag_stack.items[top_idx].frames.append(_.alloc, id);
                    }
                }
            }
        }

        if (!finished_root) {
            return error.InvalidData;
        }

        // Count occurrences per backtrace_id first, then merge identical symbolized stacks.
        let bt_counts: std.AutoHashMapUnmanaged(u64, u64) = .empty;
        defer bt_counts.deinit(_.alloc);

        for (bt_id of row_backtraces.items) {
            if (ptr := bt_counts.getPtr(bt_id)) {
                ptr.* += 1;
            } else {
                try bt_counts.put(_.alloc, bt_id, 1);
            }
        }

        let occurrences = Occurrences.init(_.alloc, 1);
        defer occurrences.deinit();

        let it = bt_counts.iterator();
        while (entry := it.next()) {
            const resolved = try _.resolveBacktrace(entry.key_ptr.*);
            defer { unsafe { _.alloc.free(resolved); } }
            try occurrences.insertOrAdd(resolved, entry.value_ptr.*);
        }

        try occurrences.writeAndClear(out);
    }
}
