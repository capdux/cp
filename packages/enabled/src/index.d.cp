// Type definitions for CP

export fn isDelimiter(ch: u8): bool;
export fn matchPattern(pattern: &[]u8, text: &[]u8): bool;
export fn enabled(name: &[]u8, variable: &[]u8): bool;
