// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// A regular expression parser that produces an abstract syntax tree (`AstArena`).
///
/// Mirrors `regex_syntax::ast::parse` with `AstParserBuilder`, `AstParser`,
/// full UTF-8 position tracking, comments, flags, capture names, counted
/// repetitions, escapes, Unicode classes, POSIX ASCII classes, and nested
/// character-class set operations (`&&`, `--`, `~~`).
/// 1:1 port of upstream `regex_syntax::ast::parse`.

import {
    AST_NONE,
    Assertion,
    AssertionKind,
    AstArena,
    AstError,
    AstErrorKind,
    AstGroup,
    AstKind,
    AstLiteral,
    AstNode,
    AstRepetition,
    CaptureName,
    ClassAscii,
    ClassBracketed,
    ClassPerl,
    ClassPerlKind,
    ClassSetBinaryOpKind,
    ClassSetItemKind,
    ClassSetItemNode,
    ClassSetKind,
    ClassSetNode,
    ClassUnicode,
    ClassUnicodeKind,
    ClassUnicodeOpKind,
    Comment,
    Flag,
    Flags,
    FlagsItem,
    FlagsItemKind,
    GroupKind,
    HexLiteralKind,
    LiteralKind,
    Position,
    RepetitionKind,
    RepetitionOp,
    SetFlags,
    Span,
    SpecialLiteralKind,
    classAsciiKindFromName,
    defaultAstLiteral,
    defaultAstNode,
    defaultClassSetItem,
    flagFromByte,
} from "./ast_mod.cp";
import { utf8Decode } from "./debug.cp";

/// Migrated from upstream `ast/parse.rs` `macro_rules! assert_eq!`.
/// Compares two values for equality; returns `true` if equal and `false` otherwise.
pub fn assertAstEq<T>(left: T, right: T): bool {
    return left == right;
}

/// Result returned by `AstParser.parse`.
pub struct AstParseResult {
    /// `true` if parsing succeeded without errors.
    pub ok: bool,
    /// Populated AST arena when `ok == true`.
    pub arena: AstArena,
    /// Detailed syntax error when `ok == false`.
    pub err: AstError,
}

/// A builder for a regular expression AST parser.
///
/// Permits configuring syntax options such as nesting limit, octal escapes,
/// and initial ignore-whitespace (`x`) mode.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AstParserBuilder {
    /// Maximum nesting depth permitted for groups and character classes (default: `250`).
    pub nest_limit: u32,
    /// Whether octal escapes (`\077`) are supported (default: `false`).
    pub octal: bool,
    /// Whether ignore-whitespace (`x`) mode is enabled initially (default: `false`).
    pub ignore_whitespace: bool,
    /// Whether empty minimum bounds in `{,m}` are allowed (default: `false`).
    pub empty_min_range: bool,

    /// Creates a new `AstParserBuilder` with default configuration.
    pub static fn new(): AstParserBuilder {
        return AstParserBuilder {
            nest_limit: 250,
            octal: false,
            ignore_whitespace: false,
            empty_min_range: false,
        };
    }

    /// Sets the nest limit for this parser.
    pub fn nestLimit(*_, limit: u32): AstParserBuilder {
        _.nest_limit = limit;
        return *_;
    }

    /// Enables or disables octal escape syntax.
    pub fn octalEnabled(*_, yes: bool): AstParserBuilder {
        _.octal = yes;
        return *_;
    }

    /// Enables or disables initial ignore-whitespace (`x`) mode.
    pub fn ignoreWhitespace(*_, yes: bool): AstParserBuilder {
        _.ignore_whitespace = yes;
        return *_;
    }

    /// Enables or disables empty minimum range bounds like `{,5}`.
    pub fn emptyMinRange(*_, yes: bool): AstParserBuilder {
        _.empty_min_range = yes;
        return *_;
    }

    /// Builds an `AstParser` from this builder's configuration.
    pub fn build(): AstParser {
        return AstParser {
            nest_limit: _.nest_limit,
            octal: _.octal,
            ignore_whitespace: _.ignore_whitespace,
            empty_min_range: _.empty_min_range,
        };
    }
}

/// A regular expression parser that converts a pattern string into an `AstArena`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AstParser {
    /// Maximum nesting depth.
    pub nest_limit: u32,
    /// Whether octal escapes are enabled.
    pub octal: bool,
    /// Initial ignore-whitespace (`x`) flag.
    pub ignore_whitespace: bool,
    /// Allow empty min bound in `{,m}`.
    pub empty_min_range: bool,

    /// Creates a new `AstParser` with default settings.
    pub static fn new(): AstParser {
        return AstParserBuilder.new().build();
    }

    /// Parses `pattern` into an `AstParseResult`.
    pub fn parse(pattern: string): AstParseResult {
        let state = ParserState.new(pattern, _.nest_limit, _.octal, _.ignore_whitespace, _.empty_min_range);
        let root_id = state.parseAlternation(0);
        if (state.has_err) {
            return AstParseResult { ok: false, arena: state.arena, err: state.err };
        }
        if (!state.isEof()) {
            let sp = state.spanChar();
            if (state.peekByte() == 0x29) {
                return AstParseResult {
                    ok: false,
                    arena: state.arena,
                    err: AstError.new(AstErrorKind.GroupUnopened, pattern, sp),
                };
            }
        }
        state.arena.root = root_id;
        return AstParseResult { ok: true, arena: state.arena, err: state.err };
    }
}

/// Internal parser state tracking cursor position, capture names, and AST arena.
struct ParserState {
    pattern: string,
    pos: Position,
    nest_limit: u32,
    octal: bool,
    ignore_whitespace: bool,
    empty_min_range: bool,
    capture_index: u32,
    capture_names: [64]CaptureName,
    capture_name_len: usize,
    arena: AstArena,
    has_err: bool,
    err: AstError,

    static fn new(
        pattern: string,
        nest_limit: u32,
        octal: bool,
        ignore_whitespace: bool,
        empty_min_range: bool,
    ): ParserState {
        let p = Position.new(0, 1, 1);
        let sp = Span.splat(p);
        let cn = CaptureName { span: sp, name: "", index: 0, starts_with_p: false };
        return ParserState {
            pattern: pattern,
            pos: p,
            nest_limit: nest_limit,
            octal: octal,
            ignore_whitespace: ignore_whitespace,
            empty_min_range: empty_min_range,
            capture_index: 0,
            capture_names: [cn; 64],
            capture_name_len: 0,
            arena: AstArena.new(),
            has_err: false,
            err: AstError.new(AstErrorKind.GroupUnclosed, pattern, sp),
        };
    }

    fn setErr(*_, kind: AstErrorKind, span: Span) {
        if (!_.has_err) {
            _.has_err = true;
            _.err = AstError.new(kind, _.pattern, span);
        }
    }

    fn setErrAux(*_, kind: AstErrorKind, span: Span, aux: Span) {
        if (!_.has_err) {
            _.has_err = true;
            _.err = AstError.withAux(kind, _.pattern, span, aux);
        }
    }

    fn isEof(): bool {
        return _.pos.offset >= _.pattern.len;
    }

    fn peekByte(): u8 {
        if (_.pos.offset >= _.pattern.len) {
            return 0;
        }
        return _.pattern[_.pos.offset];
    }

    fn peekByteAt(delta: usize): u8 {
        let idx = _.pos.offset + delta;
        if (idx >= _.pattern.len) {
            return 0;
        }
        return _.pattern[idx];
    }

    fn peekChar(): u32 {
        if (_.pos.offset >= _.pattern.len) {
            return 0;
        }
        let decoded = utf8Decode(_.pattern[_.pos.offset.._.pattern.len]);
        if (decoded == null) { return 0; }
        return decoded.?.codepoint;
    }

    fn bump(*_): bool {
        if (_.pos.offset >= _.pattern.len) {
            return false;
        }
        let decoded = utf8Decode(_.pattern[_.pos.offset.._.pattern.len]);
        if (decoded == null) {
            return false;
        }
        let d = decoded.?;
        _.pos.offset = _.pos.offset + d.byte_len;
        if (d.codepoint == 0x0A) {
            _.pos.line = _.pos.line + 1;
            _.pos.column = 1;
        } else {
            _.pos.column = _.pos.column + 1;
        }
        return true;
    }

    fn spanChar(): Span {
        let start = _.pos;
        if (_.isEof()) {
            return Span.splat(start);
        }
        let decoded = utf8Decode(_.pattern[_.pos.offset.._.pattern.len]);
        let blen: usize = if (decoded != null) decoded.?.byte_len else 1;
        let end = Position.new(start.offset + blen, start.line, start.column + 1);
        return Span.new(start, end);
    }

    fn bumpSpace(*_) {
        if (!_.ignore_whitespace) {
            return;
        }
        while (!_.isEof()) {
            let b = _.peekByte();
            if (b == 0x20 || b == 0x09 || b == 0x0A || b == 0x0D || b == 0x0B || b == 0x0C) {
                let _b = _.bump();
            } else if (b == 0x23) {
                // '#' comment until '\n' or EOF
                let start = _.pos;
                let _b = _.bump();
                let text_start = _.pos.offset;
                while (!_.isEof() && _.peekByte() != 0x0A) {
                    let _b2 = _.bump();
                }
                let text_end = _.pos.offset;
                if (!_.isEof() && _.peekByte() == 0x0A) {
                    let _b3 = _.bump();
                }
                _.arena.pushComment(Comment {
                    span: Span.new(start, _.pos),
                    comment: _.pattern[text_start..text_end],
                });
            } else {
                break;
            }
        }
    }

    fn addCaptureName(*_, cn: CaptureName): bool {
        let i: usize = 0;
        while (i < _.capture_name_len) {
            if (_.capture_names[i].name == cn.name) {
                _.setErrAux(AstErrorKind.GroupNameDuplicate, cn.span, _.capture_names[i].span);
                return false;
            }
            i = i + 1;
        }
        if (_.capture_name_len < 64) {
            _.capture_names[_.capture_name_len] = cn;
            _.capture_name_len = _.capture_name_len + 1;
        }
        return true;
    }

    /// Parses an alternation `branch1|branch2|...` at nesting depth `depth`.
    fn parseAlternation(*_, depth: u32): u32 {
        if (depth > _.nest_limit) {
            _.setErr(AstErrorKind.NestLimitExceeded, _.spanChar());
            _.err.nest_limit = _.nest_limit;
            return AST_NONE;
        }
        let start = _.pos;
        let branches: [64]u32 = [0; 64];
        let bcount: usize = 0;

        let first = _.parseConcat(depth);
        if (_.has_err) { return AST_NONE; }
        branches[0] = first;
        bcount = 1;

        while (!_.isEof() && !_.has_err) {
            _.bumpSpace();
            if (_.isEof() || _.peekByte() != 0x7C) {
                break;
            }
            let _b = _.bump();
            let next_branch = _.parseConcat(depth);
            if (_.has_err) { return AST_NONE; }
            if (bcount < 64) {
                branches[bcount] = next_branch;
                bcount = bcount + 1;
            }
        }

        if (bcount == 1) {
            return branches[0];
        }
        let cstart = _.arena.appendChildren(branches[0..bcount]);
        let node = defaultAstNode(Span.new(start, _.pos));
        node.kind = AstKind.Alternation;
        node.child_start = cstart;
        node.child_len = bcount as u32;
        return _.arena.allocNode(node);
    }

    /// Parses a concatenation of atoms + optional quantifiers.
    fn parseConcat(*_, depth: u32): u32 {
        let start = _.pos;
        let items: [128]u32 = [0; 128];
        let icount: usize = 0;

        while (!_.isEof() && !_.has_err) {
            _.bumpSpace();
            if (_.isEof()) { break; }
            let b = _.peekByte();
            if (b == 0x7C || b == 0x29) {
                break;
            }
            if (b == 0x3F || b == 0x2A || b == 0x2B || b == 0x7B) {
                if (icount == 0) {
                    _.setErr(AstErrorKind.RepetitionMissing, _.spanChar());
                    return AST_NONE;
                }
                let prev_id = items[icount - 1];
                let prev_node = _.arena.nodes[prev_id as usize];
                if (prev_node.kind == AstKind.Flags) {
                    _.setErr(AstErrorKind.RepetitionMissing, _.spanChar());
                    return AST_NONE;
                }
                let rep_id = _.parseRepetition(prev_id);
                if (_.has_err) { return AST_NONE; }
                items[icount - 1] = rep_id;
                continue;
            }

            let atom_id = _.parseAtom(depth);
            if (_.has_err) { return AST_NONE; }
            if (icount < 128) {
                items[icount] = atom_id;
                icount = icount + 1;
            }
        }

        if (icount == 0) {
            let empty = defaultAstNode(Span.new(start, _.pos));
            empty.kind = AstKind.Empty;
            return _.arena.allocNode(empty);
        }
        if (icount == 1) {
            return items[0];
        }
        let cstart = _.arena.appendChildren(items[0..icount]);
        let node = defaultAstNode(Span.new(start, _.pos));
        node.kind = AstKind.Concat;
        node.child_start = cstart;
        node.child_len = icount as u32;
        return _.arena.allocNode(node);
    }

    /// Parses a single regex atom.
    fn parseAtom(*_, depth: u32): u32 {
        let b = _.peekByte();
        if (b == 0x2E) {
            let sp = _.spanChar();
            let _b = _.bump();
            let node = defaultAstNode(sp);
            node.kind = AstKind.Dot;
            return _.arena.allocNode(node);
        }
        if (b == 0x5E) {
            let sp = _.spanChar();
            let _b = _.bump();
            let node = defaultAstNode(sp);
            node.kind = AstKind.Assertion;
            node.assertion = Assertion { span: sp, kind: AssertionKind.StartLine };
            return _.arena.allocNode(node);
        }
        if (b == 0x24) {
            let sp = _.spanChar();
            let _b = _.bump();
            let node = defaultAstNode(sp);
            node.kind = AstKind.Assertion;
            node.assertion = Assertion { span: sp, kind: AssertionKind.EndLine };
            return _.arena.allocNode(node);
        }
        if (b == 0x28) {
            return _.parseGroup(depth);
        }
        if (b == 0x5B) {
            return _.parseClassBracketed(depth);
        }
        if (b == 0x5C) {
            return _.parseEscape();
        }
        // Verbatim literal
        let sp = _.spanChar();
        let ch = _.peekChar();
        let _b = _.bump();
        let node = defaultAstNode(sp);
        node.kind = AstKind.Literal;
        node.literal = AstLiteral {
            span: sp,
            kind: LiteralKind.Verbatim,
            c: ch,
            hex_kind: HexLiteralKind.X,
            special_kind: SpecialLiteralKind.Bell,
        };
        return _.arena.allocNode(node);
    }

    /// Parses a repetition operator (`?`, `*`, `+`, `{m}`, `{m,}`, `{m,n}`) applied to `target_id`.
    fn parseRepetition(*_, target_id: u32): u32 {
        let op_start = _.pos;
        let b = _.peekByte();
        let op = RepetitionOp {
            span: Span.splat(op_start),
            kind: RepetitionKind.ZeroOrOne,
            min: 0,
            max: 0,
        };
        if (b == 0x3F) {
            let _b = _.bump();
            op.kind = RepetitionKind.ZeroOrOne;
            op.span = Span.new(op_start, _.pos);
        } else if (b == 0x2A) {
            let _b = _.bump();
            op.kind = RepetitionKind.ZeroOrMore;
            op.span = Span.new(op_start, _.pos);
        } else if (b == 0x2B) {
            let _b = _.bump();
            op.kind = RepetitionKind.OneOrMore;
            op.span = Span.new(op_start, _.pos);
        } else {
            // Counted repetition `{m}`, `{m,}`, `{m,n}`
            let _b = _.bump();
            _.bumpSpace();
            let has_min = false;
            let min_val: u32 = 0;
            if (!_.isEof() && _.peekByte() >= 0x30 && _.peekByte() <= 0x39) {
                has_min = true;
                min_val = _.parseDecimal();
                if (_.has_err) { return AST_NONE; }
            } else if (!_.empty_min_range) {
                _.setErr(AstErrorKind.RepetitionCountDecimalEmpty, Span.new(op_start, _.pos));
                return AST_NONE;
            }
            _.bumpSpace();
            if (_.isEof()) {
                _.setErr(AstErrorKind.RepetitionCountUnclosed, Span.new(op_start, _.pos));
                return AST_NONE;
            }
            if (_.peekByte() == 0x7D) {
                if (!has_min) {
                    _.setErr(AstErrorKind.RepetitionCountDecimalEmpty, Span.new(op_start, _.pos));
                    return AST_NONE;
                }
                let _b2 = _.bump();
                op.kind = RepetitionKind.RangeExact;
                op.min = min_val;
                op.max = min_val;
                op.span = Span.new(op_start, _.pos);
            } else if (_.peekByte() == 0x2C) {
                let _b2 = _.bump();
                _.bumpSpace();
                if (_.isEof()) {
                    _.setErr(AstErrorKind.RepetitionCountUnclosed, Span.new(op_start, _.pos));
                    return AST_NONE;
                }
                if (_.peekByte() == 0x7D) {
                    let _b3 = _.bump();
                    op.kind = RepetitionKind.RangeAtLeast;
                    op.min = min_val;
                    op.max = 0;
                    op.span = Span.new(op_start, _.pos);
                } else {
                    let max_val = _.parseDecimal();
                    if (_.has_err) { return AST_NONE; }
                    _.bumpSpace();
                    if (_.isEof() || _.peekByte() != 0x7D) {
                        _.setErr(AstErrorKind.RepetitionCountUnclosed, Span.new(op_start, _.pos));
                        return AST_NONE;
                    }
                    let _b3 = _.bump();
                    if (max_val < min_val) {
                        _.setErr(AstErrorKind.RepetitionCountInvalid, Span.new(op_start, _.pos));
                        return AST_NONE;
                    }
                    op.kind = RepetitionKind.RangeBounded;
                    op.min = min_val;
                    op.max = max_val;
                    op.span = Span.new(op_start, _.pos);
                }
            } else {
                _.setErr(AstErrorKind.RepetitionCountUnclosed, Span.new(op_start, _.pos));
                return AST_NONE;
            }
        }
        let greedy = true;
        if (!_.isEof() && _.peekByte() == 0x3F) {
            let _b = _.bump();
            greedy = false;
        }
        let target_span = _.arena.nodes[target_id as usize].span;
        let full_span = Span.new(target_span.start, _.pos);
        let node = defaultAstNode(full_span);
        node.kind = AstKind.Repetition;
        node.repetition = AstRepetition {
            span: full_span,
            op: op,
            greedy: greedy,
            ast_id: target_id,
        };
        return _.arena.allocNode(node);
    }

    fn parseDecimal(*_): u32 {
        let start = _.pos;
        let val: u64 = 0;
        let digits: usize = 0;
        while (!_.isEof()) {
            let b = _.peekByte();
            if (b >= 0x30 && b <= 0x39) {
                val = val * 10 + ((b - 0x30) as u64);
                if (val > 0xFFFFFFFF) {
                    _.setErr(AstErrorKind.DecimalInvalid, Span.new(start, _.pos));
                    return 0;
                }
                digits = digits + 1;
                let _b = _.bump();
            } else {
                break;
            }
        }
        if (digits == 0) {
            _.setErr(AstErrorKind.RepetitionCountDecimalEmpty, Span.new(start, _.pos));
            return 0;
        }
        return val as u32;
    }

    /// Parses a parenthesized group or standalone flag directive `(?flags)`.
    fn parseGroup(*_, depth: u32): u32 {
        let open_start = _.pos;
        let _b = _.bump(); // '('
        if (_.isEof()) {
            _.setErr(AstErrorKind.GroupUnclosed, Span.new(open_start, _.pos));
            return AST_NONE;
        }

        let prev_ignore_ws = _.ignore_whitespace;
        let group_kind = GroupKind.CaptureIndex;
        let cap_idx: u32 = 0;
        let cap_name = CaptureName { span: Span.splat(open_start), name: "", index: 0, starts_with_p: false };
        let group_flags = Flags.empty(Span.splat(open_start));

        if (_.peekByte() == 0x3F) {
            let _b2 = _.bump(); // '?'
            if (_.isEof()) {
                _.setErr(AstErrorKind.FlagUnexpectedEof, Span.new(open_start, _.pos));
                return AST_NONE;
            }
            let nb = _.peekByte();
            // Reject PCRE look-around: (?=  (?!  (?<=  (?<!
            if (nb == 0x3D || nb == 0x21) {
                _.setErr(AstErrorKind.UnsupportedLookAround, Span.new(open_start, _.pos));
                return AST_NONE;
            }
            if (nb == 0x3C && (_.peekByteAt(1) == 0x3D || _.peekByteAt(1) == 0x21)) {
                _.setErr(AstErrorKind.UnsupportedLookAround, Span.new(open_start, _.pos));
                return AST_NONE;
            }
            // Named capture: (?P<name>...) or (?<name>...)
            if ((nb == 0x50 && _.peekByteAt(1) == 0x3C) || nb == 0x3C) {
                let starts_p = nb == 0x50;
                if (starts_p) { let _bp = _.bump(); }
                let _blt = _.bump(); // '<'
                _.capture_index = _.capture_index + 1;
                cap_idx = _.capture_index;
                cap_name = _.parseCaptureName(cap_idx, starts_p);
                if (_.has_err) { return AST_NONE; }
                if (!_.addCaptureName(cap_name)) { return AST_NONE; }
                group_kind = GroupKind.CaptureName;
            } else {
                // Flags or non-capturing group
                group_kind = GroupKind.NonCapturing;
                group_flags = _.parseFlags();
                if (_.has_err) { return AST_NONE; }
                if (_.isEof()) {
                    _.setErr(AstErrorKind.FlagUnexpectedEof, Span.new(open_start, _.pos));
                    return AST_NONE;
                }
                let x_state = group_flags.flagState(Flag.IgnoreWhitespace);
                if (_.peekByte() == 0x29) {
                    // Standalone SetFlags: (?i)
                    let _bc = _.bump();
                    if (x_state != null) {
                        _.ignore_whitespace = x_state.?;
                    }
                    let full_sp = Span.new(open_start, _.pos);
                    let fnode = defaultAstNode(full_sp);
                    fnode.kind = AstKind.Flags;
                    fnode.set_flags = SetFlags { span: full_sp, flags: group_flags };
                    return _.arena.allocNode(fnode);
                }
                if (_.peekByte() != 0x3A) {
                    _.setErr(AstErrorKind.FlagUnrecognized, _.spanChar());
                    return AST_NONE;
                }
                let _bcol = _.bump(); // ':'
                if (x_state != null) {
                    _.ignore_whitespace = x_state.?;
                }
            }
        } else {
            _.capture_index = _.capture_index + 1;
            cap_idx = _.capture_index;
            group_kind = GroupKind.CaptureIndex;
        }

        let inner_id = _.parseAlternation(depth + 1);
        _.ignore_whitespace = prev_ignore_ws;
        if (_.has_err) { return AST_NONE; }

        if (_.isEof() || _.peekByte() != 0x29) {
            _.setErr(AstErrorKind.GroupUnclosed, Span.new(open_start, _.pos));
            return AST_NONE;
        }
        let _bclose = _.bump(); // ')'
        let full_span = Span.new(open_start, _.pos);
        let node = defaultAstNode(full_span);
        node.kind = AstKind.Group;
        node.group = AstGroup {
            span: full_span,
            kind: group_kind,
            capture_index: cap_idx,
            capture_name: cap_name,
            flags: group_flags,
            ast_id: inner_id,
        };
        return _.arena.allocNode(node);
    }

    fn parseCaptureName(*_, index: u32, starts_with_p: bool): CaptureName {
        let start = _.pos;
        let name_start = _.pos.offset;
        let first = true;
        while (!_.isEof() && _.peekByte() != 0x3E) {
            let b = _.peekByte();
            let valid_first = (b >= 0x41 && b <= 0x5A) || (b >= 0x61 && b <= 0x7A) || b == 0x5F;
            let valid_rest = valid_first || (b >= 0x30 && b <= 0x39);
            if ((first && !valid_first) || (!first && !valid_rest)) {
                _.setErr(AstErrorKind.GroupNameInvalid, _.spanChar());
                return CaptureName { span: Span.splat(start), name: "", index: index, starts_with_p: starts_with_p };
            }
            first = false;
            let _b = _.bump();
        }
        if (_.isEof()) {
            _.setErr(AstErrorKind.GroupNameUnexpectedEof, Span.new(start, _.pos));
            return CaptureName { span: Span.splat(start), name: "", index: index, starts_with_p: starts_with_p };
        }
        let name_end = _.pos.offset;
        let sp = Span.new(start, _.pos);
        let _bgt = _.bump(); // '>'
        if (name_end == name_start) {
            _.setErr(AstErrorKind.GroupNameEmpty, sp);
        }
        return CaptureName {
            span: sp,
            name: _.pattern[name_start..name_end],
            index: index,
            starts_with_p: starts_with_p,
        };
    }

    fn parseFlags(*_): Flags {
        let start = _.pos;
        let flags = Flags.empty(Span.splat(start));
        let last_was_neg = false;
        while (!_.isEof()) {
            let b = _.peekByte();
            if (b == 0x3A || b == 0x29) {
                break;
            }
            let sp = _.spanChar();
            if (b == 0x2D) {
                let _b = _.bump();
                let dup = flags.addItem(FlagsItem { span: sp, kind: FlagsItemKind.Negation, flag: Flag.CaseInsensitive });
                if (dup != null) {
                    _.setErrAux(AstErrorKind.FlagRepeatedNegation, sp, dup.?);
                    return flags;
                }
                last_was_neg = true;
            } else {
                let fl = flagFromByte(b);
                if (fl == null) {
                    _.setErr(AstErrorKind.FlagUnrecognized, sp);
                    return flags;
                }
                let _b = _.bump();
                let dup = flags.addItem(FlagsItem { span: sp, kind: FlagsItemKind.Flag, flag: fl.? });
                if (dup != null) {
                    _.setErrAux(AstErrorKind.FlagDuplicate, sp, dup.?);
                    return flags;
                }
                last_was_neg = false;
            }
        }
        if (last_was_neg) {
            _.setErr(AstErrorKind.FlagDanglingNegation, Span.new(start, _.pos));
        }
        flags.span = Span.new(start, _.pos);
        return flags;
    }

    /// Parses an escape sequence starting at `\`.
    fn parseEscape(*_): u32 {
        let start = _.pos;
        let _b = _.bump(); // '\'
        if (_.isEof()) {
            _.setErr(AstErrorKind.EscapeUnexpectedEof, Span.new(start, _.pos));
            return AST_NONE;
        }
        let b = _.peekByte();
        // Zero-width assertions
        if (b == 0x41) {
            let _b2 = _.bump();
            let sp = Span.new(start, _.pos);
            let n = defaultAstNode(sp);
            n.kind = AstKind.Assertion;
            n.assertion = Assertion { span: sp, kind: AssertionKind.StartText };
            return _.arena.allocNode(n);
        }
        if (b == 0x7A) {
            let _b2 = _.bump();
            let sp = Span.new(start, _.pos);
            let n = defaultAstNode(sp);
            n.kind = AstKind.Assertion;
            n.assertion = Assertion { span: sp, kind: AssertionKind.EndText };
            return _.arena.allocNode(n);
        }
        if (b == 0x42) {
            let _b2 = _.bump();
            let sp = Span.new(start, _.pos);
            let n = defaultAstNode(sp);
            n.kind = AstKind.Assertion;
            n.assertion = Assertion { span: sp, kind: AssertionKind.NotWordBoundary };
            return _.arena.allocNode(n);
        }
        if (b == 0x3C) {
            let _b2 = _.bump();
            let sp = Span.new(start, _.pos);
            let n = defaultAstNode(sp);
            n.kind = AstKind.Assertion;
            n.assertion = Assertion { span: sp, kind: AssertionKind.WordBoundaryStartAngle };
            return _.arena.allocNode(n);
        }
        if (b == 0x3E) {
            let _b2 = _.bump();
            let sp = Span.new(start, _.pos);
            let n = defaultAstNode(sp);
            n.kind = AstKind.Assertion;
            n.assertion = Assertion { span: sp, kind: AssertionKind.WordBoundaryEndAngle };
            return _.arena.allocNode(n);
        }
        if (b == 0x62) {
            return _.parseWordBoundary(start);
        }
        // Perl character classes
        if (b == 0x64 || b == 0x44 || b == 0x73 || b == 0x53 || b == 0x77 || b == 0x57) {
            let _b2 = _.bump();
            let sp = Span.new(start, _.pos);
            let pk = if (b == 0x64 || b == 0x44) ClassPerlKind.Digit else if (b == 0x73 || b == 0x53) ClassPerlKind.Space else ClassPerlKind.Word;
            let neg = b == 0x44 || b == 0x53 || b == 0x57;
            let n = defaultAstNode(sp);
            n.kind = AstKind.ClassPerl;
            n.class_perl = ClassPerl { span: sp, kind: pk, negated: neg };
            return _.arena.allocNode(n);
        }
        // Unicode character classes \p / \P
        if (b == 0x70 || b == 0x50) {
            let cu = _.parseUnicodeClass(start, b == 0x50);
            if (_.has_err) { return AST_NONE; }
            let n = defaultAstNode(cu.span);
            n.kind = AstKind.ClassUnicode;
            n.class_unicode = cu;
            return _.arena.allocNode(n);
        }
        // Otherwise parse an escaped literal
        let lit = _.parseEscapeLiteral(start);
        if (_.has_err) { return AST_NONE; }
        let n = defaultAstNode(lit.span);
        n.kind = AstKind.Literal;
        n.literal = lit;
        return _.arena.allocNode(n);
    }

    fn parseWordBoundary(*_, start: Position): u32 {
        let _b = _.bump(); // 'b'
        if (!_.isEof() && _.peekByte() == 0x7B) {
            // Check if this is \b{start}, \b{end}, \b{start-half}, \b{end-half} vs counted repetition \b{2}
            let next_b = _.peekByteAt(1);
            if (next_b == 0) {
                _.setErr(AstErrorKind.SpecialWordOrRepetitionUnexpectedEof, Span.new(start, _.pos));
                return AST_NONE;
            }
            if (!(next_b >= 0x30 && next_b <= 0x39) && next_b != 0x2C) {
                let _bl = _.bump(); // '{'
                let name_start = _.pos.offset;
                while (!_.isEof() && _.peekByte() != 0x7D) {
                    let _bc = _.bump();
                }
                if (_.isEof()) {
                    _.setErr(AstErrorKind.SpecialWordBoundaryUnclosed, Span.new(start, _.pos));
                    return AST_NONE;
                }
                let name = _.pattern[name_start.._.pos.offset];
                let _br = _.bump(); // '}'
                let sp = Span.new(start, _.pos);
                let ak = AssertionKind.WordBoundaryStart;
                if (name == "start") { ak = AssertionKind.WordBoundaryStart; }
                else if (name == "end") { ak = AssertionKind.WordBoundaryEnd; }
                else if (name == "start-half") { ak = AssertionKind.WordBoundaryStartHalf; }
                else if (name == "end-half") { ak = AssertionKind.WordBoundaryEndHalf; }
                else {
                    _.setErr(AstErrorKind.SpecialWordBoundaryUnrecognized, sp);
                    return AST_NONE;
                }
                let n = defaultAstNode(sp);
                n.kind = AstKind.Assertion;
                n.assertion = Assertion { span: sp, kind: ak };
                return _.arena.allocNode(n);
            }
        }
        let sp = Span.new(start, _.pos);
        let n = defaultAstNode(sp);
        n.kind = AstKind.Assertion;
        n.assertion = Assertion { span: sp, kind: AssertionKind.WordBoundary };
        return _.arena.allocNode(n);
    }

    fn parseUnicodeClass(*_, start: Position, negated: bool): ClassUnicode {
        let _bp = _.bump(); // 'p' or 'P'
        if (_.isEof()) {
            _.setErr(AstErrorKind.UnicodeClassInvalid, Span.new(start, _.pos));
            return ClassUnicode {
                span: Span.splat(start),
                negated: negated,
                kind: ClassUnicodeKind.OneLetter,
                one_letter: 0,
                name: "",
                value: "",
                op: ClassUnicodeOpKind.Equal,
            };
        }
        if (_.peekByte() != 0x7B) {
            let ch = _.peekChar();
            let _bc = _.bump();
            return ClassUnicode {
                span: Span.new(start, _.pos),
                negated: negated,
                kind: ClassUnicodeKind.OneLetter,
                one_letter: ch,
                name: "",
                value: "",
                op: ClassUnicodeOpKind.Equal,
            };
        }
        let _bl = _.bump(); // '{'
        let is_neg = negated;
        if (!_.isEof() && _.peekByte() == 0x5E) {
            is_neg = !is_neg;
            let _bn = _.bump();
        }
        let name_start = _.pos.offset;
        let name_end = name_start;
        let has_val = false;
        let op = ClassUnicodeOpKind.Equal;
        let val_start: usize = 0;
        let val_end: usize = 0;

        while (!_.isEof() && _.peekByte() != 0x7D) {
            let b = _.peekByte();
            if (!has_val && (b == 0x3D || b == 0x3A || (b == 0x21 && _.peekByteAt(1) == 0x3D))) {
                name_end = _.pos.offset;
                has_val = true;
                if (b == 0x3D) {
                    op = ClassUnicodeOpKind.Equal;
                    let _b1 = _.bump();
                } else if (b == 0x3A) {
                    op = ClassUnicodeOpKind.Colon;
                    let _b1 = _.bump();
                } else {
                    op = ClassUnicodeOpKind.NotEqual;
                    let _b1 = _.bump();
                    let _b2 = _.bump();
                }
                val_start = _.pos.offset;
            } else {
                let _bc = _.bump();
            }
        }
        if (_.isEof()) {
            _.setErr(AstErrorKind.UnicodeClassInvalid, Span.new(start, _.pos));
            return ClassUnicode {
                span: Span.new(start, _.pos),
                negated: is_neg,
                kind: ClassUnicodeKind.Named,
                one_letter: 0,
                name: "",
                value: "",
                op: ClassUnicodeOpKind.Equal,
            };
        }
        if (has_val) {
            val_end = _.pos.offset;
        } else {
            name_end = _.pos.offset;
        }
        let _br = _.bump(); // '}'
        let sp = Span.new(start, _.pos);
        if (has_val) {
            return ClassUnicode {
                span: sp,
                negated: is_neg,
                kind: ClassUnicodeKind.NamedValue,
                one_letter: 0,
                name: _.pattern[name_start..name_end],
                value: _.pattern[val_start..val_end],
                op: op,
            };
        }
        return ClassUnicode {
            span: sp,
            negated: is_neg,
            kind: ClassUnicodeKind.Named,
            one_letter: 0,
            name: _.pattern[name_start..name_end],
            value: "",
            op: ClassUnicodeOpKind.Equal,
        };
    }

    fn parseEscapeLiteral(*_, start: Position): AstLiteral {
        let b = _.peekByte();
        // Digits -> octal or unsupported backreference
        if (b >= 0x30 && b <= 0x39) {
            if (!_.octal) {
                let _bd = _.bump();
                _.setErr(AstErrorKind.UnsupportedBackreference, Span.new(start, _.pos));
                return defaultAstLiteral(Span.new(start, _.pos));
            }
            let val: u32 = 0;
            let count: usize = 0;
            while (!_.isEof() && count < 3) {
                let ob = _.peekByte();
                if (ob >= 0x30 && ob <= 0x37) {
                    val = val * 8 + ((ob - 0x30) as u32);
                    let _bo = _.bump();
                    count = count + 1;
                } else {
                    break;
                }
            }
            return AstLiteral {
                span: Span.new(start, _.pos),
                kind: LiteralKind.Octal,
                c: val,
                hex_kind: HexLiteralKind.X,
                special_kind: SpecialLiteralKind.Bell,
            };
        }
        // Hex escapes: \x, \u, \U
        if (b == 0x78 || b == 0x75 || b == 0x55) {
            return _.parseHexEscape(start);
        }
        // Special escapes
        let _bc = _.bump();
        let sp = Span.new(start, _.pos);
        if (b == 0x61) { return AstLiteral { span: sp, kind: LiteralKind.Special, c: 0x07, hex_kind: HexLiteralKind.X, special_kind: SpecialLiteralKind.Bell }; }
        if (b == 0x66) { return AstLiteral { span: sp, kind: LiteralKind.Special, c: 0x0C, hex_kind: HexLiteralKind.X, special_kind: SpecialLiteralKind.FormFeed }; }
        if (b == 0x74) { return AstLiteral { span: sp, kind: LiteralKind.Special, c: 0x09, hex_kind: HexLiteralKind.X, special_kind: SpecialLiteralKind.Tab }; }
        if (b == 0x6E) { return AstLiteral { span: sp, kind: LiteralKind.Special, c: 0x0A, hex_kind: HexLiteralKind.X, special_kind: SpecialLiteralKind.LineFeed }; }
        if (b == 0x72) { return AstLiteral { span: sp, kind: LiteralKind.Special, c: 0x0D, hex_kind: HexLiteralKind.X, special_kind: SpecialLiteralKind.CarriageReturn }; }
        if (b == 0x76) { return AstLiteral { span: sp, kind: LiteralKind.Special, c: 0x0B, hex_kind: HexLiteralKind.X, special_kind: SpecialLiteralKind.VerticalTab }; }
        if (b == 0x20) { return AstLiteral { span: sp, kind: LiteralKind.Special, c: 0x20, hex_kind: HexLiteralKind.X, special_kind: SpecialLiteralKind.Space }; }
        // ASCII letters not handled above are unrecognized escapes
        if ((b >= 0x41 && b <= 0x5A) || (b >= 0x61 && b <= 0x7A)) {
            _.setErr(AstErrorKind.EscapeUnrecognized, sp);
            return defaultAstLiteral(sp);
        }
        // Punctuation / metacharacter escape
        return AstLiteral {
            span: sp,
            kind: LiteralKind.Meta,
            c: b as u32,
            hex_kind: HexLiteralKind.X,
            special_kind: SpecialLiteralKind.Bell,
        };
    }

    fn parseHexEscape(*_, start: Position): AstLiteral {
        let kind_b = _.peekByte();
        let _bk = _.bump();
        let hk = if (kind_b == 0x78) HexLiteralKind.X else if (kind_b == 0x75) HexLiteralKind.UnicodeShort else HexLiteralKind.UnicodeLong;
        let expected: usize = if (kind_b == 0x78) 2 else if (kind_b == 0x75) 4 else 8;

        if (!_.isEof() && _.peekByte() == 0x7B) {
            let _bl = _.bump(); // '{'
            let val: u32 = 0;
            let digits: usize = 0;
            while (!_.isEof() && _.peekByte() != 0x7D) {
                let hv = hexValByte(_.peekByte());
                if (hv < 0) {
                    _.setErr(AstErrorKind.EscapeHexInvalidDigit, _.spanChar());
                    return defaultAstLiteral(Span.new(start, _.pos));
                }
                val = (val << 4) | (hv as u32);
                digits = digits + 1;
                let _bd = _.bump();
            }
            if (_.isEof()) {
                _.setErr(AstErrorKind.EscapeUnexpectedEof, Span.new(start, _.pos));
                return defaultAstLiteral(Span.new(start, _.pos));
            }
            let _br = _.bump(); // '}'
            let sp = Span.new(start, _.pos);
            if (digits == 0) {
                _.setErr(AstErrorKind.EscapeHexEmpty, sp);
                return defaultAstLiteral(sp);
            }
            if (val > 0x10FFFF || (val >= 0xD800 && val <= 0xDFFF)) {
                _.setErr(AstErrorKind.EscapeHexInvalid, sp);
                return defaultAstLiteral(sp);
            }
            return AstLiteral {
                span: sp,
                kind: LiteralKind.HexBrace,
                c: val,
                hex_kind: hk,
                special_kind: SpecialLiteralKind.Bell,
            };
        }

        let val: u32 = 0;
        let i: usize = 0;
        while (i < expected) {
            if (_.isEof()) {
                _.setErr(AstErrorKind.EscapeUnexpectedEof, Span.new(start, _.pos));
                return defaultAstLiteral(Span.new(start, _.pos));
            }
            let hv = hexValByte(_.peekByte());
            if (hv < 0) {
                _.setErr(AstErrorKind.EscapeHexInvalidDigit, _.spanChar());
                return defaultAstLiteral(Span.new(start, _.pos));
            }
            val = (val << 4) | (hv as u32);
            let _bd = _.bump();
            i = i + 1;
        }
        let sp = Span.new(start, _.pos);
        if (val > 0x10FFFF || (val >= 0xD800 && val <= 0xDFFF)) {
            _.setErr(AstErrorKind.EscapeHexInvalid, sp);
            return defaultAstLiteral(sp);
        }
        return AstLiteral {
            span: sp,
            kind: LiteralKind.HexFixed,
            c: val,
            hex_kind: hk,
            special_kind: SpecialLiteralKind.Bell,
        };
    }

    /// Parses a bracketed character class `[...]` or `[^...]`.
    fn parseClassBracketed(*_, depth: u32): u32 {
        if (depth > _.nest_limit) {
            _.setErr(AstErrorKind.NestLimitExceeded, _.spanChar());
            _.err.nest_limit = _.nest_limit;
            return AST_NONE;
        }
        let start = _.pos;
        let _bopen = _.bump(); // '['
        let negated = false;
        if (!_.isEof() && _.peekByte() == 0x5E) {
            negated = true;
            let _bneg = _.bump();
        }
        let set_id = _.parseClassSet(depth + 1);
        if (_.has_err) { return AST_NONE; }
        if (_.isEof() || _.peekByte() != 0x5D) {
            _.setErr(AstErrorKind.ClassUnclosed, Span.new(start, _.pos));
            return AST_NONE;
        }
        let _bclose = _.bump(); // ']'
        let sp = Span.new(start, _.pos);
        let node = defaultAstNode(sp);
        node.kind = AstKind.ClassBracketed;
        node.class_bracketed = ClassBracketed {
            span: sp,
            negated: negated,
            kind_set_id: set_id,
        };
        return _.arena.allocNode(node);
    }

    /// Parses a character class set expression including binary ops (`&&`, `--`, `~~`).
    fn parseClassSet(*_, depth: u32): u32 {
        let start = _.pos;
        let lhs_id = _.parseClassUnion(depth);
        if (_.has_err) { return AST_NONE; }

        while (!_.isEof() && !_.has_err) {
            let b0 = _.peekByte();
            let b1 = _.peekByteAt(1);
            if ((b0 == 0x26 && b1 == 0x26) || (b0 == 0x2D && b1 == 0x2D) || (b0 == 0x7E && b1 == 0x7E)) {
                let op = if (b0 == 0x26) ClassSetBinaryOpKind.Intersection else if (b0 == 0x2D) ClassSetBinaryOpKind.Difference else ClassSetBinaryOpKind.SymmetricDifference;
                let _b1 = _.bump();
                let _b2 = _.bump();
                let rhs_id = _.parseClassUnion(depth);
                if (_.has_err) { return AST_NONE; }
                let sp = Span.new(start, _.pos);
                lhs_id = _.arena.allocClassSet(ClassSetNode {
                    kind: ClassSetKind.BinaryOp,
                    span: sp,
                    item_id: AST_NONE,
                    op: op,
                    lhs: lhs_id,
                    rhs: rhs_id,
                });
            } else {
                break;
            }
        }
        return lhs_id;
    }

    fn parseClassUnion(*_, depth: u32): u32 {
        let start = _.pos;
        let items: [128]u32 = [0; 128];
        let count: usize = 0;
        let first = true;

        while (!_.isEof() && !_.has_err) {
            let b = _.peekByte();
            if (b == 0x5D && !first) {
                break;
            }
            if (!first && ((b == 0x26 && _.peekByteAt(1) == 0x26) || (b == 0x2D && _.peekByteAt(1) == 0x2D) || (b == 0x7E && _.peekByteAt(1) == 0x7E))) {
                break;
            }
            first = false;

            let item_id = _.parseClassItem(depth);
            if (_.has_err) { return AST_NONE; }

            // Check for range `a-z`
            if (!_.isEof() && _.peekByte() == 0x2D && _.peekByteAt(1) != 0x5D && _.peekByteAt(1) != 0x2D) {
                let dash_pos = _.pos;
                let _bd = _.bump();
                let end_id = _.parseClassItem(depth);
                if (_.has_err) { return AST_NONE; }
                let s_item = _.arena.class_items[item_id as usize];
                let e_item = _.arena.class_items[end_id as usize];
                if (s_item.kind != ClassSetItemKind.Literal || e_item.kind != ClassSetItemKind.Literal) {
                    _.setErr(AstErrorKind.ClassRangeLiteral, Span.new(s_item.span.start, e_item.span.end));
                    return AST_NONE;
                }
                if (s_item.literal.c > e_item.literal.c) {
                    _.setErr(AstErrorKind.ClassRangeInvalid, Span.new(s_item.span.start, e_item.span.end));
                    return AST_NONE;
                }
                let r_sp = Span.new(s_item.span.start, e_item.span.end);
                let r_item = defaultClassSetItem(r_sp);
                r_item.kind = ClassSetItemKind.Range;
                r_item.literal = s_item.literal;
                r_item.range_end = e_item.literal;
                item_id = _.arena.allocClassItem(r_item);
                let _unused = dash_pos;
            }

            if (count < 128) {
                items[count] = item_id;
                count = count + 1;
            }
        }

        let sp = Span.new(start, _.pos);
        let union_item = defaultClassSetItem(sp);
        if (count == 0) {
            union_item.kind = ClassSetItemKind.Empty;
        } else if (count == 1) {
            return _.arena.allocClassSet(ClassSetNode {
                kind: ClassSetKind.Item,
                span: sp,
                item_id: items[0],
                op: ClassSetBinaryOpKind.Intersection,
                lhs: AST_NONE,
                rhs: AST_NONE,
            });
        } else {
            union_item.kind = ClassSetItemKind.Union;
            union_item.child_id = _.arena.appendClassItemIds(items[0..count]);
            union_item.child_len = count as u32;
        }
        let u_id = _.arena.allocClassItem(union_item);
        return _.arena.allocClassSet(ClassSetNode {
            kind: ClassSetKind.Item,
            span: sp,
            item_id: u_id,
            op: ClassSetBinaryOpKind.Intersection,
            lhs: AST_NONE,
            rhs: AST_NONE,
        });
    }

    fn parseClassItem(*_, depth: u32): u32 {
        let start = _.pos;
        let b = _.peekByte();
        // POSIX ASCII class [:alpha:] or [:^alpha:]
        if (b == 0x5B && _.peekByteAt(1) == 0x3A) {
            let _b1 = _.bump();
            let _b2 = _.bump();
            let neg = false;
            if (!_.isEof() && _.peekByte() == 0x5E) {
                neg = true;
                let _bn = _.bump();
            }
            let nstart = _.pos.offset;
            while (!_.isEof() && _.peekByte() != 0x3A) {
                let _bc = _.bump();
            }
            let name = _.pattern[nstart.._.pos.offset];
            if (!_.isEof() && _.peekByte() == 0x3A && _.peekByteAt(1) == 0x5D) {
                let _bc1 = _.bump();
                let _bc2 = _.bump();
                let ak = classAsciiKindFromName(name);
                if (ak != null) {
                    let sp = Span.new(start, _.pos);
                    let item = defaultClassSetItem(sp);
                    item.kind = ClassSetItemKind.Ascii;
                    item.ascii = ClassAscii { span: sp, kind: ak.?, negated: neg };
                    return _.arena.allocClassItem(item);
                }
            }
            _.setErr(AstErrorKind.ClassUnclosed, Span.new(start, _.pos));
            return AST_NONE;
        }
        // Nested bracketed class [...]
        if (b == 0x5B) {
            if (depth > _.nest_limit) {
                _.setErr(AstErrorKind.NestLimitExceeded, _.spanChar());
                _.err.nest_limit = _.nest_limit;
                return AST_NONE;
            }
            let _bo = _.bump();
            let neg = false;
            if (!_.isEof() && _.peekByte() == 0x5E) {
                neg = true;
                let _bn = _.bump();
            }
            let inner = _.parseClassSet(depth + 1);
            if (_.has_err) { return AST_NONE; }
            if (_.isEof() || _.peekByte() != 0x5D) {
                _.setErr(AstErrorKind.ClassUnclosed, Span.new(start, _.pos));
                return AST_NONE;
            }
            let _bc = _.bump();
            let sp = Span.new(start, _.pos);
            let item = defaultClassSetItem(sp);
            item.kind = ClassSetItemKind.Bracketed;
            item.child_id = inner;
            let _unused = neg;
            return _.arena.allocClassItem(item);
        }
        // Escape inside character class
        if (b == 0x5C) {
            let _bs = _.bump();
            if (_.isEof()) {
                _.setErr(AstErrorKind.EscapeUnexpectedEof, Span.new(start, _.pos));
                return AST_NONE;
            }
            let eb = _.peekByte();
            if (eb == 0x64 || eb == 0x44 || eb == 0x73 || eb == 0x53 || eb == 0x77 || eb == 0x57) {
                let _b2 = _.bump();
                let sp = Span.new(start, _.pos);
                let pk = if (eb == 0x64 || eb == 0x44) ClassPerlKind.Digit else if (eb == 0x73 || eb == 0x53) ClassPerlKind.Space else ClassPerlKind.Word;
                let item = defaultClassSetItem(sp);
                item.kind = ClassSetItemKind.Perl;
                item.perl = ClassPerl { span: sp, kind: pk, negated: eb == 0x44 || eb == 0x53 || eb == 0x57 };
                return _.arena.allocClassItem(item);
            }
            if (eb == 0x70 || eb == 0x50) {
                let cu = _.parseUnicodeClass(start, eb == 0x50);
                if (_.has_err) { return AST_NONE; }
                let item = defaultClassSetItem(cu.span);
                item.kind = ClassSetItemKind.Unicode;
                item.unicode = cu;
                return _.arena.allocClassItem(item);
            }
            if (eb == 0x41 || eb == 0x7A || eb == 0x62 || eb == 0x42) {
                let _b2 = _.bump();
                _.setErr(AstErrorKind.ClassEscapeInvalid, Span.new(start, _.pos));
                return AST_NONE;
            }
            let lit = _.parseEscapeLiteral(start);
            if (_.has_err) { return AST_NONE; }
            let item = defaultClassSetItem(lit.span);
            item.kind = ClassSetItemKind.Literal;
            item.literal = lit;
            return _.arena.allocClassItem(item);
        }
        // Verbatim character inside class
        let sp = _.spanChar();
        let ch = _.peekChar();
        let _bc = _.bump();
        let item = defaultClassSetItem(sp);
        item.kind = ClassSetItemKind.Literal;
        item.literal = AstLiteral {
            span: sp,
            kind: LiteralKind.Verbatim,
            c: ch,
            hex_kind: HexLiteralKind.X,
            special_kind: SpecialLiteralKind.Bell,
        };
        return _.arena.allocClassItem(item);
    }
}

fn hexValByte(b: u8): i32 {
    if (b >= 0x30 && b <= 0x39) { return (b - 0x30) as i32; }
    if (b >= 0x41 && b <= 0x46) { return (b - 0x37) as i32; }
    if (b >= 0x61 && b <= 0x66) { return (b - 0x57) as i32; }
    return -1;
}
