// Type definitions for CP

export class Lab {
    l: f32,
    a: f32,
    b: f32,
    fn init(l: f32, a: f32, b: f32): Lab;
    fn fromRgb(rgb: [3]u8): Lab;
    fn fromRgbNormalized(rgb: [3]f32): Lab;
    fn fromRgba(rgba: [4]u8): Lab;
    fn fromRgbaNormalized(rgba: [4]f32): Lab;
    fn toRgb(): [3]u8;
    fn toRgba(alpha: u8): [4]u8;
    fn toRgbNormalized(): [3]f32;
    fn toLch(): LCh;
    fn squaredDistance(other: Lab): f32;
    fn distance(other: Lab): f32;
    fn lerp(other: Lab, t: f32): Lab;
    fn eql(other: Lab): bool;
    fn approxEql(other: Lab, eps: f32): bool;
    fn relativeEql(other: Lab, eps: f32, max_relative: f32): bool;
}

export class LCh {
    l: f32,
    c: f32,
    h: f32,
    fn init(l: f32, c: f32, h: f32): LCh;
    fn fromRgb(rgb: [3]u8): LCh;
    fn fromRgba(rgba: [4]u8): LCh;
    fn fromLab(lab: Lab): LCh;
    fn toRgb(): [3]u8;
    fn toLab(): Lab;
    fn toRgba(alpha: u8): [4]u8;
    fn eql(other: LCh): bool;
    fn approxEql(other: LCh, eps: f32): bool;
    fn relativeEql(other: LCh, eps: f32, max_relative: f32): bool;
}

export fn approxRelativeF32(a: f32, b: f32, eps: f32, max_relative: f32): bool;
export fn mul3(a0: f32, a1: f32, a2: f32, b0: f32, b1: f32, b2: f32): f32;
export fn rgbToLab(r: u8, g: u8, b: u8): Lab;
export fn rgbToXyz(r: u8, g: u8, b: u8): [3]f32;
export fn rgbToXyzNormalized(rgb: [3]f32): [3]f32;
export fn rgbToXyzMap(c: f32): f32;
export fn rgbToXyzInner(r_in: f32, g_in: f32, b_in: f32): [3]f32;
export fn xyzToLabMap(c: f32): f32;
export fn xyzToLab(xyz: [3]f32): Lab;
export fn labToXyz(lab: Lab): [3]f32;
export fn xyzToRgbMap(c: f32): f32;
export fn xyzToRgbNormalized(xyz: [3]f32): [3]f32;
export fn xyzToRgb(xyz: [3]f32): [3]u8;
export fn rgbsToLabs(allocator: std.mem.Allocator, rgbs: &[][3]u8): ![]Lab;
export fn rgbBytesToLabs(allocator: std.mem.Allocator, bytes: &[]u8): ![]Lab;
export fn labsToRgbs(allocator: std.mem.Allocator, labs: &[]Lab): ![][3]u8;
export fn labsToRgbBytes(allocator: std.mem.Allocator, labs: &[]Lab): ![]u8;
export fn scalarRgbsToLabs(allocator: std.mem.Allocator, rgbs: &[][3]u8): ![]Lab;
export fn scalarRgbBytesToLabs(allocator: std.mem.Allocator, bytes: &[]u8): ![]Lab;
export fn scalarLabsToRgbs(allocator: std.mem.Allocator, labs: &[]Lab): ![][3]u8;
export fn scalarLabsToRgbBytes(allocator: std.mem.Allocator, labs: &[]Lab): ![]u8;
export fn rgbaBytesToLabs(allocator: std.mem.Allocator, bytes: &[]u8): ![]Lab;
export fn labsToRgbaBytes(allocator: std.mem.Allocator, labs: &[]Lab, alpha: u8): ![]u8;
export fn rgbsToLchs(allocator: std.mem.Allocator, rgbs: &[][3]u8): ![]LCh;
export fn lchsToRgbs(allocator: std.mem.Allocator, lchs: &[]LCh): ![][3]u8;
export fn labsToLchs(allocator: std.mem.Allocator, labs: &[]Lab): ![]LCh;
export fn lchsToLabs(allocator: std.mem.Allocator, lchs: &[]LCh): ![]Lab;
