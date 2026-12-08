// Comprehensive test suite for packages/chevrotain (chevrotain@13.2.0 pure CP migration).
import {
    VERSION,
    IRange,
    TokenPattern,
    BuiltinCharClass,
    ITokenConfig,
    TokenType,
    IToken,
    TokenRegistry,
    EOF,
    createTokenInstance,
    tokenLabel,
    tokenName,
    tokenMatcher,
    LEXER_SKIPPED,
    Lexer,
    ILexerConfig,
    LexerModeDefinition,
    MultiModeLexerDefinition,
    PositionTracking,
    GrammarModel,
    GAstVisitor,
    resolveGrammar,
    serializeGrammar,
    serializeGrammarToJson,
    first,
    computeAllProdsFollows,
    buildTopProductionToFollows,
    validateGrammar,
    ParserDefinitionErrorType,
    LLkLookaheadStrategy,
    getLookaheadPathsForOr,
    buildLookaheadFuncForOr,
    MismatchedTokenException,
    NoViableAltException,
    EarlyExitException,
    NotAllInputParsedException,
    isRecognitionException,
    defaultParserErrorProvider,
    MismatchTokenMessageOpts,
    CstTree,
    CstNode,
    CstVisitValue,
    BaseCstVisitor,
    BaseCstVisitorWithDefaults,
    validateVisitor,
    generateCstDts,
    IParserConfig,
    NodeLocationTracking,
    ActionValue,
    ManySepMethodOpts,
    OrAltDef,
    ParserEngine,
    CstParser,
    EmbeddedActionsParser,
    ISyntaxDiagramsOptions,
    createSyntaxDiagramsCode,
    renderRuleToSvg,
    renderGrammarToEbnf,
} from "../../packages/chevrotain/src/index.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

fn expect(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return err.TestAssertionFailed;
    }
}

fn containsStr(hay: string, needle: string): bool {
    if (needle.len == 0) return true;
    if (hay.len < needle.len) return false;
    return std.mem.indexOf(u8, hay, needle) != null;
}

// ============================================================================
// Shared arithmetic grammar token bundle for parser tests
// ============================================================================

struct CalcTokens {
    plus: TokenType,
    minus: TokenType,
    mult: TokenType,
    div: TokenType,
    lparen: TokenType,
    rparen: TokenType,
    comma: TokenType,
    integer: TokenType,
    ws: TokenType,
    add_op: TokenType,
    mult_op: TokenType,
}

fn initCalcTokens(reg: *TokenRegistry): CalcTokens! {
    const add_op = try reg.createCategory("AdditionOperator");
    const mult_op = try reg.createCategory("MultiplicationOperator");

    let add_cats: [1]u32 = [add_op.tokenTypeIdx];
    let mult_cats: [1]u32 = [mult_op.tokenTypeIdx];

    const plus = try reg.createToken(ITokenConfig{
        name: "Plus",
        pattern: TokenPattern.fromLiteral("+"),
        label: "'+'",
        categories: add_cats[0..1],
    });
    const minus = try reg.createToken(ITokenConfig{
        name: "Minus",
        pattern: TokenPattern.fromLiteral("-"),
        label: "'-'",
        categories: add_cats[0..1],
    });
    const mult = try reg.createToken(ITokenConfig{
        name: "Mult",
        pattern: TokenPattern.fromLiteral("*"),
        label: "'*'",
        categories: mult_cats[0..1],
    });
    const div = try reg.createToken(ITokenConfig{
        name: "Div",
        pattern: TokenPattern.fromLiteral("/"),
        label: "'/'",
        categories: mult_cats[0..1],
    });
    const lparen = try reg.createToken(ITokenConfig{
        name: "LParen",
        pattern: TokenPattern.fromLiteral("("),
        label: "'('",
    });
    const rparen = try reg.createToken(ITokenConfig{
        name: "RParen",
        pattern: TokenPattern.fromLiteral(")"),
        label: "')'",
    });
    const comma = try reg.createToken(ITokenConfig{
        name: "Comma",
        pattern: TokenPattern.fromLiteral(","),
        label: "','",
    });
    const integer = try reg.createCharClass("Integer", .Digits);
    const ws = try reg.createToken(ITokenConfig{
        name: "WhiteSpace",
        pattern: TokenPattern.fromCharClass(.Whitespace),
        group: LEXER_SKIPPED,
    });

    // Re-fetch augmented category tokens from registry
    return CalcTokens{
        plus: reg.get(plus.tokenTypeIdx).?,
        minus: reg.get(minus.tokenTypeIdx).?,
        mult: reg.get(mult.tokenTypeIdx).?,
        div: reg.get(div.tokenTypeIdx).?,
        lparen: reg.get(lparen.tokenTypeIdx).?,
        rparen: reg.get(rparen.tokenTypeIdx).?,
        comma: reg.get(comma.tokenTypeIdx).?,
        integer: reg.get(integer.tokenTypeIdx).?,
        ws: reg.get(ws.tokenTypeIdx).?,
        add_op: reg.get(add_op.tokenTypeIdx).?,
        mult_op: reg.get(mult_op.tokenTypeIdx).?,
    };
}

// ============================================================================
// CstParser rule implementations for arithmetic expression grammar
// ============================================================================

fn cstExprRule(p: *ParserEngine, ctx: *!?): ActionValue {
    * = p.SUBRULE("additionExpression");
    * = ctx;
    return ActionValue.empty();
}

fn cstAddManyBlock(p: *ParserEngine, ctx: *!?): ActionValue {
    const toks = unsafe { ctx.? as *const CalcTokens! };
    * = p.CONSUME(toks.add_op);
    * = p.SUBRULE2("multiplicationExpression");
    return ActionValue.empty();
}

fn cstAddRule(p: *ParserEngine, ctx: *!?): ActionValue {
    * = p.SUBRULE("multiplicationExpression");
    p.MANY(cstAddManyBlock);
    * = ctx;
    return ActionValue.empty();
}

fn cstMultManyBlock(p: *ParserEngine, ctx: *!?): ActionValue {
    const toks = unsafe { ctx.? as *const CalcTokens! };
    * = p.CONSUME(toks.mult_op);
    * = p.SUBRULE2("atomicExpression");
    return ActionValue.empty();
}

fn cstMultRule(p: *ParserEngine, ctx: *!?): ActionValue {
    * = p.SUBRULE("atomicExpression");
    p.MANY(cstMultManyBlock);
    * = ctx;
    return ActionValue.empty();
}

fn cstAltInteger(p: *ParserEngine, ctx: *!?): ActionValue {
    const toks = unsafe { ctx.? as *const CalcTokens! };
    * = p.CONSUME(toks.integer);
    return ActionValue.empty();
}

fn cstAltParens(p: *ParserEngine, ctx: *!?): ActionValue {
    const toks = unsafe { ctx.? as *const CalcTokens! };
    * = p.CONSUME(toks.lparen);
    * = p.SUBRULE("expression");
    * = p.CONSUME(toks.rparen);
    return ActionValue.empty();
}

fn cstAtomicRule(p: *ParserEngine, ctx: *!?): ActionValue {
    let alts: [2]OrAltDef = [
        OrAltDef{ ALT: cstAltInteger },
        OrAltDef{ ALT: cstAltParens },
    ];
    * = p.OR(alts[0..2]);
    * = ctx;
    return ActionValue.empty();
}

// CST Visitor evaluating the parsed arithmetic CST to an i64
fn visitExpression(v: *const BaseCstVisitor, tree: *const CstTree, node: *const CstNode, param: *!?): CstVisitValue {
    if (add_id := node.children.firstNodeId("additionExpression")) {
        return v.visit(tree, add_id, param);
    }
    return CstVisitValue.fromInt(0);
}

fn visitAddition(v: *const BaseCstVisitor, tree: *const CstTree, node: *const CstNode, param: *!?): CstVisitValue {
    const mults = node.children.get("multiplicationExpression");
    const ops = node.children.get("AdditionOperator");
    if (mults.len == 0) return CstVisitValue.fromInt(0);

    let acc: i64 = v.visit(tree, mults[0].node_id, param).int_val;
    let i: usize = 0;
    while (i < ops.len && i + 1 < mults.len) : (i += 1) {
        const rhs = v.visit(tree, mults[i + 1].node_id, param).int_val;
        if (strEq(ops[i].token.image, "+")) {
            acc += rhs;
        } else {
            acc -= rhs;
        }
    }
    return CstVisitValue.fromInt(acc);
}

fn visitMultiplication(v: *const BaseCstVisitor, tree: *const CstTree, node: *const CstNode, param: *!?): CstVisitValue {
    const atoms = node.children.get("atomicExpression");
    const ops = node.children.get("MultiplicationOperator");
    if (atoms.len == 0) return CstVisitValue.fromInt(0);

    let acc: i64 = v.visit(tree, atoms[0].node_id, param).int_val;
    let i: usize = 0;
    while (i < ops.len && i + 1 < atoms.len) : (i += 1) {
        const rhs = v.visit(tree, atoms[i + 1].node_id, param).int_val;
        if (strEq(ops[i].token.image, "*")) {
            acc *= rhs;
        } else if (rhs != 0) {
            acc = @divTrunc(acc, rhs);
        }
    }
    return CstVisitValue.fromInt(acc);
}

fn visitAtomic(v: *const BaseCstVisitor, tree: *const CstTree, node: *const CstNode, param: *!?): CstVisitValue {
    if (int_tok := node.children.firstToken("Integer")) {
        const val = std.fmt.parseInt(i64, int_tok.image, 10) catch 0;
        return CstVisitValue.fromInt(val);
    }
    if (expr_id := node.children.firstNodeId("expression")) {
        return v.visit(tree, expr_id, param);
    }
    return CstVisitValue.fromInt(0);
}

// ============================================================================
// EmbeddedActionsParser rule implementations (list + embedded sum)
// ============================================================================

struct EmbeddedCtx {
    toks: CalcTokens,
    sum: i64 = 0,
    count: usize = 0,
}

fn embItemAction(p: *ParserEngine, ctx: *!?): ActionValue {
    const ectx = unsafe { ctx.? as *EmbeddedCtx! };
    const tok = p.CONSUME(ectx.toks.integer);
    if (!p.isRecording()) {
        const v = std.fmt.parseInt(i64, tok.image, 10) catch 0;
        ectx.sum += v;
        ectx.count += 1;
    }
    return ActionValue.fromInt(ectx.sum);
}

fn embListRule(p: *ParserEngine, ctx: *!?): ActionValue {
    const ectx = unsafe { ctx.? as *EmbeddedCtx! };
    * = p.CONSUME(ectx.toks.lparen);
    p.MANY_SEP(ManySepMethodOpts{ SEP: ectx.toks.comma }, embItemAction);
    * = p.CONSUME(ectx.toks.rparen);
    return ActionValue.fromInt(ectx.sum);
}

// ============================================================================
// Tests
// ============================================================================

fn testTokensAndCategories(allocator: std.mem.Allocator)! {
    let reg = try TokenRegistry.init(allocator);
    defer reg.deinit();

    const general_cat = try reg.createCategory("General");
    let g_cats: [1]u32 = [general_cat.tokenTypeIdx];
    const keyword_cat = try reg.createToken(ITokenConfig{
        name: "Keyword",
        pattern: TokenPattern.na(),
        categories: g_cats[0..1],
    });
    let kw_cats: [1]u32 = [keyword_cat.tokenTypeIdx];
    const select_tok = try reg.createToken(ITokenConfig{
        name: "Select",
        pattern: TokenPattern.fromLiteral("SELECT"),
        label: "'SELECT'",
        categories: kw_cats[0..1],
    });

    const aug_general = reg.get(general_cat.tokenTypeIdx).?;
    const aug_kw = reg.get(keyword_cat.tokenTypeIdx).?;
    const inst = createTokenInstance(select_tok, "SELECT", 0, 5, 1, 1, 1, 6);

    try expect(strEq(VERSION, "13.2.0"), "VERSION should be 13.2.0");
    try expect(strEq(tokenName(select_tok), "Select"), "tokenName mismatch");
    try expect(strEq(tokenLabel(select_tok), "'SELECT'"), "tokenLabel mismatch");
    try expect(tokenMatcher(inst, select_tok), "direct tokenMatcher should match");
    try expect(tokenMatcher(inst, aug_kw), "direct category tokenMatcher should match");
    try expect(tokenMatcher(inst, aug_general), "transitive category tokenMatcher should match");
    try expect(!tokenMatcher(inst, EOF), "Select should not match EOF");

    const r1 = IRange.init(0, 10);
    const r2 = IRange.init(2, 8);
    try expect(r1.containsRange(r2), "r1 should contain r2");
    try expect(r1.strictlyContainsRange(r2), "r1 should strictly contain r2");
}

fn testLexerSingleAndMultiMode(allocator: std.mem.Allocator)! {
    let reg = try TokenRegistry.init(allocator);
    defer reg.deinit();

    const ident = try reg.createCharClass("Identifier", .Identifier);
    let la_arr: [1]u32 = [ident.tokenTypeIdx];
    const kw_if = try reg.createToken(ITokenConfig{
        name: "If",
        pattern: TokenPattern.fromLiteral("if"),
        longer_alt: la_arr[0..1],
    });
    const number = try reg.createToken(ITokenConfig{
        name: "Number",
        pattern: TokenPattern.fromRegex("[0-9]+(\\.[0-9]+)?"),
    });
    const comment = try reg.createToken(ITokenConfig{
        name: "Comment",
        pattern: TokenPattern.fromCharClass(.LineCommentSlash),
        group: "comments",
    });
    const ws = try reg.createToken(ITokenConfig{
        name: "WS",
        pattern: TokenPattern.fromCharClass(.Whitespace),
        group: LEXER_SKIPPED,
    });

    let vocab: [5]TokenType = [ws, comment, kw_if, ident, number];
    let lexer = try Lexer.init(allocator, vocab[0..5], ILexerConfig{ positionTracking: .full });
    defer lexer.deinit();

    let res = try lexer.tokenize("if iffy 42 3.14 // note\n@");
    defer res.deinit();

    try expect(res.tokens.items.len == 4, "expected 4 main tokens");
    try expect(strEq(res.tokens.items[0].tokenTypeName, "If"), "tok 0 should be If");
    try expect(strEq(res.tokens.items[1].tokenTypeName, "Identifier"), "tok 1 should be Identifier via LONGER_ALT");
    try expect(strEq(res.tokens.items[1].image, "iffy"), "tok 1 image should be iffy");
    try expect(strEq(res.tokens.items[2].image, "42"), "tok 2 image should be 42");
    try expect(strEq(res.tokens.items[3].image, "3.14"), "tok 3 image should be 3.14");
    try expect(res.getGroup("comments").len == 1, "expected 1 comment in named group");
    try expect(res.errors.items.len == 1, "expected 1 lexing error for '@'");
    try expect(res.errors.items[0].line == 2, "error should be on line 2");

    // Multi-mode lexer test: code mode -> string mode -> code mode
    const enter_str = try reg.createToken(ITokenConfig{
        name: "EnterStr",
        pattern: TokenPattern.fromLiteral("\""),
        push_mode: "string_mode",
    });
    const exit_str = try reg.createToken(ITokenConfig{
        name: "ExitStr",
        pattern: TokenPattern.fromLiteral("\""),
        pop_mode: true,
    });
    const str_text = try reg.createToken(ITokenConfig{
        name: "StrText",
        pattern: TokenPattern.fromRegex("[^\"]+"),
    });

    let code_toks: [3]TokenType = [ws, enter_str, ident];
    let str_toks: [2]TokenType = [exit_str, str_text];
    let modes: [2]LexerModeDefinition = [
        LexerModeDefinition{ name: "code_mode", tokens: code_toks[0..3] },
        LexerModeDefinition{ name: "string_mode", tokens: str_toks[0..2] },
    ];
    let mm_lexer = try Lexer.initMultiMode(
        allocator,
        MultiModeLexerDefinition{ defaultMode: "code_mode", modes: modes[0..2] },
        ILexerConfig{},
    );
    defer mm_lexer.deinit();

    let mm_res = try mm_lexer.tokenize("foo \"hello world\" bar");
    defer mm_res.deinit();
    try expect(mm_res.errors.items.len == 0, "multi-mode lexing should have 0 errors");
    try expect(mm_res.tokens.items.len == 5, "expected 5 tokens in multi-mode");
    try expect(strEq(mm_res.tokens.items[2].tokenTypeName, "StrText"), "middle token should be StrText");
    try expect(strEq(mm_res.tokens.items[2].image, "hello world"), "StrText image mismatch");
    try expect(strEq(mm_res.tokens.items[4].image, "bar"), "final token should be bar in code_mode");
}

fn testGrammarAnalysisAndLookahead(allocator: std.mem.Allocator)! {
    let reg = try TokenRegistry.init(allocator);
    defer reg.deinit();

    const a_tok = try reg.createLiteral("A", "a");
    const b_tok = try reg.createLiteral("B", "b");
    const c_tok = try reg.createLiteral("C", "c");

    // 1. Test left recursion detection: R -> R A | B
    let bad_model = GrammarModel.init(allocator);
    defer bad_model.deinit();

    const nt_self = try bad_model.createNonTerminal("R", 1);
    const t_a = try bad_model.createTerminal(a_tok, 1);
    let alt1_children: [2]usize = [nt_self, t_a];
    const alt1 = try bad_model.createAlternative(alt1_children[0..2], "", false);

    const t_b = try bad_model.createTerminal(b_tok, 1);
    let alt2_children: [1]usize = [t_b];
    const alt2 = try bad_model.createAlternative(alt2_children[0..1], "", false);

    let or_alts: [2]usize = [alt1, alt2];
    const or_id = try bad_model.createAlternation(or_alts[0..2], 1, false, false, 0);
    let r_children: [1]usize = [or_id];
    * = try bad_model.createRule("R", r_children[0..1]);

    const res_errs = try resolveGrammar(allocator, *bad_model);
    defer allocator.free(res_errs);
    try expect(res_errs.len == 0, "resolveGrammar should succeed");

    let val_res = try validateGrammar(allocator, &bad_model, 3);
    defer val_res.deinit();
    try expect(!val_res.isValid(), "left-recursive grammar must fail validation");
    try expect(val_res.errors.items[0].err_type == .LEFT_RECURSION, "expected LEFT_RECURSION error");

    // 2. Test LL(2) lookahead disambiguation: OR( A B | A C )
    let ll2_model = GrammarModel.init(allocator);
    defer ll2_model.deinit();

    const la_a1 = try ll2_model.createTerminal(a_tok, 1);
    const la_b = try ll2_model.createTerminal(b_tok, 1);
    let p1: [2]usize = [la_a1, la_b];
    const branch1 = try ll2_model.createAlternative(p1[0..2], "", false);

    const la_a2 = try ll2_model.createTerminal(a_tok, 2);
    const la_c = try ll2_model.createTerminal(c_tok, 1);
    let p2: [2]usize = [la_a2, la_c];
    const branch2 = try ll2_model.createAlternative(p2[0..2], "", false);

    let ll2_alts: [2]usize = [branch1, branch2];
    const ll2_or = try ll2_model.createAlternation(ll2_alts[0..2], 1, false, false, 2);
    let top_ch: [1]usize = [ll2_or];
    const top_id = try ll2_model.createRule("Start", top_ch[0..1]);

    let first_set = try first(allocator, &ll2_model, top_id);
    defer first_set.deinit(allocator);
    try expect(first_set.items.len == 1 && first_set.items[0].tokenTypeIdx == a_tok.tokenTypeIdx, "FIRST(Start) should be {A}");

    let or_matcher = try buildLookaheadFuncForOr(allocator, &ll2_model, ll2_or, 3);
    defer or_matcher.deinit();

    let toks_ab: [2]IToken = [
        createTokenInstance(a_tok, "a", 0, 0, 1, 1, 1, 1),
        createTokenInstance(b_tok, "b", 1, 1, 1, 1, 2, 2),
    ];
    let toks_ac: [2]IToken = [
        createTokenInstance(a_tok, "a", 0, 0, 1, 1, 1, 1),
        createTokenInstance(c_tok, "c", 1, 1, 1, 1, 2, 2),
    ];
    try expect(or_matcher.chooseAlternative(toks_ab[0..2], 0).? == 0, "LL(2) should pick alt 0 for A B");
    try expect(or_matcher.chooseAlternative(toks_ac[0..2], 0).? == 1, "LL(2) should pick alt 1 for A C");
}

fn testCstParserAndVisitorAndDiagrams(allocator: std.mem.Allocator)! {
    let reg = try TokenRegistry.init(allocator);
    defer reg.deinit();

    let calc = try initCalcTokens(*reg);
    let vocab: [9]TokenType = [
        calc.ws, calc.plus, calc.minus, calc.mult, calc.div,
        calc.lparen, calc.rparen, calc.comma, calc.integer,
    ];
    let lexer = try Lexer.init(allocator, vocab[0..9], ILexerConfig{ positionTracking: .full });
    defer lexer.deinit();

    let parser = try CstParser.init(allocator, vocab[0..9], IParserConfig{
        recoveryEnabled: true,
        nodeLocationTracking: .full,
    });
    defer parser.deinit();

    parser.setUserContext(&calc);
    try parser.RULE("expression", cstExprRule);
    try parser.RULE("additionExpression", cstAddRule);
    try parser.RULE("multiplicationExpression", cstMultRule);
    try parser.RULE("atomicExpression", cstAtomicRule);
    try parser.performSelfAnalysis();
    try expect(parser.engine.definitionErrors.isValid(), "calc grammar should pass validation");

    // Parse "1 + 2 * (3 + 4)" -> should evaluate to 15
    let lex_res = try lexer.tokenize("1 + 2 * (3 + 4)");
    defer lex_res.deinit();
    try expect(lex_res.errors.items.len == 0, "calc lexing should have 0 errors");

    parser.setInput(lex_res.tokens.items);
    const root_id = parser.parseRule("expression");
    try expect(parser.errors().len == 0, "calc parsing should have 0 errors");

    // Evaluate with BaseCstVisitor
    let visitor = try parser.getBaseCstVisitorConstructor(allocator);
    defer visitor.deinit();
    try visitor.registerHandler("expression", visitExpression);
    try visitor.registerHandler("additionExpression", visitAddition);
    try visitor.registerHandler("multiplicationExpression", visitMultiplication);
    try visitor.registerHandler("atomicExpression", visitAtomic);

    const v_errs = try validateVisitor(allocator, &visitor);
    defer allocator.free(v_errs);
    try expect(v_errs.len == 0, "complete visitor should pass validateVisitor");

    const eval_res = visitor.visit(parser.cst(), root_id, null);
    try expect(eval_res.int_val == 15, "1 + 2 * (3 + 4) should evaluate to 15");

    // Test error recovery: missing closing paren "1 + (2 * 3"
    let bad_lex = try lexer.tokenize("1 + (2 * 3");
    defer bad_lex.deinit();
    parser.setInput(bad_lex.tokens.items);
    * = parser.parseRule("expression");
    try expect(parser.errors().len >= 1, "missing ')' should record MismatchedTokenException");
    try expect(isRecognitionException(parser.errors()[0].name), "error must be a RecognitionException");

    // Test syntax diagrams HTML, SVG, EBNF, and generateCstDts
    let serialized = try parser.getSerializedGastProductions(allocator);
    defer {
        for (*s of serialized.items) s.deinit(allocator);
        serialized.deinit(allocator);
    }
    const html = try createSyntaxDiagramsCode(allocator, serialized.items, ISyntaxDiagramsOptions{});
    defer allocator.free(html);
    try expect(containsStr(html, "window.serializedGrammar"), "HTML diagram should embed serializedGrammar");

    const svg = try renderRuleToSvg(allocator, &serialized.items[0]);
    defer allocator.free(svg);
    try expect(containsStr(svg, "<svg"), "SVG diagram should contain <svg>");

    const ebnf = try renderGrammarToEbnf(allocator, serialized.items);
    defer allocator.free(ebnf);
    try expect(containsStr(ebnf, "expression ::="), "EBNF should contain expression rule");

    const dts = try generateCstDts(allocator, parser.getGAstProductions());
    defer allocator.free(dts);
    try expect(containsStr(dts, "expressionCstNode"), "CST dts should contain expressionCstNode");
}

fn testEmbeddedActionsParser(allocator: std.mem.Allocator)! {
    let reg = try TokenRegistry.init(allocator);
    defer reg.deinit();

    const calc = try initCalcTokens(*reg);
    let vocab: [4]TokenType = [calc.ws, calc.lparen, calc.rparen, calc.comma];
    let lex_vocab: [5]TokenType = [calc.ws, calc.lparen, calc.rparen, calc.comma, calc.integer];

    let lexer = try Lexer.init(allocator, lex_vocab[0..5], ILexerConfig{});
    defer lexer.deinit();

    let ectx = EmbeddedCtx{ toks: calc, sum: 0, count: 0 };
    let parser = try EmbeddedActionsParser.init(allocator, vocab[0..4], IParserConfig{});
    defer parser.deinit();

    parser.setUserContext(&ectx);
    try parser.RULE("numberList", embListRule);
    try parser.performSelfAnalysis();

    let lex_res = try lexer.tokenize("(10, 20, 30, 5)");
    defer lex_res.deinit();

    parser.setInput(lex_res.tokens.items);
    const val = parser.parseRule("numberList");
    try expect(parser.errors().len == 0, "embedded list parse should have 0 errors");
    try expect(val.int_val == 65, "embedded sum of (10, 20, 30, 5) should be 65");
    try expect(ectx.count == 4, "embedded count should be 4");
}

pub fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const allocator = arena.allocator();

    try testTokensAndCategories(allocator);
    try testLexerSingleAndMultiMode(allocator);
    try testGrammarAnalysisAndLookahead(allocator);
    try testCstParserAndVisitorAndDiagrams(allocator);
    try testEmbeddedActionsParser(allocator);

    std.debug.print("PASS: testPkgChevrotain (all 5 test suites passed)\n", .{});
}
