// Source: crates.io/serde_test@1.0.177 (https://github.com/serde-rs/test, MIT OR Apache-2.0) | Upstream LOC: 3088 -> CP LOC: 2947 (95.4%)
// Pure CP port of crates.io/serde_test — token-based Serde testing framework.

pub import {
    UnitStructPayload,
    UnitVariantPayload,
    NewtypeStructPayload,
    NewtypeVariantPayload,
    SeqPayload,
    TuplePayload,
    TupleStructPayload,
    TupleVariantPayload,
    MapPayload,
    StructPayload,
    StructVariantPayload,
    EnumPayload,
    TokenTag,
    Token,
    tokenKindName,
    tokenEql,
    tokensEql,
    formatToken,
    formatTokensAlloc,
    TokenBuilder,
} from "./token.cp";

pub import {
    ErrorKind,
    SerdeError,
    SerdeTestError,
} from "./error.cp";

pub import {
    Serializer,
    SeqSerializer,
    TupleSerializer,
    TupleStructSerializer,
    MapSerializer,
    StructSerializer,
    VariantSerializer,
    TokenRecorder,
} from "./ser.cp";

pub import {
    EnumFormat,
    VariantKind,
    EnumHeader,
    Deserializer,
    SeqAccess,
    MapAccess,
    EnumAccess,
} from "./de.cp";

pub import {
    ConfigureMode,
    Readable,
    Compact,
    readable,
    compact,
    ConfiguredSerializer,
    ConfiguredDeserializer,
    SerBool,
    SerI32,
    SerI64,
    SerU32,
    SerU64,
    SerF64,
    SerChar,
    SerStr,
    SerBytes,
    SerUnit,
    AdaptiveValue,
    recordPrimitives,
    createRecorder,
} from "./configure.cp";

pub import {
    AssertOutcome,
    checkTokens,
    checkSerTokensMode,
    checkSerTokens,
    checkSerTokensError,
    checkDeTokensMode,
    checkDeTokens,
    checkDeTokensError,
    assertTokens,
    assertSerTokens,
    assertSerTokensError,
    assertDeTokens,
    assertDeTokensError,
    assertTokensReadable,
    assertTokensCompact,
    TokenDiff,
    diffTokens,
    formatTokenDiff,
    validateTokenStream,
    assertTokensMatch,
} from "./assert.cp";
