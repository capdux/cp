// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// A regular expression printer for `HirArena`.
///
/// Formats an `HirArena` into an equivalent canonical regular expression string
/// by implementing `HirVisitor`.
/// 1:1 port of upstream `regex_syntax::hir::print`.

import {
    HirArena,
    HirClassKind,
    HirKind,
    Look,
} from "./hir_mod.cp";
import { HirHeapVisitor, HirVisitor } from "./hir_visitor.cp";
import { utf8Encode } from "./debug.cp";

/// A printer for a regular expression's high-level intermediate representation.
@[Copy, Clone, Debug]
pub struct HirPrinter {
    /// Builder placeholder (mirrors upstream `hir::print::Printer`).
    pub _reserved: u8,

    /// Creates a new `HirPrinter`.
    pub static fn new(): HirPrinter {
        return HirPrinter { _reserved: 0 };
    }

    /// Prints the HIR rooted at `arena.root` into `out`, returning bytes written.
    pub fn print(arena: HirArena, out: []u8): usize {
        let writer = HirPrinterWriter { out: out, pos: 0 };
        let driver = HirHeapVisitor.new();
        let _ok = driver.visit(arena, arena.root, *writer);
        return writer.pos;
    }
}

/// Visitor implementation that serializes HIR nodes into a byte buffer.
pub struct HirPrinterWriter {
    /// Output byte buffer.
    pub out: []u8,
    /// Current write position.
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

    fn pushHexByte(*_, b: u8) {
        let hi = (b >> 4) & 0xF;
        let lo = b & 0xF;
        _.pushStr("\\x");
        _.pushByte(if (hi < 10) (0x30 + hi) else (0x41 + (hi - 10)));
        _.pushByte(if (lo < 10) (0x30 + lo) else (0x41 + (lo - 10)));
    }

    fn pushEscapedChar(*_, cp: u32) {
        if (cp <= 0x7F) {
            let b = cp as u8;
            if (b < 0x20 || b == 0x7F) {
                _.pushHexByte(b);
                return;
            }
            if (b == 0x5C || b == 0x2E || b == 0x2B || b == 0x2A || b == 0x3F || b == 0x28 || b == 0x29 || b == 0x7C || b == 0x5B || b == 0x5D || b == 0x7B || b == 0x7D || b == 0x5E || b == 0x24 || b == 0x2D) {
                _.pushByte(0x5C);
            }
            _.pushByte(b);
            return;
        }
        let buf: [4]u8 = [0; 4];
        let n = utf8Encode(cp, buf[0..4]);
        let i: usize = 0;
        while (i < n) {
            _.pushByte(buf[i]);
            i = i + 1;
        }
    }
}

impl HirVisitor for HirPrinterWriter {
    fn start(*_) {}

    fn visitPre(*_, arena: HirArena, node_id: u32): bool {
        let node = arena.nodes[node_id as usize];
        if (node.kind == HirKind.Capture) {
            if (node.capture.name != null) {
                _.pushStr("(?P<");
                _.pushStr(node.capture.name.?);
                _.pushByte(0x3E);
            } else {
                _.pushByte(0x28);
            }
        } else if (node.kind == HirKind.Repetition) {
            let sub = arena.nodes[node.repetition.sub_id as usize];
            if (sub.kind == HirKind.Concat || sub.kind == HirKind.Alternation) {
                _.pushStr("(?:");
            }
        }
        return true;
    }

    fn visitPost(*_, arena: HirArena, node_id: u32): bool {
        let node = arena.nodes[node_id as usize];
        if (node.kind == HirKind.Literal) {
            let bytes = arena.literalBytes(node_id);
            let i: usize = 0;
            while (i < bytes.len) {
                let b = bytes[i];
                if (b < 0x20 || b >= 0x7F) {
                    _.pushHexByte(b);
                } else {
                    _.pushEscapedChar(b as u32);
                }
                i = i + 1;
            }
        } else if (node.kind == HirKind.Class) {
            let cls = arena.classes[node.class_id as usize];
            if (cls.isEmpty()) {
                _.pushStr("[^\\x00-\\xFF]");
            } else if (cls.kind == HirClassKind.Unicode) {
                _.pushByte(0x5B);
                let i: usize = 0;
                while (i < cls.unicode.set.len) {
                    let r = cls.unicode.set.ranges[i];
                    _.pushEscapedChar(r.start);
                    if (r.start != r.end) {
                        _.pushByte(0x2D);
                        _.pushEscapedChar(r.end);
                    }
                    i = i + 1;
                }
                _.pushByte(0x5D);
            } else {
                _.pushStr("(?-u:[");
                let i: usize = 0;
                while (i < cls.bytes.set.len) {
                    let r = cls.bytes.set.ranges[i];
                    _.pushHexByte(r.start as u8);
                    if (r.start != r.end) {
                        _.pushByte(0x2D);
                        _.pushHexByte(r.end as u8);
                    }
                    i = i + 1;
                }
                _.pushStr("])");
            }
        } else if (node.kind == HirKind.Look) {
            let lk = node.look;
            if (lk == Look.Start) { _.pushStr("\\A"); }
            else if (lk == Look.End) { _.pushStr("\\z"); }
            else if (lk == Look.StartLF) { _.pushStr("(?m:^)"); }
            else if (lk == Look.EndLF) { _.pushStr("(?m:$)"); }
            else if (lk == Look.StartCRLF) { _.pushStr("(?mR:^)"); }
            else if (lk == Look.EndCRLF) { _.pushStr("(?mR:$)"); }
            else if (lk == Look.WordAscii) { _.pushStr("(?-u:\\b)"); }
            else if (lk == Look.WordAsciiNegate) { _.pushStr("(?-u:\\B)"); }
            else if (lk == Look.WordUnicode) { _.pushStr("\\b"); }
            else if (lk == Look.WordUnicodeNegate) { _.pushStr("\\B"); }
            else if (lk == Look.WordStartAscii) { _.pushStr("(?-u:\\b{start})"); }
            else if (lk == Look.WordEndAscii) { _.pushStr("(?-u:\\b{end})"); }
            else if (lk == Look.WordStartUnicode) { _.pushStr("\\b{start}"); }
            else if (lk == Look.WordEndUnicode) { _.pushStr("\\b{end}"); }
            else if (lk == Look.WordStartHalfAscii) { _.pushStr("(?-u:\\b{start-half})"); }
            else if (lk == Look.WordEndHalfAscii) { _.pushStr("(?-u:\\b{end-half})"); }
            else if (lk == Look.WordStartHalfUnicode) { _.pushStr("\\b{start-half}"); }
            else { _.pushStr("\\b{end-half}"); }
        } else if (node.kind == HirKind.Capture) {
            _.pushByte(0x29);
        } else if (node.kind == HirKind.Repetition) {
            let sub = arena.nodes[node.repetition.sub_id as usize];
            if (sub.kind == HirKind.Concat || sub.kind == HirKind.Alternation) {
                _.pushByte(0x29);
            }
            let min_v = node.repetition.min;
            let max_v = node.repetition.max;
            if (min_v == 0 && max_v != null && max_v.? == 1) {
                _.pushByte(0x3F);
            } else if (min_v == 0 && max_v == null) {
                _.pushByte(0x2A);
            } else if (min_v == 1 && max_v == null) {
                _.pushByte(0x2B);
            } else if (max_v != null && max_v.? == min_v) {
                _.pushByte(0x7B);
                _.pushU32(min_v);
                _.pushByte(0x7D);
            } else if (max_v == null) {
                _.pushByte(0x7B);
                _.pushU32(min_v);
                _.pushStr(",}");
            } else {
                _.pushByte(0x7B);
                _.pushU32(min_v);
                _.pushByte(0x2C);
                _.pushU32(max_v.?);
                _.pushByte(0x7D);
            }
            if (!node.repetition.greedy) {
                _.pushByte(0x3F);
            }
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
}
