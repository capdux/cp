// Multi-file TypeScript module bundler with topological ordering, relative import stripping, and optional JS emit.
import { strEq } from "cap:ascii";
import { SyntaxKind, ModifierFlags } from "./syntax_kind.cp";
import { CodeBlockWriter } from "./code_writer.cp";
import { Node } from "./ast_node.cp";
import { ImportDeclaration, ExportDeclaration } from "./ast_modules.cp";
import { CompilerOptions, emitJavaScript } from "./emit.cp";
import { SourceFile } from "./source_file.cp";
import { Project } from "./project.cp";
import { DependencyGraph } from "./ast_queries.cp";
import { SourceMapGenerator, MappingEntry } from "./source_map.cp";
const std = @import("std");

/// Options for `bundleProject`.
pub struct BundleOptions {
    /// Entry file path (empty means bundle all files in topological order).
    entry_file: string = "",
    /// If true, emit transpiled JavaScript instead of bundled TypeScript.
    emit_js: bool = false,
    /// Emit section banner comments `// --- <file_path> ---`.
    include_banners: bool = true,
    /// Generate a companion SourceMap v3 JSON.
    generate_source_map: bool = false,
    /// Output bundle file name (for SourceMap metadata).
    out_file: string = "bundle.ts",
    /// Compiler options used when `emit_js` is true.
    compiler_options: CompilerOptions = CompilerOptions{},
}

/// Output produced by `bundleProject`.
pub struct BundleResult {
    alloc: std.mem.Allocator,
    code: []u8,
    source_map_json: []const u8 = "",
    included_files: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    has_circular_dependency: bool = false,

    pub fn deinit(*_) {
        _.alloc.free(_.code);
        if (_.source_map_json.len > 0) _.alloc.free(_.source_map_json);
        _.included_files.deinit(_.alloc);
    }

    pub fn getCode(): string { return _.code; }
    pub fn getSourceMapJson(): string { return _.source_map_json; }
    pub fn getIncludedFiles(): []const string { return _.included_files.items; }
}

/// Bundle all (or entry-reachable) SourceFiles in a `Project` into a single ordered TS or JS file.
pub fn bundleProject(alloc: std.mem.Allocator, project: *Project, opts: BundleOptions): BundleResult! {
    let graph = try DependencyGraph.build(alloc, project);
    defer graph.deinit();

    const has_cycle = try graph.hasCircularDependency(alloc);
    const topo = try graph.getTopologicalOrder(alloc);
    defer alloc.free(topo);

    // Build ordered file list (fallback to project order if a cycle omitted some nodes)
    let ordered = std.ArrayListUnmanaged(string).empty;
    defer ordered.deinit(alloc);
    for (p of topo) {
        try ordered.append(alloc, p);
    }
    for (sf of project.getSourceFiles()) {
        const fp = sf.getFilePath();
        let present = false;
        for (existing of ordered.items) {
            if (strEq(existing, fp)) {
                present = true;
                break;
            }
        }
        if (!present) try ordered.append(alloc, fp);
    }

    // Collect external (non-relative) imports once at the top
    let external_imports = std.ArrayListUnmanaged(string).empty;
    defer external_imports.deinit(alloc);

    let included = std.ArrayListUnmanaged(string).empty;
    errdefer included.deinit(alloc);

    let writer = CodeBlockWriter.initDefault(alloc);
    defer writer.deinit();

    let smg = SourceMapGenerator.init(alloc, opts.out_file);
    defer smg.deinit();

    // Pass 1: gather deduplicated external imports
    for (fp of ordered.items) {
        const sf = project.getSourceFile(fp) orelse continue;
        const imps = try sf.getImportDeclarations(alloc);
        defer alloc.free(imps);
        for (imp of imps) {
            if (imp.isModuleSpecifierRelative()) continue;
            const txt = imp.getText();
            let dup = false;
            for (prev of external_imports.items) {
                if (strEq(prev, txt)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) try external_imports.append(alloc, txt);
        }
    }

    let gen_line: u32 = 0;
    for (ext_imp of external_imports.items) {
        try writer.writeLine(ext_imp);
        gen_line += 1;
    }
    if (external_imports.items.len > 0) {
        try writer.newLine();
        gen_line += 1;
    }

    // Pass 2: emit each module body in topological order, stripping internal relative imports
    for (fp of ordered.items) {
        const sf = project.getSourceFile(fp) orelse continue;
        try included.append(alloc, fp);

        const src_idx = if (opts.generate_source_map) try smg.addSource(fp) else 0;

        if (opts.include_banners) {
            try writer.write("// --- ");
            try writer.writeLine(fp);
            gen_line += 1;
        }

        if (opts.emit_js) {
            const js_code = try emitJavaScript(alloc, &sf.tree, opts.compiler_options);
            defer alloc.free(js_code);
            let it = std.mem.splitScalar(u8, js_code, '\n');
            let orig_line: u32 = 0;
            while (line := it.next()) {
                const trimmed = std.mem.trim(u8, line, " \t\r");
                if (std.mem.startsWith(u8, trimmed, "import ") and
                    (std.mem.indexOf(u8, trimmed, "\"./") != null or
                        std.mem.indexOf(u8, trimmed, "'./") != null or
                        std.mem.indexOf(u8, trimmed, "\"../") != null or
                        std.mem.indexOf(u8, trimmed, "'../") != null))
                {
                    orig_line += 1;
                    continue;
                }
                if (opts.generate_source_map and trimmed.len > 0) {
                    try smg.addMapping(MappingEntry{
                        generated_line: gen_line,
                        generated_column: 0,
                        source_index: src_idx,
                        original_line: orig_line,
                        original_column: 0,
                    });
                }
                try writer.writeLine(line);
                gen_line += 1;
                orig_line += 1;
            }
        } else {
            const root = sf.getRootNode() orelse continue;
            for (cid of root.getChildIds()) {
                const n = Node{ tree: &sf.tree, id: cid };
                if (n.getKind() == .ImportDeclaration) continue;
                if (n.getKind() == .ExportDeclaration) {
                    const exp = ExportDeclaration{ node: n };
                    if (exp.hasModuleSpecifier()) continue;
                }
                const is_entry = opts.entry_file.len == 0 or strEq(fp, opts.entry_file);
                let stmt_text = n.getText();
                if (!is_entry and std.mem.startsWith(u8, stmt_text, "export ")) {
                    stmt_text = stmt_text["export ".len..];
                }
                if (opts.generate_source_map) {
                    const orig_line: u32 = @intCast(if (n.getStartLineNumber() > 0) (n.getStartLineNumber() - 1) else 0);
                    try smg.addMapping(MappingEntry{
                        generated_line: gen_line,
                        generated_column: 0,
                        source_index: src_idx,
                        original_line: orig_line,
                        original_column: 0,
                    });
                }
                try writer.writeLine(stmt_text);
                // Advance generated line counter
                for (ch of stmt_text) {
                    if (ch == '\n') gen_line += 1;
                }
                gen_line += 1;
            }
        }

        try writer.newLine();
        gen_line += 1;
    }

    const sm_json = if (opts.generate_source_map) try smg.toJson(alloc) else "";
    return BundleResult{
        alloc: alloc,
        code: try writer.toOwnedSlice(),
        source_map_json: sm_json,
        included_files: included,
        has_circular_dependency: has_cycle,
    };
}
