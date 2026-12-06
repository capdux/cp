// Source: crates.io/kstring@2.0.5 (https://github.com/cobalt-org/kstring, MIT OR Apache-2.0) | Upstream LOC: 2169 -> CP LOC: 1899 (87.6%)
//
// Key String: Optimized for map keys.
//
// 1:1 port of `crates.io/kstring@2.0.5`.
//
// Considerations:
// - Large maps where most keys live and drop without mutation
// - Most keys are relatively small (single to double digit bytes)
// - Keys are immutable
// - Zero-cost abstractions between structs and maps (no allocating for struct field names)
//
// Ramifications:
// - Inline small strings (`StackString15` / `StackString22`) rather than going to the heap
// - Preserve `'static` singletons across `KString`, `KStringRef`, and `KStringCow`
// - Compact heap backends (`BoxedStr`, `ArcStr`, `RcStr`)

export {
    Ordering,
    HeapStrKind,
    BoxedStr,
    ArcStr,
    RcStr,
    DefaultStr,
    CowStrKind,
    CowStr,
    compareBytes,
    hashBytes,
    copyBytesToVec,
    appendBytes,
    formatDebugStr,
} from "./backend.cp";

export {
    STACK_MAX_CAPACITY,
    ALIGNED_INLINE_CAPACITY,
    MAX_INLINE_CAPACITY,
    isCharBoundary,
    isValidUtf8,
    StackString15,
    StackString22,
    StackString64,
    StackString255,
    StackString,
    MaxStackString,
} from "./stack.cp";

export {
    KStringRefKind,
    KStringRef,
} from "./stringRef.cp";

export {
    KStringTag,
    KString,
    KStringMaxInline,
    KStringArc,
    KStringRc,
    KStringBase,
} from "./string.cp";

export {
    KStringCowKind,
    KStringCow,
    KStringCowBase,
} from "./stringCow.cp";

import { KString } from "./string.cp";
import { KStringRef } from "./stringRef.cp";
import { KStringCow } from "./stringCow.cp";

/// Promotes a `KStringRef` into an owned `KString`, preserving `'static` singletons.
/// Mirrors `KStringRef::to_owned`.
pub fn kstringRefToOwned(r: KStringRef): KString {
    return KString.fromKStringRef(r);
}

/// Converts a `KString` into a `KStringCow` without cloning.
pub fn kstringToCow(ks: KString): KStringCow {
    return KStringCow.fromKString(ks);
}
