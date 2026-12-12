// GLSL Frontend top-level parser (`GlslFrontend`), translation unit, declarations,
// qualifiers, interface blocks, structs, functions, and statements.
// Ported from `naga-31.0.1/src/front/glsl/{parser,parser/declarations,parser/types,parser/functions}.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type, TypeInner, Scalar, ScalarKind, VectorSize, AddressSpace, StorageAccess,
    MemoryDecorations, StorageFormat, BuiltIn, Binding, Interpolation, Sampling,
    StructMember, ArraySize,
} from "./ir_types.cp";
import {
    Expression, Constant, GlobalVariable, Literal, UnaryOperator, BinaryOperator,
} from "./ir_expr.cp";
import {
    Module, Function, FunctionArgument, FunctionResult, Block, Statement,
    SwitchValue, SwitchCase, ShaderStage, EarlyDepthTest, ConservativeDepth,
} from "./ir_stmt.cp";
import { GlslError, GlslErrorKind, ParseErrors, ExpectedToken } from "./front_glsl_error.cp";
import {
    Token, TokenValue, QualifierToken, GlslTypeToken, ExtensionBehavior, GlslLexer,
} from "./front_glsl_lexer.cp";
import {
    GlslOptions, GlslProfile, Precision, StorageQualifier, StructLayout,
    ParameterQualifier, QualifierKey, QualifierValue, TypeQualifiers,
    SpannedStorage, SpannedInterpolation, SpannedPrecision, SpannedSampling,
    SpannedStorageAccess, HirExpr, HirExprKind, ProgramMeta,
} from "./front_glsl_ast.cp";
import {
    StmtContext, ExprPos, GlslContext, internGlslTypeToken, parseStorageFormatQualifier,
} from "./front_glsl_context.cp";
import {
    TokenStream, GlslProgramState, parseExpression, parseAssignment,
    lowerHirExpr, evalHirConstI64, evalHirConstU32,
} from "./front_glsl_parser_expr.cp";
import {
    MemberLayoutOverride, GlobalVarSpec, InterfaceBlockMemberSpec, InterfaceBlockSpec,
    LocalVarSpec, ParsedParam, FunctionSignature, wrapInArrayType,
    layoutStructMembersWithOverrides, redeclareBuiltinVariable, hirToGlobalConstExpr,
    evalConstExprI64, evalConstExprU32, addGlobalVariable, addInterfaceBlock,
    addLocalVariable, registerFunctionPrototype, bindFunctionParameters,
    lowerReturnStatement, finishFunctionDefinition, synthesizeEntryPoint,
} from "./front_glsl_functions.cp";

// ============================================================================
// Section 1: Public `GlslFrontend` Entry Point & Parse Result (`parser.rs`)
// ============================================================================

/// Result of parsing a GLSL shader with full diagnostics and metadata.
pub struct GlslParseResult {
    module: Module,
    errors: ParseErrors,
    meta: ProgramMeta,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.module.deinit(allocator);
        _.errors.deinit(allocator);
        _.meta.deinit(allocator);
    }

    fn hasErrors(): bool {
        return !_.errors.isEmpty();
    }
}

/// Top-level GLSL 450/460 frontend translating GLSL source text into a Naga `Module`.
/// Mirrors `naga::front::glsl::Frontend`.
pub struct GlslFrontend {
    default_uniform_layout: StructLayout = .Std140,
    default_buffer_layout: StructLayout = .Std430,

    static fn init(): GlslFrontend {
        return GlslFrontend{
            default_uniform_layout: .Std140,
            default_buffer_layout: .Std430,
        };
    }

    /// Parses GLSL `source` according to `options`, returning a `GlslParseResult`
    /// containing the lowered `Module`, accumulated `ParseErrors`, and `ProgramMeta`.
    fn parseWithResult(
        allocator: std.mem.Allocator,
        options: GlslOptions,
        source: string,
    ): GlslParseResult! {
        let lexer = GlslLexer.init(source);
        defer lexer.deinit(allocator);

        for (def of options.defines) {
            try lexer.addDefine(allocator, def.name, def.value);
        }

        let tokens = try lexer.tokenizeAll(allocator);
        defer tokens.deinit(allocator);

        let parser = GlslParser.init(
            allocator,
            tokens.items,
            options.stage,
            _.default_uniform_layout,
            _.default_buffer_layout,
        );
        errdefer parser.deinit();

        // Transfer preprocessor errors into parser error list
        for (pe of lexer.pp.errors.items) {
            try parser.state.errors.append(allocator, GlslError.new(.PreprocessorError(pe), pe.span));
        }

        // Parse entire translation unit
        try parser.parseTranslationUnit();

        // Synthesize Naga EntryPoint wrapper for `main()`
        * = try synthesizeEntryPoint(allocator, &parser.state);

        // Package result transferring ownership of module, errors, and meta
        let parse_errors = ParseErrors.init();
        errdefer parse_errors.deinit(allocator);
        for (e of parser.state.errors.items) {
            try parse_errors.push(allocator, e);
        }

        const out_module = parser.state.module;
        const out_meta = parser.state.meta;
        parser.state.module = Module.init();
        parser.state.meta = ProgramMeta.init(options.stage);
        parser.deinit();

        return GlslParseResult{
            module: out_module,
            errors: parse_errors,
            meta: out_meta,
        };
    }

    /// Parses GLSL `source` and returns the lowered `Module`, or an error if diagnostics were emitted.
    fn parse(
        allocator: std.mem.Allocator,
        options: GlslOptions,
        source: string,
    ): Module! {
        let res = try _.parseWithResult(allocator, options, source);
        if (res.hasErrors()) {
            const first_err = res.errors.slice()[0].kind.toErr();
            res.deinit(allocator);
            return first_err;
        }
        const mod = res.module;
        res.errors.deinit(allocator);
        res.meta.deinit(allocator);
        return mod;
    }
}

// ============================================================================
// Section 2: Version/Extension Validation & Statement Control-Flow Helpers
// ============================================================================

/// Validates a GLSL `#version` number and profile pair.
pub fn validateGlslVersion(version: u16, profile: GlslProfile): bool {
    return switch (profile) {
        .Core => version == 330 || version == 400 || version == 410 || version == 420 || version == 430 || version == 440 || version == 450 || version == 460,
        .Es => version == 100 || version == 300 || version == 310 || version == 320,
        .Compatibility => version == 110 || version == 120 || version == 130 || version == 140 || version == 150 || version == 330 || version == 400 || version == 410 || version == 420 || version == 430 || version == 440 || version == 450 || version == 460,
    };
}

/// Returns true if a GLSL `#extension` name is recognized by the Naga GLSL frontend.
pub fn isSupportedGlslExtension(ext_name: string): bool {
    if (std.mem.eql(u8, ext_name, "all")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_separate_shader_objects")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_shading_language_420pack")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_explicit_attrib_location")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_explicit_uniform_location")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_shader_storage_buffer_object")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_compute_shader")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_shader_image_load_store")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_gpu_shader5")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_gpu_shader_fp64")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_gpu_shader_int64")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_derivative_control")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_texture_gather")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_texture_query_lod")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_texture_query_levels")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_shader_bit_encoding")) return true;
    if (std.mem.eql(u8, ext_name, "GL_ARB_shading_language_packing")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_samplerless_texture_functions")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_scalar_block_layout")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_nonuniform_qualifier")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_shader_explicit_arithmetic_types")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_shader_explicit_arithmetic_types_float16")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_shader_explicit_arithmetic_types_int64")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_shader_16bit_storage")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_shader_image_load_formatted")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_control_flow_attributes")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_fragment_shader_barycentric")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_multiview")) return true;
    if (std.mem.eql(u8, ext_name, "GL_EXT_demote_to_helper_invocation")) return true;
    if (std.mem.eql(u8, ext_name, "GL_KHR_shader_subgroup_basic")) return true;
    if (std.mem.eql(u8, ext_name, "GL_KHR_shader_subgroup_vote")) return true;
    if (std.mem.eql(u8, ext_name, "GL_KHR_shader_subgroup_arithmetic")) return true;
    if (std.mem.eql(u8, ext_name, "GL_KHR_shader_subgroup_ballot")) return true;
    if (std.mem.eql(u8, ext_name, "GL_KHR_shader_subgroup_shuffle")) return true;
    if (std.mem.eql(u8, ext_name, "GL_KHR_shader_subgroup_shuffle_relative")) return true;
    if (std.mem.eql(u8, ext_name, "GL_KHR_shader_subgroup_clustered")) return true;
    if (std.mem.eql(u8, ext_name, "GL_KHR_shader_subgroup_quad")) return true;
    if (std.mem.eql(u8, ext_name, "GL_KHR_vulkan_glsl")) return true;
    if (std.mem.eql(u8, ext_name, "GL_GOOGLE_include_directive")) return true;
    if (std.mem.eql(u8, ext_name, "GL_GOOGLE_cpp_style_line_directive")) return true;
    if (std.mem.eql(u8, ext_name, "GL_OES_standard_derivatives")) return true;
    if (std.mem.eql(u8, ext_name, "GL_OES_EGL_image_external")) return true;
    return false;
}

/// Ensures `cond_expr` has boolean scalar type (`Scalar.BOOL`).
pub fn ensureBoolCondition(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    cond_expr: Handle(Expression),
    span: Span,
    body: *Block,
): Handle(Expression)! {
    const inner = try ctx.resolveTypeInner(allocator, cond_expr, span);
    if (sc := inner.scalar()) {
        if (sc.kind == .Bool) {
            return cond_expr;
        }
        const zero_lit = Literal.zero(sc) ?? .I32(0);
        const zero_expr = try ctx.addLiteral(allocator, zero_lit, span, body);
        return ctx.addExpression(allocator, .Binary {
            op: .NotEqual,
            left: cond_expr,
            right: zero_expr,
        }, span, body);
    }
    return cond_expr;
}

/// Strips a trailing `Statement.Break` from a `switch` case body and returns `fall_through`.
pub fn finalizeSwitchCaseBody(case_body: *Block): bool {
    const len = case_body.len();
    if (len == 0) {
        return true;
    }
    const last = case_body.slice()[len - 1];
    if (last == .Break) {
        * = case_body.body.pop();
        * = case_body.span_info.pop();
        return false;
    }
    if (last.isTerminator()) {
        return false;
    }
    return true;
}

/// Builds `if (!cond) { break; }` for loop headers.
pub fn makeLoopBreakGuard(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    cond_expr: Handle(Expression),
    span: Span,
    body: *Block,
): Statement! {
    const bool_cond = try ensureBoolCondition(allocator, ctx, cond_expr, span, body);
    const negated = try ctx.addExpression(allocator, .Unary { op: .LogicalNot, expr: bool_cond }, span, body);
    try ctx.emitRestart(allocator, body, span);

    let accept = Block.init();
    errdefer accept.deinit(allocator);
    try accept.push(allocator, .Break, span);

    return .If {
        condition: negated,
        accept: accept,
        reject: Block.init(),
    };
}

// ============================================================================
// Section 3: Parsed Qualifier Bundle & Type Specifier Result
// ============================================================================

/// Result of parsing type qualifiers, including memory decorations and parameter qualifier.
pub struct ParsedQualifiers {
    qualifiers: TypeQualifiers,
    memory_decorations: MemoryDecorations = MemoryDecorations.EMPTY,
    param_qualifier: ParameterQualifier = .In,
    has_any: bool = false,
    has_const: bool = false,
    has_in: bool = false,
    has_out: bool = false,
    has_inout: bool = false,
    has_readonly: bool = false,
    has_writeonly: bool = false,
    has_restrict: bool = false,
    has_precise: bool = false,

    static fn init(): ParsedQualifiers {
        return ParsedQualifiers{
            qualifiers: TypeQualifiers.init(),
            memory_decorations: MemoryDecorations.EMPTY,
            param_qualifier: .In,
            has_any: false,
            has_const: false,
            has_in: false,
            has_out: false,
            has_inout: false,
            has_readonly: false,
            has_writeonly: false,
            has_restrict: false,
            has_precise: false,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.qualifiers.deinit(allocator);
    }
}

/// Result of parsing a GLSL type specifier (`void`, builtin type, `struct`, or user type).
pub struct ParsedTypeSpec {
    /// `null` represents `void`.
    ty: Handle(Type)?,
    is_void: bool = false,
    is_depth_sampler: bool = false,
    span: Span,
}

// ============================================================================
// Section 4: `GlslParser` State Machine (`parser.rs` + `declarations/types/functions.rs`)
// ============================================================================

/// Recursive-descent parser for GLSL 450/460 translation units, declarations,
/// types, interface blocks, functions, and statements.
pub struct GlslParser {
    allocator: std.mem.Allocator,
    stream: TokenStream,
    state: GlslProgramState,
    default_uniform_layout: StructLayout = .Std140,
    default_buffer_layout: StructLayout = .Std430,
    loop_depth: u32 = 0,
    switch_depth: u32 = 0,
    current_return_ty: Handle(Type)? = null,
    origin_upper_left: bool = false,
    pixel_center_integer: bool = false,
    has_seen_version: bool = false,

    static fn init(
        allocator: std.mem.Allocator,
        tokens: []const Token,
        stage: ShaderStage,
        default_uniform_layout: StructLayout,
        default_buffer_layout: StructLayout,
    ): GlslParser {
        return GlslParser{
            allocator: allocator,
            stream: TokenStream.init(tokens),
            state: GlslProgramState.init(stage),
            default_uniform_layout: default_uniform_layout,
            default_buffer_layout: default_buffer_layout,
            loop_depth: 0,
            switch_depth: 0,
            current_return_ty: null,
            origin_upper_left: false,
            pixel_center_integer: false,
            has_seen_version: false,
        };
    }

    fn deinit(*_) {
        _.state.deinit(_.allocator);
    }

    // ------------------------------------------------------------------------
    // Translation Unit Loop
    // ------------------------------------------------------------------------

    /// Parses an entire GLSL translation unit until EOF.
    fn parseTranslationUnit(*_): void! {
        while (!_.stream.isEof()) {
            const start_idx = _.stream.index;
            const tok = _.stream.peek();
            switch (tok.value) {
                .Version { version, is_es, is_compat } => {
                    * = _.stream.bump();
                    try _.handleVersionDirective(version, is_es, is_compat, tok.meta);
                },
                .Extension { name: ext_name, behavior } => {
                    * = _.stream.bump();
                    try _.handleExtensionDirective(ext_name, behavior, tok.meta);
                },
                .Precision => {
                    try _.parsePrecisionDeclaration();
                },
                .Semicolon => {
                    * = _.stream.bump();
                },
                .Eof => {},
                else => {
                    try _.parseExternalDeclaration();
                },
            }
            // Guarantee forward progress on malformed input
            if (_.stream.index == start_idx && !_.stream.isEof()) {
                * = _.stream.bump();
            }
        }
    }

    /// Processes a `#version N [core|es|compatibility]` directive token.
    fn handleVersionDirective(*_, version: u16, is_es: bool, is_compat: bool, span: Span): void! {
        let profile: GlslProfile = .Core;
        if (is_es) {
            profile = .Es;
        } else if (is_compat) {
            profile = .Compatibility;
        } else if (version < 330 && version != 300 && version != 310 && version != 320 && version != 100) {
            profile = .Compatibility;
        }

        if (!validateGlslVersion(version, profile)) {
            try _.state.errors.append(_.allocator, GlslError.new(.InvalidVersion(u64(version)), span));
            return;
        }
        _.state.meta.version = version;
        _.state.meta.profile = profile;
        _.has_seen_version = true;
    }

    /// Processes a `#extension <name> : <require|enable|warn|disable>` directive token.
    fn handleExtensionDirective(*_, ext_name: string, behavior: ExtensionBehavior, span: Span): void! {
        const supported = isSupportedGlslExtension(ext_name);
        switch (behavior) {
            .Require => {
                if (!supported) {
                    try _.state.errors.append(_.allocator, GlslError.semantic("Required GLSL extension is not supported", span));
                } else {
                    try _.state.meta.addExtension(_.allocator, ext_name);
                }
            },
            .Enable | .Warn => {
                if (supported) {
                    try _.state.meta.addExtension(_.allocator, ext_name);
                }
            },
            .Disable => {},
        }
    }

    /// Parses `precision <lowp|mediump|highp> <type>;`.
    fn parsePrecisionDeclaration(*_): void! {
        const start_tok = _.stream.bump();
        let prec: Precision = .High;
        const ptok = _.stream.peek();
        switch (ptok.value) {
            .Qualifier(q) => {
                switch (q) {
                    .LowP => { prec = .Low; * = _.stream.bump(); },
                    .MediumP => { prec = .Medium; * = _.stream.bump(); },
                    .HighP => { prec = .High; * = _.stream.bump(); },
                    else => {
                        try _.state.errors.append(_.allocator, GlslError.semantic("Expected precision qualifier (lowp/mediump/highp)", ptok.meta));
                    },
                }
            },
            else => {
                try _.state.errors.append(_.allocator, GlslError.semantic("Expected precision qualifier after 'precision'", ptok.meta));
            },
        }

        // Consume target type (e.g., `float`, `int`, `sampler2D`, etc.)
        const ttok = _.stream.peek();
        switch (ttok.value) {
            .TypeName(tt) => {
                * = _.stream.bump();
                switch (tt) {
                    .Scalar(s) => {
                        if (s.kind == .Float) {
                            _.state.meta.default_precision_float = prec;
                        } else if (s.kind == .Sint || s.kind == .Uint) {
                            _.state.meta.default_precision_int = prec;
                        }
                    },
                    else => {},
                }
            },
            .Identifier => {
                * = _.stream.bump();
            },
            else => {
                try _.state.errors.append(_.allocator, GlslError.semantic("Expected type name in precision declaration", start_tok.meta));
            },
        };

        * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);
    }

    // ------------------------------------------------------------------------
    // Qualifier & Layout Qualifier Parsing (`parser/types.rs`)
    // ------------------------------------------------------------------------

    /// Parses a sequence of GLSL type qualifiers (`layout(...)`, storage, memory,
    /// interpolation, auxiliary, and precision qualifiers).
    fn parseTypeQualifiers(*_): ParsedQualifiers! {
        let pq = ParsedQualifiers.init();
        errdefer pq.deinit(_.allocator);

        while (!_.stream.isEof()) {
            const tok = _.stream.peek();
            let consumed = false;
            switch (tok.value) {
                .Layout => {
                    consumed = true;
                    pq.has_any = true;
                    try _.parseLayoutQualifierList(&pq.qualifiers);
                },
                .Qualifier(q) => {
                    consumed = true;
                    pq.has_any = true;
                    * = _.stream.bump();
                    pq.qualifiers.span = tok.meta;
                    _.applyQualifierToken(&pq, q, tok.meta);
                },
                else => {},
            }
            if (!consumed) {
                break;
            }
        }
        return pq;
    }

    /// Applies a single `QualifierToken` into `ParsedQualifiers`.
    fn applyQualifierToken(*_, pq: *ParsedQualifiers, q: QualifierToken, span: Span) {
        switch (q) {
            .Const => {
                pq.has_const = true;
                pq.param_qualifier = .Const;
                pq.qualifiers.storage = SpannedStorage{ value: .Const, span: span };
                pq.qualifiers.has_explicit_storage = true;
            },
            .In | .Attribute => {
                pq.has_in = true;
                pq.param_qualifier = .In;
                pq.qualifiers.storage = SpannedStorage{ value: .Input, span: span };
                pq.qualifiers.has_explicit_storage = true;
            },
            .Out => {
                pq.has_out = true;
                pq.param_qualifier = .Out;
                pq.qualifiers.storage = SpannedStorage{ value: .Output, span: span };
                pq.qualifiers.has_explicit_storage = true;
            },
            .InOut => {
                pq.has_inout = true;
                pq.param_qualifier = .InOut;
            },
            .Varying => {
                if (_.state.meta.stage == .Vertex) {
                    pq.has_out = true;
                    pq.qualifiers.storage = SpannedStorage{ value: .Output, span: span };
                } else {
                    pq.has_in = true;
                    pq.qualifiers.storage = SpannedStorage{ value: .Input, span: span };
                }
                pq.qualifiers.has_explicit_storage = true;
            },
            .Uniform => {
                pq.qualifiers.storage = SpannedStorage{ value: .AddressSpace(.Uniform), span: span };
                pq.qualifiers.has_explicit_storage = true;
            },
            .Buffer => {
                pq.qualifiers.storage = SpannedStorage{ value: .AddressSpace(.Storage { access: StorageAccess.LOAD_STORE }), span: span };
                pq.qualifiers.has_explicit_storage = true;
            },
            .Shared => {
                pq.qualifiers.storage = SpannedStorage{ value: .AddressSpace(.WorkGroup), span: span };
                pq.qualifiers.has_explicit_storage = true;
            },
            .Patch => {},
            .Flat => {
                pq.qualifiers.interpolation = SpannedInterpolation{ value: .Flat, span: span };
            },
            .Smooth => {
                pq.qualifiers.interpolation = SpannedInterpolation{ value: .Perspective, span: span };
            },
            .NoPerspective => {
                pq.qualifiers.interpolation = SpannedInterpolation{ value: .Linear, span: span };
            },
            .Centroid => {
                pq.qualifiers.sampling = SpannedSampling{ value: .Centroid, span: span };
            },
            .Sample => {
                pq.qualifiers.sampling = SpannedSampling{ value: .Sample, span: span };
            },
            .Invariant => {
                pq.qualifiers.invariant = span;
            },
            .Precise => {
                pq.has_precise = true;
            },
            .Coherent => {
                pq.memory_decorations = pq.memory_decorations.unionWith(MemoryDecorations.COHERENT);
            },
            .Volatile => {
                pq.memory_decorations = pq.memory_decorations.unionWith(MemoryDecorations.VOLATILE);
            },
            .Restrict => {
                pq.has_restrict = true;
            },
            .ReadOnly => {
                pq.has_readonly = true;
                pq.qualifiers.storage_access = SpannedStorageAccess{ value: StorageAccess.LOAD, span: span };
            },
            .WriteOnly => {
                pq.has_writeonly = true;
                pq.qualifiers.storage_access = SpannedStorageAccess{ value: StorageAccess.STORE, span: span };
            },
            .HighP => {
                pq.qualifiers.precision = SpannedPrecision{ value: .High, span: span };
            },
            .MediumP => {
                pq.qualifiers.precision = SpannedPrecision{ value: .Medium, span: span };
            },
            .LowP => {
                pq.qualifiers.precision = SpannedPrecision{ value: .Low, span: span };
            },
        }
    }

    /// Parses `layout(id [= const_expr], ...)` into `qualifiers`.
    fn parseLayoutQualifierList(*_, qualifiers: *TypeQualifiers): void! {
        * = _.stream.bump(); // consume `layout`
        if (_.stream.expect(_.allocator, .LeftParen, &_.state.errors) == null) {
            return;
        }

        while (!_.stream.isEof() && _.stream.peek().value != .RightParen) {
            const id_tok = _.stream.peek();
            let q_name: string = "";
            let q_span: Span = id_tok.meta;

            switch (id_tok.value) {
                .Identifier(s) => {
                    q_name = s;
                    * = _.stream.bump();
                },
                .Qualifier(qt) => {
                    // `shared` can appear as a layout qualifier identifier: `layout(shared)`
                    if (qt == .Shared) {
                        q_name = "shared";
                        * = _.stream.bump();
                    } else {
                        try _.state.errors.append(_.allocator, GlslError.semantic("Expected layout qualifier identifier", id_tok.meta));
                        * = _.stream.bump();
                    }
                },
                else => {
                    try _.state.errors.append(_.allocator, GlslError.semantic("Expected layout qualifier identifier", id_tok.meta));
                    * = _.stream.bump();
                },
            }

            if (q_name.len > 0) {
                let uint_val: u32? = null;
                if (_.stream.bumpIf(.Assign) != null) {
                    uint_val = try _.parseLayoutUintValue();
                }
                try _.recordLayoutQualifier(qualifiers, q_name, uint_val, q_span);
            }

            if (_.stream.bumpIf(.Comma) == null) {
                break;
            }
        }

        * = _.stream.expect(_.allocator, .RightParen, &_.state.errors);
    }

    /// Parses the integer constant expression after `=` in a `layout(key = expr)` qualifier.
    fn parseLayoutUintValue(*_): u32?! {
        const tok = _.stream.peek();
        let res: u32? = null;
        switch (tok.value) {
            .IntConstant(iv) => {
                * = _.stream.bump();
                res = u32(@truncate(iv.value));
            },
            else => {
                // Evaluate constant expression (e.g., `1 + 2`, `CONST_LOC`, etc.)
                let dummy_fn = Function.init();
                defer dummy_fn.deinit(_.allocator);
                let dummy_ctx = GlslContext.init(&_.state.module, &dummy_fn, &_.state.errors, &_.state.meta);
                defer dummy_ctx.deinit(_.allocator);
                let dummy_stmt = StmtContext.init();
                defer dummy_stmt.deinit(_.allocator);
                let dummy_body = Block.init();
                defer dummy_body.deinit(_.allocator);

                if (hir := try parseAssignment(_.allocator, &_.stream, &_.state, &dummy_ctx, &dummy_stmt, &dummy_body)) {
                    if (val := evalConstExprU32(&_.state, &dummy_stmt, hir)) {
                        res = val;
                    } else {
                        try _.state.errors.append(_.allocator, GlslError.semantic("Layout qualifier value must be a non-negative integer constant", tok.meta));
                    }
                }
            },
        }
        return res;
    }

    /// Maps a parsed `layout(name [= val])` entry into `TypeQualifiers`.
    fn recordLayoutQualifier(
        *_,
        qualifiers: *TypeQualifiers,
        q_name: string,
        uint_val: u32?,
        span: Span,
    ): void! {
        // Memory layout rules
        if (std.mem.eql(u8, q_name, "std140")) {
            try qualifiers.setLayout(_.allocator, .Layout, .Layout(.Std140), span);
            return;
        }
        if (std.mem.eql(u8, q_name, "std430") || std.mem.eql(u8, q_name, "scalar")) {
            try qualifiers.setLayout(_.allocator, .Layout, .Layout(.Std430), span);
            return;
        }
        if (std.mem.eql(u8, q_name, "shared") || std.mem.eql(u8, q_name, "packed")) {
            try qualifiers.setLayout(_.allocator, .Layout, .Layout(.Std140), span);
            return;
        }

        // Index (dual-source blending)
        if (std.mem.eql(u8, q_name, "index")) {
            try qualifiers.setLayout(_.allocator, .Index, .Uint(uint_val ?? 0), span);
            return;
        }

        // Storage image format qualifiers (rgba32f, r32ui, etc.)
        if (fmt := parseStorageFormatQualifier(q_name)) {
            try qualifiers.setLayout(_.allocator, .Format, .Format(fmt), span);
            return;
        }

        // Known integer-valued layout qualifiers
        if (std.mem.eql(u8, q_name, "location") ||
            std.mem.eql(u8, q_name, "binding") ||
            std.mem.eql(u8, q_name, "set") ||
            std.mem.eql(u8, q_name, "offset") ||
            std.mem.eql(u8, q_name, "align") ||
            std.mem.eql(u8, q_name, "component") ||
            std.mem.eql(u8, q_name, "constant_id") ||
            std.mem.eql(u8, q_name, "input_attachment_index") ||
            std.mem.eql(u8, q_name, "local_size_x") ||
            std.mem.eql(u8, q_name, "local_size_y") ||
            std.mem.eql(u8, q_name, "local_size_z") ||
            std.mem.eql(u8, q_name, "local_size_x_id") ||
            std.mem.eql(u8, q_name, "local_size_y_id") ||
            std.mem.eql(u8, q_name, "local_size_z_id") ||
            std.mem.eql(u8, q_name, "max_vertices") ||
            std.mem.eql(u8, q_name, "invocations") ||
            std.mem.eql(u8, q_name, "vertices"))
        {
            try qualifiers.setLayout(_.allocator, .Named(q_name), .Uint(uint_val ?? 0), span);
            return;
        }

        // Known flag layout qualifiers
        if (std.mem.eql(u8, q_name, "push_constant") ||
            std.mem.eql(u8, q_name, "early_fragment_tests") ||
            std.mem.eql(u8, q_name, "origin_upper_left") ||
            std.mem.eql(u8, q_name, "pixel_center_integer") ||
            std.mem.eql(u8, q_name, "depth_any") ||
            std.mem.eql(u8, q_name, "depth_greater") ||
            std.mem.eql(u8, q_name, "depth_less") ||
            std.mem.eql(u8, q_name, "depth_unchanged") ||
            std.mem.eql(u8, q_name, "row_major") ||
            std.mem.eql(u8, q_name, "column_major") ||
            std.mem.eql(u8, q_name, "triangles") ||
            std.mem.eql(u8, q_name, "points") ||
            std.mem.eql(u8, q_name, "lines") ||
            std.mem.eql(u8, q_name, "quads") ||
            std.mem.eql(u8, q_name, "equal_spacing") ||
            std.mem.eql(u8, q_name, "fractional_even_spacing") ||
            std.mem.eql(u8, q_name, "fractional_odd_spacing") ||
            std.mem.eql(u8, q_name, "cw") ||
            std.mem.eql(u8, q_name, "ccw") ||
            std.mem.eql(u8, q_name, "point_mode") ||
            std.mem.eql(u8, q_name, "triangle_strip") ||
            std.mem.eql(u8, q_name, "line_strip"))
        {
            try qualifiers.setLayout(_.allocator, .Named(q_name), .None, span);
            return;
        }

        // Unknown layout qualifier
        try _.state.errors.append(_.allocator, GlslError.new(.UnknownLayoutQualifier(q_name), span));
    }

    // ------------------------------------------------------------------------
    // Type, Struct & Array Specifier Parsing (`parser/types.rs`)
    // ------------------------------------------------------------------------

    /// Parses a GLSL type specifier (builtin primitive/vector/matrix/sampler/image,
    /// `struct` declaration, or previously declared user type name), plus any trailing
    /// array specifiers directly on the type (e.g. `float[4]`).
    fn parseTypeSpecifier(*_): ParsedTypeSpec?! {
        const tok = _.stream.peek();
        let base_spec: ParsedTypeSpec? = null;

        switch (tok.value) {
            .TypeName(tt) => {
                * = _.stream.bump();
                if (tt == .Void) {
                    base_spec = ParsedTypeSpec{ ty: null, is_void: true, is_depth_sampler: false, span: tok.meta };
                } else {
                    const is_depth = switch (tt) {
                        .CombinedSampler { shadow } => shadow,
                        .Sampler { comparison } => comparison,
                        .Image { class: ic } => ic == .Depth,
                        else => false,
                    };
                    const ty_opt = try internGlslTypeToken(_.allocator, &_.state.module.types, tt, tok.meta);
                    base_spec = ParsedTypeSpec{ ty: ty_opt, is_void: false, is_depth_sampler: is_depth, span: tok.meta };
                }
            },
            .Struct => {
                const st_handle = try _.parseStructDeclaration();
                base_spec = ParsedTypeSpec{ ty: st_handle, is_void: false, is_depth_sampler: false, span: tok.meta };
            },
            .Identifier(ident) => {
                if (found_ty := _.state.findType(ident)) {
                    * = _.stream.bump();
                    base_spec = ParsedTypeSpec{ ty: found_ty, is_void: false, is_depth_sampler: false, span: tok.meta };
                }
            },
            else => {},
        }

        if (base_spec == null) {
            return null;
        }
        let spec = base_spec.?;

        // Parse optional trailing array specifiers on the type (`float[4][2]`)
        if (ty := spec.ty) {
            if (_.stream.peek().value == .LeftBracket) {
                spec.ty = try _.parseArraySpecifiers(ty);
            }
        }
        return spec;
    }

    /// Parses `struct Name? { member_decl* }` and registers named structs in `state.lookup_type`.
    fn parseStructDeclaration(*_): Handle(Type)! {
        const struct_tok = _.stream.bump(); // consume `struct`

        let struct_name: string? = null;
        switch (_.stream.peek().value) {
            .Identifier(s) => {
                struct_name = s;
                * = _.stream.bump();
            },
            else => {},
        };

        * = _.stream.expect(_.allocator, .LeftBrace, &_.state.errors);

        let members = std.ArrayListUnmanaged(StructMember).empty;
        errdefer members.deinit(_.allocator);
        let overrides = std.ArrayListUnmanaged(MemberLayoutOverride).empty;
        defer overrides.deinit(_.allocator);

        while (!_.stream.isEof() && _.stream.peek().value != .RightBrace) {
            const iter_start = _.stream.index;
            let mq = try _.parseTypeQualifiers();
            defer mq.deinit(_.allocator);

            const m_offset = mq.qualifiers.takeLayoutUint("offset");
            const m_align = mq.qualifiers.takeLayoutUint("align");

            const m_type_opt = try _.parseTypeSpecifier();
            if (m_type_opt == null || m_type_opt.?.ty == null) {
                try _.state.errors.append(_.allocator, GlslError.semantic("Expected member type in struct declaration", _.stream.currentSpan()));
                _.synchronizeStatement();
                if (_.stream.index == iter_start) {
                    * = _.stream.bump();
                }
                continue;
            }
            const base_member_ty = m_type_opt.?.ty.?;

            // Parse one or more comma-separated member declarators (`float a, b[4];`)
            while (!_.stream.isEof()) {
                const name_tok_opt = _.stream.expectIdent(_.allocator, &_.state.errors);
                if (name_tok_opt == null) {
                    break;
                }
                const m_name: string = switch (name_tok_opt.?.value) {
                    .Identifier(s) => s,
                    else => "",
                };

                let final_m_ty = base_member_ty;
                if (_.stream.peek().value == .LeftBracket) {
                    final_m_ty = try _.parseArraySpecifiers(final_m_ty);
                }

                try members.append(_.allocator, StructMember{
                    name: m_name,
                    ty: final_m_ty,
                    binding: null,
                    offset: 0,
                });
                try overrides.append(_.allocator, MemberLayoutOverride{
                    explicit_offset: m_offset,
                    explicit_align: m_align,
                });

                if (_.stream.bumpIf(.Comma) == null) {
                    break;
                }
            }

            * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);
        }

        * = _.stream.expect(_.allocator, .RightBrace, &_.state.errors);

        const owned_members = try members.toOwnedSlice(_.allocator);
        const layout_info = try layoutStructMembersWithOverrides(
            _.allocator,
            owned_members,
            overrides.items,
            struct_tok.meta,
            .Std430,
            &_.state.module.types,
            &_.state.errors,
        );

        const struct_ty = try _.state.module.types.insert(
            _.allocator,
            Type{
                name: struct_name,
                inner: .Struct {
                    members: owned_members,
                    span: layout_info.size,
                },
            },
            struct_tok.meta,
        );

        if (sname := struct_name) {
            try _.state.registerType(_.allocator, sname, struct_ty);
        }
        return struct_ty;
    }

    /// Parses one or more `[const_expr?]` array dimensions and wraps `base_ty` from innermost to outermost.
    fn parseArraySpecifiers(*_, base_ty: Handle(Type)): Handle(Type)! {
        let dims = std.ArrayListUnmanaged(ArraySize).empty;
        defer dims.deinit(_.allocator);
        const start_span = _.stream.currentSpan();

        while (_.stream.bumpIf(.LeftBracket) != null) {
            if (_.stream.bumpIf(.RightBracket) != null) {
                try dims.append(_.allocator, .Dynamic);
            } else {
                const dim_span = _.stream.currentSpan();
                let dummy_fn = Function.init();
                defer dummy_fn.deinit(_.allocator);
                let dummy_ctx = GlslContext.init(&_.state.module, &dummy_fn, &_.state.errors, &_.state.meta);
                defer dummy_ctx.deinit(_.allocator);
                let dummy_stmt = StmtContext.init();
                defer dummy_stmt.deinit(_.allocator);
                let dummy_body = Block.init();
                defer dummy_body.deinit(_.allocator);

                let arr_size: ArraySize = .Dynamic;
                if (size_hir := try parseAssignment(_.allocator, &_.stream, &_.state, &dummy_ctx, &dummy_stmt, &dummy_body)) {
                    if (n := evalConstExprU32(&_.state, &dummy_stmt, size_hir)) {
                        if (n == 0) {
                            try _.state.errors.append(_.allocator, GlslError.semantic("Array size must be greater than zero", dim_span));
                            arr_size = .Constant(1);
                        } else {
                            arr_size = .Constant(n);
                        }
                    } else {
                        try _.state.errors.append(_.allocator, GlslError.semantic("Array size must be a positive integer constant expression", dim_span));
                        arr_size = .Constant(1);
                    }
                }
                * = _.stream.expect(_.allocator, .RightBracket, &_.state.errors);
                try dims.append(_.allocator, arr_size);
            }
        }

        // Wrap from innermost (rightmost) dimension to outermost (leftmost)
        let cur_ty = base_ty;
        let idx = dims.items.len;
        while (idx > 0) {
            idx -= 1;
            cur_ty = try wrapInArrayType(_.allocator, &_.state.module.types, cur_ty, dims.items[idx], start_span);
        }
        return cur_ty;
    }

    // ------------------------------------------------------------------------
    // Top-Level External Declarations (`parser/declarations.rs`)
    // ------------------------------------------------------------------------

    /// Parses a single top-level declaration:
    /// - standalone `layout(...) in|out|uniform|buffer;`
    /// - `invariant gl_Position;`
    /// - interface block (`uniform|buffer|in|out Block { ... } inst?;`)
    /// - standalone `struct Name { ... };`
    /// - function prototype or definition
    /// - global variable declaration list
    fn parseExternalDeclaration(*_): void! {
        let pq = try _.parseTypeQualifiers();
        defer pq.deinit(_.allocator);

        // Case 1: Standalone global layout qualifier (`layout(local_size_x = 8) in;`, `layout(early_fragment_tests) in;`, `layout(std140) uniform;`)
        if (_.stream.bumpIf(.Semicolon) != null) {
            try _.applyGlobalLayoutDeclaration(&pq.qualifiers);
            return;
        }

        // Case 2: `invariant gl_Position;` (qualifier followed directly by builtin identifier + `;`)
        if (pq.qualifiers.invariant != null && _.stream.peek().value == .Identifier && _.stream.peekAt(1).value == .Semicolon) {
            const btok = _.stream.bump();
            * = _.stream.bump(); // `;`
            const bname: string = switch (btok.value) {
                .Identifier(s) => s,
                else => "",
            };
            * = try redeclareBuiltinVariable(_.allocator, &_.state, bname, null, &pq.qualifiers, btok.meta);
            return;
        }

        // Case 3: Interface block (`uniform|buffer|in|out BlockName { ... } inst?;`)
        if (pq.qualifiers.has_explicit_storage && _.stream.peek().value == .Identifier && _.stream.peekAt(1).value == .LeftBrace) {
            try _.parseInterfaceBlock(&pq);
            return;
        }

        // Case 4: Parse type specifier (builtin, struct, or user type)
        const type_spec_opt = try _.parseTypeSpecifier();
        if (type_spec_opt == null) {
            try _.state.errors.append(_.allocator, GlslError.semantic("Expected declaration or type specifier at top level", _.stream.currentSpan()));
            _.synchronizeTopLevel();
            return;
        }
        const type_spec = type_spec_opt.?;

        // Case 5: Standalone struct definition (`struct Foo { ... };`)
        if (_.stream.bumpIf(.Semicolon) != null) {
            return;
        }

        // Case 6: Function prototype/definition (`retType name(params...) ; | { ... }`)
        if (_.stream.peek().value == .Identifier && _.stream.peekAt(1).value == .LeftParen) {
            try _.parseFunctionPrototypeOrDefinition(type_spec);
            return;
        }

        // Case 7: Global variable declaration(s) (`qualifiers type name[arr] = init, ...;`)
        if (type_spec.is_void || type_spec.ty == null) {
            try _.state.errors.append(_.allocator, GlslError.semantic("Variable cannot have 'void' type", type_spec.span));
            _.synchronizeTopLevel();
            return;
        }
        try _.parseGlobalVariableList(&pq, type_spec.ty.?);
    }

    /// Applies standalone global layout qualifier declarations (`layout(local_size_x = ...) in;`, etc.).
    fn applyGlobalLayoutDeclaration(*_, qualifiers: *TypeQualifiers): void! {
        if (lx := qualifiers.takeLayoutUint("local_size_x")) {
            _.state.meta.workgroup_size[0] = if (lx > 0) lx else 1;
        }
        if (ly := qualifiers.takeLayoutUint("local_size_y")) {
            _.state.meta.workgroup_size[1] = if (ly > 0) ly else 1;
        }
        if (lz := qualifiers.takeLayoutUint("local_size_z")) {
            _.state.meta.workgroup_size[2] = if (lz > 0) lz else 1;
        }
        if (qualifiers.takeLayoutFlag("early_fragment_tests")) {
            _.state.meta.early_fragment_tests = true;
        }
        if (qualifiers.takeLayoutFlag("origin_upper_left")) {
            _.origin_upper_left = true;
        }
        if (qualifiers.takeLayoutFlag("pixel_center_integer")) {
            _.pixel_center_integer = true;
        }
        if (qualifiers.takeLayoutFlag("depth_greater")) {
            _.state.meta.depth_mode = .Allow { conservative: .GreaterEqual };
        }
        if (qualifiers.takeLayoutFlag("depth_less")) {
            _.state.meta.depth_mode = .Allow { conservative: .LessEqual };
        }
        if (qualifiers.takeLayoutFlag("depth_unchanged")) {
            _.state.meta.depth_mode = .Allow { conservative: .Unchanged };
        }
        if (qualifiers.takeLayoutFlag("depth_any")) {
            _.state.meta.depth_mode = null;
        }
        if (sl := qualifiers.takeStructLayout()) {
            switch (qualifiers.storage.value) {
                .AddressSpace(as_val) => {
                    if (as_val == .Storage) {
                        _.default_buffer_layout = sl;
                    } else {
                        _.default_uniform_layout = sl;
                    }
                },
                else => {
                    _.default_uniform_layout = sl;
                },
            }
        }
    }

    /// Parses an interface block (`uniform|buffer|in|out BlockName { members... } instance? array?;`).
    fn parseInterfaceBlock(*_, pq: *ParsedQualifiers): void! {
        const name_tok = _.stream.bump();
        const block_name: string = switch (name_tok.value) {
            .Identifier(s) => s,
            else => "",
        };

        * = _.stream.expect(_.allocator, .LeftBrace, &_.state.errors);

        let members = std.ArrayListUnmanaged(InterfaceBlockMemberSpec).empty;
        defer members.deinit(_.allocator);

        while (!_.stream.isEof() && _.stream.peek().value != .RightBrace) {
            const iter_start = _.stream.index;
            let mq = try _.parseTypeQualifiers();
            defer mq.deinit(_.allocator);

            const m_loc = mq.qualifiers.takeLayoutUint("location");
            const m_offset = mq.qualifiers.takeLayoutUint("offset");
            const m_align = mq.qualifiers.takeLayoutUint("align");
            const m_idx = mq.qualifiers.takeIndex();

            const m_type_opt = try _.parseTypeSpecifier();
            if (m_type_opt == null || m_type_opt.?.ty == null) {
                try _.state.errors.append(_.allocator, GlslError.semantic("Expected member type in interface block", _.stream.currentSpan()));
                _.synchronizeStatement();
                if (_.stream.index == iter_start) {
                    * = _.stream.bump();
                }
                continue;
            }
            const base_m_ty = m_type_opt.?.ty.?;

            while (!_.stream.isEof()) {
                const m_name_tok_opt = _.stream.expectIdent(_.allocator, &_.state.errors);
                if (m_name_tok_opt == null) {
                    break;
                }
                const m_name: string = switch (m_name_tok_opt.?.value) {
                    .Identifier(s) => s,
                    else => "",
                };

                let final_m_ty = base_m_ty;
                if (_.stream.peek().value == .LeftBracket) {
                    final_m_ty = try _.parseArraySpecifiers(final_m_ty);
                }

                let m_binding: Binding? = null;
                if (loc := m_loc) {
                    let interp: Interpolation? = null;
                    if (iq := mq.qualifiers.interpolation) {
                        interp = iq.value;
                    }
                    let samp: Sampling? = null;
                    if (sq := mq.qualifiers.sampling) {
                        samp = sq.value;
                    }
                    m_binding = .Location {
                        location: loc,
                        interpolation: interp,
                        sampling: samp,
                        blend_src: m_idx,
                        per_primitive: false,
                    };
                }

                try members.append(_.allocator, InterfaceBlockMemberSpec{
                    name: m_name,
                    ty: final_m_ty,
                    binding: m_binding,
                    layout_override: MemberLayoutOverride{
                        explicit_offset: m_offset,
                        explicit_align: m_align,
                    },
                    span: m_name_tok_opt.?.meta,
                });

                if (_.stream.bumpIf(.Comma) == null) {
                    break;
                }
            }

            * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);
        }

        * = _.stream.expect(_.allocator, .RightBrace, &_.state.errors);

        // Optional instance name and instance array specifier
        let instance_name: string? = null;
        let instance_arr_size: ArraySize? = null;

        switch (_.stream.peek().value) {
            .Identifier(inst) => {
                instance_name = inst;
                * = _.stream.bump();
                if (_.stream.bumpIf(.LeftBracket) != null) {
                    if (_.stream.bumpIf(.RightBracket) != null) {
                        instance_arr_size = .Dynamic;
                    } else {
                        let dummy_fn = Function.init();
                        defer dummy_fn.deinit(_.allocator);
                        let dummy_ctx = GlslContext.init(&_.state.module, &dummy_fn, &_.state.errors, &_.state.meta);
                        defer dummy_ctx.deinit(_.allocator);
                        let dummy_stmt = StmtContext.init();
                        defer dummy_stmt.deinit(_.allocator);
                        let dummy_body = Block.init();
                        defer dummy_body.deinit(_.allocator);

                        if (sz_hir := try parseAssignment(_.allocator, &_.stream, &_.state, &dummy_ctx, &dummy_stmt, &dummy_body)) {
                            if (n := evalConstExprU32(&_.state, &dummy_stmt, sz_hir)) {
                                instance_arr_size = .Constant(if (n > 0) n else 1);
                            } else {
                                instance_arr_size = .Constant(1);
                            }
                        }
                        * = _.stream.expect(_.allocator, .RightBracket, &_.state.errors);
                    }
                }
            },
            else => {},
        };

        * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);

        try addInterfaceBlock(
            _.allocator,
            &_.state,
            &pq.qualifiers,
            InterfaceBlockSpec{
                block_name: block_name,
                instance_name: instance_name,
                instance_array_size: instance_arr_size,
                members: members.items,
                memory_decorations: pq.memory_decorations,
                span: name_tok.meta,
            },
            _.default_uniform_layout,
            _.default_buffer_layout,
        );
    }

    /// Parses one or more comma-separated global variable declarators (`name[arr] = init, ...;`).
    fn parseGlobalVariableList(*_, pq: *ParsedQualifiers, base_ty: Handle(Type)): void! {
        while (!_.stream.isEof()) {
            const name_tok_opt = _.stream.expectIdent(_.allocator, &_.state.errors);
            if (name_tok_opt == null) {
                _.synchronizeTopLevel();
                return;
            }
            const var_name: string = switch (name_tok_opt.?.value) {
                .Identifier(s) => s,
                else => "",
            };
            const var_span = name_tok_opt.?.meta;

            let var_ty = base_ty;
            if (_.stream.peek().value == .LeftBracket) {
                var_ty = try _.parseArraySpecifiers(var_ty);
            }

            let init_expr: Handle(Expression)? = null;
            if (_.stream.bumpIf(.Assign) != null) {
                init_expr = try _.parseGlobalInitializer(var_ty, var_span);
            }

            * = try addGlobalVariable(_.allocator, &_.state, &pq.qualifiers, GlobalVarSpec{
                name: var_name,
                ty: var_ty,
                init_expr: init_expr,
                memory_decorations: pq.memory_decorations,
                span: var_span,
            });

            if (_.stream.bumpIf(.Comma) == null) {
                break;
            }
        }

        * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);
    }

    /// Parses a global constant/variable initializer (either `{ a, b, ... }` or assignment expression).
    fn parseGlobalInitializer(*_, target_ty: Handle(Type), span: Span): Handle(Expression)?! {
        if (_.stream.peek().value == .LeftBrace) {
            return try _.parseGlobalBracedInitializer(target_ty, span);
        }

        let dummy_fn = Function.init();
        defer dummy_fn.deinit(_.allocator);
        let dummy_ctx = GlslContext.init(&_.state.module, &dummy_fn, &_.state.errors, &_.state.meta);
        defer dummy_ctx.deinit(_.allocator);
        let dummy_stmt = StmtContext.init();
        defer dummy_stmt.deinit(_.allocator);
        let dummy_body = Block.init();
        defer dummy_body.deinit(_.allocator);

        if (hir := try parseAssignment(_.allocator, &_.stream, &_.state, &dummy_ctx, &dummy_stmt, &dummy_body)) {
            return try hirToGlobalConstExpr(_.allocator, &_.state, &dummy_stmt, hir);
        }
        return null;
    }

    /// Parses a braced initializer list `{ elem0, elem1, ... }` at module scope into `Expression.Compose`.
    fn parseGlobalBracedInitializer(*_, target_ty: Handle(Type), span: Span): Handle(Expression)?! {
        * = _.stream.expect(_.allocator, .LeftBrace, &_.state.errors);
        let comps = std.ArrayListUnmanaged(Handle(Expression)).empty;
        errdefer comps.deinit(_.allocator);

        const target_inner = _.state.module.types.get(target_ty).inner;
        let idx: usize = 0;
        while (!_.stream.isEof() && _.stream.peek().value != .RightBrace) {
            const elem_ty = _.resolveCompositeElementType(target_ty, target_inner, idx);
            if (elem_expr := try _.parseGlobalInitializer(elem_ty, _.stream.currentSpan())) {
                try comps.append(_.allocator, elem_expr);
            }
            idx += 1;
            if (_.stream.bumpIf(.Comma) == null) {
                break;
            }
        }
        * = _.stream.expect(_.allocator, .RightBrace, &_.state.errors);

        const owned = try comps.toOwnedSlice(_.allocator);
        return try _.state.module.global_expressions.append(_.allocator, .Compose {
            ty: target_ty,
            components: owned,
        }, span);
    }

    /// Resolves the expected element type at index `idx` of a composite type (Array, Struct, Vector, Matrix).
    fn resolveCompositeElementType(*_, parent_ty: Handle(Type), parent_inner: TypeInner, idx: usize): Handle(Type) {
        return switch (parent_inner) {
            .Array { base } => base,
            .Struct { members } => if (idx < members.len) members[idx].ty else parent_ty,
            else => parent_ty,
        };
    }

    // ------------------------------------------------------------------------
    // Function Prototype & Definition Parsing (`parser/functions.rs`)
    // ------------------------------------------------------------------------

    /// Parses a function prototype (`ret name(params);`) or definition (`ret name(params) { body }`).
    fn parseFunctionPrototypeOrDefinition(*_, return_spec: ParsedTypeSpec): void! {
        const name_tok = _.stream.bump();
        const fn_name: string = switch (name_tok.value) {
            .Identifier(s) => s,
            else => "",
        };

        let params = std.ArrayListUnmanaged(ParsedParam).empty;
        defer params.deinit(_.allocator);
        try _.parseFunctionParameterList(&params);

        const sig = FunctionSignature{
            name: fn_name,
            return_ty: return_spec.ty,
            params: params.items,
            span: name_tok.meta,
        };

        // Forward prototype ending in `;`
        if (_.stream.bumpIf(.Semicolon) != null) {
            * = try registerFunctionPrototype(_.allocator, &_.state, sig, false);
            return;
        }

        // Function definition with `{ ... }` body
        const reg = try registerFunctionPrototype(_.allocator, &_.state, sig, true);

        let func = Function.init();
        errdefer func.deinit(_.allocator);
        func.name = fn_name;
        if (rt := return_spec.ty) {
            func.result = FunctionResult{ ty: rt, binding: null };
        }
        // Copy argument descriptors from the registered prototype slot
        const proto_fn = _.state.module.functions.getConstPtr(reg.fn_handle);
        for (a of proto_fn.arguments.items) {
            try func.arguments.append(_.allocator, a);
        }

        let ctx = GlslContext.init(&_.state.module, &func, &_.state.errors, &_.state.meta);
        defer ctx.deinit(_.allocator);

        let body = Block.init();
        errdefer body.deinit(_.allocator);

        try ctx.pushScope(_.allocator);
        try bindFunctionParameters(_.allocator, &ctx, params.items, &body);

        const prev_ret_ty = _.current_return_ty;
        const prev_loop_depth = _.loop_depth;
        const prev_switch_depth = _.switch_depth;
        _.current_return_ty = return_spec.ty;
        _.loop_depth = 0;
        _.switch_depth = 0;

        try _.parseCompoundStatement(&ctx, &body, false);

        _.current_return_ty = prev_ret_ty;
        _.loop_depth = prev_loop_depth;
        _.switch_depth = prev_switch_depth;
        ctx.popScope();

        try finishFunctionDefinition(_.allocator, &_.state, &ctx, reg.fn_handle, sig, body);
        func.deinit(_.allocator);
    }

    /// Parses `(void)` or `(param1, param2, ...)` into `params`.
    fn parseFunctionParameterList(*_, params: *std.ArrayListUnmanaged(ParsedParam)): void! {
        if (_.stream.expect(_.allocator, .LeftParen, &_.state.errors) == null) {
            return;
        }

        // Empty parameter list `()`
        if (_.stream.bumpIf(.RightParen) != null) {
            return;
        }

        // Single `(void)` parameter list
        const peek_tok = _.stream.peek();
        if (_.stream.peekAt(1).value == .RightParen) {
            switch (peek_tok.value) {
                .TypeName(tt) => {
                    if (tt == .Void) {
                        * = _.stream.bump();
                        * = _.stream.bump();
                        return;
                    }
                },
                else => {},
            }
        }

        while (!_.stream.isEof() && _.stream.peek().value != .RightParen) {
            const p_start = _.stream.currentSpan();
            let pq = try _.parseTypeQualifiers();
            defer pq.deinit(_.allocator);

            const p_type_opt = try _.parseTypeSpecifier();
            if (p_type_opt == null || p_type_opt.?.ty == null) {
                try _.state.errors.append(_.allocator, GlslError.semantic("Expected parameter type", _.stream.currentSpan()));
                while (!_.stream.isEof() && _.stream.peek().value != .Comma && _.stream.peek().value != .RightParen) {
                    * = _.stream.bump();
                }
                if (_.stream.bumpIf(.Comma) == null) {
                    break;
                }
                continue;
            }
            const p_spec = p_type_opt.?;
            let p_ty = p_spec.ty.?;

            // Optional parameter name
            let p_name: string? = null;
            switch (_.stream.peek().value) {
                .Identifier(s) => {
                    p_name = s;
                    * = _.stream.bump();
                },
                else => {},
            }

            // Optional trailing array specifiers on parameter name (`float arr[4]`)
            if (_.stream.peek().value == .LeftBracket) {
                p_ty = try _.parseArraySpecifiers(p_ty);
            }

            try params.append(_.allocator, ParsedParam{
                name: p_name,
                ty: p_ty,
                qualifier: pq.param_qualifier,
                is_depth: p_spec.is_depth_sampler,
                span: p_start,
            });

            if (_.stream.bumpIf(.Comma) == null) {
                break;
            }
        }

        * = _.stream.expect(_.allocator, .RightParen, &_.state.errors);
    }

    // ------------------------------------------------------------------------
    // Statement Parsing (`parser/functions.rs`)
    // ------------------------------------------------------------------------

    /// Parses a compound statement `{ stmt* }`, optionally pushing a new lexical scope.
    fn parseCompoundStatement(*_, ctx: *GlslContext, body: *Block, push_scope: bool): void! {
        if (_.stream.expect(_.allocator, .LeftBrace, &_.state.errors) == null) {
            return;
        }
        if (push_scope) {
            try ctx.pushScope(_.allocator);
        }

        while (!_.stream.isEof() && _.stream.peek().value != .RightBrace) {
            const iter_start = _.stream.index;
            try _.parseStatement(ctx, body);
            if (_.stream.index == iter_start && !_.stream.isEof()) {
                * = _.stream.bump();
            }
        }

        if (push_scope) {
            ctx.popScope();
        }
        * = _.stream.expect(_.allocator, .RightBrace, &_.state.errors);
    }

    /// Parses a single GLSL statement into `body`.
    fn parseStatement(*_, ctx: *GlslContext, body: *Block): void! {
        const tok = _.stream.peek();
        switch (tok.value) {
            .LeftBrace => {
                let inner_block = Block.init();
                errdefer inner_block.deinit(_.allocator);
                try ctx.emitRestart(_.allocator, body, tok.meta);
                try _.parseCompoundStatement(ctx, &inner_block, true);
                try ctx.emitRestart(_.allocator, &inner_block, tok.meta);
                try body.push(_.allocator, .Block(inner_block), tok.meta);
            },
            .Semicolon => {
                * = _.stream.bump();
            },
            .If => {
                try _.parseIfStatement(ctx, body);
            },
            .Switch => {
                try _.parseSwitchStatement(ctx, body);
            },
            .For => {
                try _.parseForStatement(ctx, body);
            },
            .While => {
                try _.parseWhileStatement(ctx, body);
            },
            .Do => {
                try _.parseDoWhileStatement(ctx, body);
            },
            .Break => {
                * = _.stream.bump();
                if (_.loop_depth == 0 && _.switch_depth == 0) {
                    try _.state.errors.append(_.allocator, GlslError.semantic("'break' statement outside of loop or switch", tok.meta));
                }
                * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);
                try ctx.emitRestart(_.allocator, body, tok.meta);
                try body.push(_.allocator, .Break, tok.meta);
            },
            .Continue => {
                * = _.stream.bump();
                if (_.loop_depth == 0) {
                    try _.state.errors.append(_.allocator, GlslError.semantic("'continue' statement outside of loop", tok.meta));
                }
                * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);
                try ctx.emitRestart(_.allocator, body, tok.meta);
                try body.push(_.allocator, .Continue, tok.meta);
            },
            .Discard => {
                * = _.stream.bump();
                if (_.state.meta.stage != .Fragment) {
                    try _.state.errors.append(_.allocator, GlslError.semantic("'discard' is only valid in fragment shaders", tok.meta));
                }
                * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);
                try ctx.emitRestart(_.allocator, body, tok.meta);
                try body.push(_.allocator, .Kill, tok.meta);
            },
            .Return => {
                try _.parseReturnStatement(ctx, body);
            },
            else => {
                if (_.isLocalDeclarationStart()) {
                    try _.parseLocalDeclaration(ctx, body, true);
                } else {
                    try _.parseExpressionStatement(ctx, body);
                }
            },
        }
    }

    /// Parses `if (cond) accept_stmt (else reject_stmt)?`.
    fn parseIfStatement(*_, ctx: *GlslContext, body: *Block): void! {
        const if_tok = _.stream.bump(); // `if`
        * = _.stream.expect(_.allocator, .LeftParen, &_.state.errors);

        let stmt_ctx = StmtContext.init();
        defer stmt_ctx.deinit(_.allocator);

        let cond_expr: Handle(Expression) = undefined;
        if (cond_hir := try parseExpression(_.allocator, &_.stream, &_.state, ctx, &stmt_ctx, body)) {
            const cond_low = try lowerHirExpr(_.allocator, &_.state, ctx, &stmt_ctx, cond_hir, .Rhs, body);
            const cond_val = try ctx.loadIfPointer(_.allocator, cond_low.handle, if_tok.meta, body);
            cond_expr = try ensureBoolCondition(_.allocator, ctx, cond_val, if_tok.meta, body);
        } else {
            cond_expr = try ctx.addLiteral(_.allocator, .Bool(false), if_tok.meta, body);
        }

        * = _.stream.expect(_.allocator, .RightParen, &_.state.errors);
        try ctx.emitRestart(_.allocator, body, if_tok.meta);

        let accept = Block.init();
        errdefer accept.deinit(_.allocator);
        try ctx.pushScope(_.allocator);
        try _.parseStatement(ctx, &accept);
        try ctx.emitRestart(_.allocator, &accept, if_tok.meta);
        ctx.popScope();

        let reject = Block.init();
        errdefer reject.deinit(_.allocator);
        if (_.stream.bumpIf(.Else) != null) {
            try ctx.pushScope(_.allocator);
            try _.parseStatement(ctx, &reject);
            try ctx.emitRestart(_.allocator, &reject, if_tok.meta);
            ctx.popScope();
        }

        try body.push(_.allocator, .If {
            condition: cond_expr,
            accept: accept,
            reject: reject,
        }, if_tok.meta);
    }

    /// Parses `switch (selector) { (case expr: | default: | stmt)* }`.
    fn parseSwitchStatement(*_, ctx: *GlslContext, body: *Block): void! {
        const sw_tok = _.stream.bump(); // `switch`
        * = _.stream.expect(_.allocator, .LeftParen, &_.state.errors);

        let stmt_ctx = StmtContext.init();
        defer stmt_ctx.deinit(_.allocator);

        let selector_expr: Handle(Expression) = undefined;
        let selector_is_unsigned = false;
        if (sel_hir := try parseExpression(_.allocator, &_.stream, &_.state, ctx, &stmt_ctx, body)) {
            const sel_low = try lowerHirExpr(_.allocator, &_.state, ctx, &stmt_ctx, sel_hir, .Rhs, body);
            selector_expr = try ctx.loadIfPointer(_.allocator, sel_low.handle, sw_tok.meta, body);
            const sel_inner = try ctx.resolveTypeInner(_.allocator, selector_expr, sw_tok.meta);
            if (sc := sel_inner.scalar()) {
                selector_is_unsigned = (sc.kind == .Uint);
            }
        } else {
            selector_expr = try ctx.addLiteral(_.allocator, .I32(0), sw_tok.meta, body);
        }

        * = _.stream.expect(_.allocator, .RightParen, &_.state.errors);
        * = _.stream.expect(_.allocator, .LeftBrace, &_.state.errors);
        try ctx.emitRestart(_.allocator, body, sw_tok.meta);

        let cases = std.ArrayListUnmanaged(SwitchCase).empty;
        errdefer {
            for (*c of cases.items) {
                c.body.deinit(_.allocator);
            }
            cases.deinit(_.allocator);
        }

        _.switch_depth += 1;
        try ctx.pushScope(_.allocator);

        let current_case: SwitchCase? = null;
        let has_default = false;

        while (!_.stream.isEof() && _.stream.peek().value != .RightBrace) {
            const tok = _.stream.peek();
            if (tok.value == .Case || tok.value == .Default) {
                // Finalize previous case if active
                if (prev := current_case) {
                    let prev_case = prev;
                    try ctx.emitRestart(_.allocator, &prev_case.body, tok.meta);
                    prev_case.fall_through = finalizeSwitchCaseBody(&prev_case.body);
                    try cases.append(_.allocator, prev_case);
                    current_case = null;
                }

                if (tok.value == .Case) {
                    * = _.stream.bump();
                    let case_stmt_ctx = StmtContext.init();
                    defer case_stmt_ctx.deinit(_.allocator);
                    let case_val: SwitchValue = .I32(0);
                    if (c_hir := try parseAssignment(_.allocator, &_.stream, &_.state, ctx, &case_stmt_ctx, body)) {
                        if (iv := evalConstExprI64(&_.state, &case_stmt_ctx, c_hir)) {
                            if (selector_is_unsigned) {
                                case_val = .U32(u32(@truncate(@as(u64, @bitCast(iv)))));
                            } else {
                                case_val = .I32(i32(@truncate(iv)));
                            }
                        } else {
                            try _.state.errors.append(_.allocator, GlslError.semantic("Switch case label must be an integer constant expression", tok.meta));
                        }
                    }
                    * = _.stream.expect(_.allocator, .Colon, &_.state.errors);
                    current_case = SwitchCase{
                        value: case_val,
                        body: Block.init(),
                        fall_through: false,
                    };
                } else {
                    * = _.stream.bump();
                    * = _.stream.expect(_.allocator, .Colon, &_.state.errors);
                    if (has_default) {
                        try _.state.errors.append(_.allocator, GlslError.semantic("Duplicate 'default' label in switch statement", tok.meta));
                    }
                    has_default = true;
                    current_case = SwitchCase{
                        value: .Default,
                        body: Block.init(),
                        fall_through: false,
                    };
                }
            } else if (current_case != null) {
                let active = current_case.?;
                try _.parseStatement(ctx, &active.body);
                current_case = active;
            } else {
                try _.state.errors.append(_.allocator, GlslError.semantic("Expected 'case' or 'default' label inside switch", tok.meta));
                * = _.stream.bump();
            }
        }

        // Finalize last case
        if (last := current_case) {
            let last_case = last;
            try ctx.emitRestart(_.allocator, &last_case.body, sw_tok.meta);
            * = finalizeSwitchCaseBody(&last_case.body);
            last_case.fall_through = false;
            try cases.append(_.allocator, last_case);
        }

        // Ensure Naga IR Switch always has a Default case
        if (!has_default) {
            try cases.append(_.allocator, SwitchCase{
                value: .Default,
                body: Block.init(),
                fall_through: false,
            });
        }

        ctx.popScope();
        _.switch_depth -= 1;
        * = _.stream.expect(_.allocator, .RightBrace, &_.state.errors);

        try body.push(_.allocator, .Switch {
            selector: selector_expr,
            cases: cases,
        }, sw_tok.meta);
    }

    /// Parses `for (init; cond?; step?) body` and lowers to `Statement.Loop`.
    fn parseForStatement(*_, ctx: *GlslContext, body: *Block): void! {
        const for_tok = _.stream.bump(); // `for`
        * = _.stream.expect(_.allocator, .LeftParen, &_.state.errors);

        try ctx.pushScope(_.allocator);

        // 1. Init clause (declaration or expression or empty)
        if (_.stream.bumpIf(.Semicolon) == null) {
            if (_.isLocalDeclarationStart()) {
                try _.parseLocalDeclaration(ctx, body, true);
            } else {
                try _.parseExpressionStatement(ctx, body);
            }
        }

        try ctx.emitRestart(_.allocator, body, for_tok.meta);

        let loop_body = Block.init();
        errdefer loop_body.deinit(_.allocator);
        let continuing = Block.init();
        errdefer continuing.deinit(_.allocator);

        // 2. Condition clause
        if (_.stream.peek().value != .Semicolon) {
            let cond_stmt_ctx = StmtContext.init();
            defer cond_stmt_ctx.deinit(_.allocator);
            if (cond_hir := try parseExpression(_.allocator, &_.stream, &_.state, ctx, &cond_stmt_ctx, &loop_body)) {
                const cond_low = try lowerHirExpr(_.allocator, &_.state, ctx, &cond_stmt_ctx, cond_hir, .Rhs, &loop_body);
                const cond_val = try ctx.loadIfPointer(_.allocator, cond_low.handle, for_tok.meta, &loop_body);
                const guard = try makeLoopBreakGuard(_.allocator, ctx, cond_val, for_tok.meta, &loop_body);
                try loop_body.push(_.allocator, guard, for_tok.meta);
            }
        }
        * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);

        // 3. Step / continuing clause (parsed into `continuing` block)
        if (_.stream.peek().value != .RightParen) {
            let step_stmt_ctx = StmtContext.init();
            defer step_stmt_ctx.deinit(_.allocator);
            if (step_hir := try parseExpression(_.allocator, &_.stream, &_.state, ctx, &step_stmt_ctx, &continuing)) {
                * = try lowerHirExpr(_.allocator, &_.state, ctx, &step_stmt_ctx, step_hir, .Rhs, &continuing);
                try ctx.emitRestart(_.allocator, &continuing, for_tok.meta);
            }
        }
        * = _.stream.expect(_.allocator, .RightParen, &_.state.errors);

        // 4. Loop body
        _.loop_depth += 1;
        try _.parseStatement(ctx, &loop_body);
        try ctx.emitRestart(_.allocator, &loop_body, for_tok.meta);
        _.loop_depth -= 1;

        ctx.popScope();

        try body.push(_.allocator, .Loop {
            body: loop_body,
            continuing: continuing,
            break_if: null,
        }, for_tok.meta);
    }

    /// Parses `while (cond) body` and lowers to `Statement.Loop`.
    fn parseWhileStatement(*_, ctx: *GlslContext, body: *Block): void! {
        const while_tok = _.stream.bump(); // `while`
        * = _.stream.expect(_.allocator, .LeftParen, &_.state.errors);
        try ctx.emitRestart(_.allocator, body, while_tok.meta);

        let loop_body = Block.init();
        errdefer loop_body.deinit(_.allocator);

        let cond_stmt_ctx = StmtContext.init();
        defer cond_stmt_ctx.deinit(_.allocator);
        if (cond_hir := try parseExpression(_.allocator, &_.stream, &_.state, ctx, &cond_stmt_ctx, &loop_body)) {
            const cond_low = try lowerHirExpr(_.allocator, &_.state, ctx, &cond_stmt_ctx, cond_hir, .Rhs, &loop_body);
            const cond_val = try ctx.loadIfPointer(_.allocator, cond_low.handle, while_tok.meta, &loop_body);
            const guard = try makeLoopBreakGuard(_.allocator, ctx, cond_val, while_tok.meta, &loop_body);
            try loop_body.push(_.allocator, guard, while_tok.meta);
        }
        * = _.stream.expect(_.allocator, .RightParen, &_.state.errors);

        _.loop_depth += 1;
        try ctx.pushScope(_.allocator);
        try _.parseStatement(ctx, &loop_body);
        try ctx.emitRestart(_.allocator, &loop_body, while_tok.meta);
        ctx.popScope();
        _.loop_depth -= 1;

        try body.push(_.allocator, .Loop {
            body: loop_body,
            continuing: Block.init(),
            break_if: null,
        }, while_tok.meta);
    }

    /// Parses `do body while (cond);` and lowers to `Statement.Loop { break_if: !cond }`.
    fn parseDoWhileStatement(*_, ctx: *GlslContext, body: *Block): void! {
        const do_tok = _.stream.bump(); // `do`
        try ctx.emitRestart(_.allocator, body, do_tok.meta);

        let loop_body = Block.init();
        errdefer loop_body.deinit(_.allocator);
        let continuing = Block.init();
        errdefer continuing.deinit(_.allocator);

        _.loop_depth += 1;
        try ctx.pushScope(_.allocator);
        try _.parseStatement(ctx, &loop_body);
        try ctx.emitRestart(_.allocator, &loop_body, do_tok.meta);
        ctx.popScope();
        _.loop_depth -= 1;

        * = _.stream.expect(_.allocator, .While, &_.state.errors);
        * = _.stream.expect(_.allocator, .LeftParen, &_.state.errors);

        let break_if_expr: Handle(Expression)? = null;
        let cond_stmt_ctx = StmtContext.init();
        defer cond_stmt_ctx.deinit(_.allocator);
        if (cond_hir := try parseExpression(_.allocator, &_.stream, &_.state, ctx, &cond_stmt_ctx, &continuing)) {
            const cond_low = try lowerHirExpr(_.allocator, &_.state, ctx, &cond_stmt_ctx, cond_hir, .Rhs, &continuing);
            const cond_val = try ctx.loadIfPointer(_.allocator, cond_low.handle, do_tok.meta, &continuing);
            const bool_cond = try ensureBoolCondition(_.allocator, ctx, cond_val, do_tok.meta, &continuing);
            break_if_expr = try ctx.addExpression(_.allocator, .Unary { op: .LogicalNot, expr: bool_cond }, do_tok.meta, &continuing);
            try ctx.emitRestart(_.allocator, &continuing, do_tok.meta);
        }

        * = _.stream.expect(_.allocator, .RightParen, &_.state.errors);
        * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);

        try body.push(_.allocator, .Loop {
            body: loop_body,
            continuing: continuing,
            break_if: break_if_expr,
        }, do_tok.meta);
    }

    /// Parses `return expr?;` and lowers via `lowerReturnStatement`.
    fn parseReturnStatement(*_, ctx: *GlslContext, body: *Block): void! {
        const ret_tok = _.stream.bump(); // `return`
        let stmt_ctx = StmtContext.init();
        defer stmt_ctx.deinit(_.allocator);

        let ret_hir: Handle(HirExpr)? = null;
        if (_.stream.peek().value != .Semicolon) {
            ret_hir = try parseExpression(_.allocator, &_.stream, &_.state, ctx, &stmt_ctx, body);
        }
        * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);

        try lowerReturnStatement(
            _.allocator,
            &_.state,
            ctx,
            &stmt_ctx,
            ret_hir,
            _.current_return_ty,
            ret_tok.meta,
            body,
        );
    }

    /// Parses an expression statement `expr;`.
    fn parseExpressionStatement(*_, ctx: *GlslContext, body: *Block): void! {
        let stmt_ctx = StmtContext.init();
        defer stmt_ctx.deinit(_.allocator);
        const start_span = _.stream.currentSpan();

        if (expr_hir := try parseExpression(_.allocator, &_.stream, &_.state, ctx, &stmt_ctx, body)) {
            * = try lowerHirExpr(_.allocator, &_.state, ctx, &stmt_ctx, expr_hir, .Rhs, body);
            try ctx.emitRestart(_.allocator, body, start_span);
        }
        * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);
    }

    // ------------------------------------------------------------------------
    // Local Declaration Parsing & Disambiguation (`parser/declarations.rs`)
    // ------------------------------------------------------------------------

    /// Lookahead predicate distinguishing a local variable/struct declaration from an expression statement.
    /// Examples:
    /// - `const float x = 1.0;` -> true
    /// - `vec3 a, b = vec3(0.0);` -> true
    /// - `vec3(1.0);` -> false (constructor call expression)
    /// - `float[2] arr;` -> true
    /// - `MyStruct s;` -> true (when `MyStruct` is in `state.lookup_type`)
    /// - `MyStruct(1.0);` -> false (constructor call expression)
    fn isLocalDeclarationStart(*_): bool {
        const tok = _.stream.peek();
        let res = false;
        switch (tok.value) {
            .Qualifier | .Layout | .Struct => {
                res = true;
            },
            .TypeName => {
                // `vec3(1.0)` is an expression; `vec3 x` or `vec3[2] x` is a declaration
                const next = _.stream.peekAt(1).value;
                if (next == .LeftParen) {
                    res = false;
                } else if (next == .LeftBracket) {
                    res = _.isArrayTypeDeclAhead(1);
                } else {
                    res = next == .Identifier;
                }
            },
            .Identifier(ident) => {
                if (_.state.findType(ident) == null) {
                    res = false;
                } else {
                    const next = _.stream.peekAt(1).value;
                    if (next == .LeftParen) {
                        res = false;
                    } else if (next == .LeftBracket) {
                        res = _.isArrayTypeDeclAhead(1);
                    } else {
                        res = next == .Identifier;
                    }
                }
            },
            else => {
                res = false;
            },
        }
        return res;
    }

    /// Lookahead helper: checks whether `[...]` starting at `offset` is followed by an identifier (array declaration)
    /// rather than `(` (array constructor expression).
    fn isArrayTypeDeclAhead(*_, start_offset: usize): bool {
        let off = start_offset;
        while (_.stream.peekAt(off).value == .LeftBracket) {
            off += 1;
            let depth: u32 = 1;
            while (depth > 0) {
                const tv = _.stream.peekAt(off).value;
                if (tv == .Eof) return false;
                if (tv == .LeftBracket) depth += 1;
                if (tv == .RightBracket) depth -= 1;
                off += 1;
            }
        }
        return _.stream.peekAt(off).value == .Identifier;
    }

    /// Parses a local variable declaration statement (`const? type name[arr] (= init)?, ...;`).
    fn parseLocalDeclaration(*_, ctx: *GlslContext, body: *Block, consume_semi: bool): void! {
        let pq = try _.parseTypeQualifiers();
        defer pq.deinit(_.allocator);

        const type_spec_opt = try _.parseTypeSpecifier();
        if (type_spec_opt == null || type_spec_opt.?.ty == null) {
            try _.state.errors.append(_.allocator, GlslError.semantic("Expected type in local declaration", _.stream.currentSpan()));
            _.synchronizeStatement();
            return;
        }
        const base_ty = type_spec_opt.?.ty.?;

        // Standalone local struct definition (`struct LocalS { ... };`)
        if (consume_semi && _.stream.bumpIf(.Semicolon) != null) {
            return;
        }

        while (!_.stream.isEof()) {
            const name_tok_opt = _.stream.expectIdent(_.allocator, &_.state.errors);
            if (name_tok_opt == null) {
                break;
            }
            const var_name: string = switch (name_tok_opt.?.value) {
                .Identifier(s) => s,
                else => "",
            };
            const var_span = name_tok_opt.?.meta;

            let var_ty = base_ty;
            if (_.stream.peek().value == .LeftBracket) {
                var_ty = try _.parseArraySpecifiers(var_ty);
            }

            let stmt_ctx = StmtContext.init();
            defer stmt_ctx.deinit(_.allocator);

            let init_hir: Handle(HirExpr)? = null;
            if (_.stream.bumpIf(.Assign) != null) {
                if (_.stream.peek().value == .LeftBrace) {
                    init_hir = try _.parseLocalBracedInitializer(ctx, &stmt_ctx, var_ty, var_span, body);
                } else {
                    init_hir = try parseAssignment(_.allocator, &_.stream, &_.state, ctx, &stmt_ctx, body);
                }
            }

            * = try addLocalVariable(_.allocator, &_.state, ctx, &stmt_ctx, LocalVarSpec{
                name: var_name,
                ty: var_ty,
                is_const: pq.has_const,
                init_hir: init_hir,
                span: var_span,
            }, body);

            if (_.stream.bumpIf(.Comma) == null) {
                break;
            }
        }

        if (consume_semi) {
            * = _.stream.expect(_.allocator, .Semicolon, &_.state.errors);
        }
    }

    /// Parses a braced initializer list `{ a, b, ... }` in a local declaration into a
    /// `HirExprKind.Call { kind: .TypeConstructor(target_ty), args }`.
    fn parseLocalBracedInitializer(
        *_,
        ctx: *GlslContext,
        stmt_ctx: *StmtContext,
        target_ty: Handle(Type),
        span: Span,
        body: *Block,
    ): Handle(HirExpr)?! {
        * = _.stream.expect(_.allocator, .LeftBrace, &_.state.errors);
        let args = std.ArrayListUnmanaged(Handle(HirExpr)).empty;
        errdefer args.deinit(_.allocator);

        const target_inner = _.state.module.types.get(target_ty).inner;
        let idx: usize = 0;
        while (!_.stream.isEof() && _.stream.peek().value != .RightBrace) {
            const elem_ty = _.resolveCompositeElementType(target_ty, target_inner, idx);
            let elem_hir: Handle(HirExpr)? = null;
            if (_.stream.peek().value == .LeftBrace) {
                elem_hir = try _.parseLocalBracedInitializer(ctx, stmt_ctx, elem_ty, _.stream.currentSpan(), body);
            } else {
                elem_hir = try parseAssignment(_.allocator, &_.stream, &_.state, ctx, stmt_ctx, body);
            }
            if (eh := elem_hir) {
                try args.append(_.allocator, eh);
            }
            idx += 1;
            if (_.stream.bumpIf(.Comma) == null) {
                break;
            }
        }
        * = _.stream.expect(_.allocator, .RightBrace, &_.state.errors);

        return try stmt_ctx.append(_.allocator, HirExpr{
            kind: .Call {
                kind: .TypeConstructor(target_ty),
                args: args,
            },
            meta: span,
        });
    }

    // ------------------------------------------------------------------------
    // Error Recovery Synchronization Helpers
    // ------------------------------------------------------------------------

    /// Skips tokens until a top-level synchronization boundary (`;` or `}`).
    fn synchronizeTopLevel(*_) {
        let brace_depth: u32 = 0;
        while (!_.stream.isEof()) {
            const tv = _.stream.peek().value;
            if (tv == .LeftBrace) {
                brace_depth += 1;
                * = _.stream.bump();
            } else if (tv == .RightBrace) {
                * = _.stream.bump();
                if (brace_depth == 0) {
                    return;
                }
                brace_depth -= 1;
                if (brace_depth == 0) {
                    return;
                }
            } else if (tv == .Semicolon && brace_depth == 0) {
                * = _.stream.bump();
                return;
            } else {
                * = _.stream.bump();
            }
        }
    }

    /// Skips tokens until the next statement boundary (`;` or `}`).
    fn synchronizeStatement(*_) {
        while (!_.stream.isEof()) {
            const tv = _.stream.peek().value;
            if (tv == .Semicolon) {
                * = _.stream.bump();
                return;
            }
            if (tv == .RightBrace) {
                return;
            }
            * = _.stream.bump();
        }
    }
}
