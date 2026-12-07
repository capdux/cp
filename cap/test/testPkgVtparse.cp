// Tests for vtparse (crates.io/vtparse@0.7.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    VTParser,
    CollectingVTActor,
    CsiParam,
    Action,
    State,
} from "vtparse";

test("vtparse: printable ASCII, C0 controls, and UTF-8 sequences", () => {
    const alloc = std.testing.allocator;
    let parser = VTParser.init(alloc);
    defer parser.deinit();

    let actor = CollectingVTActor.init(alloc);
    defer actor.deinit();

    parser.parse("Hi\n😀", &actor);
    expect(parser.isGround()).toBe(true);
    expect(actor.len()).toBe(4);

    expect(actor.items()[0] == .print && actor.items()[0].print == 'H').toBe(true);
    expect(actor.items()[1] == .print && actor.items()[1].print == 'i').toBe(true);
    expect(actor.items()[2] == .execute_c0_or_c1 && actor.items()[2].execute_c0_or_c1 == '\n').toBe(true);
    expect(actor.items()[3] == .print && actor.items()[3].print == 0x1F600).toBe(true);
});

test("vtparse: CSI parameters, private markers, and colon subparameters", () => {
    const alloc = std.testing.allocator;
    let parser = VTParser.init(alloc);
    defer parser.deinit();

    let actor = CollectingVTActor.init(alloc);
    defer actor.deinit();

    // SGR bold + red: ESC [ 1 ; 31 m
    parser.parse("\x1b[1;31m", &actor);
    expect(actor.len()).toBe(1);
    const csi = actor.items()[0].csi_dispatch;
    expect(csi.byte).toBe('m');
    expect(csi.params.len).toBe(3);
    expect(csi.params[0].asInteger().?).toBe(1);
    expect(csi.params[1].eql(.{ .p = ';' })).toBe(true);
    expect(csi.params[2].asInteger().?).toBe(31);

    // DECSET: ESC [ ? 2004 h
    actor.clear();
    parser.parse("\x1b[?2004h", &actor);
    expect(actor.len()).toBe(1);
    const decset = actor.items()[0].csi_dispatch;
    expect(decset.byte).toBe('h');
    expect(decset.params.len).toBe(2);
    expect(decset.params[0].eql(.{ .p = '?' })).toBe(true);
    expect(decset.params[1].asInteger().?).toBe(2004);
});

test("vtparse: OSC string terminated by BEL and ST, plus UTF-8 in OSC", () => {
    const alloc = std.testing.allocator;
    let parser = VTParser.init(alloc);
    defer parser.deinit();

    let actor = CollectingVTActor.init(alloc);
    defer actor.deinit();

    // OSC 0 ; title BEL
    parser.parse("\x1b]0;Hello 世界\x07", &actor);
    expect(parser.isGround()).toBe(true);
    expect(actor.len()).toBe(1);
    const osc = actor.items()[0].osc_dispatch;
    expect(osc.len).toBe(2);
    expect(std.mem.eql(u8, osc[0], "0")).toBe(true);
    expect(std.mem.eql(u8, osc[1], "Hello 世界")).toBe(true);
});

test("vtparse: DCS hook/put/unhook and APC payload", () => {
    const alloc = std.testing.allocator;
    let parser = VTParser.init(alloc);
    defer parser.deinit();

    let actor = CollectingVTActor.init(alloc);
    defer actor.deinit();

    // DCS: ESC P 1 $ q data ESC \
    parser.parse("\x1bP1$qAB\x1b\\", &actor);
    expect(parser.isGround()).toBe(true);
    expect(actor.len()).toBe(5); // dcs_hook, dcs_put('A'), dcs_put('B'), dcs_unhook, esc_dispatch('\\')
    expect(actor.items()[0] == .dcs_hook).toBe(true);
    expect(actor.items()[0].dcs_hook.byte).toBe('q');
    expect(actor.items()[1] == .dcs_put && actor.items()[1].dcs_put == 'A').toBe(true);
    expect(actor.items()[2] == .dcs_put && actor.items()[2].dcs_put == 'B').toBe(true);
    expect(actor.items()[3] == .dcs_unhook).toBe(true);

    // APC: ESC _ G a=q ESC \
    actor.clear();
    parser.parse("\x1b_Ga=q\x1b\\", &actor);
    expect(parser.isGround()).toBe(true);
    expect(actor.items()[0] == .apc_dispatch).toBe(true);
    expect(std.mem.eql(u8, actor.items()[0].apc_dispatch, "Ga=q")).toBe(true);
});
