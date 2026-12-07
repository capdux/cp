// Source: npm/potpack@2.1.0 (https://github.com/mapbox/potpack, ISC) | Upstream LOC: 117 -> CP LOC: 118 (100.9%)
const std = @import("std");

/// Input/output 2D rectangle box for packing.
pub struct PotpackBox {
    w: f64,
    h: f64,
    x: f64 = 0,
    y: f64 = 0,
}

/// Packing result container dimensions and space utilization.
pub struct PotpackStats {
    w: f64,
    h: f64,
    fill: f64,
}

struct Space {
    x: f64,
    y: f64,
    w: f64,
    h: f64,
}

fn compareBoxHeightDesc(_: void, a: PotpackBox, b: PotpackBox) -> bool {
    return a.h > b.h;
}

/// Packs 2D rectangles into a near-square container.
/// Mutates `boxes` in-place: sorts by height descending and fills `x`, `y`.
pub fn potpack(allocator: std.mem.Allocator, boxes: []PotpackBox) -> !PotpackStats {
    // calculate total box area and maximum box width
    let area: f64 = 0;
    let maxWidth: f64 = 0;

    for (box of boxes) {
        area += box.w * box.h;
        maxWidth = @max(maxWidth, box.w);
    }

    // sort the boxes for insertion by height, descending
    std.mem.sort(PotpackBox, boxes, {}, compareBoxHeightDesc);

    // aim for a squarish resulting container,
    // slightly adjusted for sub-100% space utilization
    const startWidth = @max(@ceil(@sqrt(area / 0.95)), maxWidth);

    // start with a single empty space, unbounded at the bottom
    let spaces: std.ArrayList(Space) = .empty;
    defer spaces.deinit(allocator);
    try spaces.append(allocator, Space{
        x: 0,
        y: 0,
        w: startWidth,
        h: std.math.inf(f64),
    });

    let width: f64 = 0;
    let height: f64 = 0;

    for (bi of 0..boxes.len) {
        let box = &boxes[bi];
        // look through spaces backwards so that we check smaller spaces first
        let i: usize = spaces.items.len;
        while (i > 0) {
            i -= 1;
            let space = &spaces.items[i];

            // look for empty spaces that can accommodate the current box
            if (box.w > space.w or box.h > space.h) continue;

            // found the space; add the box to its top-left corner
            box.x = space.x;
            box.y = space.y;

            height = @max(height, box.y + box.h);
            width = @max(width, box.x + box.w);

            if (box.w == space.w and box.h == space.h) {
                // space matches the box exactly; remove it
                const last = spaces.pop();
                if (l := last) {
                    if (i < spaces.items.len) {
                        spaces.items[i] = l;
                    }
                }
            } else if (box.h == space.h) {
                // space matches the box height; update it accordingly
                space.x += box.w;
                space.w -= box.w;
            } else if (box.w == space.w) {
                // space matches the box width; update it accordingly
                space.y += box.h;
                space.h -= box.h;
            } else {
                // otherwise the box splits the space into two spaces
                const new_space = Space{
                    x: space.x + box.w,
                    y: space.y,
                    w: space.w - box.w,
                    h: box.h,
                };
                space.y += box.h;
                space.h -= box.h;
                try spaces.append(allocator, new_space);
            }
            break;
        }
    }

    const totalArea = width * height;
    return PotpackStats{
        w: width,
        h: height,
        fill: if (totalArea > 0) area / totalArea else 0,
    };
}
