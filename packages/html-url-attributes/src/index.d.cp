// Type definitions for CP

export class UrlAttributeEntry {
    name: &[]u8,
    elements: (&[]&[]u8)?,
}

export fn strEq(a: &[]u8, b: &[]u8): bool;
export fn asciiLower(c: u8): u8;
export fn strEqIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn getUrlAttributes(): &[]UrlAttributeEntry;
export fn lookupUrlAttribute(attrName: &[]u8): UrlAttributeEntry?;
export fn isUrlAttributeName(attrName: &[]u8): bool;
export fn getUrlAttributeElements(attrName: &[]u8): (&[]&[]u8)?;
export fn isUrlAttributeForElement(attrName: &[]u8, tagName: &[]u8): bool;
