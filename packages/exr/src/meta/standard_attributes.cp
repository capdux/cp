// OpenEXR Standard Attributes helpers: camera projection, EV100 exposure, capture dates, and SMPTE TimeCode strings.
// Ported from OpenEXR `ImfStandardAttributes` conventions.

const std = @import("std");
import { ExrError } from "../error.cp";
import { Matrix4x4, TimeCode, Rational } from "./attribute.cp";
import { Vec3F32 } from "../image/envmap.cp";

const PI: f32 = 3.14159265358979323846;

/// Parsed OpenEXR `capDate` timestamp (`"YYYY:MM:DD HH:MM:SS"`).
pub struct CaptureDate {
    pub year: u16,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,

    /// Parse an OpenEXR `capDate` string (`"YYYY:MM:DD HH:MM:SS"`, exact length 19).
    pub static fn parse(s: []const u8): CaptureDate ! ExrError {
        if (s.len != 19) return ExrError.Invalid;
        if (s[4] != ':' || s[7] != ':' || s[10] != ' ' || s[13] != ':' || s[16] != ':') {
            return ExrError.Invalid;
        }
        const year = std.fmt.parseInt(u16, s[0..4], 10) catch return ExrError.Invalid;
        const month = std.fmt.parseInt(u8, s[5..7], 10) catch return ExrError.Invalid;
        const day = std.fmt.parseInt(u8, s[8..10], 10) catch return ExrError.Invalid;
        const hour = std.fmt.parseInt(u8, s[11..13], 10) catch return ExrError.Invalid;
        const minute = std.fmt.parseInt(u8, s[14..16], 10) catch return ExrError.Invalid;
        const second = std.fmt.parseInt(u8, s[17..19], 10) catch return ExrError.Invalid;

        if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 || second > 60) {
            return ExrError.Invalid;
        }

        return CaptureDate {
            year: year,
            month: month,
            day: day,
            hour: hour,
            minute: minute,
            second: second,
        };
    }

    /// Format into a fixed 19-byte OpenEXR `capDate` string (`"YYYY:MM:DD HH:MM:SS"`).
    pub fn format(): [19]u8 {
        let buf: [19]u8 = [0; 19];
        writeDec4(buf[0..4], _.year);
        buf[4] = ':';
        writeDec2(buf[5..7], _.month);
        buf[7] = ':';
        writeDec2(buf[8..10], _.day);
        buf[10] = ' ';
        writeDec2(buf[11..13], _.hour);
        buf[13] = ':';
        writeDec2(buf[14..16], _.minute);
        buf[16] = ':';
        writeDec2(buf[17..19], _.second);
        return buf;
    }

    pub fn eql(other: CaptureDate): bool {
        return _.year == other.year &&
            _.month == other.month &&
            _.day == other.day &&
            _.hour == other.hour &&
            _.minute == other.minute &&
            _.second == other.second;
    }
}

fn writeDec2(dst: []u8, v: u8) {
    dst[0] = '0' + ((v / 10) % 10);
    dst[1] = '0' + (v % 10);
}

fn writeDec4(dst: []u8, v: u16) {
    dst[0] = '0' + (((v / 1000) % 10) as u8);
    dst[1] = '0' + (((v / 100) % 10) as u8);
    dst[2] = '0' + (((v / 10) % 10) as u8);
    dst[3] = '0' + ((v % 10) as u8);
}

/// Format an OpenEXR `TimeCode` as an 11-byte SMPTE string (`"HH:MM:SS:FF"` or `"HH:MM:SS;FF"` for drop-frame).
pub fn formatTimeCodeSmpte(tc: TimeCode): [11]u8 {
    let buf: [11]u8 = [0; 11];
    writeDec2(buf[0..2], tc.hours);
    buf[2] = ':';
    writeDec2(buf[3..5], tc.minutes);
    buf[5] = ':';
    writeDec2(buf[6..8], tc.seconds);
    buf[8] = if (tc.drop_frame) ';' else ':';
    writeDec2(buf[9..11], tc.frame);
    return buf;
}

/// Parse an 11-byte SMPTE timecode string (`"HH:MM:SS:FF"` or `"HH:MM:SS;FF"`) into a `TimeCode`.
pub fn parseTimeCodeSmpte(s: []const u8): TimeCode ! ExrError {
    if (s.len != 11) return ExrError.Invalid;
    if (s[2] != ':' || s[5] != ':' || (s[8] != ':' && s[8] != ';')) return ExrError.Invalid;

    const hours = std.fmt.parseInt(u8, s[0..2], 10) catch return ExrError.Invalid;
    const minutes = std.fmt.parseInt(u8, s[3..5], 10) catch return ExrError.Invalid;
    const seconds = std.fmt.parseInt(u8, s[6..8], 10) catch return ExrError.Invalid;
    const frame = std.fmt.parseInt(u8, s[9..11], 10) catch return ExrError.Invalid;

    if (hours > 23 || minutes > 59 || seconds > 59 || frame > 59) return ExrError.Invalid;

    return TimeCode {
        hours: hours,
        minutes: minutes,
        seconds: seconds,
        frame: frame,
        drop_frame: s[8] == ';',
        color_frame: false,
        field_phase: false,
        binary_group_flags: [false, false, false],
        binary_groups: [0, 0, 0, 0, 0, 0, 0, 0],
    };
}

/// Standard cinema / broadcast `framesPerSecond` rational presets.
pub fn fps24(): Rational { return Rational.new(24, 1); }
pub fn fps23_976(): Rational { return Rational.new(24000, 1001); }
pub fn fps25(): Rational { return Rational.new(25, 1); }
pub fn fps29_97(): Rational { return Rational.new(30000, 1001); }
pub fn fps30(): Rational { return Rational.new(30, 1); }
pub fn fps60(): Rational { return Rational.new(60, 1); }

/// Compute OpenEXR `screenWindowWidth` from a horizontal field-of-view in degrees (`2 * tan(fov/2)`).
pub fn screenWindowWidthFromHorizontalFov(fov_degrees: f32): f32 {
    const half_rad = (fov_degrees * 0.5) * (PI / 180.0);
    return 2.0 * @tan(half_rad);
}

/// Compute horizontal field-of-view in degrees from OpenEXR `screenWindowWidth`.
pub fn horizontalFovFromScreenWindowWidth(screen_window_width: f32): f32 {
    return 2.0 * std.math.atan(screen_window_width * 0.5) * (180.0 / PI);
}

/// Compute photographic EV100 from OpenEXR `aperture` (f-number), `expTime` (seconds), and `isoSpeed`.
pub fn computeEv100(aperture: f32, exposure_seconds: f32, iso_speed: f32): f32 {
    if (aperture <= 0.0 || exposure_seconds <= 0.0 || iso_speed <= 0.0) return 0.0;
    const ratio = (aperture * aperture) / exposure_seconds;
    return std.math.log2(ratio * (100.0 / iso_speed));
}

/// Build a right-handed `worldToCamera` 4x4 look-at matrix (OpenEXR convention: camera looks down +Z or -Z).
pub fn buildWorldToCameraMatrix(eye: Vec3F32, target: Vec3F32, up: Vec3F32): Matrix4x4 {
    const f = Vec3F32.new(target.x - eye.x, target.y - eye.y, target.z - eye.z).normalize();
    const s = f.cross(up).normalize();
    const u = s.cross(f);

    return Matrix4x4 {
        data: [
            s.x,  u.x,  -f.x, 0.0,
            s.y,  u.y,  -f.y, 0.0,
            s.z,  u.z,  -f.z, 0.0,
            -s.dot(eye), -u.dot(eye), f.dot(eye), 1.0,
        ],
    };
}
