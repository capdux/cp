// Type definitions for CP

export class EnvEntry {
    key: &[]u8,
    value: &[]u8,
}

export fn is_ci(): bool;
export fn isCi(): bool;
export fn cached(): bool;
export fn resetCache();
export fn uncached(): bool;
export fn uncachedFromEntries(entries: &[]EnvEntry): bool;
export fn cliExitCode(): i32;
export fn getEnv(name: [:0:const]u8): (&[]u8)?;
export fn check(name: [:0:const]u8): bool;
