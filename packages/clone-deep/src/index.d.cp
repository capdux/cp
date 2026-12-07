// Type definitions for CP

import { JsonField, JsonValue } from "cap:json";
import { shallowClone, cloneBuffer } from "../../shallow-clone/src/index.cp";
export fn cloneDeep(alloc: std.mem.Allocator, val: JsonValue): !JsonValue;
export fn cloneDeepWith(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;
export fn cloneObjectDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;
export fn cloneArrayDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;
export fn freeDeepClone(alloc: std.mem.Allocator, val: JsonValue);
