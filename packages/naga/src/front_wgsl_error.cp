// WGSL frontend error types, span labels, notes, and diagnostic formatting.
// Ported from `naga-31.0.1/src/front/wgsl/error.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import {
    Span,
    SpanContext,
    SourceLocation,
    replaceControlChars,
    getSourceLine,
} from "./span.cp";
import { Scalar } from "./ir_types.cp";
import { UnaryOperator } from "./ir_expr.cp";
import { ResolveError } from "./proc_typifier.cp";
import { Alignment } from "./proc_layouter.cp";
import { ConstantEvaluatorError } from "./proc_const_eval.cp";
import {
    EnableExtension,
    UnimplementedEnableExtension,
    LanguageExtension,
    UnimplementedLanguageExtension,
} from "./front_wgsl_ast.cp";

// ============================================================================
// ParseError (Public Diagnostic Type)
// ============================================================================

/// A labeled source span attached to a `ParseError`.
pub struct ParseErrorLabel {
    span: Span,
    message: string,

    static fn new(span: Span, message: string): ParseErrorLabel {
        return ParseErrorLabel{ span: span, message: message };
    }
}

/// A formatted WGSL parsing or lowering error with primary/secondary span labels and notes.
/// Mirrors `naga::front::wgsl::ParseError`.
pub struct ParseError {
    message: string,
    message_owned: bool = false,
    labels: ManagedVec<ParseErrorLabel> = ManagedVec<ParseErrorLabel>.init(std.heap.page_allocator),
    notes: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    static fn init(message: string): ParseError {
        return ParseError{
            message: message,
            message_owned: false,
            labels: ManagedVec<ParseErrorLabel>.init(std.heap.page_allocator),
            notes: ManagedVec<string>.init(std.heap.page_allocator),
        };
    }

    static fn initOwned(message: string): ParseError {
        return ParseError{
            message: message,
            message_owned: true,
            labels: ManagedVec<ParseErrorLabel>.init(std.heap.page_allocator),
            notes: ManagedVec<string>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.message_owned && _.message.len > 0) {
            unsafe { allocator.free(_.message); }
        }
        _.labels.deinit();
        _.notes.deinit();
    }

    fn addLabel(*_, allocator: std.mem.Allocator, span: Span, msg: string): void! {
        if (_.labels.capacity() == 0) {
            _.labels.alloc = allocator;
        }
        try _.labels.push(ParseErrorLabel.new(span, msg));
    }

    fn addNote(*_, allocator: std.mem.Allocator, note: string): void! {
        if (_.notes.capacity() == 0) {
            _.notes.alloc = allocator;
        }
        try _.notes.push(note);
    }

    fn getMessage(): string {
        return _.message;
    }

    fn getLabels(): []const ParseErrorLabel {
        return _.labels.items;
    }

    fn getNotes(): []const string {
        return _.notes.items;
    }

    /// Returns a `SourceLocation` for the first label in the error message, if any.
    fn location(source: string): SourceLocation? {
        if (_.labels.items.len == 0) {
            return null;
        }
        return _.labels.items[0].span.location(source);
    }

    /// Emits a human-readable diagnostic summary to an owned byte slice using `"wgsl"` as path.
    fn emitToString(allocator: std.mem.Allocator, source: string): ([]u8)! {
        return _.emitToStringWithPath(allocator, source, "wgsl");
    }

    /// Emits a human-readable diagnostic summary to an owned byte slice with a custom path.
    fn emitToStringWithPath(allocator: std.mem.Allocator, source: string, path: string): ([]u8)! {
        const clean_source = try replaceControlChars(allocator, source);
        defer { unsafe { allocator.free(clean_source); } }

        let out = OwnedBytes.init(allocator);

        try out.appendFmt("error: {s}\n", [_.message]);

        for (lbl of _.labels.items) {
            if (!lbl.span.isDefined()) {
                continue;
            }
            const loc = lbl.span.location(clean_source);
            const line_text = getSourceLine(clean_source, loc.line_number);
            try out.appendFmt("  --> {s}:{d}:{d}\n", [path, loc.line_number, loc.line_position]);
            try out.appendSlice("   |\n");
            try out.appendFmt("{d: >3} | {s}\n", [loc.line_number, line_text]);
            try out.appendSlice("   | ");
            let col: u32 = 1;
            while (col < loc.line_position) {
                try out.appendByte(' ');
                col += 1;
            }
            const caret_len: u32 = if (loc.length == 0) 1 else loc.length;
            let k: u32 = 0;
            while (k < caret_len && k < 80) {
                try out.appendByte('^');
                k += 1;
            }
            if (lbl.message.len > 0) {
                try out.appendFmt(" {s}", [lbl.message]);
            }
            try out.appendByte('\n');
        }

        for (note of _.notes.items) {
            try out.appendFmt("  = note: {s}\n", [note]);
        }

        return out.toOwnedSlice();
    }
}

// ============================================================================
// ExpectedToken, NumberError, InvalidAssignmentType & Supporting Error Structs
// ============================================================================

/// Describes what token or syntactic construct the parser expected.
/// Mirrors `naga::front::wgsl::error::ExpectedToken`.
pub enum ExpectedToken {
    Separator: u8,
    Paren: u8,
    Attribute,
    Number,
    Word: string,
    StringLiteral,
    Operation: u8,
    LogicalOperation: u8,
    ShiftOperation: u8,
    AssignmentOperation: u8,
    IncrementOperation,
    DecrementOperation,
    Arrow,
    TemplateArgsStart,
    TemplateArgsEnd,
    End,
    Identifier,
    AfterIdentListComma,
    AfterIdentListArg,
    LhsExpression,
    PrimaryExpression,
    Assignment,
    SwitchItem,
    WorkgroupSizeSeparator,
    GlobalItem,
    Variable,
    Function,
    DiagnosticAttribute,
    Statement,
    ForInit,
    ForUpdate,

    fn description(): string {
        return switch (_) {
            .Separator(c) => switch (c) {
                ',' => "`,`",
                ';' => "`;`",
                ':' => "`:`",
                '.' => "`.`",
                else => "separator",
            },
            .Paren(c) => switch (c) {
                '(' => "`(`",
                ')' => "`)`",
                '{' => "`{`",
                '}' => "`}`",
                '[' => "`[`",
                ']' => "`]`",
                '<' => "`<`",
                '>' => "`>`",
                else => "delimiter",
            },
            .Attribute => "@",
            .Number => "number",
            .Word(s) => s,
            .StringLiteral => "string literal",
            .Operation => "operator",
            .LogicalOperation => "logical operator",
            .ShiftOperation => "bitshift operator",
            .AssignmentOperation => "assignment operator",
            .IncrementOperation => "increment operation",
            .DecrementOperation => "decrement operation",
            .Arrow => "->",
            .TemplateArgsStart => "template args start (`<`)",
            .TemplateArgsEnd => "template args end (`>`)",
            .End => "end of file",
            .Identifier => "identifier",
            .LhsExpression => "LHS expression",
            .PrimaryExpression => "expression",
            .Assignment => "assignment or increment/decrement",
            .SwitchItem => "switch item (`case`, `default`, or `}`)",
            .WorkgroupSizeSeparator => "workgroup size separator (`,`) or `)`",
            .GlobalItem => "global item (`struct`, `const`, `override`, `var`, `alias`, `fn`, `diagnostic`, `enable`, `requires`, `;`) or EOF",
            .Variable => "variable access",
            .Function => "function name",
            .AfterIdentListArg => "next argument, trailing comma, or end of list",
            .AfterIdentListComma => "next argument or end of list",
            .DiagnosticAttribute => "the `diagnostic` attribute identifier",
            .Statement => "statement",
            .ForInit => "for loop initializer statement",
            .ForUpdate => "for loop update statement",
        };
    }

    fn formatInto(allocator: std.mem.Allocator): ([]u8)! {
        return switch (_) {
            .Separator(c) | .Paren(c) => try std.fmt.allocPrint(allocator, "`{c}`", [c]),
            .Operation(c) => try std.fmt.allocPrint(allocator, "operation (`{c}`)", [c]),
            .LogicalOperation(c) => try std.fmt.allocPrint(allocator, "logical operation (`{c}`)", [c]),
            .ShiftOperation(c) => try std.fmt.allocPrint(allocator, "bitshift (`{c}{c}`)", [c, c]),
            .AssignmentOperation(c) => if (c == '<' || c == '>')
                try std.fmt.allocPrint(allocator, "bitshift (`{c}{c}=`)", [c, c])
            else
                try std.fmt.allocPrint(allocator, "operation (`{c}=`)", [c]),
            else => try unsafe { allocator.dupe(u8, _.description()) },
        };
    }
}

/// Numeric literal parsing error.
/// Mirrors `naga::front::wgsl::error::NumberError`.
pub enum NumberError: u8 {
    Invalid = 0,
    NotRepresentable = 1,

    fn message(): string {
        return switch (_) {
            .Invalid => "invalid numeric literal format",
            .NotRepresentable => "numeric literal not representable by target type",
        };
    }
}

/// Reason why the left-hand side of an assignment is invalid.
/// Mirrors `naga::front::wgsl::error::InvalidAssignmentType`.
pub enum InvalidAssignmentType {
    Other,
    Swizzle,
    ImmutableBinding: Span,
}

/// Position where a `@diagnostic(...)` attribute is not supported by WGSL.
pub enum DiagnosticAttributeNotSupportedPosition: u8 {
    SemicolonInModulePosition = 0,
    SemicolonInStatementPosition = 1,
    Other = 2,

    fn description(): string {
        return switch (_) {
            .SemicolonInModulePosition => "an empty statement at module scope",
            .SemicolonInStatementPosition => "an empty statement",
            .Other => "this construct",
        };
    }
}

/// Detailed type mismatch error payload.
pub struct TypeMismatchError {
    span: Span,
    expected: string,
    got: string,
}

/// Detailed automatic conversion failure payload.
pub struct AutoConversionError {
    dest_span: Span,
    dest_type: string,
    source_span: Span,
    source_type: string,
}

/// Detailed automatic leaf scalar conversion failure payload.
pub struct AutoConversionLeafScalarError {
    dest_span: Span,
    dest_scalar: string,
    source_span: Span,
    source_type: string,
}

/// Detailed concretization failure payload.
pub struct ConcretizationFailedError {
    expr_span: Span,
    expr_type: string,
    scalar: string,
    inner_message: string,
}

/// Duplicate diagnostic triggering rule conflict.
pub struct ConflictingDiagnosticRuleError {
    first_span: Span,
    second_span: Span,
    rule_name: string,
}

/// An edge in a cyclic global declaration dependency chain.
pub struct CycleEdge {
    decl: Span,
    reference: Span,
}

/// Expected argument count range `[min, max)` (inclusive min, inclusive max).
pub struct ArgCountRange {
    min: u32,
    max: u32,

    static fn exact(n: u32): ArgCountRange {
        return ArgCountRange{ min: n, max: n };
    }

    static fn range(min: u32, max: u32): ArgCountRange {
        return ArgCountRange{ min: min, max: max };
    }
}

// ============================================================================
// Internal WGSL Frontend Error Union
// ============================================================================

/// Complete internal error union for the WGSL lexer, parser, dependency indexer, and IR lowerer.
/// Mirrors `naga::front::wgsl::error::Error`.
pub enum Error {
    Unexpected: {
        span: Span,
        expected: ExpectedToken,
    },
    UnexpectedComponents: Span,
    UnexpectedOperationInConstContext: Span,
    BadNumber: {
        span: Span,
        err: NumberError,
    },
    BadMatrixScalarKind: {
        span: Span,
        scalar: Scalar,
    },
    BadAccessor: Span,
    BadTexture: Span,
    BadTypeCast: {
        span: Span,
        from_type: string,
        to_type: string,
    },
    NotStorageTexture: Span,
    BadTextureSampleType: {
        span: Span,
        scalar: Scalar,
    },
    BadIncrDecrReferenceType: Span,
    InvalidResolve: ResolveError,
    InvalidBreakIf: Span,
    InvalidGatherComponent: Span,
    InvalidConstructorComponentType: {
        span: Span,
        component: i32,
    },
    ArrayConstructorTooManyElements: Span,
    InvalidIdentifierUnderscore: Span,
    ReservedIdentifierPrefix: Span,
    UnknownAddressSpace: Span,
    InvalidLocalVariableAddressSpace: Span,
    UnknownRayFlag: Span,
    RepeatedAttribute: Span,
    UnknownAttribute: Span,
    UnknownBuiltin: Span,
    UnknownAccess: Span,
    UnknownIdent: {
        span: Span,
        name: string,
    },
    UnknownScalarType: Span,
    UnknownStorageFormat: Span,
    UnknownConservativeDepth: Span,
    UnknownEnableExtension: {
        span: Span,
        name: string,
    },
    UnknownLanguageExtension: {
        span: Span,
        name: string,
    },
    UnknownDiagnosticRuleName: Span,
    SizeAttributeTooLow: {
        span: Span,
        min_size: u32,
    },
    SizeAttributeRequiresFixedFootprint: Span,
    AlignAttributeTooLow: {
        span: Span,
        min_align: Alignment,
    },
    NonPowerOfTwoAlignAttribute: Span,
    InconsistentBinding: Span,
    TypeNotConstructible: Span,
    TypeNotInferable: Span,
    InitializationTypeMismatch: {
        name: Span,
        expected: string,
        got: string,
    },
    DeclMissingTypeAndInit: Span,
    MissingAttribute: {
        name: string,
        span: Span,
    },
    InvalidUnaryOperandType: {
        span: Span,
        op: UnaryOperator,
        operand_type: string,
    },
    InvalidAddrOfOperand: Span,
    InvalidAtomicPointer: Span,
    InvalidAtomicOperandType: Span,
    InvalidAtomicAccess: Span,
    InvalidRayQueryPointer: Span,
    InvalidHitObjectPointer: Span,
    NotPointer: Span,
    NotReference: {
        what: string,
        span: Span,
    },
    InvalidAssignment: {
        span: Span,
        ty: InvalidAssignmentType,
    },
    ReservedKeyword: Span,
    Redefinition: {
        previous: Span,
        current: Span,
    },
    RecursiveDeclaration: {
        ident: Span,
        usage: Span,
    },
    CyclicDeclaration: {
        ident: Span,
        path: []const CycleEdge,
    },
    InvalidSwitchSelector: Span,
    InvalidSwitchCase: Span,
    SwitchCaseTypeMismatch: Span,
    CalledEntryPoint: Span,
    CalledLocalDecl: Span,
    WrongArgumentCount: {
        span: Span,
        expected: ArgCountRange,
        found: u32,
    },
    TooManyArguments: {
        function: string,
        call_span: Span,
        arg_span: Span,
        max_arguments: u32,
    },
    WrongArgumentType: {
        function: string,
        call_span: Span,
        arg_span: Span,
        arg_index: u32,
        arg_ty: string,
    },
    InconsistentArgumentType: {
        function: string,
        call_span: Span,
        arg_span: Span,
        arg_index: u32,
        arg_ty: string,
        inconsistent_span: Span,
        inconsistent_index: u32,
        inconsistent_ty: string,
    },
    FunctionReturnsVoid: Span,
    FunctionMustUseUnused: Span,
    FunctionMustUseReturnsVoid: {
        attr_span: Span,
        fn_span: Span,
    },
    FunctionMustUseOnNonFunction: Span,
    InvalidWorkGroupUniformLoad: Span,
    InvalidStringLiteral: {
        span: Span,
        description: string,
    },
    ExpectedStringLiteral: {
        span: Span,
        description: string,
    },
    Internal: string,
    ExpectedConstExprConcreteIntegerScalar: Span,
    ExpectedNonNegative: Span,
    ExpectedPositiveArrayLength: Span,
    MissingWorkgroupSize: Span,
    ConstantEvaluator: {
        err: ConstantEvaluatorError,
        span: Span,
    },
    TypeMismatch: TypeMismatchError,
    AutoConversion: AutoConversionError,
    AutoConversionLeafScalar: AutoConversionLeafScalarError,
    ConcretizationFailed: ConcretizationFailedError,
    ExceededLimitForNestedBraces: {
        span: Span,
        limit: u8,
    },
    PipelineConstantIDValue: Span,
    NotBool: Span,
    ConstAssertFailed: Span,
    DirectiveAfterFirstGlobalDecl: Span,
    EnableExtensionNotYetImplemented: {
        kind: UnimplementedEnableExtension,
        span: Span,
    },
    EnableExtensionNotEnabled: {
        kind: EnableExtension,
        span: Span,
    },
    EnableExtensionNotSupported: {
        kind: EnableExtension,
        span: Span,
    },
    LanguageExtensionNotYetImplemented: {
        kind: UnimplementedLanguageExtension,
        span: Span,
    },
    DiagnosticInvalidSeverity: Span,
    DiagnosticDuplicateTriggeringRule: ConflictingDiagnosticRuleError,
    DiagnosticAttributeNotSupported: {
        on_what: DiagnosticAttributeNotSupportedPosition,
        span: Span,
    },
    SelectUnexpectedArgumentType: {
        arg_span: Span,
        arg_type: string,
    },
    SelectRejectAndAcceptHaveNoCommonType: {
        reject_span: Span,
        reject_type: string,
        accept_span: Span,
        accept_type: string,
    },
    ExpectedGlobalVariable: Span,
    StructMemberTooLarge: Span,
    UnterminatedBlockComment: Span,
    UnexpectedTemplateList: Span,
    MissingTemplateList: Span,
    WrongTemplateArgumentCount: {
        span: Span,
        expected: ArgCountRange,
        found: u32,
    },
    Other: {
        span: Span,
        message: string,
    },

    /// Converts this internal `Error` into a user-facing `ParseError` with labels and notes.
    /// Mirrors `naga::front::wgsl::error::Error::as_parse_error`.
    fn asParseError(allocator: std.mem.Allocator, source: string): anyerror!ParseError {
        return formatError(_, allocator, source);
    }
}

/// Formats an internal WGSL `Error` into a user-facing `ParseError`.
pub fn formatError(input_err: Error, allocator: std.mem.Allocator, source: string): anyerror!ParseError {
    let res: ParseError = ParseError.init("");
    switch (input_err) {
            .Unexpected { span, expected } => {
                const exp_str = try expected.formatInto(allocator);
                defer { unsafe { allocator.free(exp_str); } }
                const found_slice = span.slice(source);
                const msg = if (found_slice.len == 0)
                    try std.fmt.allocPrint(allocator, "expected {s}, found end of file", [exp_str])
                else
                    try std.fmt.allocPrint(allocator, "expected {s}, found `{s}`", [exp_str, found_slice]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "expected here");
                res = pe;
            },
            .UnexpectedComponents(span) => {
                let pe = ParseError.init("unexpected components");
                try pe.addLabel(allocator, span, "unexpected components");
                res = pe;
            },
            .UnexpectedOperationInConstContext(span) => {
                let pe = ParseError.init("this operation is not supported in a const context");
                try pe.addLabel(allocator, span, "operation not supported here");
                res = pe;
            },
            .BadNumber { span, err } => {
                const msg = try std.fmt.allocPrint(allocator, "{s}: `{s}`", [err.message(), span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, err.message());
                res = pe;
            },
            .BadMatrixScalarKind { span, scalar } => {
                * = scalar;
                let pe = ParseError.init("matrix scalar type must be floating-point");
                try pe.addLabel(allocator, span, "invalid matrix scalar type");
                res = pe;
            },
            .BadAccessor(span) => {
                const msg = try std.fmt.allocPrint(allocator, "invalid field accessor `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "invalid accessor");
                res = pe;
            },
            .BadTexture(span) => {
                let pe = ParseError.init("expected a texture argument");
                try pe.addLabel(allocator, span, "bad texture");
                res = pe;
            },
            .BadTypeCast { span, from_type, to_type } => {
                const msg = try std.fmt.allocPrint(allocator, "cannot cast a {s} to a {s}", [from_type, to_type]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "cannot cast");
                res = pe;
            },
            .NotStorageTexture(span) => {
                let pe = ParseError.init("texture is not a storage texture");
                try pe.addLabel(allocator, span, "not a storage texture");
                res = pe;
            },
            .BadTextureSampleType { span, scalar } => {
                * = scalar;
                let pe = ParseError.init("texture sample type must be `f32`, `i32`, or `u32`");
                try pe.addLabel(allocator, span, "invalid sample type");
                res = pe;
            },
            .BadIncrDecrReferenceType(span) => {
                let pe = ParseError.init("increment/decrement target must be an `i32` or `u32` reference");
                try pe.addLabel(allocator, span, "invalid increment/decrement target");
                res = pe;
            },
            .InvalidResolve(err) => {
                const msg = try std.fmt.allocPrint(allocator, "type resolution error: {s}", [@tagName(err)]);
                res = ParseError.initOwned(msg);
            },
            .InvalidBreakIf(span) => {
                let pe = ParseError.init("A break if is only allowed in a continuing block");
                try pe.addLabel(allocator, span, "not in a continuing block");
                res = pe;
            },
            .InvalidGatherComponent(span) => {
                let pe = ParseError.init("textureGather component must be a constant integer in 0..=3");
                try pe.addLabel(allocator, span, "invalid component");
                res = pe;
            },
            .InvalidConstructorComponentType { span, component } => {
                const msg = try std.fmt.allocPrint(allocator, "invalid type for constructor component at index {d}", [component]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "invalid component type");
                res = pe;
            },
            .ArrayConstructorTooManyElements(span) => {
                let pe = ParseError.init("array constructor has too many elements");
                try pe.addLabel(allocator, span, "too many elements");
                res = pe;
            },
            .InvalidIdentifierUnderscore(span) => {
                let pe = ParseError.init("Identifier can't be `_`");
                try pe.addLabel(allocator, span, "invalid identifier");
                try pe.addNote(allocator, "Use phony assignment instead (`_ = expr;`)");
                res = pe;
            },
            .ReservedIdentifierPrefix(span) => {
                const msg = try std.fmt.allocPrint(allocator, "Identifier starts with a reserved prefix: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "invalid identifier");
                res = pe;
            },
            .UnknownAddressSpace(span) => {
                const msg = try std.fmt.allocPrint(allocator, "unknown address space: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown address space");
                res = pe;
            },
            .InvalidLocalVariableAddressSpace(span) => {
                let pe = ParseError.init("local variables can only use the `function` address space");
                try pe.addLabel(allocator, span, "invalid address space for local variable");
                res = pe;
            },
            .UnknownRayFlag(span) => {
                const msg = try std.fmt.allocPrint(allocator, "unknown ray flag: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown ray flag");
                res = pe;
            },
            .RepeatedAttribute(span) => {
                const msg = try std.fmt.allocPrint(allocator, "repeated attribute: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "repeated attribute");
                res = pe;
            },
            .UnknownAttribute(span) => {
                const msg = try std.fmt.allocPrint(allocator, "unknown attribute: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown attribute");
                res = pe;
            },
            .UnknownBuiltin(span) => {
                const msg = try std.fmt.allocPrint(allocator, "unknown builtin: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown builtin");
                res = pe;
            },
            .UnknownAccess(span) => {
                const msg = try std.fmt.allocPrint(allocator, "unknown access: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown access");
                res = pe;
            },
            .UnknownIdent { span, name } => {
                const msg = try std.fmt.allocPrint(allocator, "no definition in scope for identifier: `{s}`", [name]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown identifier");
                res = pe;
            },
            .UnknownScalarType(span) => {
                const msg = try std.fmt.allocPrint(allocator, "unknown scalar type: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown scalar type");
                try pe.addNote(allocator, "Valid scalar types are f32, f64, i32, u32, bool");
                res = pe;
            },
            .UnknownStorageFormat(span) => {
                const msg = try std.fmt.allocPrint(allocator, "unknown storage format: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown storage format");
                res = pe;
            },
            .UnknownConservativeDepth(span) => {
                const msg = try std.fmt.allocPrint(allocator, "unknown conservative depth: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown conservative depth");
                res = pe;
            },
            .UnknownEnableExtension { span, name } => {
                const msg = try std.fmt.allocPrint(allocator, "unknown enable-extension: `{s}`", [name]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown enable-extension");
                res = pe;
            },
            .UnknownLanguageExtension { span, name } => {
                const msg = try std.fmt.allocPrint(allocator, "unknown language extension: `{s}`", [name]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown language extension");
                res = pe;
            },
            .UnknownDiagnosticRuleName(span) => {
                const msg = try std.fmt.allocPrint(allocator, "unknown diagnostic rule name: `{s}`", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unknown diagnostic rule");
                res = pe;
            },
            .SizeAttributeTooLow { span, min_size } => {
                const msg = try std.fmt.allocPrint(allocator, "struct member size must be at least {d}", [min_size]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "must be at least the member's byte size");
                res = pe;
            },
            .SizeAttributeRequiresFixedFootprint(span) => {
                let pe = ParseError.init("`@size` attribute can only be applied to types with a fixed footprint");
                try pe.addLabel(allocator, span, "requires fixed footprint");
                res = pe;
            },
            .AlignAttributeTooLow { span, min_align } => {
                const msg = try std.fmt.allocPrint(allocator, "struct member alignment must be at least {d}", [min_align.toBytes()]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "must be at least the member's required alignment");
                res = pe;
            },
            .NonPowerOfTwoAlignAttribute(span) => {
                let pe = ParseError.init("struct member alignment must be a power of 2");
                try pe.addLabel(allocator, span, "must be a power of 2");
                res = pe;
            },
            .InconsistentBinding(span) => {
                let pe = ParseError.init("input/output binding is not consistent");
                try pe.addLabel(allocator, span, "input/output binding is not consistent");
                res = pe;
            },
            .TypeNotConstructible(span) => {
                const msg = try std.fmt.allocPrint(allocator, "type `{s}` is not constructible", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "type is not constructible");
                res = pe;
            },
            .TypeNotInferable(span) => {
                let pe = ParseError.init("type can't be inferred");
                try pe.addLabel(allocator, span, "type can't be inferred");
                res = pe;
            },
            .InitializationTypeMismatch { name, expected, got } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "the type of `{s}` is expected to be `{s}`, but got `{s}`",
                    [name.slice(source), expected, got],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, name, "definition of variable");
                res = pe;
            },
            .DeclMissingTypeAndInit(span) => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "declaration of `{s}` needs a type or an initializer",
                    [span.slice(source)],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "needs a type or an initializer");
                res = pe;
            },
            .MissingAttribute { name, span } => {
                const msg = try std.fmt.allocPrint(allocator, "variable `{s}` needs a `{s}` attribute", [span.slice(source), name]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "missing attribute");
                res = pe;
            },
            .InvalidUnaryOperandType { span, op, operand_type } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "cannot apply unary operator `{s}` to operand of type `{s}`",
                    [@tagName(op), operand_type],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "invalid operand type");
                res = pe;
            },
            .InvalidAddrOfOperand(span) => {
                let pe = ParseError.init("cannot take the address of this expression");
                try pe.addLabel(allocator, span, "cannot take address");
                res = pe;
            },
            .InvalidAtomicPointer(span) => {
                let pe = ParseError.init("atomic operation requires a pointer to an atomic value");
                try pe.addLabel(allocator, span, "expected pointer to atomic");
                res = pe;
            },
            .InvalidAtomicOperandType(span) => {
                let pe = ParseError.init("atomic operation operand type does not match atomic scalar");
                try pe.addLabel(allocator, span, "invalid atomic operand");
                res = pe;
            },
            .InvalidAtomicAccess(span) => {
                let pe = ParseError.init("atomic operation requires read_write or workgroup access");
                try pe.addLabel(allocator, span, "invalid atomic access");
                res = pe;
            },
            .InvalidRayQueryPointer(span) => {
                let pe = ParseError.init("ray query operation requires a pointer to `ray_query`");
                try pe.addLabel(allocator, span, "expected pointer to ray_query");
                res = pe;
            },
            .InvalidHitObjectPointer(span) => {
                let pe = ParseError.init("hit object operation requires a pointer to `hit_object`");
                try pe.addLabel(allocator, span, "expected pointer to hit_object");
                res = pe;
            },
            .NotPointer(span) => {
                let pe = ParseError.init("the operand of the `*` operator must be a pointer");
                try pe.addLabel(allocator, span, "expression is not a pointer");
                res = pe;
            },
            .NotReference { what, span } => {
                const msg = try std.fmt.allocPrint(allocator, "{s} must be a reference", [what]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "expression is not a reference");
                res = pe;
            },
            .InvalidAssignment { span, ty } => {
                let pe = ParseError.init("invalid left-hand side of assignment");
                switch (ty) {
                    .Swizzle => {
                        try pe.addLabel(allocator, span, "cannot assign to a swizzle");
                        try pe.addNote(allocator, "WGSL does not support assigning to vector swizzles");
                    },
                    .ImmutableBinding(def_span) => {
                        try pe.addLabel(allocator, span, "cannot assign to immutable binding");
                        try pe.addLabel(allocator, def_span, "declared as immutable here");
                    },
                    .Other => {
                        try pe.addLabel(allocator, span, "cannot assign to this expression");
                    },
                }
                res = pe;
            },
            .ReservedKeyword(span) => {
                const msg = try std.fmt.allocPrint(allocator, "name `{s}` is a reserved keyword", [span.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "reserved keyword");
                res = pe;
            },
            .Redefinition { previous, current } => {
                const msg = try std.fmt.allocPrint(allocator, "redefinition of `{s}`", [current.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, current, "redefined here");
                try pe.addLabel(allocator, previous, "previous definition here");
                res = pe;
            },
            .RecursiveDeclaration { ident, usage } => {
                const msg = try std.fmt.allocPrint(allocator, "declaration of `{s}` is recursive", [ident.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, ident, "recursive declaration");
                try pe.addLabel(allocator, usage, "uses itself here");
                res = pe;
            },
            .CyclicDeclaration { ident, path } => {
                const msg = try std.fmt.allocPrint(allocator, "declaration of `{s}` is cyclic", [ident.slice(source)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, ident, "cyclic declaration");
                for (edge of path) {
                    try pe.addLabel(allocator, edge.reference, "references next declaration in cycle");
                }
                res = pe;
            },
            .InvalidSwitchSelector(span) => {
                let pe = ParseError.init("invalid switch selector");
                try pe.addLabel(allocator, span, "must be a concrete integer scalar (`i32` or `u32`)");
                res = pe;
            },
            .InvalidSwitchCase(span) => {
                let pe = ParseError.init("invalid switch case");
                try pe.addLabel(allocator, span, "must be a const integer matching selector type");
                res = pe;
            },
            .SwitchCaseTypeMismatch(span) => {
                let pe = ParseError.init("switch case selector type does not match switch expression type");
                try pe.addLabel(allocator, span, "mismatched case selector type");
                res = pe;
            },
            .CalledEntryPoint(span) => {
                let pe = ParseError.init("entry point cannot be called");
                try pe.addLabel(allocator, span, "entry point cannot be called");
                res = pe;
            },
            .CalledLocalDecl(span) => {
                let pe = ParseError.init("cannot call a local variable or parameter");
                try pe.addLabel(allocator, span, "not a function");
                res = pe;
            },
            .WrongArgumentCount { span, expected, found } => {
                const msg = if (expected.min == expected.max)
                    try std.fmt.allocPrint(allocator, "wrong number of arguments: expected {d}, found {d}", [expected.min, found])
                else
                    try std.fmt.allocPrint(allocator, "wrong number of arguments: expected {d}..={d}, found {d}", [expected.min, expected.max, found]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "wrong number of arguments");
                res = pe;
            },
            .TooManyArguments { function, call_span, arg_span, max_arguments } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "too many arguments to `{s}`: expected at most {d}",
                    [function, max_arguments],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, call_span, "in this call");
                try pe.addLabel(allocator, arg_span, "unexpected argument");
                res = pe;
            },
            .WrongArgumentType { function, call_span, arg_span, arg_index, arg_ty } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "wrong type for argument #{d} of `{s}`: got `{s}`",
                    [arg_index + 1, function, arg_ty],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, arg_span, "wrong argument type");
                try pe.addLabel(allocator, call_span, "in call to this function");
                res = pe;
            },
            .InconsistentArgumentType { function, call_span, arg_span, arg_index, arg_ty, inconsistent_span, inconsistent_index, inconsistent_ty } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "argument #{d} (`{s}`) of `{s}` is inconsistent with argument #{d} (`{s}`)",
                    [arg_index + 1, arg_ty, function, inconsistent_index + 1, inconsistent_ty],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, arg_span, "inconsistent argument");
                try pe.addLabel(allocator, inconsistent_span, "previous argument");
                try pe.addLabel(allocator, call_span, "in this call");
                res = pe;
            },
            .FunctionReturnsVoid(span) => {
                let pe = ParseError.init("function does not return any value");
                try pe.addLabel(allocator, span, "returns void");
                res = pe;
            },
            .FunctionMustUseUnused(span) => {
                let pe = ParseError.init("unused return value from function annotated with `@must_use`");
                try pe.addLabel(allocator, span, "return value must be used");
                res = pe;
            },
            .FunctionMustUseReturnsVoid { attr_span, fn_span } => {
                let pe = ParseError.init("`@must_use` cannot be applied to a function that returns void");
                try pe.addLabel(allocator, attr_span, "`@must_use` attribute here");
                try pe.addLabel(allocator, fn_span, "function returns void");
                res = pe;
            },
            .FunctionMustUseOnNonFunction(span) => {
                let pe = ParseError.init("`@must_use` can only be applied to functions");
                try pe.addLabel(allocator, span, "invalid `@must_use`");
                res = pe;
            },
            .InvalidWorkGroupUniformLoad(span) => {
                let pe = ParseError.init("`workgroupUniformLoad` requires a pointer in the `workgroup` address space");
                try pe.addLabel(allocator, span, "expected workgroup pointer");
                res = pe;
            },
            .InvalidStringLiteral { span, description } => {
                const msg = try std.fmt.allocPrint(allocator, "invalid string literal: {s}", [description]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, description);
                res = pe;
            },
            .ExpectedStringLiteral { span, description } => {
                const msg = try std.fmt.allocPrint(allocator, "expected string literal: {s}", [description]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, description);
                res = pe;
            },
            .Internal(msg) => {
                return ParseError.init(msg);
            },
            .ExpectedConstExprConcreteIntegerScalar(span) => {
                let pe = ParseError.init("expected a const-expression of concrete integer scalar type");
                try pe.addLabel(allocator, span, "expected const integer");
                res = pe;
            },
            .ExpectedNonNegative(span) => {
                let pe = ParseError.init("expected a non-negative integer value");
                try pe.addLabel(allocator, span, "must be non-negative");
                res = pe;
            },
            .ExpectedPositiveArrayLength(span) => {
                let pe = ParseError.init("array length must be greater than zero");
                try pe.addLabel(allocator, span, "must be > 0");
                res = pe;
            },
            .MissingWorkgroupSize(span) => {
                let pe = ParseError.init("compute shader entry point requires `@workgroup_size` attribute");
                try pe.addLabel(allocator, span, "missing `@workgroup_size`");
                res = pe;
            },
            .ConstantEvaluator { err, span } => {
                const msg = try std.fmt.allocPrint(allocator, "constant evaluation error: {s}", [@tagName(err)]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "while evaluating constant expression");
                res = pe;
            },
            .TypeMismatch(tm) => {
                const msg = try std.fmt.allocPrint(allocator, "expected `{s}`, found `{s}`", [tm.expected, tm.got]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, tm.span, "type mismatch");
                res = pe;
            },
            .AutoConversion(ac) => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "automatic conversion from `{s}` to `{s}` failed",
                    [ac.source_type, ac.dest_type],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, ac.source_span, "cannot convert this expression");
                try pe.addLabel(allocator, ac.dest_span, "expected type here");
                res = pe;
            },
            .AutoConversionLeafScalar(ac) => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "automatic conversion of `{s}` to leaf scalar `{s}` failed",
                    [ac.source_type, ac.dest_scalar],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, ac.source_span, "cannot convert this expression");
                try pe.addLabel(allocator, ac.dest_span, "expected scalar here");
                res = pe;
            },
            .ConcretizationFailed(cf) => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "cannot concretize `{s}` to `{s}`: {s}",
                    [cf.expr_type, cf.scalar, cf.inner_message],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, cf.expr_span, "concretization failed");
                res = pe;
            },
            .ExceededLimitForNestedBraces { span, limit } => {
                const msg = try std.fmt.allocPrint(allocator, "exceeded maximum nesting depth of {d} braces", [limit]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "too many nested braces");
                res = pe;
            },
            .PipelineConstantIDValue(span) => {
                let pe = ParseError.init("pipeline-overridable constant `@id` must be between 0 and 65535");
                try pe.addLabel(allocator, span, "out of range `@id`");
                res = pe;
            },
            .NotBool(span) => {
                let pe = ParseError.init("expected expression of type `bool`");
                try pe.addLabel(allocator, span, "must be a `bool`");
                res = pe;
            },
            .ConstAssertFailed(span) => {
                let pe = ParseError.init("`const_assert` condition evaluated to `false`");
                try pe.addLabel(allocator, span, "assertion failed");
                res = pe;
            },
            .DirectiveAfterFirstGlobalDecl(span) => {
                let pe = ParseError.init("expected global declaration, but found a global directive");
                try pe.addLabel(allocator, span, "written after first global declaration");
                try pe.addNote(allocator, "global directives are only allowed before global declarations; maybe hoist this closer to the top of the shader module?");
                res = pe;
            },
            .EnableExtensionNotYetImplemented { kind, span } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "the `{s}` enable-extension is not yet implemented",
                    [kind.toIdent()],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "not yet implemented");
                res = pe;
            },
            .EnableExtensionNotEnabled { kind, span } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "the `{s}` enable-extension is not enabled",
                    [kind.toIdent()],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "requires enable-extension");
                res = pe;
            },
            .EnableExtensionNotSupported { kind, span } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "the `{s}` enable-extension is not supported",
                    [kind.toIdent()],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "unsupported enable-extension");
                res = pe;
            },
            .LanguageExtensionNotYetImplemented { kind, span } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "the `{s}` language extension is not yet implemented",
                    [kind.toIdent()],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "not yet implemented");
                res = pe;
            },
            .DiagnosticInvalidSeverity(span) => {
                let pe = ParseError.init("invalid diagnostic severity control");
                try pe.addLabel(allocator, span, "expected `error`, `warning`, `info`, or `off`");
                res = pe;
            },
            .DiagnosticDuplicateTriggeringRule(conflict) => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "conflicting diagnostic filter for rule `{s}`",
                    [conflict.rule_name],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, conflict.second_span, "second rule here");
                try pe.addLabel(allocator, conflict.first_span, "first rule here");
                res = pe;
            },
            .DiagnosticAttributeNotSupported { on_what, span } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "`@diagnostic` attribute is not supported on {s}",
                    [on_what.description()],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "not supported here");
                res = pe;
            },
            .SelectUnexpectedArgumentType { arg_span, arg_type } => {
                const msg = try std.fmt.allocPrint(allocator, "unexpected argument type `{s}` to `select`", [arg_type]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, arg_span, "unexpected type");
                res = pe;
            },
            .SelectRejectAndAcceptHaveNoCommonType { reject_span, reject_type, accept_span, accept_type } => {
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "`select` reject (`{s}`) and accept (`{s}`) values have no common type",
                    [reject_type, accept_type],
                );
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, reject_span, "reject type");
                try pe.addLabel(allocator, accept_span, "accept type");
                res = pe;
            },
            .ExpectedGlobalVariable(span) => {
                let pe = ParseError.init("expected a global variable");
                try pe.addLabel(allocator, span, "not a global variable");
                res = pe;
            },
            .StructMemberTooLarge(span) => {
                let pe = ParseError.init("struct member size exceeds maximum allowed size");
                try pe.addLabel(allocator, span, "struct member too large");
                res = pe;
            },
            .UnterminatedBlockComment(span) => {
                let pe = ParseError.init("unterminated block comment");
                try pe.addLabel(allocator, span, "block comment starts here");
                res = pe;
            },
            .UnexpectedTemplateList(span) => {
                let pe = ParseError.init("unexpected template arguments");
                try pe.addLabel(allocator, span, "template arguments not allowed here");
                res = pe;
            },
            .MissingTemplateList(span) => {
                let pe = ParseError.init("missing required template arguments");
                try pe.addLabel(allocator, span, "expected `<...>` template arguments");
                res = pe;
            },
            .WrongTemplateArgumentCount { span, expected, found } => {
                const msg = if (expected.min == expected.max)
                    try std.fmt.allocPrint(allocator, "wrong number of template arguments: expected {d}, found {d}", [expected.min, found])
                else
                    try std.fmt.allocPrint(allocator, "wrong number of template arguments: expected {d}..={d}, found {d}", [expected.min, expected.max, found]);
                let pe = ParseError.initOwned(msg);
                try pe.addLabel(allocator, span, "wrong template argument count");
                res = pe;
            },
            .Other { span, message } => {
                let pe = ParseError.init(message);
                if (span.isDefined()) {
                    try pe.addLabel(allocator, span, message);
                }
                res = pe;
            },
        }
    return res;
}
