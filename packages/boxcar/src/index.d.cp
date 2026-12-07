// Type definitions for CP

import {  } from "./location.cp";
import {  } from "./buckets.cp";
import {  } from "./raw_vec.cp";
import {  } from "./loom.cp";
import {  } from "./ops.cp";
export fn Vec(comptime T: type): type;
export fn Iter(comptime T: type): type;
export fn IterMut(comptime T: type): type;
export fn ValuesIter(comptime T: type): type;
export fn IntoIter(comptime T: type): type;
