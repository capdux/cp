// Type definitions for CP

export fn emptyLayer(): Layer;
export fn collectKeys(allocator: std.mem.Allocator, layer: Layer, seen: &mut std.StringHashMapUnmanaged(void), out: &mut std.ArrayList([]const u8)): !void;
export class ProtoList {
    allocator: std.mem.Allocator,
    list: std.ArrayList(Layer),
    root: Layer?,
    fn init(allocator: std.mem.Allocator): ProtoList;
    fn deinit(_: auto);
    fn length(): usize;
    fn store(_: auto): (&mut Layer)?;
    fn pop(_: auto): Layer?;
    fn setRoot(_: auto, layer: Layer?);
    fn push(_: auto, obj: Layer): !usize;
    fn unshift(_: auto, obj: Layer): !usize;
    fn shift(_: auto): Layer?;
    fn get(key: string): string?;
    fn set(_: auto, key: string, val: string, save: bool): !void;
    fn keys(allocator: std.mem.Allocator): ![]&[]u8;
    fn snapshot(allocator: std.mem.Allocator): !Layer;
    fn slice(start: usize, end: usize): &[]Layer;
    fn splice(_: auto, allocator: std.mem.Allocator, start: usize, delete_count: usize, items: &[]Layer): ![]Layer;
}

