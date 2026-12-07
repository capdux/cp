// Source: npm/abstract-logging@2.0.1 (https://github.com/jsumners/abstract-logging, MIT) | Upstream LOC: 18 -> CP LOC: 19 (105.6%)
pub enum LogLevel { fatal, err, warn, info, debug, trace }

pub const LEVELS: [6][]const u8 = .{ "fatal", "error", "warn", "info", "debug", "trace" };

pub fn noop(_: []const u8) {}

pub struct AbstractLogger {
    pub levels: []const []const u8 = &LEVELS,
    pub fn fatal(msg: []const u8) { noop(msg); }
    pub fn err(msg: []const u8) { noop(msg); }
    pub fn warn(msg: []const u8) { noop(msg); }
    pub fn info(msg: []const u8) { noop(msg); }
    pub fn debug(msg: []const u8) { noop(msg); }
    pub fn trace(msg: []const u8) { noop(msg); }
    pub fn child(_: []const u8): AbstractLogger { return AbstractLogger { levels: _.levels }; }
}

pub fn create(): AbstractLogger { return AbstractLogger {}; }
