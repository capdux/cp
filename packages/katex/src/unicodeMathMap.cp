// KaTeX Bidirectional LaTeX <-> Unicode Math Conversion Table
const std = @import("std");
import { Settings } from "./settings.cp";
import { Lexer } from "./lexer.cp";

pub struct TexUnicodePair {
    tex: []const u8,
    unicode: []const u8,
}

pub const TEX_UNICODE_MAP: [140]TexUnicodePair = [
    // Lowercase Greek
    TexUnicodePair{ tex: "\\alpha", unicode: "\xce\xb1" },
    TexUnicodePair{ tex: "\\beta", unicode: "\xce\xb2" },
    TexUnicodePair{ tex: "\\gamma", unicode: "\xce\xb3" },
    TexUnicodePair{ tex: "\\delta", unicode: "\xce\xb4" },
    TexUnicodePair{ tex: "\\epsilon", unicode: "\xcf\xb5" },
    TexUnicodePair{ tex: "\\varepsilon", unicode: "\xce\xb5" },
    TexUnicodePair{ tex: "\\zeta", unicode: "\xce\xb6" },
    TexUnicodePair{ tex: "\\eta", unicode: "\xce\xb7" },
    TexUnicodePair{ tex: "\\theta", unicode: "\xce\xb8" },
    TexUnicodePair{ tex: "\\vartheta", unicode: "\xcf\x91" },
    TexUnicodePair{ tex: "\\iota", unicode: "\xce\xb9" },
    TexUnicodePair{ tex: "\\kappa", unicode: "\xce\xba" },
    TexUnicodePair{ tex: "\\lambda", unicode: "\xce\xbb" },
    TexUnicodePair{ tex: "\\mu", unicode: "\xce\xbc" },
    TexUnicodePair{ tex: "\\nu", unicode: "\xce\xbd" },
    TexUnicodePair{ tex: "\\xi", unicode: "\xce\xbe" },
    TexUnicodePair{ tex: "\\pi", unicode: "\xcf\x80" },
    TexUnicodePair{ tex: "\\varpi", unicode: "\xcf\x96" },
    TexUnicodePair{ tex: "\\rho", unicode: "\xcf\x81" },
    TexUnicodePair{ tex: "\\varrho", unicode: "\xcf\xb1" },
    TexUnicodePair{ tex: "\\sigma", unicode: "\xcf\x83" },
    TexUnicodePair{ tex: "\\varsigma", unicode: "\xcf\x82" },
    TexUnicodePair{ tex: "\\tau", unicode: "\xcf\x84" },
    TexUnicodePair{ tex: "\\upsilon", unicode: "\xcf\x85" },
    TexUnicodePair{ tex: "\\phi", unicode: "\xcf\x95" },
    TexUnicodePair{ tex: "\\varphi", unicode: "\xcf\x86" },
    TexUnicodePair{ tex: "\\chi", unicode: "\xcf\x87" },
    TexUnicodePair{ tex: "\\psi", unicode: "\xcf\x88" },
    TexUnicodePair{ tex: "\\omega", unicode: "\xcf\x89" },

    // Uppercase Greek
    TexUnicodePair{ tex: "\\Gamma", unicode: "\xce\x93" },
    TexUnicodePair{ tex: "\\Delta", unicode: "\xce\x94" },
    TexUnicodePair{ tex: "\\Theta", unicode: "\xce\x98" },
    TexUnicodePair{ tex: "\\Lambda", unicode: "\xce\x9b" },
    TexUnicodePair{ tex: "\\Xi", unicode: "\xce\x9e" },
    TexUnicodePair{ tex: "\\Pi", unicode: "\xce\xa0" },
    TexUnicodePair{ tex: "\\Sigma", unicode: "\xce\xa3" },
    TexUnicodePair{ tex: "\\Upsilon", unicode: "\xce\xa5" },
    TexUnicodePair{ tex: "\\Phi", unicode: "\xce\xa6" },
    TexUnicodePair{ tex: "\\Psi", unicode: "\xce\xa8" },
    TexUnicodePair{ tex: "\\Omega", unicode: "\xce\xa9" },

    // Binary & Arithmetic Operators
    TexUnicodePair{ tex: "\\pm", unicode: "\xc2\xb1" },
    TexUnicodePair{ tex: "\\mp", unicode: "\xe2\x88\x93" },
    TexUnicodePair{ tex: "\\times", unicode: "\xc3\x97" },
    TexUnicodePair{ tex: "\\div", unicode: "\xc3\xb7" },
    TexUnicodePair{ tex: "\\cdot", unicode: "\xe2\x8b\x85" },
    TexUnicodePair{ tex: "\\ast", unicode: "\xe2\x88\x97" },
    TexUnicodePair{ tex: "\\star", unicode: "\xe2\x8b\x86" },
    TexUnicodePair{ tex: "\\circ", unicode: "\xe2\x88\x98" },
    TexUnicodePair{ tex: "\\bullet", unicode: "\xe2\x88\x99" },
    TexUnicodePair{ tex: "\\oplus", unicode: "\xe2\x8a\x95" },
    TexUnicodePair{ tex: "\\ominus", unicode: "\xe2\x8a\x96" },
    TexUnicodePair{ tex: "\\otimes", unicode: "\xe2\x8a\x97" },
    TexUnicodePair{ tex: "\\oslash", unicode: "\xe2\x8a\x98" },
    TexUnicodePair{ tex: "\\odot", unicode: "\xe2\x8a\x99" },
    TexUnicodePair{ tex: "\\cap", unicode: "\xe2\x88\xa9" },
    TexUnicodePair{ tex: "\\cup", unicode: "\xe2\x88\xaa" },
    TexUnicodePair{ tex: "\\wedge", unicode: "\xe2\x88\xa7" },
    TexUnicodePair{ tex: "\\vee", unicode: "\xe2\x88\xa8" },
    TexUnicodePair{ tex: "\\setminus", unicode: "\xe2\x88\x96" },
    TexUnicodePair{ tex: "\\dagger", unicode: "\xe2\x80\xa0" },
    TexUnicodePair{ tex: "\\ddagger", unicode: "\xe2\x80\xa1" },
    TexUnicodePair{ tex: "\\wr", unicode: "\xe2\x89\x80" },

    // Relations
    TexUnicodePair{ tex: "\\neq", unicode: "\xe2\x89\xa0" },
    TexUnicodePair{ tex: "\\ne", unicode: "\xe2\x89\xa0" },
    TexUnicodePair{ tex: "\\leq", unicode: "\xe2\x89\xa4" },
    TexUnicodePair{ tex: "\\le", unicode: "\xe2\x89\xa4" },
    TexUnicodePair{ tex: "\\geq", unicode: "\xe2\x89\xa5" },
    TexUnicodePair{ tex: "\\ge", unicode: "\xe2\x89\xa5" },
    TexUnicodePair{ tex: "\\equiv", unicode: "\xe2\x89\xa1" },
    TexUnicodePair{ tex: "\\approx", unicode: "\xe2\x89\x88" },
    TexUnicodePair{ tex: "\\cong", unicode: "\xe2\x89\x85" },
    TexUnicodePair{ tex: "\\simeq", unicode: "\xe2\x89\x83" },
    TexUnicodePair{ tex: "\\sim", unicode: "\xe2\x88\xbc" },
    TexUnicodePair{ tex: "\\propto", unicode: "\xe2\x88\x9d" },
    TexUnicodePair{ tex: "\\ll", unicode: "\xe2\x89\xaa" },
    TexUnicodePair{ tex: "\\gg", unicode: "\xe2\x89\xab" },
    TexUnicodePair{ tex: "\\prec", unicode: "\xe2\x89\xba" },
    TexUnicodePair{ tex: "\\succ", unicode: "\xe2\x89\xbb" },
    TexUnicodePair{ tex: "\\preceq", unicode: "\xe2\xaa\xaf" },
    TexUnicodePair{ tex: "\\succeq", unicode: "\xe2\xaa\xb0" },
    TexUnicodePair{ tex: "\\in", unicode: "\xe2\x88\x88" },
    TexUnicodePair{ tex: "\\notin", unicode: "\xe2\x88\x89" },
    TexUnicodePair{ tex: "\\ni", unicode: "\xe2\x88\x8b" },
    TexUnicodePair{ tex: "\\subset", unicode: "\xe2\x8a\x82" },
    TexUnicodePair{ tex: "\\supset", unicode: "\xe2\x8a\x83" },
    TexUnicodePair{ tex: "\\subseteq", unicode: "\xe2\x8a\x86" },
    TexUnicodePair{ tex: "\\supseteq", unicode: "\xe2\x8a\x87" },
    TexUnicodePair{ tex: "\\vdash", unicode: "\xe2\x8a\xa2" },
    TexUnicodePair{ tex: "\\dashv", unicode: "\xe2\x8a\xa3" },
    TexUnicodePair{ tex: "\\models", unicode: "\xe2\x8a\xa8" },
    TexUnicodePair{ tex: "\\perp", unicode: "\xe2\x8a\xa5" },
    TexUnicodePair{ tex: "\\mid", unicode: "\xe2\x88\xa3" },
    TexUnicodePair{ tex: "\\parallel", unicode: "\xe2\x88\xa5" },
    TexUnicodePair{ tex: "\\asymp", unicode: "\xe2\x89\x8d" },
    TexUnicodePair{ tex: "\\doteq", unicode: "\xe2\x89\x90" },

    // Arrows
    TexUnicodePair{ tex: "\\leftarrow", unicode: "\xe2\x86\x90" },
    TexUnicodePair{ tex: "\\rightarrow", unicode: "\xe2\x86\x92" },
    TexUnicodePair{ tex: "\\to", unicode: "\xe2\x86\x92" },
    TexUnicodePair{ tex: "\\leftrightarrow", unicode: "\xe2\x86\x94" },
    TexUnicodePair{ tex: "\\Leftarrow", unicode: "\xe2\x87\x90" },
    TexUnicodePair{ tex: "\\Rightarrow", unicode: "\xe2\x87\x92" },
    TexUnicodePair{ tex: "\\Leftrightarrow", unicode: "\xe2\x87\x94" },
    TexUnicodePair{ tex: "\\iff", unicode: "\xe2\x9f\xba" },
    TexUnicodePair{ tex: "\\implies", unicode: "\xe2\x9f\xb9" },
    TexUnicodePair{ tex: "\\mapsto", unicode: "\xe2\x86\xa6" },
    TexUnicodePair{ tex: "\\uparrow", unicode: "\xe2\x86\x91" },
    TexUnicodePair{ tex: "\\downarrow", unicode: "\xe2\x86\x93" },
    TexUnicodePair{ tex: "\\updownarrow", unicode: "\xe2\x86\x95" },
    TexUnicodePair{ tex: "\\nearrow", unicode: "\xe2\x86\x97" },
    TexUnicodePair{ tex: "\\searrow", unicode: "\xe2\x86\x98" },
    TexUnicodePair{ tex: "\\swarrow", unicode: "\xe2\x86\x99" },
    TexUnicodePair{ tex: "\\nwarrow", unicode: "\xe2\x86\x96" },

    // Logic, Calculus, Set Theory & Misc
    TexUnicodePair{ tex: "\\forall", unicode: "\xe2\x88\x80" },
    TexUnicodePair{ tex: "\\exists", unicode: "\xe2\x88\x83" },
    TexUnicodePair{ tex: "\\nexists", unicode: "\xe2\x88\x84" },
    TexUnicodePair{ tex: "\\emptyset", unicode: "\xe2\x88\x85" },
    TexUnicodePair{ tex: "\\varnothing", unicode: "\xe2\x88\x85" },
    TexUnicodePair{ tex: "\\infty", unicode: "\xe2\x88\x9e" },
    TexUnicodePair{ tex: "\\partial", unicode: "\xe2\x88\x82" },
    TexUnicodePair{ tex: "\\nabla", unicode: "\xe2\x88\x87" },
    TexUnicodePair{ tex: "\\neg", unicode: "\xc2\xac" },
    TexUnicodePair{ tex: "\\lnot", unicode: "\xc2\xac" },
    TexUnicodePair{ tex: "\\top", unicode: "\xe2\x8a\xa4" },
    TexUnicodePair{ tex: "\\bot", unicode: "\xe2\x8a\xa5" },
    TexUnicodePair{ tex: "\\angle", unicode: "\xe2\x88\xa0" },
    TexUnicodePair{ tex: "\\triangle", unicode: "\xe2\x96\xb3" },
    TexUnicodePair{ tex: "\\therefore", unicode: "\xe2\x88\xb4" },
    TexUnicodePair{ tex: "\\because", unicode: "\xe2\x88\xb5" },
    TexUnicodePair{ tex: "\\hbar", unicode: "\xe2\x84\x8f" },
    TexUnicodePair{ tex: "\\ell", unicode: "\xe2\x84\x93" },
    TexUnicodePair{ tex: "\\wp", unicode: "\xe2\x84\x98" },
    TexUnicodePair{ tex: "\\aleph", unicode: "\xe2\x84\xb5" },
    TexUnicodePair{ tex: "\\sum", unicode: "\xe2\x88\x91" },
    TexUnicodePair{ tex: "\\prod", unicode: "\xe2\x88\x8f" },
    TexUnicodePair{ tex: "\\int", unicode: "\xe2\x88\xab" },
    TexUnicodePair{ tex: "\\oint", unicode: "\xe2\x88\xae" },
    TexUnicodePair{ tex: "\\sqrt", unicode: "\xe2\x88\x9a" },
    TexUnicodePair{ tex: "\\ldots", unicode: "\xe2\x80\xa6" },
    TexUnicodePair{ tex: "\\cdots", unicode: "\xe2\x8b\xaf" },
    TexUnicodePair{ tex: "\\vdots", unicode: "\xe2\x8b\xae" },
];

pub fn texCommandToUnicode(cmd: []const u8): ([]const u8)? {
    for (p of TEX_UNICODE_MAP) {
        if (std.mem.eql(u8, p.tex, cmd)) return p.unicode;
    }
    return null;
}

pub fn unicodeToTexCommand(uni: []const u8): ([]const u8)? {
    for (p of TEX_UNICODE_MAP) {
        if (std.mem.eql(u8, p.unicode, uni)) return p.tex;
    }
    return null;
}

/// Convert a TeX expression into a readable Unicode plain-text approximation.
pub fn texToUnicodeText(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let lexer = Lexer.init(input, Settings.defaults());
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    while (true) {
        const tok = try lexer.lex();
        if (tok.isEof()) break;
        if (tok.isOpenBrace() || tok.isCloseBrace()) continue;
        if (tok.isControlSequence()) {
            if (u := texCommandToUnicode(tok.text)) {
                try out.appendSlice(allocator, u);
            } else {
                try out.appendSlice(allocator, tok.text);
            }
        } else {
            try out.appendSlice(allocator, tok.text);
        }
    }

    return try out.toOwnedSlice(allocator);
}
