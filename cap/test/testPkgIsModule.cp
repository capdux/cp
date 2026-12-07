// Tests for is-module (npm/is-module@1.0.0)
import { test, expect } from "cap:test";
import { isModule } from "is-module";

test("is-module: detects ES6 import and export statements", () => {
    expect(isModule("import foo from 'bar';")).toBe(true);
    expect(isModule("import 'polyfill';")).toBe(true);
    expect(isModule("export default function() {}")).toBe(true);
    expect(isModule("export const x = 1;")).toBe(true);
    expect(isModule("export { a, b };")).toBe(true);
    expect(isModule("export * from \"./mod\";")).toBe(true);
    expect(isModule("const x = require('foo'); module.exports = x;")).toBe(false);
    expect(isModule("function hello() { return 42; }")).toBe(false);
});
