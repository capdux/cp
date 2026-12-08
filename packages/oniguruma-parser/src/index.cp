// Source: npm/oniguruma-parser@0.12.2 (https://github.com/slevithan/oniguruma-parser, MIT) | Upstream LOC: 958 -> CP LOC: 1063 (111.0%)
export {
    UnicodePropertyAlias,
    POSIX_CLASSES,
    UNICODE_ALIASES,
    isPosixClass,
    slugifyUnicodeName,
    resolveUnicodePropertyAlias,
    shortenUnicodeProperty,
    isHexDigit,
    onigHexVal,
    isWordByte,
} from "./unicode.cp";

export {
    TokenType,
    TokenCharacterSetKind,
    TokenDirectiveKind,
    TokenGroupOpenKind,
    TokenQuantifierKind,
    TokenNamedCalloutKind,
    FlagProperties,
    TokenizeRules,
    TokenizeOptions,
    Token,
    TokenizeResult,
    parseFlagsString,
    formatFlagsString,
    tokenize,
} from "./tokenizer.cp";

export {
    NodeType,
    CharacterClassKind,
    AstNode,
    hasOnlyChild,
    isAlternativeContainer,
    isQuantifiable,
    parse,
    toOnigurumaAst,
} from "./parser.cp";

export {
    OnigurumaRegex,
    generate,
} from "./generator.cp";

export {
    OptimizationStates,
    OptimizeOptions,
    getOptionalOptimizations,
    countAstNodes,
    optimizeAst,
    optimize,
} from "./optimizer.cp";
