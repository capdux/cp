// Tests for inflections (crates.io/inflections@1.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    toLowerCase,
    isLowerCase,
    toUpperCase,
    isUpperCase,
    toSentenceCase,
    isSentenceCase,
    toTitleCase,
    isTitleCase,
    toCamelCase,
    isCamelCase,
    toPascalCase,
    isPascalCase,
    toKebabCase,
    isKebabCase,
    toTrainCase,
    isTrainCase,
    toSnakeCase,
    isSnakeCase,
    toConstantCase,
    isConstantCase,
    ordinalize,
    deordinalize,
    Inflect,
    CaseStyle,
    convertCase,
    isCase,
} from "inflections";

test("inflections: all 10 case conversions from various inputs", () => {
    const alloc = std.testing.allocator;
    const samples: [9][]const u8 = [
        "hello world",
        "HELLO WORLD",
        "Hello World",
        "helloWorld",
        "HelloWorld",
        "hello-world",
        "Hello-World",
        "hello_world",
        "HELLO_WORLD",
    ];

    for (i of 0..samples.len) {
        const s = samples[i];

        const sent = try toSentenceCase(alloc, s);
        defer alloc.free(sent);
        expect(std.mem.eql(u8, sent, "hello world")).toBe(true);

        const title = try toTitleCase(alloc, s);
        defer alloc.free(title);
        expect(std.mem.eql(u8, title, "Hello World")).toBe(true);

        const camel = try toCamelCase(alloc, s);
        defer alloc.free(camel);
        expect(std.mem.eql(u8, camel, "helloWorld")).toBe(true);

        const pascal = try toPascalCase(alloc, s);
        defer alloc.free(pascal);
        expect(std.mem.eql(u8, pascal, "HelloWorld")).toBe(true);

        const kebab = try toKebabCase(alloc, s);
        defer alloc.free(kebab);
        expect(std.mem.eql(u8, kebab, "hello-world")).toBe(true);

        const train = try toTrainCase(alloc, s);
        defer alloc.free(train);
        expect(std.mem.eql(u8, train, "Hello-World")).toBe(true);

        const snake = try toSnakeCase(alloc, s);
        defer alloc.free(snake);
        expect(std.mem.eql(u8, snake, "hello_world")).toBe(true);

        const constant = try toConstantCase(alloc, s);
        defer alloc.free(constant);
        expect(std.mem.eql(u8, constant, "HELLO_WORLD")).toBe(true);
    }
});

test("inflections: is_* predicates and lower/upper case", () => {
    const alloc = std.testing.allocator;

    const lo = try toLowerCase(alloc, "Hello-World");
    defer alloc.free(lo);
    expect(std.mem.eql(u8, lo, "hello-world")).toBe(true);
    expect(isLowerCase("hello-world")).toBe(true);
    expect(isLowerCase("Hello-World")).toBe(false);

    const up = try toUpperCase(alloc, "hello_world");
    defer alloc.free(up);
    expect(std.mem.eql(u8, up, "HELLO_WORLD")).toBe(true);
    expect(isUpperCase("HELLO_WORLD")).toBe(true);
    expect(isUpperCase("hello_world")).toBe(false);

    expect(try isSentenceCase(alloc, "hello world")).toBe(true);
    expect(try isSentenceCase(alloc, "Hello World")).toBe(false);
    expect(try isTitleCase(alloc, "Hello World")).toBe(true);
    expect(try isCamelCase(alloc, "helloWorld")).toBe(true);
    expect(try isPascalCase(alloc, "HelloWorld")).toBe(true);
    expect(try isKebabCase(alloc, "hello-world")).toBe(true);
    expect(try isTrainCase(alloc, "Hello-World")).toBe(true);
    expect(try isSnakeCase(alloc, "hello_world")).toBe(true);
    expect(try isConstantCase(alloc, "HELLO_WORLD")).toBe(true);
});

test("inflections: ordinalize, deordinalize, Inflect wrapper, and CaseStyle", () => {
    const alloc = std.testing.allocator;

    const o1 = try ordinalize(alloc, "1");
    defer alloc.free(o1);
    expect(std.mem.eql(u8, o1, "1st")).toBe(true);

    const o2 = try ordinalize(alloc, "2");
    defer alloc.free(o2);
    expect(std.mem.eql(u8, o2, "2nd")).toBe(true);

    const o3 = try ordinalize(alloc, "3");
    defer alloc.free(o3);
    expect(std.mem.eql(u8, o3, "3rd")).toBe(true);

    const o11 = try ordinalize(alloc, "11");
    defer alloc.free(o11);
    expect(std.mem.eql(u8, o11, "11th")).toBe(true);

    const o23 = try ordinalize(alloc, "23");
    defer alloc.free(o23);
    expect(std.mem.eql(u8, o23, "23rd")).toBe(true);

    const d1 = try deordinalize(alloc, "23rd");
    defer alloc.free(d1);
    expect(std.mem.eql(u8, d1, "23")).toBe(true);

    const d2 = try deordinalize(alloc, "hello");
    defer alloc.free(d2);
    expect(std.mem.eql(u8, d2, "hello")).toBe(true);

    const wrapped = try Inflect.of("foo_bar_baz").toCamelCase(alloc);
    defer alloc.free(wrapped);
    expect(std.mem.eql(u8, wrapped, "fooBarBaz")).toBe(true);

    const dispatched = try convertCase(alloc, "foo_bar", CaseStyle.Train);
    defer alloc.free(dispatched);
    expect(std.mem.eql(u8, dispatched, "Foo-Bar")).toBe(true);
    expect(try isCase(alloc, "Foo-Bar", CaseStyle.Train)).toBe(true);
});
