// Safe expression lexer, recursive-descent parser, and sandboxed AST evaluator for jsonpath-plus.
// Mirrors upstream `src/Safe-Script.js` with full operator precedence and prototype-pollution guards.
const std = @import("std");

pub const SafeScriptError = error {
    BlockedProperty,
    SyntaxError,
    UnexpectedToken,
    UnterminatedString,
    InvalidExpression,
    DivisionByZero,
    OutOfMemory,
};

pub const BLOCKED_PROTO_PROPERTIES: [6][]const u8 = [
    "constructor",
    "__proto__",
    "__defineGetter__",
    "__defineSetter__",
    "__lookupGetter__",
    "__lookupSetter__",
];

pub fn isBlockedProperty(prop: []const u8): bool {
    for (p of BLOCKED_PROTO_PROPERTIES) {
        if (std.mem.eql(u8, p, prop)) return true;
    }
    return false;
}

/// Runtime value inside SafeScript expression evaluation.
pub const EvalVal = union(enum) {
    undefined_val,
    null_val,
    bool_val: bool,
    num_val: f64,
    str_val: []const u8,
    json_ref: *const std.json.Value,

    pub static fn fromJson(jv: *const std.json.Value): EvalVal {
        return switch (jv.*) {
            .null => .null_val,
            .bool => |b| .{ .bool_val = b },
            .integer => |n| .{ .num_val = @floatFromInt(n) },
            .float => |f| .{ .num_val = f },
            .number_string => |s| .{ .num_val = std.fmt.parseFloat(f64, s) catch std.math.nan(f64) },
            .string => |s| .{ .str_val = s },
            .array, .object => .{ .json_ref = jv },
        };
    }

    pub fn isTruthy(): bool {
        return switch (_) {
            .undefined_val, .null_val => false,
            .bool_val => |b| b,
            .num_val => |f| f != 0.0 and !std.math.isNan(f),
            .str_val => |s| s.len > 0,
            .json_ref => true,
        };
    }

    pub fn toNumber(): f64 {
        return switch (_) {
            .undefined_val => std.math.nan(f64),
            .null_val => 0.0,
            .bool_val => |b| if (b) 1.0 else 0.0,
            .num_val => |f| f,
            .str_val => |s| blk: {
                const tr = std.mem.trim(u8, s, " \t\r\n");
                if (tr.len == 0) break :blk 0.0;
                break :blk std.fmt.parseFloat(f64, tr) catch std.math.nan(f64);
            },
            .json_ref => std.math.nan(f64),
        };
    }

    pub fn toStringAlloc(arena: std.mem.Allocator): ![]const u8 {
        return switch (_) {
            .undefined_val => "undefined",
            .null_val => "null",
            .bool_val => |b| if (b) "true" else "false",
            .num_val => |f| blk: {
                if (std.math.isNan(f)) break :blk "NaN";
                if (std.math.isInf(f)) break :blk if (f > 0.0) "Infinity" else "-Infinity";
                if (f == @trunc(f) and @abs(f) < 9.0e15) {
                    const iv: i64 = @intFromFloat(f);
                    break :blk try std.fmt.allocPrint(arena, "{d}", .{ iv });
                }
                break :blk try std.fmt.allocPrint(arena, "{d}", .{ f });
            },
            .str_val => |s| s,
            .json_ref => "[object Object]",
        };
    }

    pub fn typeOf(): []const u8 {
        return switch (_) {
            .undefined_val => "undefined",
            .null_val => "object",
            .bool_val => "boolean",
            .num_val => "number",
            .str_val => "string",
            .json_ref => "object",
        };
    }

    pub fn strictEquals(other: EvalVal): bool {
        return switch (_) {
            .undefined_val => other == .undefined_val,
            .null_val => other == .null_val,
            .bool_val => |a| other == .bool_val and a == other.bool_val,
            .num_val => |a| other == .num_val and !std.math.isNan(a) and a == other.num_val,
            .str_val => |a| other == .str_val and std.mem.eql(u8, a, other.str_val),
            .json_ref => |a| other == .json_ref and a == other.json_ref,
        };
    }

    pub fn looseEquals(other: EvalVal): bool {
        if (std.meta.activeTag(_) == std.meta.activeTag(other)) {
            return _.strictEquals(other);
        }
        if ((_ == .null_val and other == .undefined_val) or (_ == .undefined_val and other == .null_val)) {
            return true;
        }
        if (_ == .num_val or other == .num_val or _ == .bool_val or other == .bool_val) {
            const a = _.toNumber();
            const b = other.toNumber();
            return !std.math.isNan(a) and !std.math.isNan(b) and a == b;
        }
        return false;
    }
};

/// Evaluation context passed into SafeScript for a single JSONPath node.
pub struct EvalContext {
    pub current: *const std.json.Value,
    pub root: *const std.json.Value,
    pub parent: (*const std.json.Value)? = null,
    pub parent_property: ([]const u8)? = null,
    pub path_str: []const u8 = "$",
    pub sandbox: (*const std.StringHashMapUnmanaged(std.json.Value))? = null,
}

const TokenKind = enum {
    eof,
    number,
    string,
    ident,
    at,
    dollar,
    dot,
    lparen,
    rparen,
    lbracket,
    rbracket,
    comma,
    question,
    colon,
    plus,
    minus,
    star,
    slash,
    percent,
    star_star,
    eq_eq,
    eq_eq_eq,
    bang_eq,
    bang_eq_eq,
    lt,
    le,
    gt,
    ge,
    amp_amp,
    pipe_pipe,
    q_q,
    amp,
    pipe,
    caret,
    tilde,
    bang,
    shl,
    shr,
    ushr,
};

const Token = struct {
    kind: TokenKind,
    text: []const u8,
};

const Lexer = struct {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len and std.ascii.isWhitespace(_.src[_.pos])) _.pos += 1;
    }

    fn next(*_): !Token {
        _.skipWs();
        if (_.pos >= _.src.len) return Token { kind: .eof, text: "" };
        const start = _.pos;
        const c = _.src[_.pos];

        if (c == '\'' or c == '"') {
            const q = c;
            _.pos += 1;
            while (_.pos < _.src.len and _.src[_.pos] != q) {
                if (_.src[_.pos] == '\\' and _.pos + 1 < _.src.len) _.pos += 2 else _.pos += 1;
            }
            if (_.pos >= _.src.len) return SafeScriptError.UnterminatedString;
            _.pos += 1;
            return Token { kind: .string, text: _.src[start.._.pos] };
        }

        if (std.ascii.isDigit(c) or (c == '.' and _.pos + 1 < _.src.len and std.ascii.isDigit(_.src[_.pos + 1]))) {
            if (c == '0' and _.pos + 1 < _.src.len and (_.src[_.pos + 1] == 'x' or _.src[_.pos + 1] == 'X')) {
                _.pos += 2;
                while (_.pos < _.src.len and std.ascii.isHex(_.src[_.pos])) _.pos += 1;
                return Token { kind: .number, text: _.src[start.._.pos] };
            }
            while (_.pos < _.src.len and std.ascii.isDigit(_.src[_.pos])) _.pos += 1;
            if (_.pos < _.src.len and _.src[_.pos] == '.') {
                _.pos += 1;
                while (_.pos < _.src.len and std.ascii.isDigit(_.src[_.pos])) _.pos += 1;
            }
            if (_.pos < _.src.len and (_.src[_.pos] == 'e' or _.src[_.pos] == 'E')) {
                _.pos += 1;
                if (_.pos < _.src.len and (_.src[_.pos] == '+' or _.src[_.pos] == '-')) _.pos += 1;
                while (_.pos < _.src.len and std.ascii.isDigit(_.src[_.pos])) _.pos += 1;
            }
            return Token { kind: .number, text: _.src[start.._.pos] };
        }

        if (std.ascii.isAlphabetic(c) or c == '_') {
            while (_.pos < _.src.len and (std.ascii.isAlphanumeric(_.src[_.pos]) or _.src[_.pos] == '_' or _.src[_.pos] == '$')) {
                _.pos += 1;
            }
            return Token { kind: .ident, text: _.src[start.._.pos] };
        }

        // Multi-char operators
        const rem = _.src.len - _.pos;
        if (rem >= 3) {
            const s3 = _.src[_.pos..(_.pos + 3)];
            if (std.mem.eql(u8, s3, "===")) { _.pos += 3; return Token { kind: .eq_eq_eq, text: s3 }; }
            if (std.mem.eql(u8, s3, "!==")) { _.pos += 3; return Token { kind: .bang_eq_eq, text: s3 }; }
            if (std.mem.eql(u8, s3, ">>>")) { _.pos += 3; return Token { kind: .ushr, text: s3 }; }
        }
        if (rem >= 2) {
            const s2 = _.src[_.pos..(_.pos + 2)];
            if (std.mem.eql(u8, s2, "==")) { _.pos += 2; return Token { kind: .eq_eq, text: s2 }; }
            if (std.mem.eql(u8, s2, "!=")) { _.pos += 2; return Token { kind: .bang_eq, text: s2 }; }
            if (std.mem.eql(u8, s2, "<=")) { _.pos += 2; return Token { kind: .le, text: s2 }; }
            if (std.mem.eql(u8, s2, ">=")) { _.pos += 2; return Token { kind: .ge, text: s2 }; }
            if (std.mem.eql(u8, s2, "&&")) { _.pos += 2; return Token { kind: .amp_amp, text: s2 }; }
            if (std.mem.eql(u8, s2, "||")) { _.pos += 2; return Token { kind: .pipe_pipe, text: s2 }; }
            if (std.mem.eql(u8, s2, "??")) { _.pos += 2; return Token { kind: .q_q, text: s2 }; }
            if (std.mem.eql(u8, s2, "**")) { _.pos += 2; return Token { kind: .star_star, text: s2 }; }
            if (std.mem.eql(u8, s2, "<<")) { _.pos += 2; return Token { kind: .shl, text: s2 }; }
            if (std.mem.eql(u8, s2, ">>")) { _.pos += 2; return Token { kind: .shr, text: s2 }; }
        }

        _.pos += 1;
        const s1 = _.src[start.._.pos];
        const k: TokenKind = switch (c) {
            '@' => .at,
            '$' => .dollar,
            '.' => .dot,
            '(' => .lparen,
            ')' => .rparen,
            '[' => .lbracket,
            ']' => .rbracket,
            ',' => .comma,
            '?' => .question,
            ':' => .colon,
            '+' => .plus,
            '-' => .minus,
            '*' => .star,
            '/' => .slash,
            '%' => .percent,
            '<' => .lt,
            '>' => .gt,
            '&' => .amp,
            '|' => .pipe,
            '^' => .caret,
            '~' => .tilde,
            '!' => .bang,
            else => return SafeScriptError.UnexpectedToken,
        };
        return Token { kind: k, text: s1 };
    }
};

fn unquoteString(arena: std.mem.Allocator, raw: []const u8): ![]const u8 {
    if (raw.len < 2) return "";
    const inner = raw[1..(raw.len - 1)];
    if (std.mem.indexOfScalar(u8, inner, '\\') == null) return inner;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    let i: usize = 0;
    while (i < inner.len) {
        if (inner[i] == '\\' and i + 1 < inner.len) {
            const nxt = inner[i + 1];
            const ch: u8 = switch (nxt) {
                'n' => '\n',
                'r' => '\r',
                't' => '\t',
                '\\' => '\\',
                '\'' => '\'',
                '"' => '"',
                else => nxt,
            };
            try out.append(arena, ch);
            i += 2;
        } else {
            try out.append(arena, inner[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(arena);
}

/// Safe property access on an `EvalVal` (blocks prototype properties).
pub fn getSafeProperty(obj: EvalVal, prop: []const u8): !EvalVal {
    if (isBlockedProperty(prop)) return SafeScriptError.BlockedProperty;
    switch (obj) {
        .str_val => |s| {
            if (std.mem.eql(u8, prop, "length")) return .{ .num_val = @floatFromInt(s.len) };
            return .undefined_val;
        },
        .json_ref => |jv| {
            switch (jv.*) {
                .object => |map| {
                    if (v := map.getPtr(prop)) return EvalVal.fromJson(v);
                    return .undefined_val;
                },
                .array => |arr| {
                    if (std.mem.eql(u8, prop, "length")) return .{ .num_val = @floatFromInt(arr.items.len) };
                    if (idx := std.fmt.parseInt(usize, prop, 10) catch null) {
                        if (idx < arr.items.len) return EvalVal.fromJson(&arr.items[idx]);
                    }
                    return .undefined_val;
                },
                else => return .undefined_val,
            }
        },
        else => return .undefined_val,
    }
}

/// Recursive-descent expression evaluator for `SafeScript`.
const Evaluator = struct {
    arena: std.mem.Allocator,
    ctx: EvalContext,
    tokens: []const Token,
    idx: usize = 0,

    fn curTok(): Token {
        return if (_.idx < _.tokens.len) _.tokens[_.idx] else Token { kind: .eof, text: "" };
    }

    fn advance(*_): Token {
        const t = _.curTok();
        if (_.idx < _.tokens.len) _.idx += 1;
        return t;
    }

    fn evalExpr(*_): !EvalVal {
        return try _.evalTernary();
    }

    fn evalTernary(*_): !EvalVal {
        const cond = try _.evalNullish();
        if (_.curTok().kind == .question) {
            * = _.advance();
            const then_v = try _.evalExpr();
            if (_.curTok().kind != .colon) return SafeScriptError.SyntaxError;
            * = _.advance();
            const else_v = try _.evalExpr();
            return if (cond.isTruthy()) then_v else else_v;
        }
        return cond;
    }

    fn evalNullish(*_): !EvalVal {
        let left = try _.evalOr();
        while (_.curTok().kind == .q_q) {
            * = _.advance();
            const right = try _.evalOr();
            if (left == .null_val or left == .undefined_val) left = right;
        }
        return left;
    }

    fn evalOr(*_): !EvalVal {
        let left = try _.evalAnd();
        while (_.curTok().kind == .pipe_pipe) {
            * = _.advance();
            const right = try _.evalAnd();
            if (!left.isTruthy()) left = right;
        }
        return left;
    }

    fn evalAnd(*_): !EvalVal {
        let left = try _.evalBitOr();
        while (_.curTok().kind == .amp_amp) {
            * = _.advance();
            const right = try _.evalBitOr();
            if (left.isTruthy()) left = right;
        }
        return left;
    }

    fn evalBitOr(*_): !EvalVal {
        let left = try _.evalBitXor();
        while (_.curTok().kind == .pipe) {
            * = _.advance();
            const right = try _.evalBitXor();
            const a: i32 = @intFromFloat(left.toNumber());
            const b: i32 = @intFromFloat(right.toNumber());
            left = .{ .num_val = @floatFromInt(a | b) };
        }
        return left;
    }

    fn evalBitXor(*_): !EvalVal {
        let left = try _.evalBitAnd();
        while (_.curTok().kind == .caret) {
            * = _.advance();
            const right = try _.evalBitAnd();
            const a: i32 = @intFromFloat(left.toNumber());
            const b: i32 = @intFromFloat(right.toNumber());
            left = .{ .num_val = @floatFromInt(a ^ b) };
        }
        return left;
    }

    fn evalBitAnd(*_): !EvalVal {
        let left = try _.evalEquality();
        while (_.curTok().kind == .amp) {
            * = _.advance();
            const right = try _.evalEquality();
            const a: i32 = @intFromFloat(left.toNumber());
            const b: i32 = @intFromFloat(right.toNumber());
            left = .{ .num_val = @floatFromInt(a & b) };
        }
        return left;
    }

    fn evalEquality(*_): !EvalVal {
        let left = try _.evalRelational();
        while (true) {
            const k = _.curTok().kind;
            if (k == .eq_eq or k == .bang_eq or k == .eq_eq_eq or k == .bang_eq_eq) {
                * = _.advance();
                const right = try _.evalRelational();
                const res = switch (k) {
                    .eq_eq => left.looseEquals(right),
                    .bang_eq => !left.looseEquals(right),
                    .eq_eq_eq => left.strictEquals(right),
                    .bang_eq_eq => !left.strictEquals(right),
                    else => false,
                };
                left = .{ .bool_val = res };
            } else break;
        }
        return left;
    }

    fn evalRelational(*_): !EvalVal {
        let left = try _.evalShift();
        while (true) {
            const k = _.curTok().kind;
            if (k == .lt or k == .le or k == .gt or k == .ge) {
                * = _.advance();
                const right = try _.evalShift();
                if (left == .str_val and right == .str_val) {
                    const ord = std.mem.order(u8, left.str_val, right.str_val);
                    const b = switch (k) {
                        .lt => ord == .lt,
                        .le => ord != .gt,
                        .gt => ord == .gt,
                        .ge => ord != .lt,
                        else => false,
                    };
                    left = .{ .bool_val = b };
                } else {
                    const a = left.toNumber();
                    const b = right.toNumber();
                    const res = switch (k) {
                        .lt => a < b,
                        .le => a <= b,
                        .gt => a > b,
                        .ge => a >= b,
                        else => false,
                    };
                    left = .{ .bool_val = res };
                }
            } else break;
        }
        return left;
    }

    fn evalShift(*_): !EvalVal {
        let left = try _.evalAdditive();
        while (true) {
            const k = _.curTok().kind;
            if (k == .shl or k == .shr or k == .ushr) {
                * = _.advance();
                const right = try _.evalAdditive();
                const a: i32 = @intFromFloat(left.toNumber());
                const shift: u5 = @intCast(@as(u32, @intFromFloat(@max(0.0, right.toNumber()))) & 31);
                left = switch (k) {
                    .shl => .{ .num_val = @floatFromInt(a << shift) },
                    .shr => .{ .num_val = @floatFromInt(a >> shift) },
                    .ushr => .{ .num_val = @floatFromInt(@as(u32, @bitCast(a)) >> shift) },
                    else => left,
                };
            } else break;
        }
        return left;
    }

    fn evalAdditive(*_): !EvalVal {
        let left = try _.evalMultiplicative();
        while (true) {
            const k = _.curTok().kind;
            if (k == .plus) {
                * = _.advance();
                const right = try _.evalMultiplicative();
                if (left == .str_val or right == .str_val) {
                    const ls = try left.toStringAlloc(_.arena);
                    const rs = try right.toStringAlloc(_.arena);
                    left = .{ .str_val = try std.fmt.allocPrint(_.arena, "{s}{s}", .{ ls, rs }) };
                } else {
                    left = .{ .num_val = left.toNumber() + right.toNumber() };
                }
            } else if (k == .minus) {
                * = _.advance();
                const right = try _.evalMultiplicative();
                left = .{ .num_val = left.toNumber() - right.toNumber() };
            } else break;
        }
        return left;
    }

    fn evalMultiplicative(*_): !EvalVal {
        let left = try _.evalPower();
        while (true) {
            const k = _.curTok().kind;
            if (k == .star) {
                * = _.advance();
                left = .{ .num_val = left.toNumber() * (try _.evalPower()).toNumber() };
            } else if (k == .slash) {
                * = _.advance();
                left = .{ .num_val = left.toNumber() / (try _.evalPower()).toNumber() };
            } else if (k == .percent) {
                * = _.advance();
                left = .{ .num_val = @rem(left.toNumber(), (try _.evalPower()).toNumber()) };
            } else break;
        }
        return left;
    }

    fn evalPower(*_): !EvalVal {
        const base = try _.evalUnary();
        if (_.curTok().kind == .star_star) {
            * = _.advance();
            const exp = try _.evalPower();
            return .{ .num_val = std.math.pow(f64, base.toNumber(), exp.toNumber()) };
        }
        return base;
    }

    fn evalUnary(*_): !EvalVal {
        const t = _.curTok();
        if (t.kind == .bang) { * = _.advance(); return .{ .bool_val = !(try _.evalUnary()).isTruthy() }; }
        if (t.kind == .minus) { * = _.advance(); return .{ .num_val = -(try _.evalUnary()).toNumber() }; }
        if (t.kind == .plus) { * = _.advance(); return .{ .num_val = (try _.evalUnary()).toNumber() }; }
        if (t.kind == .tilde) {
            * = _.advance();
            const v: i32 = @intFromFloat((try _.evalUnary()).toNumber());
            return .{ .num_val = @floatFromInt(~v) };
        }
        if (t.kind == .ident and std.mem.eql(u8, t.text, "typeof")) {
            * = _.advance();
            return .{ .str_val = (try _.evalUnary()).typeOf() };
        }
        if (t.kind == .ident and std.mem.eql(u8, t.text, "void")) {
            * = _.advance();
            * = try _.evalUnary();
            return .undefined_val;
        }
        return try _.evalPostfix();
    }

    fn evalPostfix(*_): !EvalVal {
        let val = try _.evalPrimary();
        while (true) {
            if (_.curTok().kind == .dot) {
                * = _.advance();
                const prop_tok = _.advance();
                if (prop_tok.kind != .ident) return SafeScriptError.SyntaxError;
                if (_.curTok().kind == .lparen) {
                    val = try _.evalMethodCall(val, prop_tok.text);
                } else {
                    val = try getSafeProperty(val, prop_tok.text);
                }
            } else if (_.curTok().kind == .lbracket) {
                * = _.advance();
                const key_val = try _.evalExpr();
                if (_.curTok().kind != .rbracket) return SafeScriptError.SyntaxError;
                * = _.advance();
                const key_str = try key_val.toStringAlloc(_.arena);
                val = try getSafeProperty(val, key_str);
            } else break;
        }
        return val;
    }

    fn evalMethodCall(*_, recv: EvalVal, method: []const u8): !EvalVal {
        if (isBlockedProperty(method)) return SafeScriptError.BlockedProperty;
        * = _.advance(); // consume '('
        let args: std.ArrayListUnmanaged(EvalVal) = .empty;
        if (_.curTok().kind != .rparen) {
            while (true) {
                try args.append(_.arena, try _.evalExpr());
                if (_.curTok().kind == .comma) { * = _.advance(); } else break;
            }
        }
        if (_.curTok().kind != .rparen) return SafeScriptError.SyntaxError;
        * = _.advance();

        if (recv == .str_val) {
            const s = recv.str_val;
            if (std.mem.eql(u8, method, "includes") and args.items.len >= 1) {
                const needle = try args.items[0].toStringAlloc(_.arena);
                return .{ .bool_val = std.mem.indexOf(u8, s, needle) != null };
            }
            if (std.mem.eql(u8, method, "startsWith") and args.items.len >= 1) {
                const needle = try args.items[0].toStringAlloc(_.arena);
                return .{ .bool_val = std.mem.startsWith(u8, s, needle) };
            }
            if (std.mem.eql(u8, method, "endsWith") and args.items.len >= 1) {
                const needle = try args.items[0].toStringAlloc(_.arena);
                return .{ .bool_val = std.mem.endsWith(u8, s, needle) };
            }
            if (std.mem.eql(u8, method, "indexOf") and args.items.len >= 1) {
                const needle = try args.items[0].toStringAlloc(_.arena);
                if (pos := std.mem.indexOf(u8, s, needle)) return .{ .num_val = @floatFromInt(pos) };
                return .{ .num_val = -1.0 };
            }
            if (std.mem.eql(u8, method, "toLowerCase")) return .{ .str_val = try std.ascii.allocLowerString(_.arena, s) };
            if (std.mem.eql(u8, method, "toUpperCase")) return .{ .str_val = try std.ascii.allocUpperString(_.arena, s) };
            if (std.mem.eql(u8, method, "trim")) return .{ .str_val = std.mem.trim(u8, s, " \t\r\n") };
            if (std.mem.eql(u8, method, "charAt") and args.items.len >= 1) {
                const idx_i: i64 = @intFromFloat(args.items[0].toNumber());
                if (idx_i >= 0 and @as(usize, @intCast(idx_i)) < s.len) {
                    const u: usize = @intCast(idx_i);
                    return .{ .str_val = s[u..(u + 1)] };
                }
                return .{ .str_val = "" };
            }
            if (std.mem.eql(u8, method, "charCodeAt") and args.items.len >= 1) {
                const idx_i: i64 = @intFromFloat(args.items[0].toNumber());
                if (idx_i >= 0 and @as(usize, @intCast(idx_i)) < s.len) {
                    return .{ .num_val = @floatFromInt(s[@as(usize, @intCast(idx_i))]) };
                }
                return .{ .num_val = std.math.nan(f64) };
            }
            if (std.mem.eql(u8, method, "slice") and args.items.len >= 1) {
                const len_i: i64 = @intCast(s.len);
                let start_i: i64 = @intFromFloat(args.items[0].toNumber());
                let end_i: i64 = if (args.items.len >= 2) @intFromFloat(args.items[1].toNumber()) else len_i;
                if (start_i < 0) start_i = @max(0, len_i + start_i);
                if (end_i < 0) end_i = @max(0, len_i + end_i);
                if (start_i > len_i) start_i = len_i;
                if (end_i > len_i) end_i = len_i;
                if (start_i >= end_i) return .{ .str_val = "" };
                return .{ .str_val = s[@as(usize, @intCast(start_i))..@as(usize, @intCast(end_i))] };
            }
        } else if (recv == .json_ref and recv.json_ref.* == .array) {
            const arr = recv.json_ref.array.items;
            if (std.mem.eql(u8, method, "includes") and args.items.len >= 1) {
                for (i of 0..arr.len) {
                    if (EvalVal.fromJson(&arr[i]).strictEquals(args.items[0])) return .{ .bool_val = true };
                }
                return .{ .bool_val = false };
            }
            if (std.mem.eql(u8, method, "indexOf") and args.items.len >= 1) {
                for (i of 0..arr.len) {
                    if (EvalVal.fromJson(&arr[i]).strictEquals(args.items[0])) return .{ .num_val = @floatFromInt(i) };
                }
                return .{ .num_val = -1.0 };
            }
            if (std.mem.eql(u8, method, "join")) {
                const sep = if (args.items.len >= 1) try args.items[0].toStringAlloc(_.arena) else ",";
                let out: std.ArrayListUnmanaged(u8) = .empty;
                for (i of 0..arr.len) {
                    if (i > 0) try out.appendSlice(_.arena, sep);
                    try out.appendSlice(_.arena, try EvalVal.fromJson(&arr[i]).toStringAlloc(_.arena));
                }
                return .{ .str_val = try out.toOwnedSlice(_.arena) };
            }
        }
        return .undefined_val;
    }

    fn evalGlobalCall(*_, name: []const u8): !EvalVal {
        * = _.advance(); // consume '('
        let args: std.ArrayListUnmanaged(EvalVal) = .empty;
        if (_.curTok().kind != .rparen) {
            while (true) {
                try args.append(_.arena, try _.evalExpr());
                if (_.curTok().kind == .comma) { * = _.advance(); } else break;
            }
        }
        if (_.curTok().kind != .rparen) return SafeScriptError.SyntaxError;
        * = _.advance();

        if (std.mem.eql(u8, name, "Number") and args.items.len >= 1) return .{ .num_val = args.items[0].toNumber() };
        if (std.mem.eql(u8, name, "String") and args.items.len >= 1) return .{ .str_val = try args.items[0].toStringAlloc(_.arena) };
        if (std.mem.eql(u8, name, "Boolean") and args.items.len >= 1) return .{ .bool_val = args.items[0].isTruthy() };
        if (std.mem.eql(u8, name, "isNaN") and args.items.len >= 1) return .{ .bool_val = std.math.isNan(args.items[0].toNumber()) };
        if (std.mem.eql(u8, name, "isFinite") and args.items.len >= 1) return .{ .bool_val = std.math.isFinite(args.items[0].toNumber()) };
        if (std.mem.eql(u8, name, "parseFloat") and args.items.len >= 1) return .{ .num_val = args.items[0].toNumber() };
        if (std.mem.eql(u8, name, "parseInt") and args.items.len >= 1) {
            const s = std.mem.trim(u8, try args.items[0].toStringAlloc(_.arena), " \t\r\n");
            const radix: u8 = if (args.items.len >= 2) @intCast(@max(2, @min(36, @as(i32, @intFromFloat(args.items[1].toNumber()))))) else 10;
            const n = std.fmt.parseInt(i64, s, radix) catch return .{ .num_val = std.math.nan(f64) };
            return .{ .num_val = @floatFromInt(n) };
        }
        return .undefined_val;
    }

    fn evalMathCall(*_): !EvalVal {
        * = _.advance(); // '.'
        const fn_tok = _.advance();
        if (fn_tok.kind != .ident) return SafeScriptError.SyntaxError;
        if (_.curTok().kind != .lparen) {
            if (std.mem.eql(u8, fn_tok.text, "PI")) return .{ .num_val = std.math.pi };
            if (std.mem.eql(u8, fn_tok.text, "E")) return .{ .num_val = std.math.e };
            return .undefined_val;
        }
        * = _.advance(); // '('
        let args: std.ArrayListUnmanaged(EvalVal) = .empty;
        if (_.curTok().kind != .rparen) {
            while (true) {
                try args.append(_.arena, try _.evalExpr());
                if (_.curTok().kind == .comma) { * = _.advance(); } else break;
            }
        }
        if (_.curTok().kind != .rparen) return SafeScriptError.SyntaxError;
        * = _.advance();
        const m = fn_tok.text;
        if (args.items.len == 0) return .{ .num_val = std.math.nan(f64) };
        const x = args.items[0].toNumber();
        if (std.mem.eql(u8, m, "floor")) return .{ .num_val = @floor(x) };
        if (std.mem.eql(u8, m, "ceil")) return .{ .num_val = @ceil(x) };
        if (std.mem.eql(u8, m, "round")) return .{ .num_val = @round(x) };
        if (std.mem.eql(u8, m, "trunc")) return .{ .num_val = @trunc(x) };
        if (std.mem.eql(u8, m, "abs")) return .{ .num_val = @abs(x) };
        if (std.mem.eql(u8, m, "sqrt")) return .{ .num_val = @sqrt(x) };
        if (std.mem.eql(u8, m, "min")) {
            let best = x;
            for (i of 1..args.items.len) best = @min(best, args.items[i].toNumber());
            return .{ .num_val = best };
        }
        if (std.mem.eql(u8, m, "max")) {
            let best = x;
            for (i of 1..args.items.len) best = @max(best, args.items[i].toNumber());
            return .{ .num_val = best };
        }
        if (std.mem.eql(u8, m, "pow") and args.items.len >= 2) {
            return .{ .num_val = std.math.pow(f64, x, args.items[1].toNumber()) };
        }
        return .{ .num_val = std.math.nan(f64) };
    }

    fn evalPrimary(*_): !EvalVal {
        const t = _.advance();
        switch (t.kind) {
            .number => {
                if (t.text.len > 2 and t.text[0] == '0' and (t.text[1] == 'x' or t.text[1] == 'X')) {
                    const n = std.fmt.parseInt(i64, t.text[2..], 16) catch return SafeScriptError.InvalidExpression;
                    return .{ .num_val = @floatFromInt(n) };
                }
                const f = std.fmt.parseFloat(f64, t.text) catch return SafeScriptError.InvalidExpression;
                return .{ .num_val = f };
            },
            .string => return .{ .str_val = try unquoteString(_.arena, t.text) },
            .at => {
                // Support @parent, @parentProperty, @property, @path, @root
                if (_.curTok().kind == .ident) {
                    const next_id = _.curTok().text;
                    if (std.mem.eql(u8, next_id, "parent")) {
                        * = _.advance();
                        return if (p := _.ctx.parent) EvalVal.fromJson(p) else .undefined_val;
                    }
                    if (std.mem.eql(u8, next_id, "parentProperty") or std.mem.eql(u8, next_id, "property")) {
                        * = _.advance();
                        return if (pp := _.ctx.parent_property) .{ .str_val = pp } else .undefined_val;
                    }
                    if (std.mem.eql(u8, next_id, "path")) {
                        * = _.advance();
                        return .{ .str_val = _.ctx.path_str };
                    }
                    if (std.mem.eql(u8, next_id, "root")) {
                        * = _.advance();
                        return EvalVal.fromJson(_.ctx.root);
                    }
                }
                return EvalVal.fromJson(_.ctx.current);
            },
            .dollar => return EvalVal.fromJson(_.ctx.root),
            .lparen => {
                const inner = try _.evalExpr();
                if (_.curTok().kind != .rparen) return SafeScriptError.SyntaxError;
                * = _.advance();
                return inner;
            },
            .ident => {
                if (std.mem.eql(u8, t.text, "true")) return .{ .bool_val = true };
                if (std.mem.eql(u8, t.text, "false")) return .{ .bool_val = false };
                if (std.mem.eql(u8, t.text, "null")) return .null_val;
                if (std.mem.eql(u8, t.text, "undefined")) return .undefined_val;
                if (std.mem.eql(u8, t.text, "NaN")) return .{ .num_val = std.math.nan(f64) };
                if (std.mem.eql(u8, t.text, "Infinity")) return .{ .num_val = std.math.inf(f64) };
                if (std.mem.eql(u8, t.text, "Math") and _.curTok().kind == .dot) {
                    return try _.evalMathCall();
                }
                if (_.curTok().kind == .lparen) {
                    return try _.evalGlobalCall(t.text);
                }
                if (sb := _.ctx.sandbox) {
                    if (v := sb.getPtr(t.text)) return EvalVal.fromJson(v);
                }
                // Bare identifier resolves against current object (JSONPath-Plus convenience)
                return try getSafeProperty(EvalVal.fromJson(_.ctx.current), t.text);
            },
            else => return SafeScriptError.UnexpectedToken,
        }
    }
};

/// Evaluate a JSONPath-Plus filter or script expression safely without `eval()`.
pub fn evalSafeScript(arena: std.mem.Allocator, expr: []const u8, ctx: EvalContext): !EvalVal {
    let lex = Lexer { src: expr };
    let tokens: std.ArrayListUnmanaged(Token) = .empty;
    while (true) {
        const tok = try lex.next();
        if (tok.kind == .eof) break;
        try tokens.append(arena, tok);
    }
    if (tokens.items.len == 0) return .undefined_val;
    let ev = Evaluator { arena: arena, ctx: ctx, tokens: tokens.items };
    return try ev.evalExpr();
}
