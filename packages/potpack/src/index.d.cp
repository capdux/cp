// Type definitions for CP

export class PotpackBox {
    w: f64,
    h: f64,
    x: f64,
    y: f64,
}

export class PotpackStats {
    w: f64,
    h: f64,
    fill: f64,
}

export class Space {
    x: f64,
    y: f64,
    w: f64,
    h: f64,
}

export fn compareBoxHeightDesc(_: void, a: PotpackBox, b: PotpackBox): bool;
export fn potpack(allocator: std.mem.Allocator, boxes: []PotpackBox): !PotpackStats;
