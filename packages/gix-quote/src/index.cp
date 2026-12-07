// Source: crates.io/gix-quote@0.10.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 199 -> CP LOC: 565 (283.9%)
//
// Provides functions to quote and possibly unquote strings with different quoting styles
// used by Git (Bourne shell single quotes, display-safe quoting, and ANSI-C quoting).

export { single } from "./single.cp";
export { forDisplay, for_display } from "./display.cp";
export {
    QuoteCow,
    UndoErrorKind,
    UndoError,
    UndoResult,
    quote,
    undo,
} from "./ansi_c.cp";
