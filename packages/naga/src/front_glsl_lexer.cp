// GLSL 450/460 Lexer & Preprocessor.
// Ported from `naga-31.0.1/src/front/glsl/{token,lex}.rs` + integrated preprocessor.

const std = @import("std");
import { Span } from "./span.cp";
import {
    Scalar,
    ScalarKind,
    VectorSize,
    ImageDimension,
    ImageClass,
    StorageFormat,
    StorageAccess,
    Interpolation,
    Sampling,
} from "./ir_types.cp";

/// An integer literal value parsed by the GLSL lexer.
pub struct Integer {
    value: u64,
    signed: bool,
    width: u8,

    static fn i32Val(v: u64): Integer {
        return Integer{ value: v, signed: true, width: 32 };
    }

    static fn u32Val(v: u64): Integer {
        return Integer{ value: v, signed: false, width: 32 };
    }

    static fn i64Val(v: u64): Integer {
        return Integer{ value: v, signed: true, width: 64 };
    }

    static fn u64Val(v: u64): Integer {
        return Integer{ value: v, signed: false, width: 64 };
    }

    fn eql(other: Integer): bool {
        return _.value == other.value && _.signed == other.signed && _.width == other.width;
    }
}

/// A floating-point literal value parsed by the GLSL lexer.
pub struct Float {
    value: f64,
    width: u8,

    static fn f32Val(v: f64): Float {
        return Float{ value: v, width: 32 };
    }

    static fn f64Val(v: f64): Float {
        return Float{ value: v, width: 64 };
    }

    static fn f16Val(v: f64): Float {
        return Float{ value: v, width: 16 };
    }

    fn eql(other: Float): bool {
        return _.value == other.value && _.width == other.width;
    }
}

/// GLSL preprocessor directive kind.
pub enum DirectiveKind: u8 {
    Version = 0,
    Extension = 1,
    Pragma = 2,
    Line = 3,
    Define = 4,
    Undef = 5,
    If = 6,
    Ifdef = 7,
    Ifndef = 8,
    Elif = 9,
    Else = 10,
    Endif = 11,
    Error = 12,
    Unknown = 13,
}

/// GLSL `#extension` behavior mode.
pub enum ExtensionBehavior: u8 {
    Require = 0,
    Enable = 1,
    Warn = 2,
    Disable = 3,

    static fn fromName(s: string): ExtensionBehavior? {
        if (std.mem.eql(u8, s, "require")) return .Require;
        if (std.mem.eql(u8, s, "enable")) return .Enable;
        if (std.mem.eql(u8, s, "warn")) return .Warn;
        if (std.mem.eql(u8, s, "disable")) return .Disable;
        return null;
    }
}

/// Error kind emitted by the GLSL preprocessor or lexer.
pub enum PreprocessorErrorKind: u8 {
    UnexpectedToken = 0,
    InvalidDirective = 1,
    UnterminatedConditional = 2,
    UnexpectedElse = 3,
    UnexpectedEndif = 4,
    InvalidVersion = 5,
    InvalidExtension = 6,
    MacroRecursionLimit = 7,
    UserError = 8,
    UnterminatedComment = 9,
    InvalidNumber = 10,
    InvalidCharacter = 11,
    MissingVersion = 12,

    fn message(): string {
        return switch (_) {
            .UnexpectedToken => "unexpected token in preprocessor directive",
            .InvalidDirective => "invalid preprocessor directive",
            .UnterminatedConditional => "unterminated #if/#ifdef conditional block",
            .UnexpectedElse => "unexpected #else or #elif without matching #if",
            .UnexpectedEndif => "unexpected #endif without matching #if",
            .InvalidVersion => "invalid #version directive",
            .InvalidExtension => "invalid #extension directive",
            .MacroRecursionLimit => "macro expansion recursion limit exceeded",
            .UserError => "#error directive encountered",
            .UnterminatedComment => "unterminated block comment",
            .InvalidNumber => "invalid numeric literal",
            .InvalidCharacter => "invalid character in source",
            .MissingVersion => "missing #version directive",
        };
    }
}

/// A preprocessor or lexical error with source span.
pub struct PreprocessorError {
    kind: PreprocessorErrorKind,
    detail: string,
    span: Span,

    static fn new(kind: PreprocessorErrorKind, detail: string, span: Span): PreprocessorError {
        return PreprocessorError{
            kind: kind,
            detail: detail,
            span: span,
        };
    }
}

/// Builtin GLSL type token payload for primitive, vector, matrix, sampler, and image types.
pub enum GlslTypeToken {
    Void,
    Scalar: Scalar,
    Vector: {
        size: VectorSize,
        scalar: Scalar,
    },
    Matrix: {
        columns: VectorSize,
        rows: VectorSize,
        scalar: Scalar,
    },
    Sampler: {
        comparison: bool,
    },
    Image: {
        dim: ImageDimension,
        arrayed: bool,
        class: ImageClass,
    },
    CombinedSampler: {
        dim: ImageDimension,
        arrayed: bool,
        multi: bool,
        shadow: bool,
        kind: ScalarKind,
    },
    SubpassInput: {
        multi: bool,
        kind: ScalarKind,
    },
    AtomicUint,
}

/// GLSL storage/qualifier keyword token classification.
pub enum QualifierToken: u8 {
    Const = 0,
    In = 1,
    Out = 2,
    InOut = 3,
    Uniform = 4,
    Buffer = 5,
    Shared = 6,
    Attribute = 7,
    Varying = 8,
    Patch = 9,
    Sample = 10,
    Centroid = 11,
    Flat = 12,
    Smooth = 13,
    NoPerspective = 14,
    Invariant = 15,
    Precise = 16,
    Coherent = 17,
    Volatile = 18,
    Restrict = 19,
    ReadOnly = 20,
    WriteOnly = 21,
    HighP = 22,
    MediumP = 23,
    LowP = 24,
}

/// A GLSL token value.
/// Mirrors `naga::front::glsl::token::TokenValue`.
pub enum TokenValue {
    // Identifier & literals
    Identifier: string,
    IntConstant: Integer,
    FloatConstant: Float,
    BoolConstant: bool,

    // Preprocessor directives forwarded to parser
    Version: {
        version: u16,
        is_es: bool,
        is_compat: bool,
    },
    Extension: {
        name: string,
        behavior: ExtensionBehavior,
    },

    // Punctuation & delimiters
    LeftBrace,        // {
    RightBrace,       // }
    LeftParen,        // (
    RightParen,       // )
    LeftBracket,      // [
    RightBracket,     // ]
    Dot,              // .
    Comma,            // ,
    Semicolon,        // ;
    Colon,            // :
    Question,         // ?

    // Arithmetic & bitwise operators
    Plus,             // +
    Dash,             // -
    Star,             // *
    Slash,            // /
    Percent,          // %
    Increment,        // ++
    Decrement,        // --
    Tilde,            // ~
    Bang,             // !
    Ampersand,        // &
    VerticalBar,      // |
    Caret,            // ^
    LeftOp,           // <<
    RightOp,          // >>

    // Logical & comparison operators
    AndOp,            // &&
    OrOp,             // ||
    XorOp,            // ^^
    EqualOp,          // ==
    NotEqualOp,       // !=
    LeftAngle,        // <
    RightAngle,       // >
    LessEqualOp,      // <=
    GreaterEqualOp,   // >=

    // Assignment operators
    Assign,           // =
    AddAssign,        // +=
    SubAssign,        // -=
    MulAssign,        // *=
    DivAssign,        // /=
    ModAssign,        // %=
    LeftAssign,       // <<=
    RightAssign,      // >>=
    AndAssign,        // &=
    XorAssign,        // ^=
    OrAssign,         // |=

    // Control flow keywords
    Break,
    Continue,
    Do,
    For,
    While,
    Switch,
    Case,
    Default,
    If,
    Else,
    Discard,
    Return,

    // Declaration keywords
    Struct,
    Layout,
    Precision,
    Subroutine,

    // Type & qualifier keywords
    TypeName: GlslTypeToken,
    Qualifier: QualifierToken,

    // End of input
    Eof,

    /// Returns a human-readable display string for diagnostics.
    fn describe(): string {
        return switch (_) {
            .Identifier => "identifier",
            .IntConstant => "integer literal",
            .FloatConstant => "float literal",
            .BoolConstant => "bool literal",
            .Version => "#version",
            .Extension => "#extension",
            .LeftBrace => "'{'",
            .RightBrace => "'}'",
            .LeftParen => "'('",
            .RightParen => "')'",
            .LeftBracket => "'['",
            .RightBracket => "']'",
            .Dot => "'.'",
            .Comma => "','",
            .Semicolon => "';'",
            .Colon => "':'",
            .Question => "'?'",
            .Plus => "'+'",
            .Dash => "'-'",
            .Star => "'*'",
            .Slash => "'/'",
            .Percent => "'%'",
            .Increment => "'++'",
            .Decrement => "'--'",
            .Tilde => "'~'",
            .Bang => "'!'",
            .Ampersand => "'&'",
            .VerticalBar => "'|'",
            .Caret => "'^'",
            .LeftOp => "'<<'",
            .RightOp => "'>>'",
            .AndOp => "'&&'",
            .OrOp => "'||'",
            .XorOp => "'^^'",
            .EqualOp => "'=='",
            .NotEqualOp => "'!='",
            .LeftAngle => "'<'",
            .RightAngle => "'>'",
            .LessEqualOp => "'<='",
            .GreaterEqualOp => "'>='",
            .Assign => "'='",
            .AddAssign => "'+='",
            .SubAssign => "'-='",
            .MulAssign => "'*='",
            .DivAssign => "'/='",
            .ModAssign => "'%='",
            .LeftAssign => "'<<='",
            .RightAssign => "'>>='",
            .AndAssign => "'&='",
            .XorAssign => "'^='",
            .OrAssign => "'|='",
            .Break => "'break'",
            .Continue => "'continue'",
            .Do => "'do'",
            .For => "'for'",
            .While => "'while'",
            .Switch => "'switch'",
            .Case => "'case'",
            .Default => "'default'",
            .If => "'if'",
            .Else => "'else'",
            .Discard => "'discard'",
            .Return => "'return'",
            .Struct => "'struct'",
            .Layout => "'layout'",
            .Precision => "'precision'",
            .Subroutine => "'subroutine'",
            .TypeName => "type name",
            .Qualifier => "qualifier",
            .Eof => "end of file",
        };
    }

    /// Returns true if this token is an assignment operator (`=`, `+=`, etc.).
    fn isAssignmentOp(): bool {
        return switch (_) {
            .Assign | .AddAssign | .SubAssign | .MulAssign | .DivAssign | .ModAssign | .LeftAssign | .RightAssign | .AndAssign | .XorAssign | .OrAssign => true,
            else => false,
        };
    }

    /// Returns true if this token starts a type qualifier.
    fn isQualifier(): bool {
        return switch (_) {
            .Qualifier | .Layout => true,
            else => false,
        };
    }

    /// Shallow tag equality check for expected-token matching.
    fn sameTag(other: TokenValue): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// A GLSL token paired with its source `Span`.
pub struct Token {
    value: TokenValue,
    meta: Span,

    static fn new(value: TokenValue, meta: Span): Token {
        return Token{ value: value, meta: meta };
    }

    static fn eof(pos: usize): Token {
        return Token{
            value: .Eof,
            meta: Span.fromRange(pos, pos),
        };
    }
}

/// A user-defined or predefined `#define` macro.
pub struct MacroDef {
    name: string,
    params: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    is_function_like: bool = false,
    body: string,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.params.deinit(allocator);
    }
}

/// State frame for `#if` / `#ifdef` / `#ifndef` / `#elif` / `#else` / `#endif`.
pub struct ConditionalFrame {
    /// Whether the enclosing scope was active when entering this conditional.
    parent_active: bool,
    /// Whether the current branch is active.
    current_active: bool,
    /// Whether any branch in this conditional chain has already been taken.
    any_taken: bool,
    /// Whether `#else` has already been seen in this chain.
    seen_else: bool,
    /// Span of the opening `#if`/`#ifdef`/`#ifndef`.
    span: Span,
}

/// GLSL preprocessor macro table & conditional stack.
pub struct Preprocessor {
    macros: std.ArrayListUnmanaged(MacroDef) = std.ArrayListUnmanaged(MacroDef).empty,
    cond_stack: std.ArrayListUnmanaged(ConditionalFrame) = std.ArrayListUnmanaged(ConditionalFrame).empty,
    errors: std.ArrayListUnmanaged(PreprocessorError) = std.ArrayListUnmanaged(PreprocessorError).empty,
    version: u16 = 450,
    is_es: bool = false,
    line_number: u32 = 1,
    file_number: u32 = 0,

    static fn init(): Preprocessor {
        return Preprocessor{
            macros: std.ArrayListUnmanaged(MacroDef).empty,
            cond_stack: std.ArrayListUnmanaged(ConditionalFrame).empty,
            errors: std.ArrayListUnmanaged(PreprocessorError).empty,
            version: 450,
            is_es: false,
            line_number: 1,
            file_number: 0,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*m of _.macros.items) {
            m.deinit(allocator);
        }
        _.macros.deinit(allocator);
        _.cond_stack.deinit(allocator);
        _.errors.deinit(allocator);
    }

    /// Returns true if all active conditional frames permit emitting tokens.
    fn isActive(): bool {
        if (_.cond_stack.items.len == 0) {
            return true;
        }
        return _.cond_stack.items[_.cond_stack.items.len - 1].current_active;
    }

    /// Defines an object-like macro `name -> body`.
    fn defineObject(*_, allocator: std.mem.Allocator, name: string, body: string): void! {
        for (*m of _.macros.items) {
            if (std.mem.eql(u8, m.name, name)) {
                m.params.clearRetainingCapacity();
                m.is_function_like = false;
                m.body = body;
                return;
            }
        }
        try _.macros.append(allocator, MacroDef{
            name: name,
            params: std.ArrayListUnmanaged(string).empty,
            is_function_like: false,
            body: body,
        });
    }

    /// Defines a function-like macro `name(params...) -> body`.
    fn defineFunction(
        *_,
        allocator: std.mem.Allocator,
        name: string,
        params: []const string,
        body: string,
    ): void! {
        let param_list = std.ArrayListUnmanaged(string).empty;
        errdefer param_list.deinit(allocator);
        for (p of params) {
            try param_list.append(allocator, p);
        }
        for (*m of _.macros.items) {
            if (std.mem.eql(u8, m.name, name)) {
                m.params.deinit(allocator);
                m.params = param_list;
                m.is_function_like = true;
                m.body = body;
                return;
            }
        }
        try _.macros.append(allocator, MacroDef{
            name: name,
            params: param_list,
            is_function_like: true,
            body: body,
        });
    }

    /// Undefines a macro by name.
    fn undef(*_, allocator: std.mem.Allocator, name: string) {
        let i: usize = 0;
        while (i < _.macros.items.len) {
            if (std.mem.eql(u8, _.macros.items[i].name, name)) {
                _.macros.items[i].deinit(allocator);
                * = _.macros.orderedRemove(i);
                return;
            }
            i += 1;
        }
    }

    /// Looks up a macro definition by name.
    fn lookupMacro(name: string): (*const MacroDef)? {
        const items = _.macros.items;
        let i: usize = 0;
        while (i < items.len) {
            if (std.mem.eql(u8, items[i].name, name)) {
                return &items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Returns true if `name` is defined as a user macro or predefined GLSL macro.
    fn isDefined(name: string): bool {
        if (_.lookupMacro(name) != null) {
            return true;
        }
        if (std.mem.eql(u8, name, "__LINE__") ||
            std.mem.eql(u8, name, "__FILE__") ||
            std.mem.eql(u8, name, "__VERSION__") ||
            std.mem.eql(u8, name, "GL_SPIRV") ||
            std.mem.eql(u8, name, "VULKAN"))
        {
            return true;
        }
        if (std.mem.eql(u8, name, "GL_core_profile")) {
            return !_.is_es;
        }
        if (std.mem.eql(u8, name, "GL_es_profile")) {
            return _.is_es;
        }
        return false;
    }

    /// Evaluates a `#if` / `#elif` constant integer expression string.
    fn evalConstExpr(expr_text: string): i64 {
        let eval = PpExprEvaluator{
            pp: _,
            src: expr_text,
            pos: 0,
        };
        return eval.parseLogicalOr();
    }

    /// Processes a single preprocessor directive line (text after `#`).
    /// Returns an optional `TokenValue` if the directive produces a parser-level token (`#version`, `#extension`).
    fn processDirective(
        *_,
        allocator: std.mem.Allocator,
        line_text: string,
        span: Span,
    ): TokenValue?! {
        const trimmed = trimAscii(line_text);
        if (trimmed.len == 0) {
            return null;
        }

        // Extract directive keyword
        let kw_end: usize = 0;
        while (kw_end < trimmed.len && isIdentContinue(trimmed[kw_end])) {
            kw_end += 1;
        }
        const kw = trimmed[0..kw_end];
        const rest = trimAscii(trimmed[kw_end..]);

        // Conditional directives are processed even in inactive blocks
        if (std.mem.eql(u8, kw, "ifdef")) {
            const parent_active = _.isActive();
            const ident = readFirstIdent(rest);
            const cond = parent_active && ident.len > 0 && _.isDefined(ident);
            try _.cond_stack.append(allocator, ConditionalFrame{
                parent_active: parent_active,
                current_active: cond,
                any_taken: cond,
                seen_else: false,
                span: span,
            });
            return null;
        }
        if (std.mem.eql(u8, kw, "ifndef")) {
            const parent_active = _.isActive();
            const ident = readFirstIdent(rest);
            const cond = parent_active && ident.len > 0 && !_.isDefined(ident);
            try _.cond_stack.append(allocator, ConditionalFrame{
                parent_active: parent_active,
                current_active: cond,
                any_taken: cond,
                seen_else: false,
                span: span,
            });
            return null;
        }
        if (std.mem.eql(u8, kw, "if")) {
            const parent_active = _.isActive();
            const cond = parent_active && (_.evalConstExpr(rest) != 0);
            try _.cond_stack.append(allocator, ConditionalFrame{
                parent_active: parent_active,
                current_active: cond,
                any_taken: cond,
                seen_else: false,
                span: span,
            });
            return null;
        }
        if (std.mem.eql(u8, kw, "elif")) {
            if (_.cond_stack.items.len == 0) {
                try _.errors.append(allocator, PreprocessorError.new(.UnexpectedElse, "#elif without #if", span));
                return null;
            }
            let top = &_.cond_stack.items[_.cond_stack.items.len - 1];
            if (top.seen_else) {
                try _.errors.append(allocator, PreprocessorError.new(.UnexpectedElse, "#elif after #else", span));
                return null;
            }
            if (top.parent_active && !top.any_taken && _.evalConstExpr(rest) != 0) {
                top.current_active = true;
                top.any_taken = true;
            } else {
                top.current_active = false;
            }
            return null;
        }
        if (std.mem.eql(u8, kw, "else")) {
            if (_.cond_stack.items.len == 0) {
                try _.errors.append(allocator, PreprocessorError.new(.UnexpectedElse, "#else without #if", span));
                return null;
            }
            let top = &_.cond_stack.items[_.cond_stack.items.len - 1];
            if (top.seen_else) {
                try _.errors.append(allocator, PreprocessorError.new(.UnexpectedElse, "duplicate #else", span));
                return null;
            }
            top.seen_else = true;
            top.current_active = top.parent_active && !top.any_taken;
            if (top.current_active) {
                top.any_taken = true;
            }
            return null;
        }
        if (std.mem.eql(u8, kw, "endif")) {
            if (_.cond_stack.items.len == 0) {
                try _.errors.append(allocator, PreprocessorError.new(.UnexpectedEndif, "#endif without #if", span));
                return null;
            }
            * = _.cond_stack.pop();
            return null;
        }

        // Ignore all other directives inside inactive conditional branches
        if (!_.isActive()) {
            return null;
        }

        if (std.mem.eql(u8, kw, "version")) {
            return try _.parseVersionDirective(allocator, rest, span);
        }
        if (std.mem.eql(u8, kw, "extension")) {
            return try _.parseExtensionDirective(allocator, rest, span);
        }
        if (std.mem.eql(u8, kw, "define")) {
            try _.parseDefineDirective(allocator, rest, span);
            return null;
        }
        if (std.mem.eql(u8, kw, "undef")) {
            const ident = readFirstIdent(rest);
            if (ident.len > 0) {
                _.undef(allocator, ident);
            }
            return null;
        }
        if (std.mem.eql(u8, kw, "pragma")) {
            return null;
        }
        if (std.mem.eql(u8, kw, "line")) {
            let p: usize = 0;
            if (num := parseDecU64(rest, &p)) {
                _.line_number = u32(num);
            }
            return null;
        }
        if (std.mem.eql(u8, kw, "error")) {
            try _.errors.append(allocator, PreprocessorError.new(.UserError, rest, span));
            return null;
        }

        try _.errors.append(allocator, PreprocessorError.new(.InvalidDirective, kw, span));
        return null;
    }

    fn parseVersionDirective(
        *_,
        allocator: std.mem.Allocator,
        rest: string,
        span: Span,
    ): TokenValue?! {
        let p: usize = 0;
        skipSpaces(rest, &p);
        const ver_opt = parseDecU64(rest, &p);
        if (ver_opt == null) {
            try _.errors.append(allocator, PreprocessorError.new(.InvalidVersion, rest, span));
            return null;
        }
        const ver_u64 = ver_opt.?;
        const ver: u16 = if (ver_u64 <= 65535) u16(ver_u64) else 0;
        skipSpaces(rest, &p);
        const profile = readFirstIdent(rest[p..]);
        let is_es = false;
        let is_compat = false;
        if (profile.len > 0) {
            if (std.mem.eql(u8, profile, "es")) {
                is_es = true;
            } else if (std.mem.eql(u8, profile, "compatibility")) {
                is_compat = true;
            } else if (!std.mem.eql(u8, profile, "core")) {
                try _.errors.append(allocator, PreprocessorError.new(.InvalidVersion, profile, span));
                return null;
            }
        }
        _.version = ver;
        _.is_es = is_es;
        return .Version {
            version: ver,
            is_es: is_es,
            is_compat: is_compat,
        };
    }

    fn parseExtensionDirective(
        *_,
        allocator: std.mem.Allocator,
        rest: string,
        span: Span,
    ): TokenValue?! {
        let p: usize = 0;
        skipSpaces(rest, &p);
        const name_start = p;
        while (p < rest.len && isIdentContinue(rest[p])) {
            p += 1;
        }
        const ext_name = rest[name_start..p];
        skipSpaces(rest, &p);
        if (ext_name.len == 0 || p >= rest.len || rest[p] != ':') {
            try _.errors.append(allocator, PreprocessorError.new(.InvalidExtension, rest, span));
            return null;
        }
        p += 1;
        skipSpaces(rest, &p);
        const beh_str = readFirstIdent(rest[p..]);
        const behavior_opt = ExtensionBehavior.fromName(beh_str);
        if (behavior_opt == null) {
            try _.errors.append(allocator, PreprocessorError.new(.InvalidExtension, beh_str, span));
            return null;
        }
        const behavior = behavior_opt.?;
        return .Extension {
            name: ext_name,
            behavior: behavior,
        };
    }

    fn parseDefineDirective(
        *_,
        allocator: std.mem.Allocator,
        rest: string,
        span: Span,
    ): void! {
        let p: usize = 0;
        skipSpaces(rest, &p);
        const name_start = p;
        while (p < rest.len && isIdentContinue(rest[p])) {
            p += 1;
        }
        const name = rest[name_start..p];
        if (name.len == 0) {
            try _.errors.append(allocator, PreprocessorError.new(.InvalidDirective, "expected macro name", span));
            return;
        }
        // Function-like macro requires '(' immediately after name (no whitespace)
        if (p < rest.len && rest[p] == '(') {
            p += 1;
            let params = std.ArrayListUnmanaged(string).empty;
            defer params.deinit(allocator);
            while (p < rest.len) {
                skipSpaces(rest, &p);
                if (p < rest.len && rest[p] == ')') {
                    p += 1;
                    break;
                }
                const ps = p;
                while (p < rest.len && isIdentContinue(rest[p])) {
                    p += 1;
                }
                if (p > ps) {
                    try params.append(allocator, rest[ps..p]);
                }
                skipSpaces(rest, &p);
                if (p < rest.len && rest[p] == ',') {
                    p += 1;
                } else if (p < rest.len && rest[p] == ')') {
                    p += 1;
                    break;
                } else {
                    break;
                }
            }
            const body = trimAscii(rest[p..]);
            try _.defineFunction(allocator, name, params.items, body);
        } else {
            const body = trimAscii(rest[p..]);
            try _.defineObject(allocator, name, body);
        }
    }
}

/// Recursive-descent evaluator for `#if` / `#elif` constant integer expressions.
struct PpExprEvaluator {
    pp: *const Preprocessor,
    src: string,
    pos: usize,

    fn skipWs(*_) {
        while (_.pos < _.src.len && (_.src[_.pos] == ' ' || _.src[_.pos] == '\t' || _.src[_.pos] == '\r')) {
            _.pos += 1;
        }
    }

    fn matchStr(*_, s: string): bool {
        _.skipWs();
        if (_.pos + s.len <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + s.len)], s)) {
            _.pos += s.len;
            return true;
        }
        return false;
    }

    fn peekChar(*_): u8 {
        _.skipWs();
        if (_.pos < _.src.len) {
            return _.src[_.pos];
        }
        return 0;
    }

    fn parseLogicalOr(*_): i64 {
        let lhs = _.parseLogicalAnd();
        while (_.matchStr("||")) {
            const rhs = _.parseLogicalAnd();
            lhs = if (lhs != 0 || rhs != 0) 1 else 0;
        }
        return lhs;
    }

    fn parseLogicalAnd(*_): i64 {
        let lhs = _.parseBitOr();
        while (_.matchStr("&&")) {
            const rhs = _.parseBitOr();
            lhs = if (lhs != 0 && rhs != 0) 1 else 0;
        }
        return lhs;
    }

    fn parseBitOr(*_): i64 {
        let lhs = _.parseBitXor();
        while (true) {
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '|' && (_.pos + 1 >= _.src.len || _.src[_.pos + 1] != '|')) {
                _.pos += 1;
                const rhs = _.parseBitXor();
                lhs = lhs | rhs;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseBitXor(*_): i64 {
        let lhs = _.parseBitAnd();
        while (_.matchStr("^")) {
            const rhs = _.parseBitAnd();
            lhs = lhs ^ rhs;
        }
        return lhs;
    }

    fn parseBitAnd(*_): i64 {
        let lhs = _.parseEquality();
        while (true) {
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '&' && (_.pos + 1 >= _.src.len || _.src[_.pos + 1] != '&')) {
                _.pos += 1;
                const rhs = _.parseEquality();
                lhs = lhs & rhs;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseEquality(*_): i64 {
        let lhs = _.parseRelational();
        while (true) {
            if (_.matchStr("==")) {
                const rhs = _.parseRelational();
                lhs = if (lhs == rhs) 1 else 0;
            } else if (_.matchStr("!=")) {
                const rhs = _.parseRelational();
                lhs = if (lhs != rhs) 1 else 0;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseRelational(*_): i64 {
        let lhs = _.parseShift();
        while (true) {
            if (_.matchStr("<=")) {
                const rhs = _.parseShift();
                lhs = if (lhs <= rhs) 1 else 0;
            } else if (_.matchStr(">=")) {
                const rhs = _.parseShift();
                lhs = if (lhs >= rhs) 1 else 0;
            } else {
                _.skipWs();
                if (_.pos < _.src.len && _.src[_.pos] == '<' && (_.pos + 1 >= _.src.len || _.src[_.pos + 1] != '<')) {
                    _.pos += 1;
                    const rhs = _.parseShift();
                    lhs = if (lhs < rhs) 1 else 0;
                } else if (_.pos < _.src.len && _.src[_.pos] == '>' && (_.pos + 1 >= _.src.len || _.src[_.pos + 1] != '>')) {
                    _.pos += 1;
                    const rhs = _.parseShift();
                    lhs = if (lhs > rhs) 1 else 0;
                } else {
                    break;
                }
            }
        }
        return lhs;
    }

    fn parseShift(*_): i64 {
        let lhs = _.parseAdditive();
        while (true) {
            if (_.matchStr("<<")) {
                const rhs = _.parseAdditive();
                const sh: u6 = u6(u64(@bitCast(rhs)) & 63);
                lhs = lhs << sh;
            } else if (_.matchStr(">>")) {
                const rhs = _.parseAdditive();
                const sh: u6 = u6(u64(@bitCast(rhs)) & 63);
                lhs = lhs >> sh;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseAdditive(*_): i64 {
        let lhs = _.parseMultiplicative();
        while (true) {
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '+') {
                _.pos += 1;
                lhs = lhs +% _.parseMultiplicative();
            } else if (_.pos < _.src.len && _.src[_.pos] == '-') {
                _.pos += 1;
                lhs = lhs -% _.parseMultiplicative();
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseMultiplicative(*_): i64 {
        let lhs = _.parseUnary();
        while (true) {
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '*') {
                _.pos += 1;
                lhs = lhs *% _.parseUnary();
            } else if (_.pos < _.src.len && _.src[_.pos] == '/') {
                _.pos += 1;
                const rhs = _.parseUnary();
                lhs = if (rhs != 0) @divTrunc(lhs, rhs) else 0;
            } else if (_.pos < _.src.len && _.src[_.pos] == '%') {
                _.pos += 1;
                const rhs = _.parseUnary();
                lhs = if (rhs != 0) @rem(lhs, rhs) else 0;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseUnary(*_): i64 {
        const ch = _.peekChar();
        if (ch == '!') {
            _.pos += 1;
            return if (_.parseUnary() == 0) 1 else 0;
        }
        if (ch == '~') {
            _.pos += 1;
            return ~_.parseUnary();
        }
        if (ch == '-') {
            _.pos += 1;
            return 0 -% _.parseUnary();
        }
        if (ch == '+') {
            _.pos += 1;
            return _.parseUnary();
        }
        return _.parsePrimary();
    }

    fn parsePrimary(*_): i64 {
        const ch = _.peekChar();
        if (ch == '(') {
            _.pos += 1;
            const val = _.parseLogicalOr();
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ')') {
                _.pos += 1;
            }
            return val;
        }
        if (isDigit(ch)) {
            return _.parseNumber();
        }
        if (isIdentStart(ch)) {
            const start = _.pos;
            while (_.pos < _.src.len && isIdentContinue(_.src[_.pos])) {
                _.pos += 1;
            }
            const ident = _.src[start.._.pos];
            if (std.mem.eql(u8, ident, "defined")) {
                _.skipWs();
                let has_paren = false;
                if (_.pos < _.src.len && _.src[_.pos] == '(') {
                    has_paren = true;
                    _.pos += 1;
                    _.skipWs();
                }
                const m_start = _.pos;
                while (_.pos < _.src.len && isIdentContinue(_.src[_.pos])) {
                    _.pos += 1;
                }
                const m_name = _.src[m_start.._.pos];
                if (has_paren) {
                    _.skipWs();
                    if (_.pos < _.src.len && _.src[_.pos] == ')') {
                        _.pos += 1;
                    }
                }
                return if (_.pp.isDefined(m_name)) 1 else 0;
            }
            if (std.mem.eql(u8, ident, "__VERSION__")) {
                return i64(_.pp.version);
            }
            if (std.mem.eql(u8, ident, "__LINE__")) {
                return i64(_.pp.line_number);
            }
            if (std.mem.eql(u8, ident, "__FILE__")) {
                return i64(_.pp.file_number);
            }
            if (std.mem.eql(u8, ident, "GL_core_profile")) {
                return if (!_.pp.is_es) 1 else 0;
            }
            if (std.mem.eql(u8, ident, "GL_es_profile")) {
                return if (_.pp.is_es) 1 else 0;
            }
            if (std.mem.eql(u8, ident, "GL_SPIRV") || std.mem.eql(u8, ident, "VULKAN")) {
                return 100;
            }
            if (m := _.pp.lookupMacro(ident)) {
                if (!m.is_function_like && m.body.len > 0) {
                    return _.pp.evalConstExpr(m.body);
                }
                return 1;
            }
            return 0;
        }
        return 0;
    }

    fn parseNumber(*_): i64 {
        if (_.pos + 1 < _.src.len && _.src[_.pos] == '0' && (_.src[_.pos + 1] == 'x' || _.src[_.pos + 1] == 'X')) {
            _.pos += 2;
            let val: u64 = 0;
            while (_.pos < _.src.len) {
                if (d := hexDigit(_.src[_.pos])) {
                    val = val *% 16 +% u64(d);
                    _.pos += 1;
                } else {
                    break;
                }
            }
            _.skipIntSuffix();
            return @bitCast(val);
        }
        let val: u64 = 0;
        while (_.pos < _.src.len && isDigit(_.src[_.pos])) {
            val = val *% 10 +% u64(_.src[_.pos] - '0');
            _.pos += 1;
        }
        _.skipIntSuffix();
        return @bitCast(val);
    }

    fn skipIntSuffix(*_) {
        while (_.pos < _.src.len && (_.src[_.pos] == 'u' || _.src[_.pos] == 'U' || _.src[_.pos] == 'l' || _.src[_.pos] == 'L')) {
            _.pos += 1;
        }
    }
}

/// Complete GLSL 450/460 lexer with integrated preprocessor and macro expansion.
pub struct GlslLexer {
    source: string,
    pos: usize = 0,
    at_line_start: bool = true,
    pp: Preprocessor = Preprocessor.init(),
    expansion_depth: u32 = 0,

    pub const MAX_EXPANSION_DEPTH: u32 = 32;

    static fn init(source: string): GlslLexer {
        return GlslLexer{
            source: source,
            pos: 0,
            at_line_start: true,
            pp: Preprocessor.init(),
            expansion_depth: 0,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.pp.deinit(allocator);
    }

    /// Defines an external macro before lexing (from `GlslOptions.defines`).
    fn addDefine(*_, allocator: std.mem.Allocator, name: string, value: string): void! {
        try _.pp.defineObject(allocator, name, value);
    }

    /// Tokenizes the entire GLSL source into an array of `Token`s (ending with `TokenValue.Eof`).
    fn tokenizeAll(*_, allocator: std.mem.Allocator): std.ArrayListUnmanaged(Token)! {
        let tokens = std.ArrayListUnmanaged(Token).empty;
        errdefer tokens.deinit(allocator);
        try _.tokenizeInto(allocator, &tokens);
        if (_.pp.cond_stack.items.len > 0) {
            const unclosed = _.pp.cond_stack.items[_.pp.cond_stack.items.len - 1];
            try _.pp.errors.append(
                allocator,
                PreprocessorError.new(.UnterminatedConditional, "missing #endif", unclosed.span),
            );
        }
        try tokens.append(allocator, Token.eof(_.source.len));
        return tokens;
    }

    fn tokenizeInto(*_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(Token)): void! {
        while (_.pos < _.source.len) {
            const ch = _.source[_.pos];

            // Line continuation backslash + newline
            if (ch == '\\' && _.pos + 1 < _.source.len && (_.source[_.pos + 1] == '\n' || _.source[_.pos + 1] == '\r')) {
                _.pos += 1;
                if (_.pos < _.source.len && _.source[_.pos] == '\r') {
                    _.pos += 1;
                }
                if (_.pos < _.source.len && _.source[_.pos] == '\n') {
                    _.pos += 1;
                    _.pp.line_number += 1;
                }
                continue;
            }

            // Newlines
            if (ch == '\n') {
                _.pos += 1;
                _.at_line_start = true;
                _.pp.line_number += 1;
                continue;
            }
            if (ch == '\r') {
                _.pos += 1;
                if (_.pos < _.source.len && _.source[_.pos] == '\n') {
                    _.pos += 1;
                }
                _.at_line_start = true;
                _.pp.line_number += 1;
                continue;
            }

            // Horizontal whitespace
            if (ch == ' ' || ch == '\t' || ch == 0x0B || ch == 0x0C) {
                _.pos += 1;
                continue;
            }

            // Single-line comment
            if (ch == '/' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '/') {
                _.pos += 2;
                while (_.pos < _.source.len && _.source[_.pos] != '\n') {
                    _.pos += 1;
                }
                continue;
            }

            // Multi-line comment
            if (ch == '/' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '*') {
                const start = _.pos;
                _.pos += 2;
                let closed = false;
                while (_.pos + 1 < _.source.len) {
                    if (_.source[_.pos] == '\n') {
                        _.pp.line_number += 1;
                    }
                    if (_.source[_.pos] == '*' && _.source[_.pos + 1] == '/') {
                        _.pos += 2;
                        closed = true;
                        break;
                    }
                    _.pos += 1;
                }
                if (!closed) {
                    _.pos = _.source.len;
                    try _.pp.errors.append(
                        allocator,
                        PreprocessorError.new(.UnterminatedComment, "unterminated /* comment", Span.fromRange(start, _.pos)),
                    );
                }
                continue;
            }

            // Preprocessor directive at start of logical line
            if (ch == '#' && _.at_line_start) {
                const dir_start = _.pos;
                _.pos += 1;
                const line_start = _.pos;
                let had_comment = false;
                while (_.pos < _.source.len && _.source[_.pos] != '\n' && _.source[_.pos] != '\r') {
                    if (_.source[_.pos] == '/' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '/') {
                        // Stop directive text before trailing line comment
                        const line_end = _.pos;
                        while (_.pos < _.source.len && _.source[_.pos] != '\n') {
                            _.pos += 1;
                        }
                        const span = Span.fromRange(dir_start, line_end);
                        if (tok_val := try _.pp.processDirective(allocator, _.source[line_start..line_end], span)) {
                            try out.append(allocator, Token.new(tok_val, span));
                        }
                        _.at_line_start = true;
                        had_comment = true;
                        break;
                    }
                    _.pos += 1;
                }
                if (!had_comment) {
                    const line_end = _.pos;
                    const span = Span.fromRange(dir_start, line_end);
                    if (tok_val := try _.pp.processDirective(allocator, _.source[line_start..line_end], span)) {
                        try out.append(allocator, Token.new(tok_val, span));
                    }
                }
                continue;
            }

            _.at_line_start = false;

            // Skip inactive preprocessor branches
            if (!_.pp.isActive()) {
                _.pos += 1;
                continue;
            }

            // Identifier or keyword or macro
            if (isIdentStart(ch)) {
                const start = _.pos;
                _.pos += 1;
                while (_.pos < _.source.len && isIdentContinue(_.source[_.pos])) {
                    _.pos += 1;
                }
                const ident = _.source[start.._.pos];
                const span = Span.fromRange(start, _.pos);

                // Check predefined macros
                if (std.mem.eql(u8, ident, "__LINE__")) {
                    try out.append(allocator, Token.new(.IntConstant(Integer.i32Val(u64(_.pp.line_number))), span));
                    continue;
                }
                if (std.mem.eql(u8, ident, "__FILE__")) {
                    try out.append(allocator, Token.new(.IntConstant(Integer.i32Val(u64(_.pp.file_number))), span));
                    continue;
                }
                if (std.mem.eql(u8, ident, "__VERSION__")) {
                    try out.append(allocator, Token.new(.IntConstant(Integer.i32Val(u64(_.pp.version))), span));
                    continue;
                }

                // Check user macro expansion
                if (m := _.pp.lookupMacro(ident)) {
                    if (!m.is_function_like) {
                        if (_.expansion_depth >= GlslLexer.MAX_EXPANSION_DEPTH) {
                            try _.pp.errors.append(
                                allocator,
                                PreprocessorError.new(.MacroRecursionLimit, ident, span),
                            );
                        } else if (m.body.len > 0) {
                            try _.expandMacroBody(allocator, m.body, span, out);
                        }
                        continue;
                    } else {
                        // Function-like macro: only expand if followed by '('
                        let look = _.pos;
                        while (look < _.source.len && (_.source[look] == ' ' || _.source[look] == '\t')) {
                            look += 1;
                        }
                        if (look < _.source.len && _.source[look] == '(') {
                            _.pos = look + 1;
                            const expanded = try _.expandFunctionMacro(allocator, m, span);
                            defer allocator.free(expanded);
                            if (expanded.len > 0) {
                                try _.expandMacroBody(allocator, expanded, span, out);
                            }
                            continue;
                        }
                    }
                }

                const tv = lookupKeywordOrType(ident);
                try out.append(allocator, Token.new(tv, span));
                continue;
            }

            // Number literal (integer or float; also leading '.' followed by digit)
            if (isDigit(ch) || (ch == '.' && _.pos + 1 < _.source.len && isDigit(_.source[_.pos + 1]))) {
                const tok = try _.scanNumber(allocator);
                try out.append(allocator, tok);
                continue;
            }

            // Operators & punctuation
            const op_tok = try _.scanOperator(allocator);
            try out.append(allocator, op_tok);
        }
    }

    fn expandMacroBody(
        *_,
        allocator: std.mem.Allocator,
        body: string,
        origin_span: Span,
        out: *std.ArrayListUnmanaged(Token),
    ): void! {
        let sub = GlslLexer{
            source: body,
            pos: 0,
            at_line_start: false,
            pp: _.pp,
            expansion_depth: _.expansion_depth + 1,
        };
        const before_len = out.items.len;
        try sub.tokenizeInto(allocator, out);
        // Copy back any errors and remap spans to the macro invocation site
        _.pp = sub.pp;
        let i = before_len;
        while (i < out.items.len) {
            out.items[i].meta = origin_span;
            i += 1;
        }
    }

    fn expandFunctionMacro(
        *_,
        allocator: std.mem.Allocator,
        m: *const MacroDef,
        span: Span,
    ): ([]u8)! {
        let args = std.ArrayListUnmanaged(string).empty;
        defer args.deinit(allocator);

        let depth: u32 = 1;
        let arg_start = _.pos;
        while (_.pos < _.source.len && depth > 0) {
            const c = _.source[_.pos];
            if (c == '(') {
                depth += 1;
            } else if (c == ')') {
                depth -= 1;
                if (depth == 0) {
                    const piece = trimAscii(_.source[arg_start.._.pos]);
                    if (piece.len > 0 || args.items.len > 0) {
                        try args.append(allocator, piece);
                    }
                    _.pos += 1;
                    break;
                }
            } else if (c == ',' && depth == 1) {
                try args.append(allocator, trimAscii(_.source[arg_start.._.pos]));
                arg_start = _.pos + 1;
            }
            _.pos += 1;
        }

        if (_.expansion_depth >= GlslLexer.MAX_EXPANSION_DEPTH) {
            try _.pp.errors.append(allocator, PreprocessorError.new(.MacroRecursionLimit, m.name, span));
            return try allocator.alloc(u8, 0);
        }

        // Substitute parameter identifiers in macro body
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        let i: usize = 0;
        while (i < m.body.len) {
            if (isIdentStart(m.body[i])) {
                const s = i;
                i += 1;
                while (i < m.body.len && isIdentContinue(m.body[i])) {
                    i += 1;
                }
                const word = m.body[s..i];
                let replaced = false;
                let pi: usize = 0;
                while (pi < m.params.items.len) {
                    if (std.mem.eql(u8, m.params.items[pi], word)) {
                        if (pi < args.items.len) {
                            try buf.appendSlice(allocator, args.items[pi]);
                        }
                        replaced = true;
                        break;
                    }
                    pi += 1;
                }
                if (!replaced) {
                    try buf.appendSlice(allocator, word);
                }
            } else {
                try buf.append(allocator, m.body[i]);
                i += 1;
            }
        }
        return buf.toOwnedSlice(allocator);
    }

    /// Scans an integer or floating-point literal starting at `_.pos`.
    fn scanNumber(*_, allocator: std.mem.Allocator): Token! {
        const start = _.pos;
        let is_float = false;

        // Hexadecimal integer: 0x... or 0X...
        if (_.source[_.pos] == '0' && _.pos + 1 < _.source.len && (_.source[_.pos + 1] == 'x' || _.source[_.pos + 1] == 'X')) {
            _.pos += 2;
            const digits_start = _.pos;
            let val: u64 = 0;
            while (_.pos < _.source.len) {
                if (d := hexDigit(_.source[_.pos])) {
                    val = val *% 16 +% u64(d);
                    _.pos += 1;
                } else {
                    break;
                }
            }
            if (_.pos == digits_start) {
                try _.pp.errors.append(
                    allocator,
                    PreprocessorError.new(.InvalidNumber, "empty hex literal", Span.fromRange(start, _.pos)),
                );
            }
            const int_lit = _.scanIntSuffix(val);
            return Token.new(.IntConstant(int_lit), Span.fromRange(start, _.pos));
        }

        // Decimal or octal digits before '.' or exponent
        while (_.pos < _.source.len && isDigit(_.source[_.pos])) {
            _.pos += 1;
        }

        // Fractional part
        if (_.pos < _.source.len && _.source[_.pos] == '.') {
            // Do not consume '.' if followed by identifier (e.g., not valid in GLSL anyway, but safe)
            if (_.pos + 1 >= _.source.len || !isIdentStart(_.source[_.pos + 1])) {
                is_float = true;
                _.pos += 1;
                while (_.pos < _.source.len && isDigit(_.source[_.pos])) {
                    _.pos += 1;
                }
            }
        }

        // Exponent part
        if (_.pos < _.source.len && (_.source[_.pos] == 'e' || _.source[_.pos] == 'E')) {
            is_float = true;
            _.pos += 1;
            if (_.pos < _.source.len && (_.source[_.pos] == '+' || _.source[_.pos] == '-')) {
                _.pos += 1;
            }
            while (_.pos < _.source.len && isDigit(_.source[_.pos])) {
                _.pos += 1;
            }
        }

        const num_end = _.pos;

        // Check float suffix even on integer-looking numbers (e.g. `1f`, `1lf`)
        if (_.pos < _.source.len && (_.source[_.pos] == 'f' || _.source[_.pos] == 'F')) {
            is_float = true;
            _.pos += 1;
            const fval = std.fmt.parseFloat(f64, _.source[start..num_end]) catch 0.0;
            return Token.new(.FloatConstant(Float.f32Val(fval)), Span.fromRange(start, _.pos));
        }
        if (_.pos + 1 < _.source.len &&
            (_.source[_.pos] == 'l' || _.source[_.pos] == 'L') &&
            (_.source[_.pos + 1] == 'f' || _.source[_.pos + 1] == 'F'))
        {
            is_float = true;
            _.pos += 2;
            const fval = std.fmt.parseFloat(f64, _.source[start..num_end]) catch 0.0;
            return Token.new(.FloatConstant(Float.f64Val(fval)), Span.fromRange(start, _.pos));
        }
        if (_.pos + 1 < _.source.len &&
            (_.source[_.pos] == 'h' || _.source[_.pos] == 'H') &&
            (_.source[_.pos + 1] == 'f' || _.source[_.pos + 1] == 'F'))
        {
            is_float = true;
            _.pos += 2;
            const fval = std.fmt.parseFloat(f64, _.source[start..num_end]) catch 0.0;
            return Token.new(.FloatConstant(Float.f16Val(fval)), Span.fromRange(start, _.pos));
        }

        if (is_float) {
            const fval = std.fmt.parseFloat(f64, _.source[start..num_end]) catch 0.0;
            return Token.new(.FloatConstant(Float.f32Val(fval)), Span.fromRange(start, _.pos));
        }

        // Integer literal: octal if starts with '0' and has > 1 digit, else decimal
        const raw = _.source[start..num_end];
        let val: u64 = 0;
        if (raw.len > 1 && raw[0] == '0') {
            let k: usize = 1;
            while (k < raw.len) {
                if (raw[k] >= '0' && raw[k] <= '7') {
                    val = val *% 8 +% u64(raw[k] - '0');
                } else {
                    try _.pp.errors.append(
                        allocator,
                        PreprocessorError.new(.InvalidNumber, "invalid octal digit", Span.fromRange(start, num_end)),
                    );
                    break;
                }
                k += 1;
            }
        } else {
            let k: usize = 0;
            while (k < raw.len) {
                val = val *% 10 +% u64(raw[k] - '0');
                k += 1;
            }
        }
        const int_lit = _.scanIntSuffix(val);
        return Token.new(.IntConstant(int_lit), Span.fromRange(start, _.pos));
    }

    fn scanIntSuffix(*_, val: u64): Integer {
        let signed = true;
        let width: u8 = 32;
        if (_.pos < _.source.len && (_.source[_.pos] == 'u' || _.source[_.pos] == 'U')) {
            signed = false;
            _.pos += 1;
        }
        if (_.pos < _.source.len && (_.source[_.pos] == 'l' || _.source[_.pos] == 'L')) {
            width = 64;
            _.pos += 1;
            if (_.pos < _.source.len && (_.source[_.pos] == 'l' || _.source[_.pos] == 'L')) {
                _.pos += 1;
            }
        }
        if (signed && _.pos < _.source.len && (_.source[_.pos] == 'u' || _.source[_.pos] == 'U')) {
            signed = false;
            _.pos += 1;
        }
        return Integer{ value: val, signed: signed, width: width };
    }

    /// Scans a 1-, 2-, or 3-character operator or punctuation token.
    fn scanOperator(*_, allocator: std.mem.Allocator): Token! {
        const start = _.pos;
        const c = _.source[_.pos];
        const c1: u8 = if (_.pos + 1 < _.source.len) _.source[_.pos + 1] else 0;
        const c2: u8 = if (_.pos + 2 < _.source.len) _.source[_.pos + 2] else 0;

        // 3-character operators
        if (c == '<' && c1 == '<' && c2 == '=') {
            _.pos += 3;
            return Token.new(.LeftAssign, Span.fromRange(start, _.pos));
        }
        if (c == '>' && c1 == '>' && c2 == '=') {
            _.pos += 3;
            return Token.new(.RightAssign, Span.fromRange(start, _.pos));
        }

        // 2-character operators
        if (c == '+' && c1 == '+') { _.pos += 2; return Token.new(.Increment, Span.fromRange(start, _.pos)); }
        if (c == '-' && c1 == '-') { _.pos += 2; return Token.new(.Decrement, Span.fromRange(start, _.pos)); }
        if (c == '+' && c1 == '=') { _.pos += 2; return Token.new(.AddAssign, Span.fromRange(start, _.pos)); }
        if (c == '-' && c1 == '=') { _.pos += 2; return Token.new(.SubAssign, Span.fromRange(start, _.pos)); }
        if (c == '*' && c1 == '=') { _.pos += 2; return Token.new(.MulAssign, Span.fromRange(start, _.pos)); }
        if (c == '/' && c1 == '=') { _.pos += 2; return Token.new(.DivAssign, Span.fromRange(start, _.pos)); }
        if (c == '%' && c1 == '=') { _.pos += 2; return Token.new(.ModAssign, Span.fromRange(start, _.pos)); }
        if (c == '&' && c1 == '=') { _.pos += 2; return Token.new(.AndAssign, Span.fromRange(start, _.pos)); }
        if (c == '^' && c1 == '=') { _.pos += 2; return Token.new(.XorAssign, Span.fromRange(start, _.pos)); }
        if (c == '|' && c1 == '=') { _.pos += 2; return Token.new(.OrAssign, Span.fromRange(start, _.pos)); }
        if (c == '<' && c1 == '<') { _.pos += 2; return Token.new(.LeftOp, Span.fromRange(start, _.pos)); }
        if (c == '>' && c1 == '>') { _.pos += 2; return Token.new(.RightOp, Span.fromRange(start, _.pos)); }
        if (c == '<' && c1 == '=') { _.pos += 2; return Token.new(.LessEqualOp, Span.fromRange(start, _.pos)); }
        if (c == '>' && c1 == '=') { _.pos += 2; return Token.new(.GreaterEqualOp, Span.fromRange(start, _.pos)); }
        if (c == '=' && c1 == '=') { _.pos += 2; return Token.new(.EqualOp, Span.fromRange(start, _.pos)); }
        if (c == '!' && c1 == '=') { _.pos += 2; return Token.new(.NotEqualOp, Span.fromRange(start, _.pos)); }
        if (c == '&' && c1 == '&') { _.pos += 2; return Token.new(.AndOp, Span.fromRange(start, _.pos)); }
        if (c == '|' && c1 == '|') { _.pos += 2; return Token.new(.OrOp, Span.fromRange(start, _.pos)); }
        if (c == '^' && c1 == '^') { _.pos += 2; return Token.new(.XorOp, Span.fromRange(start, _.pos)); }

        // 1-character tokens
        _.pos += 1;
        const span = Span.fromRange(start, _.pos);
        return switch (c) {
            '{' => Token.new(.LeftBrace, span),
            '}' => Token.new(.RightBrace, span),
            '(' => Token.new(.LeftParen, span),
            ')' => Token.new(.RightParen, span),
            '[' => Token.new(.LeftBracket, span),
            ']' => Token.new(.RightBracket, span),
            '.' => Token.new(.Dot, span),
            ',' => Token.new(.Comma, span),
            ';' => Token.new(.Semicolon, span),
            ':' => Token.new(.Colon, span),
            '?' => Token.new(.Question, span),
            '+' => Token.new(.Plus, span),
            '-' => Token.new(.Dash, span),
            '*' => Token.new(.Star, span),
            '/' => Token.new(.Slash, span),
            '%' => Token.new(.Percent, span),
            '~' => Token.new(.Tilde, span),
            '!' => Token.new(.Bang, span),
            '&' => Token.new(.Ampersand, span),
            '|' => Token.new(.VerticalBar, span),
            '^' => Token.new(.Caret, span),
            '<' => Token.new(.LeftAngle, span),
            '>' => Token.new(.RightAngle, span),
            '=' => Token.new(.Assign, span),
            else => blk: {
                try _.pp.errors.append(
                    allocator,
                    PreprocessorError.new(.InvalidCharacter, _.source[start.._.pos], span),
                );
                break :blk Token.new(.Identifier(_.source[start.._.pos]), span);
            },
        };
    }
}

/// Maps a GLSL identifier string to its keyword, qualifier, builtin type, or `Identifier` token.
pub fn lookupKeywordOrType(word: string): TokenValue {
    // Boolean literals
    if (std.mem.eql(u8, word, "true")) return .BoolConstant(true);
    if (std.mem.eql(u8, word, "false")) return .BoolConstant(false);

    // Control flow keywords
    if (std.mem.eql(u8, word, "break")) return .Break;
    if (std.mem.eql(u8, word, "continue")) return .Continue;
    if (std.mem.eql(u8, word, "do")) return .Do;
    if (std.mem.eql(u8, word, "for")) return .For;
    if (std.mem.eql(u8, word, "while")) return .While;
    if (std.mem.eql(u8, word, "switch")) return .Switch;
    if (std.mem.eql(u8, word, "case")) return .Case;
    if (std.mem.eql(u8, word, "default")) return .Default;
    if (std.mem.eql(u8, word, "if")) return .If;
    if (std.mem.eql(u8, word, "else")) return .Else;
    if (std.mem.eql(u8, word, "discard")) return .Discard;
    if (std.mem.eql(u8, word, "return")) return .Return;

    // Declaration keywords
    if (std.mem.eql(u8, word, "struct")) return .Struct;
    if (std.mem.eql(u8, word, "layout")) return .Layout;
    if (std.mem.eql(u8, word, "precision")) return .Precision;
    if (std.mem.eql(u8, word, "subroutine")) return .Subroutine;

    // Qualifiers
    if (std.mem.eql(u8, word, "const")) return .Qualifier(.Const);
    if (std.mem.eql(u8, word, "in")) return .Qualifier(.In);
    if (std.mem.eql(u8, word, "out")) return .Qualifier(.Out);
    if (std.mem.eql(u8, word, "inout")) return .Qualifier(.InOut);
    if (std.mem.eql(u8, word, "uniform")) return .Qualifier(.Uniform);
    if (std.mem.eql(u8, word, "buffer")) return .Qualifier(.Buffer);
    if (std.mem.eql(u8, word, "shared")) return .Qualifier(.Shared);
    if (std.mem.eql(u8, word, "attribute")) return .Qualifier(.Attribute);
    if (std.mem.eql(u8, word, "varying")) return .Qualifier(.Varying);
    if (std.mem.eql(u8, word, "patch")) return .Qualifier(.Patch);
    if (std.mem.eql(u8, word, "sample")) return .Qualifier(.Sample);
    if (std.mem.eql(u8, word, "centroid")) return .Qualifier(.Centroid);
    if (std.mem.eql(u8, word, "flat")) return .Qualifier(.Flat);
    if (std.mem.eql(u8, word, "smooth")) return .Qualifier(.Smooth);
    if (std.mem.eql(u8, word, "noperspective")) return .Qualifier(.NoPerspective);
    if (std.mem.eql(u8, word, "invariant")) return .Qualifier(.Invariant);
    if (std.mem.eql(u8, word, "precise")) return .Qualifier(.Precise);
    if (std.mem.eql(u8, word, "coherent")) return .Qualifier(.Coherent);
    if (std.mem.eql(u8, word, "volatile")) return .Qualifier(.Volatile);
    if (std.mem.eql(u8, word, "restrict")) return .Qualifier(.Restrict);
    if (std.mem.eql(u8, word, "readonly")) return .Qualifier(.ReadOnly);
    if (std.mem.eql(u8, word, "writeonly")) return .Qualifier(.WriteOnly);
    if (std.mem.eql(u8, word, "highp")) return .Qualifier(.HighP);
    if (std.mem.eql(u8, word, "mediump")) return .Qualifier(.MediumP);
    if (std.mem.eql(u8, word, "lowp")) return .Qualifier(.LowP);

    // Builtin GLSL types
    if (ty := lookupBuiltinGlslType(word)) {
        return .TypeName(ty);
    }

    return .Identifier(word);
}

/// Resolves any GLSL 450/460 builtin type keyword (scalars, vectors, matrices, samplers, textures, images).
pub fn lookupBuiltinGlslType(word: string): GlslTypeToken? {
    // Void & Scalars
    if (std.mem.eql(u8, word, "void")) return .Void;
    if (std.mem.eql(u8, word, "bool")) return .Scalar(Scalar.BOOL);
    if (std.mem.eql(u8, word, "int")) return .Scalar(Scalar.I32);
    if (std.mem.eql(u8, word, "uint")) return .Scalar(Scalar.U32);
    if (std.mem.eql(u8, word, "float")) return .Scalar(Scalar.F32);
    if (std.mem.eql(u8, word, "double")) return .Scalar(Scalar.F64);
    if (std.mem.eql(u8, word, "float16_t")) return .Scalar(Scalar.F16);
    if (std.mem.eql(u8, word, "int64_t")) return .Scalar(Scalar.I64);
    if (std.mem.eql(u8, word, "uint64_t")) return .Scalar(Scalar.U64);
    if (std.mem.eql(u8, word, "atomic_uint")) return .AtomicUint;

    // Vectors: vec2/3/4, bvec2/3/4, ivec2/3/4, uvec2/3/4, dvec2/3/4, f16vec2/3/4
    if (std.mem.eql(u8, word, "vec2")) return .Vector { size: .Bi, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "vec3")) return .Vector { size: .Tri, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "vec4")) return .Vector { size: .Quad, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "bvec2")) return .Vector { size: .Bi, scalar: Scalar.BOOL };
    if (std.mem.eql(u8, word, "bvec3")) return .Vector { size: .Tri, scalar: Scalar.BOOL };
    if (std.mem.eql(u8, word, "bvec4")) return .Vector { size: .Quad, scalar: Scalar.BOOL };
    if (std.mem.eql(u8, word, "ivec2")) return .Vector { size: .Bi, scalar: Scalar.I32 };
    if (std.mem.eql(u8, word, "ivec3")) return .Vector { size: .Tri, scalar: Scalar.I32 };
    if (std.mem.eql(u8, word, "ivec4")) return .Vector { size: .Quad, scalar: Scalar.I32 };
    if (std.mem.eql(u8, word, "uvec2")) return .Vector { size: .Bi, scalar: Scalar.U32 };
    if (std.mem.eql(u8, word, "uvec3")) return .Vector { size: .Tri, scalar: Scalar.U32 };
    if (std.mem.eql(u8, word, "uvec4")) return .Vector { size: .Quad, scalar: Scalar.U32 };
    if (std.mem.eql(u8, word, "dvec2")) return .Vector { size: .Bi, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dvec3")) return .Vector { size: .Tri, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dvec4")) return .Vector { size: .Quad, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "f16vec2")) return .Vector { size: .Bi, scalar: Scalar.F16 };
    if (std.mem.eql(u8, word, "f16vec3")) return .Vector { size: .Tri, scalar: Scalar.F16 };
    if (std.mem.eql(u8, word, "f16vec4")) return .Vector { size: .Quad, scalar: Scalar.F16 };
    if (std.mem.eql(u8, word, "i64vec2")) return .Vector { size: .Bi, scalar: Scalar.I64 };
    if (std.mem.eql(u8, word, "i64vec3")) return .Vector { size: .Tri, scalar: Scalar.I64 };
    if (std.mem.eql(u8, word, "i64vec4")) return .Vector { size: .Quad, scalar: Scalar.I64 };
    if (std.mem.eql(u8, word, "u64vec2")) return .Vector { size: .Bi, scalar: Scalar.U64 };
    if (std.mem.eql(u8, word, "u64vec3")) return .Vector { size: .Tri, scalar: Scalar.U64 };
    if (std.mem.eql(u8, word, "u64vec4")) return .Vector { size: .Quad, scalar: Scalar.U64 };

    // Float matrices
    if (std.mem.eql(u8, word, "mat2") || std.mem.eql(u8, word, "mat2x2")) return .Matrix { columns: .Bi, rows: .Bi, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "mat2x3")) return .Matrix { columns: .Bi, rows: .Tri, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "mat2x4")) return .Matrix { columns: .Bi, rows: .Quad, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "mat3x2")) return .Matrix { columns: .Tri, rows: .Bi, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "mat3") || std.mem.eql(u8, word, "mat3x3")) return .Matrix { columns: .Tri, rows: .Tri, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "mat3x4")) return .Matrix { columns: .Tri, rows: .Quad, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "mat4x2")) return .Matrix { columns: .Quad, rows: .Bi, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "mat4x3")) return .Matrix { columns: .Quad, rows: .Tri, scalar: Scalar.F32 };
    if (std.mem.eql(u8, word, "mat4") || std.mem.eql(u8, word, "mat4x4")) return .Matrix { columns: .Quad, rows: .Quad, scalar: Scalar.F32 };

    // Double matrices
    if (std.mem.eql(u8, word, "dmat2") || std.mem.eql(u8, word, "dmat2x2")) return .Matrix { columns: .Bi, rows: .Bi, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dmat2x3")) return .Matrix { columns: .Bi, rows: .Tri, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dmat2x4")) return .Matrix { columns: .Bi, rows: .Quad, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dmat3x2")) return .Matrix { columns: .Tri, rows: .Bi, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dmat3") || std.mem.eql(u8, word, "dmat3x3")) return .Matrix { columns: .Tri, rows: .Tri, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dmat3x4")) return .Matrix { columns: .Tri, rows: .Quad, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dmat4x2")) return .Matrix { columns: .Quad, rows: .Bi, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dmat4x3")) return .Matrix { columns: .Quad, rows: .Tri, scalar: Scalar.F64 };
    if (std.mem.eql(u8, word, "dmat4") || std.mem.eql(u8, word, "dmat4x4")) return .Matrix { columns: .Quad, rows: .Quad, scalar: Scalar.F64 };

    // Samplers (Vulkan GLSL separate samplers)
    if (std.mem.eql(u8, word, "sampler")) return .Sampler { comparison: false };
    if (std.mem.eql(u8, word, "samplerShadow")) return .Sampler { comparison: true };

    // Separate textures (Vulkan GLSL `texture*`, `itexture*`, `utexture*`)
    if (tex := lookupTextureOrImageType(word)) {
        return tex;
    }

    return null;
}

/// Resolves GLSL texture, combined sampler, storage image, and subpassInput type names.
fn lookupTextureOrImageType(word: string): GlslTypeToken? {
    if (word.len < 6) {
        return null;
    }

    // Determine optional scalar kind prefix ('i' = Sint, 'u' = Uint, none = Float)
    let kind: ScalarKind = .Float;
    let rest = word;
    if (word[0] == 'i' && word.len > 6 && (word[1] == 't' || word[1] == 's' || word[1] == 'i')) {
        kind = .Sint;
        rest = word[1..];
    } else if (word[0] == 'u' && word.len > 6 && (word[1] == 't' || word[1] == 's' || word[1] == 'i')) {
        kind = .Uint;
        rest = word[1..];
    }

    // Separate texture types: texture1D, texture2D, texture3D, textureCube, texture2DMS, *Array
    if (std.mem.startsWith(u8, rest, "texture")) {
        const suffix = rest[7..];
        if (parsed := parseImageDimSuffix(suffix)) {
            return .Image {
                dim: parsed.dim,
                arrayed: parsed.arrayed,
                class: .Sampled { kind: kind, multi: parsed.multi },
            };
        }
        return null;
    }

    // Combined image-sampler types: sampler1D, sampler2D, sampler2DShadow, samplerCubeArrayShadow, ...
    if (std.mem.startsWith(u8, rest, "sampler")) {
        const suffix = rest[7..];
        if (suffix.len == 0) {
            return null;
        }
        let is_shadow = false;
        let dim_part = suffix;
        if (std.mem.endsWith(u8, suffix, "Shadow")) {
            is_shadow = true;
            dim_part = suffix[0..(suffix.len - 6)];
        }
        if (parsed := parseImageDimSuffix(dim_part)) {
            return .CombinedSampler {
                dim: parsed.dim,
                arrayed: parsed.arrayed,
                multi: parsed.multi,
                shadow: is_shadow,
                kind: kind,
            };
        }
        return null;
    }

    // Storage image types: image1D, image2D, image3D, imageCube, image2DArray, ...
    if (std.mem.startsWith(u8, rest, "image")) {
        const suffix = rest[5..];
        if (parsed := parseImageDimSuffix(suffix)) {
            const default_fmt: StorageFormat = switch (kind) {
                .Sint => .Rgba32Sint,
                .Uint => .Rgba32Uint,
                else => .Rgba32Float,
            };
            return .Image {
                dim: parsed.dim,
                arrayed: parsed.arrayed,
                class: .Storage {
                    format: default_fmt,
                    access: StorageAccess.LOAD_STORE,
                },
            };
        }
        return null;
    }

    // Subpass input types
    if (std.mem.eql(u8, rest, "subpassInput")) {
        return .SubpassInput { multi: false, kind: kind };
    }
    if (std.mem.eql(u8, rest, "subpassInputMS")) {
        return .SubpassInput { multi: true, kind: kind };
    }

    return null;
}

struct ImageDimSuffix {
    dim: ImageDimension,
    arrayed: bool,
    multi: bool,
}

fn parseImageDimSuffix(suffix: string): ImageDimSuffix? {
    if (std.mem.eql(u8, suffix, "1D")) return ImageDimSuffix{ dim: .D1, arrayed: false, multi: false };
    if (std.mem.eql(u8, suffix, "1DArray")) return ImageDimSuffix{ dim: .D1, arrayed: true, multi: false };
    if (std.mem.eql(u8, suffix, "2D")) return ImageDimSuffix{ dim: .D2, arrayed: false, multi: false };
    if (std.mem.eql(u8, suffix, "2DArray")) return ImageDimSuffix{ dim: .D2, arrayed: true, multi: false };
    if (std.mem.eql(u8, suffix, "2DMS")) return ImageDimSuffix{ dim: .D2, arrayed: false, multi: true };
    if (std.mem.eql(u8, suffix, "2DMSArray")) return ImageDimSuffix{ dim: .D2, arrayed: true, multi: true };
    if (std.mem.eql(u8, suffix, "3D")) return ImageDimSuffix{ dim: .D3, arrayed: false, multi: false };
    if (std.mem.eql(u8, suffix, "Cube")) return ImageDimSuffix{ dim: .Cube, arrayed: false, multi: false };
    if (std.mem.eql(u8, suffix, "CubeArray")) return ImageDimSuffix{ dim: .Cube, arrayed: true, multi: false };
    return null;
}

// ============================================================================
// ASCII character & string helpers
// ============================================================================

pub fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

pub fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) || isDigit(c);
}

pub fn isDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

pub fn hexDigit(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn trimAscii(s: string): string {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        end -= 1;
    }
    return s[start..end];
}

fn skipSpaces(s: string, pos: *usize) {
    while (pos.* < s.len && (s[pos.*] == ' ' || s[pos.*] == '\t')) {
        pos.* += 1;
    }
}

fn readFirstIdent(s: string): string {
    let p: usize = 0;
    skipSpaces(s, &p);
    const start = p;
    while (p < s.len && isIdentContinue(s[p])) {
        p += 1;
    }
    return s[start..p];
}

fn parseDecU64(s: string, pos: *usize): u64? {
    skipSpaces(s, pos);
    const start = pos.*;
    let val: u64 = 0;
    while (pos.* < s.len && isDigit(s[pos.*])) {
        val = val *% 10 +% u64(s[pos.*] - '0');
        pos.* += 1;
    }
    if (pos.* == start) {
        return null;
    }
    return val;
}
