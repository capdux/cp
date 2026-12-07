// Type definitions for CP

export enum LogLevel {
    fatal,
    err,
    warn,
    info,
    debug,
    trace
}

export fn noop(_: &[]u8);
export class AbstractLogger {
    levels: &[]&[]u8,
    fn fatal(msg: &[]u8);
    fn err(msg: &[]u8);
    fn warn(msg: &[]u8);
    fn info(msg: &[]u8);
    fn debug(msg: &[]u8);
    fn trace(msg: &[]u8);
    fn child(_: &[]u8): AbstractLogger;
}

export fn create(): AbstractLogger;
