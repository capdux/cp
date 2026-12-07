// CSS named color keyword table (exact parity with npm khroma/src/color/keyword.ts)
const std = @import("std");

pub struct KeywordEntry {
    pub name: []const u8,
    pub hex: []const u8,
}

pub const KEYWORDS: [147]KeywordEntry = .{
    KeywordEntry { name: "aliceblue", hex: "#f0f8ff" },
    KeywordEntry { name: "antiquewhite", hex: "#faebd7" },
    KeywordEntry { name: "aqua", hex: "#00ffff" },
    KeywordEntry { name: "aquamarine", hex: "#7fffd4" },
    KeywordEntry { name: "azure", hex: "#f0ffff" },
    KeywordEntry { name: "beige", hex: "#f5f5dc" },
    KeywordEntry { name: "bisque", hex: "#ffe4c4" },
    KeywordEntry { name: "black", hex: "#000000" },
    KeywordEntry { name: "blanchedalmond", hex: "#ffebcd" },
    KeywordEntry { name: "blue", hex: "#0000ff" },
    KeywordEntry { name: "blueviolet", hex: "#8a2be2" },
    KeywordEntry { name: "brown", hex: "#a52a2a" },
    KeywordEntry { name: "burlywood", hex: "#deb887" },
    KeywordEntry { name: "cadetblue", hex: "#5f9ea0" },
    KeywordEntry { name: "chartreuse", hex: "#7fff00" },
    KeywordEntry { name: "chocolate", hex: "#d2691e" },
    KeywordEntry { name: "coral", hex: "#ff7f50" },
    KeywordEntry { name: "cornflowerblue", hex: "#6495ed" },
    KeywordEntry { name: "cornsilk", hex: "#fff8dc" },
    KeywordEntry { name: "crimson", hex: "#dc143c" },
    KeywordEntry { name: "cyanaqua", hex: "#00ffff" },
    KeywordEntry { name: "darkblue", hex: "#00008b" },
    KeywordEntry { name: "darkcyan", hex: "#008b8b" },
    KeywordEntry { name: "darkgoldenrod", hex: "#b8860b" },
    KeywordEntry { name: "darkgray", hex: "#a9a9a9" },
    KeywordEntry { name: "darkgreen", hex: "#006400" },
    KeywordEntry { name: "darkgrey", hex: "#a9a9a9" },
    KeywordEntry { name: "darkkhaki", hex: "#bdb76b" },
    KeywordEntry { name: "darkmagenta", hex: "#8b008b" },
    KeywordEntry { name: "darkolivegreen", hex: "#556b2f" },
    KeywordEntry { name: "darkorange", hex: "#ff8c00" },
    KeywordEntry { name: "darkorchid", hex: "#9932cc" },
    KeywordEntry { name: "darkred", hex: "#8b0000" },
    KeywordEntry { name: "darksalmon", hex: "#e9967a" },
    KeywordEntry { name: "darkseagreen", hex: "#8fbc8f" },
    KeywordEntry { name: "darkslateblue", hex: "#483d8b" },
    KeywordEntry { name: "darkslategray", hex: "#2f4f4f" },
    KeywordEntry { name: "darkslategrey", hex: "#2f4f4f" },
    KeywordEntry { name: "darkturquoise", hex: "#00ced1" },
    KeywordEntry { name: "darkviolet", hex: "#9400d3" },
    KeywordEntry { name: "deeppink", hex: "#ff1493" },
    KeywordEntry { name: "deepskyblue", hex: "#00bfff" },
    KeywordEntry { name: "dimgray", hex: "#696969" },
    KeywordEntry { name: "dimgrey", hex: "#696969" },
    KeywordEntry { name: "dodgerblue", hex: "#1e90ff" },
    KeywordEntry { name: "firebrick", hex: "#b22222" },
    KeywordEntry { name: "floralwhite", hex: "#fffaf0" },
    KeywordEntry { name: "forestgreen", hex: "#228b22" },
    KeywordEntry { name: "fuchsia", hex: "#ff00ff" },
    KeywordEntry { name: "gainsboro", hex: "#dcdcdc" },
    KeywordEntry { name: "ghostwhite", hex: "#f8f8ff" },
    KeywordEntry { name: "gold", hex: "#ffd700" },
    KeywordEntry { name: "goldenrod", hex: "#daa520" },
    KeywordEntry { name: "gray", hex: "#808080" },
    KeywordEntry { name: "green", hex: "#008000" },
    KeywordEntry { name: "greenyellow", hex: "#adff2f" },
    KeywordEntry { name: "grey", hex: "#808080" },
    KeywordEntry { name: "honeydew", hex: "#f0fff0" },
    KeywordEntry { name: "hotpink", hex: "#ff69b4" },
    KeywordEntry { name: "indianred", hex: "#cd5c5c" },
    KeywordEntry { name: "indigo", hex: "#4b0082" },
    KeywordEntry { name: "ivory", hex: "#fffff0" },
    KeywordEntry { name: "khaki", hex: "#f0e68c" },
    KeywordEntry { name: "lavender", hex: "#e6e6fa" },
    KeywordEntry { name: "lavenderblush", hex: "#fff0f5" },
    KeywordEntry { name: "lawngreen", hex: "#7cfc00" },
    KeywordEntry { name: "lemonchiffon", hex: "#fffacd" },
    KeywordEntry { name: "lightblue", hex: "#add8e6" },
    KeywordEntry { name: "lightcoral", hex: "#f08080" },
    KeywordEntry { name: "lightcyan", hex: "#e0ffff" },
    KeywordEntry { name: "lightgoldenrodyellow", hex: "#fafad2" },
    KeywordEntry { name: "lightgray", hex: "#d3d3d3" },
    KeywordEntry { name: "lightgreen", hex: "#90ee90" },
    KeywordEntry { name: "lightgrey", hex: "#d3d3d3" },
    KeywordEntry { name: "lightpink", hex: "#ffb6c1" },
    KeywordEntry { name: "lightsalmon", hex: "#ffa07a" },
    KeywordEntry { name: "lightseagreen", hex: "#20b2aa" },
    KeywordEntry { name: "lightskyblue", hex: "#87cefa" },
    KeywordEntry { name: "lightslategray", hex: "#778899" },
    KeywordEntry { name: "lightslategrey", hex: "#778899" },
    KeywordEntry { name: "lightsteelblue", hex: "#b0c4de" },
    KeywordEntry { name: "lightyellow", hex: "#ffffe0" },
    KeywordEntry { name: "lime", hex: "#00ff00" },
    KeywordEntry { name: "limegreen", hex: "#32cd32" },
    KeywordEntry { name: "linen", hex: "#faf0e6" },
    KeywordEntry { name: "magenta", hex: "#ff00ff" },
    KeywordEntry { name: "maroon", hex: "#800000" },
    KeywordEntry { name: "mediumaquamarine", hex: "#66cdaa" },
    KeywordEntry { name: "mediumblue", hex: "#0000cd" },
    KeywordEntry { name: "mediumorchid", hex: "#ba55d3" },
    KeywordEntry { name: "mediumpurple", hex: "#9370db" },
    KeywordEntry { name: "mediumseagreen", hex: "#3cb371" },
    KeywordEntry { name: "mediumslateblue", hex: "#7b68ee" },
    KeywordEntry { name: "mediumspringgreen", hex: "#00fa9a" },
    KeywordEntry { name: "mediumturquoise", hex: "#48d1cc" },
    KeywordEntry { name: "mediumvioletred", hex: "#c71585" },
    KeywordEntry { name: "midnightblue", hex: "#191970" },
    KeywordEntry { name: "mintcream", hex: "#f5fffa" },
    KeywordEntry { name: "mistyrose", hex: "#ffe4e1" },
    KeywordEntry { name: "moccasin", hex: "#ffe4b5" },
    KeywordEntry { name: "navajowhite", hex: "#ffdead" },
    KeywordEntry { name: "navy", hex: "#000080" },
    KeywordEntry { name: "oldlace", hex: "#fdf5e6" },
    KeywordEntry { name: "olive", hex: "#808000" },
    KeywordEntry { name: "olivedrab", hex: "#6b8e23" },
    KeywordEntry { name: "orange", hex: "#ffa500" },
    KeywordEntry { name: "orangered", hex: "#ff4500" },
    KeywordEntry { name: "orchid", hex: "#da70d6" },
    KeywordEntry { name: "palegoldenrod", hex: "#eee8aa" },
    KeywordEntry { name: "palegreen", hex: "#98fb98" },
    KeywordEntry { name: "paleturquoise", hex: "#afeeee" },
    KeywordEntry { name: "palevioletred", hex: "#db7093" },
    KeywordEntry { name: "papayawhip", hex: "#ffefd5" },
    KeywordEntry { name: "peachpuff", hex: "#ffdab9" },
    KeywordEntry { name: "peru", hex: "#cd853f" },
    KeywordEntry { name: "pink", hex: "#ffc0cb" },
    KeywordEntry { name: "plum", hex: "#dda0dd" },
    KeywordEntry { name: "powderblue", hex: "#b0e0e6" },
    KeywordEntry { name: "purple", hex: "#800080" },
    KeywordEntry { name: "rebeccapurple", hex: "#663399" },
    KeywordEntry { name: "red", hex: "#ff0000" },
    KeywordEntry { name: "rosybrown", hex: "#bc8f8f" },
    KeywordEntry { name: "royalblue", hex: "#4169e1" },
    KeywordEntry { name: "saddlebrown", hex: "#8b4513" },
    KeywordEntry { name: "salmon", hex: "#fa8072" },
    KeywordEntry { name: "sandybrown", hex: "#f4a460" },
    KeywordEntry { name: "seagreen", hex: "#2e8b57" },
    KeywordEntry { name: "seashell", hex: "#fff5ee" },
    KeywordEntry { name: "sienna", hex: "#a0522d" },
    KeywordEntry { name: "silver", hex: "#c0c0c0" },
    KeywordEntry { name: "skyblue", hex: "#87ceeb" },
    KeywordEntry { name: "slateblue", hex: "#6a5acd" },
    KeywordEntry { name: "slategray", hex: "#708090" },
    KeywordEntry { name: "slategrey", hex: "#708090" },
    KeywordEntry { name: "snow", hex: "#fffafa" },
    KeywordEntry { name: "springgreen", hex: "#00ff7f" },
    KeywordEntry { name: "tan", hex: "#d2b48c" },
    KeywordEntry { name: "teal", hex: "#008080" },
    KeywordEntry { name: "thistle", hex: "#d8bfd8" },
    KeywordEntry { name: "transparent", hex: "#00000000" },
    KeywordEntry { name: "turquoise", hex: "#40e0d0" },
    KeywordEntry { name: "violet", hex: "#ee82ee" },
    KeywordEntry { name: "wheat", hex: "#f5deb3" },
    KeywordEntry { name: "white", hex: "#ffffff" },
    KeywordEntry { name: "whitesmoke", hex: "#f5f5f5" },
    KeywordEntry { name: "yellow", hex: "#ffff00" },
    KeywordEntry { name: "yellowgreen", hex: "#9acd32" },
};

pub fn lookupKeywordHex(color_name: []const u8): ([]const u8)? {
    if (color_name.len == 0 || color_name.len > 32) return null;
    let lower: [32]u8 = undefined;
    for (i of 0..color_name.len) {
        lower[i] = std.ascii.toLower(color_name[i]);
    }
    const key = lower[0..color_name.len];
    for (entry of KEYWORDS) {
        if (std.mem.eql(u8, entry.name, key)) return entry.hex;
    }
    return null;
}

pub fn lookupHexKeyword(hex_str: []const u8): ([]const u8)? {
    if (hex_str.len == 0 || hex_str.len > 16) return null;
    let lower: [16]u8 = undefined;
    for (i of 0..hex_str.len) {
        lower[i] = std.ascii.toLower(hex_str[i]);
    }
    const key = lower[0..hex_str.len];
    for (entry of KEYWORDS) {
        if (std.mem.eql(u8, entry.hex, key)) return entry.name;
    }
    return null;
}

pub fn keywordCount(): usize {
    return KEYWORDS.len;
}

pub fn isKeyword(color_name: []const u8): bool {
    return lookupKeywordHex(color_name) != null;
}
