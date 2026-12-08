// Source: crates.io/askama_parser@0.16.1 (https://github.com/askama-rs/askama, MIT OR Apache-2.0) | Upstream LOC: 5661 -> CP LOC: 4652 (82.2%)
// Pure CP port of askama_parser — full Jinja-style template & Rust-expression AST parser.

pub import {
    Span,
    LineCol,
    lineColAt,
    ParseErrorKind,
    ParseError,
    Whitespace,
    Ws,
    Syntax,
    SyntaxBuilder,
    startsWithAt,
    isAsciiWhitespace,
    isIdentStart,
    isIdentContinue,
    isAsciiDigit,
    isAsciiHexDigit,
    skipWhitespace,
    isRustKeyword,
    stripCommonPath,
    trimLeadingWs,
    trimTrailingWs,
    trimWs,
} from "./span.cp";

pub import {
    IntKind,
    FloatKind,
    NumKind,
    NumLit,
    StrPrefix,
    StrLit,
    CharPrefix,
    CharLit,
    NumParseResult,
    StrParseResult,
    CharParseResult,
    parseNumLit,
    parseStrLit,
    parseCharLit,
} from "./literal.cp";

pub import {
    TargetId,
    TargetKind,
    NamedTarget,
    TargetNode,
    TargetArena,
    TargetParseResult,
    parseTarget,
    parseSingleTarget,
} from "./target.cp";

pub import {
    ExprId,
    ExprKind,
    BinOpKind,
    UnaryOpKind,
    RangeKind,
    ExprStructField,
    ExprNode,
    ExprArena,
    ExprParseResult,
    parseExpr,
} from "./expr.cp";

pub import {
    NodeId,
    NodeKind,
    CondBranch,
    WhenArm,
    MacroArg,
    Node,
    NodeArena,
} from "./node.cp";

pub import {
    Ast,
    AstParseResult,
    parseTemplate,
    parseTemplateWithSyntax,
} from "./parser.cp";

pub import {
    TemplateStats,
    formatExprSexp,
    formatTargetSexp,
    applyWhitespaceControl,
} from "./printer.cp";

pub import {
    ValidationSeverity,
    ValidationDiagnostic,
    ValidationReport,
    TemplateDependencies,
    validateAst,
    collectDependencies,
    collectVariables,
} from "./validator.cp";
