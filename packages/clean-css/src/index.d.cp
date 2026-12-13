// Type definitions for CP

export enum TokenKind {
    AtRule,
    AtRuleBlock,
    AtRuleBlockScope,
    Comment,
    NestedBlock,
    NestedBlockScope,
    Property,
    PropertyBlock,
    PropertyName,
    PropertyValue,
    Raw,
    Rule,
    RuleScope,
    Invalid
}

export fn tokenKindName(kind: TokenKind): string;
export class SourceMeta {
    line: usize,
    column: usize,
    source: string,
    fn init(line: usize, column: usize, source: string): SourceMeta;
    fn formatPosition(allocator: std.mem.Allocator): !string;
}

export class CssToken {
    kind: TokenKind,
    value: string,
    owns_value: bool,
    scopes: std.ArrayList(CssToken),
    body: std.ArrayList(CssToken),
    meta: SourceMeta,
    unused: bool,
    is_special_comment: bool,
    is_important: bool,
    dirty: bool,
    fn initLeaf(kind: TokenKind, value: string, meta: SourceMeta): CssToken;
    fn initOwnedLeaf(allocator: std.mem.Allocator, kind: TokenKind, value: string, meta: SourceMeta): !CssToken;
    fn initContainer(kind: TokenKind, meta: SourceMeta): CssToken;
    fn setValue(_: auto, allocator: std.mem.Allocator, new_val: string): !void;
    fn setStaticValue(_: auto, allocator: std.mem.Allocator, new_val: string);
    fn clone(allocator: std.mem.Allocator): !CssToken;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn propertyName(): string;
}

export fn deinitTokenList(allocator: std.mem.Allocator, list: &mut std.ArrayList(CssToken));
export fn cloneTokenList(allocator: std.mem.Allocator, src: &[]CssToken): !std.ArrayList(CssToken);
export enum HackKind {
    None,
    Asterisk,
    Backslash,
    Bang,
    Underscore
}

export fn isWhitespaceByte(b: u8): bool;
export fn isNewLineByte(b: u8): bool;
export fn hasProtocol(uri: string): bool;
export fn isHttpResource(uri: string): bool;
export fn isHttpsResource(uri: string): bool;
export fn isRemoteResource(uri: string): bool;
export fn isDataUriResource(uri: string): bool;
export fn isImportRule(value: string): bool;
export fn matchDataUri(uri: string): bool;
export fn naturalCompare(a: string, b: string): i32;
export fn standardCompare(a: string, b: string): i32;
export fn splitRespectingQuotes(allocator: std.mem.Allocator, value: string, separator: u8, include_separator: bool, open_level_char: u8, close_level_char: u8): !std.ArrayList(string);
export fn splitTopLevel(allocator: std.mem.Allocator, value: string, separator: u8): !std.ArrayList(string);
export fn splitWhitespaceTopLevel(allocator: std.mem.Allocator, value: string): !std.ArrayList(string);
export fn joinStrings(allocator: std.mem.Allocator, parts: &[]string, sep: string): !string;
export fn parseFloatStrict(s: string): f64?;
export fn formatFloatPrecision(allocator: std.mem.Allocator, val: f64, precision: i32): !string;
export fn stripQuotes(s: string): string;
export fn extractVendorPrefix(s: string): string;
export fn hasVendorPrefix(s: string): bool;
export fn stripVendorPrefix(s: string): string;
export class CompatibilityColors {
    hex_alpha: bool,
    opacity: bool,
}

export class CompatibilityCustomUnits {
    rpx: bool,
}

export class CompatibilityProperties {
    background_clip_merging: bool,
    background_origin_merging: bool,
    background_size_merging: bool,
    colors: bool,
    ie_bang_hack: bool,
    ie_filters: bool,
    ie_prefix_hack: bool,
    ie_suffix_hack: bool,
    merging: bool,
    shorter_length_units: bool,
    space_after_closing_brace: bool,
    url_quotes: bool,
    zero_units: bool,
}

export class CompatibilitySelectors {
    adjacent_space: bool,
    ie7_hack: bool,
    mergeable_pseudo_classes: &[]string,
    mergeable_pseudo_elements: &[]string,
    merge_limit: usize,
    multiple_pseudo_merging: bool,
}

export class CompatibilityUnits {
    ch: bool,
    inch: bool,
    pc: bool,
    pt: bool,
    rem: bool,
    vh: bool,
    vm: bool,
    vmax: bool,
    vmin: bool,
    vw: bool,
}

export class Compatibility {
    colors: CompatibilityColors,
    custom_units: CompatibilityCustomUnits,
    properties: CompatibilityProperties,
    selectors: CompatibilitySelectors,
    units: CompatibilityUnits,
    fn defaultCompat(): Compatibility;
    fn ie11(): Compatibility;
    fn ie10(): Compatibility;
    fn ie9(): Compatibility;
    fn ie8(): Compatibility;
    fn ie7(): Compatibility;
    fn fromString(spec: string): Compatibility;
    fn applyFlag(_: auto, flag: string, enable: bool);
    fn isUnitSupported(unit: string): bool;
}

export class FormatBreaks {
    after_at_rule: bool,
    after_block_begins: bool,
    after_block_ends: bool,
    after_comment: bool,
    after_property: bool,
    after_rule_begins: bool,
    after_rule_ends: bool,
    before_block_ends: bool,
    between_selectors: bool,
    fn all(v: bool): FormatBreaks;
}

export class FormatSpaces {
    around_selector_relation: bool,
    before_block_begins: bool,
    before_value: bool,
    fn all(v: bool): FormatSpaces;
}

export class FormatOptions {
    enabled: bool,
    breaks: FormatBreaks,
    break_with: string,
    indent_by: usize,
    indent_with: u8,
    spaces: FormatSpaces,
    wrap_at: usize,
    semicolon_after_last_property: bool,
    fn minified(): FormatOptions;
    fn beautify(): FormatOptions;
    fn keepBreaks(): FormatOptions;
    fn fromString(spec: string): FormatOptions;
    fn parseBreakPairs(_: auto, val: string);
    fn parseSpacePairs(_: auto, val: string);
}

export class RoundingPrecision {
    default_precision: i32,
    px: i32,
    em: i32,
    rem: i32,
    pct: i32,
    vh: i32,
    vw: i32,
    vmin: i32,
    vmax: i32,
    cm: i32,
    mm: i32,
    inch: i32,
    pt: i32,
    pc: i32,
    ex: i32,
    ch: i32,
    s: i32,
    ms: i32,
    deg: i32,
    rad: i32,
    grad: i32,
    turn: i32,
    fn disabled(): RoundingPrecision;
    fn all(p: i32): RoundingPrecision;
    fn fromString(spec: string): RoundingPrecision;
    fn setUnit(_: auto, unit: string, p: i32);
    fn forUnit(unit: string): i32;
    fn isEnabled(): bool;
}

export enum SelectorsSortingMethod {
    Standard,
    Natural,
    None
}

export enum SpecialCommentsMode {
    All,
    FirstOnly,
    None
}

export class Level1Options {
    enabled: bool,
    cleanup_charsets: bool,
    normalize_urls: bool,
    optimize_background: bool,
    optimize_border_radius: bool,
    optimize_filter: bool,
    optimize_font_weight: bool,
    optimize_outline: bool,
    remove_empty: bool,
    remove_negative_paddings: bool,
    remove_quotes: bool,
    remove_whitespace: bool,
    replace_multiple_zeros: bool,
    replace_time_units: bool,
    replace_zero_units: bool,
    rounding_precision: RoundingPrecision,
    selectors_sorting_method: SelectorsSortingMethod,
    special_comments: SpecialCommentsMode,
    tidy_at_rules: bool,
    tidy_block_scopes: bool,
    tidy_selectors: bool,
    fn defaultEnabled(): Level1Options;
    fn disabled(): Level1Options;
    fn all(v: bool): Level1Options;
}

export class Level2Options {
    enabled: bool,
    merge_adjacent_rules: bool,
    merge_into_shorthands: bool,
    merge_media: bool,
    merge_non_adjacent_rules: bool,
    merge_semantically: bool,
    override_properties: bool,
    remove_empty: bool,
    reduce_non_adjacent_rules: bool,
    remove_duplicate_font_rules: bool,
    remove_duplicate_media_blocks: bool,
    remove_duplicate_rules: bool,
    remove_unused_at_rules: bool,
    restructure_rules: bool,
    skip_properties: &[]string,
    fn defaultEnabled(): Level2Options;
    fn disabled(): Level2Options;
    fn all(v: bool): Level2Options;
    fn isSkipped(prop_name: string): bool;
}

export class OptimizationLevels {
    level1: Level1Options,
    level2: Level2Options,
    fn preset0(): OptimizationLevels;
    fn preset1(): OptimizationLevels;
    fn preset2(): OptimizationLevels;
}

export enum InlinePolicy {
    Local,
    Remote,
    All,
    None
}

export class CleanCssOptions {
    compatibility: Compatibility,
    format: FormatOptions,
    level: OptimizationLevels,
    inline_policy: InlinePolicy,
    inline_timeout_ms: u64,
    rebase: bool,
    rebase_to: string,
    explicit_rebase_to: bool,
    source_map: bool,
    source_map_inline_sources: bool,
    fn defaults(): CleanCssOptions;
    fn withLevel(lvl: u8): CleanCssOptions;
    fn withBeautify(): CleanCssOptions;
}

export class MinifyStats {
    original_size: usize,
    minified_size: usize,
    time_spent_ms: i64,
    efficiency: f64,
}

export class MinifyOutput {
    styles: string,
    source_map: string,
    stats: MinifyStats,
    errors: std.ArrayList(string),
    warnings: std.ArrayList(string),
    inlined_stylesheets: std.ArrayList(string),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CleanCssContext {
    options: CleanCssOptions,
    errors: std.ArrayList(string),
    warnings: std.ArrayList(string),
    inlined_stylesheets: std.ArrayList(string),
    source: string,
    original_size: usize,
    special_comment_seen: bool,
    fn init(options: CleanCssOptions): CleanCssContext;
    fn addWarning(_: auto, allocator: std.mem.Allocator, msg: string): !void;
    fn addError(_: auto, allocator: std.mem.Allocator, msg: string): !void;
    fn addInlined(_: auto, allocator: std.mem.Allocator, path: string): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isStandaloneAtRule(text: string): bool;
export fn isNestedBlockRule(text: string): bool;
export fn isPageMarginBox(text: string): bool;
export fn isAtRuleBlock(text: string): bool;
export fn extractAtRuleKeyword(text: string): string;
export class TokenizerCursor {
    source: string,
    source_name: string,
    index: usize,
    line: usize,
    column: usize,
    fn init(source: string, source_name: string): TokenizerCursor;
    fn eof(): bool;
    fn peek(): u8;
    fn peekAt(offset: usize): u8;
    fn meta(): SourceMeta;
    fn advance(_: auto): u8;
    fn skipWhitespace(_: auto);
}

export fn tokenize(allocator: std.mem.Allocator, source: string, context: &mut CleanCssContext): !std.ArrayList(CssToken);
export class RebaseConfig {
    from_base: string,
    to_base: string,
    absolute: bool,
}

export class ImportSpec {
    uri: string,
    media_query: string,
}

export fn extractImportUrlAndMedia(at_rule: string): ImportSpec;
export fn restoreImport(allocator: std.mem.Allocator, uri: string, media_query: string): !string;
export fn normalizePath(allocator: std.mem.Allocator, raw_path: string): !string;
export fn isAbsolutePath(uri: string): bool;
export fn joinPosixPath(allocator: std.mem.Allocator, base: string, rel: string): !string;
export fn cleanPosixPath(allocator: std.mem.Allocator, path: string): !string;
export fn relativePosixPath(allocator: std.mem.Allocator, from_dir: string, to_path: string): !string;
export fn rebaseUri(allocator: std.mem.Allocator, uri: string, cfg: RebaseConfig): !string;
export fn rewriteUrl(allocator: std.mem.Allocator, original_url: string, cfg: RebaseConfig, path_only: bool): !string;
export fn rebaseTokens(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken), rebase_all: bool, cfg: RebaseConfig): !void;
export fn isAllowedResource(uri: string, policy: InlinePolicy): bool;
export class SourceMapEntry {
    source_name: string,
    raw_map: string,
}

export class InputSourceMapTracker {
    entries: std.ArrayList(SourceMapEntry),
    fn init(): InputSourceMapTracker;
    fn track(_: auto, allocator: std.mem.Allocator, source_name: string, raw_map: string): !void;
    fn isTracking(source_name: string): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn readSources(allocator: std.mem.Allocator, input: string, context: &mut CleanCssContext): !std.ArrayList(CssToken);
export fn readSourcesMultiple(allocator: std.mem.Allocator, inputs: &[]string, context: &mut CleanCssContext): !std.ArrayList(CssToken);
export class Validator {
    compatibility: Compatibility,
    fn init(compat: Compatibility): Validator;
    fn isGlobal(value: string): bool;
    fn isKeyword(prop_group: string, value: string): bool;
    fn isUrl(value: string): bool;
    fn isVariable(value: string): bool;
    fn isDynamicUnit(value: string): bool;
    fn isFunction(value: string): bool;
    fn isPrefixed(value: string): bool;
    fn isIdentifier(value: string): bool;
    fn isQuotedText(value: string): bool;
    fn isHexColor(value: string): bool;
    fn isRgbColor(value: string): bool;
    fn isHslColor(value: string): bool;
    fn isColorFunction(value: string): bool;
    fn isNamedColor(value: string): bool;
    fn isColor(value: string): bool;
    fn isImage(value: string): bool;
    fn isNumber(value: string): bool;
    fn isPositiveNumber(value: string): bool;
    fn isInteger(value: string): bool;
    fn isZero(value: string): bool;
    fn isUnit(value: string): bool;
    fn isUnitWithoutGlobal(value: string): bool;
    fn isTime(value: string): bool;
    fn isAngle(value: string): bool;
    fn isTimingFunction(value: string): bool;
    fn isWidth(value: string): bool;
    fn isBorderWidth(value: string): bool;
    fn isStyle(value: string): bool;
    fn isZIndex(value: string): bool;
    fn isBackgroundAttachment(value: string): bool;
    fn isBackgroundClip(value: string): bool;
    fn isBackgroundOrigin(value: string): bool;
    fn isBackgroundPosition(value: string): bool;
    fn isBackgroundRepeat(value: string): bool;
    fn isBackgroundSize(value: string): bool;
    fn isFontSize(value: string): bool;
    fn isFontStretch(value: string): bool;
    fn isFontStyle(value: string): bool;
    fn isFontVariant(value: string): bool;
    fn isFontWeight(value: string): bool;
    fn isLineHeight(value: string): bool;
    fn isListStylePosition(value: string): bool;
    fn isListStyleType(value: string): bool;
    fn isAnimationDirection(value: string): bool;
    fn isAnimationFillMode(value: string): bool;
    fn isAnimationIterationCount(value: string): bool;
    fn isAnimationPlayState(value: string): bool;
    fn isAnimationName(value: string): bool;
    fn isTransitionProperty(value: string): bool;
    fn isOutlineColor(value: string): bool;
    fn isUnusedPercentage(value: string): bool;
    fn isHack(value: string): bool;
    fn areSameFunction(a: string, b: string): bool;
}

export class NumericParts {
    valid: bool,
    is_pure_number: bool,
    num_str: string,
    unit_str: string,
}

export fn parseNumericPart(value: string): NumericParts;
export fn isKnownNamedColor(name: string): bool;
export enum BreakUpStrategy {
    None,
    Animation,
    Background,
    Border,
    BorderRadius,
    FourValues,
    Font,
    ListStyle,
    Multiplex,
    Outline,
    Transition,
    TwoValues
}

export enum RestoreStrategy {
    None,
    Animation,
    Background,
    BorderRadius,
    FourValues,
    Font,
    Multiplex,
    WithoutDefaults,
    TwoValues
}

export enum OverrideStrategy {
    Always,
    Color,
    Image,
    Property,
    SameFunctionOrValue,
    SameValue,
    Style,
    TextShadow,
    Time,
    Unit,
    UnitOrKeyword,
    Unused,
    ZIndex,
    AnimationDirection,
    AnimationFillMode,
    AnimationIterationCount,
    AnimationName,
    AnimationPlayState,
    TimingFunction,
    BackgroundAttachment,
    BackgroundClip,
    BackgroundOrigin,
    BackgroundPosition,
    BackgroundRepeat,
    BackgroundSize,
    FontStretch,
    FontStyle,
    FontVariant,
    FontWeight,
    LineHeight,
    ListStylePosition,
    ListStyleType,
    OutlineColor
}

export class PropertyDescriptor {
    name: string,
    components: &[]string,
    default_value: string,
    can_override: OverrideStrategy,
    break_up: BreakUpStrategy,
    restore: RestoreStrategy,
    shorthand: bool,
    double_values: bool,
    shortest_value: string,
    keep_unless_default: string,
    vendor_prefixes: &[]string,
}

export fn lookupPropertyConfig(raw_name: string): PropertyDescriptor?;
export fn isShorthandProperty(name: string): bool;
export fn findParentShorthand(component_name: string): string?;
export fn isUnderstandable(validator: Validator, val1: string, val2: string, index: usize, is_shorthand: bool): bool;
export class WrappedProperty {
    name: string,
    owns_name: bool,
    values: std.ArrayList(string),
    components: std.ArrayList(WrappedProperty),
    important: bool,
    dirty: bool,
    shorthand: bool,
    unused: bool,
    multiplex: bool,
    hack: HackKind,
    token_index: usize,
    meta: SourceMeta,
    fn init(allocator: std.mem.Allocator, name: string, meta: SourceMeta): !WrappedProperty;
    fn addValue(_: auto, allocator: std.mem.Allocator, val: string): !void;
    fn setSingleValue(_: auto, allocator: std.mem.Allocator, val: string): !void;
    fn hasVariable(): bool;
    fn isCustomProperty(): bool;
    fn clone(allocator: std.mem.Allocator): !WrappedProperty;
    fn cloneShallow(allocator: std.mem.Allocator): !WrappedProperty;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn deinitWrappedList(allocator: std.mem.Allocator, list: &mut std.ArrayList(WrappedProperty));
export fn wrapForOptimizing(allocator: std.mem.Allocator, tokens: &[]CssToken, include_hacks: bool): !std.ArrayList(WrappedProperty);
export fn wrapSingle(allocator: std.mem.Allocator, tok: CssToken, token_index: usize, include_hacks: bool): !WrappedProperty;
export fn restoreFromOptimizing(allocator: std.mem.Allocator, wrapped: &[]WrappedProperty, out_tokens: &mut std.ArrayList(CssToken)): !void;
export fn canOverrideValue(validator: Validator, strategy: OverrideStrategy, val1: string, val2: string): bool;
export fn breakUpShorthand(allocator: std.mem.Allocator, prop: &mut WrappedProperty, validator: Validator): !bool;
export fn restoreShorthandValues(allocator: std.mem.Allocator, prop: &mut WrappedProperty): !bool;
export class ColorNameHex {
    name: string,
    hex: string,
}

export fn shortenRgbChannels(allocator: std.mem.Allocator, r_raw: i32, g_raw: i32, b_raw: i32): !string;
export fn shortenHslChannels(allocator: std.mem.Allocator, h_deg: f64, s_pct: f64, l_pct: f64): !string;
export fn shortenHexAtom(allocator: std.mem.Allocator, value: string): !string;
export fn optimizeColorValue(allocator: std.mem.Allocator, prop_name: string, value: string, options: CleanCssOptions): !string;
export fn optimizeWhitespaceValue(allocator: std.mem.Allocator, value: string, options: CleanCssOptions): !string;
export fn optimizeFractionValue(allocator: std.mem.Allocator, value: string): !string;
export fn optimizePrecisionValue(allocator: std.mem.Allocator, value: string, rp: RoundingPrecision): !string;
export fn optimizeZeroValue(allocator: std.mem.Allocator, prop_name: string, value: string, options: CleanCssOptions): !string;
export fn optimizeTimeValue(allocator: std.mem.Allocator, value: string, options: CleanCssOptions): !string;
export fn optimizeDegreesValue(allocator: std.mem.Allocator, value: string): !string;
export fn optimizeShorterLengthUnit(allocator: std.mem.Allocator, value: string, options: CleanCssOptions): !string;
export fn optimizeUrlValue(allocator: std.mem.Allocator, value: string, options: CleanCssOptions): !string;
export fn optimizeTextQuotesValue(allocator: std.mem.Allocator, prop_name: string, value: string, options: CleanCssOptions): !string;
export fn optimizeSingleValue(allocator: std.mem.Allocator, prop_name: string, raw_value: string, options: CleanCssOptions): !string;
export fn optimizeLevel1Property(allocator: std.mem.Allocator, prop: &mut WrappedProperty, options: CleanCssOptions): !void;
export fn collapseFourValuesInPlace(allocator: std.mem.Allocator, values: &mut std.ArrayList(string)): !void;
export fn level0Optimize(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken), context: &mut CleanCssContext): !void;
export fn level1Optimize(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken), context: &mut CleanCssContext): !void;
export fn compactUnusedTokens(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken));
export fn tidyAtRule(allocator: std.mem.Allocator, value: string): !string;
export fn tidyBlockScope(allocator: std.mem.Allocator, value: string, options: CleanCssOptions): !string;
export fn tidyRuleScopes(allocator: std.mem.Allocator, scopes: &mut std.ArrayList(CssToken), options: CleanCssOptions): !void;
export fn tidySingleSelector(allocator: std.mem.Allocator, raw: string, options: CleanCssOptions): !string;
export fn sortRuleScopes(scopes: &mut std.ArrayList(CssToken), method: SelectorsSortingMethod);
export fn hasInherit(prop: WrappedProperty): bool;
export fn hasUnset(prop: WrappedProperty): bool;
export fn hasSameValues(a: WrappedProperty, b: WrappedProperty): bool;
export fn isComponentOf(shorthand_name: string, candidate_name: string, deep: bool): bool;
export fn isMergeableShorthand(prop: WrappedProperty, options: CleanCssOptions): bool;
export fn overridesNonComponentShorthand(prop_name: string, other_name: string): bool;
export fn populateComponents(allocator: std.mem.Allocator, properties: &mut std.ArrayList(WrappedProperty), validator: Validator, options: CleanCssOptions): !void;
export fn overrideProperties(allocator: std.mem.Allocator, properties: &mut std.ArrayList(WrappedProperty), validator: Validator, options: CleanCssOptions): !void;
export fn mergeIntoShorthands(allocator: std.mem.Allocator, properties: &mut std.ArrayList(WrappedProperty), validator: Validator, options: CleanCssOptions): !void;
export fn optimizeLevel2Properties(allocator: std.mem.Allocator, body: &mut std.ArrayList(CssToken), context: &mut CleanCssContext, validator: Validator): !void;
export class Specificity {
    ids: u32,
    classes: u32,
    elements: u32,
    fn eq(other: Specificity): bool;
    fn cmp(other: Specificity): i32;
}

export fn calculateSpecificity(selector: string): Specificity;
export fn specificitiesOverlap(scopes1: &[]CssToken, scopes2: &[]CssToken): bool;
export fn rulesOverlap(scopes1: &[]CssToken, scopes2: &[]CssToken): bool;
export fn isMergeableSelector(selector: string, compat: CompatibilitySelectors): bool;
export fn areScopesMergeable(scopes: &[]CssToken, compat: CompatibilitySelectors): bool;
export fn propertiesConflict(name1: string, name2: string): bool;
export fn canReorderRules(rule1: CssToken, rule2: CssToken): bool;
export fn mergeAdjacentRules(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken), context: &mut CleanCssContext, validator: Validator): !bool;
export fn removeDuplicateRules(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken)): !bool;
export fn mergeNonAdjacentBySelector(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken), context: &mut CleanCssContext, validator: Validator): !bool;
export fn mergeNonAdjacentByBody(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken), context: &mut CleanCssContext): !bool;
export fn reduceNonAdjacentRules(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken)): !bool;
export fn mergeMediaQueries(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken)): !bool;
export fn removeDuplicateFontAtRules(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken)): !bool;
export fn removeDuplicateMediaQueries(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken)): !bool;
export fn removeUnusedAtRules(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken)): !bool;
export fn level2Optimize(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken), context: &mut CleanCssContext, is_top_level: bool): !void;
export fn tidyRuleDuplicates(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken)): !bool;
export fn restoreWithComponents(allocator: std.mem.Allocator, prop: &mut WrappedProperty): !bool;
export fn propertySignature(allocator: std.mem.Allocator, prop: CssToken): !string;
export fn restructureRules(allocator: std.mem.Allocator, tokens: &mut std.ArrayList(CssToken), context: &mut CleanCssContext): !bool;
export class PluginDescriptor {
    name: string,
    level1_value: bool,
    level1_property: bool,
    level2_block: bool,
}

export class PluginRegistry {
    plugins: std.ArrayList(PluginDescriptor),
    fn init(): PluginRegistry;
    fn register(_: auto, allocator: std.mem.Allocator, plugin: PluginDescriptor): !void;
    fn count(): usize;
    fn hasLevel1Plugins(): bool;
    fn hasLevel2Plugins(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn encodeVlqValue(allocator: std.mem.Allocator, value: i64, out: &mut std.ArrayList(u8)): !void;
export class VlqDecodeResult {
    value: i64,
    next_pos: usize,
    valid: bool,
}

export fn decodeVlqValue(input: string, start: usize): VlqDecodeResult;
export class SourceMapping {
    gen_line: i64,
    gen_col: i64,
    src_idx: i64,
    orig_line: i64,
    orig_col: i64,
}

export class SourceMapBuilder {
    mappings: std.ArrayList(SourceMapping),
    fn init(): SourceMapBuilder;
    fn addMapping(_: auto, allocator: std.mem.Allocator, m: SourceMapping): !void;
    fn encodeMappings(allocator: std.mem.Allocator): !string;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BatchInput {
    key: string,
    styles: string,
}

export class BatchOutputEntry {
    key: string,
    output: MinifyOutput,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BatchOutput {
    entries: std.ArrayList(BatchOutputEntry),
    fn init(): BatchOutput;
    fn get(key: string): MinifyOutput?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WriterState {
    out: std.ArrayList(u8),
    indent_level: usize,
    line_len: usize,
    format: FormatOptions,
    space_after_closing_brace: bool,
    fn init(context: CleanCssContext): WriterState;
    fn writeSlice(_: auto, allocator: std.mem.Allocator, s: string): !void;
    fn writeByte(_: auto, allocator: std.mem.Allocator, ch: u8): !void;
    fn writeBreak(_: auto, allocator: std.mem.Allocator): !void;
    fn writeIndent(_: auto, allocator: std.mem.Allocator): !void;
    fn maybeWrap(_: auto, allocator: std.mem.Allocator): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn serializeStyles(allocator: std.mem.Allocator, tokens: &[]CssToken, context: CleanCssContext): !string;
export fn serializeSourceMap(allocator: std.mem.Allocator, source_name: string, styles: string, include_content: bool, original_content: string): !string;
export class CleanCSS {
    options: CleanCssOptions,
    fn init(options: CleanCssOptions): CleanCSS;
    fn initDefault(): CleanCSS;
    fn initLevel(lvl: u8): CleanCSS;
    fn minify(allocator: std.mem.Allocator, input: string): !MinifyOutput;
    fn minifyMultiple(allocator: std.mem.Allocator, inputs: &[]string): !MinifyOutput;
    fn minifyBatch(allocator: std.mem.Allocator, items: &[]BatchInput): !BatchOutput;
}

export fn minifyCss(allocator: std.mem.Allocator, input: string, options: CleanCssOptions): !MinifyOutput;
