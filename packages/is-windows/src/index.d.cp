// Type definitions for CP

export fn hostPlatform(): &[]u8;
export fn isWindowsPlatform(platform: (&[]u8)?): bool;
export fn isMsysOrCygwin(ostype: (&[]u8)?): bool;
export fn isWindowsEnv(platform: (&[]u8)?, ostype: (&[]u8)?): bool;
export fn isWindows(): bool;
