// Source: crates.io/dom_query@0.30.0 (https://github.com/niklak/dom_query, MIT) | Upstream LOC: 10518 -> CP LOC: 8479 (80.6%)
// HTML DOM parsing, tree manipulation, CSS selector querying, MiniSelector, validation,
// HTML serialization, and HTML-to-Markdown conversion.

export {
    Attr,
    isHtmlWhitespace,
    trimHtmlWhitespace,
    allocAsciiLower,
    containsStr,
    startsWithStr,
    endsWithStr,
    equalsStr,
    containsWhitespaceToken,
    escapeHtmlText,
    escapeHtmlAttr,
    lookupNamedEntity,
    decodeHtmlEntities,
    isVoidTag,
    isRawTextTag,
    isBlockTag,
} from "./entities.cp";

export {
    NodeId,
    NodeKind,
    Namespace,
    Element,
    NodeData,
    TreeNode,
} from "./node_data.cp";

export {
    ValidationErrorKind,
    ValidationError,
    Tree,
} from "./tree.cp";

export {
    parentOf,
    parentElementOf,
    firstElementChild,
    lastElementChild,
    prevElementSibling,
    nextElementSibling,
    collectAncestors,
    collectChildren,
    collectDescendants,
    collectPrevSiblings,
    collectNextSiblings,
    elementIndexFromStart,
    elementIndexFromEnd,
    elementIndexOfTypeFromStart,
    elementIndexOfTypeFromEnd,
    isDescendantOf,
    isEmptyNode,
    nodeDepth,
} from "./traversal.cp";

export {
    serializeOuterHtml,
    serializeInnerHtml,
    extractText,
    extractImmediateText,
    formatText,
} from "./text_formatting.cp";

export {
    QuirksMode,
    ParseResult,
    parseHtmlDocument,
    parseHtmlFragment,
} from "./html_parser.cp";

export {
    Combinator,
    AttrOperator,
    PseudoKind,
    SimpleSelectorKind,
    NthExpr,
    SimpleSelector,
    CompoundSelector,
    ComplexSegment,
    ComplexSelector,
    SelectorList,
    parseSelectorList,
    parseNthExpr,
} from "./selector_parser.cp";

export {
    Matcher,
    matchSelectorList,
    matchesSelector,
} from "./matcher.cp";

export {
    MiniCombinator,
    MiniExtensionKind,
    MiniSelectorPart,
    MiniSelector,
} from "./mini_selector.cp";

export {
    HeadingStyle,
    BulletMarker,
    CodeBlockStyle,
    MdConfig,
    computeBacktickFenceLen,
    collapseInlineWhitespace,
    escapeMdText,
    formatMdUrl,
    prefixLines,
    normalizeMdOutput,
    extractCodeLanguage,
    headingLevel,
} from "./md_config.cp";

export {
    serializeToMarkdown,
} from "./md_serializer.cp";

export {
    NodeRef,
} from "./node_ref.cp";

export {
    Selection,
} from "./selection.cp";

export {
    Document,
} from "./document.cp";

export {
    NamedEntity,
    lookupHtml5Entity,
    decodeHtml5EntitiesFull,
} from "./html5_entities.cp";

export {
    TreeStats,
    computeTreeStats,
    ValidationReport,
    validateTreeFull,
    normalizeTextNodes,
    removeComments,
    removeWhitespaceNodes,
    wrapNode,
    wrapInner,
    wrapWithHtml,
    deepEqualSubtrees,
    findElementById,
    findElementsByTag,
    findElementsByClass,
} from "./tree_ops_ext.cp";

export {
    unionSelections,
    intersectSelections,
    diffSelections,
    sliceSelection,
    nextUntil,
    prevUntil,
    parentsUntil,
    contentsOf,
    wrapEachHtml,
    unwrapEach,
    collectAttrValues,
    collectNodeTexts,
    normalizedCharCount,
    wordCount,
    linkDensity,
    tableContextName,
} from "./selection_ext.cp";

export {
    Specificity,
    simpleSpecificity,
    compoundSpecificity,
    complexSpecificity,
    maxListSpecificity,
    selectorListToCss,
    effectiveLang,
    matchesLang,
    effectiveDir,
} from "./css_specificity.cp";

export {
    TableAlignment,
    escapeTableCell,
    MdTableRow,
    MdTableBuilder,
    MdRefLink,
    MdLinkCollector,
    MdLineBuffer,
} from "./md_elements.cp";

export {
    RichMdOptions,
    escapeMdSmart,
    isAutolinkUrl,
    serializeToMarkdownRich,
} from "./md_block_inline.cp";

export {
    SanitizePolicy,
    SanitizeReport,
    isUnsafeUrl,
    sanitizeSubtree,
    pruneEmptySubtree,
    resolveUrl,
    resolveRelativeUrlsInTree,
} from "./html_sanitizer.cp";

export {
    DomPatchKind,
    DomPatch,
    DomDiffResult,
    diffSubtrees,
    nodeToJson,
} from "./dom_diff.cp";

export {
    nodeCssPath,
    nodeXPath,
    ExtractedLink,
    extractLinks,
    ExtractedImage,
    extractImages,
    ExtractedMeta,
    extractMetaTags,
    ExtractedTableRow,
    extractTableData,
    HeadingOutlineItem,
    extractHeadingsOutline,
    ExtractedFormField,
    ExtractedForm,
    extractForms,
    extractTextBlocks,
} from "./extractors.cp";
