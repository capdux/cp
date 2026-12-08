// Type definitions for CP

import { UnitStructPayload, UnitVariantPayload, NewtypeStructPayload, NewtypeVariantPayload, SeqPayload, TuplePayload, TupleStructPayload, TupleVariantPayload, MapPayload, StructPayload, StructVariantPayload, EnumPayload, TokenTag, Token, tokenKindName, tokenEql, tokensEql, formatToken, formatTokensAlloc, TokenBuilder } from "./token.cp";
import { ErrorKind, SerdeError, SerdeTestError } from "./error.cp";
import { Serializer, SeqSerializer, TupleSerializer, TupleStructSerializer, MapSerializer, StructSerializer, VariantSerializer, TokenRecorder } from "./ser.cp";
import { EnumFormat, VariantKind, EnumHeader, Deserializer, SeqAccess, MapAccess, EnumAccess } from "./de.cp";
import { ConfigureMode, Readable, Compact, readable, compact, ConfiguredSerializer, ConfiguredDeserializer, SerBool, SerI32, SerI64, SerU32, SerU64, SerF64, SerChar, SerStr, SerBytes, SerUnit, AdaptiveValue, recordPrimitives, createRecorder } from "./configure.cp";
import { AssertOutcome, checkTokens, checkSerTokensMode, checkSerTokens, checkSerTokensError, checkDeTokensMode, checkDeTokens, checkDeTokensError, assertTokens, assertSerTokens, assertSerTokensError, assertDeTokens, assertDeTokensError, assertTokensReadable, assertTokensCompact, TokenDiff, diffTokens, formatTokenDiff, validateTokenStream, assertTokensMatch } from "./assert.cp";
