// cap/test/testPkgRemoveAccents.cp — Tests for remove-accents package
import { test, expect } from "cap:test";
import { removeAccents, remove, hasAccents, has } from "remove-accents";

const std = @import("std");

test("remove-accents: full upstream accented character suite", () => {
    const alloc = std.heap.page_allocator;
    const input = "ÀÁÂÃÄÅẤẮÆẦẰẢẠẨẪẬÇḈÈÉÊËẾḖỀḔẺẼẸỂỄỆÌÍÎÏḮỈỊÐÑÒÓÔÕÖØỐṌṒỎỌỔỖỘỜỞỠỚỢÙÚÛÜỦỤỬỮỰÝàáâãäåấắæầằảạẩẫậçḉèéêëếḗềḕẻẽẹểễệìíîïḯỉịñòóôõöøốṍṓỏọổỗộờởỡớợùúûüủụửữựýÿĀāĂăĄąĆćĈĉĊċČčĎďĐđĒēĔĕĖėĘęĚěĜĝĞğĠġĢģǴǵĤĥĦħĨĩĪīĬĭĮįİıĲĳĴĵĶķḰḱĹĺĻļĽľĿŀŁłḾḿŃńŅņŇňŉŌōŎŏŐőŒœŔŕŖŗŘřŚśŜŝŞşŠšŢţŤťŦŧŨũŪūŬŭŮůŰűŲųŴŵẂẃŶŷŸŹźŻżŽžſƒƠơƯưǍǎǏǐǑǒǓǔǕǖǗǘǙǚǛǜỨứṸṹǺǻǼǽǾǿðÞþṔṕṤṥX́x́ЃѓЌќA̋a̋E̋e̋I̋i̋ǸǹỒồṐṑỪừẀẁỲỳȀȁȄȅȈȉȌȍȐȑȔȕẲẴẶḜẳẵặḝC̆c̆ḪḫK̆k̆M̆m̆N̆n̆P̆p̆R̆r̆T̆t̆V̆v̆X̆x̆Y̆y̆ȂȆȊȎȃȇȋȏȒȓȖȗșțȘȚB̌b̌F̌f̌ǦǧȞȟJ̌ǰǨǩM̌m̌P̌p̌Q̌q̌ṦṧV̌v̌W̌w̌X̌x̌Y̌y̌A̧a̧B̧b̧ḐḑȨȩƐ̧ɛ̧ḨḩI̧i̧Ɨ̧ɨ̧M̧m̧O̧o̧Q̧q̧U̧u̧X̧x̧Z̧z̧";
    const expected = "AAAAAAAAAEAAAAAAACCEEEEEEEEEEEEEEIIIIIIIDNOOOOOOOOOOOOOOOOOOOUUUUUUUUUYaaaaaaaaaeaaaaaaacceeeeeeeeeeeeeeiiiiiiinooooooooooooooooooouuuuuuuuuyyAaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgGgHhHhIiIiIiIiIiIJijJjKkKkLlLlLlLlllMmNnNnNnnOoOoOoOEoeRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwWwYyYZzZzZzsfOoUuAaIiOoUuUuUuUuUuUuUuAaAEaeOodTHthPpSsXxГгКкAaEeIiNnOoOoUuWwYyAaEeIiOoRrUuAAAEaaaeCcHhKkMmNnPpRrTtVvXxYyAEIOaeioRrUustSTBbFfGgHhJjKkMmPpQqSsVvWwXxYyAaBbDdEeEeHhIiIiMmOoQqUuXxZz";

    const out = try removeAccents(alloc, input);
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, expected)).toBe(true);
});

test("remove-accents: cyrillic, non-accented, eszett, has/remove aliases", () => {
    const alloc = std.heap.page_allocator;

    const cyr = try removeAccents(alloc, "ЁёЙй");
    defer alloc.free(cyr);
    expect(std.mem.eql(u8, cyr, "ЕеИи")).toBe(true);

    const plain = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz123456789.,:;~`!@#$%^&*()-_=+[]{}'\"|\\<>?/eEиИ";
    const plainOut = try removeAccents(alloc, plain);
    defer alloc.free(plainOut);
    expect(std.mem.eql(u8, plainOut, plain)).toBe(true);

    expect(has("À")).toBe(true);
    expect(has("Löwe")).toBe(true);
    expect(hasAccents("A")).toBe(false);
    expect(hasAccents("Panther")).toBe(false);

    const cat = try remove(alloc, "cat");
    defer alloc.free(cat);
    expect(std.mem.eql(u8, cat, "cat")).toBe(true);

    const poke = try remove(alloc, "Pokémon");
    defer alloc.free(poke);
    expect(std.mem.eql(u8, poke, "Pokemon")).toBe(true);

    const strasse = try remove(alloc, "Straße");
    defer alloc.free(strasse);
    expect(std.mem.eql(u8, strasse, "Straße")).toBe(true);
});
