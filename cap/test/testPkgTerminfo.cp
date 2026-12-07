// Tests for terminfo (crates.io/terminfo@0.9.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Database,
    Value,
    Parameter,
    Context,
    expandToOwned,
    MaxColors,
    Columns,
    AutoRightMargin,
    AutoLeftMargin,
    SetAForeground,
    resolveAlias,
    booleanName,
    numberName,
    stringName,
    unescape,
    parseSource,
} from "terminfo";

test("terminfo: Database builder, aliases, and typed capabilities", () => {
    const alloc = std.testing.allocator;
    let b = Database.new(alloc);
    defer b.deinit();

    * = try b.name("xterm-256color");
    * = try b.description("xterm with 256 colors");
    const alias_list: [1][]const u8 = ["xterm-color"];
    * = try b.aliases(&alias_list);
    * = try b.set(MaxColors { value: 256 });
    * = try b.set(Columns { value: 80 });
    * = try b.set(AutoRightMargin { value: true });
    * = try b.set(SetAForeground { value: "\x1b[38;5;%p1%dm" });

    let db = try b.build();
    defer db.deinit();

    expect(std.mem.eql(u8, db.name(), "xterm-256color")).toBe(true);
    expect(std.mem.eql(u8, db.description(), "xterm with 256 colors")).toBe(true);
    expect(db.aliases().len == 1).toBe(true);
    expect(db.get(MaxColors).?.value == 256).toBe(true);
    expect(db.get(Columns).?.value == 80).toBe(true);
    expect(db.get(AutoRightMargin).?.value == true).toBe(true);
    expect(db.get(AutoLeftMargin).?.value == false).toBe(true);
    // Short alias lookup (`colors` -> `max_colors`)
    expect(db.raw("colors").?.*.eql(Value { .Number = 256 })).toBe(true);
    expect(std.mem.eql(u8, resolveAlias("setaf"), "set_a_foreground")).toBe(true);
    expect(std.mem.eql(u8, booleanName(1).?, "auto_right_margin")).toBe(true);
    expect(std.mem.eql(u8, numberName(0).?, "columns")).toBe(true);
    expect(std.mem.eql(u8, stringName(1).?, "bell")).toBe(true);
});

test("terminfo: string capability expansion VM", () => {
    const alloc = std.testing.allocator;

    const p1: [1]Parameter = [Parameter.fromInt(1)];
    const red = try expandToOwned(alloc, "\x1b[48;5;%p1%dm", &p1, null);
    defer alloc.free(red);
    expect(std.mem.eql(u8, red, "\x1b[48;5;1m")).toBe(true);

    const padded = try expandToOwned(alloc, "%p1%4d", &p1, null);
    defer alloc.free(padded);
    expect(std.mem.eql(u8, padded, "0001")).toBe(true);

    const p8: [1]Parameter = [Parameter.fromInt(8)];
    const oct = try expandToOwned(alloc, "%p1%o", &p8, null);
    defer alloc.free(oct);
    expect(std.mem.eql(u8, oct, "10")).toBe(true);

    const c_true = try expandToOwned(alloc, "%?%p1%t1%e2%;", &p1, null);
    defer alloc.free(c_true);
    expect(std.mem.eql(u8, c_true, "1")).toBe(true);

    const p0: [1]Parameter = [Parameter.fromInt(0)];
    const c_false = try expandToOwned(alloc, "%?%p1%t1%e2%;", &p0, null);
    defer alloc.free(c_false);
    expect(std.mem.eql(u8, c_false, "2")).toBe(true);

    const p3: [3]Parameter = [Parameter.fromInt(0), Parameter.fromInt(0), Parameter.fromInt(1)];
    const c_nested = try expandToOwned(alloc, "%?%p1%t%e%p2%t2%e%p3%t3%;", &p3, null);
    defer alloc.free(c_nested);
    expect(std.mem.eql(u8, c_nested, "3")).toBe(true);

    let ctx = Context.init();
    const saved = try expandToOwned(alloc, "%p1%Pa%ga%d", &p8, &ctx);
    defer alloc.free(saved);
    expect(std.mem.eql(u8, saved, "8")).toBe(true);
});

test("terminfo: compiled binary parser and source parser", () => {
    const alloc = std.testing.allocator;

    // Minimal valid 16-bit compiled terminfo binary:
    // magic=0x011A, name_size=10 ("foo|bar\0" -> 8 bytes), bool_count=2, num_count=1, str_count=0, table_size=0
    const bin: [24]u8 = [
        0x1A, 0x01, // magic 16-bit
        0x08, 0x00, // name_size = 8 ("foo|bar\0")
        0x02, 0x00, // bool_count = 2
        0x01, 0x00, // num_count = 1 (columns = 80)
        0x00, 0x00, // str_count = 0
        0x00, 0x00, // table_size = 0
        'f', 'o', 'o', '|', 'b', 'a', 'r', 0x00, // names (8 bytes)
        0x00, 0x01, // booleans: auto_left_margin=false, auto_right_margin=true (8+2=10 even, no pad)
        0x50, 0x00, // columns = 80
    ];

    let db = try Database.fromBuffer(alloc, &bin);
    defer db.deinit();
    expect(std.mem.eql(u8, db.name(), "foo")).toBe(true);
    expect(std.mem.eql(u8, db.description(), "bar")).toBe(true);
    expect(db.get(AutoRightMargin).?.value == true).toBe(true);
    expect(db.get(Columns).?.value == 80).toBe(true);

    const unesc = try unescape(alloc, "\\E[31m^G");
    defer alloc.free(unesc);
    expect(unesc.len == 7 and unesc[0] == 0x1B and unesc[6] == 0x07).toBe(true);

    const src_res = (try parseSource(alloc, "# hello comment\n")).?;
    expect(src_res.rest.len == 0).toBe(true);
});
