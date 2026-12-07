// Type definitions for CP

import { PoolError } from "./errors.cp";
import { PoolOptions, Factory } from "./options.cp";
import { Pool } from "./pool.cp";
export fn createPool(comptime T: type, allocator: std.mem.Allocator, factory: Factory<T>, options: PoolOptions): Pool<T> ! PoolError;
