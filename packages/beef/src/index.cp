// Source: crates.io/beef@0.5.2 (https://github.com/maciejhirsz/beef, MIT OR Apache-2.0) | Upstream LOC: 993 -> CP LOC: 847 (85.3%)
//
// Faster, more compact implementation of `Cow`:
//   - `beef.Cow(T)` / `beef.StrCow`      — 3 words wide (pointer, length, capacity).
//   - `beef.LeanCow(T)` / `beef.LeanStrCow` — 2 words wide on 64-bit (pointer, packed cap|len).
//
// Both variants are leaner than standard tagged-union `Cow` (4 words) and
// support zero-copy borrowing, automatic promotion to owned on mutation,
// `constStr` / `constSlice`, `intoOwned`, `unwrapBorrowed`, and zero-copy
// JSON serde helpers.

const builtin = @import("builtin");

export { Wide, WideParts, Unpacked } from "./wide.cp";
export { Lean, LeanParts, LeanError, MASK_LO, MASK_HI } from "./lean.cp";
export { GenericCow, BeefError } from "./generic.cp";
export {
    SerdeError,
    serializeJsonStr,
    deserializeJsonStr,
    serializeJsonBytes,
    deserializeJsonBytes,
} from "./serde.cp";

import { Wide } from "./wide.cp";
import { Lean } from "./lean.cp";
import { GenericCow } from "./generic.cp";

/// Compact 3-word `Cow` storing the ownership tag in `cap` (0 = borrowed).
export fn Cow(comptime T: type) -> type {
    return GenericCow(T, Wide);
}

/// Compact 3-word UTF-8 string `Cow` (`beef::Cow<str>`).
export const StrCow = GenericCow(u8, Wide);

/// Ultra-compact 2-word `Cow` on 64-bit targets (falls back to 3-word `Wide` on 32-bit).
export fn LeanCow(comptime T: type) -> type {
    if (comptime @sizeOf(usize) == 8) {
        return GenericCow(T, Lean);
    }
    return GenericCow(T, Wide);
}

/// Ultra-compact 2-word UTF-8 string `Cow` on 64-bit (`beef::lean::Cow<str>`).
export const LeanStrCow = if (@sizeOf(usize) == 8)
    GenericCow(u8, Lean)
else
    GenericCow(u8, Wide);

/// Returns the byte size of `Cow(u8)` (3 machine words = 24 bytes on 64-bit).
export fn wideCowSize() -> usize {
    return @sizeOf(StrCow);
}

/// Returns the byte size of `LeanCow(u8)` (2 machine words = 16 bytes on 64-bit).
export fn leanCowSize() -> usize {
    return @sizeOf(LeanStrCow);
}

/// Returns whether the current target supports true 2-word `Lean` packing.
export fn supportsLean() -> bool {
    return @sizeOf(usize) == 8 and builtin.target.ptrBitWidth() == 64;
}
