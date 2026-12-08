// KaTeX Extended Macro Packs (AMSmath, Physics, Braket, Mathtools) & Macro Utilities
const std = @import("std");
import { UserMacro } from "./settings.cp";
import { Namespace } from "./namespace.cp";
import { MacroDefinition, countMacroArgs } from "./macros.cp";
import { isAsciiAlpha } from "./utils.cp";

pub const AMS_EXTENDED_MACROS: [32]UserMacro = [
    UserMacro{ name: "\\RR", expansion: "\\mathbb{R}" },
    UserMacro{ name: "\\NN", expansion: "\\mathbb{N}" },
    UserMacro{ name: "\\ZZ", expansion: "\\mathbb{Z}" },
    UserMacro{ name: "\\QQ", expansion: "\\mathbb{Q}" },
    UserMacro{ name: "\\CC", expansion: "\\mathbb{C}" },
    UserMacro{ name: "\\FF", expansion: "\\mathbb{F}" },
    UserMacro{ name: "\\HH", expansion: "\\mathbb{H}" },
    UserMacro{ name: "\\EE", expansion: "\\mathbb{E}" },
    UserMacro{ name: "\\PP", expansion: "\\mathbb{P}" },
    UserMacro{ name: "\\eps", expansion: "\\varepsilon" },
    UserMacro{ name: "\\vphi", expansion: "\\varphi" },
    UserMacro{ name: "\\abs", expansion: "\\left|#1\\right|" },
    UserMacro{ name: "\\norm", expansion: "\\left\\|#1\\right\\|" },
    UserMacro{ name: "\\ceil", expansion: "\\left\\lceil#1\\right\\rceil" },
    UserMacro{ name: "\\floor", expansion: "\\left\\lfloor#1\\right\\rfloor" },
    UserMacro{ name: "\\inner", expansion: "\\left\\langle#1,#2\\right\\rangle" },
    UserMacro{ name: "\\dd", expansion: "\\mathrm{d}" },
    UserMacro{ name: "\\dv", expansion: "\\frac{\\mathrm{d}#1}{\\mathrm{d}#2}" },
    UserMacro{ name: "\\pdv", expansion: "\\frac{\\partial#1}{\\partial#2}" },
    UserMacro{ name: "\\grad", expansion: "\\nabla" },
    UserMacro{ name: "\\divg", expansion: "\\nabla\\cdot" },
    UserMacro{ name: "\\curl", expansion: "\\nabla\\times" },
    UserMacro{ name: "\\laplacian", expansion: "\\nabla^{2}" },
    UserMacro{ name: "\\tr", expansion: "\\operatorname{tr}" },
    UserMacro{ name: "\\rank", expansion: "\\operatorname{rank}" },
    UserMacro{ name: "\\diag", expansion: "\\operatorname{diag}" },
    UserMacro{ name: "\\sgn", expansion: "\\operatorname{sgn}" },
    UserMacro{ name: "\\argmax", expansion: "\\operatorname*{arg\\,max}" },
    UserMacro{ name: "\\argmin", expansion: "\\operatorname*{arg\\,min}" },
    UserMacro{ name: "\\Var", expansion: "\\operatorname{Var}" },
    UserMacro{ name: "\\Cov", expansion: "\\operatorname{Cov}" },
    UserMacro{ name: "\\supp", expansion: "\\operatorname{supp}" },
];

pub const PHYSICS_BRAKET_MACROS: [14]UserMacro = [
    UserMacro{ name: "\\bra", expansion: "\\left\\langle#1\\right|" },
    UserMacro{ name: "\\ket", expansion: "\\left|#1\\right\\rangle" },
    UserMacro{ name: "\\braket", expansion: "\\left\\langle#1\\middle|#2\\right\\rangle" },
    UserMacro{ name: "\\ketbra", expansion: "\\left|#1\\right\\rangle\\left\\langle#2\\right|" },
    UserMacro{ name: "\\mel", expansion: "\\left\\langle#1\\middle|#2\\middle|#3\\right\\rangle" },
    UserMacro{ name: "\\ev", expansion: "\\left\\langle#1\\right\\rangle" },
    UserMacro{ name: "\\comm", expansion: "\\left[#1,#2\\right]" },
    UserMacro{ name: "\\acomm", expansion: "\\left\\{#1,#2\\right\\}" },
    UserMacro{ name: "\\pb", expansion: "\\left\\{#1,#2\\right\\}" },
    UserMacro{ name: "\\order", expansion: "\\mathcal{O}\\left(#1\\right)" },
    UserMacro{ name: "\\Re", expansion: "\\operatorname{Re}" },
    UserMacro{ name: "\\Im", expansion: "\\operatorname{Im}" },
    UserMacro{ name: "\\Res", expansion: "\\operatorname{Res}" },
    UserMacro{ name: "\\pv", expansion: "\\operatorname{p.v.}" },
];

pub fn registerMacroPack(ns: *Namespace, pack: []const UserMacro, global: bool): !void {
    for (m of pack) {
        try ns.set(m.name, MacroDefinition.fromString(m.expansion), global);
    }
}

pub fn registerAmsMacros(ns: *Namespace): !void {
    try registerMacroPack(ns, &AMS_EXTENDED_MACROS, true);
}

pub fn registerPhysicsMacros(ns: *Namespace): !void {
    try registerMacroPack(ns, &PHYSICS_BRAKET_MACROS, true);
}

/// Validate a TeX macro name (must start with `\` followed by letters or single non-letter).
pub fn isValidMacroName(name: []const u8): bool {
    if (name.len < 2 || name[0] != '\\') return false;
    if (name.len == 2) return true;
    let i: usize = 1;
    while (i < name.len) {
        if (!isAsciiAlpha(name[i]) && name[i] != '@') return false;
        i += 1;
    }
    return true;
}

pub struct MacroInfo {
    name: []const u8,
    numArgs: usize,
    isValidName: bool,
    hasSelfRef: bool,
}

/// Inspect a user macro definition for argument count and potential self-recursion.
pub fn inspectUserMacro(m: UserMacro): MacroInfo {
    return MacroInfo{
        name: m.name,
        numArgs: countMacroArgs(m.expansion),
        isValidName: isValidMacroName(m.name),
        hasSelfRef: std.mem.indexOf(u8, m.expansion, m.name) != null,
    };
}
