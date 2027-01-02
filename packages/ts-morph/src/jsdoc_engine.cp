// Full JSDoc parser, tag validator, coverage analyzer, and Markdown API documentation generator.
import { strEq, isSpace } from "cap:ascii";
import { SyntaxKind, ModifierFlags } from "./syntax_kind.cp";
import { CodeBlockWriter } from "./code_writer.cp";
import { CommentRange } from "./scanner.cp";
import { Node } from "./ast_node.cp";
import {
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration, EnumDeclaration,
    TypeAliasDeclaration, MethodDeclaration, ParameterDeclaration, collectJsDocs,
} from "./ast_declarations.cp";
import { ParsedJsDoc, ParsedJsDocTag } from "./parser_types.cp";
import { SourceFile } from "./source_file.cp";
import { Project } from "./project.cp";
const std = @import("std");
import { ManagedVec } from "cap:col";

/// Parsed `@param {Type} [name] - description` JSDoc tag.
pub struct JsDocParamInfo {
    name: string = "",
    type_annotation: string = "",
    description: string = "",
    is_optional: bool = false,
}

/// Parsed `@returns {Type} description` JSDoc tag.
pub struct JsDocReturnInfo {
    type_annotation: string = "",
    description: string = "",
}

/// Detailed JSDoc documentation coverage & consistency issue.
pub struct JsDocValidationIssue {
    file_path: string = "",
    symbol_name: string = "",
    line: usize = 1,
    message: string = "",
}

/// Summary report of JSDoc documentation coverage across a file or project.
pub struct JsDocCoverageReport {
    alloc: std.mem.Allocator,
    total_exported: usize = 0,
    documented_exported: usize = 0,
    issues: ManagedVec<JsDocValidationIssue>,

    pub static fn init(alloc: std.mem.Allocator): JsDocCoverageReport {
        return JsDocCoverageReport{
            alloc: alloc,
            issues: ManagedVec<JsDocValidationIssue>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.issues.deinit();
    }

    pub fn coveragePercent(): f64 {
        if (_.total_exported == 0) return 100.0;
        const num: f64 = @floatFromInt(_.documented_exported);
        const den: f64 = @floatFromInt(_.total_exported);
        return (num / den) * 100.0;
    }

    pub fn getIssues(): []const JsDocValidationIssue {
        return _.issues.items;
    }
}

/// Parse the body of a `@param` tag text: `{string} [foo] - The foo parameter`.
pub fn parseParamTagText(raw: string): JsDocParamInfo {
    let s = std.mem.trim(u8, raw, " \t");
    let info = JsDocParamInfo{};

    // Optional `{Type}` prefix
    if (s.len > 0 and s[0] == '{') {
        if (close := std.mem.indexOfScalar(u8, s, '}')) {
            info.type_annotation = std.mem.trim(u8, s[1..close], " \t");
            s = std.mem.trimStart(u8, s[close + 1 ..], " \t");
        }
    }

    // Parameter name (possibly `[name]` or `[name=default]`)
    if (s.len > 0 and s[0] == '[') {
        info.is_optional = true;
        if (close := std.mem.indexOfScalar(u8, s, ']')) {
            let inner = std.mem.trim(u8, s[1..close], " \t");
            if (eq := std.mem.indexOfScalar(u8, inner, '=')) {
                inner = std.mem.trim(u8, inner[0..eq], " \t");
            }
            info.name = inner;
            s = std.mem.trimStart(u8, s[close + 1 ..], " \t");
        }
    } else {
        let end: usize = 0;
        while (end < s.len and !isSpace(s[end])) : (end += 1) {}
        info.name = s[0..end];
        s = std.mem.trimStart(u8, s[end..], " \t");
    }

    // Optional leading `- ` separator before description
    if (std.mem.startsWith(u8, s, "- ")) {
        s = std.mem.trimStart(u8, s[2..], " \t");
    } else if (std.mem.startsWith(u8, s, "-")) {
        s = std.mem.trimStart(u8, s[1..], " \t");
    }
    info.description = s;
    return info;
}

/// Parse the body of a `@returns` / `@return` tag text: `{number} The sum`.
pub fn parseReturnTagText(raw: string): JsDocReturnInfo {
    let s = std.mem.trim(u8, raw, " \t");
    let info = JsDocReturnInfo{};
    if (s.len > 0 and s[0] == '{') {
        if (close := std.mem.indexOfScalar(u8, s, '}')) {
            info.type_annotation = std.mem.trim(u8, s[1..close], " \t");
            s = std.mem.trimStart(u8, s[close + 1 ..], " \t");
        }
    }
    if (std.mem.startsWith(u8, s, "- ")) {
        s = std.mem.trimStart(u8, s[2..], " \t");
    }
    info.description = s;
    return info;
}

/// Check if a ParsedJsDoc contains a `@deprecated` tag.
pub fn isDeprecatedJsDoc(doc: ParsedJsDoc): bool {
    for (tag of doc.tags.items) {
        if (strEq(tag.tag_name, "deprecated")) return true;
    }
    return false;
}

/// Find the deprecation message in a ParsedJsDoc, if any.
pub fn getDeprecationMessage(doc: ParsedJsDoc): string? {
    for (tag of doc.tags.items) {
        if (strEq(tag.tag_name, "deprecated")) {
            return if (tag.comment.len > 0) tag.comment else "Deprecated";
        }
    }
    return null;
}

/// Validate JSDoc documentation coverage and `@param` consistency for all exported declarations in `sf`.
pub fn validateJsDocCoverageForFile(
    alloc: std.mem.Allocator,
    sf: *SourceFile,
    report: *JsDocCoverageReport,
): !void {
    const fp = sf.getFilePath();

    // Check exported functions
    const funcs = try sf.getFunctions(alloc);
    defer { unsafe { alloc.free(funcs); } }
    for (f of funcs) {
        if (!f.isExported()) continue;
        report.total_exported += 1;
        const name = f.getName() orelse "<anonymous>";
        const docs = try f.getJsDocs(alloc);
        defer {
            let di: usize = 0;
            while (di < docs.len) : (di += 1) docs[di].deinit(alloc);
            unsafe { alloc.free(docs); }
        }
        if (docs.len == 0) {
            try report.issues.push(JsDocValidationIssue{
                file_path: fp,
                symbol_name: name,
                line: f.node.getStartLineNumber(),
                message: "Exported function is missing a JSDoc comment.",
            });
            continue;
        }
        report.documented_exported += 1;

        // Verify every `@param` tag corresponds to an actual parameter name
        const params = try f.getParameters(alloc);
        defer { unsafe { alloc.free(params); } }
        for (doc of docs) {
            for (tag of doc.tags.items) {
                if (!strEq(tag.tag_name, "param")) continue;
                const pinfo = parseParamTagText(tag.comment);
                if (pinfo.name.len == 0) continue;
                let found = false;
                for (p of params) {
                    if (strEq(p.getName(), pinfo.name)) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    try report.issues.push(JsDocValidationIssue{
                        file_path: fp,
                        symbol_name: name,
                        line: f.node.getStartLineNumber(),
                        message: "JSDoc @param tag references a parameter that does not exist.",
                    });
                }
            }
        }
    }

    // Check exported classes
    const classes = try sf.getClasses(alloc);
    defer { unsafe { alloc.free(classes); } }
    for (cls of classes) {
        if (!cls.isExported()) continue;
        report.total_exported += 1;
        const docs = try cls.getJsDocs(alloc);
        defer {
            let di: usize = 0;
            while (di < docs.len) : (di += 1) docs[di].deinit(alloc);
            unsafe { alloc.free(docs); }
        }
        if (docs.len == 0) {
            try report.issues.push(JsDocValidationIssue{
                file_path: fp,
                symbol_name: cls.getName() orelse "<anonymous>",
                line: cls.node.getStartLineNumber(),
                message: "Exported class is missing a JSDoc comment.",
            });
        } else {
            report.documented_exported += 1;
        }
    }

    // Check exported interfaces
    const ifaces = try sf.getInterfaces(alloc);
    defer { unsafe { alloc.free(ifaces); } }
    for (iface of ifaces) {
        if (!iface.isExported()) continue;
        report.total_exported += 1;
        const docs = try iface.getJsDocs(alloc);
        defer {
            let di: usize = 0;
            while (di < docs.len) : (di += 1) docs[di].deinit(alloc);
            unsafe { alloc.free(docs); }
        }
        if (docs.len == 0) {
            try report.issues.push(JsDocValidationIssue{
                file_path: fp,
                symbol_name: iface.getName(),
                line: iface.node.getStartLineNumber(),
                message: "Exported interface is missing a JSDoc comment.",
            });
        } else {
            report.documented_exported += 1;
        }
    }
}

/// Validate JSDoc coverage across an entire `Project`.
pub fn validateJsDocCoverageForProject(alloc: std.mem.Allocator, project: *Project): JsDocCoverageReport! {
    let report = JsDocCoverageReport.init(alloc);
    errdefer report.deinit();
    for (sf of project.getSourceFiles()) {
        try validateJsDocCoverageForFile(alloc, sf, &report);
    }
    return report;
}

/// Generate clean Markdown API documentation for all exported symbols in a `SourceFile`.
pub fn generateMarkdownDocsForFile(alloc: std.mem.Allocator, sf: *SourceFile): []u8! {
    let w = CodeBlockWriter.initDefault(alloc);
    defer w.deinit();

    try w.write("# Module `");
    try w.write(sf.getBaseName());
    try w.writeLine("`");
    try w.newLine();

    // Classes
    const classes = try sf.getClasses(alloc);
    defer { unsafe { alloc.free(classes); } }
    for (cls of classes) {
        if (!cls.isExported()) continue;
        try w.write("## class `");
        try w.write(cls.getName() orelse "Anonymous");
        try w.writeLine("`");
        try w.newLine();
        try writeJsDocsMarkdown(alloc, &w, try cls.getJsDocs(alloc));

        const props = try cls.getProperties(alloc);
        defer { unsafe { alloc.free(props); } }
        if (props.len > 0) {
            try w.writeLine("### Properties");
            for (p of props) {
                try w.write("- `");
                if (p.isReadonly()) try w.write("readonly ");
                try w.write(p.getName());
                if (p.hasQuestionToken()) try w.write("?");
                try w.write(": ");
                try w.write(p.getTypeText() orelse "any");
                try w.writeLine("`");
            }
            try w.newLine();
        }

        const methods = try cls.getMethods(alloc);
        defer { unsafe { alloc.free(methods); } }
        if (methods.len > 0) {
            try w.writeLine("### Methods");
            for (m of methods) {
                try w.write("- `");
                if (m.isStatic()) try w.write("static ");
                if (m.isAsync()) try w.write("async ");
                try w.write(m.getName());
                try w.write("(");
                const params = try m.getParameters(alloc);
                defer { unsafe { alloc.free(params); } }
                let pi: usize = 0;
                while (pi < params.len) : (pi += 1) {
                    if (pi > 0) try w.write(", ");
                    try w.write(params[pi].getName());
                    try w.write(": ");
                    try w.write(params[pi].getTypeText() orelse "any");
                }
                try w.write("): ");
                try w.write(m.getReturnTypeText() orelse "void");
                try w.writeLine("`");
            }
            try w.newLine();
        }
    }

    // Interfaces
    const ifaces = try sf.getInterfaces(alloc);
    defer { unsafe { alloc.free(ifaces); } }
    for (iface of ifaces) {
        if (!iface.isExported()) continue;
        try w.write("## interface `");
        try w.write(iface.getName());
        try w.writeLine("`");
        try w.newLine();
        try writeJsDocsMarkdown(alloc, &w, try iface.getJsDocs(alloc));

        const props = try iface.getProperties(alloc);
        defer { unsafe { alloc.free(props); } }
        for (p of props) {
            try w.write("- `");
            if (p.isReadonly()) try w.write("readonly ");
            try w.write(p.getName());
            if (p.hasQuestionToken()) try w.write("?");
            try w.write(": ");
            try w.write(p.getTypeText() orelse "any");
            try w.writeLine("`");
        }
        try w.newLine();
    }

    // Functions
    const funcs = try sf.getFunctions(alloc);
    defer { unsafe { alloc.free(funcs); } }
    for (f of funcs) {
        if (!f.isExported()) continue;
        try w.write("## function `");
        try w.write(f.getName() orelse "anonymous");
        try w.write("(");
        const params = try f.getParameters(alloc);
        defer { unsafe { alloc.free(params); } }
        let pi: usize = 0;
        while (pi < params.len) : (pi += 1) {
            if (pi > 0) try w.write(", ");
            try w.write(params[pi].getName());
            if (params[pi].isOptional()) try w.write("?");
            try w.write(": ");
            try w.write(params[pi].getTypeText() orelse "any");
        }
        try w.write("): ");
        try w.write(f.getReturnTypeText() orelse "void");
        try w.writeLine("`");
        try w.newLine();
        try writeJsDocsMarkdown(alloc, &w, try f.getJsDocs(alloc));
    }

    // Type Aliases
    const tas = try sf.getTypeAliases(alloc);
    defer { unsafe { alloc.free(tas); } }
    for (ta of tas) {
        if (!ta.isExported()) continue;
        try w.write("## type `");
        try w.write(ta.getName());
        try w.write(" = ");
        try w.write(ta.getTypeText());
        try w.writeLine("`");
        try w.newLine();
        try writeJsDocsMarkdown(alloc, &w, try ta.getJsDocs(alloc));
    }

    // Enums
    const enums = try sf.getEnums(alloc);
    defer { unsafe { alloc.free(enums); } }
    for (en of enums) {
        if (!en.isExported()) continue;
        try w.write("## enum `");
        try w.write(en.getName());
        try w.writeLine("`");
        try w.newLine();
        try writeJsDocsMarkdown(alloc, &w, try en.getJsDocs(alloc));
        const members = try en.getMembers(alloc);
        defer { unsafe { alloc.free(members); } }
        for (m of members) {
            try w.write("- `");
            try w.write(m.getName());
            if (vt := m.getValueText()) {
                try w.write(" = ");
                try w.write(vt);
            }
            try w.writeLine("`");
        }
        try w.newLine();
    }

    return try w.toOwnedSlice();
}

fn writeJsDocsMarkdown(alloc: std.mem.Allocator, w: *CodeBlockWriter, docs: []ParsedJsDoc): !void {
    defer {
        let i: usize = 0;
        while (i < docs.len) : (i += 1) docs[i].deinit(alloc);
        unsafe { alloc.free(docs); }
    }
    for (doc of docs) {
        if (doc.description.len > 0) {
            try w.writeLine(doc.description);
            try w.newLine();
        }
        for (tag of doc.tags.items) {
            try w.write("- **@");
            try w.write(tag.tag_name);
            try w.write("**");
            if (tag.comment.len > 0) {
                try w.write(": ");
                try w.write(tag.comment);
            }
            try w.newLine();
        }
        if (doc.tags.items.len > 0) try w.newLine();
    }
}
