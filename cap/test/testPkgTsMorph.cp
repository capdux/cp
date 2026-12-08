// Comprehensive unit tests for packages/ts-morph (1:1 port of npm/ts-morph@28.0.0).
import {
    SyntaxKind, ModifierFlags, IndentationText, NewLineKind, QuoteKind, Scope,
    VariableDeclarationKind, ScriptTarget, ModuleKind,
    keywordFromText, syntaxKindName, getBinaryOperatorPrecedence,
    TsMorphError, ErrorBag, isValidTsIdentifier,
    CodeBlockWriter, CodeBlockWriterOptions, escapeStringLiteral, unescapeStringLiteral,
    InMemoryFileSystemHost, standardizePath, getRelativePathAsModuleSpecifier, matchGlob,
    StructureKind, ImportDeclarationStructure, ImportSpecifierStructure,
    FunctionDeclarationStructure, ParameterDeclarationStructure,
    ClassDeclarationStructure, PropertyDeclarationStructure, MethodDeclarationStructure,
    InterfaceDeclarationStructure, PropertySignatureStructure,
    EnumDeclarationStructure, EnumMemberStructure, TypeAliasDeclarationStructure,
    Scanner, LineMap, parseSourceFile,
    ManipulationSettings, FormatCodeSettings,
    Type, TypeChecker, CompilerOptions,
    SourceFile, Directory, Project, ProjectOptions, SourceFileCreateOptions,
    StructureExtractor, PrintNodeOptions, printNode,
    findSymbolReferencesInProject, extractInterfaceFromClass, setDeclarationExported,
    sortClassMembers, convertFunctionToArrow, addMissingReturnTypes,
    NodeQueryFilter, queryNodes, findCallsByCallee, DependencyGraph,
    computeFileMetrics, computeProjectMetrics, diffSourceFileApis,
    parseTsConfigFull, loadTsConfigWithExtends, serializeTsConfig,
    LanguageService,
    generateBarrelFile, generateTypeGuard, generateBuilderClass, generateMockFactory,
    SourceMapGenerator, MappingEntry, decodeMappings,
    LintConfig, lintProject,
    AstDumpOptions, dumpAstToJson, dumpAstToSExpr, computeAstStructuralHash,
    BundleOptions, bundleProject,
    parseParamTagText, validateJsDocCoverageForProject, generateMarkdownDocsForFile,
    TransformPipeline, convertVarToLet, upgradeLooseEquality, addJsExtensionsToRelativeImports,
    InheritanceGraph, CallGraph, findUnusedExportsInProject, fixMissingImportsInFile,
    TypeGuards,
} from "../../packages/ts-morph/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. SyntaxKind & Errors
    try std.testing.expectEqual(SyntaxKind.InterfaceKeyword, keywordFromText("interface").?);
    try std.testing.expectEqual(SyntaxKind.SatisfiesKeyword, keywordFromText("satisfies").?);
    try std.testing.expect(keywordFromText("myIdentifier") == null);
    try std.testing.expect(std.mem.eql(u8, syntaxKindName(.ClassDeclaration), "ClassDeclaration"));
    try std.testing.expect(getBinaryOperatorPrecedence(.AsteriskToken) > getBinaryOperatorPrecedence(.PlusToken));
    try std.testing.expect(isValidTsIdentifier("helloWorld_1"));
    try std.testing.expect(!isValidTsIdentifier("123invalid"));

    let err_bag = ErrorBag.init();
    defer err_bag.deinit(alloc);
    try err_bag.push(alloc, TsMorphError.fileNotFound("/missing.ts"));
    try std.testing.expectEqual(@as(usize, 1), err_bag.count());

    // 2. CodeBlockWriter
    let writer = CodeBlockWriter.init(alloc, CodeBlockWriterOptions{
        indent_number_of_spaces: 2,
        use_single_quote: true,
    });
    defer writer.deinit();
    try writer.write("export function greet(name: string): string");
    try writer.openBlock();
    try writer.write("return ");
    try writer.quote("Hello, world!");
    try writer.writeLine(";");
    try writer.closeBlock();
    try writer.newLine();
    try std.testing.expect(std.mem.indexOf(u8, writer.getText(), "  return 'Hello, world!';") != null);

    const escaped = try escapeStringLiteral(alloc, "a\nb", .Double);
    defer alloc.free(escaped);
    try std.testing.expect(std.mem.eql(u8, escaped, "a\\nb"));
    const unescaped = try unescapeStringLiteral(alloc, "\"a\\nb\"");
    defer alloc.free(unescaped);
    try std.testing.expect(std.mem.eql(u8, unescaped, "a\nb"));

    // 3. VFS, Path utilities & Glob matching
    const norm = try standardizePath(alloc, "/project/src/../src/./utils/math.ts");
    defer alloc.free(norm);
    try std.testing.expect(std.mem.eql(u8, norm, "/project/src/utils/math.ts"));

    const rel_spec = try getRelativePathAsModuleSpecifier(alloc, "/project/src/app.ts", "/project/src/utils/math.ts");
    defer alloc.free(rel_spec);
    try std.testing.expect(std.mem.eql(u8, rel_spec, "./utils/math"));

    try std.testing.expect(matchGlob("src/**/*.ts", "src/core/parser.ts"));
    try std.testing.expect(matchGlob("src/*.{ts,tsx}", "src/App.tsx"));
    try std.testing.expect(!matchGlob("src/*.ts", "src/sub/a.ts"));

    // 4. Scanner & LineMap
    const sample_src =
        \\/** Adds two numbers.
        \\ * @param {number} a - first number
        \\ * @param {number} b - second number
        \\ */
        \\export function add(a: number, b: number): number {
        \\    return a + b;
        \\}
    ;
    let scanner = Scanner.init(sample_src);
    let scan_res = try scanner.scanAll(alloc);
    defer scan_res.deinit(alloc);
    try std.testing.expect(scan_res.tokens.items.len > 10);
    try std.testing.expectEqual(@as(usize, 1), scan_res.comments.items.len);
    try std.testing.expect(scan_res.comments.items[0].is_jsdoc);

    let lmap = try LineMap.build(alloc, sample_src);
    defer lmap.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 7), lmap.getLineCount());

    // 5. Project, Directory & SourceFile AST Parsing + Queries
    let project = try Project.init(alloc, ProjectOptions{
        compiler_options: CompilerOptions{
            target: .ES2022,
            module: .ESNext,
            declaration: true,
            strict: true,
        },
        manipulation_settings: ManipulationSettings{
            indentation_text: .TwoSpaces,
            quote_kind: .Double,
        },
    });
    defer project.deinit();

    const src_dir = try project.createDirectory("/src");
    try std.testing.expect(src_dir.exists());
    try std.testing.expect(std.mem.eql(u8, src_dir.getBaseName(), "src"));

    const models_code =
        \\/** User account interface. */
        \\export interface User {
        \\    readonly id: number;
        \\    name: string;
        \\    email?: string;
        \\}
        \\
        \\export type UserId = number | string;
        \\
        \\export enum Role {
        \\    Admin = "ADMIN",
        \\    Member = "MEMBER",
        \\}
        \\
        \\/** Base entity class. */
        \\export class Entity {
        \\    public id: number = 0;
        \\}
        \\
        \\/** Concrete account class. */
        \\export class Account extends Entity implements User {
        \\    public readonly id: number;
        \\    public name: string;
        \\    private secret: string = "x";
        \\
        \\    constructor(id: number, name: string) {
        \\        this.id = id;
        \\        this.name = name;
        \\    }
        \\
        \\    public getDisplayName(): string {
        \\        return this.name;
        \\    }
        \\
        \\    public static createDefault(): Account {
        \\        return new Account(1, "Guest");
        \\    }
        \\}
    ;
    const models_sf = try project.createSourceFile("/src/models.ts", models_code, SourceFileCreateOptions{});
    try std.testing.expectEqual(@as(usize, 1), project.getSourceFileCount());

    const user_iface = try models_sf.getInterfaceOrThrow("User");
    try std.testing.expect(user_iface.isExported());
    const user_props = try user_iface.getProperties(alloc);
    defer alloc.free(user_props);
    try std.testing.expectEqual(@as(usize, 3), user_props.len);
    try std.testing.expect(user_props[0].isReadonly());
    try std.testing.expect(user_props[2].hasQuestionToken());

    const role_enum = try models_sf.getEnumOrThrow("Role");
    const role_members = try role_enum.getMembers(alloc);
    defer alloc.free(role_members);
    try std.testing.expectEqual(@as(usize, 2), role_members.len);

    const acct_cls = try models_sf.getClassOrThrow("Account");
    try std.testing.expect(std.mem.eql(u8, acct_cls.getExtends().?.getText(), "Entity"));
    const acct_impls = try acct_cls.getImplements(alloc);
    defer alloc.free(acct_impls);
    try std.testing.expectEqual(@as(usize, 1), acct_impls.len);
    try std.testing.expect(acct_cls.getMethod("getDisplayName") != null);
    try std.testing.expect(TypeGuards.isClassDeclaration(acct_cls.node));

    // 6. AST Manipulation: addImport, addFunction, addClassProperty, renameSymbol, organizeImports
    const service_code =
        \\import { Role } from "./models";
        \\import { UnusedThing } from "./models";
        \\import { Account } from "./models";
        \\
        \\/** Greet an account.
        \\ * @param account - The account to greet
        \\ */
        \\export function greetAccount(account: Account): string {
        \\    const r: Role = Role.Member;
        \\    return account.getDisplayName();
        \\}
    ;
    const service_sf = try project.createSourceFile("/src/service.ts", service_code, SourceFileCreateOptions{});

    // Organize imports merges duplicate `./models` imports, sorts alphabetically, and removes UnusedThing
    try service_sf.organizeImports();
    const org_text = service_sf.getFullText();
    try std.testing.expect(std.mem.indexOf(u8, org_text, "import { Account, Role } from \"./models\";") != null);
    try std.testing.expect(std.mem.indexOf(u8, org_text, "UnusedThing") == null);

    // Add a new exported function declaratively
    const fn_params: [1]ParameterDeclarationStructure = .{
        ParameterDeclarationStructure{ name: "x", type_text: "number" },
    };
    try service_sf.addFunction(FunctionDeclarationStructure{
        name: "doubleValue",
        is_exported: true,
        parameters: &fn_params,
        return_type: "number",
        statements: "return x * 2;",
    });
    try std.testing.expect(service_sf.getFunction("doubleValue") != null);

    // Add property to class Account
    const added_prop = try models_sf.addClassProperty("Account", PropertyDeclarationStructure{
        name: "active",
        scope: .Public,
        type_text: "boolean",
        initializer: "true",
    });
    try std.testing.expect(added_prop);
    try std.testing.expect(models_sf.getClass("Account").?.getProperty("active") != null);

    // 7. TypeChecker & Diagnostics
    const tc = try project.getTypeChecker();
    try std.testing.expect(tc.getSymbolByName("Account") != null);
    try std.testing.expect(tc.getSymbolByName("greetAccount") != null);

    const str_ty = Type.fromText("string");
    const union_ty = Type.fromText("string | number");
    try std.testing.expect(str_ty.isString());
    try std.testing.expect(union_ty.isUnion());
    try std.testing.expect(str_ty.isAssignableTo(union_ty));

    const diags = try project.getPreEmitDiagnostics(alloc);
    defer alloc.free(diags);
    try std.testing.expectEqual(@as(usize, 0), diags.len);

    // 8. Emit JS & .d.ts to memory
    let emit_res = try project.emitToMemory(alloc);
    defer emit_res.deinit();
    try std.testing.expect(!emit_res.getEmitSkipped());
    // 2 source files x (JS + .d.ts) = 4 emitted files
    try std.testing.expectEqual(@as(usize, 4), emit_res.getFiles().len);

    // 9. StructureExtractor & printNode
    let ext = StructureExtractor.init(alloc);
    defer ext.deinit();
    const extracted_fn = try ext.extractFunction(service_sf.getFunction("doubleValue").?);
    try std.testing.expect(std.mem.eql(u8, extracted_fn.name, "doubleValue"));
    try std.testing.expect(std.mem.eql(u8, extracted_fn.return_type, "number"));

    const printed = try printNode(alloc, service_sf.getFunction("doubleValue").?.node, PrintNodeOptions{});
    defer alloc.free(printed);
    try std.testing.expect(std.mem.indexOf(u8, printed, "export function doubleValue(x: number): number") != null);

    // 10. Refactoring: extractInterfaceFromClass, convertFunctionToArrow, references
    const extracted_iface = (try extractInterfaceFromClass(alloc, models_sf, "Account", "IAccount")).?;
    defer alloc.free(extracted_iface);
    try std.testing.expect(std.mem.indexOf(u8, extracted_iface, "export interface IAccount") != null);
    try std.testing.expect(std.mem.indexOf(u8, extracted_iface, "secret") == null);

    const refs = try findSymbolReferencesInProject(alloc, &project, "Account");
    defer alloc.free(refs);
    try std.testing.expect(refs.len >= 3);

    // 11. DependencyGraph, Metrics & Structural API Diff
    let dep_graph = try DependencyGraph.build(alloc, &project);
    defer dep_graph.deinit();
    try std.testing.expectEqual(@as(usize, 1), dep_graph.getEdgeCount());
    try std.testing.expect(!(try dep_graph.hasCircularDependency(alloc)));

    const proj_metrics = try computeProjectMetrics(alloc, &project);
    try std.testing.expectEqual(@as(usize, 2), proj_metrics.file_count);
    try std.testing.expect(proj_metrics.total_classes >= 2);

    // 12. tsconfig.json JSONC parsing & path alias resolution
    const tsconfig_raw =
        \\{
        \\  // Compiler settings
        \\  "compilerOptions": {
        \\    "target": "ES2022",
        \\    "module": "CommonJS",
        \\    "strict": true,
        \\    "paths": {
        \\      "@models/*": ["src/models/*"]
        \\    }
        \\  },
        \\  "include": ["src/**/*.ts"]
        \\}
    ;
    let ts_cfg = try parseTsConfigFull(alloc, tsconfig_raw);
    defer ts_cfg.deinit();
    try std.testing.expect(ts_cfg.compiler_options.strict);
    try std.testing.expectEqual(ModuleKind.CommonJS, ts_cfg.compiler_options.module);
    const resolved_alias = (try ts_cfg.resolvePathAlias(alloc, "@models/user")).?;
    defer alloc.free(resolved_alias);
    try std.testing.expect(std.mem.eql(u8, resolved_alias, "src/models/user"));

    // 13. LanguageService (definitions, implementations, quick info, completions, outline)
    let ls = LanguageService.init(&project);
    const defs = try ls.getDefinitionsByName(alloc, "Account");
    defer alloc.free(defs);
    try std.testing.expectEqual(@as(usize, 1), defs.len);

    const impls = try ls.getImplementationsByName(alloc, "User");
    defer alloc.free(impls);
    try std.testing.expectEqual(@as(usize, 1), impls.len);

    const outline = try ls.getNavigationTree(alloc, "/src/models.ts");
    defer alloc.free(outline);
    try std.testing.expect(outline.len >= 5);

    // 14. Code Generation: barrel, type guard, builder, mock factory
    const barrel = try generateBarrelFile(alloc, &project, "/src", project.getManipulationSettings());
    defer alloc.free(barrel);
    try std.testing.expect(std.mem.indexOf(u8, barrel, "export * from \"./models\";") != null);

    const guard = try generateTypeGuard(alloc, models_sf.getInterface("User").?, project.getManipulationSettings());
    defer alloc.free(guard);
    try std.testing.expect(std.mem.indexOf(u8, guard, "export function isUser(value: unknown): value is User") != null);

    const builder = try generateBuilderClass(alloc, models_sf.getInterface("User").?, project.getManipulationSettings());
    defer alloc.free(builder);
    try std.testing.expect(std.mem.indexOf(u8, builder, "withName(value: string): this") != null);

    const mock_fn = try generateMockFactory(alloc, models_sf.getInterface("User").?, project.getManipulationSettings());
    defer alloc.free(mock_fn);
    try std.testing.expect(std.mem.indexOf(u8, mock_fn, "export function createMockUser") != null);

    // 15. SourceMap v3 VLQ round-trip
    let smg = SourceMapGenerator.init(alloc, "bundle.js");
    defer smg.deinit();
    const s_idx = try smg.addSource("/src/models.ts");
    try smg.addMapping(MappingEntry{
        generated_line: 0,
        generated_column: 0,
        source_index: s_idx,
        original_line: 4,
        original_column: 2,
    });
    const vlq = try smg.encodeMappings(alloc);
    defer alloc.free(vlq);
    const decoded = try decodeMappings(alloc, vlq);
    defer alloc.free(decoded);
    try std.testing.expectEqual(@as(usize, 1), decoded.len);
    try std.testing.expectEqual(@as(u32, 4), decoded[0].original_line);

    // 16. Linter, AST Serializer, Bundler, JSDoc Engine, Codemod Pipeline, InheritanceGraph
    let lint_rep = try lintProject(alloc, &project, LintConfig.recommended());
    defer lint_rep.deinit();
    try std.testing.expectEqual(@as(usize, 0), lint_rep.getErrorCount());

    const ast_json = try dumpAstToJson(alloc, models_sf.getRootNode().?, AstDumpOptions{});
    defer alloc.free(ast_json);
    try std.testing.expect(std.mem.indexOf(u8, ast_json, "\"kind\":\"SourceFile\"") != null);
    try std.testing.expect(computeAstStructuralHash(models_sf.getRootNode().?) != 0);

    let bundle_res = try bundleProject(alloc, &project, BundleOptions{
        entry_file: "/src/service.ts",
        generate_source_map: true,
    });
    defer bundle_res.deinit();
    try std.testing.expect(std.mem.indexOf(u8, bundle_res.getCode(), "class Account") != null);
    try std.testing.expect(std.mem.indexOf(u8, bundle_res.getSourceMapJson(), "\"version\":3") != null);

    const ptag = parseParamTagText("{string} [name] - User display name");
    try std.testing.expect(std.mem.eql(u8, ptag.name, "name"));
    try std.testing.expect(ptag.is_optional);

    const md_docs = try generateMarkdownDocsForFile(alloc, models_sf);
    defer alloc.free(md_docs);
    try std.testing.expect(std.mem.indexOf(u8, md_docs, "## class `Account`") != null);

    let inh = try InheritanceGraph.build(alloc, &project);
    defer inh.deinit();
    try std.testing.expect(inh.isSubtypeOf("Account", "Entity"));
    try std.testing.expect(inh.isSubtypeOf("Account", "User"));

    // Codemod test on a scratch file
    const legacy_sf = try project.createSourceFile("/src/legacy.ts", "var x = 1;\nif (x == 1) { debugger; }\n", SourceFileCreateOptions{});
    const pipeline = TransformPipeline{
        convert_var_to_let: true,
        upgrade_loose_equality: true,
        strip_debugger: true,
    };
    const stats = try pipeline.run(alloc, &project);
    try std.testing.expect(stats.edits_applied >= 3);
    try std.testing.expect(std.mem.indexOf(u8, legacy_sf.getFullText(), "let x = 1;") != null);
    try std.testing.expect(std.mem.indexOf(u8, legacy_sf.getFullText(), "===") != null);
    try std.testing.expect(std.mem.indexOf(u8, legacy_sf.getFullText(), "debugger") == null);
}
