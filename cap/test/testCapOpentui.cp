// Native regression tests for @cap/opentui v0.1.0 (anomalyco/opentui 56d3791)
// Exercises ot_context_abi_version, OtContext + OtSession + OtSceneNode layout,
// OtTextBuffer / OtEditBuffer / OtSyntaxStyle round-trip, OtMarkdown incremental render,
// and verifies 0B leaks under std.testing.allocator + native arena stats.

const std = @import("std");
import { test, expect } from "cap:test";
import {
    ABI_VERSION,
    WIDTH_METHOD_UNICODE,
    otAbiVersion,
    otArenaAllocatedBytes,
    otAllocatorStats,
    OtColor,
    OtContext,
    OtSession,
    OtSceneNode,
    OtSyntaxStyle,
    OtTextBuffer,
    OtEditBuffer,
    OtMarkdown,
} from "../../packages/@cap/opentui/src/index.cp";

test("opentui: ABI version, Context/Session/SceneNode layout, Text/EditBuffer, Markdown & 0B leaks", () => {
    const alloc = std.testing.allocator;

    expect(otAbiVersion()).toBe(ABI_VERSION);
    expect(otAbiVersion() >= 2).toBe(true);

    {
        let ctx = OtContext.createDefault()?;
        expect(ctx.isAlive()).toBe(true);

        let sess = OtSession.create(ctx, 4096, 16, 65536, 16)?;
        sess.attachRenderer(80, 24, true)?;
        let root = OtSceneNode.createRoot(ctx, sess, 1)?;
        let box_node = OtSceneNode.createBox(ctx, sess, 2)?;
        box_node.setWidthPt(40.0)?;
        box_node.setHeightPt(10.0)?;
        box_node.moveTo(root, 0)?;

        // SyntaxStyle + TextBuffer + EditBuffer round-trip
        let style = OtSyntaxStyle.create(ctx)?;
        const sid = style.register("keyword", OtColor.rgb(86, 156, 214, 255).toWords(), null, 1)?;
        expect(style.resolve("keyword")?).toBe(sid);
        expect(style.count()? >= 1).toBe(true);

        let tb = OtTextBuffer.create(ctx, WIDTH_METHOD_UNICODE, 0)?;
        tb.setSyntaxStyle(style.rawHandle())?;
        tb.setText("hello opentui")?;
        tb.append(" from cp")?;
        const tb_txt = tb.getText(alloc)?;
        expect(tb_txt.asSlice()).toEqual("hello opentui from cp");

        let eb = OtEditBuffer.create(ctx, WIDTH_METHOD_UNICODE, 0)?;
        eb.setSyntaxStyle(style.rawHandle())?;
        eb.setText("line1\nline2", false)?;
        eb.setCursor(0, 5)?;
        eb.insertText("!")?;
        const eb_txt = eb.getText(alloc)?;
        expect(eb_txt.asSlice()).toEqual("line1!\nline2");

        // Incremental Markdown renderer
        let md = OtMarkdown.create(ctx, 0, style.rawHandle())?;
        * = md.append("# Title\n\nBody text\n")?;
        * = md.finish()?;
        const md_src = md.getSource(alloc)?;
        expect(std.mem.indexOf(u8, md_src.asSlice(), "# Title") != null).toBe(true);
        const leaf0 = md.readLeaf(alloc, 0)?;
        expect(leaf0.text()).toEqual("# Title");

        // Explicit reverse-order teardown before Context drops
        md.deinit();
        eb.deinit();
        tb.deinit();
        style.deinit();
        box_node.deinit();
        root.deinit();
        sess.deinit();
        ctx.deinit();
    }

    // Native arena should be cleanly zero after all handles are destroyed
    expect(otArenaAllocatedBytes()).toBe(0);
    const stats = otAllocatorStats();
    expect(stats.active_allocations).toBe(0);
});
