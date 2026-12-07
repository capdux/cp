// Tests for is-generator-fn (npm/is-generator-fn@3.0.0)
import { test, expect } from "cap:test";
import { FnValue, isGeneratorFunction, isGeneratorSource } from "is-generator-fn";

test("is-generator-fn: generator ctor, toString tag, and source", () => {
    expect(isGeneratorFunction(FnValue{ is_fn: true, ctor_name: "GeneratorFunction", tag: "", source: "" })).toBe(true);
    expect(isGeneratorFunction(FnValue{ is_fn: true, ctor_name: "", tag: "[object GeneratorFunction]", source: "" })).toBe(true);
    expect(isGeneratorFunction(FnValue{ is_fn: true, ctor_name: "Function", tag: "[object Function]", source: "function* gen() { yield 1; }" })).toBe(true);
    expect(isGeneratorFunction(FnValue{ is_fn: true, ctor_name: "Function", tag: "[object Function]", source: "  function * gen() {}" })).toBe(true);
    expect(isGeneratorSource("async function* stream() {}")).toBe(true);
});

test("is-generator-fn: non-generator functions and non-functions", () => {
    expect(isGeneratorFunction(FnValue{ is_fn: false, ctor_name: "GeneratorFunction", tag: "[object GeneratorFunction]", source: "function* g(){}" })).toBe(false);
    expect(isGeneratorFunction(FnValue{ is_fn: true, ctor_name: "Function", tag: "[object Function]", source: "function normal() {}" })).toBe(false);
    expect(isGeneratorSource("() => 42")).toBe(false);
});
