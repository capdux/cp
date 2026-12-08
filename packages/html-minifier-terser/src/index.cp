// Source: npm/html-minifier-terser@7.2.0 (https://github.com/terser/html-minifier-terser, MIT) | Upstream LOC: 2010 -> CP LOC: 1659 (82.5%)
export {
    MinifyError,
    QuoteCharacter,
    MinifyOptions,
} from "./options.cp";

export {
    AttrView,
    isEmptyElement,
    isSpecialTag,
    isCloseSelfTag,
    isKeepWhitespaceTag,
    isInlineTag,
    canCollapseWhitespace,
    canTrimWhitespace,
    isBooleanAttribute,
    isEventAttribute,
    isUriTypeAttribute,
    isNumberTypeAttribute,
    canRemoveAttributeQuotes,
    isScriptTypeAttribute,
    isStyleLinkTypeAttribute,
    hasAttrName,
    getAttrValue,
    isAttributeRedundant,
    canDeleteEmptyAttribute,
    canRemoveElement,
    isOptionalEndTag,
    canRemovePrecedingEndTag,
    canRemoveClosingTagAtParentEnd,
} from "./tags.cp";

export {
    TokenFreq,
    TokenSorter,
    TokenChain,
} from "./tokenchain.cp";

export {
    HtmlTokenKind,
    HtmlAttr,
    HtmlToken,
    decodeHtmlEntities,
    parseHtml,
} from "./htmlparser.cp";

export {
    isHtmlWhitespace,
    trimWhitespace,
    collapseWhitespaceAll,
    collapseWhitespace,
    collapseWhitespaceSmart,
    isConditionalComment,
    isIgnoredComment,
    minifyInlineCss,
    minifyInlineJs,
    buildAttr,
} from "./whitespace.cp";

export {
    minify,
} from "./htmlminifier.cp";
