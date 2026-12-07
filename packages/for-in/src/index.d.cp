// Type definitions for CP

import { JsonValue } from "cap:json";
export fn forIn(obj: JsonValue, cb: ForInCallback, ctx: CtxPtr): usize;
