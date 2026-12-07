// Source: npm/generate-function@2.3.1 (https://github.com/mafintosh/generate-function, MIT) | Upstream LOC: 181 -> CP LOC: 483 (267%)
const std = @import("std");

/// JavaScript reserved keywords (from https://mathiasbynens.be/notes/reserved-keywords).
/// Matches upstream `RESERVED` list in `generate-function@2.3.1`.
pub const RESERVED: [50]string = [
    "do",
    "if",
    "in",
    "for",
    "let",
    "new",
    "try",
    "var",
    "case",
    "else",
    "enum",
    "eval",
    "null",
    "this",
    "true",
    "void",
    "with",
    "await",
    "break",
    "catch",
    "class",
    "const",
    "false",
    "super",
    "throw",
    "while",
    "yield",
    "delete",
    "export",
    "import",
    "public",
    "return",
    "static",
    "switch",
    "typeof",
    "default",
    "extends",
    "finally",
    "package",
    "private",
    "continue",
    "debugger",
    "function",
    "arguments",
    "interface",
    "protected",
    "implements",
    "instanceof",
    "NaN",
    "undefined",
];

/// Returns `true` if `name` is in the JavaScript `RESERVED` keyword list.
pub fn isReserved(name: string): bool {
    let i: usize = 0;
    while (i < RESERVED.len) {
        if (std.mem.eql(u8, RESERVED[i], name)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Returns `true` if `name` is a valid JavaScript dot-accessible identifier property
/// (ported from `is-property` dependency: `/^[a-zA-Z_$][a-zA-Z0-9_$]*$/`).
pub fn isProperty(name: string): bool {
    if (name.len == 0) {
        return false;
    }
    const first = name[0];
    if (!isIdentStart(first)) {
        return false;
    }
    let i: usize = 1;
    while (i < name.len) {
        if (!isIdentPart(name[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns `true` if `name` is a valid non-reserved JavaScript variable name.
pub fn isVariable(name: string): bool {
    return isProperty(name) && !isReserved(name);
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
}

fn isIdentPart(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

fn isIndentStart(c: u8): bool {
    return c == '{' || c == '[';
}

fn isIndentEnd(c: u8): bool {
    return c == '}' || c == ']';
}

/// Format argument value for `GenFun.lineFmt` (mirrors `formats.s`, `formats.d`, `formats.o`).
pub union FormatArg {
    Str: string,
    Int: i64,
    Float: f64,
    Bool: bool,
    Json: string,
}

/// Formats a string value (`formats.s`).
pub fn formatS(alloc: std.mem.Allocator, s: string): ![]u8 {
    return try alloc.dupe(u8, s);
}

/// Formats an integer value (`formats.d`).
pub fn formatD(alloc: std.mem.Allocator, d: i64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{d}", .{d});
}

/// Formats a string as a JSON-quoted string literal (`formats.o` / `JSON.stringify`).
pub fn formatJsonString(alloc: std.mem.Allocator, s: string): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, '"');
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            try out.appendSlice(alloc, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (c == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else if (c == '\r') {
            try out.appendSlice(alloc, "\\r");
        } else if (c == '\t') {
            try out.appendSlice(alloc, "\\t");
        } else if (c < 0x20) {
            const hex = "0123456789abcdef";
            try out.appendSlice(alloc, "\\u00");
            try out.append(alloc, hex[@as(usize, @intCast(c >> 4))]);
            try out.append(alloc, hex[@as(usize, @intCast(c & 0x0f))]);
        } else {
            try out.append(alloc, c);
        }
        i += 1;
    }
    try out.append(alloc, '"');
    return try out.toOwnedSlice(alloc);
}

/// Formats a `util.format`-style template string (`%s`, `%d`, `%o`, `%j`, `%%`) with `args`.
pub fn utilFormat(alloc: std.mem.Allocator, fmt: string, args: []const FormatArg): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let arg_idx: usize = 0;
    let i: usize = 0;
    while (i < fmt.len) {
        if (fmt[i] == '%' && i + 1 < fmt.len) {
            const spec = fmt[i + 1];
            if (spec == '%') {
                try out.append(alloc, '%');
                i += 2;
                continue;
            }
            if (arg_idx < args.len && (spec == 's' || spec == 'd' || spec == 'o' || spec == 'j')) {
                try appendFormatArg(alloc, &out, args[arg_idx], spec);
                arg_idx += 1;
                i += 2;
                continue;
            }
        }
        try out.append(alloc, fmt[i]);
        i += 1;
    }

    // Append any remaining unused arguments separated by spaces (matching Node util.format)
    while (arg_idx < args.len) {
        try out.append(alloc, ' ');
        try appendFormatArg(alloc, &out, args[arg_idx], 's');
        arg_idx += 1;
    }

    return try out.toOwnedSlice(alloc);
}

fn appendFormatArg(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), arg: FormatArg, spec: u8): !void {
    switch (arg) {
        .Str => |s| {
            if (spec == 'o' || spec == 'j') {
                const q = try formatJsonString(alloc, s);
                defer alloc.free(q);
                try out.appendSlice(alloc, q);
            } else {
                try out.appendSlice(alloc, s);
            }
        },
        .Int => |v| {
            const tmp = try std.fmt.allocPrint(alloc, "{d}", .{v});
            defer alloc.free(tmp);
            try out.appendSlice(alloc, tmp);
        },
        .Float => |v| {
            const tmp = try std.fmt.allocPrint(alloc, "{d}", .{v});
            defer alloc.free(tmp);
            try out.appendSlice(alloc, tmp);
        },
        .Bool => |b| {
            try out.appendSlice(alloc, if (b) "true" else "false");
        },
        .Json => |raw_json| {
            try out.appendSlice(alloc, raw_json);
        },
    }
}

/// Entry tracking variable usage count for `GenFun.sym`.
pub struct VarCounter {
    pub name: []u8,
    pub count: usize,
}

/// Entry in `GenFun.scope` representing a closed-over variable name and its JS expression value.
pub struct ScopeEntry {
    pub key: []u8,
    pub value: []u8,
}

/// JavaScript function code generator with automatic 2-space block indentation,
/// unique variable symbol generation, property access formatting, and scope bindings.
/// Ported 1:1 from `mafintosh/generate-function@2.3.1`.
pub struct GenFun {
    pub alloc: std.mem.Allocator,
    pub lines: std.ArrayListUnmanaged([]u8),
    pub indent: i32,
    pub vars: std.ArrayListUnmanaged(VarCounter),
    pub scope: std.ArrayListUnmanaged(ScopeEntry),

    /// Creates a new empty `GenFun` builder.
    pub static fn init(alloc: std.mem.Allocator): GenFun {
        return GenFun {
            alloc: alloc,
            lines: std.ArrayListUnmanaged([]u8).empty,
            indent: 0,
            vars: std.ArrayListUnmanaged(VarCounter).empty,
            scope: std.ArrayListUnmanaged(ScopeEntry).empty,
        };
    }

    /// Creates a new `GenFun` builder initialized with `first_line`.
    pub static fn initWithLine(alloc: std.mem.Allocator, first_line: string): !GenFun {
        let g = GenFun.init(alloc);
        errdefer g.deinit();
        try g.line(first_line);
        return g;
    }

    /// Releases all allocated lines, symbol counters, and scope entries.
    pub fn deinit(*_) {
        for (ln of _.lines.items) {
            _.alloc.free(ln);
        }
        _.lines.deinit(_.alloc);
        for (vc of _.vars.items) {
            _.alloc.free(vc.name);
        }
        _.vars.deinit(_.alloc);
        for (se of _.scope.items) {
            _.alloc.free(se.key);
            _.alloc.free(se.value);
        }
        _.scope.deinit(_.alloc);
    }

    fn pushRaw(*_, str: string): !void {
        const spaces_count: usize = if (_.indent > 0) @as(usize, @intCast(_.indent)) * 2 else 0;
        let buf = try _.alloc.alloc(u8, spaces_count + str.len);
        let i: usize = 0;
        while (i < spaces_count) {
            buf[i] = ' ';
            i += 1;
        }
        @memcpy(buf[spaces_count..], str);
        try _.lines.append(_.alloc, buf);
    }

    /// Pushes a single line and adjusts `indent` based on leading `}`/`]` and trailing `{`/`[`.
    pub fn pushLine(*_, ln: string): !void {
        const trimmed = std.mem.trim(u8, ln, " \t\r");
        const first_is_end = trimmed.len > 0 && isIndentEnd(trimmed[0]);
        const last_is_start = ln.len > 0 && isIndentStart(ln[ln.len - 1]);

        if (first_is_end && last_is_start) {
            _.indent -= 1;
            try _.pushRaw(ln);
            _.indent += 1;
            return;
        }
        if (last_is_start) {
            try _.pushRaw(ln);
            _.indent += 1;
            return;
        }
        if (first_is_end) {
            _.indent -= 1;
            try _.pushRaw(ln);
            return;
        }
        try _.pushRaw(ln);
    }

    /// Appends one or more lines (splitting on `'\n'` and trimming each sub-line when multiline).
    pub fn line(*_, src: string): !void {
        if (src.len == 0) {
            return;
        }
        if (std.mem.indexOfScalar(u8, src, '\n') != null) {
            const trimmed_all = std.mem.trim(u8, src, " \t\r\n");
            let it = std.mem.splitScalar(u8, trimmed_all, '\n');
            while (part := it.next()) {
                const sub = std.mem.trim(u8, part, " \t\r");
                try _.pushLine(sub);
            }
        } else {
            try _.pushLine(src);
        }
    }

    /// Formats `fmt` with `args` (like `util.format`) and appends the resulting line.
    pub fn lineFmt(*_, fmt: string, args: []const FormatArg): !void {
        if (fmt.len == 0) {
            return;
        }
        const formatted = try utilFormat(_.alloc, fmt, args);
        defer _.alloc.free(formatted);
        try _.pushLine(formatted);
    }

    /// Generates a unique variable name based on `name` (falling back to `"tmp"` if
    /// empty, invalid identifier, or reserved JS keyword).
    /// First call returns `"a"`, subsequent calls return `"a1"`, `"a2"`, etc.
    pub fn sym(*_, name: string?): ![]u8 {
        let base: string = "tmp";
        if (n := name) {
            if (n.len > 0 && isVariable(n)) {
                base = n;
            }
        }

        let i: usize = 0;
        while (i < _.vars.items.len) {
            if (std.mem.eql(u8, _.vars.items[i].name, base)) {
                const idx = _.vars.items[i].count;
                _.vars.items[i].count += 1;
                if (idx == 0) {
                    return try _.alloc.dupe(u8, base);
                }
                return try std.fmt.allocPrint(_.alloc, "{s}{d}", .{ base, idx });
            }
            i += 1;
        }

        const owned_name = try _.alloc.dupe(u8, base);
        try _.vars.append(_.alloc, VarCounter {
            name: owned_name,
            count: 1,
        });
        return try _.alloc.dupe(u8, base);
    }

    /// Formats a property access on `obj` (`obj.name` if valid identifier, else `obj["name"]`).
    /// Pass `obj = ""` for standalone property formatting (`name` or `"name"`).
    pub fn property(*_, obj: string, name: string): ![]u8 {
        if (isProperty(name)) {
            if (obj.len > 0) {
                return try std.fmt.allocPrint(_.alloc, "{s}.{s}", .{ obj, name });
            }
            return try _.alloc.dupe(u8, name);
        }
        const quoted = try formatJsonString(_.alloc, name);
        defer _.alloc.free(quoted);
        if (obj.len > 0) {
            return try std.fmt.allocPrint(_.alloc, "{s}[{s}]", .{ obj, quoted });
        }
        return try _.alloc.dupe(u8, quoted);
    }

    /// Single-argument overload of `property(name)` (equivalent to `property("", name)`).
    pub fn propertyOnly(*_, name: string): ![]u8 {
        return try _.property("", name);
    }

    /// Registers a closed-over variable in `gen.scope`.
    pub fn setScope(*_, key: string, value: string): !void {
        let i: usize = 0;
        while (i < _.scope.items.len) {
            if (std.mem.eql(u8, _.scope.items[i].key, key)) {
                _.alloc.free(_.scope.items[i].value);
                _.scope.items[i].value = try _.alloc.dupe(u8, value);
                return;
            }
            i += 1;
        }
        const k = try _.alloc.dupe(u8, key);
        errdefer _.alloc.free(k);
        const v = try _.alloc.dupe(u8, value);
        try _.scope.append(_.alloc, ScopeEntry { key: k, value: v });
    }

    /// Returns the generated function source code joined by `"\n"`.
    pub fn toString(*_): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.alloc);
        let i: usize = 0;
        while (i < _.lines.items.len) {
            if (i > 0) {
                try out.append(_.alloc, '\n');
            }
            try out.appendSlice(_.alloc, _.lines.items[i]);
            i += 1;
        }
        return try out.toOwnedSlice(_.alloc);
    }

    /// Produces the `return (<toString()>)` wrapper source used by `toFunction(scope)`
    /// along with merged scope parameter names.
    pub fn toFunctionSource(*_, extra_keys: []const string): ![]u8 {
        const body = try _.toString();
        defer _.alloc.free(body);

        let params = std.ArrayListUnmanaged(u8).empty;
        defer params.deinit(_.alloc);

        let first = true;
        for (k of extra_keys) {
            if (!first) {
                try params.appendSlice(_.alloc, ", ");
            }
            try params.appendSlice(_.alloc, k);
            first = false;
        }
        for (se of _.scope.items) {
            let exists = false;
            for (k of extra_keys) {
                if (std.mem.eql(u8, k, se.key)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                if (!first) {
                    try params.appendSlice(_.alloc, ", ");
                }
                try params.appendSlice(_.alloc, se.key);
                first = false;
            }
        }

        return try std.fmt.allocPrint(_.alloc, "(function({s}) {{ return ({s}); }})", .{ params.items, body });
    }
}

/// Factory function matching `genfun()` in `generate-function@2.3.1`.
pub fn genfun(alloc: std.mem.Allocator): GenFun {
    return GenFun.init(alloc);
}

/// Factory function matching `genfun(firstLine)` in `generate-function@2.3.1`.
pub fn genfunWithLine(alloc: std.mem.Allocator, first_line: string): !GenFun {
    return try GenFun.initWithLine(alloc, first_line);
}
