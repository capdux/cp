// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md | Synced: 2026-12-03
// Public entrypoint for `cap:markdown/html2md` (core symbols also re-exported by `cap:markdown`).

export { Html2MdOptions, htmlToMarkdown, htmlToMarkdownDefault } from "./converter.cp";
export { DomTree, DomNode, NodeKind, decodeHtmlEntities } from "./dom.cp";
export { isHiddenByStyle, resolveUrl } from "./visibility.cp";
export { TableAlign } from "./table.cp";
export { resolveUrlNormalized, normalizeUrlPath, collapseLinkLabel, mergeAdjacentDuplicateLinks } from "./anchors.cp";
export { needsTableHtmlFallback, renderTableHtmlFallback, hasCellSpan } from "./html_fallback.cp";
export { selectBestSrcsetUrl, extractImgSrc, isPlaceholderImageUrl } from "./media.cp";
export { renderMathMlToLatex, isMathTexScript, isMathContainer } from "./mathml.cp";
export { renderInputControl, renderSelectControl, renderTextareaControl, renderButtonControl, renderMeterOrProgress } from "./form.cp";
