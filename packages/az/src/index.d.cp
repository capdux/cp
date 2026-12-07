// Type definitions for CP

import {  } from "./float_decomp.cp";
import {  } from "./int_cast.cp";
import {  } from "./float_cast.cp";
import {  } from "./typed.cp";
export fn cast(comptime Dst: type, src: auto): Dst;
export fn checkedCast(comptime Dst: type, src: auto): Dst?;
export fn strictCast(comptime Dst: type, src: auto): Dst;
export fn unwrappedCast(comptime Dst: type, src: auto): Dst;
export fn saturatingCast(comptime Dst: type, src: auto): Dst;
export fn wrappingCast(comptime Dst: type, src: auto): Dst;
export fn overflowingCast(comptime Dst: type, src: auto): OverflowingResult(Dst);
export fn Az(comptime T: type): type;
export fn az(val: auto): Az(@TypeOf(val));
export fn saturatingCastSlice(comptime Dst: type, comptime Src: type, dst: []Dst, src: &[]Src);
export fn wrappingCastSlice(comptime Dst: type, comptime Src: type, dst: []Dst, src: &[]Src);
export fn checkedCastSlice(comptime Dst: type, comptime Src: type, dst: []Dst, src: &[]Src): bool;
export fn fitsIn(comptime Dst: type, val: auto): bool;
export fn clampedCast(comptime Dst: type, val: auto, min_val: @TypeOf(val), max_val: @TypeOf(val)): Dst;
