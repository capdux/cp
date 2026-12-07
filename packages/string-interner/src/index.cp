// Source: crates.io/string-interner@0.20.0 (https://github.com/robbepop/string-interner, MIT/Apache-2.0) | Upstream LOC: 1814 -> CP LOC: 1481 (81.6%)
// Caches strings efficiently with minimal memory footprint and associates them with unique symbols.

export {
    InternerError,
    SymbolU16,
    SymbolU32,
    SymbolUsize,
    DefaultSymbol,
    expectValidSymbol,
    symbolToUsize,
    SymbolEntry,
} from "./symbol";

export {
    Span,
    StringBackend,
    DefaultBackend,
} from "./backend_string";

export {
    VarUsizeDecoded,
    encodeVarUsize,
    decodeVarUsize,
    decodeVarUsizeUnchecked,
    BufferBackend,
} from "./backend_buffer";

export {
    InternedStr,
    FixedString,
    BucketBackend,
} from "./backend_bucket";

export {
    DefaultHasher,
    StringInterner,
    DefaultStringInterner,
} from "./interner";

export {
    serializeJson,
    deserializeJson,
    formatDebug,
    serializeBinary,
    deserializeBinary,
} from "./serde";

import { SymbolU16, DefaultSymbol } from "./symbol";
import { StringBackend } from "./backend_string";
import { BufferBackend } from "./backend_buffer";
import { BucketBackend } from "./backend_bucket";
import { StringInterner } from "./interner";

/// Convenience interner using `BufferBackend(DefaultSymbol)`.
pub const BufferStringInterner = StringInterner(BufferBackend(DefaultSymbol));

/// Convenience interner using `BucketBackend(DefaultSymbol)`.
pub const BucketStringInterner = StringInterner(BucketBackend(DefaultSymbol));

/// Convenience interner using `BucketBackend(SymbolU16)`.
pub const BucketStringInternerU16 = StringInterner(BucketBackend(SymbolU16));

/// Convenience interner using `StringBackend(SymbolU16)`.
pub const StringInternerU16 = StringInterner(StringBackend(SymbolU16));
