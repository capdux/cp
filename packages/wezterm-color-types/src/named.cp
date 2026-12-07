// X11 / SVG / CSS3 named color table for wezterm-color-types.
const std = @import("std");

pub struct NamedRgba {
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,
}

struct NamedEntry {
    name: []const u8,
    r: u8,
    g: u8,
    b: u8,
    a: u8,
}

const NAMED_TABLE: [152]NamedEntry = [
    NamedEntry { name: "transparent", r: 0, g: 0, b: 0, a: 0 }, NamedEntry { name: "none", r: 0, g: 0, b: 0, a: 0 },
    NamedEntry { name: "clear", r: 0, g: 0, b: 0, a: 0 }, NamedEntry { name: "aliceblue", r: 240, g: 248, b: 255, a: 255 },
    NamedEntry { name: "antiquewhite", r: 250, g: 235, b: 215, a: 255 }, NamedEntry { name: "aqua", r: 0, g: 255, b: 255, a: 255 },
    NamedEntry { name: "aquamarine", r: 127, g: 255, b: 212, a: 255 }, NamedEntry { name: "azure", r: 240, g: 255, b: 255, a: 255 },
    NamedEntry { name: "beige", r: 245, g: 245, b: 220, a: 255 }, NamedEntry { name: "bisque", r: 255, g: 228, b: 196, a: 255 },
    NamedEntry { name: "black", r: 0, g: 0, b: 0, a: 255 }, NamedEntry { name: "blanchedalmond", r: 255, g: 235, b: 205, a: 255 },
    NamedEntry { name: "blue", r: 0, g: 0, b: 255, a: 255 }, NamedEntry { name: "blueviolet", r: 138, g: 43, b: 226, a: 255 },
    NamedEntry { name: "brown", r: 165, g: 42, b: 42, a: 255 }, NamedEntry { name: "burlywood", r: 222, g: 184, b: 135, a: 255 },
    NamedEntry { name: "cadetblue", r: 95, g: 158, b: 160, a: 255 }, NamedEntry { name: "chartreuse", r: 127, g: 255, b: 0, a: 255 },
    NamedEntry { name: "chocolate", r: 210, g: 105, b: 30, a: 255 }, NamedEntry { name: "coral", r: 255, g: 127, b: 80, a: 255 },
    NamedEntry { name: "cornflowerblue", r: 100, g: 149, b: 237, a: 255 }, NamedEntry { name: "cornsilk", r: 255, g: 248, b: 220, a: 255 },
    NamedEntry { name: "crimson", r: 220, g: 20, b: 60, a: 255 }, NamedEntry { name: "cyan", r: 0, g: 255, b: 255, a: 255 },
    NamedEntry { name: "darkblue", r: 0, g: 0, b: 139, a: 255 }, NamedEntry { name: "darkcyan", r: 0, g: 139, b: 139, a: 255 },
    NamedEntry { name: "darkgoldenrod", r: 184, g: 134, b: 11, a: 255 }, NamedEntry { name: "darkgray", r: 169, g: 169, b: 169, a: 255 },
    NamedEntry { name: "darkgreen", r: 0, g: 100, b: 0, a: 255 }, NamedEntry { name: "darkgrey", r: 169, g: 169, b: 169, a: 255 },
    NamedEntry { name: "darkkhaki", r: 189, g: 183, b: 107, a: 255 }, NamedEntry { name: "darkmagenta", r: 139, g: 0, b: 139, a: 255 },
    NamedEntry { name: "darkolivegreen", r: 85, g: 107, b: 47, a: 255 }, NamedEntry { name: "darkorange", r: 255, g: 140, b: 0, a: 255 },
    NamedEntry { name: "darkorchid", r: 153, g: 50, b: 204, a: 255 }, NamedEntry { name: "darkred", r: 139, g: 0, b: 0, a: 255 },
    NamedEntry { name: "darksalmon", r: 233, g: 150, b: 122, a: 255 }, NamedEntry { name: "darkseagreen", r: 143, g: 188, b: 143, a: 255 },
    NamedEntry { name: "darkslateblue", r: 72, g: 61, b: 139, a: 255 }, NamedEntry { name: "darkslategray", r: 47, g: 79, b: 79, a: 255 },
    NamedEntry { name: "darkslategrey", r: 47, g: 79, b: 79, a: 255 }, NamedEntry { name: "darkturquoise", r: 0, g: 206, b: 209, a: 255 },
    NamedEntry { name: "darkviolet", r: 148, g: 0, b: 211, a: 255 }, NamedEntry { name: "deeppink", r: 255, g: 20, b: 147, a: 255 },
    NamedEntry { name: "deepskyblue", r: 0, g: 191, b: 255, a: 255 }, NamedEntry { name: "dimgray", r: 105, g: 105, b: 105, a: 255 },
    NamedEntry { name: "dimgrey", r: 105, g: 105, b: 105, a: 255 }, NamedEntry { name: "dodgerblue", r: 30, g: 144, b: 255, a: 255 },
    NamedEntry { name: "firebrick", r: 178, g: 34, b: 34, a: 255 }, NamedEntry { name: "floralwhite", r: 255, g: 250, b: 240, a: 255 },
    NamedEntry { name: "forestgreen", r: 34, g: 139, b: 34, a: 255 }, NamedEntry { name: "fuchsia", r: 255, g: 0, b: 255, a: 255 },
    NamedEntry { name: "gainsboro", r: 220, g: 220, b: 220, a: 255 }, NamedEntry { name: "ghostwhite", r: 248, g: 248, b: 255, a: 255 },
    NamedEntry { name: "gold", r: 255, g: 215, b: 0, a: 255 }, NamedEntry { name: "goldenrod", r: 218, g: 165, b: 32, a: 255 },
    NamedEntry { name: "gray", r: 190, g: 190, b: 190, a: 255 }, NamedEntry { name: "green", r: 0, g: 255, b: 0, a: 255 },
    NamedEntry { name: "greenyellow", r: 173, g: 255, b: 47, a: 255 }, NamedEntry { name: "grey", r: 190, g: 190, b: 190, a: 255 },
    NamedEntry { name: "honeydew", r: 240, g: 255, b: 240, a: 255 }, NamedEntry { name: "hotpink", r: 255, g: 105, b: 180, a: 255 },
    NamedEntry { name: "indianred", r: 205, g: 92, b: 92, a: 255 }, NamedEntry { name: "indigo", r: 75, g: 0, b: 130, a: 255 },
    NamedEntry { name: "ivory", r: 255, g: 255, b: 240, a: 255 }, NamedEntry { name: "khaki", r: 240, g: 230, b: 140, a: 255 },
    NamedEntry { name: "lavender", r: 230, g: 230, b: 250, a: 255 }, NamedEntry { name: "lavenderblush", r: 255, g: 240, b: 245, a: 255 },
    NamedEntry { name: "lawngreen", r: 124, g: 252, b: 0, a: 255 }, NamedEntry { name: "lemonchiffon", r: 255, g: 250, b: 205, a: 255 },
    NamedEntry { name: "lightblue", r: 173, g: 216, b: 230, a: 255 }, NamedEntry { name: "lightcoral", r: 240, g: 128, b: 128, a: 255 },
    NamedEntry { name: "lightcyan", r: 224, g: 255, b: 255, a: 255 }, NamedEntry { name: "lightgoldenrodyellow", r: 250, g: 250, b: 210, a: 255 },
    NamedEntry { name: "lightgray", r: 211, g: 211, b: 211, a: 255 }, NamedEntry { name: "lightgreen", r: 144, g: 238, b: 144, a: 255 },
    NamedEntry { name: "lightgrey", r: 211, g: 211, b: 211, a: 255 }, NamedEntry { name: "lightpink", r: 255, g: 182, b: 193, a: 255 },
    NamedEntry { name: "lightsalmon", r: 255, g: 160, b: 122, a: 255 }, NamedEntry { name: "lightseagreen", r: 32, g: 178, b: 170, a: 255 },
    NamedEntry { name: "lightskyblue", r: 135, g: 206, b: 250, a: 255 }, NamedEntry { name: "lightslategray", r: 119, g: 136, b: 153, a: 255 },
    NamedEntry { name: "lightslategrey", r: 119, g: 136, b: 153, a: 255 }, NamedEntry { name: "lightsteelblue", r: 176, g: 196, b: 222, a: 255 },
    NamedEntry { name: "lightyellow", r: 255, g: 255, b: 224, a: 255 }, NamedEntry { name: "lime", r: 0, g: 255, b: 0, a: 255 },
    NamedEntry { name: "limegreen", r: 50, g: 205, b: 50, a: 255 }, NamedEntry { name: "linen", r: 250, g: 240, b: 230, a: 255 },
    NamedEntry { name: "magenta", r: 255, g: 0, b: 255, a: 255 }, NamedEntry { name: "maroon", r: 176, g: 48, b: 96, a: 255 },
    NamedEntry { name: "mediumaquamarine", r: 102, g: 205, b: 170, a: 255 }, NamedEntry { name: "mediumblue", r: 0, g: 0, b: 205, a: 255 },
    NamedEntry { name: "mediumorchid", r: 186, g: 85, b: 211, a: 255 }, NamedEntry { name: "mediumpurple", r: 147, g: 112, b: 219, a: 255 },
    NamedEntry { name: "mediumseagreen", r: 60, g: 179, b: 113, a: 255 }, NamedEntry { name: "mediumslateblue", r: 123, g: 104, b: 238, a: 255 },
    NamedEntry { name: "mediumspringgreen", r: 0, g: 250, b: 154, a: 255 }, NamedEntry { name: "mediumturquoise", r: 72, g: 209, b: 204, a: 255 },
    NamedEntry { name: "mediumvioletred", r: 199, g: 21, b: 133, a: 255 }, NamedEntry { name: "midnightblue", r: 25, g: 25, b: 112, a: 255 },
    NamedEntry { name: "mintcream", r: 245, g: 255, b: 250, a: 255 }, NamedEntry { name: "mistyrose", r: 255, g: 228, b: 225, a: 255 },
    NamedEntry { name: "moccasin", r: 255, g: 228, b: 181, a: 255 }, NamedEntry { name: "navajowhite", r: 255, g: 222, b: 173, a: 255 },
    NamedEntry { name: "navy", r: 0, g: 0, b: 128, a: 255 }, NamedEntry { name: "oldlace", r: 253, g: 245, b: 230, a: 255 },
    NamedEntry { name: "olive", r: 128, g: 128, b: 0, a: 255 }, NamedEntry { name: "olivedrab", r: 107, g: 142, b: 35, a: 255 },
    NamedEntry { name: "orange", r: 255, g: 165, b: 0, a: 255 }, NamedEntry { name: "orangered", r: 255, g: 69, b: 0, a: 255 },
    NamedEntry { name: "orchid", r: 218, g: 112, b: 214, a: 255 }, NamedEntry { name: "palegoldenrod", r: 238, g: 232, b: 170, a: 255 },
    NamedEntry { name: "palegreen", r: 152, g: 251, b: 152, a: 255 }, NamedEntry { name: "paleturquoise", r: 175, g: 238, b: 238, a: 255 },
    NamedEntry { name: "palevioletred", r: 219, g: 112, b: 147, a: 255 }, NamedEntry { name: "papayawhip", r: 255, g: 239, b: 213, a: 255 },
    NamedEntry { name: "peachpuff", r: 255, g: 218, b: 185, a: 255 }, NamedEntry { name: "peru", r: 205, g: 133, b: 63, a: 255 },
    NamedEntry { name: "pink", r: 255, g: 192, b: 203, a: 255 }, NamedEntry { name: "plum", r: 221, g: 160, b: 221, a: 255 },
    NamedEntry { name: "powderblue", r: 176, g: 224, b: 230, a: 255 }, NamedEntry { name: "purple", r: 160, g: 32, b: 240, a: 255 },
    NamedEntry { name: "rebeccapurple", r: 102, g: 51, b: 153, a: 255 }, NamedEntry { name: "red", r: 255, g: 0, b: 0, a: 255 },
    NamedEntry { name: "rosybrown", r: 188, g: 143, b: 143, a: 255 }, NamedEntry { name: "royalblue", r: 65, g: 105, b: 225, a: 255 },
    NamedEntry { name: "saddlebrown", r: 139, g: 69, b: 19, a: 255 }, NamedEntry { name: "salmon", r: 250, g: 128, b: 114, a: 255 },
    NamedEntry { name: "sandybrown", r: 244, g: 164, b: 96, a: 255 }, NamedEntry { name: "seagreen", r: 46, g: 139, b: 87, a: 255 },
    NamedEntry { name: "seashell", r: 255, g: 245, b: 238, a: 255 }, NamedEntry { name: "sienna", r: 160, g: 82, b: 45, a: 255 },
    NamedEntry { name: "silver", r: 192, g: 192, b: 192, a: 255 }, NamedEntry { name: "skyblue", r: 135, g: 206, b: 235, a: 255 },
    NamedEntry { name: "slateblue", r: 106, g: 90, b: 205, a: 255 }, NamedEntry { name: "slategray", r: 112, g: 128, b: 144, a: 255 },
    NamedEntry { name: "slategrey", r: 112, g: 128, b: 144, a: 255 }, NamedEntry { name: "snow", r: 255, g: 250, b: 250, a: 255 },
    NamedEntry { name: "springgreen", r: 0, g: 255, b: 127, a: 255 }, NamedEntry { name: "steelblue", r: 70, g: 130, b: 180, a: 255 },
    NamedEntry { name: "tan", r: 210, g: 180, b: 140, a: 255 }, NamedEntry { name: "teal", r: 0, g: 128, b: 128, a: 255 },
    NamedEntry { name: "thistle", r: 216, g: 191, b: 216, a: 255 }, NamedEntry { name: "tomato", r: 255, g: 99, b: 71, a: 255 },
    NamedEntry { name: "turquoise", r: 64, g: 224, b: 208, a: 255 }, NamedEntry { name: "violet", r: 238, g: 130, b: 238, a: 255 },
    NamedEntry { name: "wheat", r: 245, g: 222, b: 179, a: 255 }, NamedEntry { name: "white", r: 255, g: 255, b: 255, a: 255 },
    NamedEntry { name: "whitesmoke", r: 245, g: 245, b: 245, a: 255 }, NamedEntry { name: "yellow", r: 255, g: 255, b: 0, a: 255 },
    NamedEntry { name: "yellowgreen", r: 154, g: 205, b: 50, a: 255 }, NamedEntry { name: "dark green", r: 0, g: 100, b: 0, a: 255 },
];

/// Case-insensitive lookup in the X11/SVG/CSS3 named color table.
pub fn lookupNamedColor(name: []const u8): NamedRgba? {
    for (i of 0..NAMED_TABLE.len) {
        const entry = NAMED_TABLE[i];
        if (std.ascii.eqlIgnoreCase(entry.name, name)) {
            return NamedRgba {
                r: @as(f32, @floatFromInt(entry.r)) / 255.0,
                g: @as(f32, @floatFromInt(entry.g)) / 255.0,
                b: @as(f32, @floatFromInt(entry.b)) / 255.0,
                a: @as(f32, @floatFromInt(entry.a)) / 255.0,
            };
        }
    }
    return null;
}
