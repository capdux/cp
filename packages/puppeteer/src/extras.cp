// Source: Absorbed from _ref/puppeteer/packages/puppeteer-core/src/common/FileChooser.ts, ConsoleMessage.ts, SecurityDetails.ts & TimeoutSettings.ts | Synced: 2026-11-28
// ============================================================================
// packages/puppeteer/src/extras.cp — FileChooser, ConsoleMessage, SecurityDetails & TimeoutSettings
// ============================================================================

const std = @import("std");
import { CdpFrameScanner } from "cap:cdp";
import { PuppeteerError } from "./types";
import { ElementHandle } from "./handles";

pub struct FileChooser {
    element: ElementHandle = .{},
    multiple: bool = false,
    handled: bool = false,

    pub static fn init(element: ElementHandle, multiple: bool): FileChooser {
        return FileChooser{
            element: element,
            multiple: multiple,
            handled: false,
        };
    }

    pub fn isMultiple(): bool {
        return _.multiple;
    }

    pub fn isHandled(): bool {
        return _.handled;
    }

    pub fn accept(*_, paths: []const []const u8): void!PuppeteerError {
        if (_.handled) return PuppeteerError.InvalidArgument;
        _.handled = true;
        if (_.element.nodeId() <= 0 || _.element.isDisposed()) {
            return PuppeteerError.ElementNotFound;
        }
        let pbuf: [2048]u8 = undefined;
        let fbuf: [2560]u8 = undefined;
        let pos: usize = 0;
        const prefix = std.fmt.bufPrint(&pbuf, "{{\"nodeId\":{d},\"files\":[", .{_.element.nodeId()}) catch return PuppeteerError.BufferTooSmall;
        pos = prefix.len;
        let i: usize = 0;
        while (i < paths.len) {
            if (i > 0) {
                if (pos >= pbuf.len) return PuppeteerError.BufferTooSmall;
                pbuf[pos] = ',';
                pos += 1;
            }
            const item = std.fmt.bufPrint(pbuf[pos..], "\"{s}\"", .{paths[i]}) catch return PuppeteerError.BufferTooSmall;
            pos += item.len;
            i += 1;
        }
        const suffix = "]}";
        if (pos + suffix.len > pbuf.len) return PuppeteerError.BufferTooSmall;
        @memcpy(pbuf[pos .. pos + suffix.len], suffix);
        pos += suffix.len;
        const _ign = _.element.handle.session.send("DOM.setFileInputFiles", pbuf[0..pos], &fbuf)?;
        * = _ign;
    }

    pub fn cancel(*_): void!PuppeteerError {
        if (_.handled) return PuppeteerError.InvalidArgument;
        _.handled = true;
        let ebuf: [128]u8 = undefined;
        const _ign = _.element.evaluate("this.dispatchEvent(new Event('cancel', {bubbles: true}))", &ebuf)?;
        * = _ign;
    }
}

pub enum ConsoleMessageType {
    Log,
    Debug,
    Info,
    Error,
    Warn,
    Dir,
    Table,
    Trace,
    Assert,
    Verbose,
}

pub struct ConsoleMessageLocation {
    url: []const u8 = "",
    line_number: u32 = 0,
    column_number: u32 = 0,
    script_id: []const u8 = "",
}

pub struct ConsoleMessage {
    msg_type: ConsoleMessageType = ConsoleMessageType.Log,
    text_val: []const u8 = "",
    location_val: ConsoleMessageLocation = .{},
    args_count: usize = 0,
    args_json: []const u8 = "[]",
    args_items: [8][]const u8 = undefined,
    text_buf: [512]u8 = undefined,
    text_buf_len: usize = 0,

    pub static fn init(
        msg_type: ConsoleMessageType,
        text_val: []const u8,
        loc: ConsoleMessageLocation,
        args_count: usize,
    ): ConsoleMessage {
        return ConsoleMessage{
            msg_type: msg_type,
            text_val: text_val,
            location_val: loc,
            args_count: args_count,
            args_json: "[]",
            text_buf_len: 0,
        };
    }

    pub static fn fromCdpPayload(params_json: []const u8): ConsoleMessage {
        const t_str = CdpFrameScanner.extractTopLevelField(params_json, "type", true) orelse "log";
        let mtype = ConsoleMessageType.Log;
        if (std.mem.eql(u8, t_str, "debug")) {
            mtype = ConsoleMessageType.Debug;
        } else if (std.mem.eql(u8, t_str, "info")) {
            mtype = ConsoleMessageType.Info;
        } else if (std.mem.eql(u8, t_str, "error")) {
            mtype = ConsoleMessageType.Error;
        } else if (std.mem.eql(u8, t_str, "warning") || std.mem.eql(u8, t_str, "warn")) {
            mtype = ConsoleMessageType.Warn;
        } else if (std.mem.eql(u8, t_str, "trace")) {
            mtype = ConsoleMessageType.Trace;
        } else if (std.mem.eql(u8, t_str, "assert")) {
            mtype = ConsoleMessageType.Assert;
        }
        const txt = CdpFrameScanner.extractTopLevelField(params_json, "text", true) orelse "";
        const url = CdpFrameScanner.extractTopLevelField(params_json, "url", true) orelse "";
        const raw_args = CdpFrameScanner.extractTopLevelField(params_json, "args", false) orelse "[]";

        let msg = ConsoleMessage{
            msg_type: mtype,
            text_val: txt,
            location_val: ConsoleMessageLocation{ url: url },
            args_count: 0,
            args_json: raw_args,
            text_buf_len: 0,
        };

        if (raw_args.len >= 2 && raw_args[0] == '[') {
            let i: usize = 1;
            while (i < raw_args.len && msg.args_count < 8) {
                while (i < raw_args.len && raw_args[i] != '{' && raw_args[i] != ']') : (i += 1) {}
                if (i >= raw_args.len || raw_args[i] == ']') break;
                const obj_start = i;
                let depth: usize = 0;
                let in_str = false;
                let esc = false;
                while (i < raw_args.len) : (i += 1) {
                    const ch = raw_args[i];
                    if (in_str) {
                        if (esc) {
                            esc = false;
                        } else if (ch == '\\') {
                            esc = true;
                        } else if (ch == '"') {
                            in_str = false;
                        }
                    } else {
                        if (ch == '"') {
                            in_str = true;
                        } else if (ch == '{') {
                            depth += 1;
                        } else if (ch == '}') {
                            if (depth > 0) depth -= 1;
                            if (depth == 0) {
                                i += 1;
                                break;
                            }
                        }
                    }
                }
                const obj = raw_args[obj_start..i];
                let arg_str: []const u8 = CdpFrameScanner.extractTopLevelField(obj, "value", true)
                    orelse CdpFrameScanner.extractTopLevelField(obj, "unserializableValue", true)
                    orelse CdpFrameScanner.extractTopLevelField(obj, "description", true)
                    orelse CdpFrameScanner.extractTopLevelField(obj, "value", false)
                    orelse CdpFrameScanner.extractTopLevelField(obj, "type", true)
                    orelse "";
                msg.args_items[msg.args_count] = arg_str;
                msg.args_count += 1;

                if (txt.len == 0 && arg_str.len > 0) {
                    if (msg.text_buf_len > 0 && msg.text_buf_len < msg.text_buf.len) {
                        msg.text_buf[msg.text_buf_len] = ' ';
                        msg.text_buf_len += 1;
                    }
                    const avail = msg.text_buf.len - msg.text_buf_len;
                    const take = if (arg_str.len <= avail) arg_str.len else avail;
                    if (take > 0) {
                        @memcpy(msg.text_buf[msg.text_buf_len .. msg.text_buf_len + take], arg_str[0..take]);
                        msg.text_buf_len += take;
                    }
                }
            }
        }
        return msg;
    }

    pub fn kind(): ConsoleMessageType {
        return _.msg_type;
    }

    pub fn text(): []const u8 {
        if (_.text_val.len > 0) return _.text_val;
        return _.text_buf[0.._.text_buf_len];
    }

    pub fn location(): ConsoleMessageLocation {
        return _.location_val;
    }

    pub fn argsCount(): usize {
        return _.args_count;
    }

    pub fn args(): []const []const u8 {
        return _.args_items[0.._.args_count];
    }

    pub fn argsJson(): []const u8 {
        return _.args_json;
    }
}

pub struct SecurityDetails {
    subject_name: []const u8 = "",
    issuer_val: []const u8 = "",
    valid_from: f64 = 0.0,
    valid_to: f64 = 0.0,
    protocol_val: []const u8 = "",
    san_list: [8][]const u8 = undefined,
    san_len: usize = 0,

    pub static fn init(
        subject_name: []const u8,
        issuer_val: []const u8,
        valid_from: f64,
        valid_to: f64,
        protocol_val: []const u8,
    ): SecurityDetails {
        return SecurityDetails{
            subject_name: subject_name,
            issuer_val: issuer_val,
            valid_from: valid_from,
            valid_to: valid_to,
            protocol_val: protocol_val,
            san_len: 0,
        };
    }

    pub static fn fromCdpPayload(security_json: []const u8): SecurityDetails {
        const subject = CdpFrameScanner.extractTopLevelField(security_json, "subjectName", true) orelse "";
        const iss = CdpFrameScanner.extractTopLevelField(security_json, "issuer", true) orelse "";
        const proto = CdpFrameScanner.extractTopLevelField(security_json, "protocol", true) orelse "";
        let vf: f64 = 0.0;
        let vt: f64 = 0.0;
        if (vf_str := CdpFrameScanner.extractTopLevelField(security_json, "validFrom", false)) {
            vf = std.fmt.parseFloat(f64, vf_str) catch 0.0;
        }
        if (vt_str := CdpFrameScanner.extractTopLevelField(security_json, "validTo", false)) {
            vt = std.fmt.parseFloat(f64, vt_str) catch 0.0;
        }
        return SecurityDetails{
            subject_name: subject,
            issuer_val: iss,
            valid_from: vf,
            valid_to: vt,
            protocol_val: proto,
            san_len: 0,
        };
    }

    pub fn issuer(): []const u8 {
        return _.issuer_val;
    }

    pub fn validFrom(): f64 {
        return _.valid_from;
    }

    pub fn validTo(): f64 {
        return _.valid_to;
    }

    pub fn protocol(): []const u8 {
        return _.protocol_val;
    }

    pub fn subjectName(): []const u8 {
        return _.subject_name;
    }

    pub fn subjectAlternativeNames(): []const []const u8 {
        return _.san_list[0.._.san_len];
    }
}

pub const DEFAULT_TIMEOUT_MS: u32 = 30000;

pub struct TimeoutSettings {
    default_timeout_ms: u32? = null,
    default_navigation_timeout_ms: u32? = null,

    pub static fn init(): TimeoutSettings {
        return TimeoutSettings{
            default_timeout_ms: null,
            default_navigation_timeout_ms: null,
        };
    }

    pub fn setDefaultTimeout(*_, timeout_ms: u32) {
        _.default_timeout_ms = timeout_ms;
    }

    pub fn setDefaultNavigationTimeout(*_, timeout_ms: u32) {
        _.default_navigation_timeout_ms = timeout_ms;
    }

    pub fn navigationTimeout(): u32 {
        if (nav := _.default_navigation_timeout_ms) {
            return nav;
        }
        if (def := _.default_timeout_ms) {
            return def;
        }
        return DEFAULT_TIMEOUT_MS;
    }

    pub fn timeout(): u32 {
        if (def := _.default_timeout_ms) {
            return def;
        }
        return DEFAULT_TIMEOUT_MS;
    }
}
