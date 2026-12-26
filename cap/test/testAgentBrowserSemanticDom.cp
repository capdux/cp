// Comprehensive Tests for @agent/browser v0.2.0 Semantic DOM/AXTree Pruning,
// Set-of-Mark (SoM) Annotation & Multi-Signal Self-Healing Element Locator.
// Uses std.testing.allocator for strict 0-byte memory leak verification.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    DomRect,
    PruneConfig,
    RawDomElement,
    SemanticSnapshot,
    SomAnnotation,
    LocatorFingerprint,
    HealedCandidate,
    SIGNAL_TEST_ID,
    SIGNAL_CSS_SELECTOR,
    SIGNAL_ROLE_TAG,
    SIGNAL_TEXT_LABEL,
    SIGNAL_ANCESTOR_PATH,
    SIGNAL_SPATIAL_PROXIMITY,
    pruneDomToSemanticSnapshot,
    renderCompactLlmTree,
    healElementLocator,
} from "../../packages/@agent/browser/src/index.cp";

fn main() {
    test("1. DomRect geometry + visibility, offscreen & high z-index modal occlusion pruning", () => {
        const alloc = std.testing.allocator;

        const r1 = DomRect { x: 100.0, y: 100.0, width: 100.0, height: 50.0 };
        const r2 = DomRect { x: 150.0, y: 100.0, width: 100.0, height: 50.0 };
        const r3 = DomRect { x: 500.0, y: 500.0, width: 40.0, height: 40.0 };
        expect(r1.area() == 5000.0);
        expect(r1.centerX() == 150.0);
        expect(r1.centerY() == 125.0);
        expect(r1.intersects(r2));
        expect(!r1.intersects(r3));
        expect(r1.overlapRatio(r2) > 0.49 && r1.overlapRatio(r2) < 0.51);

        const cfg = PruneConfig {
            viewport: DomRect { x: 0.0, y: 0.0, width: 1280.0, height: 800.0 },
            min_box_px: 2.0,
            occlusion_threshold: 0.85,
            max_text_len: 120,
            include_non_interactive_headings: true,
            max_output_nodes: 256,
        };

        const raw_nodes: [8]RawDomElement = [
            // 0: invisible node -> pruned_invisible
            RawDomElement {
                node_id: 10,
                tag: "button",
                role: "button",
                text: "Hidden Action",
                css_selector: "#hidden-btn",
                bounds: DomRect { x: 100.0, y: 100.0, width: 120.0, height: 40.0 },
                z_index: 0,
                visible: false,
                interactive: true,
            },
            // 1: sub-pixel / zero-size node -> pruned_invisible
            RawDomElement {
                node_id: 11,
                tag: "button",
                role: "button",
                text: "Pixel Tracker",
                css_selector: "#tiny-btn",
                bounds: DomRect { x: 50.0, y: 50.0, width: 1.0, height: 1.0 },
                z_index: 0,
                visible: true,
                interactive: true,
            },
            // 2: offscreen below viewport -> pruned_offscreen
            RawDomElement {
                node_id: 12,
                tag: "a",
                role: "link",
                text: "Footer Terms",
                css_selector: "a.footer-terms",
                bounds: DomRect { x: 40.0, y: 1200.0, width: 140.0, height: 30.0 },
                z_index: 0,
                visible: true,
                interactive: true,
            },
            // 3: background button covered by modal backdrop (z_index 0 < 100) -> pruned_occluded
            RawDomElement {
                node_id: 13,
                tag: "button",
                role: "button",
                text: "Background Buy",
                css_selector: "#bg-buy",
                bounds: DomRect { x: 350.0, y: 260.0, width: 140.0, height: 44.0 },
                z_index: 0,
                visible: true,
                interactive: true,
            },
            // 4: visible non-occluded top-bar heading outside modal area -> kept (mark_id = 0)
            RawDomElement {
                node_id: 14,
                tag: "h1",
                role: "heading",
                text: "Checkout Summary",
                css_selector: "h1.page-title",
                bounds: DomRect { x: 40.0, y: 20.0, width: 320.0, height: 36.0 },
                z_index: 0,
                visible: true,
                interactive: false,
            },
            // 5: high z-index modal dialog surface (non-interactive occluder covering 200..800 x 150..600)
            RawDomElement {
                node_id: 15,
                tag: "div",
                role: "dialog",
                text: "",
                css_selector: "div.confirm-modal",
                bounds: DomRect { x: 200.0, y: 150.0, width: 600.0, height: 450.0 },
                z_index: 100,
                visible: true,
                interactive: false,
            },
            // 6: modal confirm button (same z_index=100, drawn AFTER backdrop) -> kept (mark_id = 1)
            RawDomElement {
                node_id: 16,
                tag: "button",
                role: "button",
                text: "Submit",
                css_selector: "#submit-btn",
                bounds: DomRect { x: 360.0, y: 290.0, width: 120.0, height: 40.0 },
                z_index: 100,
                visible: true,
                interactive: true,
            },
            // 7: modal cancel button (z_index=101) -> kept (mark_id = 2)
            RawDomElement {
                node_id: 17,
                tag: "button",
                role: "button",
                text: "Cancel",
                css_selector: "#cancel-btn",
                bounds: DomRect { x: 500.0, y: 290.0, width: 100.0, height: 40.0 },
                z_index: 101,
                visible: true,
                interactive: true,
            },
        ];

        let snap = try pruneDomToSemanticSnapshot(alloc, &raw_nodes, cfg);
        defer snap.deinit();

        expect_eq(snap.raw_count, 8);
        expect_eq(snap.pruned_invisible, 2);
        expect_eq(snap.pruned_offscreen, 1);
        expect_eq(snap.pruned_occluded, 1);
        expect_eq(snap.kept_count, 3);
        expect_eq(snap.nodeCount(), 3);
        expect_eq(snap.somCount(), 2);

        // Verify compact sequential Set-of-Mark IDs 1..2 and center coordinates
        if (som1 := snap.findSomByMarkId(1)) {
            expect_eq(som1.node_id, 16);
            expect(som1.center_x == 420.0);
            expect(som1.center_y == 310.0);
            expect(std.mem.eql(u8, som1.label, "Submit"));
            expect(std.mem.eql(u8, som1.css_selector, "#submit-btn"));
        } else {
            expect(false);
        }

        if (som2 := snap.findSomByMarkId(2)) {
            expect_eq(som2.node_id, 17);
            expect(som2.center_x == 550.0);
            expect(som2.center_y == 310.0);
            expect(std.mem.eql(u8, som2.label, "Cancel"));
        } else {
            expect(false);
        }
    });

    test("2. renderCompactLlmTree format & strict max_chars truncation guardrail", () => {
        const alloc = std.testing.allocator;
        const cfg = PruneConfig {
            viewport: DomRect { x: 0.0, y: 0.0, width: 1280.0, height: 800.0 },
            include_non_interactive_headings: true,
        };

        const raw_nodes: [3]RawDomElement = [
            RawDomElement {
                node_id: 101,
                tag: "button",
                role: "button",
                text: "Submit",
                css_selector: "#submit-btn",
                bounds: DomRect { x: 360.0, y: 290.0, width: 120.0, height: 40.0 },
                visible: true,
                interactive: true,
            },
            RawDomElement {
                node_id: 102,
                tag: "input",
                role: "textbox",
                aria_label: "Work Email",
                css_selector: "input[name=email]",
                bounds: DomRect { x: 200.0, y: 200.0, width: 240.0, height: 36.0 },
                visible: true,
                interactive: true,
            },
            RawDomElement {
                node_id: 103,
                tag: "a",
                role: "link",
                text: "Billing Documentation",
                css_selector: "a.billing-docs",
                bounds: DomRect { x: 50.0, y: 600.0, width: 180.0, height: 24.0 },
                visible: true,
                interactive: true,
            },
        ];

        let snap = try pruneDomToSemanticSnapshot(alloc, &raw_nodes, cfg);
        defer snap.deinit();

        // Full render check
        let full = try renderCompactLlmTree(alloc, &snap, 1024);
        defer full.deinit();
        expect(std.mem.indexOf(u8, full.asSlice(), "[1] button \"Submit\" @(420,310) #submit-btn") != null);
        expect(std.mem.indexOf(u8, full.asSlice(), "[2] textbox \"Work Email\" @(320,218) input[name=email]") != null);
        expect(std.mem.indexOf(u8, full.asSlice(), "[3] link \"Billing Documentation\"") != null);

        // Tight budget truncation guardrail (must never exceed max_chars)
        let tight = try renderCompactLlmTree(alloc, &snap, 60);
        defer tight.deinit();
        expect(tight.length() <= 60);
        expect(std.mem.indexOf(u8, tight.asSlice(), "[1] button \"Submit\"") != null);
        expect(std.mem.indexOf(u8, tight.asSlice(), "...") != null);

        // Tiny budget edge case (smaller than first line)
        let tiny = try renderCompactLlmTree(alloc, &snap, 16);
        defer tiny.deinit();
        expect(tiny.length() <= 16);

        // Zero budget returns empty buffer
        let empty = try renderCompactLlmTree(alloc, &snap, 0);
        defer empty.deinit();
        expect_eq(empty.length(), 0);
    });

    test("3. healElementLocator exact test_id / css_selector fast paths", () => {
        const alloc = std.testing.allocator;
        const cfg = PruneConfig {};

        const raw_nodes: [2]RawDomElement = [
            RawDomElement {
                node_id: 201,
                tag: "button",
                role: "button",
                text: "Save Changes",
                test_id: "profile-save-btn",
                css_selector: "button.v2-save",
                bounds: DomRect { x: 300.0, y: 400.0, width: 120.0, height: 40.0 },
                visible: true,
                interactive: true,
            },
            RawDomElement {
                node_id: 202,
                tag: "button",
                role: "button",
                text: "Reset Form",
                css_selector: "#reset-form",
                bounds: DomRect { x: 440.0, y: 400.0, width: 110.0, height: 40.0 },
                visible: true,
                interactive: true,
            },
        ];

        let snap = try pruneDomToSemanticSnapshot(alloc, &raw_nodes, cfg);
        defer snap.deinit();

        // Exact test_id match even when css_selector changed
        const fp_tid = LocatorFingerprint {
            role: "button",
            tag: "button",
            text: "Save",
            test_id: "profile-save-btn",
            css_selector: "#legacy-save-btn",
            prev_bounds: DomRect { x: 310.0, y: 405.0, width: 120.0, height: 40.0 },
        };
        let owned_hit = (try healElementLocator(alloc, fp_tid, &snap, 7000)).?;
        defer owned_hit.deinit();
        expect_eq(owned_hit.node_id, 201);
        expect_eq(owned_hit.mark_id, 1);
        expect_eq(owned_hit.confidence_bps, 10000);
        expect((owned_hit.matched_signals & SIGNAL_TEST_ID) != 0);
        expect(std.mem.eql(u8, owned_hit.cssSelector(), "button.v2-save"));

        // Exact css_selector match when test_id is absent
        const fp_sel = LocatorFingerprint {
            css_selector: "#reset-form",
        };
        let owned_sel = (try healElementLocator(alloc, fp_sel, &snap, 8000)).?;
        defer owned_sel.deinit();
        expect_eq(owned_sel.node_id, 202);
        expect_eq(owned_sel.mark_id, 2);
        expect(owned_sel.confidence_bps >= 9500);
        expect((owned_sel.matched_signals & SIGNAL_CSS_SELECTOR) != 0);
    });

    test("4. healElementLocator multi-signal healing after UI redesign (broken CSS class & DOM path)", () => {
        const alloc = std.testing.allocator;
        const cfg = PruneConfig {
            viewport: DomRect { x: 0.0, y: 0.0, width: 1280.0, height: 800.0 },
        };

        // Redesigned checkout page: old `#btn-checkout-submit` and `form.legacy-cart` are gone!
        const raw_nodes: [3]RawDomElement = [
            RawDomElement {
                node_id: 301,
                tag: "a",
                role: "link",
                text: "Continue Shopping",
                css_selector: "a.nav-back-v2",
                ancestor_path: "header > nav.top-bar",
                bounds: DomRect { x: 40.0, y: 30.0, width: 150.0, height: 32.0 },
                visible: true,
                interactive: true,
            },
            RawDomElement {
                node_id: 302,
                tag: "button",
                role: "button",
                text: "Place Order Now",
                aria_label: "Complete Checkout Order",
                css_selector: "button.cta-primary-9f2a",
                ancestor_path: "main > section.checkout-v2 > div.actions",
                bounds: DomRect { x: 420.0, y: 325.0, width: 170.0, height: 46.0 },
                visible: true,
                interactive: true,
            },
            RawDomElement {
                node_id: 303,
                tag: "button",
                role: "button",
                text: "Remove Coupon",
                aria_label: "Delete Promo Code",
                css_selector: "button.coupon-clear",
                ancestor_path: "aside > div.promo-box",
                bounds: DomRect { x: 960.0, y: 180.0, width: 130.0, height: 34.0 },
                visible: true,
                interactive: true,
            },
        ];

        let snap = try pruneDomToSemanticSnapshot(alloc, &raw_nodes, cfg);
        defer snap.deinit();

        const stale_fp = LocatorFingerprint {
            role: "button",
            tag: "button",
            text: "Place Order",
            aria_label: "Complete Checkout",
            test_id: "",
            ancestor_path: "main > form.checkout > div.actions",
            css_selector: "#btn-checkout-submit",
            prev_bounds: DomRect { x: 400.0, y: 310.0, width: 160.0, height: 44.0 },
        };

        let owned_healed = (try healElementLocator(alloc, stale_fp, &snap, 6500)).?;
        defer owned_healed.deinit();
        expect_eq(owned_healed.node_id, 302);
        expect_eq(owned_healed.mark_id, 2);
        expect(owned_healed.confidence_bps >= 7500);
        expect((owned_healed.matched_signals & SIGNAL_ROLE_TAG) != 0);
        expect((owned_healed.matched_signals & SIGNAL_TEXT_LABEL) != 0);
        expect((owned_healed.matched_signals & SIGNAL_ANCESTOR_PATH) != 0);
        expect((owned_healed.matched_signals & SIGNAL_SPATIAL_PROXIMITY) != 0);
        expect(owned_healed.matchedSignalCount() >= 4);
        expect(std.mem.eql(u8, owned_healed.cssSelector(), "button.cta-primary-9f2a"));
        expect(std.mem.indexOf(u8, owned_healed.reasonText(), "healed via") != null);
    });

    test("5. healElementLocator low-confidence safe rejection control", () => {
        const alloc = std.testing.allocator;
        const cfg = PruneConfig {
            viewport: DomRect { x: 0.0, y: 0.0, width: 1280.0, height: 800.0 },
        };

        const raw_nodes: [2]RawDomElement = [
            RawDomElement {
                node_id: 401,
                tag: "button",
                role: "button",
                text: "Delete Workspace",
                aria_label: "Permanently Delete Workspace",
                test_id: "danger-delete-workspace",
                css_selector: "button.btn-danger",
                ancestor_path: "main > section.danger-zone",
                bounds: DomRect { x: 920.0, y: 700.0, width: 180.0, height: 40.0 },
                visible: true,
                interactive: true,
            },
            RawDomElement {
                node_id: 402,
                tag: "a",
                role: "link",
                text: "Privacy Policy",
                css_selector: "footer a.privacy",
                ancestor_path: "footer > nav",
                bounds: DomRect { x: 30.0, y: 750.0, width: 110.0, height: 20.0 },
                visible: true,
                interactive: true,
            },
        ];

        let snap = try pruneDomToSemanticSnapshot(alloc, &raw_nodes, cfg);
        defer snap.deinit();

        // Looking for a completely unrelated "Export Invoice PDF" button in header;
        // must safely return null instead of mis-clicking "Delete Workspace"!
        const unrelated_fp = LocatorFingerprint {
            role: "button",
            tag: "button",
            text: "Export Invoice PDF",
            aria_label: "Download Monthly Invoice",
            test_id: "billing-export-pdf",
            ancestor_path: "header > div.toolbar",
            css_selector: "#export-invoice-btn",
            prev_bounds: DomRect { x: 100.0, y: 40.0, width: 160.0, height: 36.0 },
        };

        const rejected = try healElementLocator(alloc, unrelated_fp, &snap, 6000);
        expect(rejected == null);
    });
}
