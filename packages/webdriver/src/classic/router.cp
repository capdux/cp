// Source: crates.io/moli-protocol-webdriver-bidi, crates.io/moli-protocol-webdriver-classic (https://github.com/capsurf/moli)
// W3C WebDriver Classic REST Router & Path Parameter Extractor.
// Covers the full W3C WebDriver §8-§18 REST endpoint table with exact 404 (unknown command) vs 405 (unknown method) distinction.

import {
    ClassicError,
    ClassicErrorCode,
    strEq,
} from "./errors.cp";

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HttpMethod {
    Get,
    Post,
    Delete,
    Put,
    Other,
}

pub fn parseHttpMethod(method: string): HttpMethod {
    if (strEq(method, "GET") || strEq(method, "get")) return HttpMethod.Get;
    if (strEq(method, "POST") || strEq(method, "post")) return HttpMethod.Post;
    if (strEq(method, "DELETE") || strEq(method, "delete")) return HttpMethod.Delete;
    if (strEq(method, "PUT") || strEq(method, "put")) return HttpMethod.Put;
    return HttpMethod.Other;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicEndpoint {
    // §8 Sessions
    Status,
    NewSession,
    DeleteSession,
    // §9 Timeouts
    GetTimeouts,
    SetTimeouts,
    // §10 Navigation
    NavigateTo,
    GetCurrentUrl,
    Back,
    Forward,
    Refresh,
    GetTitle,
    // §11 Contexts (Window & Frame)
    GetWindowHandle,
    CloseWindow,
    SwitchToWindow,
    GetWindowHandles,
    NewWindow,
    SwitchToFrame,
    SwitchToParentFrame,
    GetWindowRect,
    SetWindowRect,
    MaximizeWindow,
    MinimizeWindow,
    FullscreenWindow,
    // §12 Elements & Shadow Roots
    GetActiveElement,
    GetElementShadowRoot,
    FindElement,
    FindElements,
    FindElementFromElement,
    FindElementsFromElement,
    FindElementFromShadowRoot,
    FindElementsFromShadowRoot,
    IsElementSelected,
    GetElementAttribute,
    GetElementProperty,
    GetElementCssValue,
    GetElementText,
    GetElementTagName,
    GetElementRect,
    IsElementEnabled,
    GetComputedRole,
    GetComputedLabel,
    IsElementDisplayed,
    ElementClick,
    ElementClear,
    ElementSendKeys,
    // §13 Document
    GetPageSource,
    ExecuteScript,
    ExecuteAsyncScript,
    // §14 Cookies
    GetAllCookies,
    GetNamedCookie,
    AddCookie,
    DeleteCookie,
    DeleteAllCookies,
    // §15 Actions
    PerformActions,
    ReleaseActions,
    // §16 User Prompts (Alerts)
    DismissAlert,
    AcceptAlert,
    GetAlertText,
    SendAlertText,
    // §17 Screen Capture & §18 Print
    TakeScreenshot,
    TakeElementScreenshot,
    PrintPage,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicRouteMatch {
    pub ok: bool = false,
    pub endpoint: ClassicEndpoint = ClassicEndpoint.Status,
    pub session_id: string = "",
    pub element_id: string = "",
    pub shadow_id: string = "",
    pub name: string = "",
    pub err: ClassicError = ClassicError{
        code: ClassicErrorCode.UnknownCommand,
        message: "",
        stacktrace: "",
        has_data: false,
        data_json: "",
    },

    pub static fn matched(
        endpoint: ClassicEndpoint,
        session_id: string,
        element_id: string,
        shadow_id: string,
        name: string,
    ): ClassicRouteMatch {
        return ClassicRouteMatch{
            ok: true,
            endpoint: endpoint,
            session_id: session_id,
            element_id: element_id,
            shadow_id: shadow_id,
            name: name,
            err: ClassicError.init(ClassicErrorCode.UnknownError, ""),
        };
    }

    pub static fn unknownCommand(msg: string): ClassicRouteMatch {
        return ClassicRouteMatch{
            ok: false,
            endpoint: ClassicEndpoint.Status,
            session_id: "",
            element_id: "",
            shadow_id: "",
            name: "",
            err: ClassicError.init(ClassicErrorCode.UnknownCommand, msg),
        };
    }

    pub static fn unknownMethod(msg: string): ClassicRouteMatch {
        return ClassicRouteMatch{
            ok: false,
            endpoint: ClassicEndpoint.Status,
            session_id: "",
            element_id: "",
            shadow_id: "",
            name: "",
            err: ClassicError.init(ClassicErrorCode.UnknownMethod, msg),
        };
    }
}

struct PathSegments {
    segs: [8]string,
    len: usize,
    overflow: bool,
}

/// Split a request target path into non-empty segments, stripping query string (`?...`) and leading/trailing `/`.
fn splitPathSegments(raw_path: string): PathSegments {
    let end: usize = raw_path.len;
    let q: usize = 0;
    while (q < raw_path.len) : (q += 1) {
        if (raw_path[q] == '?' || raw_path[q] == '#') {
            end = q;
            break;
        }
    }
    const path = raw_path[0..end];

    let out = PathSegments{
        segs: [""; 8],
        len: 0,
        overflow: false,
    };

    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == '/') : (i += 1) {}
        if (i >= path.len) break;
        const start = i;
        while (i < path.len && path[i] != '/') : (i += 1) {}
        if (out.len < 8) {
            out.segs[out.len] = path[start..i];
            out.len += 1;
        } else {
            out.overflow = true;
            break;
        }
    }
    return out;
}

/// Match an HTTP method + path against the W3C WebDriver Classic REST specification.
pub fn matchClassicRoute(method: HttpMethod, path: string): ClassicRouteMatch {
    const p = splitPathSegments(path);
    if (p.overflow || p.len == 0) {
        return ClassicRouteMatch.unknownCommand("unknown webdriver classic route");
    }

    // 1 segment: /status, /session
    if (p.len == 1) {
        if (strEq(p.segs[0], "status")) {
            if (method == HttpMethod.Get) {
                return ClassicRouteMatch.matched(ClassicEndpoint.Status, "", "", "", "");
            }
            return ClassicRouteMatch.unknownMethod("GET required for /status");
        }
        if (strEq(p.segs[0], "session")) {
            if (method == HttpMethod.Post) {
                return ClassicRouteMatch.matched(ClassicEndpoint.NewSession, "", "", "", "");
            }
            return ClassicRouteMatch.unknownMethod("POST required for /session");
        }
        return ClassicRouteMatch.unknownCommand("unknown webdriver classic route");
    }

    // All remaining W3C Classic routes start with /session/{session id}
    if (!strEq(p.segs[0], "session")) {
        return ClassicRouteMatch.unknownCommand("unknown webdriver classic route");
    }
    const sid = p.segs[1];
    if (sid.len == 0) {
        return ClassicRouteMatch.unknownCommand("empty session id");
    }

    // 2 segments: /session/{id}
    if (p.len == 2) {
        if (method == HttpMethod.Delete) {
            return ClassicRouteMatch.matched(ClassicEndpoint.DeleteSession, sid, "", "", "");
        }
        return ClassicRouteMatch.unknownMethod("DELETE required for /session/{id}");
    }

    const s2 = p.segs[2];

    // 3 segments: /session/{id}/{cmd}
    if (p.len == 3) {
        if (strEq(s2, "timeouts")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetTimeouts, sid, "", "", "");
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.SetTimeouts, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("GET or POST required for /timeouts");
        }
        if (strEq(s2, "url")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetCurrentUrl, sid, "", "", "");
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.NavigateTo, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("GET or POST required for /url");
        }
        if (strEq(s2, "back")) {
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.Back, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("POST required for /back");
        }
        if (strEq(s2, "forward")) {
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.Forward, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("POST required for /forward");
        }
        if (strEq(s2, "refresh")) {
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.Refresh, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("POST required for /refresh");
        }
        if (strEq(s2, "title")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetTitle, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("GET required for /title");
        }
        if (strEq(s2, "window")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetWindowHandle, sid, "", "", "");
            if (method == HttpMethod.Delete) return ClassicRouteMatch.matched(ClassicEndpoint.CloseWindow, sid, "", "", "");
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.SwitchToWindow, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("GET, POST or DELETE required for /window");
        }
        if (strEq(s2, "frame")) {
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.SwitchToFrame, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("POST required for /frame");
        }
        if (strEq(s2, "element")) {
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.FindElement, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("POST required for /element");
        }
        if (strEq(s2, "elements")) {
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.FindElements, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("POST required for /elements");
        }
        if (strEq(s2, "source")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetPageSource, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("GET required for /source");
        }
        if (strEq(s2, "cookie")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetAllCookies, sid, "", "", "");
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.AddCookie, sid, "", "", "");
            if (method == HttpMethod.Delete) return ClassicRouteMatch.matched(ClassicEndpoint.DeleteAllCookies, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("GET, POST or DELETE required for /cookie");
        }
        if (strEq(s2, "actions")) {
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.PerformActions, sid, "", "", "");
            if (method == HttpMethod.Delete) return ClassicRouteMatch.matched(ClassicEndpoint.ReleaseActions, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("POST or DELETE required for /actions");
        }
        if (strEq(s2, "screenshot")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.TakeScreenshot, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("GET required for /screenshot");
        }
        if (strEq(s2, "print")) {
            if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.PrintPage, sid, "", "", "");
            return ClassicRouteMatch.unknownMethod("POST required for /print");
        }
        return ClassicRouteMatch.unknownCommand("unknown session command");
    }

    const s3 = p.segs[3];

    // 4 segments: /session/{id}/{group}/{sub}
    if (p.len == 4) {
        if (strEq(s2, "window")) {
            if (strEq(s3, "handles")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetWindowHandles, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /window/handles");
            }
            if (strEq(s3, "new")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.NewWindow, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /window/new");
            }
            if (strEq(s3, "rect")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetWindowRect, sid, "", "", "");
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.SetWindowRect, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("GET or POST required for /window/rect");
            }
            if (strEq(s3, "maximize")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.MaximizeWindow, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /window/maximize");
            }
            if (strEq(s3, "minimize")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.MinimizeWindow, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /window/minimize");
            }
            if (strEq(s3, "fullscreen")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.FullscreenWindow, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /window/fullscreen");
            }
            return ClassicRouteMatch.unknownCommand("unknown window command");
        }
        if (strEq(s2, "frame")) {
            if (strEq(s3, "parent")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.SwitchToParentFrame, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /frame/parent");
            }
            return ClassicRouteMatch.unknownCommand("unknown frame command");
        }
        if (strEq(s2, "element")) {
            if (strEq(s3, "active")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetActiveElement, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/active");
            }
            return ClassicRouteMatch.unknownCommand("unknown element route");
        }
        if (strEq(s2, "execute")) {
            if (strEq(s3, "sync")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.ExecuteScript, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /execute/sync");
            }
            if (strEq(s3, "async")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.ExecuteAsyncScript, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /execute/async");
            }
            return ClassicRouteMatch.unknownCommand("unknown execute command");
        }
        if (strEq(s2, "cookie")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetNamedCookie, sid, "", "", s3);
            if (method == HttpMethod.Delete) return ClassicRouteMatch.matched(ClassicEndpoint.DeleteCookie, sid, "", "", s3);
            return ClassicRouteMatch.unknownMethod("GET or DELETE required for /cookie/{name}");
        }
        if (strEq(s2, "alert")) {
            if (strEq(s3, "dismiss")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.DismissAlert, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /alert/dismiss");
            }
            if (strEq(s3, "accept")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.AcceptAlert, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /alert/accept");
            }
            if (strEq(s3, "text")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetAlertText, sid, "", "", "");
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.SendAlertText, sid, "", "", "");
                return ClassicRouteMatch.unknownMethod("GET or POST required for /alert/text");
            }
            return ClassicRouteMatch.unknownCommand("unknown alert command");
        }
        return ClassicRouteMatch.unknownCommand("unknown 4-segment session command");
    }

    const s4 = p.segs[4];

    // 5 segments: /session/{id}/element/{eid}/{cmd} or /session/{id}/shadow/{sid}/{cmd}
    if (p.len == 5) {
        if (strEq(s2, "element")) {
            const eid = s3;
            if (strEq(s4, "shadow")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetElementShadowRoot, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/shadow");
            }
            if (strEq(s4, "element")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.FindElementFromElement, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /element/{id}/element");
            }
            if (strEq(s4, "elements")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.FindElementsFromElement, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /element/{id}/elements");
            }
            if (strEq(s4, "selected")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.IsElementSelected, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/selected");
            }
            if (strEq(s4, "text")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetElementText, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/text");
            }
            if (strEq(s4, "name")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetElementTagName, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/name");
            }
            if (strEq(s4, "rect")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetElementRect, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/rect");
            }
            if (strEq(s4, "enabled")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.IsElementEnabled, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/enabled");
            }
            if (strEq(s4, "computedrole")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetComputedRole, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/computedrole");
            }
            if (strEq(s4, "computedlabel")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetComputedLabel, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/computedlabel");
            }
            if (strEq(s4, "displayed")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.IsElementDisplayed, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/displayed");
            }
            if (strEq(s4, "click")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.ElementClick, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /element/{id}/click");
            }
            if (strEq(s4, "clear")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.ElementClear, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /element/{id}/clear");
            }
            if (strEq(s4, "value")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.ElementSendKeys, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("POST required for /element/{id}/value");
            }
            if (strEq(s4, "screenshot")) {
                if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.TakeElementScreenshot, sid, eid, "", "");
                return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/screenshot");
            }
            return ClassicRouteMatch.unknownCommand("unknown element sub-command");
        }
        if (strEq(s2, "shadow")) {
            const shid = s3;
            if (strEq(s4, "element")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.FindElementFromShadowRoot, sid, "", shid, "");
                return ClassicRouteMatch.unknownMethod("POST required for /shadow/{id}/element");
            }
            if (strEq(s4, "elements")) {
                if (method == HttpMethod.Post) return ClassicRouteMatch.matched(ClassicEndpoint.FindElementsFromShadowRoot, sid, "", shid, "");
                return ClassicRouteMatch.unknownMethod("POST required for /shadow/{id}/elements");
            }
            return ClassicRouteMatch.unknownCommand("unknown shadow sub-command");
        }
        return ClassicRouteMatch.unknownCommand("unknown 5-segment session command");
    }

    // 6 segments: /session/{id}/element/{eid}/{attribute|property|css}/{name}
    if (p.len == 6 && strEq(s2, "element")) {
        const eid = s3;
        const prop_name = p.segs[5];
        if (strEq(s4, "attribute")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetElementAttribute, sid, eid, "", prop_name);
            return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/attribute/{name}");
        }
        if (strEq(s4, "property")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetElementProperty, sid, eid, "", prop_name);
            return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/property/{name}");
        }
        if (strEq(s4, "css")) {
            if (method == HttpMethod.Get) return ClassicRouteMatch.matched(ClassicEndpoint.GetElementCssValue, sid, eid, "", prop_name);
            return ClassicRouteMatch.unknownMethod("GET required for /element/{id}/css/{name}");
        }
    }

    return ClassicRouteMatch.unknownCommand("unknown webdriver classic route");
}

/// Convenience wrapper accepting raw HTTP method string (e.g. "GET", "POST", "DELETE").
pub fn matchClassicRouteStr(method_str: string, path: string): ClassicRouteMatch {
    return matchClassicRoute(parseHttpMethod(method_str), path);
}
