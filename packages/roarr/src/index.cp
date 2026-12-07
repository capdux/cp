// Source: npm/roarr@7.21.7 (https://github.com/gajus/roarr, BSD-3-Clause) | Upstream LOC: 889 -> CP LOC: 888 (99.9%)
const std = @import("std");

export {
    ROARR_LOG_FORMAT_VERSION,
    MAX_ONCE_ENTRIES,
    DEFAULT_MAX_BREADTH,
    DEFAULT_MAX_DEPTH,
    LogLevels,
    LogLevelName,
    getLogLevelName,
    getLogLevelEnum,
    parseLogLevelName,
    isTruthy,
    ContextValueKind,
    ContextValue,
    ContextField,
    OwnedContextField,
    RoarrRecord,
    PrintfArg,
    RoarrGlobalState,
} from "./types";

export {
    appendJsonEscaped,
    appendFieldValue,
    serializeContextFields,
    serializeRecordWithBreadth,
    serializeRecord,
    formatPrintf,
    buildOnceKey,
} from "./serializer";

export {
    RoarrLogger,
    createLogger,
    createMockLogger,
} from "./logger";

import { RoarrLogger, createLogger, createMockLogger } from "./logger";
import { ContextField, isTruthy } from "./types";

pub struct Roarr {
    pub static fn create(allocator: std.mem.Allocator): RoarrLogger {
        return createLogger(allocator);
    }

    pub static fn createFromEnv(allocator: std.mem.Allocator): RoarrLogger {
        const raw = std.c.getenv("ROARR_LOG");
        const val: ([]const u8)? = if (raw != null) std.mem.span(raw.?) else null;
        if (isTruthy(val)) {
            return createLogger(allocator);
        }
        return createMockLogger(allocator);
    }

    pub static fn withContext(allocator: std.mem.Allocator, fields: []const ContextField): !RoarrLogger {
        return RoarrLogger.initWithContext(allocator, fields);
    }

    pub static fn mock(allocator: std.mem.Allocator): RoarrLogger {
        return createMockLogger(allocator);
    }
}
