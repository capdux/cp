// Type definitions for CP

import { RetryPolicy, BackoffState } from "p-retry";
import { strEq } from "cap:ascii";
export fn AttemptOutcome(comptime T: type): type;
export fn RetryResult(comptime T: type): type;
export fn isRetryError(code: &[]u8): bool;
export fn promiseRetry(comptime T: type, comptime Ctx: type, options: RetryOptions, ctx: Ctx, attempt_fn: &(Ctx, u32) => AttemptOutcome(T)): RetryResult(T);
