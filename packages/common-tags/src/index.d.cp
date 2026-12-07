// Type definitions for CP

export enum SubstitutionKind {
    str,
    list,
    int,
    float,
    boolean,
    nan,
    null_val
}

export class Substitution {
    kind: SubstitutionKind,
    str_val: &[]u8,
    list_val: &[]&[]u8,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    fn fromStr(s: &[]u8): Substitution;
    fn fromList(items: &[]&[]u8): Substitution;
    fn fromInt(v: i64): Substitution;
    fn fromFloat(v: f64): Substitution;
    fn fromBool(v: bool): Substitution;
    fn fromNull(): Substitution;
    fn fromNaN(): Substitution;
    fn isPrinting(): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class InlineArrayOptions {
    separator: &[]u8,
    conjunction: &[]u8,
    serial: bool,
}

export enum ResultPatternKind {
    literal,
    newline_ws_collapse,
    all_ws_collapse,
    newline_leading_ws
}

export enum TransformerKind {
    trim_result,
    strip_indent,
    replace_result,
    replace_substitution,
    replace_string,
    inline_array,
    split_string,
    remove_non_printing,
    custom
}

export class Transformer {
    kind: TransformerKind,
    side: &[]u8,
    indent_type: &[]u8,
    replace_what: (&[]u8)?,
    replace_with: (&[]u8)?,
    pattern_kind: ResultPatternKind,
    inline_opts: InlineArrayOptions,
    split_by: (&[]u8)?,
    on_string_fn: (&(std.mem.Allocator, &[]u8) => []u8 ! AnyErr)?,
    on_substitution_fn: (&(std.mem.Allocator, Substitution, &[]u8) => Substitution ! AnyErr)?,
    on_end_result_fn: (&(std.mem.Allocator, &[]u8) => []u8 ! AnyErr)?,
    fn custom(on_string_fn: (&(std.mem.Allocator, &[]u8) => []u8 ! AnyErr)?, on_substitution_fn: (&(std.mem.Allocator, Substitution, &[]u8) => Substitution ! AnyErr)?, on_end_result_fn: (&(std.mem.Allocator, &[]u8) => []u8 ! AnyErr)?): Transformer;
    fn applyOnString(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
    fn applyOnSubstitution(allocator: std.mem.Allocator, substitution: Substitution, result_so_far: &[]u8): !Substitution;
    fn applyOnEndResult(allocator: std.mem.Allocator, end_result: &[]u8): ![]u8;
}

export fn isWhitespace(ch: u8): bool;
export fn isHorizontalWhitespace(ch: u8): bool;
export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;
export fn replaceAllLiteral(allocator: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, replacement: &[]u8): ![]u8;
export fn splitBySlice(allocator: std.mem.Allocator, input: &[]u8, delim: &[]u8): ![]&[]u8;
export fn replaceNewlineWsCollapse(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;
export fn replaceAllWsCollapse(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;
export fn replaceNewlineLeadingWs(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;
export fn applyTrimResult(allocator: std.mem.Allocator, end_result: &[]u8, side: &[]u8): ![]u8;
export fn applyStripIndent(allocator: std.mem.Allocator, end_result: &[]u8, indent_type: &[]u8): ![]u8;
export fn matchTrailingIndent(result_so_far: &[]u8): (&[]u8)?;
export fn applyInlineArray(allocator: std.mem.Allocator, items: &[]&[]u8, result_so_far: &[]u8, opts: InlineArrayOptions): ![]u8;
export class TemplateTag {
    transformers: &[]Transformer,
    fn init(transformers: &[]Transformer): TemplateTag;
    fn transformString(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
    fn transformSubstitution(allocator: std.mem.Allocator, substitution: Substitution, result_so_far: &[]u8): !Substitution;
    fn transformEndResult(allocator: std.mem.Allocator, end_result: &[]u8): ![]u8;
    fn tagString(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
    fn interimTag(allocator: std.mem.Allocator, previous_tag: TemplateTag, template: &[]&[]u8, substitutions: &[]Substitution): ![]u8;
    fn tag(allocator: std.mem.Allocator, strings: &[]&[]u8, expressions: &[]Substitution): ![]u8;
}

export fn trimResultTransformer(side: &[]u8): Transformer;
export fn stripIndentTransformer(indent_type: &[]u8): Transformer;
export fn replaceResultTransformer(replace_what: (&[]u8)?, replace_with: (&[]u8)?): Transformer;
export fn replaceResultPatternTransformer(pattern_kind: ResultPatternKind, replace_with: &[]u8): Transformer;
export fn replaceSubstitutionTransformer(replace_what: (&[]u8)?, replace_with: (&[]u8)?): Transformer;
export fn replaceStringTransformer(replace_what: (&[]u8)?, replace_with: (&[]u8)?): Transformer;
export fn inlineArrayTransformer(opts: InlineArrayOptions): Transformer;
export fn splitStringTransformer(split_by: (&[]u8)?): Transformer;
export fn removeNonPrintingValuesTransformer(): Transformer;
export fn commaListsTag(): TemplateTag;
export fn commaLists(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn commaListsAndTag(): TemplateTag;
export fn commaListsAnd(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn commaListsOrTag(): TemplateTag;
export fn commaListsOr(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn htmlTag(): TemplateTag;
export fn html(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn codeBlockTag(): TemplateTag;
export fn codeBlock(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn sourceTag(): TemplateTag;
export fn source(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn safeHtmlTag(): TemplateTag;
export fn safeHtml(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn oneLineTag(): TemplateTag;
export fn oneLine(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn oneLineTrimTag(): TemplateTag;
export fn oneLineTrim(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn oneLineCommaListsTag(): TemplateTag;
export fn oneLineCommaLists(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn oneLineCommaListsAndTag(): TemplateTag;
export fn oneLineCommaListsAnd(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn oneLineCommaListsOrTag(): TemplateTag;
export fn oneLineCommaListsOr(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn inlineListsTag(): TemplateTag;
export fn inlineLists(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn oneLineInlineListsTag(): TemplateTag;
export fn oneLineInlineLists(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn stripIndentTag(): TemplateTag;
export fn stripIndent(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
export fn stripIndentsTag(): TemplateTag;
export fn stripIndents(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;
