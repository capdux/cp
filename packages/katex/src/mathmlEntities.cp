// KaTeX W3C MathML Operator Dictionary & Entity Helpers
const std = @import("std");

pub enum OperatorForm {
    prefix,
    infix,
    postfix,

    pub fn toString(): []const u8 {
        return switch (_) {
            .prefix => "prefix",
            .infix => "infix",
            .postfix => "postfix",
        };
    }
}

pub struct MathMLOperatorSpec {
    glyph: []const u8,
    form: OperatorForm,
    lspaceMu: u8,
    rspaceMu: u8,
    stretchy: bool = false,
    symmetric: bool = false,
    largeop: bool = false,
    movablelimits: bool = false,
    fence: bool = false,
    separator: bool = false,
    accent: bool = false,
}

// Core W3C MathML 3.0 Operator Dictionary entries used by KaTeX MathML output
pub const MATHML_OPERATORS: [110]MathMLOperatorSpec = [
    // Fences
    MathMLOperatorSpec{ glyph: "(", form: .prefix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: ")", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "[", form: .prefix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "]", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "{", form: .prefix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "}", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "|", form: .infix, lspaceMu: 2, rspaceMu: 2, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "\xe2\x80\x96", form: .infix, lspaceMu: 2, rspaceMu: 2, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "\xe2\x9f\xa8", form: .prefix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "\xe2\x9f\xa9", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8c\x88", form: .prefix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8c\x89", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8c\x8a", form: .prefix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8c\x8b", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, symmetric: true, fence: true },

    // Separators & Punctuation
    MathMLOperatorSpec{ glyph: ",", form: .infix, lspaceMu: 0, rspaceMu: 3, separator: true },
    MathMLOperatorSpec{ glyph: ";", form: .infix, lspaceMu: 0, rspaceMu: 3, separator: true },
    MathMLOperatorSpec{ glyph: ":", form: .infix, lspaceMu: 1, rspaceMu: 2 },
    MathMLOperatorSpec{ glyph: "!", form: .postfix, lspaceMu: 1, rspaceMu: 0 },
    MathMLOperatorSpec{ glyph: "'", form: .postfix, lspaceMu: 0, rspaceMu: 0 },
    MathMLOperatorSpec{ glyph: "\xe2\x80\xb2", form: .postfix, lspaceMu: 0, rspaceMu: 0 },

    // Arithmetic & Binary Operators
    MathMLOperatorSpec{ glyph: "+", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "-", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x92", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "*", form: .infix, lspaceMu: 3, rspaceMu: 3 },
    MathMLOperatorSpec{ glyph: "/", form: .infix, lspaceMu: 1, rspaceMu: 1, stretchy: true },
    MathMLOperatorSpec{ glyph: "\xc2\xb1", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x93", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xc3\x97", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xc3\xb7", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xc2\xb7", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x8b\x85", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x98", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x97", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\x95", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\x96", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\x97", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\x98", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\x99", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xa9", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xaa", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xa7", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xa8", form: .infix, lspaceMu: 4, rspaceMu: 4 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x96", form: .infix, lspaceMu: 4, rspaceMu: 4 },

    // Relations
    MathMLOperatorSpec{ glyph: "=", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "<", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: ">", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\xa0", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\xa4", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\xa5", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\xa1", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\x88", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\x85", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\x83", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xbc", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x9d", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x88", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x89", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x8b", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\x82", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\x83", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\x86", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\x87", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\xaa", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\xab", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\xba", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x89\xbb", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\xa2", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\xa3", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\xa8", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x8a\xa5", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xa3", form: .infix, lspaceMu: 5, rspaceMu: 5 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xa5", form: .infix, lspaceMu: 5, rspaceMu: 5 },

    // Arrows
    MathMLOperatorSpec{ glyph: "\xe2\x86\x90", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xe2\x86\x92", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xe2\x86\x94", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xe2\x87\x90", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true },
    MathMLOperatorSpec{ glyph: "\xe2\x87\x92", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true },
    MathMLOperatorSpec{ glyph: "\xe2\x87\x94", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true },
    MathMLOperatorSpec{ glyph: "\xe2\x86\xa6", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true },
    MathMLOperatorSpec{ glyph: "\xe2\x86\x91", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true },
    MathMLOperatorSpec{ glyph: "\xe2\x86\x93", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true },
    MathMLOperatorSpec{ glyph: "\xe2\x86\x95", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true },
    MathMLOperatorSpec{ glyph: "\xe2\x87\x8c", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true },
    MathMLOperatorSpec{ glyph: "\xe2\x87\x8b", form: .infix, lspaceMu: 5, rspaceMu: 5, stretchy: true },

    // Big Operators
    MathMLOperatorSpec{ glyph: "\xe2\x88\x91", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x8f", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x90", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xab", form: .prefix, lspaceMu: 0, rspaceMu: 1, symmetric: true, largeop: true },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xac", form: .prefix, lspaceMu: 0, rspaceMu: 1, symmetric: true, largeop: true },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xad", form: .prefix, lspaceMu: 0, rspaceMu: 1, symmetric: true, largeop: true },
    MathMLOperatorSpec{ glyph: "\xe2\x88\xae", form: .prefix, lspaceMu: 0, rspaceMu: 1, symmetric: true, largeop: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8b\x82", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8b\x83", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8b\x80", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8b\x81", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\xa8\x80", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\xa8\x81", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\xa8\x82", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\xa8\x84", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },
    MathMLOperatorSpec{ glyph: "\xe2\xa8\x86", form: .prefix, lspaceMu: 1, rspaceMu: 2, symmetric: true, largeop: true, movablelimits: true },

    // Accents & Braces
    MathMLOperatorSpec{ glyph: "^", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "~", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xc2\xaf", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xe2\x80\xbe", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8f\x9e", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8f\x9f", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8e\xb4", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xe2\x8e\xb5", form: .postfix, lspaceMu: 0, rspaceMu: 0, stretchy: true, accent: true },
    MathMLOperatorSpec{ glyph: "\xc2\xac", form: .prefix, lspaceMu: 2, rspaceMu: 1 },
    MathMLOperatorSpec{ glyph: "\xe2\x88\x80", form: .prefix, lspaceMu: 2, rspaceMu: 1 },
];

pub fn lookupMathMLOperator(glyph: []const u8): MathMLOperatorSpec? {
    for (op of MATHML_OPERATORS) {
        if (std.mem.eql(u8, op.glyph, glyph)) return op;
    }
    return null;
}

pub fn isMathMLFence(glyph: []const u8): bool {
    if (op := lookupMathMLOperator(glyph)) return op.fence;
    return false;
}

pub fn isMathMLStretchy(glyph: []const u8): bool {
    if (op := lookupMathMLOperator(glyph)) return op.stretchy;
    return false;
}

pub fn isMathMLLargeOp(glyph: []const u8): bool {
    if (op := lookupMathMLOperator(glyph)) return op.largeop;
    return false;
}
