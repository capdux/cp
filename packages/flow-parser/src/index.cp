// Source: npm/flow-parser@0.346.0 (https://github.com/meta/flow, MIT) | Upstream LOC: 8023 -> CP LOC: 9199 (114.7%)
const std = @import("std");
import {
    AstNode,
    ParseResult,
    ParserOptions,
    normalizeParserOptions,
} from "./types.cp";
import { parseSource } from "./parser.cp";
import {
    runStripFlowTypes,
    runStripFlowTypesForBabel,
    runTransformEnumSyntax,
    runTransformRecordSyntax,
} from "./transforms.cp";
import {
    runTransformComponentSyntax,
    runTransformMatchSyntax,
} from "./transformsAdvanced.cp";

pub fn parse(alloc: std.mem.Allocator, code: []const u8, opts: ParserOptions?): !ParseResult {
    const options = normalizeParserOptions(opts);
    return parseSource(alloc, code, options);
}

pub struct Transforms {
    pub static fn transformEnumSyntax(alloc: std.mem.Allocator, program: *AstNode, options: ParserOptions): !*AstNode {
        return runTransformEnumSyntax(alloc, program, options);
    }

    pub static fn transformMatchSyntax(alloc: std.mem.Allocator, program: *AstNode, options: ParserOptions): !*AstNode {
        return runTransformMatchSyntax(alloc, program, options);
    }

    pub static fn transformComponentSyntax(alloc: std.mem.Allocator, program: *AstNode, options: ParserOptions): !*AstNode {
        return runTransformComponentSyntax(alloc, program, options);
    }

    pub static fn transformRecordSyntax(alloc: std.mem.Allocator, program: *AstNode, options: ParserOptions): !*AstNode {
        return runTransformRecordSyntax(alloc, program, options);
    }

    pub static fn stripFlowTypesForBabel(alloc: std.mem.Allocator, program: *AstNode, options: ParserOptions): !*AstNode {
        return runStripFlowTypesForBabel(alloc, program, options);
    }

    pub static fn stripFlowTypes(alloc: std.mem.Allocator, program: *AstNode, options: ParserOptions): !*AstNode {
        return runStripFlowTypes(alloc, program, options);
    }
}

export {
    FlowParserError,
    Position,
    SourceLocation,
    Range,
    CommentType,
    Comment,
    TokenType,
    Token,
    ParseError,
    SyntaxErrorInfo,
    FlowOption,
    SourceType,
    ReactRuntimeTarget,
    TransformOptions,
    ParserOptions,
    PARSER_OPTIONS_KEYS,
    isParserOptionKey,
    normalizeParserOptions,
    LiteralKind,
    NodeKind,
    FLAG_ASYNC,
    FLAG_GENERATOR,
    FLAG_COMPUTED,
    FLAG_SHORTHAND,
    FLAG_METHOD,
    FLAG_OPTIONAL,
    FLAG_PREFIX,
    FLAG_STATIC,
    FLAG_EXACT,
    FLAG_INEXACT,
    FLAG_DEFINITE,
    FLAG_DECLARE,
    FLAG_EXPRESSION,
    FLAG_TRAILING_COMMA,
    FLAG_SELF_CLOSING,
    FLAG_TAIL,
    FLAG_DELEGATE,
    FLAG_HAS_UNKNOWN_MEMBERS,
    FLAG_PROTO,
    FLAG_AWAIT,
    FLAG_PURE,
    ChildSlot,
    AstNode,
    ParseResult,
} from "./types.cp";

export {
    VisitorKeyEntry,
    VisitorKeyList,
    CustomVisitorKeys,
    EMPTY_KEYS,
    getVisitorKeysForKind,
    isNode,
    getVisitorKeys,
    getVisitorKeysByName,
    isFlowTypeNode,
    isFlowDeclarationNode,
    isJSXNode,
    isMatchPatternNode,
} from "./visitorKeys.cp";

export {
    isReservedWord,
    isContextualKeyword,
    createSyntaxError,
    GEN_PREFIX,
    GenID,
    decodeUTF8String,
    DocblockDirective,
    DocblockResult,
    parseDocblockString,
    getModuleDocblock,
    hasFlowPragmaInComments,
    createDefaultPosition,
    NodeBuildInfo,
    applyBuildInfo,
    ident,
    stringLiteral,
    numberLiteral,
    booleanLiteral,
    nullLiteral,
    logicalExpression,
    conjunction,
    disjunction,
    variableDeclaration,
    callExpression,
    memberExpression,
    throwStatement,
    blockStatement,
    returnStatement,
    ifStatement,
    iife,
    binaryExpression,
    unaryExpression,
    typeofExpression,
    assignmentExpression,
    objectExpression,
    arrayExpression,
    property,
    expressionStatement,
    anyTypeAnnotation,
    genericTypeAnnotation,
    typeAnnotationWrap,
} from "./utils.cp";

export {
    LexResult,
    Lexer,
    isDigit,
    isHexDigit,
    hexVal,
    isIdentStart,
    isIdentContinue,
    parseNumberValue,
} from "./lexer.cp";

export { ParserState } from "./parserCore.cp";
export {
    parseTypeAnnotation,
    parseType,
    parseGenericTypeAnnotation,
    parseQualifiedTypeIdentifier,
    parseObjectTypeAnnotation,
    parseTypeParameterDeclaration,
    parseSingleTypeParameter,
    parseTypeParameterInstantiation,
} from "./parserTypes.cp";
export {
    parseTypeAlias,
    parseOpaqueType,
    parseInterfaceDeclaration,
    parseEnumDeclaration,
    parseMatchPattern,
    parseMatchBindingPattern,
    parseMatchSubPattern,
} from "./parserFlow.cp";
export { parseSource, parseStatement, parseExpression, parseAssignmentExpression } from "./parser.cp";

export {
    arrayIsEqual,
    insertInArray,
    removeFromArray,
    replaceInArray,
    TraverseAction,
    TraverseErrorContext,
    SimpleTraverser,
    ParentSlotKind,
    ParentKeyInfo,
    getParentKey,
    replaceNodeOnParent,
    removeNodeOnParent,
    setParentPointersInDirectChildren,
    updateAllParentPointers,
    shallowCloneNode,
    deepCloneNode,
    TransformResultKind,
    TransformResult,
    SimpleTransform,
} from "./traverse.cp";

export {
    stripFlowTypes,
    stripFlowTypesForBabel,
    transformEnumSyntax,
    transformRecordSyntax,
    mutateESTreeASTForPrettier,
} from "./transforms.cp";

export {
    transformComponentSyntax,
    transformMatchSyntax,
} from "./transformsAdvanced.cp";

export {
    WIRE_MAGIC_ESTREE_PROGRAM,
    WIRE_MAGIC_EXTENDED,
    LOCATION_IDENTIFIER_NAME,
    BinaryAstBuffer,
    DeserializedProgram,
    FlowParserSerializer,
    FlowParserDeserializer,
} from "./deserializer.cp";

export {
    CommentPlacement,
    AttachedComment,
    LocatedNode,
    locatedNode,
    attachComments,
    ParseLangTypes,
    BabelPluginOptions,
    BabelOverrideResult,
    BabelPluginSyntaxFlowParser,
} from "./babelPlugin.cp";
