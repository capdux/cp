// KaTeX Environments Registry & Array/Matrix/CD Specification
// Ported from src/defineEnvironment.ts, src/environments/array.ts, src/environments/cd.ts
const std = @import("std");
import { ColSpec, ColAlignType } from "./nodes.cp";

pub enum EnvKind {
    array_env,
    matrix_env,
    cases_env,
    aligned_env,
    gathered_env,
    equation_env,
    subarray_env,
    cd_env,
}

pub struct EnvironmentSpec {
    name: []const u8,
    kind: EnvKind,
    numArgs: u8 = 0,
    leftDelim: []const u8 = "",
    rightDelim: []const u8 = "",
    defaultAlign: u8 = 'c',
    arraystretch: f64 = 1.0,
    addJot: bool = false,
    hskipBeforeAndAfter: bool = false,
    colSeparationType: []const u8 = "align",
    autoTag: bool = false,
    displayStyle: bool = false,
    scriptStyle: bool = false,
}

pub const ENVIRONMENT_SPECS: [29]EnvironmentSpec = [
    EnvironmentSpec{ name: "array", kind: .array_env, numArgs: 1, hskipBeforeAndAfter: true, colSeparationType: "align" },
    EnvironmentSpec{ name: "darray", kind: .array_env, numArgs: 1, hskipBeforeAndAfter: true, colSeparationType: "align", displayStyle: true },
    EnvironmentSpec{ name: "matrix", kind: .matrix_env, colSeparationType: "align" },
    EnvironmentSpec{ name: "pmatrix", kind: .matrix_env, leftDelim: "(", rightDelim: ")", colSeparationType: "align" },
    EnvironmentSpec{ name: "bmatrix", kind: .matrix_env, leftDelim: "[", rightDelim: "]", colSeparationType: "align" },
    EnvironmentSpec{ name: "Bmatrix", kind: .matrix_env, leftDelim: "\\{", rightDelim: "\\}", colSeparationType: "align" },
    EnvironmentSpec{ name: "vmatrix", kind: .matrix_env, leftDelim: "|", rightDelim: "|", colSeparationType: "align" },
    EnvironmentSpec{ name: "Vmatrix", kind: .matrix_env, leftDelim: "\\Vert", rightDelim: "\\Vert", colSeparationType: "align" },
    EnvironmentSpec{ name: "matrix*", kind: .matrix_env, colSeparationType: "align" },
    EnvironmentSpec{ name: "pmatrix*", kind: .matrix_env, leftDelim: "(", rightDelim: ")", colSeparationType: "align" },
    EnvironmentSpec{ name: "bmatrix*", kind: .matrix_env, leftDelim: "[", rightDelim: "]", colSeparationType: "align" },
    EnvironmentSpec{ name: "Bmatrix*", kind: .matrix_env, leftDelim: "\\{", rightDelim: "\\}", colSeparationType: "align" },
    EnvironmentSpec{ name: "vmatrix*", kind: .matrix_env, leftDelim: "|", rightDelim: "|", colSeparationType: "align" },
    EnvironmentSpec{ name: "Vmatrix*", kind: .matrix_env, leftDelim: "\\Vert", rightDelim: "\\Vert", colSeparationType: "align" },
    EnvironmentSpec{ name: "smallmatrix", kind: .matrix_env, arraystretch: 0.5, colSeparationType: "small", scriptStyle: true },
    EnvironmentSpec{ name: "cases", kind: .cases_env, leftDelim: "\\{", rightDelim: ".", defaultAlign: 'l', arraystretch: 1.2, colSeparationType: "align" },
    EnvironmentSpec{ name: "rcases", kind: .cases_env, leftDelim: ".", rightDelim: "\\}", defaultAlign: 'l', arraystretch: 1.2, colSeparationType: "align" },
    EnvironmentSpec{ name: "dcases", kind: .cases_env, leftDelim: "\\{", rightDelim: ".", defaultAlign: 'l', arraystretch: 1.2, colSeparationType: "align", displayStyle: true },
    EnvironmentSpec{ name: "drcases", kind: .cases_env, leftDelim: ".", rightDelim: "\\}", defaultAlign: 'l', arraystretch: 1.2, colSeparationType: "align", displayStyle: true },
    EnvironmentSpec{ name: "aligned", kind: .aligned_env, addJot: true, colSeparationType: "align", displayStyle: true },
    EnvironmentSpec{ name: "alignedat", kind: .aligned_env, numArgs: 1, addJot: true, colSeparationType: "alignat", displayStyle: true },
    EnvironmentSpec{ name: "align", kind: .aligned_env, addJot: true, colSeparationType: "align", autoTag: true, displayStyle: true },
    EnvironmentSpec{ name: "align*", kind: .aligned_env, addJot: true, colSeparationType: "align", displayStyle: true },
    EnvironmentSpec{ name: "alignat", kind: .aligned_env, numArgs: 1, addJot: true, colSeparationType: "alignat", autoTag: true, displayStyle: true },
    EnvironmentSpec{ name: "alignat*", kind: .aligned_env, numArgs: 1, addJot: true, colSeparationType: "alignat", displayStyle: true },
    EnvironmentSpec{ name: "gathered", kind: .gathered_env, addJot: true, colSeparationType: "gather", displayStyle: true },
    EnvironmentSpec{ name: "gather", kind: .gathered_env, addJot: true, colSeparationType: "gather", autoTag: true, displayStyle: true },
    EnvironmentSpec{ name: "gather*", kind: .gathered_env, addJot: true, colSeparationType: "gather", displayStyle: true },
    EnvironmentSpec{ name: "CD", kind: .cd_env, colSeparationType: "CD", displayStyle: true },
];

pub fn lookupEnvironment(name: []const u8): EnvironmentSpec? {
    for (spec of ENVIRONMENT_SPECS) {
        if (std.mem.eql(u8, spec.name, name)) return spec;
    }
    if (std.mem.eql(u8, name, "equation")) {
        return EnvironmentSpec{ name: "equation", kind: .equation_env, autoTag: true, displayStyle: true };
    }
    if (std.mem.eql(u8, name, "equation*")) {
        return EnvironmentSpec{ name: "equation*", kind: .equation_env, displayStyle: true };
    }
    if (std.mem.eql(u8, name, "split")) {
        return EnvironmentSpec{ name: "split", kind: .aligned_env, addJot: true, colSeparationType: "align", displayStyle: true };
    }
    if (std.mem.eql(u8, name, "subarray")) {
        return EnvironmentSpec{ name: "subarray", kind: .subarray_env, numArgs: 1, arraystretch: 0.5, colSeparationType: "small", scriptStyle: true };
    }
    return null;
}

/// Parse an array column alignment specification string like "l|c:r".
pub fn parseColSpecString(
    allocator: std.mem.Allocator,
    specStr: []const u8,
    outCols: *std.ArrayListUnmanaged(ColSpec),
): !void {
    let i: usize = 0;
    while (i < specStr.len) {
        const c = specStr[i];
        if (c == 'l' || c == 'c' || c == 'r') {
            try outCols.append(allocator, ColSpec{
                kind: .align_col,
                alignChar: c,
            });
        } else if (c == '|') {
            try outCols.append(allocator, ColSpec{
                kind: .separator,
                separator: "|",
            });
        } else if (c == ':') {
            try outCols.append(allocator, ColSpec{
                kind: .separator,
                separator: ":",
            });
        } else if (c == ' ' || c == '\t') {
            // ignore whitespace
        }
        i += 1;
    }
}

/// Generate default column alignment specs for aligned/cases/matrix environments.
pub fn generateDefaultCols(
    allocator: std.mem.Allocator,
    env: EnvironmentSpec,
    maxCols: usize,
    outCols: *std.ArrayListUnmanaged(ColSpec),
): !void {
    let c: usize = 0;
    while (c < maxCols) {
        if (env.kind == .aligned_env) {
            // Alternating right/left alignment: r l r l ...
            const alignChar: u8 = if ((c % 2) == 0) 'r' else 'l';
            const pregap: f64? = if (c == 0) 0.0 else if ((c % 2) == 0) 1.0 else 0.0;
            try outCols.append(allocator, ColSpec{
                kind: .align_col,
                alignChar: alignChar,
                pregap: pregap,
                postgap: 0.0,
            });
        } else if (env.kind == .cases_env) {
            try outCols.append(allocator, ColSpec{
                kind: .align_col,
                alignChar: 'l',
                pregap: if (c == 0) 0.0 else 1.0,
                postgap: 0.0,
            });
        } else {
            try outCols.append(allocator, ColSpec{
                kind: .align_col,
                alignChar: env.defaultAlign,
            });
        }
        c += 1;
    }
}
