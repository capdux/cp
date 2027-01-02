// packages/chromium-bidi/src/locator_engine.cp
// W3C WebDriver BiDi `browsingContext.locateNodes` engine supporting CSS, XPath,
// InnerText (full/partial, ignoreCase), Accessibility (role/name), and Context locators.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";

/// `browsingContext.Locator` strategy type.
pub enum LocatorKind {
    Css = 0,
    XPath = 1,
    InnerText = 2,
    Accessibility = 3,
    Context = 4,
}

/// Match type for `innerText` locator (`full` | `partial`).
pub enum InnerTextMatchType {
    Full = 0,
    Partial = 1,
}

/// `browsingContext.Locator` specification.
pub struct NodeLocator {
    pub kind: LocatorKind = LocatorKind.Css;
    pub value: string = "";
    pub ignoreCase: bool = false;
    pub matchType: InnerTextMatchType = InnerTextMatchType.Full;
    pub a11yRole: string = "";
    pub a11yName: string = "";
    pub contextId: string = "";

    pub fn validate(): BidiException? {
        switch (_.kind) {
            LocatorKind.Css, LocatorKind.XPath, LocatorKind.InnerText => {
                if (_.value.len == 0) return BidiException{ errorCode: .InvalidSelector, message: "Locator value cannot be empty" };
            },
            LocatorKind.Accessibility => {
                if (_.a11yRole.len == 0 && _.a11yName.len == 0) {
                    return BidiException.invalidArgument("Accessibility locator requires role or name");
                }
            },
            LocatorKind.Context => {
                if (_.contextId.len == 0) return BidiException.invalidArgument("Context locator requires context ID");
            },
        }
        return null;
    }
}

/// Lightweight DOM node snapshot for evaluating `locateNodes` queries.
pub struct DomNodeSnapshot {
    pub sharedId: string = "";
    pub tagName: string = "";
    pub idAttr: string = "";
    pub classAttr: string = "";
    pub innerText: string = "";
    pub ariaRole: string = "";
    pub accessibleName: string = "";
    pub iframeContextId: string = "";
}

/// Evaluate a `NodeLocator` against a DOM snapshot list, honoring `maxNodeCount`.
pub fn locateMatchingNodes(
    alloc: std.mem.Allocator,
    nodes: []const DomNodeSnapshot,
    locator: NodeLocator,
    maxNodeCount: usize,
): ManagedVec<string>! {
    let matches = ManagedVec<string>.init(alloc);
    errdefer matches.deinit();

    let i: usize = 0;
    while (i < nodes.len) {
        if (maxNodeCount > 0 && matches.items.len >= maxNodeCount) break;
        if (nodeMatchesLocator(nodes[i], locator)) {
            try matches.push(nodes[i].sharedId);
        }
        i += 1;
    }
    return matches;
}

fn nodeMatchesLocator(node: DomNodeSnapshot, loc: NodeLocator): bool {
    switch (loc.kind) {
        LocatorKind.Css => {
            if (loc.value.len == 0) return false;
            if (loc.value[0] == '#') {
                return std.mem.eql(u8, node.idAttr, loc.value[1..]);
            }
            if (loc.value[0] == '.') {
                return hasCssClass(node.classAttr, loc.value[1..]);
            }
            return eqIgnoreCase(node.tagName, loc.value);
        },
        LocatorKind.XPath => {
            // Match simple `//tag` selectors
            if (std.mem.startsWith(u8, loc.value, "//")) {
                return eqIgnoreCase(node.tagName, loc.value[2..]);
            }
            return false;
        },
        LocatorKind.InnerText => {
            if (loc.matchType == InnerTextMatchType.Full) {
                if (loc.ignoreCase) return eqIgnoreCase(node.innerText, loc.value);
                return std.mem.eql(u8, node.innerText, loc.value);
            }
            if (loc.ignoreCase) {
                return containsIgnoreCase(node.innerText, loc.value);
            }
            return std.mem.indexOf(u8, node.innerText, loc.value) != null;
        },
        LocatorKind.Accessibility => {
            const roleOk = loc.a11yRole.len == 0 || eqIgnoreCase(node.ariaRole, loc.a11yRole);
            const nameOk = loc.a11yName.len == 0 || std.mem.eql(u8, node.accessibleName, loc.a11yName);
            return roleOk && nameOk;
        },
        LocatorKind.Context => {
            return std.mem.eql(u8, node.iframeContextId, loc.contextId);
        },
    }
}

fn hasCssClass(classList: string, target: string): bool {
    let it = std.mem.tokenizeAny(u8, classList, " \t\r\n");
    while (cls := it.next()) {
        if (std.mem.eql(u8, cls, target)) return true;
    }
    return false;
}

fn containsIgnoreCase(haystack: string, needle: string): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (eqIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}
