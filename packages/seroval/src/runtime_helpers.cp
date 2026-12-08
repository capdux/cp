const std = @import("std");
import {
    FEATURE_ARROW_FUNCTION, FEATURE_PROMISE, FEATURE_SYMBOL,
    FEATURE_ARRAY_PROTOTYPE_VALUES, isFeatureEnabled,
    SpecialReference,
} from "./constants.cp";

// Exact JS runtime constructor helpers (mirrors src/core/constructors.ts & src/core/function-string.ts)

pub const JS_PROMISE_CONSTRUCTOR_ARROW: []const u8 =
    "()=>{const r={p:0,s:0,f:0};r.p=new Promise((s,f)=>{r.s=s;r.f=f});return r}";

pub const JS_PROMISE_CONSTRUCTOR_ES5: []const u8 =
    "function(){var r={p:0,s:0,f:0};r.p=new Promise(function(s,f){r.s=s;r.f=f});return r}";

pub const JS_PROMISE_SUCCESS_ARROW: []const u8 =
    "(r,d)=>{r.s(d);r.p.s=1;r.p.v=d}";

pub const JS_PROMISE_SUCCESS_ES5: []const u8 =
    "function(r,d){r.s(d);r.p.s=1;r.p.v=d}";

pub const JS_PROMISE_FAILURE_ARROW: []const u8 =
    "(r,d)=>{r.f(d);r.p.s=2;r.p.v=d}";

pub const JS_PROMISE_FAILURE_ES5: []const u8 =
    "function(r,d){r.f(d);r.p.s=2;r.p.v=d}";

pub const JS_STREAM_CONSTRUCTOR_ARROW: []const u8 =
    "()=>{const b=[],l=[];let d=0,e=0;return{__SEROVAL_STREAM__:1,on(f){if(d){for(const x of b)f.next(x);e?f.throw(e):f.return();return()=>{}}l.push(f);return()=>{const i=l.indexOf(f);if(i>=0)l.splice(i,1)}},next(v){if(!d){b.push(v);for(const f of l)f.next(v)}},throw(v){if(!d){d=1;e=v;for(const f of l)f.throw(v)}},return(v){if(!d){d=1;for(const f of l)f.return(v)}}}}";

pub const JS_STREAM_CONSTRUCTOR_ES5: []const u8 =
    "function(){var b=[],l=[],d=0,e=0;return{__SEROVAL_STREAM__:1,on:function(f){if(d){for(var i=0;i<b.length;i++)f.next(b[i]);e?f.throw(e):f.return();return function(){}}l.push(f);return function(){var i=l.indexOf(f);if(i>=0)l.splice(i,1)}},next:function(v){if(!d){b.push(v);for(var i=0;i<l.length;i++)l[i].next(v)}},throw:function(v){if(!d){d=1;e=v;for(var i=0;i<l.length;i++)l[i].throw(v)}},return:function(v){if(!d){d=1;for(var i=0;i<l.length;i++)l[i].return(v)}}}}";

pub const JS_ITERATOR_FACTORY_ARROW: []const u8 =
    "(s)=>({[Symbol.iterator](){let i=0;return{next(){return i<s.v.length?{done:!1,value:s.v[i++]}:{done:!0,value:void 0}}}}})";

pub const JS_ITERATOR_FACTORY_ES5: []const u8 =
    "function(s){var o={};o[Symbol.iterator]=function(){var i=0;return{next:function(){return i<s.v.length?{done:!1,value:s.v[i++]}:{done:!0,value:void 0}}}};return o}";

pub const JS_ASYNC_ITERATOR_FACTORY_ARROW: []const u8 =
    "(s)=>({[Symbol.asyncIterator](){const q=[];let r=null,done=!1;s.on({next(v){r?(r({done:!1,value:v}),r=null):q.push({done:!1,value:v})},throw(e){done=!0;r?(r(Promise.reject(e)),r=null):q.push(Promise.reject(e))},return(v){done=!0;r?(r({done:!0,value:v}),r=null):q.push({done:!0,value:v})}});return{next(){if(q.length)return Promise.resolve(q.shift());if(done)return Promise.resolve({done:!0,value:void 0});return new Promise(res=>{r=res})}}}})";

pub const JS_MAP_SENTINEL: []const u8 = "Symbol(\"SEROVAL_MAP_SENTINEL\")";

pub fn emitFunctionString(
    allocator: std.mem.Allocator,
    params: []const []const u8,
    body: []const u8,
    disabled_features: u32,
): ![]u8 {
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(allocator);
    const use_arrow = isFeatureEnabled(disabled_features, FEATURE_ARROW_FUNCTION);
    if (use_arrow) {
        try buf.append(allocator, '(');
    } else {
        try buf.appendSlice(allocator, "function(");
    }
    let i: usize = 0;
    while (i < params.len) : (i += 1) {
        if (i > 0) try buf.append(allocator, ',');
        try buf.appendSlice(allocator, params[i]);
    }
    if (use_arrow) {
        try buf.appendSlice(allocator, ")=>{");
    } else {
        try buf.appendSlice(allocator, "){");
    }
    try buf.appendSlice(allocator, body);
    try buf.append(allocator, '}');
    return try buf.toOwnedSlice(allocator);
}

pub fn emitSpecialReferenceHelper(sr: SpecialReference, disabled_features: u32): []const u8 {
    const arrow = isFeatureEnabled(disabled_features, FEATURE_ARROW_FUNCTION);
    if (sr == SpecialReference.MapSentinel) return JS_MAP_SENTINEL;
    if (sr == SpecialReference.PromiseConstructor) {
        return if (arrow) JS_PROMISE_CONSTRUCTOR_ARROW else JS_PROMISE_CONSTRUCTOR_ES5;
    }
    if (sr == SpecialReference.PromiseSuccess) {
        return if (arrow) JS_PROMISE_SUCCESS_ARROW else JS_PROMISE_SUCCESS_ES5;
    }
    if (sr == SpecialReference.PromiseFailure) {
        return if (arrow) JS_PROMISE_FAILURE_ARROW else JS_PROMISE_FAILURE_ES5;
    }
    if (sr == SpecialReference.StreamConstructor) {
        return if (arrow) JS_STREAM_CONSTRUCTOR_ARROW else JS_STREAM_CONSTRUCTOR_ES5;
    }
    if (sr == SpecialReference.StreamNext) return "(s,v)=>s.next(v)";
    if (sr == SpecialReference.StreamThrow) return "(s,e)=>s.throw(e)";
    if (sr == SpecialReference.StreamReturn) return "(s,v)=>s.return(v)";
    if (sr == SpecialReference.IteratorFactory) {
        return if (arrow) JS_ITERATOR_FACTORY_ARROW else JS_ITERATOR_FACTORY_ES5;
    }
    if (sr == SpecialReference.AsyncIteratorFactory) return JS_ASYNC_ITERATOR_FACTORY_ARROW;
    return "(v)=>({__SEROVAL_SEQUENCE__:1,v})";
}

pub struct FeatureReport {
    pub uses_arrow: bool = false,
    pub uses_promise: bool = false,
    pub uses_symbol: bool = false,
    pub uses_array_values: bool = false,
    pub raw_mask: u32 = 0,
}

pub fn analyzeFeatures(feature_mask: u32): FeatureReport {
    return FeatureReport{
        uses_arrow: (feature_mask & FEATURE_ARROW_FUNCTION) != 0,
        uses_promise: (feature_mask & FEATURE_PROMISE) != 0,
        uses_symbol: (feature_mask & FEATURE_SYMBOL) != 0,
        uses_array_values: (feature_mask & FEATURE_ARRAY_PROTOTYPE_VALUES) != 0,
        raw_mask: feature_mask,
    };
}
