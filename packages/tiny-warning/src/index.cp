// Source: npm/tiny-warning@1.0.3 (https://github.com/alexreardon/tiny-warning, MIT) | Upstream LOC: 30 -> CP LOC: 30 (100.0%)
const std = @import("std");

let is_production: bool = false;
let warning_count: usize = 0;
let last_buf: [512]u8 = undefined;
let last_len: usize = 0;

pub fn setProduction(prod: bool) { is_production = prod; }
pub fn isProduction(): bool { return is_production; }
pub fn warningCount(): usize { return warning_count; }
pub fn lastWarning(): []const u8 { return last_buf[0..last_len]; }

pub fn resetWarnings() {
    warning_count = 0;
    last_len = 0;
}

pub fn warning(condition: bool, message: []const u8) {
    if (!is_production) {
        if (condition) return;
        const prefix = "Warning: ";
        const p_len = prefix.len;
        const m_len = @min(message.len, last_buf.len - p_len);
        @memcpy(last_buf[0..p_len], prefix);
        @memcpy(last_buf[p_len .. p_len + m_len], message[0..m_len]);
        last_len = p_len + m_len;
        warning_count += 1;
    }
}
