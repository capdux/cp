// TypeScript -> JavaScript & `.d.ts` declaration emitter, CompilerOptions, and tsconfig.json parser.
import { strEq, isSpace } from "cap:ascii";
import {
    SyntaxKind, ModifierFlags, NodeFlags, ScriptTarget, ModuleKind, ModuleResolutionKind,
} from "./syntax_kind.cp";
import { CodeBlockWriter } from "./code_writer.cp";
import { AstTree, Node } from "./ast_node.cp";
import {
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration, TypeAliasDeclaration,
    EnumDeclaration, VariableStatement, nodeNameText, nodeTypeText,
} from "./ast_declarations.cp";
import { ImportDeclaration, ExportDeclaration, ExportAssignment } from "./ast_modules.cp";
import { Diagnostic } from "./type_checker.cp";
import { getDirName, getBaseNameWithoutExtension, joinPaths } from "./vfs.cp";
const std = @import("std");
import { ManagedVec } from "cap:col";

/// TypeScript compiler options mirroring `ts.CompilerOptions`.
pub struct CompilerOptions {
    target: ScriptTarget = .ES2022,
    module: ModuleKind = .ESNext,
    module_resolution: ModuleResolutionKind = .NodeJs,
    strict: bool = false,
    no_implicit_any: bool = false,
    strict_null_checks: bool = false,
    declaration: bool = false,
    declaration_map: bool = false,
    source_map: bool = false,
    emit_declaration_only: bool = false,
    no_emit: bool = false,
    remove_comments: bool = false,
    es_module_interop: bool = true,
    skip_lib_check: bool = false,
    out_dir: string = "",
    root_dir: string = "",
    base_url: string = "",

    pub fn isNoImplicitAny(): bool {
        return _.no_implicit_any or _.strict;
    }

    pub fn isStrictNullChecks(): bool {
        return _.strict_null_checks or _.strict;
    }
}

/// Single emitted output file (JS or `.d.ts`).
pub struct EmittedFile {
    file_path: []u8,
    text: []u8,
    write_byte_order_mark: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.file_path); }
        unsafe { alloc.free(_.text); }
    }

    pub fn getFilePath(): string { return _.file_path; }
    pub fn getText(): string { return _.text; }
}

/// Result of in-memory emit (`project.emitToMemory()` / `sourceFile.getEmitOutput()`).
pub struct MemoryEmitResult {
    alloc: std.mem.Allocator,
    emit_skipped: bool = false,
    files: ManagedVec<EmittedFile>,
    diagnostics: ManagedVec<Diagnostic>,

    pub static fn init(alloc: std.mem.Allocator): MemoryEmitResult {
        return MemoryEmitResult{
            alloc: alloc,
            files: ManagedVec<EmittedFile>.init(alloc),
            diagnostics: ManagedVec<Diagnostic>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.files.items.len) : (i += 1) {
            _.files.items[i].deinit(_.alloc);
        }
        _.files.deinit();
        _.diagnostics.deinit();
    }

    pub fn getEmitSkipped(): bool { return _.emit_skipped; }
    pub fn getFiles(): []const EmittedFile { return _.files.items; }
    pub fn getDiagnostics(): []const Diagnostic { return _.diagnostics.items; }
}

/// Compute output `.js` or `.d.ts` file path for a source file given `CompilerOptions`.
pub fn computeEmitFilePath(
    alloc: std.mem.Allocator,
    source_path: string,
    opts: CompilerOptions,
    ext: string,
): []u8! {
    const stem = getBaseNameWithoutExtension(source_path);
    const dir = if (opts.out_dir.len > 0) opts.out_dir else getDirName(source_path);
    const file_name = try std.fmt.allocPrint(alloc, "{s}{s}", .{ stem, ext });
    defer { unsafe { alloc.free(file_name); } }
    return try joinPaths(alloc, dir, file_name);
}

/// Transpile a parsed TypeScript `AstTree` to JavaScript.
pub fn emitJavaScript(alloc: std.mem.Allocator, tree: *AstTree, opts: CompilerOptions): []u8! {
    let writer = CodeBlockWriter.initDefault(alloc);
    defer writer.deinit();

    const root = tree.getRootNode() orelse return try unsafe { alloc.dupe(u8, "") };
    const is_cjs = opts.module == .CommonJS;

    if (is_cjs) {
        try writer.writeLine("\"use strict\";");
        try writer.writeLine("Object.defineProperty(exports, \"__esModule\", { value: true });");
    }

    for (cid of root.getChildIds()) {
        const n = Node{ tree: tree, id: cid };
        const k = n.getKind();

        // Skip pure type-only constructs
        if (k == .InterfaceDeclaration or k == .TypeAliasDeclaration) continue;
        if (n.hasModifier(ModifierFlags.Ambient)) continue;

        if (k == .ImportDeclaration) {
            const imp = ImportDeclaration{ node: n };
            if (imp.isTypeOnly()) continue;
            if (is_cjs) {
                try emitCjsImport(&writer, alloc, imp);
            } else {
                try writer.writeLine(n.getText());
            }
            continue;
        }

        if (k == .ExportDeclaration) {
            const exp = ExportDeclaration{ node: n };
            if (exp.isTypeOnly()) continue;
            try writer.writeLine(n.getText());
            continue;
        }

        if (k == .ExportAssignment) {
            const ea = ExportAssignment{ node: n };
            if (is_cjs) {
                if (ea.isExportEquals()) {
                    try writer.write("module.exports = ");
                } else {
                    try writer.write("exports.default = ");
                }
                try writer.write(ea.getExpressionText());
                try writer.writeLine(";");
            } else {
                try writer.writeLine(n.getText());
            }
            continue;
        }

        if (k == .EnumDeclaration) {
            const en = EnumDeclaration{ node: n };
            try emitJsEnum(&writer, alloc, en, is_cjs);
            continue;
        }

        if (k == .FunctionDeclaration) {
            const f = FunctionDeclaration{ node: n };
            if (f.isOverload()) continue;
            try emitJsFunction(&writer, alloc, f, is_cjs);
            continue;
        }

        if (k == .ClassDeclaration) {
            const cls = ClassDeclaration{ node: n };
            try emitJsClass(&writer, alloc, cls, is_cjs);
            continue;
        }

        if (k == .VariableStatement) {
            const vs = VariableStatement{ node: n };
            try emitJsVariableStatement(&writer, alloc, vs, is_cjs);
            continue;
        }

        try writer.writeLine(n.getText());
    }

    return try writer.toOwnedSlice();
}

fn emitCjsImport(writer: *CodeBlockWriter, alloc: std.mem.Allocator, imp: ImportDeclaration): !void {
    const spec = imp.getModuleSpecifierValue();
    if (imp.isSideEffectOnly()) {
        try writer.write("require(");
        try writer.quote(spec);
        try writer.writeLine(");");
        return;
    }
    if (ns := imp.getNamespaceImportName()) {
        try writer.write("const ");
        try writer.write(ns);
        try writer.write(" = require(");
        try writer.quote(spec);
        try writer.writeLine(");");
        return;
    }
    if (def_name := imp.getDefaultImportName()) {
        try writer.write("const ");
        try writer.write(def_name);
        try writer.write(" = require(");
        try writer.quote(spec);
        try writer.writeLine(");");
    }
    const named = try imp.getNamedImports(alloc);
    defer { unsafe { alloc.free(named); } }
    if (named.len > 0) {
        try writer.write("const { ");
        let first = true;
        for (sp of named) {
            if (sp.isTypeOnly()) continue;
            if (!first) try writer.write(", ");
            try writer.write(sp.getName());
            if (alias := sp.getAlias()) {
                try writer.write(": ");
                try writer.write(alias);
            }
            first = false;
        }
        try writer.write(" } = require(");
        try writer.quote(spec);
        try writer.writeLine(");");
    }
}

fn emitJsEnum(writer: *CodeBlockWriter, alloc: std.mem.Allocator, en: EnumDeclaration, is_cjs: bool): !void {
    const name = en.getName();
    if (en.isExported() and !is_cjs) try writer.write("export ");
    try writer.write("var ");
    try writer.write(name);
    try writer.writeLine(";");
    try writer.write("(function (");
    try writer.write(name);
    try writer.write(")");
    try writer.openBlock();

    const members = try en.getMembers(alloc);
    defer { unsafe { alloc.free(members); } }
    let next_num: i64 = 0;
    for (m of members) {
        const m_name = m.getName();
        if (val_txt := m.getValueText()) {
            const is_str = val_txt.len >= 2 and (val_txt[0] == '"' or val_txt[0] == '\'');
            if (is_str) {
                try writer.write(name);
                try writer.write("[");
                try writer.quote(m_name);
                try writer.write("] = ");
                try writer.write(val_txt);
                try writer.writeLine(";");
            } else {
                const parsed = std.fmt.parseInt(i64, val_txt, 0) catch next_num;
                next_num = parsed + 1;
                try writer.write(name);
                try writer.write("[");
                try writer.write(name);
                try writer.write("[");
                try writer.quote(m_name);
                try writer.write("] = ");
                try writer.write(val_txt);
                try writer.write("] = ");
                try writer.quote(m_name);
                try writer.writeLine(";");
            }
        } else {
            try writer.write(name);
            try writer.write("[");
            try writer.write(name);
            try writer.write("[");
            try writer.quote(m_name);
            try writer.write("] = ");
            try writer.writeInt(next_num);
            try writer.write("] = ");
            try writer.quote(m_name);
            try writer.writeLine(";");
            next_num += 1;
        }
    }

    try writer.closeBlock();
    try writer.write(")(");
    try writer.write(name);
    try writer.write(" || (");
    try writer.write(name);
    try writer.writeLine(" = {}));");
    if (en.isExported() and is_cjs) {
        try writer.write("exports.");
        try writer.write(name);
        try writer.write(" = ");
        try writer.write(name);
        try writer.writeLine(";");
    }
}

fn emitJsFunction(writer: *CodeBlockWriter, alloc: std.mem.Allocator, f: FunctionDeclaration, is_cjs: bool): !void {
    if (f.isExported() and !is_cjs) try writer.write("export ");
    if (f.isDefaultExport() and !is_cjs) try writer.write("default ");
    if (f.isAsync()) try writer.write("async ");
    try writer.write("function");
    if (f.isGenerator()) try writer.write("*");
    if (name := f.getName()) {
        try writer.write(" ");
        try writer.write(name);
    }
    try writer.write("(");
    const params = try f.getParameters(alloc);
    defer { unsafe { alloc.free(params); } }
    let pi: usize = 0;
    while (pi < params.len) : (pi += 1) {
        if (pi > 0) try writer.write(", ");
        const p = params[pi];
        if (p.isRestParameter()) try writer.write("...");
        try writer.write(p.getName());
        if (init_node := p.getInitializer()) {
            try writer.write(" = ");
            try writer.write(init_node.getText());
        }
    }
    try writer.write(")");
    const body_txt = f.getBodyText() orelse "";
    try writer.writeBlockBody(body_txt);
    try writer.newLine();
    if (f.isExported() and is_cjs) {
        if (name := f.getName()) {
            try writer.write("exports.");
            try writer.write(name);
            try writer.write(" = ");
            try writer.write(name);
            try writer.writeLine(";");
        }
    }
}

fn emitJsClass(writer: *CodeBlockWriter, alloc: std.mem.Allocator, cls: ClassDeclaration, is_cjs: bool): !void {
    if (cls.isExported() and !is_cjs) try writer.write("export ");
    if (cls.isDefaultExport() and !is_cjs) try writer.write("default ");
    try writer.write("class");
    if (name := cls.getName()) {
        try writer.write(" ");
        try writer.write(name);
    }
    if (ext := cls.getExtends()) {
        try writer.write(" extends ");
        try writer.write(ext.getText());
    }
    try writer.openBlock();

    const props = try cls.getProperties(alloc);
    defer { unsafe { alloc.free(props); } }
    for (prop of props) {
        if (prop.isAbstract()) continue;
        if (prop.isStatic()) try writer.write("static ");
        try writer.write(prop.getName());
        if (init_node := prop.getInitializer()) {
            try writer.write(" = ");
            try writer.write(init_node.getText());
        }
        try writer.writeLine(";");
    }

    const ctors = try cls.getConstructors(alloc);
    defer { unsafe { alloc.free(ctors); } }
    for (ctor of ctors) {
        const params = try ctor.getParameters(alloc);
        defer { unsafe { alloc.free(params); } }
        try writer.write("constructor(");
        let pi: usize = 0;
        while (pi < params.len) : (pi += 1) {
            if (pi > 0) try writer.write(", ");
            if (params[pi].isRestParameter()) try writer.write("...");
            try writer.write(params[pi].getName());
            if (init_node := params[pi].getInitializer()) {
                try writer.write(" = ");
                try writer.write(init_node.getText());
            }
        }
        try writer.write(")");
        try writer.openBlock();
        for (p of params) {
            if (p.isParameterProperty()) {
                try writer.write("this.");
                try writer.write(p.getName());
                try writer.write(" = ");
                try writer.write(p.getName());
                try writer.writeLine(";");
            }
        }
        if (bt := ctor.getBodyText()) {
            if (bt.len > 0) try writer.writeLine(bt);
        }
        try writer.closeBlock();
        try writer.newLine();
    }

    const methods = try cls.getMethods(alloc);
    defer { unsafe { alloc.free(methods); } }
    for (m of methods) {
        if (m.isAbstract()) continue;
        if (m.isStatic()) try writer.write("static ");
        if (m.isAsync()) try writer.write("async ");
        if (m.isGenerator()) try writer.write("*");
        try writer.write(m.getName());
        try writer.write("(");
        const params = try m.getParameters(alloc);
        defer { unsafe { alloc.free(params); } }
        let pi: usize = 0;
        while (pi < params.len) : (pi += 1) {
            if (pi > 0) try writer.write(", ");
            if (params[pi].isRestParameter()) try writer.write("...");
            try writer.write(params[pi].getName());
            if (init_node := params[pi].getInitializer()) {
                try writer.write(" = ");
                try writer.write(init_node.getText());
            }
        }
        try writer.write(")");
        try writer.writeBlockBody(m.getBodyText() orelse "");
        try writer.newLine();
    }

    try writer.closeBlock();
    try writer.newLine();
    if (cls.isExported() and is_cjs) {
        if (name := cls.getName()) {
            try writer.write("exports.");
            try writer.write(name);
            try writer.write(" = ");
            try writer.write(name);
            try writer.writeLine(";");
        }
    }
}

fn emitJsVariableStatement(writer: *CodeBlockWriter, alloc: std.mem.Allocator, vs: VariableStatement, is_cjs: bool): !void {
    if (vs.isExported() and !is_cjs) try writer.write("export ");
    try writer.write(vs.getDeclarationKindKeyword());
    try writer.write(" ");
    const decls = try vs.getDeclarations(alloc);
    defer { unsafe { alloc.free(decls); } }
    let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        if (i > 0) try writer.write(", ");
        try writer.write(decls[i].getName());
        if (init_node := decls[i].getInitializer()) {
            try writer.write(" = ");
            try writer.write(init_node.getText());
        }
    }
    try writer.writeLine(";");
    if (vs.isExported() and is_cjs) {
        for (d of decls) {
            try writer.write("exports.");
            try writer.write(d.getName());
            try writer.write(" = ");
            try writer.write(d.getName());
            try writer.writeLine(";");
        }
    }
}

/// Generate a `.d.ts` TypeScript declaration file from a parsed `AstTree`.
pub fn emitDeclarationFile(alloc: std.mem.Allocator, tree: *AstTree): []u8! {
    let writer = CodeBlockWriter.initDefault(alloc);
    defer writer.deinit();

    const root = tree.getRootNode() orelse return try unsafe { alloc.dupe(u8, "") };
    for (cid of root.getChildIds()) {
        const n = Node{ tree: tree, id: cid };
        const k = n.getKind();

        if (k == .InterfaceDeclaration or k == .TypeAliasDeclaration or k == .ExportDeclaration) {
            try writer.writeLine(n.getText());
            continue;
        }
        if (k == .EnumDeclaration) {
            const en = EnumDeclaration{ node: n };
            if (en.isExported()) try writer.write("export ");
            try writer.write("declare ");
            if (en.isConstEnum()) try writer.write("const ");
            try writer.write("enum ");
            try writer.write(en.getName());
            try writer.openBlock();
            const members = try en.getMembers(alloc);
            defer { unsafe { alloc.free(members); } }
            for (m of members) {
                try writer.write(m.getName());
                if (vt := m.getValueText()) {
                    try writer.write(" = ");
                    try writer.write(vt);
                }
                try writer.writeLine(",");
            }
            try writer.closeBlock();
            try writer.newLine();
            continue;
        }
        if (k == .FunctionDeclaration) {
            const f = FunctionDeclaration{ node: n };
            if (f.isExported()) try writer.write("export ");
            try writer.write("declare function ");
            try writer.write(f.getName() orelse "anonymous");
            try writer.write("(");
            const params = try f.getParameters(alloc);
            defer { unsafe { alloc.free(params); } }
            let pi: usize = 0;
            while (pi < params.len) : (pi += 1) {
                if (pi > 0) try writer.write(", ");
                const p = params[pi];
                if (p.isRestParameter()) try writer.write("...");
                try writer.write(p.getName());
                if (p.isOptional()) try writer.write("?");
                try writer.write(": ");
                try writer.write(p.getTypeText() orelse "any");
            }
            try writer.write("): ");
            try writer.write(f.getReturnTypeText() orelse "void");
            try writer.writeLine(";");
            continue;
        }
        if (k == .ClassDeclaration) {
            const cls = ClassDeclaration{ node: n };
            if (cls.isExported()) try writer.write("export ");
            try writer.write("declare ");
            if (cls.isAbstract()) try writer.write("abstract ");
            try writer.write("class ");
            try writer.write(cls.getName() orelse "Anonymous");
            if (ext := cls.getExtends()) {
                try writer.write(" extends ");
                try writer.write(ext.getText());
            }
            try writer.openBlock();
            const props = try cls.getProperties(alloc);
            defer { unsafe { alloc.free(props); } }
            for (prop of props) {
                if (sc := prop.getScope()) {
                    try writer.write(sc.toKeyword());
                    try writer.write(" ");
                }
                if (prop.isStatic()) try writer.write("static ");
                if (prop.isReadonly()) try writer.write("readonly ");
                try writer.write(prop.getName());
                if (prop.hasQuestionToken()) try writer.write("?");
                try writer.write(": ");
                try writer.write(prop.getTypeText() orelse "any");
                try writer.writeLine(";");
            }
            const methods = try cls.getMethods(alloc);
            defer { unsafe { alloc.free(methods); } }
            for (m of methods) {
                if (sc := m.getScope()) {
                    try writer.write(sc.toKeyword());
                    try writer.write(" ");
                }
                if (m.isStatic()) try writer.write("static ");
                try writer.write(m.getName());
                try writer.write("(");
                const params = try m.getParameters(alloc);
                defer { unsafe { alloc.free(params); } }
                let pi: usize = 0;
                while (pi < params.len) : (pi += 1) {
                    if (pi > 0) try writer.write(", ");
                    try writer.write(params[pi].getName());
                    if (params[pi].isOptional()) try writer.write("?");
                    try writer.write(": ");
                    try writer.write(params[pi].getTypeText() orelse "any");
                }
                try writer.write("): ");
                try writer.write(m.getReturnTypeText() orelse "void");
                try writer.writeLine(";");
            }
            try writer.closeBlock();
            try writer.newLine();
            continue;
        }
        if (k == .VariableStatement) {
            const vs = VariableStatement{ node: n };
            const decls = try vs.getDeclarations(alloc);
            defer { unsafe { alloc.free(decls); } }
            for (d of decls) {
                if (vs.isExported()) try writer.write("export ");
                try writer.write("declare ");
                try writer.write(vs.getDeclarationKindKeyword());
                try writer.write(" ");
                try writer.write(d.getName());
                try writer.write(": ");
                try writer.write(d.getTypeText() orelse "any");
                try writer.writeLine(";");
            }
        }
    }

    return try writer.toOwnedSlice();
}

/// Lightweight parser for `tsconfig.json` extracting common `compilerOptions`.
pub fn parseCompilerOptionsFromTsConfig(json_text: string): CompilerOptions {
    let opts = CompilerOptions{};
    if (std.mem.indexOf(u8, json_text, "\"strict\"") != null and
        std.mem.indexOf(u8, json_text, "\"strict\": true") != null)
    {
        opts.strict = true;
    }
    if (std.mem.indexOf(u8, json_text, "\"noImplicitAny\": true") != null) {
        opts.no_implicit_any = true;
    }
    if (std.mem.indexOf(u8, json_text, "\"strictNullChecks\": true") != null) {
        opts.strict_null_checks = true;
    }
    if (std.mem.indexOf(u8, json_text, "\"declaration\": true") != null) {
        opts.declaration = true;
    }
    if (std.mem.indexOf(u8, json_text, "\"sourceMap\": true") != null) {
        opts.source_map = true;
    }
    if (std.mem.indexOf(u8, json_text, "\"noEmit\": true") != null) {
        opts.no_emit = true;
    }
    if (std.mem.indexOf(u8, json_text, "\"emitDeclarationOnly\": true") != null) {
        opts.emit_declaration_only = true;
    }
    if (std.mem.indexOf(u8, json_text, "\"removeComments\": true") != null) {
        opts.remove_comments = true;
    }
    if (std.mem.indexOf(u8, json_text, "\"CommonJS\"") != null or std.mem.indexOf(u8, json_text, "\"commonjs\"") != null) {
        opts.module = .CommonJS;
    }
    if (std.mem.indexOf(u8, json_text, "\"ES5\"") != null or std.mem.indexOf(u8, json_text, "\"es5\"") != null) {
        opts.target = .ES5;
    } else if (std.mem.indexOf(u8, json_text, "\"ES2015\"") != null or std.mem.indexOf(u8, json_text, "\"es2015\"") != null) {
        opts.target = .ES2015;
    } else if (std.mem.indexOf(u8, json_text, "\"ES2020\"") != null or std.mem.indexOf(u8, json_text, "\"es2020\"") != null) {
        opts.target = .ES2020;
    } else if (std.mem.indexOf(u8, json_text, "\"ESNext\"") != null or std.mem.indexOf(u8, json_text, "\"esnext\"") != null) {
        opts.target = .ESNext;
    }
    return opts;
}
