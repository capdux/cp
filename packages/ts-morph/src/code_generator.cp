// High-level TypeScript code generation: barrel files, type guards, fluent builders, mock factories, and .d.ts bundling.
import { strEq } from "cap:ascii";
import { CodeBlockWriter } from "./code_writer.cp";
import { InterfaceDeclaration, ClassDeclaration, EnumDeclaration } from "./ast_declarations.cp";
import { ManipulationSettings } from "./manipulation.cp";
import { SourceFile } from "./source_file.cp";
import { Project } from "./project.cp";
import { getDirName, getBaseName, getBaseNameWithoutExtension, isPathAncestor } from "./vfs.cp";
import { emitDeclarationFile } from "./emit.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

/// Generate a barrel `index.ts` file re-exporting all sibling `.ts` files in `dir_path`.
pub fn generateBarrelFile(
    alloc: std.mem.Allocator,
    project: *Project,
    dir_path: string,
    settings: ManipulationSettings,
): []u8! {
    let w = CodeBlockWriter.init(alloc, settings.toWriterOptions());
    defer w.deinit();

    let stems = ManagedVec<string>.init(alloc);

    for (sf of project.getSourceFiles()) {
        const fp = sf.getFilePath();
        if (!strEq(getDirName(fp), dir_path)) continue;
        const base = getBaseName(fp);
        if (strEq(base, "index.ts") or strEq(base, "index.tsx")) continue;
        if (!std.mem.endsWith(u8, base, ".ts") and !std.mem.endsWith(u8, base, ".tsx")) continue;
        try stems.push(getBaseNameWithoutExtension(fp));
    }

    // Sort alphabetically for deterministic barrel output
    let i: usize = 1;
    while (i < stems.items.len) : (i += 1) {
        const key = stems.items[i];
        let j = i;
        while (j > 0 and std.mem.order(u8, stems.items[j - 1], key) == .gt) : (j -= 1) {
            stems.items[j] = stems.items[j - 1];
        }
        stems.items[j] = key;
    }

    for (stem of stems.items) {
        try w.write("export * from ");
        const spec = try std.fmt.allocPrint(alloc, "./{s}", .{stem});
        defer { unsafe { alloc.free(spec); } }
        try w.quote(spec);
        try w.writeLine(";");
    }

    return try w.toOwnedSlice();
}

/// Generate a runtime TypeScript type guard function `export function is<Name>(value: unknown): value is <Name>`
/// for the given `InterfaceDeclaration`.
pub fn generateTypeGuard(
    alloc: std.mem.Allocator,
    iface: InterfaceDeclaration,
    settings: ManipulationSettings,
): []u8! {
    let w = CodeBlockWriter.init(alloc, settings.toWriterOptions());
    defer w.deinit();

    const name = iface.getName();
    try w.write("export function is");
    try w.write(name);
    try w.write("(value: unknown): value is ");
    try w.write(name);
    try w.openBlock();

    try w.writeLine("if (typeof value !== \"object\" || value === null) return false;");
    try w.writeLine("const obj = value as Record<string, unknown>;");

    const props = try iface.getProperties(alloc);
    defer { unsafe { alloc.free(props); } }

    for (prop of props) {
        const pname = prop.getName();
        const ptype = prop.getTypeText() orelse "unknown";
        const is_opt = prop.hasQuestionToken();

        if (is_opt) {
            try w.write("if (obj.");
            try w.write(pname);
            try w.write(" !== undefined && ");
            try writeTypeCheckNegated(&w, pname, ptype);
            try w.writeLine(") return false;");
        } else {
            try w.write("if (");
            try writeTypeCheckNegated(&w, pname, ptype);
            try w.writeLine(") return false;");
        }
    }

    try w.writeLine("return true;");
    try w.closeBlock();
    try w.newLine();
    return try w.toOwnedSlice();
}

fn writeTypeCheckNegated(w: *CodeBlockWriter, prop_name: string, type_text: string): !void {
    if (strEq(type_text, "string")) {
        try w.write("typeof obj.");
        try w.write(prop_name);
        try w.write(" !== \"string\"");
    } else if (strEq(type_text, "number")) {
        try w.write("typeof obj.");
        try w.write(prop_name);
        try w.write(" !== \"number\"");
    } else if (strEq(type_text, "boolean")) {
        try w.write("typeof obj.");
        try w.write(prop_name);
        try w.write(" !== \"boolean\"");
    } else if (std.mem.endsWith(u8, type_text, "[]") or std.mem.startsWith(u8, type_text, "Array<")) {
        try w.write("!Array.isArray(obj.");
        try w.write(prop_name);
        try w.write(")");
    } else {
        try w.write("obj.");
        try w.write(prop_name);
        try w.write(" === undefined");
    }
}

/// Generate a fluent `<Name>Builder` class for constructing instances of an `InterfaceDeclaration`.
pub fn generateBuilderClass(
    alloc: std.mem.Allocator,
    iface: InterfaceDeclaration,
    settings: ManipulationSettings,
): []u8! {
    let w = CodeBlockWriter.init(alloc, settings.toWriterOptions());
    defer w.deinit();

    const name = iface.getName();
    const props = try iface.getProperties(alloc);
    defer { unsafe { alloc.free(props); } }

    try w.write("export class ");
    try w.write(name);
    try w.write("Builder");
    try w.openBlock();

    try w.write("private data: Partial<");
    try w.write(name);
    try w.writeLine("> = {};");
    try w.newLine();

    for (prop of props) {
        const pname = prop.getName();
        const ptype = prop.getTypeText() orelse "unknown";
        const cap_name = try capitalizeFirst(alloc, pname);
        defer { unsafe { alloc.free(cap_name); } }

        try w.write("with");
        try w.write(cap_name);
        try w.write("(value: ");
        try w.write(ptype);
        try w.write("): this");
        try w.openBlock();
        try w.write("this.data.");
        try w.write(pname);
        try w.writeLine(" = value;");
        try w.writeLine("return this;");
        try w.closeBlock();
        try w.newLine();
    }

    try w.write("build(): ");
    try w.write(name);
    try w.openBlock();
    try w.write("return this.data as ");
    try w.write(name);
    try w.writeLine(";");
    try w.closeBlock();
    try w.newLine();

    try w.closeBlock();
    try w.newLine();
    return try w.toOwnedSlice();
}

/// Generate a typed mock factory function `export function createMock<Name>(overrides?: Partial<Name>): Name`.
pub fn generateMockFactory(
    alloc: std.mem.Allocator,
    iface: InterfaceDeclaration,
    settings: ManipulationSettings,
): []u8! {
    let w = CodeBlockWriter.init(alloc, settings.toWriterOptions());
    defer w.deinit();

    const name = iface.getName();
    const props = try iface.getProperties(alloc);
    defer { unsafe { alloc.free(props); } }

    try w.write("export function createMock");
    try w.write(name);
    try w.write("(overrides: Partial<");
    try w.write(name);
    try w.write("> = {}): ");
    try w.write(name);
    try w.openBlock();

    try w.write("return ");
    try w.openInlineBlock();
    for (prop of props) {
        const pname = prop.getName();
        const ptype = prop.getTypeText() orelse "unknown";
        try w.write(pname);
        try w.write(": ");
        try w.write(defaultMockValueForType(ptype));
        try w.writeLine(",");
    }
    try w.writeLine("...overrides,");
    try w.closeBlockWith(";");
    try w.newLine();

    try w.closeBlock();
    try w.newLine();
    return try w.toOwnedSlice();
}

fn defaultMockValueForType(type_text: string): string {
    if (strEq(type_text, "string")) return "\"\"";
    if (strEq(type_text, "number")) return "0";
    if (strEq(type_text, "boolean")) return "false";
    if (strEq(type_text, "bigint")) return "0n";
    if (strEq(type_text, "null")) return "null";
    if (strEq(type_text, "undefined")) return "undefined";
    if (std.mem.endsWith(u8, type_text, "[]") or std.mem.startsWith(u8, type_text, "Array<")) return "[]";
    return "{} as any";
}

/// Generate a single bundled `.d.ts` declaration file merging all SourceFiles in a `Project`.
pub fn generateDtsBundle(alloc: std.mem.Allocator, project: *Project): []u8! {
    let w = CodeBlockWriter.initDefault(alloc);
    defer w.deinit();

    try w.writeLine("// Generated declaration bundle by ts-morph");
    try w.newLine();

    for (sf of project.getSourceFiles()) {
        if (sf.isDeclarationFile()) continue;
        const dts = try emitDeclarationFile(alloc, &sf.tree);
        defer { unsafe { alloc.free(dts); } }
        const trimmed = std.mem.trim(u8, dts, " \t\r\n");
        if (trimmed.len == 0) continue;
        try w.write("// Module: ");
        try w.writeLine(sf.getFilePath());
        try w.writeLine(trimmed);
        try w.newLine();
    }
    return try w.toOwnedSlice();
}

fn capitalizeFirst(alloc: std.mem.Allocator, s: string): []u8! {
    let out = try unsafe { alloc.dupe(u8, s) };
    if (out.len > 0 and out[0] >= 'a' and out[0] <= 'z') {
        out[0] = out[0] - 'a' + 'A';
    }
    return out;
}
