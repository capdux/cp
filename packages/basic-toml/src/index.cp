// Source: crates.io/basic-toml@0.1.10 (https://github.com/dtolnay/basic-toml, MIT OR Apache-2.0) | Upstream LOC: 3270 -> CP LOC: 2764 (84.5%)
//
// A minimal pure-CP library for parsing and producing data in TOML v0.5.0 format,
// ported 1:1 from `basic-toml` (`dtolnay/basic-toml`).
//
// Supports:
// - Standard `[table]` and nested `[a.b.c]` headers
// - Arrays of tables `[[array.of.tables]]`
// - Dotted keys (`a.b.c = 1`) and quoted keys (`"a.b" = 1`)
// - Basic strings (`"..."`), multiline basic strings (`"""..."""`) with full escapes
// - Literal strings (`'...'`) and multiline literal strings (`'''...'''`)
// - Integers (decimal, `0x` hex, `0o` octal, `0b` binary, `_` separators)
// - Floats (fractional, exponents, `inf`, `-inf`, `nan`)
// - Booleans (`true`, `false`), arrays, inline tables (`{ ... }`), and `#` comments
// - Zero-GC arena-backed `TomlDoc`, `fromStr`, `fromSlice`, and `toString`

export {
    Span,
    LineCol,
    computeLineCol,
    TokenErrorKind,
    TokenError,
    DeErrorKind,
    SerErrorKind,
    TomlErrorKind,
    TomlError,
} from "./error.cp";

export {
    TokenKind,
    Token,
    NextTokenResult,
    isKeylikeByte,
    isValidBareKey,
    Tokenizer,
} from "./tokens.cp";

export {
    MAX_TOML_NODES,
    MAX_TOML_ENTRIES,
    MAX_TOML_ELEMS,
    MAX_TOML_STR_BYTES,
    INVALID_NODE,
    TomlValueKind,
    TomlNode,
    TomlEntry,
    TomlElem,
    bytesEqual,
    TomlDoc,
} from "./value.cp";

export {
    ParseResult,
    parseTomlNumber,
    Deserializer,
    fromStr,
    fromSlice,
} from "./de.cp";

export {
    MAX_SER_BUF,
    SerializeResult,
    Serializer,
    toString,
} from "./ser.cp";
