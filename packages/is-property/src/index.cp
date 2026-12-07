// Source: npm/is-property@1.0.2 (https://github.com/mikolalysenko/is-property, MIT) | Upstream LOC: 5 -> CP LOC: 5 (100.0%)
import { isIdentifierStart as uStart, isIdentifierContinue as uPart, decodeUtf8Lossy } from "cap:unicode";
pub fn isIdentifierStart(cp: u21): bool { return uStart(cp); }
pub fn isIdentifierPart(cp: u21): bool { return uPart(cp); }
pub fn isProperty(str: []const u8): bool { if (str.len == 0) { return false; } let i: usize = 0; while (i < str.len) { const s = decodeUtf8Lossy(str, i); if (!s.valid || (if (i == 0) !uStart(s.codepoint) else !uPart(s.codepoint))) { return false; } i += s.len; } return true; }
