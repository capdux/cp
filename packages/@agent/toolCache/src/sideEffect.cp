// Origin: Losslessly ported side-effect cacheability classification into `@agent/toolCache`

/// Side-effect classification governing whether a tool call result is eligible for caching.
pub enum ToolSideEffectMode {
    PureReadOnly,
    IdempotentWrite,
    NonIdempotentBypass,

    pub fn toStr(): []const u8 {
        return switch (_) {
            .PureReadOnly => "PureReadOnly",
            .IdempotentWrite => "IdempotentWrite",
            .NonIdempotentBypass => "NonIdempotentBypass",
        };
    }
}

/// Returns `true` when `mode` permits result caching (`PureReadOnly` or `IdempotentWrite`),
/// and `false` for `NonIdempotentBypass`.
pub fn isSideEffectCacheable(mode: ToolSideEffectMode): bool {
    return switch (mode) {
        .PureReadOnly => true,
        .IdempotentWrite => true,
        .NonIdempotentBypass => false,
    };
}
