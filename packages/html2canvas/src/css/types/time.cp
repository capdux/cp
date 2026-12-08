// CSS Time type & parser (port of css/types/time.ts)
import { CSSValue, isDimensionToken } from "../syntax/parser.cp";
import { asciiEqualsIgnoreCase } from "../syntax/tokenizer.cp";

pub fn parseTime(val: CSSValue): f64 {
    if (isDimensionToken(val)) {
        if (asciiEqualsIgnoreCase(val.token.unit, "s")) {
            return val.token.number * 1000.0;
        }
        if (asciiEqualsIgnoreCase(val.token.unit, "ms")) {
            return val.token.number;
        }
    }
    return 0.0;
}

pub fn isTime(val: CSSValue): bool {
    if (!isDimensionToken(val)) return false;
    return asciiEqualsIgnoreCase(val.token.unit, "s") || asciiEqualsIgnoreCase(val.token.unit, "ms");
}
