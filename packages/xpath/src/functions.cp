// Complete W3C XPath 1.0 Core Function Library (all 27 standard functions)
// plus variable & custom function resolver hooks.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { DomDocument, DomNodeType, NodeId, NULL_NODE, XPathError } from "./types.cp";
import { NodeSet, XPathValue, ValueKind, isXPathSpace, parseXPathNumber } from "./nodeset.cp";

pub struct VariableBinding {
    name: []const u8,
    value: XPathValue,
}

pub struct FunctionContext {
    alloc: std.mem.Allocator,
    doc: *const DomDocument,
    context_node: NodeId,
    position: usize,
    size: usize,
}

pub type CustomFunctionFn = fn (fctx: FunctionContext, args: []const XPathValue) XPathError!XPathValue;

pub struct CustomFunctionBinding {
    name: []const u8,
    func: CustomFunctionFn,
}

/// Dispatches an XPath 1.0 function call by name (checks custom bindings first, then all 27 core functions).
pub fn callFunction(
    fctx: FunctionContext,
    name: []const u8,
    args: []const XPathValue,
    custom_funcs: []const CustomFunctionBinding,
): XPathValue ! XPathError {
    // 1. Check custom user-supplied functions first
    let ci: usize = 0;
    while (ci < custom_funcs.len) {
        if (std.mem.eql(u8, custom_funcs[ci].name, name)) {
            return custom_funcs[ci].func(fctx, args);
        }
        ci += 1;
    }

    // 2. Node-Set Functions (Section 4.1)
    if (std.mem.eql(u8, name, "last")) return fnLast(fctx, args);
    if (std.mem.eql(u8, name, "position")) return fnPosition(fctx, args);
    if (std.mem.eql(u8, name, "count")) return fnCount(args);
    if (std.mem.eql(u8, name, "id")) return fnId(fctx, args);
    if (std.mem.eql(u8, name, "local-name")) return fnLocalName(fctx, args);
    if (std.mem.eql(u8, name, "namespace-uri")) return fnNamespaceUri(fctx, args);
    if (std.mem.eql(u8, name, "name")) return fnName(fctx, args);

    // 3. String Functions (Section 4.2)
    if (std.mem.eql(u8, name, "string")) return fnString(fctx, args);
    if (std.mem.eql(u8, name, "concat")) return fnConcat(fctx, args);
    if (std.mem.eql(u8, name, "starts-with")) return fnStartsWith(fctx, args);
    if (std.mem.eql(u8, name, "contains")) return fnContains(fctx, args);
    if (std.mem.eql(u8, name, "substring-before")) return fnSubstringBefore(fctx, args);
    if (std.mem.eql(u8, name, "substring-after")) return fnSubstringAfter(fctx, args);
    if (std.mem.eql(u8, name, "substring")) return fnSubstring(fctx, args);
    if (std.mem.eql(u8, name, "string-length")) return fnStringLength(fctx, args);
    if (std.mem.eql(u8, name, "normalize-space")) return fnNormalizeSpace(fctx, args);
    if (std.mem.eql(u8, name, "translate")) return fnTranslate(fctx, args);

    // 4. Boolean Functions (Section 4.3)
    if (std.mem.eql(u8, name, "boolean")) return fnBoolean(args);
    if (std.mem.eql(u8, name, "not")) return fnNot(args);
    if (std.mem.eql(u8, name, "true")) return fnTrue(args);
    if (std.mem.eql(u8, name, "false")) return fnFalse(args);
    if (std.mem.eql(u8, name, "lang")) return fnLang(fctx, args);

    // 5. Number Functions (Section 4.4)
    if (std.mem.eql(u8, name, "number")) return fnNumber(fctx, args);
    if (std.mem.eql(u8, name, "sum")) return fnSum(fctx, args);
    if (std.mem.eql(u8, name, "floor")) return fnFloor(fctx, args);
    if (std.mem.eql(u8, name, "ceiling")) return fnCeiling(fctx, args);
    if (std.mem.eql(u8, name, "round")) return fnRound(fctx, args);

    return XPathError.UnknownFunction;
}

// --- Section 4.1: Node-Set Functions ---

fn fnLast(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 0) return XPathError.InvalidArity;
    return XPathValue.fromNumber(@floatFromInt(fctx.size));
}

fn fnPosition(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 0) return XPathError.InvalidArity;
    return XPathValue.fromNumber(@floatFromInt(fctx.position));
}

fn fnCount(args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 1) return XPathError.InvalidArity;
    if (args[0].kind != ValueKind.NodeSet) return XPathError.TypeMismatch;
    return XPathValue.fromNumber(@floatFromInt(args[0].nodeset.?.size()));
}

fn fnId(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 1) return XPathError.InvalidArity;
    let out = NodeSet.init(fctx.alloc);
    errdefer out.deinit();

    if (args[0].kind == ValueKind.NodeSet) {
        const ns = args[0].nodeset.?;
        let i: usize = 0;
        while (i < ns.nodes.items.len) {
            const s = try fctx.doc.stringValue(fctx.alloc, ns.nodes.items[i]);
            defer { unsafe { fctx.alloc.free(s); } }
            try collectIdsFromWhitespaceSeparated(fctx.doc, s, &out);
            i += 1;
        }
    } else {
        const s = try args[0].toString(fctx.alloc, fctx.doc);
        defer { unsafe { fctx.alloc.free(s); } }
        try collectIdsFromWhitespaceSeparated(fctx.doc, s, &out);
    }
    out.sortAndDedup(fctx.doc);
    return XPathValue.fromNodeSet(out);
}

fn collectIdsFromWhitespaceSeparated(doc: *const DomDocument, s: []const u8, out: *NodeSet): void ! XPathError {
    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len and isXPathSpace(s[i])) i += 1;
        const start = i;
        while (i < s.len and !isXPathSpace(s[i])) i += 1;
        if (i > start) {
            if (elem_id := doc.getElementById(s[start..i])) {
                try out.pushUnique(elem_id);
            }
        }
    }
}

fn getTargetNode(fctx: FunctionContext, args: []const XPathValue): NodeId ! XPathError {
    if (args.len == 0) return fctx.context_node;
    if (args.len > 1) return XPathError.InvalidArity;
    if (args[0].kind != ValueKind.NodeSet) return XPathError.TypeMismatch;
    return args[0].nodeset.?.first() orelse NULL_NODE;
}

fn fnLocalName(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    const tid = try getTargetNode(fctx, args);
    if (tid != NULL_NODE) {
        const n = fctx.doc.getNode(tid);
        if (n.node_type == DomNodeType.ELEMENT_NODE or n.node_type == DomNodeType.ATTRIBUTE_NODE or
            n.node_type == DomNodeType.PROCESSING_INSTRUCTION_NODE or n.node_type == DomNodeType.NAMESPACE_NODE)
        {
            return XPathValue.fromString(fctx.alloc, n.local_name);
        }
    }
    return XPathValue.fromString(fctx.alloc, "");
}

fn fnNamespaceUri(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    const tid = try getTargetNode(fctx, args);
    if (tid != NULL_NODE) {
        const n = fctx.doc.getNode(tid);
        if (n.node_type == DomNodeType.ELEMENT_NODE or n.node_type == DomNodeType.ATTRIBUTE_NODE) {
            return XPathValue.fromString(fctx.alloc, n.namespace_uri);
        }
    }
    return XPathValue.fromString(fctx.alloc, "");
}

fn fnName(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    const tid = try getTargetNode(fctx, args);
    if (tid != NULL_NODE) {
        const n = fctx.doc.getNode(tid);
        if (n.node_type == DomNodeType.ELEMENT_NODE or n.node_type == DomNodeType.ATTRIBUTE_NODE or
            n.node_type == DomNodeType.PROCESSING_INSTRUCTION_NODE or n.node_type == DomNodeType.NAMESPACE_NODE)
        {
            return XPathValue.fromString(fctx.alloc, n.node_name);
        }
    }
    return XPathValue.fromString(fctx.alloc, "");
}

// --- Section 4.2: String Functions ---

fn fnString(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len > 1) return XPathError.InvalidArity;
    if (args.len == 0) {
        const s = try fctx.doc.stringValue(fctx.alloc, fctx.context_node);
        return XPathValue.fromOwnedString(s);
    }
    const s = try args[0].toString(fctx.alloc, fctx.doc);
    return XPathValue.fromOwnedString(s);
}

fn fnConcat(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len < 2) return XPathError.InvalidArity;
    let buf = OwnedBytes.init(fctx.alloc);
    let i: usize = 0;
    while (i < args.len) {
        const s = try args[i].toString(fctx.alloc, fctx.doc);
        defer { unsafe { fctx.alloc.free(s); } }
        buf.appendSlice(s) catch return XPathError.OutOfMemory;
        i += 1;
    }
    return XPathValue.fromOwnedString(buf.toOwnedSlice() catch return XPathError.OutOfMemory);
}

fn fnStartsWith(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 2) return XPathError.InvalidArity;
    const s1 = try args[0].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s1); } }
    const s2 = try args[1].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s2); } }
    return XPathValue.fromBoolean(std.mem.startsWith(u8, s1, s2));
}

fn fnContains(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 2) return XPathError.InvalidArity;
    const s1 = try args[0].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s1); } }
    const s2 = try args[1].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s2); } }
    return XPathValue.fromBoolean(std.mem.indexOf(u8, s1, s2) != null);
}

fn fnSubstringBefore(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 2) return XPathError.InvalidArity;
    const s1 = try args[0].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s1); } }
    const s2 = try args[1].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s2); } }
    if (s2.len == 0) return XPathValue.fromString(fctx.alloc, "");
    if (idx := std.mem.indexOf(u8, s1, s2)) {
        return XPathValue.fromString(fctx.alloc, s1[0..idx]);
    }
    return XPathValue.fromString(fctx.alloc, "");
}

fn fnSubstringAfter(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 2) return XPathError.InvalidArity;
    const s1 = try args[0].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s1); } }
    const s2 = try args[1].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s2); } }
    if (s2.len == 0) return XPathValue.fromString(fctx.alloc, s1);
    if (idx := std.mem.indexOf(u8, s1, s2)) {
        return XPathValue.fromString(fctx.alloc, s1[idx + s2.len ..]);
    }
    return XPathValue.fromString(fctx.alloc, "");
}

fn xpathRound(x: f64): f64 {
    if (std.math.isNan(x) or std.math.isInf(x) or x == 0.0) return x;
    return @floor(x + 0.5);
}

fn fnSubstring(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 2 and args.len != 3) return XPathError.InvalidArity;
    const s = try args[0].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s); } }
    const start_raw = try args[1].toNumber(fctx.alloc, fctx.doc);
    if (std.math.isNan(start_raw)) return XPathValue.fromString(fctx.alloc, "");
    const start_pos = xpathRound(start_raw);

    let end_pos: f64 = std.math.inf(f64);
    if (args.len == 3) {
        const len_raw = try args[2].toNumber(fctx.alloc, fctx.doc);
        if (std.math.isNan(len_raw)) return XPathValue.fromString(fctx.alloc, "");
        end_pos = start_pos + xpathRound(len_raw);
    }

    let out = OwnedBytes.init(fctx.alloc);
    let idx: usize = 0;
    let char_pos: f64 = 1.0;
    while (idx < s.len) {
        const clen = std.unicode.utf8ByteSequenceLength(s[idx]) catch 1;
        const next_idx = @min(idx + clen, s.len);
        if (char_pos >= start_pos and char_pos < end_pos) {
            out.appendSlice(s[idx..next_idx]) catch return XPathError.OutOfMemory;
        }
        idx = next_idx;
        char_pos += 1.0;
    }
    return XPathValue.fromOwnedString(out.toOwnedSlice() catch return XPathError.OutOfMemory);
}

fn fnStringLength(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len > 1) return XPathError.InvalidArity;
    const s = if (args.len == 0)
        try fctx.doc.stringValue(fctx.alloc, fctx.context_node)
    else
        try args[0].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s); } }

    let count: usize = 0;
    let idx: usize = 0;
    while (idx < s.len) {
        const clen = std.unicode.utf8ByteSequenceLength(s[idx]) catch 1;
        idx = @min(idx + clen, s.len);
        count += 1;
    }
    return XPathValue.fromNumber(@floatFromInt(count));
}

fn fnNormalizeSpace(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len > 1) return XPathError.InvalidArity;
    const s = if (args.len == 0)
        try fctx.doc.stringValue(fctx.alloc, fctx.context_node)
    else
        try args[0].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(s); } }

    let out = OwnedBytes.init(fctx.alloc);
    let i: usize = 0;
    let in_space = true;
    while (i < s.len) {
        if (isXPathSpace(s[i])) {
            if (!in_space) {
                out.appendByte(' ') catch return XPathError.OutOfMemory;
                in_space = true;
            }
        } else {
            out.appendByte(s[i]) catch return XPathError.OutOfMemory;
            in_space = false;
        }
        i += 1;
    }
    if (out.items.len > 0 and out.items[out.items.len - 1] == ' ') {
        out.items.len -= 1;
    }
    return XPathValue.fromOwnedString(out.toOwnedSlice() catch return XPathError.OutOfMemory);
}

fn fnTranslate(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 3) return XPathError.InvalidArity;
    const src = try args[0].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(src); } }
    const from_s = try args[1].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(from_s); } }
    const to_s = try args[2].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(to_s); } }

    let out = OwnedBytes.init(fctx.alloc);

    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (idx := std.mem.indexOfScalar(u8, from_s, c)) {
            if (idx < to_s.len) {
                out.appendByte(to_s[idx]) catch return XPathError.OutOfMemory;
            }
        } else {
            out.appendByte(c) catch return XPathError.OutOfMemory;
        }
        i += 1;
    }
    return XPathValue.fromOwnedString(out.toOwnedSlice() catch return XPathError.OutOfMemory);
}

// --- Section 4.3: Boolean Functions ---

fn fnBoolean(args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 1) return XPathError.InvalidArity;
    return XPathValue.fromBoolean(args[0].toBoolean());
}

fn fnNot(args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 1) return XPathError.InvalidArity;
    return XPathValue.fromBoolean(!args[0].toBoolean());
}

fn fnTrue(args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 0) return XPathError.InvalidArity;
    return XPathValue.fromBoolean(true);
}

fn fnFalse(args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 0) return XPathError.InvalidArity;
    return XPathValue.fromBoolean(false);
}

fn fnLang(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 1) return XPathError.InvalidArity;
    const target = try args[0].toString(fctx.alloc, fctx.doc);
    defer { unsafe { fctx.alloc.free(target); } }

    let cur: NodeId = fctx.context_node;
    while (cur != NULL_NODE) {
        const n = fctx.doc.getNode(cur);
        if (n.node_type == DomNodeType.ELEMENT_NODE) {
            if (lang_val := fctx.doc.getAttributeValue(cur, "xml:lang")) {
                if (std.ascii.eqlIgnoreCase(lang_val, target)) return XPathValue.fromBoolean(true);
                if (lang_val.len > target.len and
                    std.ascii.eqlIgnoreCase(lang_val[0..target.len], target) and
                    lang_val[target.len] == '-')
                {
                    return XPathValue.fromBoolean(true);
                }
                return XPathValue.fromBoolean(false);
            }
        }
        cur = n.parent;
    }
    return XPathValue.fromBoolean(false);
}

// --- Section 4.4: Number Functions ---

fn fnNumber(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len > 1) return XPathError.InvalidArity;
    if (args.len == 0) {
        const s = try fctx.doc.stringValue(fctx.alloc, fctx.context_node);
        defer { unsafe { fctx.alloc.free(s); } }
        return XPathValue.fromNumber(parseXPathNumber(s));
    }
    return XPathValue.fromNumber(try args[0].toNumber(fctx.alloc, fctx.doc));
}

fn fnSum(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 1) return XPathError.InvalidArity;
    if (args[0].kind != ValueKind.NodeSet) return XPathError.TypeMismatch;
    const ns = args[0].nodeset.?;
    let total: f64 = 0.0;
    let i: usize = 0;
    while (i < ns.nodes.items.len) {
        const s = try fctx.doc.stringValue(fctx.alloc, ns.nodes.items[i]);
        defer { unsafe { fctx.alloc.free(s); } }
        total += parseXPathNumber(s);
        i += 1;
    }
    return XPathValue.fromNumber(total);
}

fn fnFloor(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 1) return XPathError.InvalidArity;
    const n = try args[0].toNumber(fctx.alloc, fctx.doc);
    if (std.math.isNan(n) or std.math.isInf(n)) return XPathValue.fromNumber(n);
    return XPathValue.fromNumber(@floor(n));
}

fn fnCeiling(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 1) return XPathError.InvalidArity;
    const n = try args[0].toNumber(fctx.alloc, fctx.doc);
    if (std.math.isNan(n) or std.math.isInf(n)) return XPathValue.fromNumber(n);
    return XPathValue.fromNumber(@ceil(n));
}

fn fnRound(fctx: FunctionContext, args: []const XPathValue): XPathValue ! XPathError {
    if (args.len != 1) return XPathError.InvalidArity;
    const n = try args[0].toNumber(fctx.alloc, fctx.doc);
    return XPathValue.fromNumber(xpathRound(n));
}
