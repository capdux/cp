// Type definitions for CP

import { Span, LineCol, lineColAt, ParseErrorKind, ParseError, Whitespace, Ws, Syntax, SyntaxBuilder, startsWithAt, isAsciiWhitespace, isIdentStart, isIdentContinue, isAsciiDigit, isAsciiHexDigit, skipWhitespace, isRustKeyword, stripCommonPath, trimLeadingWs, trimTrailingWs, trimWs } from "./span.cp";
import { IntKind, FloatKind, NumKind, NumLit, StrPrefix, StrLit, CharPrefix, CharLit, NumParseResult, StrParseResult, CharParseResult, parseNumLit, parseStrLit, parseCharLit } from "./literal.cp";
import { TargetId, TargetKind, NamedTarget, TargetNode, TargetArena, TargetParseResult, parseTarget, parseSingleTarget } from "./target.cp";
import { ExprId, ExprKind, BinOpKind, UnaryOpKind, RangeKind, ExprStructField, ExprNode, ExprArena, ExprParseResult, parseExpr } from "./expr.cp";
import { NodeId, NodeKind, CondBranch, WhenArm, MacroArg, Node, NodeArena } from "./node.cp";
import { Ast, AstParseResult, parseTemplate, parseTemplateWithSyntax } from "./parser.cp";
import { TemplateStats, formatExprSexp, formatTargetSexp, applyWhitespaceControl } from "./printer.cp";
import { ValidationSeverity, ValidationDiagnostic, ValidationReport, TemplateDependencies, validateAst, collectDependencies, collectVariables } from "./validator.cp";
