// Type definitions for CP

export fn builtinModules(): &[]&[]u8;
export fn isBuiltin(name: &[]u8): bool;
export fn isNodePrefixOnly(name: &[]u8): bool;
