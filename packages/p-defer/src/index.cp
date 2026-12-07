// Source: npm/p-defer@4.0.1 (https://github.com/sindresorhus/p-defer, MIT) | Upstream LOC: 10 -> CP LOC: 12 (120.0%)
pub fn Deferred(comptime T: type): type {
    return struct {
        val: T? = null,
        err: ([]const u8)? = null,
        settled: bool = false,
        pub static fn init(): @This() { return .{}; }
        pub fn resolve(*_, v: T) { if (!_.settled) { _.val = v; _.settled = true; } }
        pub fn reject(*_, reason: []const u8) { if (!_.settled) { _.err = reason; _.settled = true; } }
        pub fn isSettled(): bool { return _.settled; }
        pub fn value(): T? { return _.val; }
    }; }
