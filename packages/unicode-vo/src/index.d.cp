// Type definitions for CP

export enum Orientation {
    Upright,
    Rotated,
    TransformedOrUpright,
    TransformedOrRotated
}

export fn char_orientation(c: u32): Orientation;
export fn charOrientation(c: u32): Orientation;
