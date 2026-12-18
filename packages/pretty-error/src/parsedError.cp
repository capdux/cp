const std = @import("std");

/// Raw error descriptor passed to `ParsedError` and `PrettyError.render`.
pub struct ErrorInput {
    kind: ([]const u8)? = null,
    message: ([]const u8)? = null,
    stack: ([]const u8)? = null,
    wrapper: ([]const u8)? = null,
    err_type: ([]const u8)? = null,
}

/// Parsed single frame from a V8 / Node.js stack trace.
pub struct TraceItem {
    is_custom: bool = false,
    custom_text: []const u8 = "",
    original: []const u8 = "",
    what: ([]const u8)? = null,
    addr: ([]const u8)? = null,
    path: ([]const u8)? = null,
    dir: ([]const u8)? = null,
    file: ([]const u8)? = null,
    line: i64? = null,
    col: i64? = null,
    js_line: i64? = null,
    js_col: i64? = null,
    package_name: []const u8 = "[current]",
    shortened_path: ([]const u8)? = null,
    shortened_addr: ([]const u8)? = null,
    extra: ([]const u8)? = null,
    packages: [][]const u8 = [],
}

pub struct RectifiedPath {
    path: []u8,
    packages: [][]const u8,
}

fn isIdentChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$';
}

fn isDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn trimWs(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

/// Normalizes Windows backslashes (`\` or `\\`) to forward slashes `/`.
pub fn fixPath(alloc: std.mem.Allocator, raw: []const u8): anyerror![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '\\') {
            try out.append(alloc, '/');
            if (i + 1 < raw.len && raw[i + 1] == '\\') {
                i += 2;
            } else {
                i += 1;
            }
        } else {
            try out.append(alloc, raw[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

fn pathBasename(p: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, p, '/')) {
        return p[(idx + 1)..];
    }
    return p;
}

fn pathDirname(p: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, p, '/')) {
        if (idx == 0) return "/";
        return p[0..idx];
    }
    return "";
}

fn parseTrailingLineCol(s: []const u8): struct { prefix: []const u8, line: i64, col: i64 }? {
    const last_colon = std.mem.lastIndexOfScalar(u8, s, ':') ?? return null;
    if (last_colon == 0 || last_colon + 1 >= s.len) return null;
    const col_str = s[(last_colon + 1)..];
    for (c of col_str) {
        if (!isDigit(c)) return null;
    }
    const before_col = s[0..last_colon];
    const prev_colon = std.mem.lastIndexOfScalar(u8, before_col, ':') ?? return null;
    if (prev_colon + 1 >= before_col.len) return null;
    const line_str = before_col[(prev_colon + 1)..];
    for (c of line_str) {
        if (!isDigit(c)) return null;
    }
    const line_num = std.fmt.parseInt(i64, line_str, 10) catch return null;
    const col_num = std.fmt.parseInt(i64, col_str, 10) catch return null;
    return .{
        .prefix = before_col[0..prev_colon],
        .line = line_num,
        .col = col_num,
    };
}

/// Shortens `node_modules` segments into `[pkg]` brackets and collects package names.
pub fn rectifyPath(
    alloc: std.mem.Allocator,
    raw_path: []const u8,
    current_pkg_name: ([]const u8)?,
): anyerror!RectifiedPath {
    const needle = "/node_modules/";
    const first_pos = std.mem.indexOf(u8, raw_path, needle);
    if (first_pos == null) {
        return RectifiedPath {
            path: try alloc.dupe(u8, raw_path),
            packages: try alloc.alloc([]const u8, 0),
        };
    }

    let parts: std.ArrayListUnmanaged([]const u8) = .empty;
    defer parts.deinit(alloc);
    let pkgs: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer pkgs.deinit(alloc);

    const before = raw_path[0..first_pos.?];
    if (cur := current_pkg_name) {
        const bracketed = try std.fmt.allocPrint(alloc, "[{s}]", .{cur});
        try parts.append(alloc, bracketed);
        try pkgs.append(alloc, bracketed);
    } else {
        const seg = pathBasename(before);
        const bracketed = try std.fmt.allocPrint(alloc, "[{s}]", .{seg});
        try parts.append(alloc, bracketed);
        try pkgs.append(alloc, try alloc.dupe(u8, seg));
    }

    let rest = raw_path[(first_pos.? + needle.len)..];
    while (next_nm := std.mem.indexOf(u8, rest, needle)) {
        const pkg = rest[0..next_nm];
        const pkg_name = pathBasename(pkg);
        const bracketed = try std.fmt.allocPrint(alloc, "[{s}]", .{pkg_name});
        try parts.append(alloc, bracketed);
        try pkgs.append(alloc, try alloc.dupe(u8, pkg_name));
        rest = rest[(next_nm + needle.len)..];
    }

    if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
        const pkg_name = rest[0..slash];
        const bracketed = try std.fmt.allocPrint(alloc, "[{s}]", .{pkg_name});
        try parts.append(alloc, bracketed);
        try pkgs.append(alloc, try alloc.dupe(u8, pkg_name));
        rest = rest[(slash + 1)..];
    }
    try parts.append(alloc, rest);

    let joined: std.ArrayListUnmanaged(u8) = .empty;
    errdefer joined.deinit(alloc);
    for (idx of 0..parts.items.len) {
        if (idx > 0) try joined.append(alloc, '/');
        try joined.appendSlice(alloc, parts.items[idx]);
    }
    return RectifiedPath {
        path: try joined.toOwnedSlice(alloc),
        packages: try pkgs.toOwnedSlice(alloc),
    };
}

/// Structured representation of an error and its parsed stack frames.
pub struct ParsedError {
    arena: std.heap.ArenaAllocator,
    kind: []const u8 = "Error",
    message: []const u8 = "",
    wrapper: []const u8 = "",
    stack: ([]const u8)? = null,
    err_type: ([]const u8)? = null,
    trace: std.ArrayListUnmanaged(TraceItem) = .empty,

    pub static fn init(backing: std.mem.Allocator, input: ErrorInput): anyerror!ParsedError {
        let pe = ParsedError {
            arena: std.heap.ArenaAllocator.init(backing),
            stack: input.stack,
            err_type: input.err_type,
        };
        errdefer pe.arena.deinit();
        const alloc = pe.arena.allocator();

        if (w := input.wrapper) {
            pe.wrapper = try alloc.dupe(u8, w);
        }
        if (k := input.kind) {
            pe.kind = try alloc.dupe(u8, k);
        } else if (st := input.stack) {
            if (detected := detectKindFromStack(st)) {
                pe.kind = try alloc.dupe(u8, detected);
            }
        }
        if (m := input.message) {
            pe.message = try alloc.dupe(u8, m);
        }
        if (st := input.stack) {
            try pe.parseStack(st);
        }
        return pe;
    }

    pub static fn initFromStack(backing: std.mem.Allocator, stack: []const u8): anyerror!ParsedError {
        return ParsedError.init(backing, ErrorInput { stack: stack });
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    fn parseStack(*_, stack_text: []const u8): anyerror!void {
        const alloc = _.arena.allocator();
        let msg_lines: std.ArrayListUnmanaged([]const u8) = .empty;
        let reached_trace = false;
        let lines_it = std.mem.splitScalar(u8, stack_text, '\n');

        while (raw_line := lines_it.next()) {
            const trimmed = trimWs(raw_line);
            if (trimmed.len == 0) continue;
            if (reached_trace) {
                if (item := try parseTraceLine(alloc, trimmed)) {
                    try _.trace.append(alloc, item);
                }
            } else {
                if (std.mem.startsWith(u8, trimmed, "at ")) {
                    reached_trace = true;
                    if (item := try parseTraceLine(alloc, trimmed)) {
                        try _.trace.append(alloc, item);
                    }
                } else {
                    if (_.message.len == 0 || std.mem.indexOf(u8, _.message, trimmed) == null) {
                        try msg_lines.append(alloc, trimmed);
                    }
                }
            }
        }

        if (msg_lines.items.len > 0) {
            let buf: std.ArrayListUnmanaged(u8) = .empty;
            for (idx of 0..msg_lines.items.len) {
                if (idx > 0) try buf.append(alloc, '\n');
                try buf.appendSlice(alloc, msg_lines.items[idx]);
            }
            let extracted: []const u8 = buf.items;
            if (std.mem.startsWith(u8, extracted, _.kind)) {
                extracted = extracted[_.kind.len..];
                if (std.mem.startsWith(u8, extracted, ":")) {
                    extracted = trimWs(extracted[1..]);
                }
            }
            if (extracted.len > 0) {
                if (_.message.len > 0) {
                    _.message = try std.fmt.allocPrint(alloc, "{s}\n{s}", .{ _.message, extracted });
                } else {
                    _.message = try alloc.dupe(u8, extracted);
                }
            }
        }
    }
}

fn detectKindFromStack(stack_text: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < stack_text.len && isIdentChar(stack_text[i])) {
        i += 1;
    }
    if (i > 0 && i + 1 < stack_text.len && stack_text[i] == ':' && stack_text[i + 1] == ' ') {
        return stack_text[0..i];
    }
    return null;
}

fn parseTraceLine(alloc: std.mem.Allocator, trimmed: []const u8): anyerror!TraceItem? {
    if (trimmed.len == 0) return null;
    if (!std.mem.startsWith(u8, trimmed, "at ")) {
        return TraceItem {
            is_custom: true,
            custom_text: try alloc.dupe(u8, trimmed),
            original: try alloc.dupe(u8, trimmed),
        };
    }

    const body = trimmed[3..];
    if (std.mem.eql(u8, body, "Error (<anonymous>)") ||
        std.mem.eql(u8, body, "Error (<anonymous>:null:null)"))
    {
        return null;
    }

    let item = TraceItem {
        original: try alloc.dupe(u8, body),
    };

    let raw_addr: []const u8 = body;
    if (body.len > 2 && body[body.len - 1] == ')') {
        if (open_paren := std.mem.lastIndexOfScalar(u8, body, '(')) {
            raw_addr = trimWs(body[(open_paren + 1)..(body.len - 1)]);
            const what_slice = trimWs(body[0..open_paren]);
            if (what_slice.len > 0) {
                item.what = try alloc.dupe(u8, what_slice);
            }
        }
    }

    const fixed_addr = try fixPath(alloc, raw_addr);
    item.addr = fixed_addr;
    let remaining: []const u8 = fixed_addr;

    if (js_marker := std.mem.indexOf(u8, remaining, ", <js>:")) {
        const js_part = remaining[(js_marker + 6)..];
        if (lc := parseTrailingLineCol(js_part)) {
            item.js_line = lc.line;
            item.js_col = lc.col;
            remaining = remaining[0..js_marker];
        }
    }

    if (lc := parseTrailingLineCol(remaining)) {
        item.line = lc.line;
        item.col = lc.col;
        const p = try fixPath(alloc, lc.prefix);
        item.path = p;
        item.file = try alloc.dupe(u8, pathBasename(p));
        const d = pathDirname(p);
        item.dir = if (std.mem.eql(u8, d, ".")) "" else try alloc.dupe(u8, d);
        if (item.js_line == null) {
            item.js_line = lc.line;
            item.js_col = lc.col;
        }
        const rect = try rectifyPath(alloc, p, null);
        item.shortened_path = rect.path;
        item.packages = rect.packages;
        if (rect.packages.len > 0) {
            item.package_name = rect.packages[rect.packages.len - 1];
        }
        const suffix = if (fixed_addr.len >= p.len) fixed_addr[p.len..] else "";
        item.shortened_addr = try std.fmt.allocPrint(alloc, "{s}{s}", .{ rect.path, suffix });
    } else {
        item.shortened_addr = fixed_addr;
    }

    return item;
}
