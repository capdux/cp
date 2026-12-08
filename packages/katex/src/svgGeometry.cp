// KaTeX SVG Geometry Builders (sqrt paths, tall delimiters, inner paths)
// Ported from src/svgGeometry.ts
const std = @import("std");
import { lookupSvgPath } from "./svgGeometryData.cp";

pub const H_LINE_PAD: f64 = 80.0;

pub fn getStaticSvgPath(name: []const u8): ([]const u8)? {
    return lookupSvgPath(name);
}

/// Generate the SVG path string for a square root radical of the given size variant.
pub fn sqrtPath(
    allocator: std.mem.Allocator,
    sizeName: []const u8,
    extraVinculum: f64,
    viewBoxHeight: f64,
): ![]u8 {
    if (std.mem.eql(u8, sizeName, "sqrtMain")) {
        return try std.fmt.allocPrint(
            allocator,
            "M95,{d:.1}c-2.7,0,-7.17,-2.7,-13.5,-8c-5.8,-5.3,-9.5,-10,-9.5,-14c0,-2,0.3,-3.3,1,-4c1.3,-2.7,23.83,-20.7,67.5,-54c44.2,-33.3,65.8,-50.3,66.5,-51c1.3,-1.3,3,-2,5,-2c4.7,0,8.7,3.3,12,10s173,378,173,378c0.7,0,35.3,-71,104,-213c68.7,-142,137.5,-285,206.5,-429c69,-144,104.5,-217.7,106.5,-221l{d:.2} -{d:.1}c5.3,-9.3,12,-14,20,-14H400000v{d:.1}H845.2724s-225.272,467,-225.272,467s-235,486,-235,486c-2.7,4.7,-9,7,-19,7c-6,0,-10,-1,-12,-3s-194,-422,-194,-422s-65,47,-65,47zM{d:.1} {d:.1}h400000v{d:.1}h-400000z",
            .{
                622.0 + extraVinculum + H_LINE_PAD,
                extraVinculum / 2.075,
                extraVinculum,
                40.0 + extraVinculum,
                834.0 + extraVinculum,
                H_LINE_PAD,
                40.0 + extraVinculum,
            },
        );
    } else if (std.mem.eql(u8, sizeName, "sqrtSize1")) {
        return try std.fmt.allocPrint(
            allocator,
            "M263,{d:.1}c0.7,0,18,39.7,52,119c34,79.3,68.167,158.7,102.5,238c34.3,79.3,51.8,119.3,52.5,120c340,-704.7,510.7,-1060.3,512,-1067l{d:.2} -{d:.1}c4.7,-7.3,11,-11,19,-11H40000v{d:.1}H1012.3s-271.3,567,-271.3,567c-38.7,80.7,-84,175,-136,283c-52,108,-89.167,185.3,-111.5,232c-22.3,46.7,-33.8,70.3,-34.5,71c-4.7,4.7,-12.3,7,-23,7s-12,-1,-12,-1s-109,-253,-109,-253c-72.7,-168,-109.3,-252,-110,-252c-10.7,8,-22,16.7,-34,26c-22,17.3,-33.3,26,-34,26s-26,-26,-26,-26s76,-59,76,-59s76,-60,76,-60zM{d:.1} {d:.1}h400000v{d:.1}h-400000z",
            .{
                601.0 + extraVinculum + H_LINE_PAD,
                extraVinculum / 2.084,
                extraVinculum,
                40.0 + extraVinculum,
                1001.0 + extraVinculum,
                H_LINE_PAD,
                40.0 + extraVinculum,
            },
        );
    } else if (std.mem.eql(u8, sizeName, "sqrtSize2")) {
        return try std.fmt.allocPrint(
            allocator,
            "M983 {d:.1}l{d:.2} -{d:.1}c4,-6.7,10,-10,18,-10H400000v{d:.1}H1013.1s-83.4,268,-264.1,840c-180.7,572,-277,876.3,-289,913c-4.7,4.7,-12.7,7,-24,7s-12,0,-12,0c-1.3,-3.3,-3.7,-11.7,-7,-25c-35.3,-125.3,-106.7,-373.3,-214,-744c-10,12,-21,25,-33,39s-32,39,-32,39c-6,-5.3,-15,-14,-27,-26s25,-30,25,-30c26.7,-32.7,52,-63,76,-91s52,-60,52,-60s208,722,208,722c56,-175.3,126.3,-397.3,211,-666c84.7,-268.7,153.8,-488.2,207.5,-658.5c53.7,-170.3,84.5,-266.8,92.5,-289.5zM{d:.1} {d:.1}h400000v{d:.1}h-400000z",
            .{
                10.0 + extraVinculum + H_LINE_PAD,
                extraVinculum / 3.13,
                extraVinculum,
                40.0 + extraVinculum,
                1001.0 + extraVinculum,
                H_LINE_PAD,
                40.0 + extraVinculum,
            },
        );
    } else if (std.mem.eql(u8, sizeName, "sqrtSize3")) {
        return try std.fmt.allocPrint(
            allocator,
            "M424,{d:.1}c-1.3,-0.7,-38.5,-172,-111.5,-514c-73,-342,-109.8,-513.3,-110.5,-514c0,-2,-10.7,14.3,-32,49c-4.7,7.3,-9.8,15.7,-15.5,25c-5.7,9.3,-9.8,16,-12.5,20s-5,7,-5,7c-4,-3.3,-8.3,-7.7,-13,-13s-13,-13,-13,-13s76,-122,76,-122s77,-121,77,-121s209,968,209,968c0,-2,84.7,-361.7,254,-1079c169.3,-717.3,254.7,-1077.7,256,-1081l{d:.2} -{d:.1}c4,-6.7,10,-10,18,-10H400000v{d:.1}H1014.6s-87.3,378.7,-272.6,1166c-185.3,787.3,-279.3,1182.3,-282,1185c-2,6,-10,9,-24,9c-8,0,-12,-0.7,-12,-2zM{d:.1} {d:.1}h400000v{d:.1}h-400000z",
            .{
                2398.0 + extraVinculum + H_LINE_PAD,
                extraVinculum / 4.223,
                extraVinculum,
                40.0 + extraVinculum,
                1001.0 + extraVinculum,
                H_LINE_PAD,
                40.0 + extraVinculum,
            },
        );
    } else if (std.mem.eql(u8, sizeName, "sqrtSize4")) {
        return try std.fmt.allocPrint(
            allocator,
            "M473,{d:.1}c339.3,-1799.3,509.3,-2700,510,-2702l{d:.2} -{d:.1}c3.3,-7.3,9.3,-11,18,-11H400000v{d:.1}H1017.7s-90.5,478,-276.2,1466c-185.7,988,-279.5,1483,-281.5,1485c-2,6,-10,9,-24,9c-8,0,-12,-0.7,-12,-2c0,-1.3,-5.3,-32,-16,-92c-50.7,-293.3,-119.7,-693.3,-207,-1200c0,-1.3,-5.3,8.7,-16,30c-10.7,21.3,-21.3,42.7,-32,64s-16,33,-16,33s-26,-26,-26,-26s76,-153,76,-153s77,-151,77,-151c0.7,0.7,35.7,202,105,604c67.3,400.7,102,602.7,104,606zM{d:.1} {d:.1}h400000v{d:.1}h-400000z",
            .{
                2716.0 + extraVinculum + H_LINE_PAD,
                extraVinculum / 5.298,
                extraVinculum,
                40.0 + extraVinculum,
                1001.0 + extraVinculum,
                H_LINE_PAD,
                40.0 + extraVinculum,
            },
        );
    } else {
        // sqrtTall
        const tallLen = viewBoxHeight - 54.0 - H_LINE_PAD - extraVinculum;
        return try std.fmt.allocPrint(
            allocator,
            "M702 {d:.1}H400000v{d:.1}H742v{d:.1}l-4 4-4 4c-.667.7 -2 1.5-4 2.5s-4.167 1.833-6.5 2.5-5.5 1-9.5 1h-12l-28-84c-16.667-52-96.667 -294.333-240-727l-212 -643 -85 170c-4-3.333-8.333-7.667-13 -13l-13-13l77-155 77-156c66 199.333 139 419.667 219 661 l218 661zM702 {d:.1}H400000v{d:.1}H742z",
            .{
                extraVinculum + H_LINE_PAD,
                40.0 + extraVinculum,
                tallLen,
                H_LINE_PAD,
                40.0 + extraVinculum,
            },
        );
    }
}

/// Generate SVG path for a tall stretchy vertical delimiter (lbrack, rbrack, vert, doublevert, lfloor, rfloor, lceil, rceil, lparen, rparen).
pub fn tallDelimPath(allocator: std.mem.Allocator, label: []const u8, midHeight: f64): ![]u8 {
    if (std.mem.eql(u8, label, "lbrack")) {
        return try std.fmt.allocPrint(
            allocator,
            "M403 1759 V84 H666 V0 H319 V1759 v{d:.1} v1759 v84 h347 v-84 H403z M403 1759 V0 H319 V1759 v{d:.1} v1759 v84 h84z",
            .{ midHeight, midHeight },
        );
    } else if (std.mem.eql(u8, label, "rbrack")) {
        return try std.fmt.allocPrint(
            allocator,
            "M347 1759 V0 H0 V84 H263 V1759 v{d:.1} v1759 H0 v84 H347z M347 1759 V0 H263 V1759 v{d:.1} v1759 h84z",
            .{ midHeight, midHeight },
        );
    } else if (std.mem.eql(u8, label, "vert")) {
        return try std.fmt.allocPrint(
            allocator,
            "M145 15 v585 v{d:.1} v585 c2.667,10,9.667,15,21,15 c10,0,16.667,-5,20,-15 v-585 v{d:.1} v-585 c-2.667,-10,-9.667,-15,-21,-15 c-10,0,-16.667,5,-20,15z M188 15 H145 v585 v{d:.1} v585 h43z",
            .{ midHeight, -midHeight, midHeight },
        );
    } else if (std.mem.eql(u8, label, "doublevert")) {
        return try std.fmt.allocPrint(
            allocator,
            "M145 15 v585 v{d:.1} v585 c2.667,10,9.667,15,21,15 c10,0,16.667,-5,20,-15 v-585 v{d:.1} v-585 c-2.667,-10,-9.667,-15,-21,-15 c-10,0,-16.667,5,-20,15z M188 15 H145 v585 v{d:.1} v585 h43z M367 15 v585 v{d:.1} v585 c2.667,10,9.667,15,21,15 c10,0,16.667,-5,20,-15 v-585 v{d:.1} v-585 c-2.667,-10,-9.667,-15,-21,-15 c-10,0,-16.667,5,-20,15z M410 15 H367 v585 v{d:.1} v585 h43z",
            .{ midHeight, -midHeight, midHeight, midHeight, -midHeight, midHeight },
        );
    } else if (std.mem.eql(u8, label, "lparen")) {
        return try std.fmt.allocPrint(
            allocator,
            "M863,9c0,-2,-2,-5,-6,-9h-17c-12.7,0,-19.3,0.3,-20,1c-5.3,5.3,-10.3,11,-15,17c-242.7,294.7,-395.3,682,-458,1162c-21.3,163.3,-33.3,349,-36,557l0,{d:.1}c0.2,6,0,26,0,60c2,159.3,10,310.7,24,454c53.3,528,210,949.7,470,1265c4.7,6,9.7,11.7,15,17c0.7,0.7,7,1,19,1h18c4,-4,6,-7,6,-9c0,-2.7,-3.3,-8.7,-10,-18c-135.3,-192.7,-235.5,-414.3,-300.5,-665c-65,-250.7,-102.5,-544.7,-112.5,-882c-2,-104,-3,-167,-3,-189l0,-{d:.1}c0,-162.7,5.7,-314,17,-454c20.7,-272,63.7,-513,129,-723c65.3,-210,155.3,-396.3,270,-559c6.7,-9.3,10,-15.3,10,-18z",
            .{ midHeight + 84.0, midHeight + 92.0 },
        );
    } else if (std.mem.eql(u8, label, "rparen")) {
        return try std.fmt.allocPrint(
            allocator,
            "M76,0c-16.7,0,-25,3,-25,9c0,2,2,6.3,6,13c21.3,28.7,42.3,60.3,63,95c96.7,156.7,172.8,332.5,228.5,527.5c55.7,195,92.8,416.5,111.5,664.5c11.3,139.3,17,290.7,17,454c0,28,1.7,43,3.3,45l0,{d:.1}c-3,4,-3.3,16.7,-3.3,38c0,162,-5.7,313.7,-17,455c-18.7,248,-55.8,469.3,-111.5,664c-55.7,194.7,-131.8,370.3,-228.5,527c-20.7,34.7,-41.7,66.3,-63,95c-2,3.3,-4,7,-6,11c0,7.3,5.7,11,17,11h11c9.3,0,14.3,-0.3,15,-1c5.3,-5.3,10.3,-11,15,-17c242.7,-294.7,395.3,-681.7,458,-1161c21.3,-164.7,33.3,-350.7,36,-558l0,-{d:.1}c-2,-159.3,-10,-310.7,-24,-454c-53.3,-528,-210,-949.7,-470,-1265c-4.7,-6,-9.7,-11.7,-15,-17c-0.7,-0.7,-6.7,-1,-18,-1z",
            .{ midHeight + 9.0, midHeight + 144.0 },
        );
    } else if (std.mem.eql(u8, label, "lfloor")) {
        return try std.fmt.allocPrint(
            allocator,
            "M319 602 V0 H403 V602 v{d:.1} v1715 h263 v84 H319z",
            .{ midHeight },
        );
    } else if (std.mem.eql(u8, label, "rfloor")) {
        return try std.fmt.allocPrint(
            allocator,
            "M319 602 V0 H403 V602 v{d:.1} v1799 H0 v-84 H319z",
            .{ midHeight },
        );
    } else if (std.mem.eql(u8, label, "lceil")) {
        return try std.fmt.allocPrint(
            allocator,
            "M403 1759 V84 H666 V0 H319 V1759 v{d:.1} v602 h84z",
            .{ midHeight },
        );
    } else if (std.mem.eql(u8, label, "rceil")) {
        return try std.fmt.allocPrint(
            allocator,
            "M347 1759 V0 H0 V84 H263 V1759 v{d:.1} v602 h84z",
            .{ midHeight },
        );
    }
    return error.UnknownStretchyDelimiter;
}
