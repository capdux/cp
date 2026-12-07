// Pool error types and diagnostics (ported from lib/errors.js)

pub const PoolError = error{
    TimeoutError,
    PoolDraining,
    PoolNotStarted,
    MaxWaitingClientsExceeded,
    ResourceNotBorrowed,
    ResourceAlreadyReturned,
    FactoryCreateFailed,
    FactoryDestroyFailed,
    ValidationFailed,
    InvalidPriority,
    InvalidTimeout,
    InvalidFactory,
    RequestNotFound,
    RequestPending,
    AlreadySettled,
    OutOfMemory,
};

pub enum PoolEventKind {
    factory_create_error,
    factory_destroy_error,
    resource_evicted,
    request_timed_out,
    pool_drained,
    pool_cleared,
}

pub struct PoolEvent {
    kind: PoolEventKind,
    timestamp_ms: i64,
    detail: []const u8,
}

pub fn errorName(e: PoolError): []const u8 {
    return switch (e) {
        PoolError.TimeoutError => "TimeoutError",
        PoolError.PoolDraining => "PoolDraining",
        PoolError.PoolNotStarted => "PoolNotStarted",
        PoolError.MaxWaitingClientsExceeded => "MaxWaitingClientsExceeded",
        PoolError.ResourceNotBorrowed => "ResourceNotBorrowed",
        PoolError.ResourceAlreadyReturned => "ResourceAlreadyReturned",
        PoolError.FactoryCreateFailed => "FactoryCreateFailed",
        PoolError.FactoryDestroyFailed => "FactoryDestroyFailed",
        PoolError.ValidationFailed => "ValidationFailed",
        PoolError.InvalidPriority => "InvalidPriority",
        PoolError.InvalidTimeout => "InvalidTimeout",
        PoolError.InvalidFactory => "InvalidFactory",
        PoolError.RequestNotFound => "RequestNotFound",
        PoolError.RequestPending => "RequestPending",
        PoolError.AlreadySettled => "AlreadySettled",
        PoolError.OutOfMemory => "OutOfMemory",
    };
}
