// Type definitions for CP

import { RoarrLogger, createLogger, createMockLogger } from "./logger";
import { ContextField, isTruthy } from "./types";
export class Roarr {
    fn create(allocator: std.mem.Allocator): RoarrLogger;
    fn createFromEnv(allocator: std.mem.Allocator): RoarrLogger;
    fn withContext(allocator: std.mem.Allocator, fields: &[]ContextField): !RoarrLogger;
    fn mock(allocator: std.mem.Allocator): RoarrLogger;
}

