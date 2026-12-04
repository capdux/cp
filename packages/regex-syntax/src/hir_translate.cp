// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Translates an abstract syntax tree (`AstArena`) into a high-level intermediate
/// representation (`HirArena`).
///
/// Handles inline flag scoping (`i`, `m`, `s`, `R`, `U`, `u`), UTF-8 mode validation,
/// Unicode and ASCII case folding, POSIX ASCII classes, Perl classes (`\d`/`\s`/`\w`),
/// Unicode properties (`\p{...}`), bracketed character class set algebra (`&&`, `--`, `~~`),
/// zero-width look-around translation, and `.` metacharacter expansion.
/// 1:1 port of upstream `regex_syntax::hir::translate`.

const FEATURE_UNICODE_CASE: bool = true;
const FEATURE_UNICODE_PERL: bool = true;
const FEATURE_UNICODE: bool = true;

import {
    AST_NONE,
    AssertionKind,
    AstArena,
    AstKind,
    ClassAsciiKind,
    ClassPerlKind,
    ClassSetBinaryOpKind,
    ClassSetItemKind,
    ClassSetKind,
    ClassUnicodeKind,
    Flag,
    Flags,
    FlagsItemKind,
    GroupKind,
    Position,
    RepetitionKind,
    Span,
} from "./ast_mod.cp";
import {
    ClassBytes,
    ClassBytesRange,
    ClassUnicode,
    ClassUnicodeRange,
    Dot,
    HIR_NONE,
    HirArena,
    HirCapture,
    HirClass,
    HirClassKind,
    HirError,
    HirErrorKind,
    HirKind,
    HirRepetition,
    Look,
    defaultHirNode,
} from "./hir_mod.cp";
import {
    CanonicalQueryKind,
    ClassQuery,
    canonicalizeClassQuery,
    lookupCanonicalRanges,
    perlDigitRanges,
    perlSpaceRanges,
    perlWordRanges,
} from "./unicode.cp";
import { UcdRange } from "./unicode_tables/types.cp";
import { utf8Encode } from "./debug.cp";

/// Active translation flag state (scoped by groups and standalone `(?flags)`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TranslatorFlags {
    /// `i` — case-insensitive matching.
    pub case_insensitive: bool,
    /// `m` — multi-line anchors (`^` / `$`).
    pub multi_line: bool,
    /// `s` — `.` matches `\n`.
    pub dot_matches_new_line: bool,
    /// `U` — swap greediness.
    pub swap_greed: bool,
    /// `u` — Unicode mode.
    pub unicode: bool,
    /// `R` — CRLF line mode.
    pub crlf: bool,

    /// Default flags matching Rust `regex-syntax` (`unicode = true`, all others `false`).
    pub static fn defaultFlags(): TranslatorFlags {
        return TranslatorFlags {
            case_insensitive: false,
            multi_line: false,
            dot_matches_new_line: false,
            swap_greed: false,
            unicode: true,
            crlf: false,
        };
    }

    /// Merges an AST `Flags` node onto `self`, returning the updated `TranslatorFlags`.
    pub fn mergeAstFlags(fl: Flags): TranslatorFlags {
        let out = TranslatorFlags {
            case_insensitive: _.case_insensitive,
            multi_line: _.multi_line,
            dot_matches_new_line: _.dot_matches_new_line,
            swap_greed: _.swap_greed,
            unicode: _.unicode,
            crlf: _.crlf,
        };
        let enabled = true;
        let i: usize = 0;
        while (i < (fl.len as usize)) {
            let item = fl.items[i];
            if (item.kind == FlagsItemKind.Negation) {
                enabled = false;
            } else if (item.flag == Flag.CaseInsensitive) {
                out.case_insensitive = enabled;
            } else if (item.flag == Flag.MultiLine) {
                out.multi_line = enabled;
            } else if (item.flag == Flag.DotMatchesNewLine) {
                out.dot_matches_new_line = enabled;
            } else if (item.flag == Flag.CRLF) {
                out.crlf = enabled;
            } else if (item.flag == Flag.SwapGreed) {
                out.swap_greed = enabled;
            } else if (item.flag == Flag.Unicode) {
                out.unicode = enabled;
            }
            i = i + 1;
        }
        return out;
    }
}

/// Result returned by `Translator.translate`.
pub struct TranslateResult {
    /// `true` if translation succeeded.
    pub ok: bool,
    /// Populated HIR arena when `ok == true`.
    pub arena: HirArena,
    /// Translation error when `ok == false`.
    pub err: HirError,
}

/// A builder for configuring an AST-to-HIR `Translator`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TranslatorBuilder {
    /// Whether the HIR must only match valid UTF-8 (default: `true`).
    pub utf8: bool,
    /// Default `line_terminator` byte for `.` and `(?m)` (default: `'\n'`).
    pub line_terminator: u8,
    /// Initial translation flags.
    pub flags: TranslatorFlags,

    /// Creates a new `TranslatorBuilder` with default configuration.
    pub static fn new(): TranslatorBuilder {
        return TranslatorBuilder {
            utf8: true,
            line_terminator: 0x0A,
            flags: TranslatorFlags.defaultFlags(),
        };
    }

    /// Sets UTF-8 mode (`true` rejects patterns that can match invalid UTF-8).
    pub fn utf8Mode(*_, yes: bool): TranslatorBuilder {
        _.utf8 = yes;
        return *_;
    }

    /// Sets the line terminator byte.
    pub fn lineTerminator(*_, byte: u8): TranslatorBuilder {
        _.line_terminator = byte;
        return *_;
    }

    /// Sets initial case-insensitive (`i`) flag.
    pub fn caseInsensitive(*_, yes: bool): TranslatorBuilder {
        _.flags.case_insensitive = yes;
        return *_;
    }

    /// Sets initial multi-line (`m`) flag.
    pub fn multiLine(*_, yes: bool): TranslatorBuilder {
        _.flags.multi_line = yes;
        return *_;
    }

    /// Sets initial dot-matches-new-line (`s`) flag.
    pub fn dotMatchesNewLine(*_, yes: bool): TranslatorBuilder {
        _.flags.dot_matches_new_line = yes;
        return *_;
    }

    /// Sets initial CRLF (`R`) flag.
    pub fn crlfMode(*_, yes: bool): TranslatorBuilder {
        _.flags.crlf = yes;
        return *_;
    }

    /// Sets initial swap-greed (`U`) flag.
    pub fn swapGreed(*_, yes: bool): TranslatorBuilder {
        _.flags.swap_greed = yes;
        return *_;
    }

    /// Sets initial Unicode (`u`) flag.
    pub fn unicodeMode(*_, yes: bool): TranslatorBuilder {
        _.flags.unicode = yes;
        return *_;
    }

    /// Builds a `Translator` from this configuration.
    pub fn build(): Translator {
        return Translator {
            utf8: _.utf8,
            line_terminator: _.line_terminator,
            flags: _.flags,
        };
    }
}

/// Translates an `AstArena` into an `HirArena`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Translator {
    /// Enforce UTF-8 validity.
    pub utf8: bool,
    /// Line terminator byte.
    pub line_terminator: u8,
    /// Initial flags.
    pub flags: TranslatorFlags,

    /// Creates a default `Translator`.
    pub static fn new(): Translator {
        return TranslatorBuilder.new().build();
    }

    /// Translates `ast` (parsed from `pattern`) into a `TranslateResult`.
    pub fn translate(pattern: string, ast: AstArena): TranslateResult {
        let st = TranslatorState.new(pattern, _.utf8, _.line_terminator, _.flags);
        let root_id = st.translateNode(ast, ast.root);
        if (st.has_err) {
            return TranslateResult { ok: false, arena: st.hir, err: st.err };
        }
        st.hir.root = root_id;
        return TranslateResult { ok: true, arena: st.hir, err: st.err };
    }
}

struct TranslatorState {
    pattern: string,
    utf8: bool,
    line_terminator: u8,
    flags: TranslatorFlags,
    hir: HirArena,
    has_err: bool,
    err: HirError,

    static fn new(pattern: string, utf8: bool, line_terminator: u8, flags: TranslatorFlags): TranslatorState {
        let sp = Span.splat(Position.new(0, 1, 1));
        return TranslatorState {
            pattern: pattern,
            utf8: utf8,
            line_terminator: line_terminator,
            flags: flags,
            hir: HirArena.new(),
            has_err: false,
            err: HirError.new(HirErrorKind.EmptyClass, pattern, sp),
        };
    }

    fn setErr(*_, kind: HirErrorKind, span: Span) {
        if (!_.has_err) {
            _.has_err = true;
            _.err = HirError.new(kind, _.pattern, span);
        }
    }

    fn translateNode(*_, ast: AstArena, node_id: u32): u32 {
        if (_.has_err || node_id == AST_NONE) {
            return _.hir.makeEmpty();
        }
        let node = ast.nodes[node_id as usize];
        if (node.kind == AstKind.Empty) {
            return _.hir.makeEmpty();
        }
        if (node.kind == AstKind.Flags) {
            _.flags = _.flags.mergeAstFlags(node.set_flags.flags);
            return _.hir.makeEmpty();
        }
        if (node.kind == AstKind.Literal) {
            return _.translateLiteral(node.literal.c, node.literal.byte(), node.span);
        }
        if (node.kind == AstKind.Dot) {
            return _.translateDot(node.span);
        }
        if (node.kind == AstKind.Assertion) {
            return _.translateAssertion(node.assertion.kind);
        }
        if (node.kind == AstKind.ClassPerl) {
            return _.translateClassPerl(node.class_perl.kind, node.class_perl.negated, node.span);
        }
        if (node.kind == AstKind.ClassUnicode) {
            return _.translateClassUnicode(node.class_unicode.kind, node.class_unicode.one_letter, node.class_unicode.name, node.class_unicode.value, node.class_unicode.isNegated(), node.span);
        }
        if (node.kind == AstKind.ClassBracketed) {
            return _.translateClassBracketed(ast, node.class_bracketed.kind_set_id, node.class_bracketed.negated, node.span);
        }
        if (node.kind == AstKind.Repetition) {
            let sub_id = _.translateNode(ast, node.repetition.ast_id);
            if (_.has_err) { return HIR_NONE; }
            let op = node.repetition.op;
            let min_v: u32 = 0;
            let max_v: u32? = null;
            if (op.kind == RepetitionKind.ZeroOrOne) { min_v = 0; max_v = 1; }
            else if (op.kind == RepetitionKind.ZeroOrMore) { min_v = 0; max_v = null; }
            else if (op.kind == RepetitionKind.OneOrMore) { min_v = 1; max_v = null; }
            else if (op.kind == RepetitionKind.RangeExact) { min_v = op.min; max_v = op.min; }
            else if (op.kind == RepetitionKind.RangeAtLeast) { min_v = op.min; max_v = null; }
            else { min_v = op.min; max_v = op.max; }
            let greedy = if (_.flags.swap_greed) (!node.repetition.greedy) else node.repetition.greedy;
            let h = defaultHirNode();
            h.kind = HirKind.Repetition;
            h.repetition = HirRepetition { min: min_v, max: max_v, greedy: greedy, sub_id: sub_id };
            let sp = _.hir.nodes[sub_id as usize].props;
            h.props = sp;
            h.props.literal = false;
            h.props.alternation_literal = false;
            if (sp.minimum_len != null) {
                h.props.minimum_len = sp.minimum_len.? * (min_v as usize);
            }
            if (max_v == null) {
                h.props.maximum_len = null;
            } else if (sp.maximum_len != null) {
                h.props.maximum_len = sp.maximum_len.? * (max_v.? as usize);
            }
            return _.hir.allocNode(h);
        }
        if (node.kind == AstKind.Group) {
            let saved_flags = _.flags;
            if (node.group.kind == GroupKind.NonCapturing) {
                _.flags = _.flags.mergeAstFlags(node.group.flags);
                let sub = _.translateNode(ast, node.group.ast_id);
                _.flags = saved_flags;
                return sub;
            }
            let sub = _.translateNode(ast, node.group.ast_id);
            _.flags = saved_flags;
            if (_.has_err) { return HIR_NONE; }
            let cap_name: string? = if (node.group.kind == GroupKind.CaptureName) node.group.capture_name.name else null;
            let h = defaultHirNode();
            h.kind = HirKind.Capture;
            h.capture = HirCapture { index: node.group.capture_index, name: cap_name, sub_id: sub };
            h.props = _.hir.nodes[sub as usize].props;
            h.props.explicit_captures_len = h.props.explicit_captures_len + 1;
            return _.hir.allocNode(h);
        }
        if (node.kind == AstKind.Concat) {
            let ids: [128]u32 = [0; 128];
            let count: usize = 0;
            let i: u32 = 0;
            while (i < node.child_len && !_.has_err) {
                let cid = ast.child_ids[(node.child_start + i) as usize];
                let hid = _.translateNode(ast, cid);
                if (hid != HIR_NONE && _.hir.nodes[hid as usize].kind != HirKind.Empty && count < 128) {
                    ids[count] = hid;
                    count = count + 1;
                }
                i = i + 1;
            }
            return _.hir.makeConcat(ids[0..count]);
        }
        // Alternation
        let saved_flags = _.flags;
        let ids: [64]u32 = [0; 64];
        let count: usize = 0;
        let i: u32 = 0;
        while (i < node.child_len && !_.has_err) {
            _.flags = saved_flags;
            let cid = ast.child_ids[(node.child_start + i) as usize];
            let hid = _.translateNode(ast, cid);
            if (hid != HIR_NONE && count < 64) {
                ids[count] = hid;
                count = count + 1;
            }
            i = i + 1;
        }
        _.flags = saved_flags;
        return _.hir.makeAlternation(ids[0..count]);
    }

    fn translateLiteral(*_, cp: u32, raw_byte: u8?, span: Span): u32 {
        if (!_.flags.unicode && raw_byte != null) {
            let b = raw_byte.?;
            if (_.utf8 && b > 0x7F) {
                _.setErr(HirErrorKind.InvalidUtf8, span);
                return HIR_NONE;
            }
            if (_.flags.case_insensitive && ((b >= 0x41 && b <= 0x5A) || (b >= 0x61 && b <= 0x7A))) {
                let cb = ClassBytes.fromRange(b, b);
                cb.caseFoldSimple();
                return _.hir.makeClass(HirClass { kind: HirClassKind.Bytes, unicode: ClassUnicode.empty(), bytes: cb });
            }
            let arr: [1]u8 = [b];
            return _.hir.makeLiteral(arr[0..1]);
        }
        if (_.flags.case_insensitive) {
            if (_.flags.unicode) {
                let cu = ClassUnicode.fromRange(cp, cp);
                cu.caseFoldSimple();
                if (cu.set.len > 1 || (cu.set.len == 1 && cu.set.ranges[0].start != cu.set.ranges[0].end)) {
                    return _.hir.makeClass(HirClass { kind: HirClassKind.Unicode, unicode: cu, bytes: ClassBytes.empty() });
                }
            } else if (cp <= 0x7F) {
                let b = cp as u8;
                if ((b >= 0x41 && b <= 0x5A) || (b >= 0x61 && b <= 0x7A)) {
                    let cb = ClassBytes.fromRange(b, b);
                    cb.caseFoldSimple();
                    return _.hir.makeClass(HirClass { kind: HirClassKind.Bytes, unicode: ClassUnicode.empty(), bytes: cb });
                }
            }
        }
        let buf: [4]u8 = [0; 4];
        let n = utf8Encode(cp, buf[0..4]);
        return _.hir.makeLiteral(buf[0..n]);
    }

    fn translateDot(*_, span: Span): u32 {
        if (_.flags.unicode) {
            let cu = ClassUnicode.fromRange(0, 0x10FFFF);
            if (!_.flags.dot_matches_new_line) {
                let exc = ClassUnicode.fromRange(_.line_terminator as u32, _.line_terminator as u32);
                if (_.flags.crlf) {
                    exc.push(ClassUnicodeRange.new(0x0D, 0x0D));
                }
                cu.difference(exc);
            }
            return _.hir.makeClass(HirClass { kind: HirClassKind.Unicode, unicode: cu, bytes: ClassBytes.empty() });
        }
        if (_.utf8) {
            _.setErr(HirErrorKind.InvalidUtf8, span);
            return HIR_NONE;
        }
        let cb = ClassBytes.fromRange(0, 0xFF);
        if (!_.flags.dot_matches_new_line) {
            let exc = ClassBytes.fromRange(_.line_terminator, _.line_terminator);
            if (_.flags.crlf) {
                exc.push(ClassBytesRange.new(0x0D, 0x0D));
            }
            cb.difference(exc);
        }
        return _.hir.makeClass(HirClass { kind: HirClassKind.Bytes, unicode: ClassUnicode.empty(), bytes: cb });
    }

    fn translateAssertion(*_, ak: AssertionKind): u32 {
        if (ak == AssertionKind.StartText) { return _.hir.makeLook(Look.Start); }
        if (ak == AssertionKind.EndText) { return _.hir.makeLook(Look.End); }
        if (ak == AssertionKind.StartLine) {
            if (!_.flags.multi_line) { return _.hir.makeLook(Look.Start); }
            return _.hir.makeLook(if (_.flags.crlf) Look.StartCRLF else Look.StartLF);
        }
        if (ak == AssertionKind.EndLine) {
            if (!_.flags.multi_line) { return _.hir.makeLook(Look.End); }
            return _.hir.makeLook(if (_.flags.crlf) Look.EndCRLF else Look.EndLF);
        }
        if (ak == AssertionKind.WordBoundary) {
            return _.hir.makeLook(if (_.flags.unicode) Look.WordUnicode else Look.WordAscii);
        }
        if (ak == AssertionKind.NotWordBoundary) {
            return _.hir.makeLook(if (_.flags.unicode) Look.WordUnicodeNegate else Look.WordAsciiNegate);
        }
        if (ak == AssertionKind.WordBoundaryStart || ak == AssertionKind.WordBoundaryStartAngle) {
            return _.hir.makeLook(if (_.flags.unicode) Look.WordStartUnicode else Look.WordStartAscii);
        }
        if (ak == AssertionKind.WordBoundaryEnd || ak == AssertionKind.WordBoundaryEndAngle) {
            return _.hir.makeLook(if (_.flags.unicode) Look.WordEndUnicode else Look.WordEndAscii);
        }
        if (ak == AssertionKind.WordBoundaryStartHalf) {
            return _.hir.makeLook(if (_.flags.unicode) Look.WordStartHalfUnicode else Look.WordStartHalfAscii);
        }
        return _.hir.makeLook(if (_.flags.unicode) Look.WordEndHalfUnicode else Look.WordEndHalfAscii);
    }

    fn translateClassPerl(*_, kind: ClassPerlKind, negated: bool, span: Span): u32 {
        let cls = _.buildClassPerl(kind, negated, span);
        if (_.has_err) { return HIR_NONE; }
        return _.hir.makeClass(cls);
    }

    fn buildClassPerl(*_, kind: ClassPerlKind, negated: bool, span: Span): HirClass {
        if (_.flags.unicode) {
            let cu = ClassUnicode.empty();
            let ranges: []const UcdRange = if (kind == ClassPerlKind.Digit) perlDigitRanges()
                else if (kind == ClassPerlKind.Space) perlSpaceRanges()
                else perlWordRanges();
            let i: usize = 0;
            while (i < ranges.len && i < 256) {
                cu.push(ClassUnicodeRange.new(ranges[i].start, ranges[i].end));
                i = i + 1;
            }
            if (negated) { cu.negate(); }
            return HirClass { kind: HirClassKind.Unicode, unicode: cu, bytes: ClassBytes.empty() };
        }
        let cb = ClassBytes.empty();
        if (kind == ClassPerlKind.Digit) {
            cb.push(ClassBytesRange.new(0x30, 0x39));
        } else if (kind == ClassPerlKind.Space) {
            cb.push(ClassBytesRange.new(0x09, 0x0D));
            cb.push(ClassBytesRange.new(0x20, 0x20));
        } else {
            cb.push(ClassBytesRange.new(0x30, 0x39));
            cb.push(ClassBytesRange.new(0x41, 0x5A));
            cb.push(ClassBytesRange.new(0x5F, 0x5F));
            cb.push(ClassBytesRange.new(0x61, 0x7A));
        }
        if (negated) {
            if (_.utf8) {
                _.setErr(HirErrorKind.InvalidUtf8, span);
            }
            cb.negate();
        }
        return HirClass { kind: HirClassKind.Bytes, unicode: ClassUnicode.empty(), bytes: cb };
    }

    fn translateClassUnicode(*_, kind: ClassUnicodeKind, one_letter: u32, name: string, value: string, negated: bool, span: Span): u32 {
        let cls = _.buildClassUnicode(kind, one_letter, name, value, negated, span);
        if (_.has_err) { return HIR_NONE; }
        return _.hir.makeClass(cls);
    }

    fn buildClassUnicode(*_, kind: ClassUnicodeKind, one_letter: u32, name: string, value: string, negated: bool, span: Span): HirClass {
        if (!_.flags.unicode) {
            _.setErr(HirErrorKind.UnicodeNotAllowed, span);
            return HirClass { kind: HirClassKind.Unicode, unicode: ClassUnicode.empty(), bytes: ClassBytes.empty() };
        }
        let q = if (kind == ClassUnicodeKind.OneLetter) ClassQuery.fromOneLetter(one_letter)
            else if (kind == ClassUnicodeKind.Named) ClassQuery.fromBinary(name)
            else ClassQuery.fromByValue(name, value);
        let cq = canonicalizeClassQuery(q);
        if (!cq.isOk()) {
            _.setErr(HirErrorKind.UnicodePropertyNotFound, span);
            return HirClass { kind: HirClassKind.Unicode, unicode: ClassUnicode.empty(), bytes: ClassBytes.empty() };
        }
        let cu = ClassUnicode.empty();
        let maybe_ranges = lookupCanonicalRanges(cq);
        if (maybe_ranges != null) {
            let rs = maybe_ranges.?;
            let i: usize = 0;
            while (i < rs.len && i < 256) {
                cu.push(ClassUnicodeRange.new(rs[i].start, rs[i].end));
                i = i + 1;
            }
        }
        if (_.flags.case_insensitive) {
            cu.caseFoldSimple();
        }
        if (negated) {
            cu.negate();
        }
        return HirClass { kind: HirClassKind.Unicode, unicode: cu, bytes: ClassBytes.empty() };
    }

    fn translateClassBracketed(*_, ast: AstArena, set_id: u32, negated: bool, span: Span): u32 {
        let cls = _.evalClassSet(ast, set_id, span);
        if (_.has_err) { return HIR_NONE; }
        if (_.flags.case_insensitive) {
            cls.caseFoldSimple();
        }
        if (negated) {
            if (cls.kind == HirClassKind.Bytes && _.utf8) {
                _.setErr(HirErrorKind.InvalidUtf8, span);
                return HIR_NONE;
            }
            cls.negate();
        }
        return _.hir.makeClass(cls);
    }

    fn evalClassSet(*_, ast: AstArena, set_id: u32, span: Span): HirClass {
        let empty_cls = HirClass {
            kind: if (_.flags.unicode) HirClassKind.Unicode else HirClassKind.Bytes,
            unicode: ClassUnicode.empty(),
            bytes: ClassBytes.empty(),
        };
        if (set_id == AST_NONE) { return empty_cls; }
        let cs = ast.class_sets[set_id as usize];
        if (cs.kind == ClassSetKind.Item) {
            return _.evalClassItem(ast, cs.item_id, span);
        }
        let lhs = _.evalClassSet(ast, cs.lhs, span);
        let rhs = _.evalClassSet(ast, cs.rhs, span);
        if (_.has_err) { return empty_cls; }
        if (lhs.kind == HirClassKind.Unicode) {
            if (cs.op == ClassSetBinaryOpKind.Intersection) { lhs.unicode.intersect(rhs.unicode); }
            else if (cs.op == ClassSetBinaryOpKind.Difference) { lhs.unicode.difference(rhs.unicode); }
            else { lhs.unicode.symmetricDifference(rhs.unicode); }
        } else {
            if (cs.op == ClassSetBinaryOpKind.Intersection) { lhs.bytes.intersect(rhs.bytes); }
            else if (cs.op == ClassSetBinaryOpKind.Difference) { lhs.bytes.difference(rhs.bytes); }
            else { lhs.bytes.symmetricDifference(rhs.bytes); }
        }
        return lhs;
    }

    fn evalClassItem(*_, ast: AstArena, item_id: u32, span: Span): HirClass {
        let cls = HirClass {
            kind: if (_.flags.unicode) HirClassKind.Unicode else HirClassKind.Bytes,
            unicode: ClassUnicode.empty(),
            bytes: ClassBytes.empty(),
        };
        if (item_id == AST_NONE) { return cls; }
        let item = ast.class_items[item_id as usize];
        if (item.kind == ClassSetItemKind.Literal) {
            if (_.flags.unicode) {
                cls.unicode.push(ClassUnicodeRange.new(item.literal.c, item.literal.c));
            } else {
                cls.bytes.push(ClassBytesRange.new((item.literal.c & 0xFF) as u8, (item.literal.c & 0xFF) as u8));
            }
            return cls;
        }
        if (item.kind == ClassSetItemKind.Range) {
            if (_.flags.unicode) {
                cls.unicode.push(ClassUnicodeRange.new(item.literal.c, item.range_end.c));
            } else {
                cls.bytes.push(ClassBytesRange.new((item.literal.c & 0xFF) as u8, (item.range_end.c & 0xFF) as u8));
            }
            return cls;
        }
        if (item.kind == ClassSetItemKind.Ascii) {
            return _.buildClassAscii(item.ascii.kind, item.ascii.negated);
        }
        if (item.kind == ClassSetItemKind.Perl) {
            return _.buildClassPerl(item.perl.kind, item.perl.negated, item.span);
        }
        if (item.kind == ClassSetItemKind.Unicode) {
            return _.buildClassUnicode(item.unicode.kind, item.unicode.one_letter, item.unicode.name, item.unicode.value, item.unicode.isNegated(), item.span);
        }
        if (item.kind == ClassSetItemKind.Bracketed) {
            return _.evalClassSet(ast, item.child_id, item.span);
        }
        if (item.kind == ClassSetItemKind.Union) {
            let i: u32 = 0;
            while (i < item.child_len && !_.has_err) {
                let cid = ast.class_item_ids[(item.child_id + i) as usize];
                let sub = _.evalClassItem(ast, cid, span);
                if (cls.kind == HirClassKind.Unicode) {
                    cls.unicode.unionWith(sub.unicode);
                } else {
                    cls.bytes.unionWith(sub.bytes);
                }
                i = i + 1;
            }
        }
        return cls;
    }

    fn buildClassAscii(*_, kind: ClassAsciiKind, negated: bool): HirClass {
        let cb = ClassBytes.empty();
        if (kind == ClassAsciiKind.Alnum) {
            cb.push(ClassBytesRange.new(0x30, 0x39));
            cb.push(ClassBytesRange.new(0x41, 0x5A));
            cb.push(ClassBytesRange.new(0x61, 0x7A));
        } else if (kind == ClassAsciiKind.Alpha) {
            cb.push(ClassBytesRange.new(0x41, 0x5A));
            cb.push(ClassBytesRange.new(0x61, 0x7A));
        } else if (kind == ClassAsciiKind.Ascii) {
            cb.push(ClassBytesRange.new(0x00, 0x7F));
        } else if (kind == ClassAsciiKind.Blank) {
            cb.push(ClassBytesRange.new(0x09, 0x09));
            cb.push(ClassBytesRange.new(0x20, 0x20));
        } else if (kind == ClassAsciiKind.Cntrl) {
            cb.push(ClassBytesRange.new(0x00, 0x1F));
            cb.push(ClassBytesRange.new(0x7F, 0x7F));
        } else if (kind == ClassAsciiKind.Digit) {
            cb.push(ClassBytesRange.new(0x30, 0x39));
        } else if (kind == ClassAsciiKind.Graph) {
            cb.push(ClassBytesRange.new(0x21, 0x7E));
        } else if (kind == ClassAsciiKind.Lower) {
            cb.push(ClassBytesRange.new(0x61, 0x7A));
        } else if (kind == ClassAsciiKind.Print) {
            cb.push(ClassBytesRange.new(0x20, 0x7E));
        } else if (kind == ClassAsciiKind.Punct) {
            cb.push(ClassBytesRange.new(0x21, 0x2F));
            cb.push(ClassBytesRange.new(0x3A, 0x40));
            cb.push(ClassBytesRange.new(0x5B, 0x60));
            cb.push(ClassBytesRange.new(0x7B, 0x7E));
        } else if (kind == ClassAsciiKind.Space) {
            cb.push(ClassBytesRange.new(0x09, 0x0D));
            cb.push(ClassBytesRange.new(0x20, 0x20));
        } else if (kind == ClassAsciiKind.Upper) {
            cb.push(ClassBytesRange.new(0x41, 0x5A));
        } else if (kind == ClassAsciiKind.Word) {
            cb.push(ClassBytesRange.new(0x30, 0x39));
            cb.push(ClassBytesRange.new(0x41, 0x5A));
            cb.push(ClassBytesRange.new(0x5F, 0x5F));
            cb.push(ClassBytesRange.new(0x61, 0x7A));
        } else {
            cb.push(ClassBytesRange.new(0x30, 0x39));
            cb.push(ClassBytesRange.new(0x41, 0x46));
            cb.push(ClassBytesRange.new(0x61, 0x66));
        }
        if (_.flags.unicode) {
            let cu = ClassUnicode.empty();
            let i: usize = 0;
            while (i < cb.set.len) {
                let r = cb.set.ranges[i];
                cu.push(ClassUnicodeRange.new(r.start, r.end));
                i = i + 1;
            }
            if (negated) { cu.negate(); }
            return HirClass { kind: HirClassKind.Unicode, unicode: cu, bytes: ClassBytes.empty() };
        }
        if (negated) { cb.negate(); }
        return HirClass { kind: HirClassKind.Bytes, unicode: ClassUnicode.empty(), bytes: cb };
    }
}
