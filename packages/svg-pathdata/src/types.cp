// Core types, command bitmasks, and error set for svg-pathdata (npm/svg-pathdata@9.0.0)

pub const CLOSE_PATH: u16 = 1;
pub const MOVE_TO: u16 = 2;
pub const HORIZ_LINE_TO: u16 = 4;
pub const VERT_LINE_TO: u16 = 8;
pub const LINE_TO: u16 = 16;
pub const CURVE_TO: u16 = 32;
pub const SMOOTH_CURVE_TO: u16 = 64;
pub const QUAD_TO: u16 = 128;
pub const SMOOTH_QUAD_TO: u16 = 256;
pub const ARC: u16 = 512;

pub const LINE_COMMANDS: u16 = LINE_TO | HORIZ_LINE_TO | VERT_LINE_TO;
pub const DRAWING_COMMANDS: u16 =
    HORIZ_LINE_TO | VERT_LINE_TO | LINE_TO | CURVE_TO | SMOOTH_CURVE_TO | QUAD_TO | SMOOTH_QUAD_TO | ARC;

pub error SvgPathError {
    UnterminatedCommand,
    InvalidNumber,
    ExpectedPositiveRadius,
    ExpectedArcFlag,
    UnexpectedCharacter,
    UnknownCommandType,
    PathMustStartWithMoveTo,
    RelativeCommandNotSupported,
    UnsupportedReverseCommand,
}

pub fn commandArgCount(cmd_type: u16): usize {
    return switch (cmd_type) {
        CLOSE_PATH => 0,
        HORIZ_LINE_TO, VERT_LINE_TO => 1,
        MOVE_TO, LINE_TO, SMOOTH_QUAD_TO => 2,
        QUAD_TO, SMOOTH_CURVE_TO => 4,
        CURVE_TO => 6,
        ARC => 7,
        else => 0,
    };
}

pub struct Point {
    x: f64,
    y: f64,
}

pub struct Bounds {
    minX: f64,
    maxX: f64,
    minY: f64,
    maxY: f64,
}

/// Unified SVG path command mirroring all `CommandM..CommandA` variants.
pub struct SVGCommand {
    cmd_type: u16,
    relative: bool = false,
    x: f64 = 0.0,
    y: f64 = 0.0,
    x1: f64 = 0.0,
    y1: f64 = 0.0,
    x2: f64 = 0.0,
    y2: f64 = 0.0,
    rX: f64 = 0.0,
    rY: f64 = 0.0,
    xRot: f64 = 0.0,
    lArcFlag: u8 = 0,
    sweepFlag: u8 = 0,
    cX: f64? = null,
    cY: f64? = null,
    phi1: f64? = null,
    phi2: f64? = null,

    pub static fn closePath(): SVGCommand {
        return SVGCommand{ cmd_type: CLOSE_PATH };
    }

    pub static fn moveTo(relative: bool, x: f64, y: f64): SVGCommand {
        return SVGCommand{ cmd_type: MOVE_TO, relative: relative, x: x, y: y };
    }

    pub static fn lineTo(relative: bool, x: f64, y: f64): SVGCommand {
        return SVGCommand{ cmd_type: LINE_TO, relative: relative, x: x, y: y };
    }

    pub static fn horizLineTo(relative: bool, x: f64): SVGCommand {
        return SVGCommand{ cmd_type: HORIZ_LINE_TO, relative: relative, x: x };
    }

    pub static fn vertLineTo(relative: bool, y: f64): SVGCommand {
        return SVGCommand{ cmd_type: VERT_LINE_TO, relative: relative, y: y };
    }

    pub static fn curveTo(relative: bool, x1: f64, y1: f64, x2: f64, y2: f64, x: f64, y: f64): SVGCommand {
        return SVGCommand{ cmd_type: CURVE_TO, relative: relative, x1: x1, y1: y1, x2: x2, y2: y2, x: x, y: y };
    }

    pub static fn smoothCurveTo(relative: bool, x2: f64, y2: f64, x: f64, y: f64): SVGCommand {
        return SVGCommand{ cmd_type: SMOOTH_CURVE_TO, relative: relative, x2: x2, y2: y2, x: x, y: y };
    }

    pub static fn quadTo(relative: bool, x1: f64, y1: f64, x: f64, y: f64): SVGCommand {
        return SVGCommand{ cmd_type: QUAD_TO, relative: relative, x1: x1, y1: y1, x: x, y: y };
    }

    pub static fn smoothQuadTo(relative: bool, x: f64, y: f64): SVGCommand {
        return SVGCommand{ cmd_type: SMOOTH_QUAD_TO, relative: relative, x: x, y: y };
    }

    pub static fn arc(
        relative: bool,
        rX: f64,
        rY: f64,
        xRot: f64,
        lArcFlag: u8,
        sweepFlag: u8,
        x: f64,
        y: f64,
    ): SVGCommand {
        return SVGCommand{
            cmd_type: ARC,
            relative: relative,
            rX: rX,
            rY: rY,
            xRot: xRot,
            lArcFlag: lArcFlag,
            sweepFlag: sweepFlag,
            x: x,
            y: y,
        };
    }

    pub fn hasX(): bool {
        return (_.cmd_type & (MOVE_TO | LINE_TO | HORIZ_LINE_TO | CURVE_TO | SMOOTH_CURVE_TO | QUAD_TO | SMOOTH_QUAD_TO | ARC)) != 0;
    }

    pub fn hasY(): bool {
        return (_.cmd_type & (MOVE_TO | LINE_TO | VERT_LINE_TO | CURVE_TO | SMOOTH_CURVE_TO | QUAD_TO | SMOOTH_QUAD_TO | ARC)) != 0;
    }

    pub fn hasX1(): bool {
        return (_.cmd_type & (CURVE_TO | QUAD_TO)) != 0;
    }

    pub fn hasY1(): bool {
        return (_.cmd_type & (CURVE_TO | QUAD_TO)) != 0;
    }

    pub fn hasX2(): bool {
        return (_.cmd_type & (CURVE_TO | SMOOTH_CURVE_TO)) != 0;
    }

    pub fn hasY2(): bool {
        return (_.cmd_type & (CURVE_TO | SMOOTH_CURVE_TO)) != 0;
    }

    pub fn hasArc(): bool {
        return _.cmd_type == ARC;
    }
}
