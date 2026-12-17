// Source: cp/cap/test/test_command_tag_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { Tag, fromSubcommand } from "cap:cli";

test("command_tag: subcommand lookup & telemetry char", () => {
    const inst = fromSubcommand("install").?;
    const alias_i = fromSubcommand("i").?;
    expect_eq(inst == alias_i, true);
    expect_eq(inst.char(), 'i');
    expect_eq(Tag.BuildCommand.char(), 'b');
    expect_eq(Tag.TestCommand.char(), 't');
    expect_eq(fromSubcommand("nonexistent") == null, true);
});

test("command_tag: NPM & global config predicates", () => {
    expect_eq(Tag.InstallCommand.isNPMRelated(), true);
    expect_eq(Tag.AddCommand.readGlobalConfig(), true);
    expect_eq(Tag.AuditCommand.isNPMRelated(), true);
    expect_eq(Tag.BuildCommand.isNPMRelated(), false);
    expect_eq(Tag.HelpCommand.readGlobalConfig(), false);
});

test("command_tag: loadsConfig vs alwaysLoadsConfig & usesGlobalOptions", () => {
    expect_eq(Tag.RunCommand.loadsConfig(), true);
    expect_eq(Tag.RunCommand.alwaysLoadsConfig(), false);
    expect_eq(Tag.BuildCommand.alwaysLoadsConfig(), true);
    expect_eq(Tag.RunCommand.usesGlobalOptions(), true);
    expect_eq(Tag.InstallCommand.usesGlobalOptions(), false);
});

test("command_tag: cap.command_tag dynamic mount", () => {
    const t = cap.cli.fromSubcommand("publish").?;
    expect_eq(t.char(), 'k');
    expect_eq(t.isNPMRelated(), true);
});
