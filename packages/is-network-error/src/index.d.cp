// Type definitions for CP

export class ErrorInfo {
    is_error: bool,
    name: &[]u8,
    message: &[]u8,
    stack: (&[]u8)?,
    sentry_captured: bool,
    fn typeError(msg: &[]u8, stack: (&[]u8)?): ErrorInfo;
}

export fn isNetworkError(err: ErrorInfo): bool;
