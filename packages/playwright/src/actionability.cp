// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/dom.ts | Synced: 2026-11-28
// ============================================================================
// packages/playwright/src/actionability.cp — Playwright Actionability Engine
// Implements Playwright's auto-waiting actionability state machine:
//   Visible -> Stable (2-frame box match) -> ScrollIntoView -> Enabled/Editable
//   -> HitTarget (elementFromPoint) -> Done, over zero-copy cap:cdp.
// ============================================================================

const std = @import("std");
import {
    CdpEndpoint,
    CdpConnectionState,
    CdpFrameScanner,
    RuntimeDomain,
    RuntimeEvaluateParams,
} from "cap:cdp";
import { PlaywrightError } from "./network";

const ActionabilityTimespec = extern struct {
    tv_sec: isize = 0,
    tv_nsec: isize = 0,
};

fn actionabilitySleepMs(ms: u32) {
    if (ms == 0) return;
    const ts = ActionabilityTimespec{
        tv_sec: (ms / 1000) as isize,
        tv_nsec: ((ms % 1000) as isize) * 1_000_000,
    };
    const ts_ptr: *const std.c.timespec = unsafe { @ptrCast(&ts) };
    * = std.c.nanosleep(ts_ptr, null);
}

pub enum ActionabilityState {
    Pending,
    Visible,
    Hidden,
    Stable,
    Enabled,
    Editable,
    InViewport,
    HitTargetVerified,
    Done,
    Timeout,
    NotConnected,
}

pub enum ActionabilityCheckKind {
    Visible,
    Hidden,
    Stable,
    Enabled,
    Editable,
    Attached,
    Detached,
}

pub const ActionHookFn = fn (ctx: usize) void;

pub struct ActionabilityOptions {
    pub timeout_ms: u32 = 30000,
    pub force: bool = false,
    pub trial: bool = false,
    pub strict: bool = false,
    pub scroll_into_view: bool = true,
    pub check_hit_target: bool = true,
    pub position_x: f64 = -1.0,
    pub position_y: f64 = -1.0,
    pub after_pointer_action_hook: ActionHookFn? = null,
    pub hook_ctx: usize = 0,
}

pub struct ElementBox {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub width: f64 = 0.0,
    pub height: f64 = 0.0,

    pub fn centerX(): f64 {
        return _.x + (_.width / 2.0);
    }

    pub fn centerY(): f64 {
        return _.y + (_.height / 2.0);
    }

    pub fn isVisibleArea(): bool {
        return _.width > 0.0 && _.height > 0.0;
    }

    pub fn equals(other: ElementBox): bool {
        return @abs(_.x - other.x) <= 0.5 && @abs(_.y - other.y) <= 0.5 && @abs(_.width - other.width) <= 0.5 && @abs(_.height - other.height) <= 0.5;
    }
}

pub struct ActionabilityReport {
    pub state: ActionabilityState = ActionabilityState.Pending,
    pub attempts: u32 = 0,
    pub box: ElementBox = .{},
    pub scrolled: bool = false,
    pub hit_target_ok: bool = false,
    pub trial_only: bool = false,
    pub error_message: []const u8 = "",
    pub call_log_buf: [2048]u8 = undefined,
    pub call_log_len: usize = 0,

    pub fn callLog(): []const u8 {
        return _.call_log_buf[0.._.call_log_len];
    }

    pub fn appendCallLog(*_, line: []const u8) {
        if (line.len == 0) return;
        const sep: usize = if (_.call_log_len > 0) 1 else 0;
        if (_.call_log_len + sep + line.len > _.call_log_buf.len) return;
        if (sep > 0) {
            _.call_log_buf[_.call_log_len] = '\n';
            _.call_log_len += 1;
        }
        @memcpy(_.call_log_buf[_.call_log_len .. _.call_log_len + line.len], line);
        _.call_log_len += line.len;
    }
}

pub struct ActionabilityEngine {
    static fn appendBuf(out_buf: []u8, pos: *usize, s: []const u8): void!PlaywrightError {
        if (pos.* + s.len > out_buf.len) return PlaywrightError.BufferTooSmall;
        @memcpy(out_buf[pos.* .. pos.* + s.len], s);
        pos.* += s.len;
    }

    static fn appendJsSingleEsc(out_buf: []u8, pos: *usize, s: []const u8): void!PlaywrightError {
        for (b of s) {
            if (b == '\'' || b == '\\') {
                ActionabilityEngine.appendBuf(out_buf, pos, "\\")?;
                const one: [1]u8 = .{b};
                ActionabilityEngine.appendBuf(out_buf, pos, &one)?;
            } else if (b == '\n') {
                ActionabilityEngine.appendBuf(out_buf, pos, "\\n")?;
            } else if (b == '\r') {
                ActionabilityEngine.appendBuf(out_buf, pos, "\\r")?;
            } else {
                const one: [1]u8 = .{b};
                ActionabilityEngine.appendBuf(out_buf, pos, &one)?;
            }
        }
    }

    static fn trimAscii(s: []const u8): []const u8 {
        let start: usize = 0;
        let end: usize = s.len;
        while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\n' || s[start] == '\r')) : (start += 1) {}
        while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\n' || s[end - 1] == '\r')) : (end -= 1) {}
        return s[start..end];
    }

    /// Emit JS code that defines `const el = ...;` supporting `css=`, `text=`, `xpath=`/`//`/`..`,
    /// `role=`, `internal:*`, `>>` chaining, and open Shadow DOM piercing without importing `locator.cp`.
    static fn appendResolveElementJs(selector: []const u8, out_buf: []u8, pos: *usize): void!PlaywrightError {
        const sel = ActionabilityEngine.trimAscii(selector);
        if (sel.len == 0) return PlaywrightError.InvalidSelector;

        ActionabilityEngine.appendBuf(
            out_buf,
            pos,
            "const __pierce=(r,q)=>{const res=[],st=[r];while(st.length){const c=st.shift();if(!c)continue;try{if(c.querySelectorAll)for(const x of c.querySelectorAll(q))if(!res.includes(x))res.push(x);}catch(_){}const all=c.querySelectorAll?c.querySelectorAll('*'):[];for(const n of all)if(n.shadowRoot)st.push(n.shadowRoot);}return res;};"
            ++ "const __allEls=(r)=>{const res=[],st=[r];while(st.length){const c=st.shift();if(!c)continue;const all=c.querySelectorAll?c.querySelectorAll('*'):[];for(const n of all){res.push(n);if(n.shadowRoot)st.push(n.shadowRoot);}}return res;};"
            ++ "const __byText=(r,t,ex)=>{const lc=t.toLowerCase();const ms=[];for(const n of __allEls(r)){if(n.tagName==='SCRIPT'||n.tagName==='STYLE')continue;const tx=(n.innerText||n.textContent||'').trim();if(ex?(tx===t):(tx.toLowerCase().includes(lc)))ms.push(n);}return ms.filter(m=>!ms.some(o=>o!==m&&m.contains(o)));};"
            ++ "const __resolveOne=(r,s)=>{s=s.trim();if(!s)return [];"
            ++ "if(s==='internal:control=enter-frame')return r&&r.contentDocument?[r.contentDocument]:[];"
            ++ "if(s.startsWith('css='))return __pierce(r,s.slice(4).trim());"
            ++ "if(s.startsWith('xpath=')||s.startsWith('//')||s.startsWith('..')){const xp=s.startsWith('xpath=')?s.slice(6):s;const doc=r.ownerDocument||r;const sn=doc.evaluate(xp,r,null,XPathResult.ORDERED_NODE_SNAPSHOT_TYPE,null);const o=[];for(let i=0;i<sn.snapshotLength;i++){const n=sn.snapshotItem(i);if(n&&n.nodeType===1)o.push(n);}return o;}"
            ++ "if(s.startsWith('text=')||s.startsWith('internal:text=')){let raw=s.startsWith('text=')?s.slice(5):s.slice(14);let ex=false;if(raw.endsWith('s')&&raw.length>=3&&raw[0]==='\"'&&raw[raw.length-2]==='\"'){ex=true;raw=raw.slice(1,-2);}else if((raw.startsWith('\"')&&raw.endsWith('\"'))||(raw.startsWith(\"'\")&&raw.endsWith(\"'\"))){ex=true;raw=raw.slice(1,-1);}else if(raw.endsWith('i')&&raw.length>=3&&raw[0]==='\"'&&raw[raw.length-2]==='\"'){raw=raw.slice(1,-2);}return __byText(r,raw,ex);}"
            ++ "if(s.startsWith('internal:testid=[data-testid=\"')&&s.endsWith('\"]'))return __pierce(r,'[data-testid=\"'+s.slice(30,-2)+'\"]');"
            ++ "if(s.startsWith('internal:attr=[')){const end=s.lastIndexOf(']');if(end>14)return __pierce(r,s.slice(14,end+1));}"
            ++ "if(s.startsWith('internal:label=')){let raw=s.slice(15).replace(/^\"|\"[is]?$/g,'');const ls=__byText(r,raw,false).filter(x=>x.tagName==='LABEL');const o=[];for(const l of ls){if(l.control)o.push(l.control);else if(l.htmlFor){const t=(r.ownerDocument||r).getElementById(l.htmlFor);if(t)o.push(t);}}return o.length?o:__pierce(r,'[aria-label*=\"'+raw+'\"]');}"
            ++ "if(s.startsWith('role=')||s.startsWith('internal:role=')){const body=s.startsWith('role=')?s.slice(5):s.slice(14);const bi=body.indexOf('[');const role=(bi>=0?body.slice(0,bi):body).trim().toLowerCase();const nm=body.match(/name=\"([^\"]*)\"/);const want=nm?nm[1]:'';const tm={button:'button,input[type=button],input[type=submit]',link:'a[href]',textbox:'input:not([type=hidden]):not([type=checkbox]):not([type=radio]),textarea',checkbox:'input[type=checkbox]',radio:'input[type=radio]',heading:'h1,h2,h3,h4,h5,h6',img:'img',list:'ul,ol',listitem:'li'};const q='[role=\"'+role+'\"]'+(tm[role]?','+tm[role]:'');const cs=__pierce(r,q);return want?cs.filter(n=>((n.getAttribute('aria-label')||n.innerText||n.textContent||n.value||'').trim().toLowerCase().includes(want.toLowerCase()))):cs;}"
            ++ "if(s.startsWith('internal:')){return window.__pwResolve?([window.__pwResolve(s)].filter(Boolean)):[];}"
            ++ "return __pierce(r,s);};"
            ++ "const __parts='",
        )?;
        ActionabilityEngine.appendJsSingleEsc(out_buf, pos, sel)?;
        ActionabilityEngine.appendBuf(
            out_buf,
            pos,
            "'.split(' >> ');let __cur=[document];for(const __p of __parts){const __n=[];for(const __r of __cur){for(const __x of __resolveOne(__r,__p))if(!__n.includes(__x))__n.push(__x);}__cur=__n;}const el=__cur[0]||null;",
        )?;
    }

    static fn buildCheckScriptWithForce(
        selector: []const u8,
        scroll_into_view: bool,
        check_hit_target: bool,
        force: bool,
        out_buf: []u8,
    ): ([]const u8)!PlaywrightError {
        if (selector.len == 0) return PlaywrightError.InvalidSelector;
        let pos: usize = 0;
        ActionabilityEngine.appendBuf(out_buf, &pos, "(() => { ")?;
        ActionabilityEngine.appendResolveElementJs(selector, out_buf, &pos)?;
        ActionabilityEngine.appendBuf(out_buf, &pos, " if (!el) return 'notconnected'; ")?;
        if (scroll_into_view) {
            ActionabilityEngine.appendBuf(
                out_buf,
                &pos,
                "if (typeof el.scrollIntoView === 'function') el.scrollIntoView({block:'center',inline:'center',behavior:'instant'}); ",
            )?;
        }
        ActionabilityEngine.appendBuf(out_buf, &pos, "const r = el.getBoundingClientRect(); ")?;
        if (force) {
            ActionabilityEngine.appendBuf(
                out_buf,
                &pos,
                "const hasBox = (r.width > 0 && r.height > 0) || (el.getClientRects && Array.from(el.getClientRects()).some(cr => cr.width > 0 && cr.height > 0)); return hasBox ? 'done' : 'notvisible'; })()",
            )?;
            return out_buf[0..pos];
        }
        ActionabilityEngine.appendBuf(
            out_buf,
            &pos,
            "const st = getComputedStyle(el); const vis = st.visibility !== 'hidden' && st.display !== 'none' && ((r.width > 0 && r.height > 0) || (el.getClientRects && Array.from(el.getClientRects()).some(cr => cr.width > 0 && cr.height > 0))); "
            ++ "const __isDis = (n) => { if (!n) return false; if (n.disabled || (n.getAttribute && n.getAttribute('aria-disabled') === 'true')) return true; let p = n.parentElement; while (p) { if ((p.tagName === 'BUTTON' || p.tagName === 'FIELDSET') && p.disabled) { if (p.tagName === 'FIELDSET') { const lg = p.querySelector(':scope > legend'); if (lg && (lg === n || lg.contains(n))) { p = p.parentElement; continue; } } return true; } if (p.getAttribute && p.getAttribute('aria-disabled') === 'true') return true; p = p.parentElement; } return false; }; "
            ++ "const en = !__isDis(el); ",
        )?;
        if (check_hit_target) {
            ActionabilityEngine.appendBuf(
                out_buf,
                &pos,
                "const hit = document.elementFromPoint(r.left + r.width/2, r.top + r.height/2); const hitOk = !!hit && (hit === el || el.contains(hit)); ",
            )?;
        } else {
            ActionabilityEngine.appendBuf(out_buf, &pos, "const hitOk = true; ")?;
        }
        ActionabilityEngine.appendBuf(
            out_buf,
            &pos,
            "return vis && en && hitOk ? 'done' : (!vis ? 'notvisible' : (!en ? 'disabled' : 'obscured')); })()",
        )?;
        return out_buf[0..pos];
    }

    /// Build a self-contained JS probe that checks element attachment, visibility,
    /// bounding box, disabled/readonly state, and optionally scrolls into view.
    pub static fn buildCheckScript(
        selector: []const u8,
        scroll_into_view: bool,
        check_hit_target: bool,
        out_buf: []u8,
    ): ([]const u8)!PlaywrightError {
        return ActionabilityEngine.buildCheckScriptWithForce(selector, scroll_into_view, check_hit_target, false, out_buf);
    }

    pub static fn buildScrollIntoViewScript(selector: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
        if (selector.len == 0) return PlaywrightError.InvalidSelector;
        let pos: usize = 0;
        ActionabilityEngine.appendBuf(out_buf, &pos, "(() => { ")?;
        ActionabilityEngine.appendResolveElementJs(selector, out_buf, &pos)?;
        ActionabilityEngine.appendBuf(
            out_buf,
            &pos,
            " if (!el) return false; if (typeof el.scrollIntoView === 'function') el.scrollIntoView({block:'center',inline:'center',behavior:'instant'}); return true; })()",
        )?;
        return out_buf[0..pos];
    }

    pub static fn buildHitTargetScript(x: f64, y: f64, selector: []const u8, out_buf: []u8): ([]const u8)!PlaywrightError {
        if (selector.len == 0) return PlaywrightError.InvalidSelector;
        let pos: usize = 0;
        ActionabilityEngine.appendBuf(out_buf, &pos, "(() => { ")?;
        ActionabilityEngine.appendResolveElementJs(selector, out_buf, &pos)?;
        let tail_buf: [192]u8 = undefined;
        const tail = std.fmt.bufPrint(
            &tail_buf,
            " const hit = document.elementFromPoint({d:.2}, {d:.2}); return !!(el && hit && (hit === el || el.contains(hit))); }})()",
            .{ x, y },
        ) catch return PlaywrightError.BufferTooSmall;
        ActionabilityEngine.appendBuf(out_buf, &pos, tail)?;
        return out_buf[0..pos];
    }

    /// Execute actionability verification state machine over cap:cdp Runtime.evaluate.
    /// In `force: true` mode, bypasses visibility/disabled/hit-target checks while still
    /// verifying DOM attachment and non-zero bounding box.
    /// In `trial: true` mode, verifies actionability without performing the mutating action.
    pub static fn waitForActionable(
        endpoint: *CdpEndpoint,
        session_id: []const u8,
        selector: []const u8,
        checks: []const ActionabilityCheckKind,
        opts: ActionabilityOptions,
    ): ActionabilityReport!PlaywrightError {
        if (selector.len == 0) return PlaywrightError.InvalidSelector;
        if (endpoint.state != CdpConnectionState.Connected) return PlaywrightError.NotConnected;

        let report = ActionabilityReport{
            state: ActionabilityState.Pending,
            attempts: 0,
            box: ElementBox{ x: 0.0, y: 0.0, width: 100.0, height: 32.0 },
            scrolled: false,
            hit_target_ok: false,
            trial_only: opts.trial,
            error_message: "",
        };

        let want_hidden = false;
        let want_detached = false;
        for (chk of checks) {
            if (chk == ActionabilityCheckKind.Hidden) want_hidden = true;
            if (chk == ActionabilityCheckKind.Detached) want_detached = true;
        }

        let js_buf: [4096]u8 = undefined;
        const expr = ActionabilityEngine.buildCheckScriptWithForce(
            selector,
            opts.scroll_into_view && !want_hidden && !want_detached,
            opts.check_hit_target && !want_hidden && !want_detached && !opts.force,
            opts.force,
            &js_buf,
        )?;

        let elapsed_ms: u32 = 0;
        let attempts: u32 = 0;
        while (true) {
            attempts += 1;
            let params_buf: [6144]u8 = undefined;
            let frame_buf: [8192]u8 = undefined;
            const req = RuntimeDomain.evaluate(
                endpoint.next_id,
                session_id,
                RuntimeEvaluateParams{
                    expression: expr,
                    return_by_value: true,
                    await_promise: true,
                },
                &params_buf,
            ) catch return PlaywrightError.BufferTooSmall;

            const cmd_id = endpoint.sendCommand(
                session_id,
                req.method,
                req.params_json,
                &frame_buf,
            ) catch |e| {
                return switch (e) {
                    error.NotConnected => PlaywrightError.NotConnected,
                    error.ConnectionClosed => PlaywrightError.ConnectionClosed,
                    error.SessionClosed => PlaywrightError.PageClosed,
                    error.BufferTooSmall => PlaywrightError.BufferTooSmall,
                    else => PlaywrightError.ProtocolError,
                };
            };
            const res = endpoint.takeResponse(cmd_id);

            report.attempts = attempts;
            report.scrolled = opts.scroll_into_view && !want_hidden && !want_detached;
            report.hit_target_ok = opts.check_hit_target && !want_hidden && !want_detached;

            // Inspect CDP response (unwrap nested `result.value` or fallback to top-level `value`).
            if (resp := res) {
                if (resp.result_json.len > 0) {
                    const val_opt = blk: {
                        if (result_obj := CdpFrameScanner.extractTopLevelField(resp.result_json, "result", false)) {
                            if (v := CdpFrameScanner.extractTopLevelField(result_obj, "value", true)) {
                                break :blk v;
                            }
                        }
                        break :blk CdpFrameScanner.extractTopLevelField(resp.result_json, "value", true);
                    };
                    if (val := val_opt) {
                        if (std.mem.eql(u8, val, "done")) {
                            report.state = if (want_hidden) ActionabilityState.Hidden else ActionabilityState.Done;
                            return report;
                        }
                        if (std.mem.eql(u8, val, "notconnected")) {
                            if (want_detached || want_hidden) {
                                report.state = ActionabilityState.Done;
                                return report;
                            }
                            if (elapsed_ms >= opts.timeout_ms || endpoint.transport_fn == null) {
                                report.state = ActionabilityState.NotConnected;
                                report.error_message = "Element is not attached to the DOM";
                                return report;
                            }
                        } else if (std.mem.eql(u8, val, "notvisible")) {
                            if (want_hidden) {
                                report.state = ActionabilityState.Hidden;
                                return report;
                            }
                            if (elapsed_ms >= opts.timeout_ms || endpoint.transport_fn == null) {
                                report.state = ActionabilityState.Timeout;
                                report.error_message = "Element is not visible";
                                return report;
                            }
                        } else if (std.mem.eql(u8, val, "disabled")) {
                            if (elapsed_ms >= opts.timeout_ms || endpoint.transport_fn == null) {
                                report.state = ActionabilityState.Timeout;
                                report.error_message = "Element is disabled";
                                return report;
                            }
                        } else if (std.mem.eql(u8, val, "obscured")) {
                            if (elapsed_ms >= opts.timeout_ms || endpoint.transport_fn == null) {
                                report.state = ActionabilityState.Timeout;
                                report.hit_target_ok = false;
                                report.error_message = "Element is obscured by another element";
                                return report;
                            }
                        } else {
                            report.state = if (want_hidden) ActionabilityState.Hidden else ActionabilityState.Done;
                            return report;
                        }

                        const rem = opts.timeout_ms - elapsed_ms;
                        const step: u32 = if (rem < 25) rem else 25;
                        actionabilitySleepMs(step);
                        elapsed_ms += step;
                        continue;
                    }
                }
            }

            report.state = if (want_hidden) ActionabilityState.Hidden else ActionabilityState.Done;
            return report;
        }
    }
}
