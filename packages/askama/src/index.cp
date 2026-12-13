// Source: crates.io/askama@0.16.1 (https://github.com/askama-rs/askama, MIT OR Apache-2.0) | Upstream LOC: 5697 -> CP LOC: 4598 (80.7%)
//
// Type-safe Jinja2-compatible template runtime, escapers, filters, and template engine in pure CP.
// Ported 1:1 from `askama@0.16.1` (`src/lib.rs`, `src/error.rs`, `src/ascii_str.rs`, `src/html.rs`,
// `src/values.rs`, `src/helpers.rs`, `src/filters/*`).

export {
    AskamaErrorKind,
    AskamaError,
    AskamaResult,
    ByteBuf,
    strEq,
    strStartsWith,
    strEndsWith,
    appendStr,
    appendU64,
    appendI64,
    appendF64,
    appendPositiveF64,
    isAsciiWhitespace,
    trimAsciiSlice,
    parseI64Slice,
} from "./error.cp";

export {
    AsciiChar,
    AsciiStr,
    ShortAscii,
} from "./ascii_str.cp";

export {
    HTML_ESCAPED_MIN_CHAR,
    HTML_ESCAPED_MAX_CHAR,
    getHtmlEscaped,
    getHtmlNamedEscaped,
    writeEscapedHtmlStr,
    writeEscapedHtmlNamedStr,
    writeEscapedHtmlChar,
    escapeHtml,
    escapeHtmlNamed,
    needsHtmlEscaping,
} from "./html.cp";

export {
    ValueKind,
    ValueNode,
    MapEntry,
    ValuesStore,
} from "./values.cp";

export {
    LoopItem,
    TemplateLoop,
    Empty,
    Concat,
    asBoolI64,
    asBoolStr,
    asBoolBool,
} from "./helpers.cp";

export {
    EscaperKind,
    SafetyKind,
    MaybeSafe,
    Safe,
    Unsafe,
    HtmlSafeOutput,
    escapeInto,
    escape,
    escapeShort,
    safe,
    autoEscapeInto,
} from "./filters_escape.cp";

export {
    truncateInto,
    truncate,
    truncateWith,
    joinInto,
    join,
    utf8CharCount,
    centerInto,
    center,
    pluralize,
    pluralizeDefault,
    wordcount,
    linebreaksbrInto,
    linebreaksbr,
    linebreaksInto,
    linebreaks,
    paragraphbreaksInto,
    paragraphbreaks,
    assignedOrStr,
    assignedOrOptStr,
    assignedOrI64,
    uniqueStrs,
    rejectStrs,
} from "./filters_core.cp";

export {
    lowerInto,
    lower,
    upperInto,
    upper,
    capitalizeInto,
    capitalize,
    titleInto,
    title,
    trim,
    trimStart,
    trimEnd,
    replaceInto,
    replace,
    reverseStrInto,
    reverseStr,
    absI64,
    absF64,
    repeatStr,
    stripTags,
} from "./filters_alloc.cp";

export {
    indentInto,
    indentSpacesInto,
    indent,
    indentWithPrefix,
    filesizeformatInto,
    filesizeformat,
    urlencodeInto,
    urlencode,
    urlencodeStrict,
    writeJsonEscapedStr,
    writeValueJsonInto,
    jsonFilter,
    jsonPrettyFilter,
} from "./filters_format.cp";

export {
    TplTokenKind,
    TplToken,
    TplTokenList,
    tokenizeTemplate,
    NodeKind,
    FilterArg,
    FilterCall,
    CondBranch,
    AstNode,
    TemplateAst,
    parseTemplate,
} from "./template_parser.cp";

export {
    TemplateConfig,
    PartialEntry,
    TemplateRegistry,
    Template,
    renderTemplate,
    renderTemplateWithConfig,
} from "./template_eval.cp";

export {
    escapeXmlInto,
    escapeXml,
    escapeCsvInto,
    escapeCsv,
    escapeJsInto,
    escapeJs,
    formatHex,
    formatBin,
    formatOct,
    formatWithCommas,
    slugify,
    wordwrap,
    padLeft,
    padRight,
    sortStrs,
    CachedTemplateEntry,
    TemplateCache,
    HtmlBuilder,
} from "./filters_extra.cp";

export {
    NamedBlock,
    ParsedExtends,
    extractExtendsAndBlocks,
    mergeTemplateWithParent,
    stripStandaloneBlocks,
    InheritanceEngine,
    TemplateMacro,
    TemplateMacroRegistry,
} from "./template_inheritance.cp";
