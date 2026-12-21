// Source: crates.io/const_fn@0.4.12 (https://github.com/taiki-e/const_fn, Apache-2.0 OR MIT) | Upstream LOC: 570 -> CP LOC: 482 (84.6%)
// Conditional `#[const_fn(...)]` attribute parser, compiler version comparison, and function signature expander.

const std = @import("std");

pub const ConstFnError = error{
    MissingMajorVersion,
    MissingMinorVersion,
    InvalidVersionNumber,
    UnexpectedVersionInput,
    ExpectedLParen,
    ExpectedRParen,
    ExpectedEquals,
    ExpectedStringLiteral,
    UnexpectedTrailingTokens,
    InvalidAttributeArg,
    ExpectedFnKeyword,
    OutOfMemory,
};

/// Minimum Rust compiler version requirement parsed from `#[const_fn("1.36")]`.
pub struct VersionReq {
    pub major: u32,
    pub minor: u32,

    pub static fn init(major: u32, minor: u32): VersionReq {
        return VersionReq{ .major = major, .minor = minor };
    }

    /// Parse `"<major>.<minor>"` (mirrors `FromStr for VersionReq`).
    pub static fn parse(s: []const u8): !VersionReq {
        const dot = std.mem.indexOfScalar(u8, s, '.') orelse return ConstFnError.MissingMinorVersion;
        const maj_s = s[0..dot];
        const rest = s[dot + 1 ..];
        if (maj_s.len == 0) return ConstFnError.MissingMajorVersion;
        if (rest.len == 0) return ConstFnError.MissingMinorVersion;
        if (std.mem.indexOfScalar(u8, rest, '.') != null) return ConstFnError.UnexpectedVersionInput;

        const major = std.fmt.parseInt(u32, maj_s, 10) catch return ConstFnError.InvalidVersionNumber;
        const minor = std.fmt.parseInt(u32, rest, 10) catch return ConstFnError.InvalidVersionNumber;
        return VersionReq{ .major = major, .minor = minor };
    }

    pub fn eql(other: VersionReq): bool {
        return _.major == other.major and _.minor == other.minor;
    }
}

/// Active compiler channel & minor version (mirrors `build.rs` probe `VERSION`).
pub struct CompilerVersion {
    pub minor: u32,
    pub nightly: bool,
    pub assume_incomplete_release: bool,

    pub static fn stable(minor: u32): CompilerVersion {
        return CompilerVersion{
            .minor = minor,
            .nightly = false,
            .assume_incomplete_release = false,
        };
    }

    pub static fn nightlyBuild(minor: u32): CompilerVersion {
        return CompilerVersion{
            .minor = minor,
            .nightly = true,
            .assume_incomplete_release = false,
        };
    }

    pub fn withIncompleteRelease(flag: bool): CompilerVersion {
        return CompilerVersion{
            .minor = _.minor,
            .nightly = _.nightly,
            .assume_incomplete_release = flag,
        };
    }

    /// Return `true` if `req` is satisfied by this compiler version.
    pub fn satisfies(req: VersionReq): bool {
        if (req.major > 1) return false;
        const bump: u32 = if (_.assume_incomplete_release) 1 else 0;
        return req.minor + bump <= _.minor;
    }
}

/// Parsed argument form of `#[const_fn(...)]`.
pub enum ArgKind {
    Always,
    Nightly,
    Version,
    Cfg,
    Feature,
}

pub struct ConstFnArg {
    pub kind: ArgKind,
    pub version: VersionReq,
    pub expr: []const u8,

    pub static fn always(): ConstFnArg {
        return ConstFnArg{ .kind = ArgKind.Always, .version = VersionReq.init(0, 0), .expr = "" };
    }

    pub static fn nightly(): ConstFnArg {
        return ConstFnArg{ .kind = ArgKind.Nightly, .version = VersionReq.init(0, 0), .expr = "" };
    }

    pub static fn fromVersion(req: VersionReq): ConstFnArg {
        return ConstFnArg{ .kind = ArgKind.Version, .version = req, .expr = "" };
    }

    pub static fn fromCfg(cfg_expr: []const u8): ConstFnArg {
        return ConstFnArg{ .kind = ArgKind.Cfg, .version = VersionReq.init(0, 0), .expr = cfg_expr };
    }

    pub static fn fromFeature(feat_name: []const u8): ConstFnArg {
        return ConstFnArg{ .kind = ArgKind.Feature, .version = VersionReq.init(0, 0), .expr = feat_name };
    }
}

/// Parse the argument inside `#[const_fn(<args>)]`:
/// - empty -> `Always`
/// - `nightly` -> `Nightly`
/// - `"1.46"` -> `Version(1, 46)`
/// - `cfg(...)` -> `Cfg(...)`
/// - `feature = "foo"` -> `Feature("foo")`
pub fn parseArg(raw_args: []const u8): !ConstFnArg {
    const s = trimWs(raw_args);
    if (s.len == 0) return ConstFnArg.always();

    if (std.mem.eql(u8, s, "nightly")) {
        return ConstFnArg.nightly();
    }

    if (s[0] == '"') {
        const close_q = std.mem.indexOfScalarPos(u8, s, 1, '"') orelse return ConstFnError.ExpectedStringLiteral;
        const tail = trimWs(s[close_q + 1 ..]);
        if (tail.len != 0) return ConstFnError.UnexpectedTrailingTokens;
        const req = try VersionReq.parse(s[1..close_q]);
        return ConstFnArg.fromVersion(req);
    }

    if (std.mem.startsWith(u8, s, "cfg")) {
        const after_kw = trimWs(s[3..]);
        if (after_kw.len == 0 or after_kw[0] != '(') return ConstFnError.ExpectedLParen;
        const close_p = findMatchingParen(after_kw, 0) orelse return ConstFnError.ExpectedRParen;
        const tail = trimWs(after_kw[close_p + 1 ..]);
        if (tail.len != 0) return ConstFnError.UnexpectedTrailingTokens;
        const inner = trimWs(after_kw[1..close_p]);
        return ConstFnArg.fromCfg(inner);
    }

    if (std.mem.startsWith(u8, s, "feature")) {
        const after_kw = trimWs(s[7..]);
        if (after_kw.len == 0 or after_kw[0] != '=') return ConstFnError.ExpectedEquals;
        const val_part = trimWs(after_kw[1..]);
        if (val_part.len == 0 or val_part[0] != '"') return ConstFnError.ExpectedStringLiteral;
        const close_q = std.mem.indexOfScalarPos(u8, val_part, 1, '"') orelse return ConstFnError.ExpectedStringLiteral;
        const tail = trimWs(val_part[close_q + 1 ..]);
        if (tail.len != 0) return ConstFnError.UnexpectedTrailingTokens;
        return ConstFnArg.fromFeature(val_part[1..close_q]);
    }

    return ConstFnError.InvalidAttributeArg;
}

/// Parsed function item components separating leading attributes/visibility from the `const` qualifier and rest.
pub struct ParsedFunc {
    pub prefix: []const u8,
    pub has_const: bool,
    pub suffix: []const u8,

    /// Parse a Rust/CP function item to locate the insertion/removal position for `const`.
    pub static fn parse(src: []const u8): !ParsedFunc {
        // Skip leading attributes (`#[...]`) and visibility (`pub`, `pub(...)`), then check for `const` / `unsafe` / `extern` / `fn`.
        let pos: usize = 0;
        while (pos < src.len) {
            pos = skipWs(src, pos);
            if (pos + 1 < src.len and src[pos] == '#' and src[pos + 1] == '[') {
                const close_b = findMatchingBracket(src, pos + 1) orelse break;
                pos = close_b + 1;
                continue;
            }
            if (startsWithKeyword(src, pos, "pub")) {
                pos += 3;
                const after_pub = skipWs(src, pos);
                if (after_pub < src.len and src[after_pub] == '(') {
                    const close_p = findMatchingParen(src, after_pub) orelse break;
                    pos = close_p + 1;
                }
                continue;
            }
            break;
        }
        pos = skipWs(src, pos);

        if (startsWithKeyword(src, pos, "const")) {
            const after_const = skipWs(src, pos + 5);
            if (!containsFnHeader(src[after_const..])) return ConstFnError.ExpectedFnKeyword;
            return ParsedFunc{
                .prefix = src[0..pos],
                .has_const = true,
                .suffix = src[after_const..],
            };
        }

        if (!containsFnHeader(src[pos..])) return ConstFnError.ExpectedFnKeyword;
        return ParsedFunc{
            .prefix = src[0..pos],
            .has_const = false,
            .suffix = src[pos..],
        };
    }

    /// Render the function with or without the `const` keyword.
    pub fn render(allocator: std.mem.Allocator, print_const: bool): ![]u8 {
        if (print_const) {
            return std.fmt.allocPrint(allocator, "{s}const {s}", .{ _.prefix, _.suffix });
        }
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ _.prefix, _.suffix });
    }
}

/// Expand `#[const_fn(<args>)]` over `func_src` for a given `CompilerVersion` (mirrors `const_fn::expand`).
pub fn expand(
    allocator: std.mem.Allocator,
    raw_args: []const u8,
    func_src: []const u8,
    compiler: CompilerVersion,
): ![]u8 {
    const arg = try parseArg(raw_args);
    const func = try ParsedFunc.parse(func_src);

    return switch (arg.kind) {
        .Always => func.render(allocator, true),
        .Nightly => func.render(allocator, compiler.nightly),
        .Version => func.render(allocator, compiler.satisfies(arg.version)),
        .Cfg => expandCfgPair(allocator, arg.expr, func),
        .Feature => blk: {
            const cfg_expr = try std.fmt.allocPrint(allocator, "feature = \"{s}\"", .{arg.expr});
            defer { unsafe { allocator.free(cfg_expr); } }
            break :blk expandCfgPair(allocator, cfg_expr, func);
        },
    };
}

/// Emit `#[cfg(<expr>)] const fn ...` paired with `#[cfg(not(<expr>))] fn ...`.
fn expandCfgPair(allocator: std.mem.Allocator, cfg_expr: []const u8, func: ParsedFunc): ![]u8 {
    const const_ver = try func.render(allocator, true);
    defer { unsafe { allocator.free(const_ver); } }
    const non_const_ver = try func.render(allocator, false);
    defer { unsafe { allocator.free(non_const_ver); } }

    return std.fmt.allocPrint(
        allocator,
        "#[cfg({s})]\n{s}\n\n#[cfg(not({s}))]\n{s}",
        .{ cfg_expr, const_ver, cfg_expr, non_const_ver },
    );
}

/// Format a `compile_error!("...")` diagnostic string (mirrors `error::Error::into_compile_error`).
pub fn formatCompileError(allocator: std.mem.Allocator, msg: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "compile_error!(\"{s}\");", .{msg});
}

// ============================================================================
// Internal Lexing Helpers
// ============================================================================

fn trimWs(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\n\r");
}

fn skipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t' or s[i] == '\n' or s[i] == '\r')) {
        i += 1;
    }
    return i;
}

fn isIdentChar(ch: u8): bool {
    return (ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or (ch >= '0' and ch <= '9') or ch == '_';
}

fn startsWithKeyword(s: []const u8, pos: usize, kw: []const u8): bool {
    if (pos + kw.len > s.len) return false;
    if (!std.mem.eql(u8, s[pos .. pos + kw.len], kw)) return false;
    if (pos + kw.len < s.len and isIdentChar(s[pos + kw.len])) return false;
    return true;
}

fn containsFnHeader(s: []const u8): bool {
    let pos = skipWs(s, 0);
    if (startsWithKeyword(s, pos, "unsafe")) pos = skipWs(s, pos + 6);
    if (startsWithKeyword(s, pos, "extern")) {
        pos = skipWs(s, pos + 6);
        if (pos < s.len and s[pos] == '"') {
            const close_q = std.mem.indexOfScalarPos(u8, s, pos + 1, '"') orelse return false;
            pos = skipWs(s, close_q + 1);
        }
    }
    return startsWithKeyword(s, pos, "fn");
}

fn findMatchingParen(s: []const u8, open_idx: usize): usize? {
    let depth: usize = 0;
    let i = open_idx;
    while (i < s.len) {
        if (s[i] == '(') {
            depth += 1;
        } else if (s[i] == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

fn findMatchingBracket(s: []const u8, open_idx: usize): usize? {
    let depth: usize = 0;
    let i = open_idx;
    while (i < s.len) {
        if (s[i] == '[') {
            depth += 1;
        } else if (s[i] == ']') {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

// ============================================================================
// Lightweight Token Stream, Span & Cfg-Attr Builders (mirrors `ast.rs`, `iter.rs`, `utils.rs`)
// ============================================================================

/// Source byte span attached to parsed tokens and errors (mirrors `proc_macro::Span`).
pub struct Span {
    pub start: usize,
    pub end: usize,

    pub static fn init(start: usize, end: usize): Span {
        return Span{ .start = start, .end = end };
    }

    pub static fn callSite(): Span {
        return Span{ .start = 0, .end = 0 };
    }

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }
}

/// Token classification emitted by `TokenIter`.
pub enum TokenKind {
    Ident,
    StringLit,
    Punct,
    GroupParen,
    GroupBracket,
    GroupBrace,
}

/// Single token slice with byte span (mirrors `proc_macro::TokenTree`).
pub struct Token {
    pub kind: TokenKind,
    pub text: []const u8,
    pub span: Span,

    pub fn isIdent(expected: []const u8): bool {
        return _.kind == TokenKind.Ident and std.mem.eql(u8, _.text, expected);
    }

    pub fn isPunct(ch: u8): bool {
        return _.kind == TokenKind.Punct and _.text.len == 1 and _.text[0] == ch;
    }
}

/// Zero-allocation forward token iterator over Rust/CP attribute & function headers (mirrors `iter::TokenIter`).
pub struct TokenIter {
    pub src: []const u8,
    pub pos: usize,

    pub static fn init(src: []const u8): TokenIter {
        return TokenIter{ .src = src, .pos = 0 };
    }

    pub fn next(*_): Token? {
        _.pos = skipWs(_.src, _.pos);
        if (_.pos >= _.src.len) return null;
        const start = _.pos;
        const ch = _.src[start];

        if (ch == '"') {
            const close_q = std.mem.indexOfScalarPos(u8, _.src, start + 1, '"') orelse (_.src.len - 1);
            _.pos = close_q + 1;
            return Token{
                .kind = TokenKind.StringLit,
                .text = _.src[start.._.pos],
                .span = Span.init(start, _.pos),
            };
        }

        if (ch == '(') {
            const close_p = findMatchingParen(_.src, start) orelse (_.src.len - 1);
            _.pos = close_p + 1;
            return Token{
                .kind = TokenKind.GroupParen,
                .text = _.src[start.._.pos],
                .span = Span.init(start, _.pos),
            };
        }

        if (ch == '[') {
            const close_b = findMatchingBracket(_.src, start) orelse (_.src.len - 1);
            _.pos = close_b + 1;
            return Token{
                .kind = TokenKind.GroupBracket,
                .text = _.src[start.._.pos],
                .span = Span.init(start, _.pos),
            };
        }

        if (isIdentChar(ch)) {
            let end = start + 1;
            while (end < _.src.len and isIdentChar(_.src[end])) {
                end += 1;
            }
            _.pos = end;
            return Token{
                .kind = TokenKind.Ident,
                .text = _.src[start..end],
                .span = Span.init(start, end),
            };
        }

        _.pos = start + 1;
        return Token{
            .kind = TokenKind.Punct,
            .text = _.src[start.._.pos],
            .span = Span.init(start, _.pos),
        };
    }

    pub fn isEmpty(*_): bool {
        const saved = _.pos;
        const tok = _.next();
        _.pos = saved;
        return tok == null;
    }
}

/// Pair of complementary `#[cfg(...)]` and `#[cfg(not(...))]` attribute strings (mirrors `utils::cfg_attrs`).
pub struct CfgAttrPair {
    pub positive: []u8,
    pub negative: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.positive); }
        unsafe { allocator.free(_.negative); }
    }
}

/// Build `(#[cfg(<expr>)], #[cfg(not(<expr>))])` for conditional const expansion.
pub fn buildCfgAttrs(allocator: std.mem.Allocator, cfg_expr: []const u8): !CfgAttrPair {
    const pos_s = try std.fmt.allocPrint(allocator, "#[cfg({s})]", .{cfg_expr});
    errdefer { unsafe { allocator.free(pos_s); } }
    const neg_s = try std.fmt.allocPrint(allocator, "#[cfg(not({s}))]", .{cfg_expr});
    return CfgAttrPair{ .positive = pos_s, .negative = neg_s };
}

/// Return true if a raw function source string already declares `const fn`.
pub fn isConstFunction(func_src: []const u8): bool {
    const parsed = ParsedFunc.parse(func_src) catch return false;
    return parsed.has_const;
}
