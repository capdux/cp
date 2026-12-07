// Type definitions for CP

export fn isWordByte(c: u8): bool;
export fn isAsciiWhitespace(c: u8): bool;
export fn isLocalhostPortOrQueryChar(c: u8): bool;
export fn extractAfterProtocol(input: &[]u8): (&[]u8)?;
export fn isLocalhostDomain(s: &[]u8): bool;
export fn isNonLocalhostDomain(s: &[]u8): bool;
export fn isUrl(input: &[]u8): bool;
export fn isUrlOpt(input: (&[]u8)?): bool;
