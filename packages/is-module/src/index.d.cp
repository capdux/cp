// Type definitions for CP

export fn isWs(c: u8): bool;
export fn isBoundaryChar(c: u8): bool;
export fn isIdentStart(c: u8): bool;
export fn isIdentContinue(c: u8): bool;
export fn skipSpaces(src: &[]u8, start: usize): usize;
export fn matchesImportStmt(src: &[]u8, pos: usize): bool;
export fn matchesExportStmt(src: &[]u8, pos: usize): bool;
export fn isModule(source: &[]u8): bool;
