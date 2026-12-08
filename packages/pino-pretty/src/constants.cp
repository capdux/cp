import { eqIgnoreCase } from "cap:ascii";

pub const DATE_FORMAT: string = "yyyy-mm-dd HH:MM:ss.l o";
pub const DATE_FORMAT_SIMPLE: string = "HH:MM:ss.l";
pub const MESSAGE_KEY: string = "msg";
pub const LEVEL_KEY: string = "level";
pub const LEVEL_LABEL: string = "levelLabel";
pub const TIMESTAMP_KEY: string = "time";
pub const DEFAULT_IDENT: string = "    ";

pub const ERROR_LIKE_KEYS: [2]string = ["err", "error"];

pub const LOGGER_KEYS: [7]string = [
    "pid",
    "hostname",
    "name",
    "level",
    "time",
    "timestamp",
    "caller",
];

pub const LEVEL_TRACE: i64 = 10;
pub const LEVEL_DEBUG: i64 = 20;
pub const LEVEL_INFO: i64 = 30;
pub const LEVEL_WARN: i64 = 40;
pub const LEVEL_ERROR: i64 = 50;
pub const LEVEL_FATAL: i64 = 60;

pub fn defaultLevelLabel(level: i64): string {
    return switch (level) {
        10 => "TRACE",
        20 => "DEBUG",
        30 => "INFO",
        40 => "WARN",
        50 => "ERROR",
        60 => "FATAL",
        else => "USERLVL",
    };
}

pub fn defaultLevelNumber(name: string): i64? {
    if (eqIgnoreCase(name, "trace")) return 10;
    if (eqIgnoreCase(name, "debug")) return 20;
    if (eqIgnoreCase(name, "info")) return 30;
    if (eqIgnoreCase(name, "warn")) return 40;
    if (eqIgnoreCase(name, "error")) return 50;
    if (eqIgnoreCase(name, "fatal")) return 60;
    return null;
}

pub fn isLoggerKey(key: string): bool {
    for (k of LOGGER_KEYS) {
        if (eqIgnoreCase(k, key) && k.len == key.len) {
            let exact = true;
            let i: usize = 0;
            while (i < k.len) {
                if (k[i] != key[i]) { exact = false; break; }
                i += 1;
            }
            if (exact) return true;
        }
    }
    return false;
}

pub fn isDefaultErrorLikeKey(key: string): bool {
    for (k of ERROR_LIKE_KEYS) {
        if (k.len == key.len) {
            let exact = true;
            let i: usize = 0;
            while (i < k.len) {
                if (k[i] != key[i]) { exact = false; break; }
                i += 1;
            }
            if (exact) return true;
        }
    }
    return false;
}

pub struct CustomLevelEntry {
    name: string,
    num: i64,
}

pub struct CustomColorEntry {
    levelKey: string,
    levelNum: i64?,
    colorName: string,
}

pub struct LevelLabelData {
    label: string,
    num: i64?,
}
