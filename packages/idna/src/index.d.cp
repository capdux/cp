// Type definitions for CP

import { normalizeNfc } from "../../icu_normalizer/src/index.cp";
import { encodeLabel, decodeLabel, isAsciiOnly } from "../../punycode/src/index.cp";
import { toLowerByte, isAlnum } from "cap:ascii";
import { AsciiDenyList, Hyphens, DnsLength, ProcessOutcome, Uts46 } from "./uts46.cp";
export class Errors {
    code: i64,
    fn new(): Errors;
    fn fromCode(code: i64): Errors;
}

export trait ErrorDisplay {
    fn description(): &[]u8;
}

export fn domain_to_ascii_cow(domain: &[]u8, ascii_deny_list: AsciiDenyList, out: []u8): usize?;
export fn domain_to_ascii_from_cow(domain: &[]u8, ascii_deny_list: AsciiDenyList, out: []u8): usize?;
export fn domain_to_ascii(domain: &[]u8, out: []u8): usize?;
export fn domain_to_ascii_strict(domain: &[]u8, out: []u8): usize?;
export fn domain_to_unicode(domain: &[]u8, out: []u8, written_len: &mut usize): ProcessOutcome;
export fn idnaIsLdhLower(ch: u8): bool;
export fn idnaIsLdhAnyCase(ch: u8): bool;
export fn isPunycodeLabel(label: string): bool;
export fn idnaMapDomain(domain: string, out: []u8): i64;
export fn idnaValidateAsciiLabelLower(label: &[]u8): i64;
export fn idnaAppendBytes(out: []u8, pos: &mut usize, src: &[]u8): bool;
export fn domainToAscii(domain: string, out: []u8): i64;
export fn domainToUnicode(domain: string, out: []u8): i64;
export fn isValidIdnaAscii(domain: string): bool;
