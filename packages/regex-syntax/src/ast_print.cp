// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// A regular expression printer for `AstArena`.
///
/// Prints an `AstArena` back into its concrete regular expression syntax by
/// implementing `AstVisitor`.
/// 1:1 port of upstream `regex_syntax::ast::print`.

import {
    AstArena,
    AstKind,
    AstLiteral,
    AssertionKind,
    ClassAsciiKind,
    ClassPerlKind,
    ClassSetBinaryOpKind,
    ClassSetItemKind,
    ClassUnicodeKind,
    ClassUnicodeOpKind,
    Flags,
    FlagsItemKind,
    GroupKind,
    HexLiteralKind,
    LiteralKind,
    RepetitionKind,
    SpecialLiteralKind,
    classAsciiKindName,
    flagToByte,
} from "./ast_mod.cp";
import { AstHeapVisitor, AstVisitor } from "./ast_visitor.cp";
import { utf8Encode } from "./debug.cp";

/// A printer for a regular expression's abstract syntax tree.
///
/// Writes the formatted concrete syntax into a caller-provided byte buffer.
@[Copy, Clone, Debug]
pub struct AstPrinter {
    /// Builder placeholder (mirrors upstream `ast::print::Printer`).
    pub _reserved: u8,

    /// Creates a new `AstPrinter`.
    pub static fn new(): AstPrinter {
        return AstPrinter { _reserved: 0 };
    }

    /// Prints the AST rooted at `arena.root` into `out`, returning the number of bytes written.
    pub fn print(arena: AstArena, out: []u8): usize {
        let writer = AstPrinterWriter { out: out, pos: 0 };
        let driver = AstHeapVisitor.new();
        let _ok = driver.visit(arena, arena.root, *writer);
        return writer.pos;
    }
}

/// Visitor implementation that serializes AST nodes into a byte buffer.
pub struct AstPrinterWriter {
    /// Destination byte buffer.
    pub out: []u8,
    /// Current write cursor.
    pub pos: usize,

    fn pushByte(*_, b: u8) {
        if (_.pos < _.out.len) {
            _.out[_.pos] = b;
            _.pos = _.pos + 1;
        }
    }

    fn pushStr(*_, s: string) {
        let i: usize = 0;
        while (i < s.len && _.pos < _.out.len) {
            _.out[_.pos] = s[i];
            _.pos = _.pos + 1;
            i = i + 1;
        }
    }

    fn pushU32(*_, val: u32) {
        if (val == 0) {
            _.pushByte(0x30);
            return;
        }
        let tmp: [16]u8 = [0; 16];
        let n: usize = 0;
        let v = val;
        while (v > 0 && n < 16) {
            tmp[n] = (0x30 + (v % 10)) as u8;
            v = v / 10;
            n = n + 1;
        }
        while (n > 0) {
            n = n - 1;
            _.pushByte(tmp[n]);
        }
    }

    fn pushHex(*_, val: u32, width: usize) {
        let tmp: [8]u8 = [0; 8];
        let v = val;
        let n: usize = 0;
        while (n < 8) {
            let d = (v & 0xF) as u8;
            tmp[n] = if (d < 10) (0x30 + d) else (0x41 + (d - 10));
            v = v >> 4;
            n = n + 1;
            if (v == 0 && n >= width) {
                break;
            }
        }
        while (n > 0) {
            n = n - 1;
            _.pushByte(tmp[n]);
        }
    }

    fn fmtFlags(*_, fl: Flags) {
        let i: usize = 0;
        while (i < (fl.len as usize)) {
            let item = fl.items[i];
            if (item.kind == FlagsItemKind.Negation) {
                _.pushByte(0x2D);
            } else {
                _.pushByte(flagToByte(item.flag));
            }
            i = i + 1;
        }
    }

    fn fmtLiteral(*_, lit: AstLiteral) {
        if (lit.kind == LiteralKind.Verbatim) {
            let buf: [4]u8 = [0; 4];
            let n = utf8Encode(lit.c, buf[0..4]);
            let i: usize = 0;
            while (i < n) {
                _.pushByte(buf[i]);
                i = i + 1;
            }
            return;
        }
        if (lit.kind == LiteralKind.Meta || lit.kind == LiteralKind.Superfluous) {
            _.pushByte(0x5C);
            let buf: [4]u8 = [0; 4];
            let n = utf8Encode(lit.c, buf[0..4]);
            let i: usize = 0;
            while (i < n) {
                _.pushByte(buf[i]);
                i = i + 1;
            }
            return;
        }
        if (lit.kind == LiteralKind.Octal) {
            _.pushByte(0x5C);
            let d2 = ((lit.c >> 6) & 7) as u8;
            let d1 = ((lit.c >> 3) & 7) as u8;
            let d0 = (lit.c & 7) as u8;
            if (d2 > 0) { _.pushByte(0x30 + d2); }
            if (d2 > 0 || d1 > 0) { _.pushByte(0x30 + d1); }
            _.pushByte(0x30 + d0);
            return;
        }
        if (lit.kind == LiteralKind.HexFixed) {
            _.pushByte(0x5C);
            if (lit.hex_kind == HexLiteralKind.X) {
                _.pushByte(0x78);
                _.pushHex(lit.c, 2);
            } else if (lit.hex_kind == HexLiteralKind.UnicodeShort) {
                _.pushByte(0x75);
                _.pushHex(lit.c, 4);
            } else {
                _.pushByte(0x55);
                _.pushHex(lit.c, 8);
            }
            return;
        }
        if (lit.kind == LiteralKind.HexBrace) {
            _.pushByte(0x5C);
            if (lit.hex_kind == HexLiteralKind.X) {
                _.pushByte(0x78);
            } else if (lit.hex_kind == HexLiteralKind.UnicodeShort) {
                _.pushByte(0x75);
            } else {
                _.pushByte(0x55);
            }
            _.pushByte(0x7B);
            _.pushHex(lit.c, 1);
            _.pushByte(0x7D);
            return;
        }
        // Special
        _.pushByte(0x5C);
        if (lit.special_kind == SpecialLiteralKind.Bell) { _.pushByte(0x61); }
        else if (lit.special_kind == SpecialLiteralKind.FormFeed) { _.pushByte(0x66); }
        else if (lit.special_kind == SpecialLiteralKind.Tab) { _.pushByte(0x74); }
        else if (lit.special_kind == SpecialLiteralKind.LineFeed) { _.pushByte(0x6E); }
        else if (lit.special_kind == SpecialLiteralKind.CarriageReturn) { _.pushByte(0x72); }
        else if (lit.special_kind == SpecialLiteralKind.VerticalTab) { _.pushByte(0x76); }
        else { _.pushByte(0x20); }
    }
}

impl AstVisitor for AstPrinterWriter {
    fn start(*_) {}

    fn visitPre(*_, arena: AstArena, node_id: u32): bool {
        let node = arena.nodes[node_id as usize];
        if (node.kind == AstKind.Group) {
            if (node.group.kind == GroupKind.CaptureIndex) {
                _.pushByte(0x28);
            } else if (node.group.kind == GroupKind.CaptureName) {
                if (node.group.capture_name.starts_with_p) {
                    _.pushStr("(?P<");
                } else {
                    _.pushStr("(?<");
                }
                _.pushStr(node.group.capture_name.name);
                _.pushByte(0x3E);
            } else {
                _.pushStr("(?");
                _.fmtFlags(node.group.flags);
                _.pushByte(0x3A);
            }
        } else if (node.kind == AstKind.ClassBracketed) {
            _.pushByte(0x5B);
            if (node.class_bracketed.negated) {
                _.pushByte(0x5E);
            }
        }
        return true;
    }

    fn visitPost(*_, arena: AstArena, node_id: u32): bool {
        let node = arena.nodes[node_id as usize];
        if (node.kind == AstKind.Flags) {
            _.pushStr("(?");
            _.fmtFlags(node.set_flags.flags);
            _.pushByte(0x29);
        } else if (node.kind == AstKind.Literal) {
            _.fmtLiteral(node.literal);
        } else if (node.kind == AstKind.Dot) {
            _.pushByte(0x2E);
        } else if (node.kind == AstKind.Assertion) {
            let ak = node.assertion.kind;
            if (ak == AssertionKind.StartLine) { _.pushByte(0x5E); }
            else if (ak == AssertionKind.EndLine) { _.pushByte(0x24); }
            else if (ak == AssertionKind.StartText) { _.pushStr("\\A"); }
            else if (ak == AssertionKind.EndText) { _.pushStr("\\z"); }
            else if (ak == AssertionKind.WordBoundary) { _.pushStr("\\b"); }
            else if (ak == AssertionKind.NotWordBoundary) { _.pushStr("\\B"); }
            else if (ak == AssertionKind.WordBoundaryStart) { _.pushStr("\\b{start}"); }
            else if (ak == AssertionKind.WordBoundaryEnd) { _.pushStr("\\b{end}"); }
            else if (ak == AssertionKind.WordBoundaryStartAngle) { _.pushStr("\\<"); }
            else if (ak == AssertionKind.WordBoundaryEndAngle) { _.pushStr("\\>"); }
            else if (ak == AssertionKind.WordBoundaryStartHalf) { _.pushStr("\\b{start-half}"); }
            else { _.pushStr("\\b{end-half}"); }
        } else if (node.kind == AstKind.ClassPerl) {
            let cp = node.class_perl;
            if (cp.kind == ClassPerlKind.Digit) {
                _.pushStr(if (cp.negated) "\\D" else "\\d");
            } else if (cp.kind == ClassPerlKind.Space) {
                _.pushStr(if (cp.negated) "\\S" else "\\s");
            } else {
                _.pushStr(if (cp.negated) "\\W" else "\\w");
            }
        } else if (node.kind == AstKind.ClassUnicode) {
            let cu = node.class_unicode;
            _.pushStr(if (cu.negated) "\\P" else "\\p");
            if (cu.kind == ClassUnicodeKind.OneLetter) {
                _.pushByte(cu.one_letter as u8);
            } else if (cu.kind == ClassUnicodeKind.Named) {
                _.pushByte(0x7B);
                _.pushStr(cu.name);
                _.pushByte(0x7D);
            } else {
                _.pushByte(0x7B);
                _.pushStr(cu.name);
                if (cu.op == ClassUnicodeOpKind.Equal) { _.pushByte(0x3D); }
                else if (cu.op == ClassUnicodeOpKind.Colon) { _.pushByte(0x3A); }
                else { _.pushStr("!="); }
                _.pushStr(cu.value);
                _.pushByte(0x7D);
            }
        } else if (node.kind == AstKind.ClassBracketed) {
            _.pushByte(0x5D);
        } else if (node.kind == AstKind.Repetition) {
            let op = node.repetition.op;
            if (op.kind == RepetitionKind.ZeroOrOne) { _.pushByte(0x3F); }
            else if (op.kind == RepetitionKind.ZeroOrMore) { _.pushByte(0x2A); }
            else if (op.kind == RepetitionKind.OneOrMore) { _.pushByte(0x2B); }
            else if (op.kind == RepetitionKind.RangeExact) {
                _.pushByte(0x7B);
                _.pushU32(op.min);
                _.pushByte(0x7D);
            } else if (op.kind == RepetitionKind.RangeAtLeast) {
                _.pushByte(0x7B);
                _.pushU32(op.min);
                _.pushStr(",}");
            } else {
                _.pushByte(0x7B);
                _.pushU32(op.min);
                _.pushByte(0x2C);
                _.pushU32(op.max);
                _.pushByte(0x7D);
            }
            if (!node.repetition.greedy) {
                _.pushByte(0x3F);
            }
        } else if (node.kind == AstKind.Group) {
            _.pushByte(0x29);
        }
        return true;
    }

    fn visitAlternationIn(*_): bool {
        _.pushByte(0x7C);
        return true;
    }

    fn visitConcatIn(*_): bool {
        return true;
    }

    fn visitClassSetItemPre(*_, arena: AstArena, item_id: u32): bool {
        let item = arena.class_items[item_id as usize];
        if (item.kind == ClassSetItemKind.Bracketed) {
            _.pushByte(0x5B);
        }
        return true;
    }

    fn visitClassSetItemPost(*_, arena: AstArena, item_id: u32): bool {
        let item = arena.class_items[item_id as usize];
        if (item.kind == ClassSetItemKind.Literal) {
            _.fmtLiteral(item.literal);
        } else if (item.kind == ClassSetItemKind.Range) {
            _.fmtLiteral(item.literal);
            _.pushByte(0x2D);
            _.fmtLiteral(item.range_end);
        } else if (item.kind == ClassSetItemKind.Ascii) {
            _.pushStr("[:");
            if (item.ascii.negated) { _.pushByte(0x5E); }
            _.pushStr(classAsciiKindName(item.ascii.kind));
            _.pushStr(":]");
        } else if (item.kind == ClassSetItemKind.Perl) {
            let cp = item.perl;
            if (cp.kind == ClassPerlKind.Digit) {
                _.pushStr(if (cp.negated) "\\D" else "\\d");
            } else if (cp.kind == ClassPerlKind.Space) {
                _.pushStr(if (cp.negated) "\\S" else "\\s");
            } else {
                _.pushStr(if (cp.negated) "\\W" else "\\w");
            }
        } else if (item.kind == ClassSetItemKind.Unicode) {
            let cu = item.unicode;
            _.pushStr(if (cu.negated) "\\P" else "\\p");
            if (cu.kind == ClassUnicodeKind.OneLetter) {
                _.pushByte(cu.one_letter as u8);
            } else {
                _.pushByte(0x7B);
                _.pushStr(cu.name);
                _.pushByte(0x7D);
            }
        } else if (item.kind == ClassSetItemKind.Bracketed) {
            _.pushByte(0x5D);
        }
        return true;
    }

    fn visitClassSetBinaryOpPre(*_, arena: AstArena, set_id: u32): bool {
        return true;
    }

    fn visitClassSetBinaryOpPost(*_, arena: AstArena, set_id: u32): bool {
        return true;
    }

    fn visitClassSetBinaryOpIn(*_, arena: AstArena, set_id: u32): bool {
        let cs = arena.class_sets[set_id as usize];
        if (cs.op == ClassSetBinaryOpKind.Intersection) { _.pushStr("&&"); }
        else if (cs.op == ClassSetBinaryOpKind.Difference) { _.pushStr("--"); }
        else { _.pushStr("~~"); }
        return true;
    }
}
