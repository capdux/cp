// Source: crates.io/scraper@0.29.0 (https://github.com/rust-scraper/scraper, ISC) | Upstream LOC: 1995 -> CP LOC: 2087 (104.6%)
//
// HTML parsing and querying with CSS selectors (`Html`, `Selector`, `ElementRef`, `Node`).
// 1:1 pure-CP port of crates.io/scraper@0.29.0 reusing `cap:html` and `cap:ascii`.

export {
    SelectorErrorKind,
    ScraperError,
    SelectorError,
} from "./error.cp";

export {
    CaseSensitivity,
    eqWithCase,
    NodeKind,
    Doctype,
    Attr,
    ElementData,
    ProcessingInstruction,
    Node,
    NONE_ID,
    TreeNode,
    DomTree,
} from "./node.cp";

export {
    Combinator,
    AttrOp,
    PseudoKind,
    AnPlusB,
    SimpleKind,
    SimpleSelector,
    CompoundSelector,
    ComplexSelector,
    Selector,
    parseAnPlusB,
} from "./selector.cp";

export {
    isVoidElement,
    isRawTextElement,
    appendEscapedHtml,
    serializeNodeInto,
    ElementRef,
} from "./element_ref.cp";

export {
    QuirksMode,
    Html,
    HtmlTreeBuilder,
} from "./html.cp";
