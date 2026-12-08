const std = @import("std");
import {
    parse,
    Transforms,
    ParserOptions,
    TransformOptions,
    FlowOption,
    SourceType,
    ReactRuntimeTarget,
    NodeKind,
    TokenType,
    CommentType,
    LiteralKind,
    AstNode,
    isParserOptionKey,
    normalizeParserOptions,
    isReservedWord,
    isContextualKeyword,
    GenID,
    createSyntaxError,
    decodeUTF8String,
    parseDocblockString,
    getModuleDocblock,
    getVisitorKeys,
    getVisitorKeysForKind,
    getVisitorKeysByName,
    isFlowTypeNode,
    isJSXNode,
    isMatchPatternNode,
    SimpleTraverser,
    TraverseAction,
    arrayIsEqual,
    insertInArray,
    removeFromArray,
    replaceInArray,
    shallowCloneNode,
    deepCloneNode,
    updateAllParentPointers,
    mutateESTreeASTForPrettier,
    FlowParserSerializer,
    FlowParserDeserializer,
    BabelPluginSyntaxFlowParser,
    BabelPluginOptions,
    ParseLangTypes,
    attachComments,
    ident,
    stringLiteral,
    numberLiteral,
    booleanLiteral,
    nullLiteral,
    conjunction,
    disjunction,
    typeofExpression,
    FLAG_ASYNC,
    FLAG_EXACT,
    FLAG_INEXACT,
    FLAG_SELF_CLOSING,
} from "flow-parser";

struct CountCtx {
    entered: usize = 0,
    left: usize = 0,
    skipIdentifiers: bool = false,
    breakAt: usize = 0,
}

fn countEnter(ctxPtr: *anyopaque, node: *AstNode, _: (*AstNode)?): TraverseAction {
    let ctx: *CountCtx = undefined;
    unsafe {
        ctx = @ptrCast(@alignCast(ctxPtr));
    }
    ctx.entered += 1;
    if (ctx.breakAt > 0 && ctx.entered >= ctx.breakAt) return .break_;
    if (ctx.skipIdentifiers && node.kind == .Identifier) return .skip;
    return .continue_;
}

fn countLeave(ctxPtr: *anyopaque, _: *AstNode, _: (*AstNode)?): TraverseAction {
    let ctx: *CountCtx = undefined;
    unsafe {
        ctx = @ptrCast(@alignCast(ctxPtr));
    }
    ctx.left += 1;
    return .continue_;
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. ParserOptions & ParserOptionsKeys
    if (!isParserOptionKey("flow")) return error.BadOptionKey;
    if (!isParserOptionKey("enableExperimentalComponentSyntax")) return error.BadOptionKey;
    if (isParserOptionKey("nonexistentOption")) return error.UnexpectedOptionKey;

    const normMjs = normalizeParserOptions(ParserOptions{
        flow: .all,
        sourceFilename: "index.mjs",
        sourceType: .unambiguous,
    });
    if (!normMjs.enableTypes) return error.ExpectedEnableTypes;
    if (normMjs.sourceType == null || normMjs.sourceType.? != .module) return error.ExpectedModuleForMjs;

    // 2. isReservedWord, GenID, createSyntaxError, decodeUTF8String
    if (!isReservedWord("function") || !isReservedWord("enum") || !isReservedWord("yield")) return error.BadReserved;
    if (isReservedWord("component") || isReservedWord("fooBar")) return error.BadNonReserved;
    if (!isContextualKeyword("component") || !isContextualKeyword("match") || !isContextualKeyword("record")) return error.BadContextual;

    let gen = try GenID.init(alloc, "match");
    defer gen.deinit();
    try gen.addUsage("$$gen$match0");
    const g1 = try gen.id();
    const g2 = try gen.id();
    if (!std.mem.eql(u8, g1, "$$gen$match1")) return error.BadGenId1;
    if (!std.mem.eql(u8, g2, "$$gen$match2")) return error.BadGenId2;

    const utf8Raw: []const u8 = "hi\x00!\xc3\xa9 ok";
    const decoded = try decodeUTF8String(alloc, 0, utf8Raw.len, utf8Raw);
    defer alloc.free(decoded);
    if (decoded.len != 9 || decoded[2] != 0) return error.BadDecodeUTF8;

    // 3. Docblock parsing & getModuleDocblock
    const docSrc =
        \\/**
        \\ * @flow strict-local
        \\ * @format
        \\ * @tag a
        \\ * @tag b
        \\ */
        \\const x: number = 42;
    ;
    let docParsed = try parse(alloc, docSrc, ParserOptions{ flow: .detect, tokens: true });
    defer docParsed.deinit();
    if (!docParsed.hasFlowPragma) return error.ExpectedFlowPragma;
    if (docParsed.tokens.len == 0) return error.ExpectedTokens;
    const maybeDoc = try getModuleDocblock(docParsed.allocator(), docParsed.program, docParsed.comments);
    if (maybeDoc == null) return error.ExpectedDocblock;
    let doc = maybeDoc.?;
    defer doc.deinit(docParsed.allocator());
    if (!doc.has("flow") || !doc.has("format")) return error.MissingDocblockDirective;
    const flowVals = doc.get("flow").?;
    if (flowVals.len != 1 || !std.mem.eql(u8, flowVals[0], "strict-local")) return error.BadFlowDirective;
    const tagVals = doc.get("tag").?;
    if (tagVals.len != 2 || !std.mem.eql(u8, tagVals[1], "b")) return error.BadTagDirective;

    // 4. Full JS + Flow + JSX parsing
    const flowCode =
        \\// @flow
        \\import type { Foo } from "mod";
        \\import { bar, type Baz } from "mod2";
        \\type Alias<+T: string = "a"> = {| a: T, b?: ?number, ... |};
        \\opaque type ID: string = string;
        \\interface Greetable extends Base { greet(name: string): void }
        \\async function compute<T>(this: Ctx, x: T, y?: number): Promise<T> {
        \\  const v: number = (x as any)?.prop?.() ?? 1;
        \\  const el = <Card title="hi" {...props}><span>{v}</span></Card>;
        \\  return el;
        \\}
    ;
    let flowRes = try parse(alloc, flowCode, ParserOptions{ flow: .all });
    defer flowRes.deinit();
    if (flowRes.hasErrors()) return error.UnexpectedFlowParseErrors;
    if (flowRes.sourceType != .module) return error.ExpectedModuleSourceType;
    const fBody = flowRes.body();
    if (fBody.len != 6) return error.BadFlowBodyCount;
    if (fBody[0].kind != .ImportDeclaration || !std.mem.eql(u8, fBody[0].importKind, "type")) return error.ExpectedImportType;
    if (fBody[2].kind != .TypeAlias) return error.ExpectedTypeAlias;
    if (fBody[3].kind != .OpaqueType) return error.ExpectedOpaqueType;
    if (fBody[4].kind != .InterfaceDeclaration) return error.ExpectedInterfaceDecl;
    if (fBody[5].kind != .FunctionDeclaration || !fBody[5].getFlag(FLAG_ASYNC)) return error.ExpectedAsyncFn;

    const synErr = createSyntaxError(fBody[2], "test syntax error");
    if (synErr.line < 1 || !std.mem.eql(u8, synErr.message, "test syntax error")) return error.BadSyntaxError;

    // 5. Visitor keys & SimpleTraverser & array/node mutation helpers
    const progKeys = getVisitorKeysForKind(.Program);
    if (progKeys.items.len != 1 || !std.mem.eql(u8, progKeys.items[0], "body")) return error.BadProgVisitorKeys;
    const fnKeys = try getVisitorKeysByName("FunctionDeclaration", null);
    if (fnKeys.items.len != 6) return error.BadFnVisitorKeys;
    if (!isFlowTypeNode(.UnionTypeAnnotation) || !isJSXNode(.JSXElement) || !isMatchPatternNode(.MatchOrPattern)) {
        return error.BadNodeClassifiers;
    }

    let cctx = CountCtx{};
    let traverser = SimpleTraverser.init(null);
    unsafe {
        traverser.traverse(flowRes.program, @ptrCast(&cctx), &countEnter, &countLeave);
    }
    if (cctx.entered < 15 || cctx.entered != cctx.left) return error.BadTraverseCounts;

    // Test array helpers
    const n1 = try ident(flowRes.allocator(), "a", null);
    const n2 = try ident(flowRes.allocator(), "b", null);
    const n3 = try ident(flowRes.allocator(), "c", null);
    const baseArr: [2]*AstNode = .{ n1, n2 };
    const insArg: [1]*AstNode = .{n3};
    const inserted = try insertInArray(flowRes.allocator(), &baseArr, 1, &insArg);
    if (inserted.len != 3 || inserted[1] != n3) return error.BadInsertInArray;
    const removed = try removeFromArray(flowRes.allocator(), inserted, 1);
    if (!arrayIsEqual(removed, &baseArr)) return error.BadRemoveFromArray;
    const replaced = try replaceInArray(flowRes.allocator(), &baseArr, 0, &insArg);
    if (replaced.len != 2 || replaced[0] != n3) return error.BadReplaceInArray;

    // Test deepCloneNode & updateAllParentPointers
    const clonedProg = try deepCloneNode(flowRes.allocator(), flowRes.program, null);
    updateAllParentPointers(clonedProg, null);
    if (clonedProg == flowRes.program || clonedProg.getChildList("body").len != fBody.len) return error.BadDeepClone;

    // 6. StripFlowTypes transform
    const stripped = try Transforms.stripFlowTypes(flowRes.allocator(), flowRes.program, ParserOptions{});
    const strippedBody = stripped.getChildList("body");
    // Import type, TypeAlias, OpaqueType, InterfaceDeclaration should be stripped -> 2 nodes left (import { bar } + function compute)
    if (strippedBody.len != 2) return error.BadStrippedBodyCount;
    if (strippedBody[0].getChildList("specifiers").len != 1) return error.ExpectedTypeSpecStripped;
    if (strippedBody[1].getChild("returnType") != null) return error.ExpectedReturnTypeStripped;
    // `this: Ctx` param should be removed -> 2 params left (x, y)
    if (strippedBody[1].getChildList("params").len != 2) return error.ExpectedThisParamStripped;

    // 7. StripFlowTypesForBabel transform
    let babelFlowRes = try parse(alloc, "type S = symbol; type B = bigint; declare enum E { A }", ParserOptions{ flow: .all });
    defer babelFlowRes.deinit();
    const babelStripped = try Transforms.stripFlowTypesForBabel(babelFlowRes.allocator(), babelFlowRes.program, ParserOptions{});
    const bBody = babelStripped.getChildList("body");
    if (bBody.len != 3) return error.BadBabelStripCount;
    if (bBody[0].getChild("right").?.kind != .GenericTypeAnnotation) return error.ExpectedSymbolToGeneric;
    if (bBody[1].getChild("right").?.kind != .GenericTypeAnnotation) return error.ExpectedBigIntToGeneric;
    if (bBody[2].kind != .DeclareVariable) return error.ExpectedDeclareEnumToVar;

    // 8. TransformEnumSyntax (mirrored + explicit)
    let enumRes = try parse(alloc, "enum Color { Red, Green, Blue }\nenum Status of number { Ok = 200, NotFound = 404 }", ParserOptions{ flow: .all });
    defer enumRes.deinit();
    const enumTr = try Transforms.transformEnumSyntax(enumRes.allocator(), enumRes.program, ParserOptions{});
    const eBody = enumTr.getChildList("body");
    if (eBody.len != 2 || eBody[0].kind != .VariableDeclaration || eBody[1].kind != .VariableDeclaration) {
        return error.BadEnumTransform;
    }

    // 9. TransformRecordSyntax
    let recRes = try parse(alloc, "record Point { x: number = 0, y: number = 0 }\nconst p = Point { x: 1, y: 2 };", ParserOptions{ flow: .all });
    defer recRes.deinit();
    if (recRes.body()[0].kind != .RecordDeclaration) return error.ExpectedRecordDecl;
    const recTr = try Transforms.transformRecordSyntax(recRes.allocator(), recRes.program, ParserOptions{});
    if (recTr.getChildList("body")[0].kind != .ClassDeclaration) return error.ExpectedRecordToClass;

    // 10. TransformComponentSyntax (React 19 vs React 18 ref forwarding)
    let comp19Res = try parse(alloc, "component Greeting(name: string = \"world\", ...rest: any) { return <div>{name}</div>; }", ParserOptions{ flow: .all });
    defer comp19Res.deinit();
    if (comp19Res.body()[0].kind != .ComponentDeclaration) return error.ExpectedComponentDecl;
    const comp19Tr = try Transforms.transformComponentSyntax(comp19Res.allocator(), comp19Res.program, ParserOptions{ reactRuntimeTarget: .v19 });
    if (comp19Tr.getChildList("body")[0].kind != .FunctionDeclaration) return error.ExpectedComponentToFn;

    let comp18Res = try parse(alloc, "component Input(label: string, ref: any) { return <input />; }", ParserOptions{ flow: .all });
    defer comp18Res.deinit();
    const comp18Tr = try Transforms.transformComponentSyntax(comp18Res.allocator(), comp18Res.program, ParserOptions{ reactRuntimeTarget: .v18 });
    // React 18 forwardRef emits const Input = React.forwardRef(...) + Input.displayName = "Input"
    if (comp18Tr.getChildList("body").len != 2) return error.ExpectedForwardRefAndDisplayName;

    // 11. TransformMatchSyntax (MatchExpression + MatchStatement)
    let matchRes = try parse(alloc, "const out = match (x) { 1 | 2 => \"small\", { a: const v } if (v > 0) => v, _ => 0 };", ParserOptions{ flow: .all });
    defer matchRes.deinit();
    const matchTr = try Transforms.transformMatchSyntax(matchRes.allocator(), matchRes.program, ParserOptions{});
    const mDecl = matchTr.getChildList("body")[0].getChildList("declarations")[0];
    if (mDecl.getChild("init").?.kind != .CallExpression) return error.ExpectedMatchExprToIIFE;

    // 12. mutateESTreeASTForPrettier
    let pretRes = try parse(alloc, "const x = a?.b(); type G = Foo<number>;", ParserOptions{ flow: .all });
    defer pretRes.deinit();
    try mutateESTreeASTForPrettier(pretRes.allocator(), pretRes.program, null, "3.2.0");
    const pretInit = pretRes.body()[0].getChildList("declarations")[0].getChild("init").?;
    if (pretInit.kind != .OptionalCallExpression) return error.ExpectedOptionalCallForPrettier;
    const pretGeneric = pretRes.body()[1].getChild("right").?;
    if (!pretGeneric.hasKey("typeParameters") || pretGeneric.hasKey("typeArguments")) {
        return error.ExpectedTypeParamsRenameForPrettier;
    }

    // 13. Binary AST Serializer & Deserializer round-trip
    let binSrcRes = try parse(alloc, "// header\nconst answer: number = 42;", ParserOptions{ flow: .all, tokens: true });
    defer binSrcRes.deinit();
    let ser = FlowParserSerializer.init(binSrcRes.allocator());
    const wireBuf = try ser.serializeProgram(binSrcRes.program, binSrcRes.comments, binSrcRes.tokens, binSrcRes.errors);
    if (wireBuf.byteSize() == 0) return error.EmptyBinaryAst;
    let deser = FlowParserDeserializer.init(binSrcRes.allocator(), &wireBuf, ParserOptions{ tokens: true });
    const roundTrip = try deser.deserialize();
    if (roundTrip.program.kind != .Program) return error.BadDeserializedProgram;
    if (roundTrip.program.getChildList("body").len != 1) return error.BadDeserializedBody;
    if (roundTrip.comments.len != 1) return error.BadDeserializedComments;
    if (roundTrip.tokens.len != binSrcRes.tokens.len) return error.BadDeserializedTokens;

    // 14. BabelPluginSyntaxFlowParser & attachComments
    let plugin = BabelPluginSyntaxFlowParser.init(BabelPluginOptions{ parseLangTypes: .flow, attachComment: true });
    plugin.manipulateOptions(ParserOptions{}, "app.ts");
    const skippedTs = try plugin.parserOverride(alloc, "// @flow\nconst a = 1;");
    if (skippedTs != null) return error.ExpectedTsSkipped;

    plugin.manipulateOptions(ParserOptions{}, "plain.js");
    const skippedPlain = try plugin.parserOverride(alloc, "const a = 1;");
    if (skippedPlain != null) return error.ExpectedNonFlowSkipped;

    plugin.manipulateOptions(ParserOptions{}, "app.js");
    const maybeBabel = try plugin.parserOverride(alloc, "// @flow\n// leading\nconst a: number = 1; // trailing\n");
    if (maybeBabel == null) return error.ExpectedBabelParseResult;
    let babelOut = maybeBabel.?;
    defer babelOut.parseResult.deinit();
    if (babelOut.attachedComments.len < 2) return error.ExpectedAttachedComments;

    // 15. Builders sanity
    const bCond = try conjunction(binSrcRes.allocator(), &.{
        try booleanLiteral(binSrcRes.allocator(), true, null),
        try typeofExpression(binSrcRes.allocator(), try ident(binSrcRes.allocator(), "x", null), "object"),
    });
    if (bCond.kind != .LogicalExpression || !std.mem.eql(u8, bCond.operator, "&&")) return error.BadBuilderConjunction;
    const bDisj = try disjunction(binSrcRes.allocator(), &.{
        try numberLiteral(binSrcRes.allocator(), 1.0, null),
        try nullLiteral(binSrcRes.allocator(), null),
    });
    if (bDisj.kind != .LogicalExpression || !std.mem.eql(u8, bDisj.operator, "||")) return error.BadBuilderDisjunction;
    const bStr = try stringLiteral(binSrcRes.allocator(), "hello", null);
    if (bStr.literalKind != .string) return error.BadBuilderString;

    std.debug.print("testPkgFlowParser: ALL 15 TEST SUITES PASSED!\n", .{});
}
