// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 SETTINGS frame (RFC 9113 Section 6.5, RFC 8441 Extended CONNECT).

import {
    HEADER_LEN,
    FrameError,
    FrameSize,
    Head,
    Kind,
    StreamId,
    putBeU16,
    putBeU32,
    unpackOctets2,
    unpackOctets4,
} from "./frame_core.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// SETTINGS frame `ACK` flag bit (`0x1`).
pub const SETTINGS_FLAG_ACK: u8 = 0x1;
/// Mask of all defined SETTINGS frame flags.
pub const SETTINGS_FLAG_ALL: u8 = SETTINGS_FLAG_ACK;

/// Default value of `SETTINGS_HEADER_TABLE_SIZE` (`4,096` bytes).
pub const DEFAULT_SETTINGS_HEADER_TABLE_SIZE: usize = 4096;
/// Default value of `SETTINGS_INITIAL_WINDOW_SIZE` (`65,535` bytes).
pub const DEFAULT_INITIAL_WINDOW_SIZE: u32 = 65535;
/// Default value of `SETTINGS_MAX_FRAME_SIZE` (`16,384` bytes).
pub const DEFAULT_MAX_FRAME_SIZE: u32 = 16384;
/// Upper bound of `SETTINGS_INITIAL_WINDOW_SIZE` (`2^31 - 1`).
pub const MAX_INITIAL_WINDOW_SIZE: usize = 0x7FFF_FFFF;
/// Upper bound of `SETTINGS_MAX_FRAME_SIZE` (`2^24 - 1` = `16,777,215`).
pub const MAX_MAX_FRAME_SIZE: u32 = 0x00FF_FFFF;

/// Wire identifier for `SETTINGS_HEADER_TABLE_SIZE` (`0x1`).
pub const SETTING_ID_HEADER_TABLE_SIZE: u16 = 1;
/// Wire identifier for `SETTINGS_ENABLE_PUSH` (`0x2`).
pub const SETTING_ID_ENABLE_PUSH: u16 = 2;
/// Wire identifier for `SETTINGS_MAX_CONCURRENT_STREAMS` (`0x3`).
pub const SETTING_ID_MAX_CONCURRENT_STREAMS: u16 = 3;
/// Wire identifier for `SETTINGS_INITIAL_WINDOW_SIZE` (`0x4`).
pub const SETTING_ID_INITIAL_WINDOW_SIZE: u16 = 4;
/// Wire identifier for `SETTINGS_MAX_FRAME_SIZE` (`0x5`).
pub const SETTING_ID_MAX_FRAME_SIZE: u16 = 5;
/// Wire identifier for `SETTINGS_MAX_HEADER_LIST_SIZE` (`0x6`).
pub const SETTING_ID_MAX_HEADER_LIST_SIZE: u16 = 6;
/// Wire identifier for `SETTINGS_ENABLE_CONNECT_PROTOCOL` (`0x8`, RFC 8441).
pub const SETTING_ID_ENABLE_CONNECT_PROTOCOL: u16 = 8;

/// Flags bitfield for HTTP/2 `SETTINGS` frames.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SettingsFlags {
    /// Masked flag bits.
    pub bits: u8 = 0;

    /// Returns empty `SettingsFlags` (`0`).
    pub static fn empty(): SettingsFlags {
        return SettingsFlags{ bits: 0 };
    }

    /// Loads `SettingsFlags` from raw wire bits.
    pub static fn load(raw: u8): SettingsFlags {
        return SettingsFlags{ bits: raw & SETTINGS_FLAG_ALL };
    }

    /// Returns `SettingsFlags` with `ACK` set.
    pub static fn ack(): SettingsFlags {
        return SettingsFlags{ bits: SETTINGS_FLAG_ACK };
    }

    /// Returns true if the `ACK` flag is set.
    pub fn isAck(): bool {
        return (_.bits & SETTINGS_FLAG_ACK) == SETTINGS_FLAG_ACK;
    }

    /// Returns the raw flags byte.
    pub fn asU8(): u8 {
        return _.bits;
    }
}

/// Known HTTP/2 SETTINGS parameter identifiers (RFC 9113 Section 6.5.2 & RFC 8441).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SettingKind {
    /// `SETTINGS_HEADER_TABLE_SIZE` (`0x1`).
    HeaderTableSize = 1,
    /// `SETTINGS_ENABLE_PUSH` (`0x2`).
    EnablePush = 2,
    /// `SETTINGS_MAX_CONCURRENT_STREAMS` (`0x3`).
    MaxConcurrentStreams = 3,
    /// `SETTINGS_INITIAL_WINDOW_SIZE` (`0x4`).
    InitialWindowSize = 4,
    /// `SETTINGS_MAX_FRAME_SIZE` (`0x5`).
    MaxFrameSize = 5,
    /// `SETTINGS_MAX_HEADER_LIST_SIZE` (`0x6`).
    MaxHeaderListSize = 6,
    /// `SETTINGS_ENABLE_CONNECT_PROTOCOL` (`0x8`).
    EnableConnectProtocol = 8,
}

/// A single parsed HTTP/2 SETTINGS key/value pair (6 bytes on the wire).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Setting {
    /// Parameter identifier.
    pub param_kind: SettingKind = SettingKind.HeaderTableSize;
    /// 32-bit unsigned parameter value.
    pub val: u32 = 0;

    /// Creates a `Setting` from a wire 16-bit ID and 32-bit value, or `null` if unknown.
    pub static fn fromId(id: u16, v: u32): Setting? {
        match (id) {
            1 => return Setting{ param_kind: SettingKind.HeaderTableSize, val: v };
            2 => return Setting{ param_kind: SettingKind.EnablePush, val: v };
            3 => return Setting{ param_kind: SettingKind.MaxConcurrentStreams, val: v };
            4 => return Setting{ param_kind: SettingKind.InitialWindowSize, val: v };
            5 => return Setting{ param_kind: SettingKind.MaxFrameSize, val: v };
            6 => return Setting{ param_kind: SettingKind.MaxHeaderListSize, val: v };
            8 => return Setting{ param_kind: SettingKind.EnableConnectProtocol, val: v };
            else => return null;
        }
    }

    /// Parses a single 6-byte setting entry from `raw` starting at `offset`.
    pub static fn loadAt(raw: []const u8, offset: usize): Setting? {
        if (offset + 6 > raw.len) {
            return null;
        }
        const id = unpackOctets2(raw, offset);
        const v = unpackOctets4(raw, offset + 2);
        return Setting.fromId(id, v);
    }

    /// Returns the wire 16-bit parameter ID.
    pub fn wireId(): u16 {
        match (_.param_kind) {
            SettingKind.HeaderTableSize => return SETTING_ID_HEADER_TABLE_SIZE;
            SettingKind.EnablePush => return SETTING_ID_ENABLE_PUSH;
            SettingKind.MaxConcurrentStreams => return SETTING_ID_MAX_CONCURRENT_STREAMS;
            SettingKind.InitialWindowSize => return SETTING_ID_INITIAL_WINDOW_SIZE;
            SettingKind.MaxFrameSize => return SETTING_ID_MAX_FRAME_SIZE;
            SettingKind.MaxHeaderListSize => return SETTING_ID_MAX_HEADER_LIST_SIZE;
            SettingKind.EnableConnectProtocol => return SETTING_ID_ENABLE_CONNECT_PROTOCOL;
        }
    }

    /// Encodes this 6-byte setting entry into `dst` at `offset`.
    pub fn encode(dst: []u8, offset: usize): usize {
        if (offset + 6 > dst.len) {
            return 0;
        }
        * = putBeU16(dst, offset, _.wireId());
        * = putBeU32(dst, offset + 2, _.val);
        return 6;
    }
}

/// HTTP/2 `SETTINGS` frame (RFC 9113 Section 6.5).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Settings {
    /// SETTINGS frame flags (`ACK`).
    pub flags: SettingsFlags = SettingsFlags{ bits: 0 };
    /// Optional `SETTINGS_HEADER_TABLE_SIZE`.
    pub opt_header_table_size: u32? = null;
    /// Optional `SETTINGS_ENABLE_PUSH` (`0` or `1`).
    pub opt_enable_push: u32? = null;
    /// Optional `SETTINGS_MAX_CONCURRENT_STREAMS`.
    pub opt_max_concurrent_streams: u32? = null;
    /// Optional `SETTINGS_INITIAL_WINDOW_SIZE`.
    pub opt_initial_window_size: u32? = null;
    /// Optional `SETTINGS_MAX_FRAME_SIZE`.
    pub opt_max_frame_size: u32? = null;
    /// Optional `SETTINGS_MAX_HEADER_LIST_SIZE`.
    pub opt_max_header_list_size: u32? = null;
    /// Optional `SETTINGS_ENABLE_CONNECT_PROTOCOL` (`0` or `1`).
    pub opt_enable_connect_protocol: u32? = null;

    /// Creates an empty default `SETTINGS` frame (non-ACK).
    pub static fn default(): Settings {
        return Settings{
            flags: SettingsFlags.empty(),
            opt_header_table_size: null,
            opt_enable_push: null,
            opt_max_concurrent_streams: null,
            opt_initial_window_size: null,
            opt_max_frame_size: null,
            opt_max_header_list_size: null,
            opt_enable_connect_protocol: null,
        };
    }

    /// Creates a `SETTINGS` ACK frame.
    pub static fn ack(): Settings {
        let s = Settings.default();
        s.flags = SettingsFlags.ack();
        return s;
    }

    /// Returns true if this frame is a `SETTINGS` ACK.
    pub fn isAck(): bool {
        return _.flags.isAck();
    }

    /// Returns `SETTINGS_INITIAL_WINDOW_SIZE` if present.
    pub fn initialWindowSize(): u32? {
        return _.opt_initial_window_size;
    }

    /// Sets `SETTINGS_INITIAL_WINDOW_SIZE`.
    pub fn setInitialWindowSize(*_, size: u32?) {
        _.opt_initial_window_size = size;
    }

    /// Returns `SETTINGS_MAX_CONCURRENT_STREAMS` if present.
    pub fn maxConcurrentStreams(): u32? {
        return _.opt_max_concurrent_streams;
    }

    /// Sets `SETTINGS_MAX_CONCURRENT_STREAMS`.
    pub fn setMaxConcurrentStreams(*_, max_val: u32?) {
        _.opt_max_concurrent_streams = max_val;
    }

    /// Returns `SETTINGS_MAX_FRAME_SIZE` if present.
    pub fn maxFrameSize(): u32? {
        return _.opt_max_frame_size;
    }

    /// Sets `SETTINGS_MAX_FRAME_SIZE` if within `[DEFAULT_MAX_FRAME_SIZE, MAX_MAX_FRAME_SIZE]`.
    pub fn setMaxFrameSize(*_, size: u32?): bool {
        if (val := size) {
            if (val < DEFAULT_MAX_FRAME_SIZE || val > MAX_MAX_FRAME_SIZE) {
                return false;
            }
        }
        _.opt_max_frame_size = size;
        return true;
    }

    /// Returns `SETTINGS_MAX_HEADER_LIST_SIZE` if present.
    pub fn maxHeaderListSize(): u32? {
        return _.opt_max_header_list_size;
    }

    /// Sets `SETTINGS_MAX_HEADER_LIST_SIZE`.
    pub fn setMaxHeaderListSize(*_, size: u32?) {
        _.opt_max_header_list_size = size;
    }

    /// Returns `SETTINGS_ENABLE_PUSH` as `bool?` if present.
    pub fn isPushEnabled(): bool? {
        if (val := _.opt_enable_push) {
            return val != 0;
        }
        return null;
    }

    /// Sets `SETTINGS_ENABLE_PUSH`.
    pub fn setEnablePush(*_, enable: bool) {
        _.opt_enable_push = if (enable) (1 as u32) else (0 as u32);
    }

    /// Returns `SETTINGS_ENABLE_CONNECT_PROTOCOL` as `bool?` if present.
    pub fn isExtendedConnectProtocolEnabled(): bool? {
        if (val := _.opt_enable_connect_protocol) {
            return val != 0;
        }
        return null;
    }

    /// Sets `SETTINGS_ENABLE_CONNECT_PROTOCOL`.
    pub fn setEnableConnectProtocol(*_, val: u32?) {
        _.opt_enable_connect_protocol = val;
    }

    /// Returns `SETTINGS_HEADER_TABLE_SIZE` if present.
    pub fn headerTableSize(): u32? {
        return _.opt_header_table_size;
    }

    /// Sets `SETTINGS_HEADER_TABLE_SIZE`.
    pub fn setHeaderTableSize(*_, size: u32?) {
        _.opt_header_table_size = size;
    }

    /// Returns the number of populated settings entries in this frame.
    pub fn settingCount(): usize {
        let count: usize = 0;
        if (_ := _.opt_header_table_size) { count += 1; }
        if (_ := _.opt_enable_push) { count += 1; }
        if (_ := _.opt_max_concurrent_streams) { count += 1; }
        if (_ := _.opt_initial_window_size) { count += 1; }
        if (_ := _.opt_max_frame_size) { count += 1; }
        if (_ := _.opt_max_header_list_size) { count += 1; }
        if (_ := _.opt_enable_connect_protocol) { count += 1; }
        return count;
    }

    /// Returns the wire payload length in bytes (`settingCount() * 6`).
    pub fn payloadLen(): usize {
        return _.settingCount() * 6;
    }

    /// Returns the total encoded wire length (9-byte header + payload).
    pub fn encodedLen(): usize {
        return HEADER_LEN + _.payloadLen();
    }

    /// Loads a `SETTINGS` frame from `frame_head` and wire payload bytes.
    pub static fn load(frame_head: Head, payload: []const u8): SettingsLoadResult {
        if (!frame_head.streamId().isZero()) {
            return SettingsLoadResult{
                frame: Settings.default(),
                ok: false,
                err: FrameError.InvalidStreamId,
            };
        }
        const fl = SettingsFlags.load(frame_head.flag());
        if (fl.isAck()) {
            if (payload.len != 0) {
                return SettingsLoadResult{
                    frame: Settings.default(),
                    ok: false,
                    err: FrameError.InvalidPayloadLength,
                };
            }
            return SettingsLoadResult{
                frame: Settings.ack(),
                ok: true,
                err: FrameError.InvalidPayloadLength,
            };
        }
        if ((payload.len % 6) != 0) {
            return SettingsLoadResult{
                frame: Settings.default(),
                ok: false,
                err: FrameError.InvalidPayloadAckSettings,
            };
        }
        let settings = Settings.default();
        let pos: usize = 0;
        while (pos < payload.len) {
            if (entry := Setting.loadAt(payload, pos)) {
                match (entry.param_kind) {
                    SettingKind.HeaderTableSize => {
                        settings.opt_header_table_size = entry.val;
                    }
                    SettingKind.EnablePush => {
                        if (entry.val != 0 && entry.val != 1) {
                            return SettingsLoadResult{
                                frame: Settings.default(),
                                ok: false,
                                err: FrameError.InvalidSettingValue,
                            };
                        }
                        settings.opt_enable_push = entry.val;
                    }
                    SettingKind.MaxConcurrentStreams => {
                        settings.opt_max_concurrent_streams = entry.val;
                    }
                    SettingKind.InitialWindowSize => {
                        if ((entry.val as usize) > MAX_INITIAL_WINDOW_SIZE) {
                            return SettingsLoadResult{
                                frame: Settings.default(),
                                ok: false,
                                err: FrameError.InvalidSettingValue,
                            };
                        }
                        settings.opt_initial_window_size = entry.val;
                    }
                    SettingKind.MaxFrameSize => {
                        if (entry.val < DEFAULT_MAX_FRAME_SIZE || entry.val > MAX_MAX_FRAME_SIZE) {
                            return SettingsLoadResult{
                                frame: Settings.default(),
                                ok: false,
                                err: FrameError.InvalidSettingValue,
                            };
                        }
                        settings.opt_max_frame_size = entry.val;
                    }
                    SettingKind.MaxHeaderListSize => {
                        settings.opt_max_header_list_size = entry.val;
                    }
                    SettingKind.EnableConnectProtocol => {
                        if (entry.val != 0 && entry.val != 1) {
                            return SettingsLoadResult{
                                frame: Settings.default(),
                                ok: false,
                                err: FrameError.InvalidSettingValue,
                            };
                        }
                        settings.opt_enable_connect_protocol = entry.val;
                    }
                }
            }
            pos += 6;
        }
        return SettingsLoadResult{
            frame: settings,
            ok: true,
            err: FrameError.InvalidSettingValue,
        };
    }

    /// Encodes the `SETTINGS` frame into `dst` at `offset`.
    /// Returns total bytes written, or `0` if `dst` has insufficient space.
    pub fn encode(dst: []u8, offset: usize): usize {
        const plen = _.payloadLen();
        const total = HEADER_LEN + plen;
        if (offset + total > dst.len) {
            return 0;
        }
        const h = Head.new(Kind.Settings, _.flags.asU8(), StreamId.zero());
        * = h.encode(plen, dst, offset);
        let pos = offset + HEADER_LEN;
        if (v := _.opt_header_table_size) {
            const s = Setting{ param_kind: SettingKind.HeaderTableSize, val: v };
            pos += s.encode(dst, pos);
        }
        if (v := _.opt_enable_push) {
            const s = Setting{ param_kind: SettingKind.EnablePush, val: v };
            pos += s.encode(dst, pos);
        }
        if (v := _.opt_max_concurrent_streams) {
            const s = Setting{ param_kind: SettingKind.MaxConcurrentStreams, val: v };
            pos += s.encode(dst, pos);
        }
        if (v := _.opt_initial_window_size) {
            const s = Setting{ param_kind: SettingKind.InitialWindowSize, val: v };
            pos += s.encode(dst, pos);
        }
        if (v := _.opt_max_frame_size) {
            const s = Setting{ param_kind: SettingKind.MaxFrameSize, val: v };
            pos += s.encode(dst, pos);
        }
        if (v := _.opt_max_header_list_size) {
            const s = Setting{ param_kind: SettingKind.MaxHeaderListSize, val: v };
            pos += s.encode(dst, pos);
        }
        if (v := _.opt_enable_connect_protocol) {
            const s = Setting{ param_kind: SettingKind.EnableConnectProtocol, val: v };
            pos += s.encode(dst, pos);
        }
        return pos - offset;
    }
}

/// Result of decoding a [`Settings`] frame.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SettingsLoadResult {
    /// Decoded SETTINGS frame when `ok` is true.
    pub frame: Settings = Settings{
        flags: SettingsFlags{ bits: 0 },
        opt_header_table_size: null,
        opt_enable_push: null,
        opt_max_concurrent_streams: null,
        opt_initial_window_size: null,
        opt_max_frame_size: null,
        opt_max_header_list_size: null,
        opt_enable_connect_protocol: null,
    };
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Error code when `ok` is false.
    pub err: FrameError = FrameError.InvalidSettingValue;
}
