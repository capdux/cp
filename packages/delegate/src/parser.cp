// Text-level Rust `delegate! { to <target> { <methods...> } }` parser mirroring upstream `Parse` impls.

const std = @import("std");
import { DelegateError } from "./attributes.cp";
import {
    ArgumentModifier,
    DelegatedInput,
    DelegatedMethod,
    DelegatedSegment,
    MatchArm,
    TargetExpr,
} from "./inputs.cp";
import { expandDelegationBlock } from "./codegen.cp";

pub struct ParsedMethodOwned {
    pub attrs: [][]const u8,
    pub inputs: []DelegatedInput,
    pub method: DelegatedMethod,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.attrs.len > 0) unsafe { allocator.free(_.attrs); }
        if (_.inputs.len > 0) unsafe { allocator.free(_.inputs); }
    }
}

pub struct ParsedSegmentOwned {
    pub attrs: [][]const u8,
    pub closure_params: []DelegatedInput,
    pub match_arms: []MatchArm,
    pub methods_owned: []ParsedMethodOwned,
    pub methods: []DelegatedMethod,
    pub segment: DelegatedSegment,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.attrs.len > 0) unsafe { allocator.free(_.attrs); }
        if (_.closure_params.len > 0) unsafe { allocator.free(_.closure_params); }
        if (_.match_arms.len > 0) unsafe { allocator.free(_.match_arms); }
        let i: usize = 0;
        while (i < _.methods_owned.len) {
            _.methods_owned[i].deinit(allocator);
            i += 1;
        }
        if (_.methods_owned.len > 0) unsafe { allocator.free(_.methods_owned); }
        if (_.methods.len > 0) unsafe { allocator.free(_.methods); }
    }
}

pub struct ParsedBlockOwned {
    pub segments_owned: []ParsedSegmentOwned,
    pub segments: []DelegatedSegment,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.segments_owned.len) {
            _.segments_owned[i].deinit(allocator);
            i += 1;
        }
        if (_.segments_owned.len > 0) unsafe { allocator.free(_.segments_owned); }
        if (_.segments.len > 0) unsafe { allocator.free(_.segments); }
    }
}

fn skipWsAndComments(src: []const u8, start: usize): usize {
    let i = start;
    while (i < src.len) {
        while (i < src.len and (src[i] == ' ' or src[i] == '\t' or src[i] == '\r' or src[i] == '\n')) : (i += 1) {}
        if (i + 1 < src.len and src[i] == '/' and src[i + 1] == '/') {
            while (i < src.len and src[i] != '\n') : (i += 1) {}
            continue;
        }
        if (i + 1 < src.len and src[i] == '/' and src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.len and !(src[i] == '*' and src[i + 1] == '/')) : (i += 1) {}
            if (i + 1 < src.len) i += 2;
            continue;
        }
        break;
    }
    return i;
}

fn isIdentChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_';
}

fn findMatchingDelimiter(src: []const u8, open_pos: usize, open_ch: u8, close_ch: u8): usize? {
    if (open_pos >= src.len or src[open_pos] != open_ch) return null;
    let depth: usize = 0;
    let in_str = false;
    let i = open_pos;
    while (i < src.len) {
        const c = src[i];
        if (in_str) {
            if (c == '\\' and i + 1 < src.len) {
                i += 2;
                continue;
            }
            if (c == '"') in_str = false;
            i += 1;
            continue;
        }
        if (c == '"') {
            in_str = true;
            i += 1;
            continue;
        }
        if (c == open_ch) {
            depth += 1;
        } else if (c == close_ch) {
            if (depth > 0) depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

fn parseLeadingAttrs(allocator: std.mem.Allocator, src: []const u8, start: usize): !struct { attrs: [][]const u8, next: usize } {
    let list: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer list.deinit(allocator);
    let i = skipWsAndComments(src, start);
    while (i + 1 < src.len and src[i] == '#' and src[i + 1] == '[') {
        const close_b = findMatchingDelimiter(src, i + 1, '[', ']') orelse return DelegateError.ParseError;
        const inner = std.mem.trim(u8, src[i + 2 .. close_b], " \t\r\n");
        try list.append(allocator, inner);
        i = skipWsAndComments(src, close_b + 1);
    }
    return .{ .attrs = try list.toOwnedSlice(allocator), .next = i };
}

/// Parse a comma-separated parameter list containing receivers, typed params (with optional
/// `#[into]`/`#[as_ref]`/`#[newtype]`), and bracketed argument expressions `[ expr ]`.
pub fn parseDelegatedInputList(allocator: std.mem.Allocator, raw_list: []const u8): ![]DelegatedInput {
    let out: std.ArrayListUnmanaged(DelegatedInput) = .empty;
    errdefer out.deinit(allocator);

    let i = skipWsAndComments(raw_list, 0);
    while (i < raw_list.len) {
        // Find end of this item at top-level comma
        const item_start = i;
        let depth_p: usize = 0;
        let depth_b: usize = 0;
        let depth_a: usize = 0;
        let depth_c: usize = 0;
        while (i < raw_list.len) {
            const c = raw_list[i];
            if (c == '(') depth_p += 1;
            if (c == ')' and depth_p > 0) depth_p -= 1;
            if (c == '[') depth_b += 1;
            if (c == ']' and depth_b > 0) depth_b -= 1;
            if (c == '<') depth_a += 1;
            if (c == '>' and depth_a > 0) depth_a -= 1;
            if (c == '{') depth_c += 1;
            if (c == '}' and depth_c > 0) depth_c -= 1;
            if (c == ',' and depth_p == 0 and depth_b == 0 and depth_a == 0 and depth_c == 0) break;
            i += 1;
        }
        const seg = std.mem.trim(u8, raw_list[item_start..i], " \t\r\n");
        if (i < raw_list.len and raw_list[i] == ',') i += 1;
        i = skipWsAndComments(raw_list, i);
        if (seg.len == 0) continue;

        if (seg[0] == '[' and seg[seg.len - 1] == ']') {
            const expr = std.mem.trim(u8, seg[1 .. seg.len - 1], " \t\r\n");
            try out.append(allocator, DelegatedInput.bracketedArg(expr));
            continue;
        }

        // Optional leading attribute modifier on parameter
        const attr_res = try parseLeadingAttrs(allocator, seg, 0);
        defer { unsafe { allocator.free(attr_res.attrs); } }
        if (attr_res.attrs.len > 1) return DelegateError.MultipleArgumentModifiers;
        const modifier: ArgumentModifier = if (attr_res.attrs.len == 1)
            try ArgumentModifier.parse(attr_res.attrs[0])
        else
            .None;

        const rest = std.mem.trim(u8, seg[attr_res.next..], " \t\r\n");
        if (std.mem.eql(u8, rest, "self") or std.mem.eql(u8, rest, "&self") or
            std.mem.eql(u8, rest, "&mut self") or std.mem.eql(u8, rest, "mut self"))
        {
            try out.append(allocator, DelegatedInput.receiver(rest));
            continue;
        }

        const colon = std.mem.indexOfScalar(u8, rest, ':') orelse return DelegateError.ParseError;
        let pname = std.mem.trim(u8, rest[0..colon], " \t\r\n");
        if (std.mem.startsWith(u8, pname, "mut ")) {
            pname = std.mem.trimStart(u8, pname[4..], " \t\r\n");
        }
        const pty = std.mem.trim(u8, rest[colon + 1 ..], " \t\r\n");
        try out.append(allocator, DelegatedInput.paramWithModifier(pname, pty, modifier));
    }

    return out.toOwnedSlice(allocator);
}

fn parseOneMethod(allocator: std.mem.Allocator, src: []const u8, start: usize): !struct { owned: ParsedMethodOwned, next: usize } {
    const attr_res = try parseLeadingAttrs(allocator, src, start);
    errdefer { unsafe { allocator.free(attr_res.attrs); } }

    let p = attr_res.next;
    let vis: []const u8 = "";
    if (std.mem.startsWith(u8, src[p..], "pub")) {
        const after_pub = p + 3;
        if (after_pub < src.len and src[after_pub] == '(') {
            const close_v = findMatchingDelimiter(src, after_pub, '(', ')') orelse return DelegateError.ParseError;
            vis = src[p .. close_v + 1];
            p = skipWsAndComments(src, close_v + 1);
        } else if (after_pub < src.len and (src[after_pub] == ' ' or src[after_pub] == '\t' or src[after_pub] == '\n')) {
            vis = "pub";
            p = skipWsAndComments(src, after_pub);
        }
    }

    let is_const = false;
    let is_async = false;
    let is_unsafe = false;
    while (p < src.len) {
        if (std.mem.startsWith(u8, src[p..], "const") and p + 5 < src.len and !isIdentChar(src[p + 5])) {
            is_const = true;
            p = skipWsAndComments(src, p + 5);
        } else if (std.mem.startsWith(u8, src[p..], "async") and p + 5 < src.len and !isIdentChar(src[p + 5])) {
            is_async = true;
            p = skipWsAndComments(src, p + 5);
        } else if (std.mem.startsWith(u8, src[p..], "unsafe") and p + 6 < src.len and !isIdentChar(src[p + 6])) {
            is_unsafe = true;
            p = skipWsAndComments(src, p + 6);
        } else {
            break;
        }
    }

    if (!std.mem.startsWith(u8, src[p..], "fn") or p + 2 >= src.len or isIdentChar(src[p + 2])) {
        return DelegateError.ParseError;
    }
    p = skipWsAndComments(src, p + 2);
    const id_start = p;
    while (p < src.len and isIdentChar(src[p])) : (p += 1) {}
    if (p == id_start) return DelegateError.ParseError;
    const ident = src[id_start..p];
    p = skipWsAndComments(src, p);

    let generics: []const u8 = "";
    if (p < src.len and src[p] == '<') {
        const close_g = findMatchingDelimiter(src, p, '<', '>') orelse return DelegateError.ParseError;
        generics = src[p .. close_g + 1];
        p = skipWsAndComments(src, close_g + 1);
    }

    if (p >= src.len or src[p] != '(') return DelegateError.ParseError;
    const close_p = findMatchingDelimiter(src, p, '(', ')') orelse return DelegateError.ParseError;
    const inputs = try parseDelegatedInputList(allocator, src[p + 1 .. close_p]);
    errdefer { unsafe { allocator.free(inputs); } }
    p = skipWsAndComments(src, close_p + 1);

    // Optional `-> ReturnType` and optional `where ...` up to `;`
    let ret_ty: []const u8 = "";
    let where_clause: []const u8 = "";
    const term_start = p;
    while (p < src.len and src[p] != ';' and src[p] != '{') : (p += 1) {}
    if (p >= src.len) return DelegateError.ParseError;
    if (src[p] == '{') return DelegateError.MethodBodyNotAllowed;

    const tail = std.mem.trim(u8, src[term_start..p], " \t\r\n");
    if (std.mem.startsWith(u8, tail, "->")) {
        const after_arrow = std.mem.trimStart(u8, tail[2..], " \t\r\n");
        if (wpos := std.mem.indexOf(u8, after_arrow, "where")) {
            ret_ty = std.mem.trim(u8, after_arrow[0..wpos], " \t\r\n");
            where_clause = std.mem.trim(u8, after_arrow[wpos..], " \t\r\n");
        } else {
            ret_ty = after_arrow;
        }
    } else if (std.mem.startsWith(u8, tail, "where")) {
        where_clause = tail;
    }

    const dm = DelegatedMethod{
        .attrs = attr_res.attrs,
        .visibility = vis,
        .is_const = is_const,
        .is_async = is_async,
        .is_unsafe = is_unsafe,
        .ident = ident,
        .generics = generics,
        .inputs = inputs,
        .return_type = ret_ty,
        .where_clause = where_clause,
    };

    return .{
        .owned = .{ .attrs = attr_res.attrs, .inputs = inputs, .method = dm },
        .next = skipWsAndComments(src, p + 1),
    };
}

/// Parse a `delegate!` macro body string into a `ParsedBlockOwned` AST.
pub fn parseDelegationBlockSource(allocator: std.mem.Allocator, src: []const u8): !ParsedBlockOwned {
    let segs_owned: std.ArrayListUnmanaged(ParsedSegmentOwned) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < segs_owned.items.len) {
            segs_owned.items[k].deinit(allocator);
            k += 1;
        }
        segs_owned.deinit(allocator);
    }

    let p = skipWsAndComments(src, 0);
    while (p < src.len) {
        const seg_attrs = try parseLeadingAttrs(allocator, src, p);
        errdefer { unsafe { allocator.free(seg_attrs.attrs); } }
        p = seg_attrs.next;

        if (std.mem.startsWith(u8, src[p..], "target") and p + 6 < src.len and !isIdentChar(src[p + 6])) {
            return DelegateError.DeprecatedTargetKeyword;
        }
        if (!std.mem.startsWith(u8, src[p..], "to") or p + 2 >= src.len or isIdentChar(src[p + 2])) {
            return DelegateError.ExpectedToKeyword;
        }
        p = skipWsAndComments(src, p + 2);

        // Scan target expression until the `{` opening the methods block
        const expr_start = p;
        let depth_p: usize = 0;
        let depth_b: usize = 0;
        while (p < src.len) {
            const c = src[p];
            if (c == '(') depth_p += 1;
            if (c == ')' and depth_p > 0) depth_p -= 1;
            if (c == '[') depth_b += 1;
            if (c == ']' and depth_b > 0) depth_b -= 1;
            if (c == '{' and depth_p == 0 and depth_b == 0) break;
            p += 1;
        }
        if (p >= src.len or src[p] != '{') return DelegateError.ParseError;
        const target_raw = std.mem.trim(u8, src[expr_start..p], " \t\r\n");
        const close_brace = findMatchingDelimiter(src, p, '{', '}') orelse return DelegateError.ParseError;
        const methods_body = src[p + 1 .. close_brace];
        p = skipWsAndComments(src, close_brace + 1);

        // Parse optional closure target `|k: u32| body`
        let empty_cp_backing: [1]DelegatedInput = .{DelegatedInput.receiver("&self")};
        let closure_params_owned: []DelegatedInput = empty_cp_backing[0..0];
        let target: TargetExpr = TargetExpr.simple(target_raw);
        if (target_raw.len > 2 and target_raw[0] == '|') {
            if (end_bar := std.mem.indexOfScalarPos(u8, target_raw, 1, '|')) {
                closure_params_owned = try parseDelegatedInputList(allocator, target_raw[1..end_bar]);
                const cbody = std.mem.trim(u8, target_raw[end_bar + 1 ..], " \t\r\n");
                target = TargetExpr.closure(closure_params_owned, cbody);
            }
        }
        errdefer if (closure_params_owned.len > 0) unsafe { allocator.free(closure_params_owned); }

        let methods_owned: std.ArrayListUnmanaged(ParsedMethodOwned) = .empty;
        errdefer {
            let mk: usize = 0;
            while (mk < methods_owned.items.len) {
                methods_owned.items[mk].deinit(allocator);
                mk += 1;
            }
            methods_owned.deinit(allocator);
        }

        let mp = skipWsAndComments(methods_body, 0);
        while (mp < methods_body.len) {
            const parsed_m = try parseOneMethod(allocator, methods_body, mp);
            try methods_owned.append(allocator, parsed_m.owned);
            mp = parsed_m.next;
        }

        const owned_slice = try methods_owned.toOwnedSlice(allocator);
        let dm_slice = try unsafe { allocator.alloc(DelegatedMethod, owned_slice.len) };
        let mi: usize = 0;
        while (mi < owned_slice.len) {
            dm_slice[mi] = owned_slice[mi].method;
            mi += 1;
        }

        const empty_arms_backing: [1]MatchArm = .{.{ .pattern = "", .body = "" }};
        const seg = DelegatedSegment{
            .attrs = seg_attrs.attrs,
            .target = target,
            .methods = dm_slice,
        };
        try segs_owned.append(allocator, .{
            .attrs = seg_attrs.attrs,
            .closure_params = closure_params_owned,
            .match_arms = empty_arms_backing[0..0],
            .methods_owned = owned_slice,
            .methods = dm_slice,
            .segment = seg,
        });
    }

    const owned_segs = try segs_owned.toOwnedSlice(allocator);
    let seg_slice = try unsafe { allocator.alloc(DelegatedSegment, owned_segs.len) };
    let si: usize = 0;
    while (si < owned_segs.len) {
        seg_slice[si] = owned_segs[si].segment;
        si += 1;
    }

    return .{ .segments_owned = owned_segs, .segments = seg_slice };
}

/// End-to-end text-level `delegate!(source)` parser and expander.
pub fn delegateFromSource(allocator: std.mem.Allocator, src: []const u8): ![]u8 {
    let parsed = try parseDelegationBlockSource(allocator, src);
    defer parsed.deinit(allocator);
    return expandDelegationBlock(allocator, parsed.segments);
}
