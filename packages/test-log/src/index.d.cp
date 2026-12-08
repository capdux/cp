// Type definitions for CP

export class TestLogConfig {
    default_level: LogLevel,
    enable_trace: bool,
    enable_log: bool,
    include_timestamps: bool,
    fn default(): TestLogConfig;
}

export fn initTestLogging(cfg: TestLogConfig): bool;
export fn resetTestLogging();
export fn activeLevel(): LogLevel;
export fn isInitialized(): bool;
export fn runWithLogging(comptime R: type, cfg: TestLogConfig, ctx: auto, test_fn: &(@TypeOf(ctx)) => R): R;
