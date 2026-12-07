// Source: npm/icss-utils@5.1.0 (https://github.com/css-modules/icss-utils, ISC) | Upstream LOC: 194 -> CP LOC: 742 (382.5%)
//
// ICSS (Interoperable CSS) utilities for PostCSS-compatible ASTs:
// `replaceValueSymbols`, `replaceSymbols`, `extractICSS`, and `createICSSRules`.
// Ported 1:1 from `icss-utils@5.1.0`.

export {
    IcssMode,
    CssNodeKind,
    CssRaws,
    KeyValue,
    StringMap,
    ImportGroup,
    ImportsMap,
    CssNode,
    CssRoot,
} from "./ast.cp";

export {
    replaceValueSymbols,
} from "./replace_value_symbols.cp";

export {
    replaceSymbols,
} from "./replace_symbols.cp";

export {
    ExtractedIcss,
    matchBalancedQuotes,
    matchImportSelector,
    extractICSS,
} from "./extract_icss.cp";

export {
    createICSSRules,
} from "./create_icss_rules.cp";
