// Type definitions for CP

import { NamedEntityEntry, ENTITIES_PART1 } from "./entities_part1.cp";
import { ENTITIES_PART2 } from "./entities_part2.cp";
export fn c1Replacement(cp: u32): u21?;
export class NamespaceEntry {
    prefix: &[]u8,
    url: &[]u8,
}

export fn namespaceUrl(prefix: &[]u8): (&[]u8)?;
export fn namespacePrefix(url: &[]u8): (&[]u8)?;
export class CodepointPair {
    cp1: u32,
    cp2: u32,
    fn isPrefixSentinel(): bool;
    fn hasSecondCodepoint(): bool;
}

export fn entryAt(idx: usize): NamedEntityEntry;
export fn lookupNamedEntity(name_no_amp: &[]u8): CodepointPair?;
export fn lookupNamedEntityAny(name: &[]u8): CodepointPair?;
export fn isNamedEntityPrefix(prefix_no_amp: &[]u8): bool;
export fn getNamedEntityOrPrefix(key_no_amp: &[]u8): CodepointPair?;
export class QualName {
    prefix: (&[]u8)?,
    ns: &[]u8,
    local: &[]u8,
    fn html(local: &[]u8): QualName;
    fn svg(local: &[]u8): QualName;
    fn mathml(local: &[]u8): QualName;
    fn eql(other: QualName): bool;
}

