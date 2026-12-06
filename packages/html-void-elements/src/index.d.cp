// Type definitions for CP

export fn asciiLower(c: u8): u8;
export fn strEq(a: &[]u8, b: &[]u8): bool;
export fn strEqIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn getHtmlVoidElements(): &[]&[]u8;
export fn isHtmlVoidElement(tagName: &[]u8): bool;
export fn isHtmlVoidElementIgnoreCase(tagName: &[]u8): bool;
