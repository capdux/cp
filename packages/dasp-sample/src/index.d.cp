// Type definitions for CP

import {  } from "./types.cp";
import {  } from "./conv.cp";
export fn equilibrium(comptime T: type): T;
export fn SignedType(comptime T: type): type;
export fn FloatType(comptime T: type): type;
export fn toSample(comptime Dst: type, s: auto): Dst;
export fn fromSample(comptime Dst: type, s: auto): Dst;
export fn toSignedSample(s: auto): SignedType(@TypeOf(s));
export fn toFloatSample(s: auto): FloatType(@TypeOf(s));
export fn addAmp(s: auto, amp: SignedType(@TypeOf(s))): @TypeOf(s);
export fn mulAmp(s: auto, amp: FloatType(@TypeOf(s))): @TypeOf(s);
export fn amplify(s: auto, gain: FloatType(@TypeOf(s))): @TypeOf(s);
export fn sampleSqrt(s: auto): @TypeOf(s);
export fn convertSlice(comptime Src: type, comptime Dst: type, src: &[]Src, dst: []Dst);
export fn amplifySlice(comptime T: type, buf: []T, gain: FloatType(T));
export fn mixSlice(comptime T: type, dst: []T, src: &[]T);
export fn rmsAmplitude(comptime T: type, buf: &[]T): f64;
