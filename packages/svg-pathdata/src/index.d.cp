// Type definitions for CP

export error SvgPathError { UnterminatedCommand, InvalidNumber, ExpectedPositiveRadius, ExpectedArcFlag, UnexpectedCharacter, UnknownCommandType, PathMustStartWithMoveTo, RelativeCommandNotSupported, UnsupportedReverseCommand }

export fn commandArgCount(cmd_type: u16): usize;
export class Point {
    x: f64,
    y: f64,
}

export class Bounds {
    minX: f64,
    maxX: f64,
    minY: f64,
    maxY: f64,
}

export class SVGCommand {
    cmd_type: u16,
    relative: bool,
    x: f64,
    y: f64,
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    rX: f64,
    rY: f64,
    xRot: f64,
    lArcFlag: u8,
    sweepFlag: u8,
    cX: f64?,
    cY: f64?,
    phi1: f64?,
    phi2: f64?,
    fn closePath(): SVGCommand;
    fn moveTo(relative: bool, x: f64, y: f64): SVGCommand;
    fn lineTo(relative: bool, x: f64, y: f64): SVGCommand;
    fn horizLineTo(relative: bool, x: f64): SVGCommand;
    fn vertLineTo(relative: bool, y: f64): SVGCommand;
    fn curveTo(relative: bool, x1: f64, y1: f64, x2: f64, y2: f64, x: f64, y: f64): SVGCommand;
    fn smoothCurveTo(relative: bool, x2: f64, y2: f64, x: f64, y: f64): SVGCommand;
    fn quadTo(relative: bool, x1: f64, y1: f64, x: f64, y: f64): SVGCommand;
    fn smoothQuadTo(relative: bool, x: f64, y: f64): SVGCommand;
    fn arc(relative: bool, rX: f64, rY: f64, xRot: f64, lArcFlag: u8, sweepFlag: u8, x: f64, y: f64): SVGCommand;
    fn hasX(): bool;
    fn hasY(): bool;
    fn hasX1(): bool;
    fn hasY1(): bool;
    fn hasX2(): bool;
    fn hasY2(): bool;
    fn hasArc(): bool;
}

export class Roots2 {
    len: usize,
    items: [2]f64,
    fn slice(): &[]f64;
}

export class Points2 {
    len: usize,
    items: [2]Point,
    fn slice(): &[]Point;
}

export fn rotate(p: Point, rad: f64): Point;
export fn annotateArcCommand(c: &mut SVGCommand, x1: f64, y1: f64);
export fn intersectionUnitCircleLine(a: f64, b: f64, c: f64): Points2;
export fn lerp(a: f64, b: f64, t: f64): f64;
export fn arcAt(c: f64, x1: f64, x2: f64, phi_deg: f64): f64;
export fn bezierRoot(x0: f64, x1: f64, x2: f64, x3: f64): Roots2;
export fn bezierAt(x0: f64, x1: f64, x2: f64, x3: f64, t: f64): f64;
export fn a2c(alloc: std.mem.Allocator, arc_in: SVGCommand, x0: f64, y0: f64): ![]SVGCommand;
export fn arePointsCollinear(p1: Point, p2: Point, p3: Point): bool;
export fn encodeSVGPath(alloc: std.mem.Allocator, commands: &[]SVGCommand): ![]u8;
export class SVGPathDataParser {
    alloc: std.mem.Allocator,
    cur_number: std.ArrayList(u8),
    cur_command_type: u16,
    cur_command_relative: bool,
    can_parse_command_or_comma: bool,
    cur_number_has_exp: bool,
    cur_number_has_exp_digits: bool,
    cur_number_has_decimal: bool,
    cur_args: [7]f64,
    cur_args_len: usize,
    fn init(alloc: std.mem.Allocator): SVGPathDataParser;
    fn deinit(_: auto);
    fn finishCommand(_: auto, commands: &mut std.ArrayList(SVGCommand), cmd: SVGCommand): !void;
    fn finish(_: auto, commands: &mut std.ArrayList(SVGCommand)): !void;
    fn parse(_: auto, str: &[]u8, commands: &mut std.ArrayList(SVGCommand)): !void;
}

export class PathTracker {
    prev_x: f64,
    prev_y: f64,
    path_start_x: f64,
    path_start_y: f64,
    fn ensureStart(cmd: SVGCommand): !void;
    fn advance(_: auto, cmd: SVGCommand);
}

export fn roundCommands(commands: []SVGCommand, round_val: f64);
export fn toAbsCommands(commands: []SVGCommand): !void;
export fn toRelCommands(commands: []SVGCommand): !void;
export fn normalizeHVZCommands(commands: []SVGCommand, normalize_z: bool, normalize_h: bool, normalize_v: bool, normalize_c: bool): !void;
export fn normalizeSTCommands(commands: []SVGCommand): !void;
export fn qtToCCommands(commands: []SVGCommand): !void;
export fn sanitizeCommands(alloc: std.mem.Allocator, commands: &[]SVGCommand, eps: f64): ![]SVGCommand;
export fn matrixCommands(commands: []SVGCommand, a: f64, b: f64, c: f64, d: f64, e: f64, f: f64): !void;
export fn rotateCommands(commands: []SVGCommand, angle_rad: f64, x: f64, y: f64): !void;
export fn translateCommands(commands: []SVGCommand, dx: f64, dy: f64): !void;
export fn scaleCommands(commands: []SVGCommand, sx: f64, sy: f64): !void;
export fn skewXCommands(commands: []SVGCommand, angle_rad: f64): !void;
export fn skewYCommands(commands: []SVGCommand, angle_rad: f64): !void;
export fn xAxisSymmetryCommands(commands: []SVGCommand, x_offset: f64): !void;
export fn yAxisSymmetryCommands(commands: []SVGCommand, y_offset: f64): !void;
export fn aToCCommands(alloc: std.mem.Allocator, commands: &[]SVGCommand): ![]SVGCommand;
export fn annotateArcsCommands(commands: []SVGCommand): !void;
export fn calculateBounds(alloc: std.mem.Allocator, commands: &[]SVGCommand): !Bounds;
export fn removeCollinearCommands(alloc: std.mem.Allocator, commands: &[]SVGCommand): ![]SVGCommand;
export fn reversePathCommands(alloc: std.mem.Allocator, commands: &[]SVGCommand, preserve_subpath_order: bool): ![]SVGCommand;
export fn parseSVGPath(alloc: std.mem.Allocator, path: &[]u8): ![]SVGCommand;
export class SVGPathData {
    alloc: std.mem.Allocator,
    commands: std.ArrayList(SVGCommand),
    fn parse(alloc: std.mem.Allocator, path: &[]u8): !SVGPathData;
    fn fromCommands(alloc: std.mem.Allocator, cmds: &[]SVGCommand): !SVGPathData;
    fn deinit(_: auto);
    fn slice(): &[]SVGCommand;
    fn encode(): ![]u8;
    fn getBounds(): !Bounds;
    fn round(_: auto, round_val: f64): &mut SVGPathData;
    fn toAbs(_: auto): !&mut SVGPathData;
    fn toRel(_: auto): !&mut SVGPathData;
    fn normalizeHVZ(_: auto, norm_z: bool, norm_h: bool, norm_v: bool, norm_c: bool): !&mut SVGPathData;
    fn normalizeST(_: auto): !&mut SVGPathData;
    fn qtToC(_: auto): !&mut SVGPathData;
    fn aToC(_: auto): !&mut SVGPathData;
    fn sanitize(_: auto, eps: f64): !&mut SVGPathData;
    fn translate(_: auto, dx: f64, dy: f64): !&mut SVGPathData;
    fn scale(_: auto, sx: f64, sy: f64): !&mut SVGPathData;
    fn rotate(_: auto, angle_rad: f64, x: f64, y: f64): !&mut SVGPathData;
    fn matrix(_: auto, a: f64, b: f64, c: f64, d: f64, e: f64, f: f64): !&mut SVGPathData;
    fn skewX(_: auto, angle_rad: f64): !&mut SVGPathData;
    fn skewY(_: auto, angle_rad: f64): !&mut SVGPathData;
    fn xSymmetry(_: auto, x_offset: f64): !&mut SVGPathData;
    fn ySymmetry(_: auto, y_offset: f64): !&mut SVGPathData;
    fn annotateArcs(_: auto): !&mut SVGPathData;
    fn reverse(_: auto, preserve_subpath_order: bool): !&mut SVGPathData;
    fn removeCollinear(_: auto): !&mut SVGPathData;
}

export fn createEllipse(alloc: std.mem.Allocator, rx: f64, ry: f64, cx: f64, cy: f64): !SVGPathData;
export fn createRect(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, r_x: f64, r_y: f64): !SVGPathData;
export fn createPolyline(alloc: std.mem.Allocator, coords: &[]f64): !SVGPathData;
export fn createPolygon(alloc: std.mem.Allocator, coords: &[]f64): !SVGPathData;
