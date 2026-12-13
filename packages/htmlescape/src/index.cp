// Source: crates.io/htmlescape@0.3.1 (https://github.com/veddan/rust-htmlescape, Apache-2.0 OR MIT OR MPL-2.0) | Upstream LOC: 770 -> CP LOC: 738 (95.8%)
//
// Pure CP 1:1 port of crates.io/htmlescape@0.3.1
// HTML entity encoding (`encodeMinimal`, `encodeAttribute`) and full HTML4/HTML5
// named/numeric/hex entity decoding (`decodeHtml`, `decodeHtmlRw`).

export { encodeMinimal, encodeMinimalW, encodeAttribute, encodeAttributeW } from "./encode.cp";
export { DecodeErrKind, DecodeErr, DecodeOutcome, decodeHtml, decodeHtmlRw } from "./decode.cp";
export {
    NamedEntity, NAMED_ENTITIES, NAMED_ENTITIES_LEN,
    lookupMinimalEntity, lookupNamedEntity,
} from "./entities.cp";
export { CharsError, Chars, chars, encodeCharUtf8, writeChar, utf8CharBytes } from "./io_support.cp";
