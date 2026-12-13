// cap/test/testPkgBon.cp — Comprehensive tests for bon package
import { test, expect } from "cap:test";
import {
    MemberState,
    SetMarker,
    UnsetMarker,
    BuilderState,
    BuilderErrorKind,
    BuilderDiagnostic,
    diagnosticMessageForKind,
    MapBuilder,
    SetBuilder,
    bonVec,
    bonSet,
    CfgContext,
    cfgEvalAll,
    cfgEvalAny,
    cfgEvalNot,
    VisibilityString,
    BuilderAttrConfig,
} from "bon";

test("bon: BuilderState enforces required, optional, and overwritable invariants", () => {
    let st = BuilderState.new("HttpRequestBuilder");
    defer st.deinit();

    st.addRequired("url");
    st.addRequired("method");
    st.addOptional("timeout_ms", "5000");

    expect(st.isComplete()).toBe(false);
    expect(st.missingRequiredCount() == 2).toBe(true);
    expect(st.isMemberUnset("url")).toBe(true);

    expect(st.setMember("url", "https://example.com") == 0).toBe(true);
    expect(st.isMemberSet("url")).toBe(true);
    // Not overwritable by default -> returns -2
    expect(st.setMember("url", "https://other.com") == -2).toBe(true);
    // Unknown member -> returns -1
    expect(st.setMember("nonexistent", "x") == -1).toBe(true);

    expect(st.setOverwritable("url", true)).toBe(true);
    expect(st.setMember("url", "https://updated.com") == 0).toBe(true);

    expect(st.setMember("method", "POST") == 0).toBe(true);
    expect(st.isComplete()).toBe(true);
    expect(st.getValue("timeout_ms") == "5000").toBe(true);
    expect(st.getValue("url") == "https://updated.com").toBe(true);

    let set_m = SetMarker.of("url");
    let unset_m = UnsetMarker.of("body");
    expect(set_m.isSet()).toBe(true);
    expect(unset_m.isUnset()).toBe(true);
});

test("bon: better_errors diagnostics and IDE attribute configs", () => {
    let d1 = BuilderDiagnostic.memberNotSet("UserBuilder", "email");
    let d2 = BuilderDiagnostic.memberAlreadySet("UserBuilder", "id");
    expect(d1.isStateError()).toBe(true);
    expect(d2.kind == BuilderErrorKind.MemberAlreadySet).toBe(true);
    expect(diagnosticMessageForKind(BuilderErrorKind.UnknownMember).len > 0).toBe(true);

    let cfg = BuilderAttrConfig.forStruct("UserBuilder");
    expect(cfg.finish_fn.name == "build").toBe(true);
    expect(cfg.start_fn.name == "builder").toBe(true);
    expect(cfg.builder_type.vis.isValid()).toBe(true);
    let priv_vis = VisibilityString.privateVis();
    expect(priv_vis.isValid()).toBe(true);
});

test("bon: collections (MapBuilder, SetBuilder, bonVec, bonSet) and cfg_eval", () => {
    let mb = MapBuilder.new();
    defer mb.deinit();
    expect(mb.insert("host", "localhost")).toBe(true);
    expect(mb.insert("port", "8080")).toBe(true);
    expect(mb.insert("host", "127.0.0.1")).toBe(false);
    expect(mb.len() == 2).toBe(true);
    expect(mb.get("host") == "127.0.0.1").toBe(true);
    expect(mb.containsKey("port")).toBe(true);

    let sb = bonSet(["alpha", "beta", "alpha", "gamma"]);
    defer sb.deinit();
    expect(sb.len() == 3).toBe(true);
    expect(sb.contains("beta")).toBe(true);

    let v = bonVec(["-i", "in.mp4", "-y", "out.mp4"]);
    defer v.deinit();
    expect(v.len == 4).toBe(true);

    let ctx = CfgContext.new();
    defer ctx.deinit();
    ctx.enableFlag("unix");
    ctx.enableFeature("std");
    expect(ctx.hasFlag("unix")).toBe(true);
    expect(ctx.hasFeature("std")).toBe(true);
    expect(cfgEvalAll([ctx.hasFlag("unix"), ctx.hasFeature("std")])).toBe(true);
    expect(cfgEvalAny([false, ctx.hasFeature("std")])).toBe(true);
    expect(cfgEvalNot(ctx.hasFeature("no_std"))).toBe(true);
});
