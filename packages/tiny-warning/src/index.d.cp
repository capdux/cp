// Type definitions for CP

export fn setProduction(prod: bool);
export fn isProduction(): bool;
export fn warningCount(): usize;
export fn lastWarning(): &[]u8;
export fn resetWarnings();
export fn warning(condition: bool, message: &[]u8);
