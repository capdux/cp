// Type definitions for CP

export enum Mode {
    math,
    text
}

export enum StyleStr {
    text,
    display,
    script,
    scriptscript
}

export enum BreakToken {
    none,
    right_paren,
    right_bracket,
    right_brace,
    endgroup,
    dollar,
    right_cmd,
    end_cmd,
    backslash_end,
    eof
}

export enum ArgType {
    color,
    size,
    url,
    raw,
    original,
    hbox,
    primitive,
    math,
    text
}

export enum AtomGroup {
    bin,
    close,
    inner,
    open,
    punct,
    rel
}

export enum OutputType {
    html,
    mathml,
    htmlAndMathml
}

export enum StrictMode {
    ignore,
    warn,
    err
}

export class TrustContext {
    command: &[]u8,
    url: (&[]u8)?,
    protocol: (&[]u8)?,
    className: (&[]u8)?,
    id: (&[]u8)?,
    style: (&[]u8)?,
}

export class Measurement {
    number: f64,
    unit: &[]u8,
}

export enum DomType {
    mord,
    mop,
    mbin,
    mrel,
    mopen,
    mclose,
    mpunct,
    minner
}

export enum FontVariant {
    normal,
    bold,
    italic,
    bold_italic,
    double_struck,
    bold_fraktur,
    script,
    bold_script,
    fraktur,
    sans_serif,
    bold_sans_serif,
    sans_serif_italic,
    monospace
}

export class FontMapSpec {
    variant: FontVariant,
    fontName: &[]u8,
}

export enum DelimSizing {
    big,
    Big,
    bigg,
    Bigg
}

export enum ErrorCode {
    none,
    unexpected_token,
    expected_token,
    undefined_control_sequence,
    extra_close_brace,
    missing_close_brace,
    invalid_delimiter,
    invalid_unit,
    invalid_color,
    invalid_environment,
    mismatched_environment,
    double_superscript,
    double_subscript,
    max_expand_exceeded,
    strict_mode_error,
    untrusted_command,
    invalid_argument,
    out_of_memory
}

export fn isAtomGroup(name: &[]u8): bool;
export fn contains(list: &[]&[]u8, elem: &[]u8): bool;
export fn indexOf(list: &[]&[]u8, elem: &[]u8): usize?;
export fn escapeHtml(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn appendEscapedHtml(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), text: &[]u8): !void;
export fn hyphenate(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export fn protocolFromUrl(allocator: std.mem.Allocator, url: &[]u8): !([]u8)?;
export fn isAsciiAlpha(c: u8): bool;
export fn isAsciiDigit(c: u8): bool;
export fn isHexDigit(c: u8): bool;
export fn isWhitespace(c: u8): bool;
export fn hexValue(c: u8): u8?;
export class DecodedCodepoint {
    codepoint: u32,
    byteLen: usize,
}

export fn decodeUtf8At(s: &[]u8, idx: usize): DecodedCodepoint;
export fn encodeUtf8(cp: u32, buf: &mut [4]u8): usize;
export fn formatFixed4(allocator: std.mem.Allocator, value: f64): ![]u8;
export fn parseFloatLoose(s: &[]u8): f64?;
export fn parseIntRadix(s: &[]u8, radix: u8): i64?;
export fn joinStrings(allocator: std.mem.Allocator, parts: &[]&[]u8, sep: &[]u8): ![]u8;
export fn maxF64(a: f64, b: f64): f64;
export fn minF64(a: f64, b: f64): f64;
export fn absF64(a: f64): f64;
export class SourceLocation {
    input: &[]u8,
    start: usize,
    end: usize,
    fn init(input: &[]u8, start: usize, end: usize): SourceLocation;
    fn range(first: SourceLocation?, second: SourceLocation?): SourceLocation?;
    fn slice(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class Token {
    text: &[]u8,
    loc: SourceLocation?,
    noexpand: bool,
    treatAsRelax: bool,
    fn init(text: &[]u8, loc: SourceLocation?): Token;
    fn eof(input: &[]u8): Token;
    fn range(endToken: Token, text: &[]u8): Token;
    fn isEof(): bool;
    fn isSpace(): bool;
    fn isControlSequence(): bool;
    fn isOpenBrace(): bool;
    fn isCloseBrace(): bool;
    fn eqlText(s: &[]u8): bool;
}

export class ParseErrorInfo {
    code: ErrorCode,
    rawMessage: &[]u8,
    message: &[]u8,
    position: usize?,
    length: usize,
    ownedMessage: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn create(allocator: std.mem.Allocator, code: ErrorCode, rawMessage: &[]u8, loc: SourceLocation?): !ParseErrorInfo;
    fn fromToken(allocator: std.mem.Allocator, code: ErrorCode, rawMessage: &[]u8, token: Token?): !ParseErrorInfo;
    fn simple(code: ErrorCode, rawMessage: &[]u8): ParseErrorInfo;
}

export class Style {
    id: u8,
    size: u8,
    cramped: bool,
    fn sup(): Style;
    fn sub(): Style;
    fn fracNum(): Style;
    fn fracDen(): Style;
    fn cramp(): Style;
    fn text(): Style;
    fn isTight(): bool;
    fn isDisplay(): bool;
    fn isText(): bool;
    fn isScript(): bool;
    fn isScriptScript(): bool;
    fn cls(): &[]u8;
    fn adjustTo(oldStyle: Style): &[]u8;
    fn eql(other: Style): bool;
    fn fromId(id: u8): Style;
    fn fromStyleStr(s: StyleStr): Style;
}

export class UserMacro {
    name: &[]u8,
    expansion: &[]u8,
}

export class SettingsOptions {
    displayMode: bool,
    output: OutputType,
    leqno: bool,
    fleqn: bool,
    throwOnError: bool,
    errorColor: &[]u8,
    macros: &[]UserMacro,
    minRuleThickness: f64,
    colorIsTextColor: bool,
    maxSize: f64,
    maxExpand: usize,
    strict: StrictMode,
    trust: bool,
    globalGroup: bool,
}

export class Settings {
    displayMode: bool,
    output: OutputType,
    leqno: bool,
    fleqn: bool,
    throwOnError: bool,
    errorColor: &[]u8,
    macros: &[]UserMacro,
    minRuleThickness: f64,
    colorIsTextColor: bool,
    maxSize: f64,
    maxExpand: usize,
    strict: StrictMode,
    trust: bool,
    globalGroup: bool,
    fn init(opts: SettingsOptions): Settings;
    fn defaults(): Settings;
    fn isTrusted(ctx: TrustContext): bool;
    fn useStrictBehavior(errorCode: &[]u8): bool;
    fn reportNonstrict(errorCode: &[]u8, errorMsg: &[]u8): !void;
    fn shouldRenderHtml(): bool;
    fn shouldRenderMathML(): bool;
}

export class UnitScale {
    name: &[]u8,
    ptFactor: f64,
}

export fn lookupPtPerUnit(unit: &[]u8): f64?;
export fn validUnit(unit: &[]u8): bool;
export fn calculateSizeWithMetrics(sizeValue: Measurement, ptPerEm: f64, xHeight: f64, quad: f64, sizeMultiplier: f64, maxSize: f64): !f64;
export fn makeEm(allocator: std.mem.Allocator, n: f64): ![]u8;
export fn parseMeasurement(s: &[]u8): Measurement?;
export enum SpaceKind {
    none,
    thin,
    medium,
    thick
}

export fn getNormalSpacing(left: DomType, right: DomType): SpaceKind;
export fn getTightSpacing(left: DomType, right: DomType): SpaceKind;
export fn getInterAtomSpacing(left: DomType, right: DomType, isTight: bool): Measurement?;
export class ScriptRange {
    name: &[]u8,
    start: u32,
    end: u32,
}

export fn scriptFromCodepoint(codepoint: u32): (&[]u8)?;
export fn supportedCodepoint(codepoint: u32): bool;
export class UnicodeAccentEntry {
    codepoint: u32,
    utf8: &[]u8,
    textCmd: &[]u8,
    mathCmd: (&[]u8)?,
}

export fn lookupUnicodeAccentByCodepoint(cp: u32): UnicodeAccentEntry?;
export fn lookupUnicodeAccentByUtf8(s: &[]u8): UnicodeAccentEntry?;
export fn isCombiningAccentCodepoint(cp: u32): bool;
export class UnicodeScriptEntry {
    codepoint: u32,
    replacement: &[]u8,
    isSub: bool,
}

export fn lookupUnicodeSupOrSub(cp: u32): UnicodeScriptEntry?;
export fn isUnicodeSub(cp: u32): bool;
export fn isUnicodeSup(cp: u32): bool;
export class UnicodeSymbolEntry {
    composed: &[]u8,
    decomposed: &[]u8,
}

export fn lookupUnicodeSymbol(composed: &[]u8): (&[]u8)?;
export class WideChar {
    mathClass: &[]u8,
    textClass: &[]u8,
    font: &[]u8,
}

export fn wideCharacterFontFromCodepoint(codePoint: u32): !WideChar;
export fn wideCharacterFont(wideChar: &[]u8): !WideChar;
export fn isWideCharacterCodepoint(codePoint: u32): bool;
export class CharacterMetrics {
    depth: f64,
    height: f64,
    italic: f64,
    skew: f64,
    width: f64,
}

export class FontMetrics {
    cssEmPerMu: f64,
    slant: f64,
    space: f64,
    stretch: f64,
    shrink: f64,
    xHeight: f64,
    quad: f64,
    extraSpace: f64,
    num1: f64,
    num2: f64,
    num3: f64,
    denom1: f64,
    denom2: f64,
    sup1: f64,
    sup2: f64,
    sup3: f64,
    sub1: f64,
    sub2: f64,
    supDrop: f64,
    subDrop: f64,
    delim1: f64,
    delim2: f64,
    axisHeight: f64,
    defaultRuleThickness: f64,
    bigOpSpacing1: f64,
    bigOpSpacing2: f64,
    bigOpSpacing3: f64,
    bigOpSpacing4: f64,
    bigOpSpacing5: f64,
    sqrtRuleThickness: f64,
    ptPerEm: f64,
    doubleRuleSep: f64,
    arrayRuleWidth: f64,
    fboxsep: f64,
    fboxrule: f64,
}

export fn getCharacterMetrics(character: &[]u8, font: &[]u8, mode: Mode): CharacterMetrics?;
export fn getGlobalMetrics(size: u8): FontMetrics;
export fn sizeAtStyle(size: u8, style: Style): u8;
export fn getSizeMultiplier(size: u8): f64;
export class Options {
    style: Style,
    color: (&[]u8)?,
    size: u8,
    textSize: u8,
    phantom: bool,
    font: &[]u8,
    fontFamily: &[]u8,
    fontWeight: &[]u8,
    fontShape: &[]u8,
    sizeMultiplier: f64,
    maxSize: f64,
    minRuleThickness: f64,
    fn init(style: Style, maxSize: f64, minRuleThickness: f64): Options;
    fn forDisplay(maxSize: f64, minRuleThickness: f64): Options;
    fn forText(maxSize: f64, minRuleThickness: f64): Options;
    fn copy(): Options;
    fn havingStyle(style: Style): Options;
    fn havingCrampedStyle(): Options;
    fn havingSize(size: u8): Options;
    fn havingBaseStyle(style: Style): Options;
    fn havingBaseSizing(): Options;
    fn withColor(color: &[]u8): Options;
    fn withPhantom(): Options;
    fn withFont(font: &[]u8): Options;
    fn withTextFontFamily(fontFamily: &[]u8): Options;
    fn withTextFontWeight(fontWeight: &[]u8): Options;
    fn withTextFontShape(fontShape: &[]u8): Options;
    fn hasSizeChange(baseOptions: Options): bool;
    fn resetSizeClass(baseOptions: Options): &[]u8;
    fn sizeClass(): &[]u8;
    fn fontMetrics(): FontMetrics;
    fn getColor(): (&[]u8)?;
}

export enum SymbolFont {
    main,
    ams
}

export enum SymbolGroup {
    accent_token,
    bin,
    close,
    inner,
    mathord,
    op_token,
    open,
    punct,
    rel,
    spacing,
    textord
}

export class SymbolEntry {
    name: &[]u8,
    font: SymbolFont,
    group: SymbolGroup,
    replace: &[]u8,
}

export fn lookupMathSymbol(name: &[]u8): SymbolEntry?;
export fn lookupTextSymbol(name: &[]u8): SymbolEntry?;
export class SymbolInfo {
    name: &[]u8,
    font: SymbolFont,
    group: SymbolGroup,
    replace: &[]u8,
    fn isAtom(): bool;
    fn domClass(): &[]u8;
    fn displayText(): &[]u8;
}

export fn getSymbol(mode: Mode, name: &[]u8): SymbolInfo?;
export fn hasSymbol(mode: Mode, name: &[]u8): bool;
export fn isMathSymbol(name: &[]u8): bool;
export fn isTextSymbol(name: &[]u8): bool;
export class BuiltinMacroEntry {
    name: &[]u8,
    expansion: &[]u8,
}

export fn lookupBuiltinStringMacro(name: &[]u8): (&[]u8)?;
export enum BuiltinSpecialMacro {
    none,
    noexpand,
    expandafter,
    firstoftwo,
    secondoftwo,
    ifnextchar,
    text_or_math,
    char_cmd,
    new_command,
    renew_command,
    provide_command,
    check_command,
    global_def,
    local_def,
    let_cmd,
    futurelet_cmd,
    global_prefix,
    long_prefix,
    relax_cmd,
    latex_logo,
    tex_logo,
    katex_logo,
    operatorname_star,
    braket,
    set_macro
}

export enum MacroValueKind {
    string_expansion,
    token_expansion,
    special_builtin,
    unexpandable
}

export class MacroExpansion {
    tokens: []Token,
    numArgs: usize,
    unexpandable: bool,
    delimiters: &[]&[]u8,
}

export class MacroDefinition {
    kind: MacroValueKind,
    text: &[]u8,
    tokens: &[]Token,
    numArgs: usize,
    special: BuiltinSpecialMacro,
    unexpandable: bool,
    fn fromString(s: &[]u8): MacroDefinition;
    fn fromSpecial(sp: BuiltinSpecialMacro): MacroDefinition;
    fn fromTokens(toks: &[]Token, numArgs: usize, unexpandable: bool): MacroDefinition;
}

export fn countMacroArgs(body: &[]u8): usize;
export fn lookupSpecialMacro(name: &[]u8): BuiltinSpecialMacro;
export fn lookupBuiltinMacro(name: &[]u8): MacroDefinition?;
export fn isBuiltinMacro(name: &[]u8): bool;
export class SavedEntry {
    name: &[]u8,
    hadPrevious: bool,
    previous: MacroDefinition,
}

export class UndoFrame {
    entries: std.ArrayListUnmanaged(SavedEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Namespace {
    allocator: std.mem.Allocator,
    current: std.StringHashMapUnmanaged(MacroDefinition),
    undefStack: std.ArrayListUnmanaged(UndoFrame),
    useBuiltins: bool,
    fn init(allocator: std.mem.Allocator, useBuiltins: bool): Namespace;
    fn deinit(_: auto);
    fn beginGroup(_: auto): !void;
    fn endGroup(_: auto): !void;
    fn endGroups(_: auto): !void;
    fn has(name: &[]u8): bool;
    fn get(name: &[]u8): MacroDefinition?;
    fn set(_: auto, name: &[]u8, value: MacroDefinition?, global: bool): !void;
    fn groupDepth(): usize;
}

export class Lexer {
    input: &[]u8,
    settings: Settings,
    pos: usize,
    catcodes: [128]u8,
    fn init(input: &[]u8, settings: Settings): Lexer;
    fn setCatcode(_: auto, ch: u8, code: u8);
    fn getCatcode(ch: u8): u8;
    fn isAtEnd(): bool;
    fn lex(_: auto): !Token;
    fn lexVerb(_: auto): !Token;
}

export class MacroArg {
    tokens: std.ArrayListUnmanaged(Token),
    start: Token,
    end: Token,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MacroExpander {
    allocator: std.mem.Allocator,
    settings: Settings,
    mode: Mode,
    lexer: Lexer,
    macros: Namespace,
    stack: std.ArrayListUnmanaged(Token),
    expansionCount: usize,
    ownedStrings: std.ArrayListUnmanaged([]u8),
    ownedTokenSlices: std.ArrayListUnmanaged([]Token),
    fn init(allocator: std.mem.Allocator, input: &[]u8, settings: Settings, mode: Mode): !MacroExpander;
    fn deinit(_: auto);
    fn feed(_: auto, input: &[]u8);
    fn switchMode(_: auto, newMode: Mode);
    fn beginGroup(_: auto): !void;
    fn endGroup(_: auto): !void;
    fn endGroups(_: auto): !void;
    fn future(_: auto): !Token;
    fn popToken(_: auto): !Token;
    fn pushToken(_: auto, token: Token): !void;
    fn pushTokensForward(_: auto, tokens: &[]Token): !void;
    fn pushTokensReversed(_: auto, tokens: &[]Token): !void;
    fn consumeSpaces(_: auto): !void;
    fn isDefined(name: &[]u8): bool;
    fn isExpandable(name: &[]u8): bool;
    fn tokenizeString(_: auto, text: &[]u8): ![]Token;
    fn consumeArg(_: auto): !MacroArg;
    fn expandOnce(_: auto, expandableOnly: bool): !bool;
    fn expandStringMacro(_: auto, body: &[]u8, numArgs: usize): !void;
    fn expandTokenMacro(_: auto, bodyTokens: &[]Token, numArgs: usize): !void;
    fn expandSpecialMacro(_: auto, special: BuiltinSpecialMacro, cmdToken: Token): !void;
    fn expandNextToken(_: auto): !Token;
    fn expandAfterFuture(_: auto): !Token;
    fn expandMacroAsText(_: auto, name: &[]u8): !([]u8)?;
}

export enum NodeType {
    ordgroup,
    mathord,
    textord,
    atom,
    spacing,
    accent_token,
    op_token,
    color_token,
    raw,
    url,
    size,
    supsub,
    genfrac,
    sqrt,
    accent,
    accentUnder,
    op,
    operatorname,
    delimsizing,
    leftright,
    leftright_right,
    middle,
    array,
    color,
    font,
    sizing,
    styling,
    overline,
    underline,
    horizBrace,
    xArrow,
    enclose,
    phantom,
    hphantom,
    vphantom,
    smash,
    lap,
    rule,
    kern,
    raisebox,
    vcenter,
    reflectbox,
    pmb,
    href,
    html,
    htmlmathml,
    includegraphics,
    verb,
    text,
    hbox,
    mclass,
    mathchoice,
    infix,
    cr,
    tag,
    internal,
    cdlabel,
    cdlabelparent
}

export enum ColAlignType {
    align_col,
    separator
}

export class ColSpec {
    kind: ColAlignType,
    alignChar: u8,
    pregap: f64?,
    postgap: f64?,
    separator: &[]u8,
}

export class ArrayRow {
    cells: std.ArrayListUnmanaged(u32),
    rowGap: Measurement?,
    hasTag: bool,
    tagNode: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParseNode {
    kind: NodeType,
    mode: Mode,
    loc: SourceLocation?,
    text: &[]u8,
    label: &[]u8,
    delim: &[]u8,
    rightDelim: &[]u8,
    color: &[]u8,
    bgColor: &[]u8,
    font: &[]u8,
    mclass: &[]u8,
    alignment: &[]u8,
    family: AtomGroup,
    styleStr: StyleStr,
    hasExplicitStyle: bool,
    sizeIndex: u8,
    delimSize: u8,
    measurement: Measurement,
    measurement2: Measurement,
    measurement3: Measurement,
    hasMeasurement: bool,
    hasMeasurement2: bool,
    hasMeasurement3: bool,
    barSize: Measurement?,
    semisimple: bool,
    continued: bool,
    hasBarLine: bool,
    isStretchy: bool,
    isShifty: bool,
    isOver: bool,
    limits: bool,
    alwaysHandleSupSub: bool,
    suppressBaseShift: bool,
    symbol: bool,
    star: bool,
    smashHeight: bool,
    smashDepth: bool,
    newLine: bool,
    addJot: bool,
    hskipBeforeAndAfter: bool,
    isCD: bool,
    arraystretch: f64,
    colSeparationType: &[]u8,
    base: u32,
    sup: u32,
    sub: u32,
    numer: u32,
    denom: u32,
    index: u32,
    bodyNode: u32,
    below: u32,
    displayNode: u32,
    textNode: u32,
    scriptNode: u32,
    scriptscriptNode: u32,
    children: std.ArrayListUnmanaged(u32),
    rows: std.ArrayListUnmanaged(ArrayRow),
    cols: std.ArrayListUnmanaged(ColSpec),
    hlinesBeforeRow: std.ArrayListUnmanaged(u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class NodePool {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(ParseNode),
    ownedStrings: std.ArrayListUnmanaged([]u8),
    fn init(allocator: std.mem.Allocator): NodePool;
    fn deinit(_: auto);
    fn allocNode(_: auto, node: ParseNode): !u32;
    fn get(id: u32): &ParseNode;
    fn getMut(_: auto, id: u32): &mut ParseNode;
    fn dupeString(_: auto, s: &[]u8): !&[]u8;
    fn appendChild(_: auto, parentId: u32, childId: u32): !void;
    fn makeOrdgroup(_: auto, mode: Mode, items: &[]u32, semisimple: bool): !u32;
    fn makeMathOrd(_: auto, mode: Mode, text: &[]u8, loc: SourceLocation?): !u32;
    fn makeTextOrd(_: auto, mode: Mode, text: &[]u8, loc: SourceLocation?): !u32;
    fn makeAtom(_: auto, mode: Mode, family: AtomGroup, text: &[]u8, loc: SourceLocation?): !u32;
    fn makeSpacing(_: auto, mode: Mode, text: &[]u8, loc: SourceLocation?): !u32;
    fn makeSupSub(_: auto, mode: Mode, base: u32, sup: u32, sub: u32): !u32;
    fn makeGenfrac(_: auto, mode: Mode, numer: u32, denom: u32, hasBarLine: bool, leftDelim: &[]u8, rightDelim: &[]u8, styleStr: StyleStr, hasExplicitStyle: bool, continued: bool): !u32;
    fn makeSqrt(_: auto, mode: Mode, bodyNode: u32, indexNode: u32): !u32;
    fn makeOp(_: auto, mode: Mode, name: &[]u8, limits: bool, symbol: bool): !u32;
    fn makeAccent(_: auto, mode: Mode, label: &[]u8, base: u32, isStretchy: bool, isShifty: bool): !u32;
    fn makeColor(_: auto, mode: Mode, color: &[]u8, items: &[]u32): !u32;
    fn makeFont(_: auto, mode: Mode, font: &[]u8, bodyNode: u32): !u32;
    fn makeKern(_: auto, mode: Mode, dim: Measurement): !u32;
    fn count(): usize;
    fn isCharacterBox(id: u32): bool;
    fn ordargument(id: u32): &[]u32;
}

export enum FunctionHandler {
    none,
    genfrac,
    genfrac_full,
    infix_genfrac,
    sqrt,
    accent,
    accent_under,
    op_symbol,
    op_name,
    operatorname,
    delimsizing_m,
    delimsizing_left,
    delimsizing_right,
    delimsizing_middle,
    color_switch,
    textcolor,
    colorbox,
    fcolorbox,
    font_arg,
    font_switch,
    text_font,
    sizing,
    styling,
    overline,
    underline,
    horiz_brace,
    x_arrow,
    enclose,
    fbox,
    phantom,
    hphantom,
    vphantom,
    smash,
    lap,
    rule,
    kern,
    raisebox,
    vcenter,
    reflectbox,
    pmb,
    href,
    url,
    html_attr,
    includegraphics,
    verb,
    hbox,
    math_switch,
    mclass,
    mathchoice,
    tag_cmd,
    cr_cmd,
    relax_cmd,
    env_begin,
    env_end,
    not_cmd,
    char_at
}

export class FunctionSpec {
    name: &[]u8,
    handler: FunctionHandler,
    numArgs: u8,
    numOptionalArgs: u8,
    allowedInText: bool,
    allowedInMath: bool,
    allowedInArgument: bool,
    infix: bool,
    primitive: bool,
    param: &[]u8,
    param2: &[]u8,
    flag: bool,
}

export fn lookupFunction(name: &[]u8): FunctionSpec?;
export fn isKnownFunction(name: &[]u8): bool;
export enum EnvKind {
    array_env,
    matrix_env,
    cases_env,
    aligned_env,
    gathered_env,
    equation_env,
    subarray_env,
    cd_env
}

export class EnvironmentSpec {
    name: &[]u8,
    kind: EnvKind,
    numArgs: u8,
    leftDelim: &[]u8,
    rightDelim: &[]u8,
    defaultAlign: u8,
    arraystretch: f64,
    addJot: bool,
    hskipBeforeAndAfter: bool,
    colSeparationType: &[]u8,
    autoTag: bool,
    displayStyle: bool,
    scriptStyle: bool,
}

export fn lookupEnvironment(name: &[]u8): EnvironmentSpec?;
export fn parseColSpecString(allocator: std.mem.Allocator, specStr: &[]u8, outCols: &mut std.ArrayListUnmanaged(ColSpec)): !void;
export fn generateDefaultCols(allocator: std.mem.Allocator, env: EnvironmentSpec, maxCols: usize, outCols: &mut std.ArrayListUnmanaged(ColSpec)): !void;
export fn isValidDelimiter(delim: &[]u8): bool;
export fn isEndOfExpression(text: &[]u8): bool;
export class Parser {
    allocator: std.mem.Allocator,
    settings: Settings,
    mode: Mode,
    gullet: MacroExpander,
    pool: NodePool,
    nextToken: Token?,
    leftrightDepth: usize,
    lastError: ParseErrorInfo?,
    fn init(allocator: std.mem.Allocator, input: &[]u8, settings: Settings): !Parser;
    fn deinit(_: auto);
    fn fail(_: auto, code: ErrorCode, msg: &[]u8, tok: Token?): anyerror;
    fn fetch(_: auto): !Token;
    fn consume(_: auto);
    fn switchMode(_: auto, newMode: Mode);
    fn consumeSpaces(_: auto): !void;
    fn expect(_: auto, expected: &[]u8, doConsume: bool): !void;
    fn parse(_: auto): ![]u32;
    fn parseExpression(_: auto, breakOnInfix: bool, breakOnTokenText: (&[]u8)?): ![]u32;
    fn handleInfixNodes(_: auto, body: &mut std.ArrayListUnmanaged(u32)): ![]u32;
    fn parseAtom(_: auto, breakOnTokenText: (&[]u8)?): !u32;
    fn parseGroup(_: auto, name: &[]u8, breakOnTokenText: (&[]u8)?): !u32;
    fn parseSymbol(_: auto): !u32;
    fn parseColorGroup(_: auto): !&[]u8;
    fn parseSizeGroup(_: auto): !Measurement;
    fn parseStringGroup(_: auto): !&[]u8;
    fn parseOptionalGroup(_: auto, mode: Mode): !u32;
    fn parseOptionalStringGroup(_: auto): !(&[]u8)?;
    fn parseDelimiter(_: auto): !&[]u8;
    fn parseFunction(_: auto, funcTok: Token, spec: FunctionSpec, breakOnTokenText: (&[]u8)?): !u32;
    fn parseEnvironment(_: auto, envName: &[]u8, startTok: Token): !u32;
}

export enum DomNodeKind {
    span,
    anchor,
    img,
    symbol,
    svg,
    path,
    line,
    fragment
}

export class DomAttr {
    name: &[]u8,
    value: &[]u8,
}

export class CssProp {
    name: &[]u8,
    value: &[]u8,
}

export class DomNode {
    kind: DomNodeKind,
    classes: std.ArrayListUnmanaged([]const u8),
    attributes: std.ArrayListUnmanaged(DomAttr),
    styles: std.ArrayListUnmanaged(CssProp),
    children: std.ArrayListUnmanaged(u32),
    height: f64,
    depth: f64,
    width: f64,
    maxFontSize: f64,
    italic: f64,
    skew: f64,
    text: &[]u8,
    href: &[]u8,
    src: &[]u8,
    pathData: &[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasClass(className: &[]u8): bool;
    fn getAttribute(name: &[]u8): (&[]u8)?;
    fn getStyle(name: &[]u8): (&[]u8)?;
}

export class DomPool {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(DomNode),
    ownedStrings: std.ArrayListUnmanaged([]u8),
    fn init(allocator: std.mem.Allocator): DomPool;
    fn deinit(_: auto);
    fn allocNode(_: auto, node: DomNode): !u32;
    fn get(id: u32): &DomNode;
    fn getMut(_: auto, id: u32): &mut DomNode;
    fn dupeString(_: auto, s: &[]u8): !&[]u8;
    fn makeEmStr(_: auto, val: f64): !&[]u8;
    fn addClass(_: auto, id: u32, className: &[]u8): !void;
    fn setAttribute(_: auto, id: u32, name: &[]u8, value: &[]u8): !void;
    fn setStyle(_: auto, id: u32, name: &[]u8, value: &[]u8): !void;
    fn appendChild(_: auto, parentId: u32, childId: u32): !void;
    fn makeSpan(_: auto, classes: &[]&[]u8, children: &[]u32): !u32;
    fn makeAnchor(_: auto, href: &[]u8, classes: &[]&[]u8, children: &[]u32): !u32;
    fn makeImg(_: auto, src: &[]u8, alt: &[]u8): !u32;
    fn makeSymbol(_: auto, text: &[]u8, height: f64, depth: f64, italic: f64, skew: f64, width: f64, classes: &[]&[]u8): !u32;
    fn makeSvg(_: auto, children: &[]u32): !u32;
    fn makePath(_: auto, pathName: &[]u8, pathData: &[]u8): !u32;
    fn makeLine(_: auto): !u32;
    fn makeFragment(_: auto, children: &[]u32): !u32;
    fn sizeElementFromChildren(_: auto, parentId: u32);
    fn toMarkup(id: u32, allocator: std.mem.Allocator): ![]u8;
    fn writeMarkup(id: u32, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn writeClassesStylesAttrs(n: &DomNode, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn toText(id: u32, allocator: std.mem.Allocator): ![]u8;
    fn writeText(id: u32, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export enum MathNodeType {
    math,
    annotation,
    semantics,
    mtext,
    mn,
    mo,
    mi,
    mspace,
    mover,
    munder,
    munderover,
    msup,
    msub,
    msubsup,
    mfrac,
    mroot,
    msqrt,
    mtable,
    mtr,
    mtd,
    mlabeledtr,
    mrow,
    menclose,
    mstyle,
    mpadded,
    mphantom,
    mglyph,
    text_node,
    space_node
}

export class MathAttr {
    name: &[]u8,
    value: &[]u8,
}

export class MathMLNode {
    kind: MathNodeType,
    attributes: std.ArrayListUnmanaged(MathAttr),
    classes: std.ArrayListUnmanaged([]const u8),
    children: std.ArrayListUnmanaged(u32),
    text: &[]u8,
    widthEm: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getAttribute(name: &[]u8): (&[]u8)?;
}

export class MathMLPool {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(MathMLNode),
    ownedStrings: std.ArrayListUnmanaged([]u8),
    fn init(allocator: std.mem.Allocator): MathMLPool;
    fn deinit(_: auto);
    fn allocNode(_: auto, node: MathMLNode): !u32;
    fn get(id: u32): &MathMLNode;
    fn getMut(_: auto, id: u32): &mut MathMLNode;
    fn dupeString(_: auto, s: &[]u8): !&[]u8;
    fn makeNode(_: auto, kind: MathNodeType, children: &[]u32): !u32;
    fn makeText(_: auto, text: &[]u8): !u32;
    fn makeTextElement(_: auto, kind: MathNodeType, text: &[]u8): !u32;
    fn makeSpace(_: auto, widthEm: f64): !u32;
    fn setAttribute(_: auto, id: u32, name: &[]u8, value: &[]u8): !void;
    fn appendChild(_: auto, parentId: u32, childId: u32): !void;
    fn toMarkup(id: u32, allocator: std.mem.Allocator): ![]u8;
    fn writeMarkup(id: u32, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn toText(id: u32, allocator: std.mem.Allocator): ![]u8;
    fn writeText(id: u32, allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class SvgPathEntry {
    name: &[]u8,
    pathData: &[]u8,
}

export fn lookupSvgPath(name: &[]u8): (&[]u8)?;
export fn getStaticSvgPath(name: &[]u8): (&[]u8)?;
export fn sqrtPath(allocator: std.mem.Allocator, sizeName: &[]u8, extraVinculum: f64, viewBoxHeight: f64): ![]u8;
export fn tallDelimPath(allocator: std.mem.Allocator, label: &[]u8, midHeight: f64): ![]u8;
export class StretchyEntry {
    label: &[]u8,
    svgName: &[]u8,
    heightEm: f64,
    viewBoxHeight: u32,
    minWidthEm: f64,
    mathmlChar: &[]u8,
}

export fn lookupStretchy(label: &[]u8): StretchyEntry?;
export fn stretchySvgSpan(dom: &mut DomPool, label: &[]u8, options: Options): !u32;
export fn stretchyMathMLNode(mml: &mut MathMLPool, label: &[]u8): !u32;
export fn encloseSpan(dom: &mut DomPool, label: &[]u8, height: f64, depth: f64): !u32;
export fn delimiterGlyph(delim: &[]u8): &[]u8;
export fn makeSmallDelim(dom: &mut DomPool, delim: &[]u8, style: Style, center: bool, options: Options, mode: Mode, mclass: &[]u8): !u32;
export fn sizedDelim(dom: &mut DomPool, delim: &[]u8, size: u8, options: Options, mode: Mode, mclass: &[]u8): !u32;
export fn leftRightDelim(dom: &mut DomPool, delim: &[]u8, height: f64, depth: f64, options: Options, mode: Mode, mclass: &[]u8): !u32;
export class SqrtImageResult {
    spanId: u32,
    ruleWidth: f64,
    advanceWidth: f64,
}

export fn sqrtImage(dom: &mut DomPool, minHeight: f64, options: Options): !SqrtImageResult;
export enum DelimStackKind {
    stack_never,
    stack_large,
    stack_always
}

export class DelimStackInfo {
    delim: &[]u8,
    kind: DelimStackKind,
    svgLabel: &[]u8,
    topGlyph: &[]u8,
    midGlyph: &[]u8,
    botGlyph: &[]u8,
    repeatGlyph: &[]u8,
    viewBoxWidth: u32,
}

export fn lookupDelimStack(delim: &[]u8): DelimStackInfo?;
export fn makeSvgTallDelim(dom: &mut DomPool, delim: &[]u8, heightTotal: f64, options: Options, mclass: &[]u8): !u32?;
export fn makeStackedDelim(dom: &mut DomPool, delim: &[]u8, heightTotal: f64, options: Options, mode: Mode, mclass: &[]u8): !u32;
export class FontMapEntry {
    command: &[]u8,
    variant: FontVariant,
    fontName: &[]u8,
    cssClass: &[]u8,
}

export fn lookupFontMap(fontCmd: &[]u8): FontMapEntry?;
export fn makeSymbol(dom: &mut DomPool, value: &[]u8, fontName: &[]u8, mode: Mode, options: Options, classes: &[]&[]u8): !u32;
export fn mathsym(dom: &mut DomPool, value: &[]u8, mode: Mode, options: Options, extraClasses: &[]&[]u8): !u32;
export fn makeLineSpan(dom: &mut DomPool, className: &[]u8, options: Options, thickness: f64?): !u32;
export fn makeGlue(dom: &mut DomPool, measurement: Measurement, options: Options): !u32;
export class VListChild {
    domId: u32,
    shift: f64,
    marginLeft: f64,
    marginRight: f64,
}

export fn makeVList(dom: &mut DomPool, children: &[]VListChild): !u32;
export fn applySizingClasses(dom: &mut DomPool, spanId: u32, options: Options, baseOptions: Options): !void;
export fn spacingTextToEm(text: &[]u8): f64;
export fn accentGlyph(label: &[]u8): &[]u8;
export fn getDomType(dom: &mut DomPool, domId: u32): DomType?;
export fn buildExpression(pool: &NodePool, dom: &mut DomPool, expr: &[]u32, options: Options, isRealGroup: bool): ![]u32;
export fn buildGroup(pool: &NodePool, dom: &mut DomPool, nodeId: u32, options: Options, baseOptions: Options): u32 ! AnyErr;
export fn buildHTML(pool: &NodePool, dom: &mut DomPool, tree: &[]u32, options: Options): !u32;
export fn makeRow(mml: &mut MathMLPool, nodes: &[]u32): !u32;
export fn getVariant(options: Options): (&[]u8)?;
export fn buildMathMLExpression(pool: &NodePool, mml: &mut MathMLPool, expr: &[]u32, options: Options): ![]u32;
export fn buildMathMLGroup(pool: &NodePool, mml: &mut MathMLPool, nodeId: u32, options: Options): u32 ! AnyErr;
export fn buildMathML(pool: &NodePool, mml: &mut MathMLPool, tree: &[]u32, texExpression: &[]u8, options: Options, isDisplayMode: bool): !u32;
export fn optionsFromSettings(settings: Settings): Options;
export class BuiltTreeMarkup {
    html: []u8,
    mathml: []u8,
    combined: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildTreeMarkup(allocator: std.mem.Allocator, pool: &NodePool, tree: &[]u32, texExpression: &[]u8, settings: Settings): !BuiltTreeMarkup;
export class ParsedTree {
    allocator: std.mem.Allocator,
    pool: NodePool,
    roots: []u32,
    fn deinit(_: auto);
    fn nodeCount(): usize;
    fn rootCount(): usize;
}

export fn parseTree(allocator: std.mem.Allocator, expression: &[]u8, opts: SettingsOptions): !ParsedTree;
export fn renderToString(allocator: std.mem.Allocator, expression: &[]u8, opts: SettingsOptions): ![]u8;
export fn renderToMathML(allocator: std.mem.Allocator, expression: &[]u8, opts: SettingsOptions): ![]u8;
export fn renderToTree(allocator: std.mem.Allocator, expression: &[]u8, opts: SettingsOptions): !BuiltTreeMarkup;
export enum CdArrowDir {
    right,
    left,
    down,
    up,
    horiz_eq,
    vert_eq,
    empty,
    none
}

export class CdArrowSpec {
    dir: CdArrowDir,
    labelAboveOrLeft: &[]u8,
    labelBelowOrRight: &[]u8,
    consumedBytes: usize,
    fn isHorizontal(): bool;
    fn isVertical(): bool;
    fn stretchyLabel(): &[]u8;
}

export fn parseCdArrow(src: &[]u8, pos: usize): CdArrowSpec;
export class CdCell {
    isArrow: bool,
    arrow: CdArrowSpec,
    text: &[]u8,
}

export class CdRow {
    cells: std.ArrayListUnmanaged(CdCell),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CdDiagram {
    allocator: std.mem.Allocator,
    rows: std.ArrayListUnmanaged(CdRow),
    fn init(allocator: std.mem.Allocator): CdDiagram;
    fn deinit(_: auto);
    fn rowCount(): usize;
    fn maxCols(): usize;
}

export fn parseCdDiagram(allocator: std.mem.Allocator, body: &[]u8): !CdDiagram;
export fn buildCdArrowDom(dom: &mut DomPool, arrow: CdArrowSpec, options: Options): !u32;
export fn buildCdLabelDom(dom: &mut DomPool, side: &[]u8, labelDom: u32, options: Options): !u32;
export fn cdDiagramToParseNode(pool: &mut NodePool, diag: &CdDiagram): !u32;
export enum StrictErrorCode {
    unknownSymbol,
    unicodeTextInMathMode,
    mathVsTextUnits,
    commentAtEnd,
    htmlExtension,
    newLineInDisplayMode,
    unrecognized
}

export class StrictWarning {
    code: StrictErrorCode,
    message: &[]u8,
    position: usize?,
}

export class StrictReporter {
    allocator: std.mem.Allocator,
    mode: StrictMode,
    warnings: std.ArrayListUnmanaged(StrictWarning),
    fn init(allocator: std.mem.Allocator, mode: StrictMode): StrictReporter;
    fn fromSettings(allocator: std.mem.Allocator, settings: Settings): StrictReporter;
    fn deinit(_: auto);
    fn report(_: auto, code: StrictErrorCode, message: &[]u8, position: usize?): !void;
    fn warningCount(): usize;
    fn hasWarnings(): bool;
    fn clear(_: auto);
    fn formatWarnings(allocator: std.mem.Allocator): ![]u8;
}

export fn hasUnterminatedComment(input: &[]u8): bool;
export fn checkUnitStrict(isMathUnitCmd: bool, unit: &[]u8): StrictErrorCode?;
export class SupSubMetrics {
    supShift: f64,
    subShift: f64,
    supKern: f64,
    subKern: f64,
    hasSup: bool,
    hasSub: bool,
}

export fn computeSupSubMetrics(baseHeight: f64, baseDepth: f64, baseItalic: f64, isCharBox: bool, supHeight: f64, supDepth: f64, hasSup: bool, subHeight: f64, subDepth: f64, hasSub: bool, options: Options): SupSubMetrics;
export fn assembleLimitsStack(dom: &mut DomPool, baseDom: u32, supDom: u32, subDom: u32, baseItalic: f64, options: Options): !u32;
export fn assembleSideSupSub(dom: &mut DomPool, supDom: u32, subDom: u32, metrics: SupSubMetrics): !u32;
export class FractionLayout {
    numShift: f64,
    denomShift: f64,
    ruleWidth: f64,
    axisHeight: f64,
    totalHeight: f64,
    totalDepth: f64,
    delimSize: f64,
}

export fn computeFractionLayout(numHeight: f64, numDepth: f64, denomHeight: f64, denomDepth: f64, hasBarLine: bool, explicitBarThickness: f64?, options: Options): FractionLayout;
export class RadicalLayout {
    theta: f64,
    lineClearance: f64,
    minHeight: f64,
    extraVinculum: f64,
    rootRaiseRatio: f64,
    rootLeftKern: f64,
    rootRightKern: f64,
}

export fn computeRadicalLayout(innerHeight: f64, innerDepth: f64, options: Options): RadicalLayout;
export class AccentLayout {
    clearance: f64,
    skewShift: f64,
    accentRaise: f64,
}

export fn computeAccentLayout(baseHeight: f64, baseSkew: f64, baseItalic: f64, isStretchy: bool, isShifty: bool, options: Options): AccentLayout;
export class EncloseLayout {
    padding: f64,
    borderWidth: f64,
    totalHeight: f64,
    totalDepth: f64,
}

export fn computeEncloseLayout(innerHeight: f64, innerDepth: f64, hasBorder: bool, options: Options): EncloseLayout;
export class ArrayRowMetrics {
    arstrutHeight: f64,
    arstrutDepth: f64,
    jot: f64,
    doubleRuleSep: f64,
    arrayRuleWidth: f64,
}

export fn computeArrayMetrics(arraystretch: f64, addJot: bool, options: Options): ArrayRowMetrics;
export class DelimiterPair {
    left: &[]u8,
    right: &[]u8,
    display: bool,
}

export enum SegmentKind {
    text,
    math
}

export class MathSegment {
    kind: SegmentKind,
    data: &[]u8,
    rawData: &[]u8,
    display: bool,
}

export fn findEndOfMath(delimiter: &[]u8, text: &[]u8, startIndex: usize): usize?;
export fn splitWithSingleDelimiter(allocator: std.mem.Allocator, input: &[]MathSegment, delim: DelimiterPair): ![]MathSegment;
export fn splitAtDelimiters(allocator: std.mem.Allocator, text: &[]u8, delimiters: &[]DelimiterPair): ![]MathSegment;
export fn renderMathInText(allocator: std.mem.Allocator, text: &[]u8, delimiters: &[]DelimiterPair, baseOpts: SettingsOptions): ![]u8;
export class AstStats {
    totalNodes: usize,
    maxDepth: usize,
    fracCount: usize,
    sqrtCount: usize,
    supSubCount: usize,
    arrayCount: usize,
    opCount: usize,
    symbolCount: usize,
}

export fn inspectAst(pool: &NodePool, roots: &[]u32): AstStats;
export fn astToTex(allocator: std.mem.Allocator, pool: &NodePool, roots: &[]u32): ![]u8;
export fn validateTex(allocator: std.mem.Allocator, expression: &[]u8, opts: SettingsOptions): bool;
export fn formatChemicalFormula(allocator: std.mem.Allocator, formula: &[]u8): ![]u8;
export class FontFaceInfo {
    name: &[]u8,
    cssFamily: &[]u8,
    weight: &[]u8,
    style: &[]u8,
}

export fn lookupFontFace(fontName: &[]u8): FontFaceInfo?;
export class StylePair {
    prop: &[]u8,
    val: &[]u8,
}

export class CssStyleBuilder {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(StylePair),
    fn init(allocator: std.mem.Allocator): CssStyleBuilder;
    fn deinit(_: auto);
    fn set(_: auto, prop: &[]u8, val: &[]u8): !void;
    fn get(prop: &[]u8): (&[]u8)?;
    fn formatCss(allocator: std.mem.Allocator): ![]u8;
}

export class RgbColor {
    r: u8,
    g: u8,
    b: u8,
    fn toHex(buf: &mut [7]u8): &[]u8;
}

export class NamedColor {
    name: &[]u8,
    hex: &[]u8,
    r: u8,
    g: u8,
    b: u8,
}

export fn lookupNamedColor(name: &[]u8): NamedColor?;
export fn parseHexColor(s: &[]u8): RgbColor?;
export fn isValidColor(s: &[]u8): bool;
export fn parseAnyColor(s: &[]u8): RgbColor?;
export enum OperatorForm {
    prefix,
    infix,
    postfix
}

export class MathMLOperatorSpec {
    glyph: &[]u8,
    form: OperatorForm,
    lspaceMu: u8,
    rspaceMu: u8,
    stretchy: bool,
    symmetric: bool,
    largeop: bool,
    movablelimits: bool,
    fence: bool,
    separator: bool,
    accent: bool,
}

export fn lookupMathMLOperator(glyph: &[]u8): MathMLOperatorSpec?;
export fn isMathMLFence(glyph: &[]u8): bool;
export fn isMathMLStretchy(glyph: &[]u8): bool;
export fn isMathMLLargeOp(glyph: &[]u8): bool;
export fn registerMacroPack(ns: &mut Namespace, pack: &[]UserMacro, global: bool): !void;
export fn registerAmsMacros(ns: &mut Namespace): !void;
export fn registerPhysicsMacros(ns: &mut Namespace): !void;
export fn isValidMacroName(name: &[]u8): bool;
export class MacroInfo {
    name: &[]u8,
    numArgs: usize,
    isValidName: bool,
    hasSelfRef: bool,
}

export fn inspectUserMacro(m: UserMacro): MacroInfo;
export class CopyDelimiters {
    inlineLeft: &[]u8,
    inlineRight: &[]u8,
    displayLeft: &[]u8,
    displayRight: &[]u8,
}

export class ExtractedAnnotation {
    tex: &[]u8,
    isDisplay: bool,
    startOffset: usize,
    endOffset: usize,
}

export fn unescapeHtmlEntities(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn extractFirstTexAnnotation(allocator: std.mem.Allocator, html: &[]u8): !([]u8)?;
export fn findAllTexAnnotations(allocator: std.mem.Allocator, html: &[]u8): ![]ExtractedAnnotation;
export fn katexHtmlToTex(allocator: std.mem.Allocator, html: &[]u8, delims: CopyDelimiters): ![]u8;
export class TokenStats {
    totalTokens: usize,
    controlSequences: usize,
    openBraces: usize,
    closeBraces: usize,
    superscripts: usize,
    subscripts: usize,
    alignments: usize,
    spaces: usize,
    maxBraceDepth: usize,
}

export enum LintSeverity {
    warning,
    err
}

export class LintIssue {
    severity: LintSeverity,
    message: &[]u8,
    position: usize,
}

export fn tokenizeAll(allocator: std.mem.Allocator, input: &[]u8, settings: Settings): ![]Token;
export fn analyzeTokens(allocator: std.mem.Allocator, input: &[]u8): !TokenStats;
export fn lintTex(allocator: std.mem.Allocator, input: &[]u8): ![]LintIssue;
export fn extractControlSequences(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;
export fn hasBalancedBraces(allocator: std.mem.Allocator, input: &[]u8): !bool;
export class TexUnicodePair {
    tex: &[]u8,
    unicode: &[]u8,
}

export fn texCommandToUnicode(cmd: &[]u8): (&[]u8)?;
export fn unicodeToTexCommand(uni: &[]u8): (&[]u8)?;
export fn texToUnicodeText(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
