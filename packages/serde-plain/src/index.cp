// Source: crates.io/serde_plain@1.0.2 (https://github.com/mitsuhiko/serde-plain, MIT/Apache-2.0) | Upstream LOC: 743 -> CP LOC: 760 (102.3%)
// Plain text serializer and deserializer for primitives, enums, optionals, and newtypes.

export {
    SerdePlainError,
    ErrorKind,
    PlainError,
} from "./err.cp";

export {
    Serializer,
    SerializeResult,
    toString,
    toStringBuf,
    toStringDetailed,
} from "./ser.cp";

export {
    Deserializer,
    DeserializeResult,
    fromStr,
    fromStrAlloc,
    fromStrDetailed,
} from "./de.cp";

export {
    PlainCodec,
    Stringified,
    parseEnumIgnoreCase,
    enumToStr,
    optionalToString,
} from "./helpers.cp";
