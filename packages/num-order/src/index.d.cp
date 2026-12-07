// Type definitions for CP

import {  } from "./ord.cp";
import {  } from "./hash.cp";
import {  } from "./rational.cp";
export fn NumOrd(comptime T: type): type;
export fn sortNums(comptime T: type, items: []T);
export fn minNum(comptime T: type, a: T, b: T): T;
export fn maxNum(comptime T: type, a: T, b: T): T;
export fn clampNum(comptime T: type, val: T, lo: T, hi: T): T;
