// Streaming SVG PathData BNF parser (npm/svg-pathdata@9.0.0)

const std = @import("std");
import {
    SVGCommand,
    SvgPathError,
    commandArgCount,
    CLOSE_PATH,
    MOVE_TO,
    HORIZ_LINE_TO,
    VERT_LINE_TO,
    LINE_TO,
    CURVE_TO,
    SMOOTH_CURVE_TO,
    QUAD_TO,
    SMOOTH_QUAD_TO,
    ARC,
} from "./types.cp";

fn isWhiteSpace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n';
}

fn isDigit(c: u8): bool {
    return c >= '0' and c <= '9';
}

/// Stateful streaming SVG path parser following the W3C SVG PathData BNF.
pub struct SVGPathDataParser {
    alloc: std.mem.Allocator,
    cur_number: std.ArrayList(u8) = .empty,
    cur_command_type: u16 = 0,
    cur_command_relative: bool = false,
    can_parse_command_or_comma: bool = true,
    cur_number_has_exp: bool = false,
    cur_number_has_exp_digits: bool = false,
    cur_number_has_decimal: bool = false,
    cur_args: [7]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0],
    cur_args_len: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): SVGPathDataParser {
        return SVGPathDataParser{ alloc: alloc };
    }

    pub fn deinit(*_) {
        _.cur_number.deinit(_.alloc);
    }

    fn finishCommand(*_, commands: *std.ArrayList(SVGCommand), cmd: SVGCommand): !void {
        try commands.append(_.alloc, cmd);
        _.cur_args_len = 0;
        _.can_parse_command_or_comma = true;
    }

    /// Flush any pending number and validate that no command is left unterminated.
    pub fn finish(*_, commands: *std.ArrayList(SVGCommand)): !void {
        try _.parse(" ", commands);
        if (_.cur_args_len != 0 or !_.can_parse_command_or_comma) {
            return SvgPathError.UnterminatedCommand;
        }
    }

    /// Parse a chunk of SVG path data, appending parsed commands into `commands`.
    pub fn parse(*_, str: []const u8, commands: *std.ArrayList(SVGCommand)): !void {
        for (i of 0..str.len) {
            const c = str[i];
            const num = _.cur_number.items;
            const is_arc_flag =
                _.cur_command_type == ARC and
                (_.cur_args_len == 3 or _.cur_args_len == 4) and
                num.len == 1 and
                (num[0] == '0' or num[0] == '1');
            const is_ending_digit =
                isDigit(c) and ((num.len == 1 and num[0] == '0' and c == '0') or is_arc_flag);

            if (isDigit(c) and !is_ending_digit) {
                try _.cur_number.append(_.alloc, c);
                _.cur_number_has_exp_digits = _.cur_number_has_exp;
                continue;
            }
            if (c == 'e' or c == 'E') {
                try _.cur_number.append(_.alloc, c);
                _.cur_number_has_exp = true;
                continue;
            }
            if ((c == '-' or c == '+') and _.cur_number_has_exp and !_.cur_number_has_exp_digits) {
                try _.cur_number.append(_.alloc, c);
                continue;
            }
            if (c == '.' and !_.cur_number_has_exp and !_.cur_number_has_decimal and !is_arc_flag) {
                try _.cur_number.append(_.alloc, c);
                _.cur_number_has_decimal = true;
                continue;
            }

            if (_.cur_number.items.len > 0 and _.cur_command_type != 0) {
                const num_slice = _.cur_number.items;
                const val = std.fmt.parseFloat(f64, num_slice) catch return SvgPathError.InvalidNumber;
                if (std.math.isNan(val)) {
                    return SvgPathError.InvalidNumber;
                }
                if (_.cur_command_type == ARC) {
                    if (_.cur_args_len == 0 or _.cur_args_len == 1) {
                        if (val < 0.0) return SvgPathError.ExpectedPositiveRadius;
                    } else if (_.cur_args_len == 3 or _.cur_args_len == 4) {
                        if (!(num_slice.len == 1 and (num_slice[0] == '0' or num_slice[0] == '1'))) {
                            return SvgPathError.ExpectedArcFlag;
                        }
                    }
                }
                _.cur_args[_.cur_args_len] = val;
                _.cur_args_len += 1;

                if (_.cur_args_len == commandArgCount(_.cur_command_type)) {
                    if (_.cur_command_type == HORIZ_LINE_TO) {
                        try _.finishCommand(commands, SVGCommand.horizLineTo(_.cur_command_relative, val));
                    } else if (_.cur_command_type == VERT_LINE_TO) {
                        try _.finishCommand(commands, SVGCommand.vertLineTo(_.cur_command_relative, val));
                    } else if (_.cur_command_type == MOVE_TO or _.cur_command_type == LINE_TO or _.cur_command_type == SMOOTH_QUAD_TO) {
                        const ct = _.cur_command_type;
                        try _.finishCommand(commands, SVGCommand{
                            cmd_type: ct,
                            relative: _.cur_command_relative,
                            x: _.cur_args[0],
                            y: _.cur_args[1],
                        });
                        if (ct == MOVE_TO) {
                            _.cur_command_type = LINE_TO;
                        }
                    } else if (_.cur_command_type == CURVE_TO) {
                        try _.finishCommand(commands, SVGCommand.curveTo(
                            _.cur_command_relative,
                            _.cur_args[0],
                            _.cur_args[1],
                            _.cur_args[2],
                            _.cur_args[3],
                            _.cur_args[4],
                            _.cur_args[5],
                        ));
                    } else if (_.cur_command_type == SMOOTH_CURVE_TO) {
                        try _.finishCommand(commands, SVGCommand.smoothCurveTo(
                            _.cur_command_relative,
                            _.cur_args[0],
                            _.cur_args[1],
                            _.cur_args[2],
                            _.cur_args[3],
                        ));
                    } else if (_.cur_command_type == QUAD_TO) {
                        try _.finishCommand(commands, SVGCommand.quadTo(
                            _.cur_command_relative,
                            _.cur_args[0],
                            _.cur_args[1],
                            _.cur_args[2],
                            _.cur_args[3],
                        ));
                    } else if (_.cur_command_type == ARC) {
                        const la: u8 = if (_.cur_args[3] != 0.0) 1 else 0;
                        const sw: u8 = if (_.cur_args[4] != 0.0) 1 else 0;
                        try _.finishCommand(commands, SVGCommand.arc(
                            _.cur_command_relative,
                            _.cur_args[0],
                            _.cur_args[1],
                            _.cur_args[2],
                            la,
                            sw,
                            _.cur_args[5],
                            _.cur_args[6],
                        ));
                    }
                }
                _.cur_number.clearRetainingCapacity();
                _.cur_number_has_exp_digits = false;
                _.cur_number_has_exp = false;
                _.cur_number_has_decimal = false;
                _.can_parse_command_or_comma = true;
            }

            if (isWhiteSpace(c)) continue;
            if (c == ',' and _.can_parse_command_or_comma) {
                _.can_parse_command_or_comma = false;
                continue;
            }
            if (c == '+' or c == '-' or c == '.') {
                _.cur_number.clearRetainingCapacity();
                try _.cur_number.append(_.alloc, c);
                _.cur_number_has_decimal = c == '.';
                continue;
            }
            if (is_ending_digit) {
                _.cur_number.clearRetainingCapacity();
                try _.cur_number.append(_.alloc, c);
                _.cur_number_has_decimal = false;
                continue;
            }

            if (_.cur_args_len != 0) return SvgPathError.UnterminatedCommand;
            if (!_.can_parse_command_or_comma) return SvgPathError.UnexpectedCharacter;

            _.can_parse_command_or_comma = false;
            if (c == 'z' or c == 'Z') {
                try commands.append(_.alloc, SVGCommand.closePath());
                _.can_parse_command_or_comma = true;
                _.cur_command_type = 0;
                continue;
            } else if (c == 'h' or c == 'H') {
                _.cur_command_type = HORIZ_LINE_TO;
                _.cur_command_relative = c == 'h';
            } else if (c == 'v' or c == 'V') {
                _.cur_command_type = VERT_LINE_TO;
                _.cur_command_relative = c == 'v';
            } else if (c == 'm' or c == 'M') {
                _.cur_command_type = MOVE_TO;
                _.cur_command_relative = c == 'm';
            } else if (c == 'l' or c == 'L') {
                _.cur_command_type = LINE_TO;
                _.cur_command_relative = c == 'l';
            } else if (c == 'c' or c == 'C') {
                _.cur_command_type = CURVE_TO;
                _.cur_command_relative = c == 'c';
            } else if (c == 's' or c == 'S') {
                _.cur_command_type = SMOOTH_CURVE_TO;
                _.cur_command_relative = c == 's';
            } else if (c == 'q' or c == 'Q') {
                _.cur_command_type = QUAD_TO;
                _.cur_command_relative = c == 'q';
            } else if (c == 't' or c == 'T') {
                _.cur_command_type = SMOOTH_QUAD_TO;
                _.cur_command_relative = c == 't';
            } else if (c == 'a' or c == 'A') {
                _.cur_command_type = ARC;
                _.cur_command_relative = c == 'a';
            } else {
                return SvgPathError.UnexpectedCharacter;
            }
        }
    }
}
