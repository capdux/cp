// XPath 1.0 NodeSet, XPathValue tagged union, type coercions, and W3C Section 3.4 comparisons.

const std = @import("std");
import { DomDocument, NodeId, XPathError } from "./types.cp";

pub const ValueKind = enum(u8) {
    NodeSet = 0,
    Number = 1,
    String = 2,
    Boolean = 3,
};

/// Ordered, deduplicated collection of DOM nodes matching W3C XPath 1.0 node-set semantics.
pub struct NodeSet {
    alloc: std.mem.Allocator,
    nodes: std.ArrayList(NodeId) = std.ArrayList(NodeId).empty,
    is_sorted: bool = true,

    pub static fn init(alloc: std.mem.Allocator): NodeSet {
        return NodeSet{ .alloc = alloc };
    }

    pub static fn fromSingle(alloc: std.mem.Allocator, id: NodeId): NodeSet ! XPathError {
        let ns = NodeSet.init(alloc);
        ns.nodes.append(alloc, id) catch return XPathError.OutOfMemory;
        return ns;
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): NodeSet ! XPathError {
        let out = NodeSet.init(alloc);
        out.nodes.appendSlice(alloc, _.nodes.items) catch return XPathError.OutOfMemory;
        out.is_sorted = _.is_sorted;
        return out;
    }

    pub fn size(): usize {
        return _.nodes.items.len;
    }

    pub fn isEmpty(): bool {
        return _.nodes.items.len == 0;
    }

    pub fn first(): NodeId? {
        if (_.nodes.items.len == 0) return null;
        return _.nodes.items[0];
    }

    pub fn toArray(): []const NodeId {
        return _.nodes.items;
    }

    pub fn contains(id: NodeId): bool {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (_.nodes.items[i] == id) return true;
            i += 1;
        }
        return false;
    }

    pub fn push(*_, id: NodeId): void ! XPathError {
        _.nodes.append(_.alloc, id) catch return XPathError.OutOfMemory;
        _.is_sorted = false;
    }

    pub fn pushUnique(*_, id: NodeId): void ! XPathError {
        if (!_.contains(id)) {
            _.nodes.append(_.alloc, id) catch return XPathError.OutOfMemory;
            _.is_sorted = false;
        }
    }

    pub fn mergeFrom(*_, other: *const NodeSet): void ! XPathError {
        let i: usize = 0;
        while (i < other.nodes.items.len) {
            try _.pushUnique(other.nodes.items[i]);
            i += 1;
        }
    }

    /// Sorts nodes into canonical document order and removes duplicates.
    pub fn sortAndDedup(*_, doc: *const DomDocument) {
        let items = _.nodes.items;
        if (items.len <= 1) {
            _.is_sorted = true;
            return;
        }
        // Insertion/shell sort by doc_order (fast and zero extra allocations)
        let gap: usize = items.len / 2;
        while (gap > 0) {
            let i: usize = gap;
            while (i < items.len) {
                const temp = items[i];
                const temp_order = doc.getNode(temp).doc_order;
                let j = i;
                while (j >= gap and doc.getNode(items[j - gap]).doc_order > temp_order) {
                    items[j] = items[j - gap];
                    j -= gap;
                }
                items[j] = temp;
                i += 1;
            }
            gap /= 2;
        }
        // Compact duplicates in place
        let write_idx: usize = 1;
        let read_idx: usize = 1;
        while (read_idx < items.len) {
            if (items[read_idx] != items[write_idx - 1]) {
                items[write_idx] = items[read_idx];
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.nodes.items.len = write_idx;
        _.is_sorted = true;
    }
}

/// Runtime XPath 1.0 value: NodeSet, Number (f64), String ([]u8), or Boolean (bool).
pub struct XPathValue {
    kind: ValueKind,
    num: f64 = 0.0,
    flag: bool = false,
    str: []u8 = &.{},
    nodeset: NodeSet? = null,

    pub static fn fromNumber(n: f64): XPathValue {
        return XPathValue{ .kind = ValueKind.Number, .num = n };
    }

    pub static fn fromBoolean(b: bool): XPathValue {
        return XPathValue{ .kind = ValueKind.Boolean, .flag = b };
    }

    pub static fn fromString(alloc: std.mem.Allocator, s: []const u8): XPathValue ! XPathError {
        const dup = unsafe { alloc.dupe(u8, s) } catch return XPathError.OutOfMemory;
        return XPathValue{ .kind = ValueKind.String, .str = dup };
    }

    pub static fn fromOwnedString(s: []u8): XPathValue {
        return XPathValue{ .kind = ValueKind.String, .str = s };
    }

    pub static fn fromNodeSet(ns: NodeSet): XPathValue {
        return XPathValue{ .kind = ValueKind.NodeSet, .nodeset = ns };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == ValueKind.String and _.str.len > 0) {
            unsafe { alloc.free(_.str); }
            _.str = &.{};
        }
        if (*ns := _.nodeset) {
            ns.deinit();
            _.nodeset = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): XPathValue ! XPathError {
        if (_.kind == ValueKind.Number) return XPathValue.fromNumber(_.num);
        if (_.kind == ValueKind.Boolean) return XPathValue.fromBoolean(_.flag);
        if (_.kind == ValueKind.String) return XPathValue.fromString(alloc, _.str);
        if (ns := _.nodeset) {
            return XPathValue.fromNodeSet(try ns.clone(alloc));
        }
        return XPathValue.fromNodeSet(NodeSet.init(alloc));
    }

    /// W3C XPath 1.0 Section 4.3 `boolean(object)` conversion.
    pub fn toBoolean(): bool {
        if (_.kind == ValueKind.Boolean) return _.flag;
        if (_.kind == ValueKind.Number) {
            return !std.math.isNan(_.num) and _.num != 0.0;
        }
        if (_.kind == ValueKind.String) return _.str.len > 0;
        if (ns := _.nodeset) return !ns.isEmpty();
        return false;
    }

    /// W3C XPath 1.0 Section 4.2 `string(object)` conversion.
    pub fn toString(alloc: std.mem.Allocator, doc: *const DomDocument): ([]u8) ! XPathError {
        if (_.kind == ValueKind.String) {
            return unsafe { alloc.dupe(u8, _.str) } catch return XPathError.OutOfMemory;
        }
        if (_.kind == ValueKind.Boolean) {
            return unsafe { alloc.dupe(u8, if (_.flag) "true" else "false") } catch return XPathError.OutOfMemory;
        }
        if (_.kind == ValueKind.Number) {
            return formatXPathNumber(alloc, _.num);
        }
        if (ns := _.nodeset) {
            if (first_id := ns.first()) {
                return doc.stringValue(alloc, first_id);
            }
        }
        return unsafe { alloc.alloc(u8, 0) } catch return XPathError.OutOfMemory;
    }

    /// W3C XPath 1.0 Section 4.4 `number(object)` conversion.
    pub fn toNumber(alloc: std.mem.Allocator, doc: *const DomDocument): f64 ! XPathError {
        if (_.kind == ValueKind.Number) return _.num;
        if (_.kind == ValueKind.Boolean) return if (_.flag) 1.0 else 0.0;
        if (_.kind == ValueKind.String) return parseXPathNumber(_.str);
        const s = try _.toString(alloc, doc);
        defer { unsafe { alloc.free(s); } }
        return parseXPathNumber(s);
    }
}

pub fn isXPathSpace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\n' or c == '\r';
}

/// Parses an XPath 1.0 string to IEEE 754 f64 (returns NaN on invalid syntax).
pub fn parseXPathNumber(raw: []const u8): f64 {
    let start: usize = 0;
    let end: usize = raw.len;
    while (start < end and isXPathSpace(raw[start])) start += 1;
    while (end > start and isXPathSpace(raw[end - 1])) end -= 1;
    const s = raw[start..end];
    if (s.len == 0) return std.math.nan(f64);

    let idx: usize = 0;
    let neg = false;
    if (s[idx] == '-') {
        neg = true;
        idx += 1;
    }
    if (idx >= s.len) return std.math.nan(f64);

    let has_digits = false;
    let seen_dot = false;
    let k = idx;
    while (k < s.len) {
        const c = s[k];
        if (c >= '0' and c <= '9') {
            has_digits = true;
        } else if (c == '.' and !seen_dot) {
            seen_dot = true;
        } else {
            return std.math.nan(f64);
        }
        k += 1;
    }
    if (!has_digits) return std.math.nan(f64);

    const val = std.fmt.parseFloat(f64, s[idx..]) catch return std.math.nan(f64);
    return if (neg) -val else val;
}

/// Formats an IEEE 754 f64 according to W3C XPath 1.0 Section 4.2.
pub fn formatXPathNumber(alloc: std.mem.Allocator, num: f64): ([]u8) ! XPathError {
    if (std.math.isNan(num)) return unsafe { alloc.dupe(u8, "NaN") } catch return XPathError.OutOfMemory;
    if (num == 0.0) return unsafe { alloc.dupe(u8, "0") } catch return XPathError.OutOfMemory;
    if (std.math.isPositiveInf(num)) return unsafe { alloc.dupe(u8, "Infinity") } catch return XPathError.OutOfMemory;
    if (std.math.isNegativeInf(num)) return unsafe { alloc.dupe(u8, "-Infinity") } catch return XPathError.OutOfMemory;

    const trunc = @trunc(num);
    if (trunc == num and @abs(num) < 9007199254740992.0) {
        const iv: i64 = @intFromFloat(trunc);
        return std.fmt.allocPrint(alloc, "{d}", .{iv}) catch return XPathError.OutOfMemory;
    }
    const raw = std.fmt.allocPrint(alloc, "{d}", .{num}) catch return XPathError.OutOfMemory;
    return raw;
}

pub const CompareOp = enum(u8) {
    Eq = 0,
    Neq = 1,
    Lt = 2,
    Lte = 3,
    Gt = 4,
    Gte = 5,
};

fn compareNums(a: f64, b: f64, op: CompareOp): bool {
    if (op == CompareOp.Eq) return a == b;
    if (op == CompareOp.Neq) return a != b;
    if (op == CompareOp.Lt) return a < b;
    if (op == CompareOp.Lte) return a <= b;
    if (op == CompareOp.Gt) return a > b;
    return a >= b;
}

fn compareStrings(a: []const u8, b: []const u8, op: CompareOp): bool {
    if (op == CompareOp.Eq) return std.mem.eql(u8, a, b);
    if (op == CompareOp.Neq) return !std.mem.eql(u8, a, b);
    return compareNums(parseXPathNumber(a), parseXPathNumber(b), op);
}

/// Full W3C XPath 1.0 Section 3.4 comparison across any combination of NodeSet/Boolean/Number/String.
pub fn compareXPathValues(
    alloc: std.mem.Allocator,
    doc: *const DomDocument,
    lhs: *const XPathValue,
    rhs: *const XPathValue,
    op: CompareOp,
): bool ! XPathError {
    // Case 1: Both NodeSets
    if (lhs.kind == ValueKind.NodeSet and rhs.kind == ValueKind.NodeSet) {
        const lns = lhs.nodeset.?;
        const rns = rhs.nodeset.?;
        let i: usize = 0;
        while (i < lns.nodes.items.len) {
            const ls = try doc.stringValue(alloc, lns.nodes.items[i]);
            defer { unsafe { alloc.free(ls); } }
            let j: usize = 0;
            while (j < rns.nodes.items.len) {
                const rs = try doc.stringValue(alloc, rns.nodes.items[j]);
                defer { unsafe { alloc.free(rs); } }
                if (compareStrings(ls, rs, op)) return true;
                j += 1;
            }
            i += 1;
        }
        return false;
    }

    // Case 2: One NodeSet and one scalar
    if (lhs.kind == ValueKind.NodeSet) {
        return compareNodeSetWithScalar(alloc, doc, &lhs.nodeset.?, rhs, op, false);
    }
    if (rhs.kind == ValueKind.NodeSet) {
        return compareNodeSetWithScalar(alloc, doc, &rhs.nodeset.?, lhs, op, true);
    }

    // Case 3: Relational (<, <=, >, >=) always converts both operands to Number
    if (op != CompareOp.Eq and op != CompareOp.Neq) {
        const ln = try lhs.toNumber(alloc, doc);
        const rn = try rhs.toNumber(alloc, doc);
        return compareNums(ln, rn, op);
    }

    // Case 4: Equality (=, !=) between scalars
    if (lhs.kind == ValueKind.Boolean or rhs.kind == ValueKind.Boolean) {
        const lb = lhs.toBoolean();
        const rb = rhs.toBoolean();
        return if (op == CompareOp.Eq) lb == rb else lb != rb;
    }
    if (lhs.kind == ValueKind.Number or rhs.kind == ValueKind.Number) {
        const ln = try lhs.toNumber(alloc, doc);
        const rn = try rhs.toNumber(alloc, doc);
        return compareNums(ln, rn, op);
    }
    const ls = try lhs.toString(alloc, doc);
    defer { unsafe { alloc.free(ls); } }
    const rs = try rhs.toString(alloc, doc);
    defer { unsafe { alloc.free(rs); } }
    return compareStrings(ls, rs, op);
}

fn flipOp(op: CompareOp): CompareOp {
    if (op == CompareOp.Lt) return CompareOp.Gt;
    if (op == CompareOp.Lte) return CompareOp.Gte;
    if (op == CompareOp.Gt) return CompareOp.Lt;
    if (op == CompareOp.Gte) return CompareOp.Lte;
    return op;
}

fn compareNodeSetWithScalar(
    alloc: std.mem.Allocator,
    doc: *const DomDocument,
    ns: *const NodeSet,
    scalar: *const XPathValue,
    op_in: CompareOp,
    swapped: bool,
): bool ! XPathError {
    const op = if (swapped) flipOp(op_in) else op_in;
    if (scalar.kind == ValueKind.Boolean) {
        const lb = !ns.isEmpty();
        const rb = scalar.flag;
        if (op == CompareOp.Eq) return lb == rb;
        if (op == CompareOp.Neq) return lb != rb;
        return compareNums(if (lb) 1.0 else 0.0, if (rb) 1.0 else 0.0, op);
    }
    let i: usize = 0;
    while (i < ns.nodes.items.len) {
        const s = try doc.stringValue(alloc, ns.nodes.items[i]);
        defer { unsafe { alloc.free(s); } }
        if (scalar.kind == ValueKind.Number or (op != CompareOp.Eq and op != CompareOp.Neq)) {
            const ln = parseXPathNumber(s);
            const rn = try scalar.toNumber(alloc, doc);
            if (compareNums(ln, rn, op)) return true;
        } else {
            const rs = try scalar.toString(alloc, doc);
            defer { unsafe { alloc.free(rs); } }
            if (compareStrings(s, rs, op)) return true;
        }
        i += 1;
    }
    return false;
}
