// Source: cp/lib/http_router/types.cp (Radix Trie HTTP Router Core Types)
// Accelerated with 16-lane @Vector(16, u8) SIMD path segment scanning and @memcpy.

import { OwnedBytes, ManagedVec } from "cap:col";

type RouterVec16 = @Vector(16, u8);

pub const MAX_PARAMS: usize = 16;

pub const RouterError = error {
    OutOfMemory,
    InvalidPattern,
    InvalidCatchAll,
    RouteConflict,
    TooManyParams,
};

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RouterMethod {
    GET,
    POST,
    PUT,
    DELETE,
    PATCH,
    HEAD,
    OPTIONS,

    pub fn index(): usize {
        return switch (_) {
            .GET => 0,
            .POST => 1,
            .PUT => 2,
            .DELETE => 3,
            .PATCH => 4,
            .HEAD => 5,
            .OPTIONS => 6,
        };
    }

    pub fn bit(): u8 {
        return @as(u8, 1) << @as(u3, @intCast(_.index()));
    }

    pub fn toString(): []const u8 {
        return switch (_) {
            .GET => "GET",
            .POST => "POST",
            .PUT => "PUT",
            .DELETE => "DELETE",
            .PATCH => "PATCH",
            .HEAD => "HEAD",
            .OPTIONS => "OPTIONS",
        };
    }

    pub static fn fromString(s: []const u8): RouterMethod? {
        if (std.mem.eql(u8, s, "GET")) return .GET;
        if (std.mem.eql(u8, s, "POST")) return .POST;
        if (std.mem.eql(u8, s, "PUT")) return .PUT;
        if (std.mem.eql(u8, s, "DELETE")) return .DELETE;
        if (std.mem.eql(u8, s, "PATCH")) return .PATCH;
        if (std.mem.eql(u8, s, "HEAD")) return .HEAD;
        if (std.mem.eql(u8, s, "OPTIONS")) return .OPTIONS;
        return null;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PathParam {
    name: []const u8,
    value: []const u8,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RouteMatch {
    handler_id: usize,
    params: [MAX_PARAMS]PathParam,
    param_count: usize,

    pub static fn init(handler_id: usize): RouteMatch {
        let rm: RouteMatch = undefined;
        rm.handler_id = handler_id;
        rm.param_count = 0;
        return rm;
    }

    pub fn getParam(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.param_count) {
            if (std.mem.eql(u8, _.params[i].name, name)) {
                return _.params[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn paramSlice(): []const PathParam {
        return _.params[0.._.param_count];
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AllowInfo {
    buf: [64]u8,
    len: usize,

    pub static fn fromMask(mask: u8): AllowInfo {
        let info: AllowInfo = undefined;
        info.len = 0;
        const methods: [7]RouterMethod = [
            RouterMethod.GET,
            RouterMethod.POST,
            RouterMethod.PUT,
            RouterMethod.DELETE,
            RouterMethod.PATCH,
            RouterMethod.HEAD,
            RouterMethod.OPTIONS
        ];
        let first = true;
        for (m of methods) {
            if ((mask & m.bit()) != 0) {
                if (!first) {
                    if (info.len + 2 <= info.buf.len) {
                        info.buf[info.len] = ',';
                        info.buf[info.len + 1] = ' ';
                        info.len += 2;
                    }
                }
                const s = m.toString();
                if (info.len + s.len <= info.buf.len) {
                    @memcpy(info.buf[info.len .. info.len + s.len], s);
                    info.len += s.len;
                }
                first = false;
            }
        }
        return info;
    }

    pub fn allowHeader(): []const u8 {
        return _.buf[0.._.len];
    }
}

pub const RouteResult = union(enum) {
    matched: RouteMatch,
    method_not_allowed: AllowInfo,
    not_found: void,

    pub fn matchInfo(): RouteMatch? {
        if (_ == .matched) return _.matched;
        return null;
    }

    pub fn allowInfo(): AllowInfo? {
        if (_ == .method_not_allowed) return _.method_not_allowed;
        return null;
    }

    pub fn isNotFound(): bool {
        return _ == .not_found;
    }
};

type StrSlice = []const u8;

const MAX_SEGMENTS: usize = 64;

enum NodeKind {
    kind_static,
    kind_param,
    kind_catch_all,
}

struct SegSpan {
    start: usize,
    end: usize,
}

struct TrieNode {
    segment: []const u8,
    kind: NodeKind,
    method_mask: u8,
    handlers: [7]usize,
    static_children: ManagedVec<*TrieNode>,
    param_child: (*TrieNode)?,
    catch_all_child: (*TrieNode)?,

    static fn create(alloc: std.mem.Allocator, segment: []const u8, kind: NodeKind): RouterError!*TrieNode {
        const node: *TrieNode = unsafe { alloc.create(TrieNode) } catch return RouterError.OutOfMemory;
        node.* = TrieNode{
            .segment = segment,
            .kind = kind,
            .method_mask = 0,
            .handlers = [0, 0, 0, 0, 0, 0, 0],
            .static_children = ManagedVec<*TrieNode>.init(alloc),
            .param_child = null,
            .catch_all_child = null,
        };
        return node;
    }

    fn destroy(*_, alloc: std.mem.Allocator) {
        for (child of _.static_children.items) {
            child.destroy(alloc);
        }
        _.static_children.deinit();
        if (p := _.param_child) {
            p.destroy(alloc);
        }
        if (c := _.catch_all_child) {
            c.destroy(alloc);
        }
        unsafe {
            alloc.destroy(_);
        }
    }
}

fn splitSegments(path: []const u8, out_spans: *[MAX_SEGMENTS]SegSpan): usize {
    let count: usize = 0;
    let i: usize = 0;
    const len = path.len;
    const v_slash: RouterVec16 = @splat('/');
    const v_q: RouterVec16 = @splat('?');
    while (i < len) {
        if (path[i] == '?') break;
        while (i < len and path[i] == '/') {
            i += 1;
        }
        if (i >= len or path[i] == '?') break;
        const start = i;
        while (i + 16 <= len) {
            const chunk: RouterVec16 = path[i..][0..16].*;
            const m_slash: u16 = @bitCast(chunk == v_slash);
            const m_q: u16 = @bitCast(chunk == v_q);
            const mask: u16 = m_slash | m_q;
            if (mask != 0) {
                i += @ctz(mask) as usize;
                break;
            }
            i += 16;
        }
        while (i < len and path[i] != '/' and path[i] != '?') {
            i += 1;
        }
        if (count < MAX_SEGMENTS) {
            out_spans[count] = SegSpan{ .start = start, .end = i };
            count += 1;
        }
    }
    return count;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RouteGroup {
    router: *HttpRouter,
    prefix: []const u8,

    pub fn addRoute(method: RouterMethod, pattern: []const u8, handler_id: usize): RouterError!void {
        const joined = try _.router.joinPrefix(_.prefix, pattern);
        try _.router.addRoute(method, joined, handler_id);
    }

    pub fn get(pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.GET, pattern, handler_id);
    }

    pub fn post(pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.POST, pattern, handler_id);
    }

    pub fn put(pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.PUT, pattern, handler_id);
    }

    pub fn delete(pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.DELETE, pattern, handler_id);
    }

    pub fn patch(pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.PATCH, pattern, handler_id);
    }

    pub fn head(pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.HEAD, pattern, handler_id);
    }

    pub fn options(pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.OPTIONS, pattern, handler_id);
    }

    pub fn group(sub_prefix: []const u8): RouterError!RouteGroup {
        const joined = try _.router.joinPrefix(_.prefix, sub_prefix);
        return RouteGroup{
            .router = _.router,
            .prefix = joined,
        };
    }
}

pub struct HttpRouter {
    alloc: std.mem.Allocator,
    root: *TrieNode,
    owned_strings: ManagedVec<OwnedBytes>,

    pub static fn init(alloc: std.mem.Allocator): RouterError!HttpRouter {
        const root = try TrieNode.create(alloc, "", .kind_static);
        return HttpRouter{
            .alloc = alloc,
            .root = root,
            .owned_strings = ManagedVec<OwnedBytes>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.root.destroy(_.alloc);
        let i: usize = 0;
        while (i < _.owned_strings.len) : (i += 1) {
            _.owned_strings.items[i].deinit();
        }
        _.owned_strings.deinit();
    }

    fn dupString(*_, s: []const u8): RouterError![]const u8 {
        let copy = OwnedBytes.fromSlice(_.alloc, s) catch return RouterError.OutOfMemory;
        const slice = copy.asSlice();
        _.owned_strings.push(copy) catch {
            copy.deinit();
            return RouterError.OutOfMemory;
        };
        return slice;
    }

    fn joinPrefix(*_, prefix: []const u8, sub: []const u8): RouterError![]const u8 {
        let p_spans: [MAX_SEGMENTS]SegSpan = undefined;
        let s_spans: [MAX_SEGMENTS]SegSpan = undefined;
        const p_count = splitSegments(prefix, &p_spans);
        const s_count = splitSegments(sub, &s_spans);

        let total_len: usize = 0;
        let i: usize = 0;
        while (i < p_count) {
            total_len += 1 + (p_spans[i].end - p_spans[i].start);
            i += 1;
        }
        i = 0;
        while (i < s_count) {
            total_len += 1 + (s_spans[i].end - s_spans[i].start);
            i += 1;
        }
        if (total_len == 0) {
            return try _.dupString("/");
        }

        let buf = OwnedBytes.init(_.alloc);
        buf.reserve(total_len) catch {
            buf.deinit();
            return RouterError.OutOfMemory;
        };
        i = 0;
        while (i < p_count) {
            buf.appendByte('/') catch {
                buf.deinit();
                return RouterError.OutOfMemory;
            };
            const seg = prefix[p_spans[i].start..p_spans[i].end];
            if (seg.len > 0) {
                buf.appendSlice(seg) catch {
                    buf.deinit();
                    return RouterError.OutOfMemory;
                };
            }
            i += 1;
        }
        i = 0;
        while (i < s_count) {
            buf.appendByte('/') catch {
                buf.deinit();
                return RouterError.OutOfMemory;
            };
            const seg = sub[s_spans[i].start..s_spans[i].end];
            if (seg.len > 0) {
                buf.appendSlice(seg) catch {
                    buf.deinit();
                    return RouterError.OutOfMemory;
                };
            }
            i += 1;
        }

        const slice = buf.asSlice();
        _.owned_strings.push(buf) catch {
            buf.deinit();
            return RouterError.OutOfMemory;
        };
        return slice;
    }

    pub fn addRoute(*_, method: RouterMethod, pattern: []const u8, handler_id: usize): RouterError!void {
        let spans: [MAX_SEGMENTS]SegSpan = undefined;
        const count = splitSegments(pattern, &spans);

        let param_count: usize = 0;
        let i: usize = 0;
        while (i < count) {
            const seg = pattern[spans[i].start..spans[i].end];
            if (seg[0] == '*') {
                if (i + 1 != count) return RouterError.InvalidCatchAll;
                if (seg.len <= 1) return RouterError.InvalidPattern;
                param_count += 1;
            } else if (seg[0] == ':') {
                if (seg.len <= 1) return RouterError.InvalidPattern;
                param_count += 1;
            }
            i += 1;
        }
        if (param_count > MAX_PARAMS) {
            return RouterError.TooManyParams;
        }

        let curr = _.root;
        i = 0;
        while (i < count) {
            const seg = pattern[spans[i].start..spans[i].end];
            if (seg[0] == '*') {
                const name = seg[1..];
                if (curr.catch_all_child != null) {
                    const existing = curr.catch_all_child.?;
                    if (!std.mem.eql(u8, existing.segment, name)) {
                        return RouterError.RouteConflict;
                    }
                    curr = existing;
                } else {
                    const owned = try _.dupString(name);
                    const node: *TrieNode = try TrieNode.create(_.alloc, owned, .kind_catch_all);
                    curr.catch_all_child = node;
                    curr = curr.catch_all_child.?;
                }
            } else if (seg[0] == ':') {
                const name = seg[1..];
                if (curr.param_child != null) {
                    const existing = curr.param_child.?;
                    if (!std.mem.eql(u8, existing.segment, name)) {
                        return RouterError.RouteConflict;
                    }
                    curr = existing;
                } else {
                    const owned = try _.dupString(name);
                    const node: *TrieNode = try TrieNode.create(_.alloc, owned, .kind_param);
                    curr.param_child = node;
                    curr = curr.param_child.?;
                }
            } else {
                let found: (*TrieNode)? = null;
                for (child of curr.static_children.items) {
                    if (std.mem.eql(u8, child.segment, seg)) {
                        found = child;
                        break;
                    }
                }
                if (found != null) {
                    curr = found.?;
                } else {
                    const owned = try _.dupString(seg);
                    const node: *TrieNode = try TrieNode.create(_.alloc, owned, .kind_static);
                    curr.static_children.ensureUnusedCapacity(1) catch {
                        node.destroy(_.alloc);
                        return RouterError.OutOfMemory;
                    };
                    curr.static_children.appendAssumeCapacity(node);
                    curr = curr.static_children.items[curr.static_children.items.len - 1];
                }
            }
            i += 1;
        }

        const mbit = method.bit();
        if ((curr.method_mask & mbit) != 0) {
            return RouterError.RouteConflict;
        }
        curr.method_mask |= mbit;
        curr.handlers[method.index()] = handler_id;
    }

    pub fn get(*_, pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.GET, pattern, handler_id);
    }

    pub fn post(*_, pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.POST, pattern, handler_id);
    }

    pub fn put(*_, pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.PUT, pattern, handler_id);
    }

    pub fn delete(*_, pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.DELETE, pattern, handler_id);
    }

    pub fn patch(*_, pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.PATCH, pattern, handler_id);
    }

    pub fn head(*_, pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.HEAD, pattern, handler_id);
    }

    pub fn options(*_, pattern: []const u8, handler_id: usize): RouterError!void {
        try _.addRoute(.OPTIONS, pattern, handler_id);
    }

    pub fn group(*_, prefix: []const u8): RouterError!RouteGroup {
        const norm = try _.joinPrefix("", prefix);
        return RouteGroup{
            .router = _,
            .prefix = norm,
        };
    }

    pub fn match(method: RouterMethod, path: []const u8): RouteResult {
        let spans: [MAX_SEGMENTS]SegSpan = undefined;
        const count = splitSegments(path, &spans);
        let rm = RouteMatch.init(0);
        let allow_mask: u8 = 0;

        if (matchNode(_.root, method, path, &spans, count, 0, &rm, &allow_mask)) {
            return RouteResult{ .matched = rm };
        }
        if (allow_mask != 0) {
            return RouteResult{ .method_not_allowed = AllowInfo.fromMask(allow_mask) };
        }
        return RouteResult.not_found;
    }
}

fn matchNode(
    node: *const TrieNode,
    method: RouterMethod,
    path: []const u8,
    spans: *const [MAX_SEGMENTS]SegSpan,
    count: usize,
    idx: usize,
    rm: *RouteMatch,
    allow_mask: *u8,
): bool {
    if (idx == count) {
        if (node.method_mask != 0) {
            if ((node.method_mask & method.bit()) != 0) {
                rm.handler_id = node.handlers[method.index()];
                return true;
            }
            allow_mask.* |= node.method_mask;
        }
        if (ca := node.catch_all_child) {
            if (ca.method_mask != 0) {
                const saved_count = rm.param_count;
                if (rm.param_count < MAX_PARAMS) {
                    rm.params[rm.param_count] = PathParam{ .name = ca.segment, .value = "" };
                    rm.param_count += 1;
                }
                if ((ca.method_mask & method.bit()) != 0) {
                    rm.handler_id = ca.handlers[method.index()];
                    return true;
                }
                allow_mask.* |= ca.method_mask;
                rm.param_count = saved_count;
            }
        }
        return false;
    }

    const seg = path[spans[idx].start..spans[idx].end];

    // 1. Static priority
    for (child of node.static_children.items) {
        if (std.mem.eql(u8, child.segment, seg)) {
            if (matchNode(child, method, path, spans, count, idx + 1, rm, allow_mask)) {
                return true;
            }
            break;
        }
    }

    // 2. Param priority
    if (p := node.param_child) {
        if (rm.param_count < MAX_PARAMS) {
            const saved_count = rm.param_count;
            rm.params[rm.param_count] = PathParam{ .name = p.segment, .value = seg };
            rm.param_count += 1;
            if (matchNode(p, method, path, spans, count, idx + 1, rm, allow_mask)) {
                return true;
            }
            rm.param_count = saved_count;
        }
    }

    // 3. Catch-All priority
    if (ca := node.catch_all_child) {
        if (ca.method_mask != 0) {
            const saved_count = rm.param_count;
            if (rm.param_count < MAX_PARAMS) {
                const start_pos = spans[idx].start;
                const end_pos = spans[count - 1].end;
                rm.params[rm.param_count] = PathParam{
                    .name = ca.segment,
                    .value = path[start_pos..end_pos],
                };
                rm.param_count += 1;
            }
            if ((ca.method_mask & method.bit()) != 0) {
                rm.handler_id = ca.handlers[method.index()];
                return true;
            }
            allow_mask.* |= ca.method_mask;
            rm.param_count = saved_count;
        }
    }

    return false;
}
