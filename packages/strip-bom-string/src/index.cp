// Source: npm/strip-bom-string@1.0.0 (https://github.com/jonschlinkert/strip-bom-string, MIT) | Upstream LOC: 15 -> CP LOC: 15 (100.0%)
import { hasUtf8Bom, stripUtf8Bom } from "strip-bom";

pub const UTF8_BOM: string = "\xEF\xBB\xBF";

pub fn stripBomString(str: string): string {
    return stripUtf8Bom(str);
}

pub fn stripBomOptional(str: string?): string? {
    if (s := str) { return stripUtf8Bom(s); }
    return null;
}

pub fn hasBomString(str: string): bool { return hasUtf8Bom(str); }
