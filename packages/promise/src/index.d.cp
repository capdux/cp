// Type definitions for CP

import { PromiseError, PromiseState, PromiseValue, SettledStatus, SettledResult, HandlerOutcome, TransformFn, FinallyFn, NodeCallbackFn } from "./value.cp";
import { MicrotaskFn, Microtask, AsapQueue } from "./scheduler.cp";
import { RejectionHookFn, RejectionTrackingOptions, TrackedRejection, isWhitelistReason, RejectionTracker } from "./rejection_tracking.cp";
import { DeferredHandler, PromiseNode, PromisePool } from "./core.cp";
import { all, allSettled, race, promiseAny, NodeCallback, nodeify, NodeAsyncFn, NodeAsync, denodeify } from "./extensions.cp";
