// Type definitions for CP

export class Kuler {
    text: &[]u8,
    prefix: &[]u8,
    suffix: &[]u8,
    fn init(text: &[]u8): Kuler;
    fn hex(color: &[]u8): [3]u8;
    fn rgb(r: u8, g: u8, b: u8): u8;
    fn ansi(r: f64, g: f64, b: f64): u8;
    fn reset(allocator: std.mem.Allocator): ![]u8;
    fn style(allocator: std.mem.Allocator, color: &[]u8): ![]u8;
}

export fn hexDigit(ch: u8): u8;
export fn parseHexByte(hi: u8, lo: u8): u8;
export fn parseHex(color: &[]u8): [3]u8;
export fn ansiCode(r: f64, g: f64, b: f64): u8;
export fn rgbToAnsi(r: u8, g: u8, b: u8): u8;
export fn kuler(text: &[]u8): Kuler;
export fn kulerStyle(allocator: std.mem.Allocator, text: &[]u8, color: &[]u8): ![]u8;
