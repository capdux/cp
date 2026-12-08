// Source: crates.io/fontconfig-parser@0.5.9 (https://github.com/Riey/fontconfig-parser, MIT) | Upstream LOC: 1638 -> CP LOC: 1911 (116.7%)
//
// Fontconfig XML configuration file parser in pure CP, reusing `cap:xml` and `cap:ascii`.
// Supports `<dir>`, `<cachedir>`, `<remap-dir>`, `<reset-dirs>`, `<include>`, `<alias>`,
// `<config>` (`<rescan>`, `<blank>`), `<selectfont>` (`<acceptfont>`, `<rejectfont>`),
// `<match>` (`<test>`, `<edit>`), all 48 `PropertyKind`s, all 45 `Constant`s, and full
// expression trees (`<string>`, `<int>`, `<double>`, `<bool>`, `<const>`, `<range>`,
// `<charset>`, `<langset>`, `<name>`, `<matrix>`, and list/unary/binary/ternary ops).

export {
    ParseErrorKind,
    ParseError,
} from "./error.cp";

export {
    Constant,
} from "./constant.cp";

export {
    PropertyKindTag,
    PropertyKind,
} from "./property.cp";

export {
    IntOrRangeKind,
    IntOrRange,
    ListOp,
    UnaryOp,
    BinaryOp,
    TernaryOp,
    PropertyTarget,
    ValueKind,
    Value,
    ExpressionKind,
    Expression,
    Property,
} from "./value.cp";

export {
    Alias,
    Config,
    DirPrefix,
    PrefixBehavior,
    Dir,
    CacheDir,
    Include,
    RemapDir,
    DirData,
    RemapDirData,
    FontMatchKind,
    FontMatch,
    SelectFont,
    MatchTarget,
    TestTarget,
    TestCompare,
    TestQual,
    TestRule,
    EditBinding,
    EditMode,
    EditRule,
    MatchRule,
    ConfigPartKind,
    ConfigPart,
} from "./types.cp";

export {
    ParsePartsResult,
    parseConfigParts,
    FontConfig,
} from "./parser.cp";
