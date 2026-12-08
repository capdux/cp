// Pure CP port of jsPDF 4.2.1 core types, page formats, units, matrices, GState, patterns, and options.
const std = @import("std");

/// Unified error set for jsPDF document creation, encoding, image parsing, and serialization.
pub err JsPdfError {
    OutOfMemory,
    InvalidFormat,
    InvalidUnit,
    InvalidOrientation,
    InvalidPageNumber,
    InvalidFont,
    InvalidColor,
    InvalidImage,
    UnsupportedImageFormat,
    CorruptImageData,
    CompressionFailed,
    DecompressionFailed,
    EncryptionFailed,
    InvalidPassword,
    InvalidFilter,
    InvalidHex,
    InvalidBase64,
    InvalidAnnotation,
    InvalidFormField,
    InvalidSvgPath,
    InvalidHtml,
    BufferTooSmall,
    FileNotFound,
    InvalidArgument,
    InvalidMatrix,
    NotSingular,
    MaxDepthExceeded,
}

/// Supported PDF versions matching jsPDF 4.2.1.
pub enum PdfVersion {
    V1_3,
    V1_4,
    V1_5,
    V1_6,
    V1_7,

    pub fn asString(): []const u8 {
        return switch (_) {
            .V1_3 => "1.3",
            .V1_4 => "1.4",
            .V1_5 => "1.5",
            .V1_6 => "1.6",
            .V1_7 => "1.7",
        };
    }

    pub static fn fromString(s: []const u8): PdfVersion {
        if (std.mem.eql(u8, s, "1.3")) return .V1_3;
        if (std.mem.eql(u8, s, "1.4")) return .V1_4;
        if (std.mem.eql(u8, s, "1.5")) return .V1_5;
        if (std.mem.eql(u8, s, "1.6")) return .V1_6;
        if (std.mem.eql(u8, s, "1.7")) return .V1_7;
        return .V1_3;
    }
}

/// Measurement units supported by jsPDF.
pub enum Unit {
    Pt,
    Mm,
    Cm,
    In,
    Px,
    Pc,
    Em,
    Ex,

    /// Scale factor from user unit to PDF points (1 pt = 1/72 inch).
    pub fn scaleFactor(): f64 {
        return switch (_) {
            .Pt => 1.0,
            .Mm => 72.0 / 25.4,
            .Cm => 72.0 / 2.54,
            .In => 72.0,
            .Px => 72.0 / 96.0,
            .Pc => 12.0,
            .Em => 12.0,
            .Ex => 6.0,
        };
    }

    pub fn asString(): []const u8 {
        return switch (_) {
            .Pt => "pt",
            .Mm => "mm",
            .Cm => "cm",
            .In => "in",
            .Px => "px",
            .Pc => "pc",
            .Em => "em",
            .Ex => "ex",
        };
    }

    pub static fn fromString(s: []const u8): Unit? {
        if (std.ascii.eqlIgnoreCase(s, "pt")) return .Pt;
        if (std.ascii.eqlIgnoreCase(s, "mm")) return .Mm;
        if (std.ascii.eqlIgnoreCase(s, "cm")) return .Cm;
        if (std.ascii.eqlIgnoreCase(s, "in")) return .In;
        if (std.ascii.eqlIgnoreCase(s, "px")) return .Px;
        if (std.ascii.eqlIgnoreCase(s, "pc")) return .Pc;
        if (std.ascii.eqlIgnoreCase(s, "em")) return .Em;
        if (std.ascii.eqlIgnoreCase(s, "ex")) return .Ex;
        return null;
    }
}

/// Page orientation.
pub enum Orientation {
    Portrait,
    Landscape,

    pub fn asString(): []const u8 {
        return switch (_) {
            .Portrait => "p",
            .Landscape => "l",
        };
    }

    pub static fn fromString(s: []const u8): Orientation? {
        if (std.ascii.eqlIgnoreCase(s, "p") or std.ascii.eqlIgnoreCase(s, "portrait")) return .Portrait;
        if (std.ascii.eqlIgnoreCase(s, "l") or std.ascii.eqlIgnoreCase(s, "landscape")) return .Landscape;
        return null;
    }
}

/// All 41 standard page formats defined in jsPDF 4.2.1 (dimensions in PDF points).
pub enum PageFormat {
    A0,
    A1,
    A2,
    A3,
    A4,
    A5,
    A6,
    A7,
    A8,
    A9,
    A10,
    B0,
    B1,
    B2,
    B3,
    B4,
    B5,
    B6,
    B7,
    B8,
    B9,
    B10,
    C0,
    C1,
    C2,
    C3,
    C4,
    C5,
    C6,
    C7,
    C8,
    C9,
    C10,
    Dl,
    Letter,
    GovernmentLetter,
    Legal,
    JuniorLegal,
    Ledger,
    Tabloid,
    CreditCard,
    Executive,

    /// Returns [width, height] in PDF points (1 pt = 1/72 inch).
    pub fn dimensionsPt(): [2]f64 {
        return switch (_) {
            .A0 => .{ 2383.94, 3370.39 },
            .A1 => .{ 1683.78, 2383.94 },
            .A2 => .{ 1190.55, 1683.78 },
            .A3 => .{ 841.89, 1190.55 },
            .A4 => .{ 595.28, 841.89 },
            .A5 => .{ 419.53, 595.28 },
            .A6 => .{ 297.64, 419.53 },
            .A7 => .{ 209.76, 297.64 },
            .A8 => .{ 147.4, 209.76 },
            .A9 => .{ 104.88, 147.4 },
            .A10 => .{ 73.7, 104.88 },
            .B0 => .{ 2834.65, 4008.19 },
            .B1 => .{ 2004.09, 2834.65 },
            .B2 => .{ 1417.32, 2004.09 },
            .B3 => .{ 1000.63, 1417.32 },
            .B4 => .{ 708.66, 1000.63 },
            .B5 => .{ 498.9, 708.66 },
            .B6 => .{ 354.33, 498.9 },
            .B7 => .{ 249.45, 354.33 },
            .B8 => .{ 175.75, 249.45 },
            .B9 => .{ 124.72, 175.75 },
            .B10 => .{ 87.87, 124.72 },
            .C0 => .{ 2599.37, 3676.54 },
            .C1 => .{ 1836.85, 2599.37 },
            .C2 => .{ 1298.27, 1836.85 },
            .C3 => .{ 918.43, 1298.27 },
            .C4 => .{ 649.13, 918.43 },
            .C5 => .{ 459.21, 649.13 },
            .C6 => .{ 323.15, 459.21 },
            .C7 => .{ 229.61, 323.15 },
            .C8 => .{ 161.57, 229.61 },
            .C9 => .{ 113.39, 161.57 },
            .C10 => .{ 79.37, 113.39 },
            .Dl => .{ 311.81, 623.62 },
            .Letter => .{ 612.0, 792.0 },
            .GovernmentLetter => .{ 576.0, 756.0 },
            .Legal => .{ 612.0, 1008.0 },
            .JuniorLegal => .{ 576.0, 360.0 },
            .Ledger => .{ 1224.0, 792.0 },
            .Tabloid => .{ 792.0, 1224.0 },
            .CreditCard => .{ 153.0, 243.0 },
            .Executive => .{ 521.86, 756.0 },
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .A0 => "a0",
            .A1 => "a1",
            .A2 => "a2",
            .A3 => "a3",
            .A4 => "a4",
            .A5 => "a5",
            .A6 => "a6",
            .A7 => "a7",
            .A8 => "a8",
            .A9 => "a9",
            .A10 => "a10",
            .B0 => "b0",
            .B1 => "b1",
            .B2 => "b2",
            .B3 => "b3",
            .B4 => "b4",
            .B5 => "b5",
            .B6 => "b6",
            .B7 => "b7",
            .B8 => "b8",
            .B9 => "b9",
            .B10 => "b10",
            .C0 => "c0",
            .C1 => "c1",
            .C2 => "c2",
            .C3 => "c3",
            .C4 => "c4",
            .C5 => "c5",
            .C6 => "c6",
            .C7 => "c7",
            .C8 => "c8",
            .C9 => "c9",
            .C10 => "c10",
            .Dl => "dl",
            .Letter => "letter",
            .GovernmentLetter => "government-letter",
            .Legal => "legal",
            .JuniorLegal => "junior-legal",
            .Ledger => "ledger",
            .Tabloid => "tabloid",
            .CreditCard => "credit-card",
            .Executive => "executive",
        };
    }

    pub static fn fromString(s: []const u8): PageFormat? {
        if (std.ascii.eqlIgnoreCase(s, "a0")) return .A0;
        if (std.ascii.eqlIgnoreCase(s, "a1")) return .A1;
        if (std.ascii.eqlIgnoreCase(s, "a2")) return .A2;
        if (std.ascii.eqlIgnoreCase(s, "a3")) return .A3;
        if (std.ascii.eqlIgnoreCase(s, "a4")) return .A4;
        if (std.ascii.eqlIgnoreCase(s, "a5")) return .A5;
        if (std.ascii.eqlIgnoreCase(s, "a6")) return .A6;
        if (std.ascii.eqlIgnoreCase(s, "a7")) return .A7;
        if (std.ascii.eqlIgnoreCase(s, "a8")) return .A8;
        if (std.ascii.eqlIgnoreCase(s, "a9")) return .A9;
        if (std.ascii.eqlIgnoreCase(s, "a10")) return .A10;
        if (std.ascii.eqlIgnoreCase(s, "b0")) return .B0;
        if (std.ascii.eqlIgnoreCase(s, "b1")) return .B1;
        if (std.ascii.eqlIgnoreCase(s, "b2")) return .B2;
        if (std.ascii.eqlIgnoreCase(s, "b3")) return .B3;
        if (std.ascii.eqlIgnoreCase(s, "b4")) return .B4;
        if (std.ascii.eqlIgnoreCase(s, "b5")) return .B5;
        if (std.ascii.eqlIgnoreCase(s, "b6")) return .B6;
        if (std.ascii.eqlIgnoreCase(s, "b7")) return .B7;
        if (std.ascii.eqlIgnoreCase(s, "b8")) return .B8;
        if (std.ascii.eqlIgnoreCase(s, "b9")) return .B9;
        if (std.ascii.eqlIgnoreCase(s, "b10")) return .B10;
        if (std.ascii.eqlIgnoreCase(s, "c0")) return .C0;
        if (std.ascii.eqlIgnoreCase(s, "c1")) return .C1;
        if (std.ascii.eqlIgnoreCase(s, "c2")) return .C2;
        if (std.ascii.eqlIgnoreCase(s, "c3")) return .C3;
        if (std.ascii.eqlIgnoreCase(s, "c4")) return .C4;
        if (std.ascii.eqlIgnoreCase(s, "c5")) return .C5;
        if (std.ascii.eqlIgnoreCase(s, "c6")) return .C6;
        if (std.ascii.eqlIgnoreCase(s, "c7")) return .C7;
        if (std.ascii.eqlIgnoreCase(s, "c8")) return .C8;
        if (std.ascii.eqlIgnoreCase(s, "c9")) return .C9;
        if (std.ascii.eqlIgnoreCase(s, "c10")) return .C10;
        if (std.ascii.eqlIgnoreCase(s, "dl")) return .Dl;
        if (std.ascii.eqlIgnoreCase(s, "letter")) return .Letter;
        if (std.ascii.eqlIgnoreCase(s, "government-letter")) return .GovernmentLetter;
        if (std.ascii.eqlIgnoreCase(s, "legal")) return .Legal;
        if (std.ascii.eqlIgnoreCase(s, "junior-legal")) return .JuniorLegal;
        if (std.ascii.eqlIgnoreCase(s, "ledger")) return .Ledger;
        if (std.ascii.eqlIgnoreCase(s, "tabloid")) return .Tabloid;
        if (std.ascii.eqlIgnoreCase(s, "credit-card")) return .CreditCard;
        if (std.ascii.eqlIgnoreCase(s, "executive")) return .Executive;
        return null;
    }
}

/// Page size specification: either a named standard format or custom [width, height] in current units.
pub struct PageSizeSpec {
    format: PageFormat? = PageFormat.A4,
    custom_width: f64 = 0.0,
    custom_height: f64 = 0.0,

    pub static fn standard(fmt: PageFormat): PageSizeSpec {
        return .{ .format = fmt, .custom_width = 0.0, .custom_height = 0.0 };
    }

    pub static fn custom(w: f64, h: f64): PageSizeSpec {
        return .{ .format = null, .custom_width = w, .custom_height = h };
    }

    /// Resolve dimensions in PDF points for the given unit and orientation.
    pub fn resolvePt(unit: Unit, orientation: Orientation): [2]f64 {
        let w: f64 = 0.0;
        let h: f64 = 0.0;
        if (fmt := _.format) {
            const dims = fmt.dimensionsPt();
            w = dims[0];
            h = dims[1];
        } else {
            const k = unit.scaleFactor();
            w = _.custom_width * k;
            h = _.custom_height * k;
        }
        if (orientation == .Landscape) {
            if (h > w) {
                const tmp = w;
                w = h;
                h = tmp;
            }
        } else {
            if (w > h) {
                const tmp = w;
                w = h;
                h = tmp;
            }
        }
        return .{ w, h };
    }
}

/// Color space representation in PDF.
pub enum ColorSpace {
    Gray,
    Rgb,
    Cmyk,
}

/// Unified Color supporting Grayscale, RGB (0..255), and CMYK (0..100 or 0..1 normalized).
pub struct Color {
    space: ColorSpace = ColorSpace.Rgb,
    /// Gray level (0..255) or R (0..255) or C (0..100).
    c1: f64 = 0.0,
    /// G (0..255) or M (0..100).
    c2: f64 = 0.0,
    /// B (0..255) or Y (0..100).
    c3: f64 = 0.0,
    /// K (0..100).
    c4: f64 = 0.0,
    /// Optional alpha (0.0..1.0).
    alpha: f64 = 1.0,

    pub static fn gray(g: f64): Color {
        return .{ .space = .Gray, .c1 = clampF64(g, 0.0, 255.0) };
    }

    pub static fn rgb(r: u8, g: u8, b: u8): Color {
        return .{
            .space = .Rgb,
            .c1 = r as f64,
            .c2 = g as f64,
            .c3 = b as f64,
        };
    }

    pub static fn rgba(r: u8, g: u8, b: u8, a: f64): Color {
        return .{
            .space = .Rgb,
            .c1 = r as f64,
            .c2 = g as f64,
            .c3 = b as f64,
            .alpha = clampF64(a, 0.0, 1.0),
        };
    }

    pub static fn cmyk(c: f64, m: f64, y: f64, k: f64): Color {
        return .{
            .space = .Cmyk,
            .c1 = clampF64(c, 0.0, 100.0),
            .c2 = clampF64(m, 0.0, 100.0),
            .c3 = clampF64(y, 0.0, 100.0),
            .c4 = clampF64(k, 0.0, 100.0),
        };
    }

    pub static fn black(): Color {
        return Color.gray(0.0);
    }

    pub static fn white(): Color {
        return Color.gray(255.0);
    }

    pub fn toRgbBytes(): [3]u8 {
        switch (_.space) {
            .Gray => {
                const v: u8 = @intFromFloat(clampF64(_.c1, 0.0, 255.0));
                return .{ v, v, v };
            },
            .Rgb => {
                return .{
                    @intFromFloat(clampF64(_.c1, 0.0, 255.0)),
                    @intFromFloat(clampF64(_.c2, 0.0, 255.0)),
                    @intFromFloat(clampF64(_.c3, 0.0, 255.0)),
                };
            },
            .Cmyk => {
                const c = _.c1 / 100.0;
                const m = _.c2 / 100.0;
                const y = _.c3 / 100.0;
                const k = _.c4 / 100.0;
                const r = 255.0 * (1.0 - c) * (1.0 - k);
                const g = 255.0 * (1.0 - m) * (1.0 - k);
                const b = 255.0 * (1.0 - y) * (1.0 - k);
                return .{
                    @intFromFloat(clampF64(r, 0.0, 255.0)),
                    @intFromFloat(clampF64(g, 0.0, 255.0)),
                    @intFromFloat(clampF64(b, 0.0, 255.0)),
                };
            },
        }
    }

    /// Format as PDF color operator (stroke = uppercase G/RG/K, fill = lowercase g/rg/k).
    pub fn toPdfOperator(alloc: std.mem.Allocator, is_stroke: bool): ![]u8 {
        switch (_.space) {
            .Gray => {
                const g = clampF64(_.c1, 0.0, 255.0) / 255.0;
                const op: []const u8 = if (is_stroke) "G" else "g";
                return std.fmt.allocPrint(alloc, "{d:.3} {s}", .{ g, op });
            },
            .Rgb => {
                const r = clampF64(_.c1, 0.0, 255.0) / 255.0;
                const g = clampF64(_.c2, 0.0, 255.0) / 255.0;
                const b = clampF64(_.c3, 0.0, 255.0) / 255.0;
                const op: []const u8 = if (is_stroke) "RG" else "rg";
                return std.fmt.allocPrint(alloc, "{d:.3} {d:.3} {d:.3} {s}", .{ r, g, b, op });
            },
            .Cmyk => {
                const c = clampF64(_.c1, 0.0, 100.0) / 100.0;
                const m = clampF64(_.c2, 0.0, 100.0) / 100.0;
                const y = clampF64(_.c3, 0.0, 100.0) / 100.0;
                const k = clampF64(_.c4, 0.0, 100.0) / 100.0;
                const op: []const u8 = if (is_stroke) "K" else "k";
                return std.fmt.allocPrint(alloc, "{d:.3} {d:.3} {d:.3} {d:.3} {s}", .{ c, m, y, k, op });
            },
        }
    }
}

/// 2D Affine Transformation Matrix matching jsPDF Matrix(sx, shy, shx, sy, tx, ty).
/// Represents:
/// [ sx  shx tx ]
/// [ shy sy  ty ]
/// [ 0   0   1  ]
pub struct Matrix {
    sx: f64 = 1.0,
    shy: f64 = 0.0,
    shx: f64 = 0.0,
    sy: f64 = 1.0,
    tx: f64 = 0.0,
    ty: f64 = 0.0,

    pub static fn identity(): Matrix {
        return .{ .sx = 1.0, .shy = 0.0, .shx = 0.0, .sy = 1.0, .tx = 0.0, .ty = 0.0 };
    }

    pub static fn init(sx: f64, shy: f64, shx: f64, sy: f64, tx: f64, ty: f64): Matrix {
        return .{ .sx = sx, .shy = shy, .shx = shx, .sy = sy, .tx = tx, .ty = ty };
    }

    pub static fn translation(tx: f64, ty: f64): Matrix {
        return .{ .sx = 1.0, .shy = 0.0, .shx = 0.0, .sy = 1.0, .tx = tx, .ty = ty };
    }

    pub static fn scaling(sx: f64, sy: f64): Matrix {
        return .{ .sx = sx, .shy = 0.0, .shx = 0.0, .sy = sy, .tx = 0.0, .ty = 0.0 };
    }

    pub static fn rotation(angle_rad: f64): Matrix {
        const c = @cos(angle_rad);
        const s = @sin(angle_rad);
        return .{ .sx = c, .shy = s, .shx = -s, .sy = c, .tx = 0.0, .ty = 0.0 };
    }

    pub static fn rotationDeg(angle_deg: f64): Matrix {
        return Matrix.rotation(angle_deg * std.math.pi / 180.0);
    }

    pub static fn skew(ax_rad: f64, ay_rad: f64): Matrix {
        return .{
            .sx = 1.0,
            .shy = @tan(ay_rad),
            .shx = @tan(ax_rad),
            .sy = 1.0,
            .tx = 0.0,
            .ty = 0.0,
        };
    }

    pub fn determinant(): f64 {
        return _.sx * _.sy - _.shy * _.shx;
    }

    pub fn isIdentity(): bool {
        return @abs(_.sx - 1.0) < 1e-9 and
            @abs(_.shy) < 1e-9 and
            @abs(_.shx) < 1e-9 and
            @abs(_.sy - 1.0) < 1e-9 and
            @abs(_.tx) < 1e-9 and
            @abs(_.ty) < 1e-9;
    }

    /// Matrix multiplication: self * other (matches jsPDF matrixMult).
    pub fn multiply(other: Matrix): Matrix {
        return .{
            .sx = _.sx * other.sx + _.shx * other.shy,
            .shy = _.shy * other.sx + _.sy * other.shy,
            .shx = _.sx * other.shx + _.shx * other.sy,
            .sy = _.shy * other.shx + _.sy * other.sy,
            .tx = _.sx * other.tx + _.shx * other.ty + _.tx,
            .ty = _.shy * other.tx + _.sy * other.ty + _.ty,
        };
    }

    /// Invert affine matrix; returns null if singular.
    pub fn inversed(): Matrix? {
        const det = _.determinant();
        if (@abs(det) < 1e-12) return null;
        const inv_det = 1.0 / det;
        return .{
            .sx = _.sy * inv_det,
            .shy = -_.shy * inv_det,
            .shx = -_.shx * inv_det,
            .sy = _.sx * inv_det,
            .tx = (_.shx * _.ty - _.sy * _.tx) * inv_det,
            .ty = (_.shy * _.tx - _.sx * _.ty) * inv_det,
        };
    }

    /// Apply affine transform to a 2D point.
    pub fn applyToPoint(x: f64, y: f64): [2]f64 {
        return .{
            _.sx * x + _.shx * y + _.tx,
            _.shy * x + _.sy * y + _.ty,
        };
    }

    /// Apply linear part (no translation) to a 2D vector.
    pub fn applyToVector(dx: f64, dy: f64): [2]f64 {
        return .{
            _.sx * dx + _.shx * dy,
            _.shy * dx + _.sy * dy,
        };
    }

    /// Apply transform to a rectangle [x, y, w, h], returning axis-aligned bounding box [minX, minY, width, height].
    pub fn applyToRectangle(x: f64, y: f64, w: f64, h: f64): [4]f64 {
        const p1 = _.applyToPoint(x, y);
        const p2 = _.applyToPoint(x + w, y);
        const p3 = _.applyToPoint(x, y + h);
        const p4 = _.applyToPoint(x + w, y + h);
        let min_x = @min(@min(p1[0], p2[0]), @min(p3[0], p4[0]));
        let max_x = @max(@max(p1[0], p2[0]), @max(p3[0], p4[0]));
        let min_y = @min(@min(p1[1], p2[1]), @min(p3[1], p4[1]));
        let max_y = @max(@max(p1[1], p2[1]), @max(p3[1], p4[1]));
        return .{ min_x, min_y, max_x - min_x, max_y - min_y };
    }

    /// Decompose matrix into scale, shear, rotation, and translation components.
    pub fn decompose(): MatrixDecomposition {
        const scale_x = @sqrt(_.sx * _.sx + _.shy * _.shy);
        const det = _.determinant();
        const scale_y = if (scale_x > 1e-12) det / scale_x else 0.0;
        const rot = std.math.atan2(_.shy, _.sx);
        const shear_x = if (scale_x > 1e-12) (_.sx * _.shx + _.shy * _.sy) / (scale_x * scale_x) else 0.0;
        return .{
            .scale = Matrix.scaling(scale_x, scale_y),
            .shear = Matrix.init(1.0, 0.0, shear_x, 1.0, 0.0, 0.0),
            .rotate = Matrix.rotation(rot),
            .translate = Matrix.translation(_.tx, _.ty),
        };
    }

    pub fn join(alloc: std.mem.Allocator, sep: []const u8): ![]u8 {
        return std.fmt.allocPrint(alloc, "{d:.5}{s}{d:.5}{s}{d:.5}{s}{d:.5}{s}{d:.5}{s}{d:.5}", .{
            _.sx, sep, _.shy, sep, _.shx, sep, _.sy, sep, _.tx, sep, _.ty,
        });
    }

    pub fn toPdfCm(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{d:.5} {d:.5} {d:.5} {d:.5} {d:.5} {d:.5} cm", .{
            _.sx, _.shy, _.shx, _.sy, _.tx, _.ty,
        });
    }

    pub fn eql(other: Matrix): bool {
        return @abs(_.sx - other.sx) < 1e-9 and
            @abs(_.shy - other.shy) < 1e-9 and
            @abs(_.shx - other.shx) < 1e-9 and
            @abs(_.sy - other.sy) < 1e-9 and
            @abs(_.tx - other.tx) < 1e-9 and
            @abs(_.ty - other.ty) < 1e-9;
    }
}

/// Decomposed components of a 2D affine matrix.
pub struct MatrixDecomposition {
    scale: Matrix,
    shear: Matrix,
    rotate: Matrix,
    translate: Matrix,
}

/// PDF Blend modes for ExtGState (/BM).
pub enum BlendMode {
    Normal,
    Multiply,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Difference,
    Exclusion,
    Hue,
    Saturation,
    Color,
    Luminosity,

    pub fn asPdfName(): []const u8 {
        return switch (_) {
            .Normal => "/Normal",
            .Multiply => "/Multiply",
            .Screen => "/Screen",
            .Overlay => "/Overlay",
            .Darken => "/Darken",
            .Lighten => "/Lighten",
            .ColorDodge => "/ColorDodge",
            .ColorBurn => "/ColorBurn",
            .HardLight => "/HardLight",
            .SoftLight => "/SoftLight",
            .Difference => "/Difference",
            .Exclusion => "/Exclusion",
            .Hue => "/Hue",
            .Saturation => "/Saturation",
            .Color => "/Color",
            .Luminosity => "/Luminosity",
        };
    }
}

/// Extended Graphics State (ExtGState) matching jsPDF GState.
pub struct GState {
    opacity: f64? = null,
    stroke_opacity: f64? = null,
    blend_mode: BlendMode? = null,
    line_width: f64? = null,
    line_cap: u8? = null,
    line_join: u8? = null,
    miter_limit: f64? = null,
    flatness: f64? = null,
    overprint_stroke: bool? = null,
    overprint_fill: bool? = null,

    pub static fn init(): GState {
        return .{};
    }

    pub static fn withOpacity(fill_alpha: f64, stroke_alpha: f64): GState {
        return .{
            .opacity = clampF64(fill_alpha, 0.0, 1.0),
            .stroke_opacity = clampF64(stroke_alpha, 0.0, 1.0),
        };
    }

    pub fn eql(other: GState): bool {
        return optF64Eql(_.opacity, other.opacity) and
            optF64Eql(_.stroke_opacity, other.stroke_opacity) and
            _.blend_mode == other.blend_mode and
            optF64Eql(_.line_width, other.line_width) and
            _.line_cap == other.line_cap and
            _.line_join == other.line_join and
            optF64Eql(_.miter_limit, other.miter_limit) and
            optF64Eql(_.flatness, other.flatness) and
            _.overprint_stroke == other.overprint_stroke and
            _.overprint_fill == other.overprint_fill;
    }

    /// Serialize to PDF ExtGState dictionary string.
    pub fn toPdfDict(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(alloc);
        try buf.appendSlice(alloc, "<< /Type /ExtGState");
        if (op := _.opacity) {
            const s = try std.fmt.allocPrint(alloc, " /ca {d:.4}", .{op});
            defer alloc.free(s);
            try buf.appendSlice(alloc, s);
        }
        if (sop := _.stroke_opacity) {
            const s = try std.fmt.allocPrint(alloc, " /CA {d:.4}", .{sop});
            defer alloc.free(s);
            try buf.appendSlice(alloc, s);
        }
        if (bm := _.blend_mode) {
            try buf.appendSlice(alloc, " /BM ");
            try buf.appendSlice(alloc, bm.asPdfName());
        }
        if (lw := _.line_width) {
            const s = try std.fmt.allocPrint(alloc, " /LW {d:.4}", .{lw});
            defer alloc.free(s);
            try buf.appendSlice(alloc, s);
        }
        if (lc := _.line_cap) {
            const s = try std.fmt.allocPrint(alloc, " /LC {d}", .{lc});
            defer alloc.free(s);
            try buf.appendSlice(alloc, s);
        }
        if (lj := _.line_join) {
            const s = try std.fmt.allocPrint(alloc, " /LJ {d}", .{lj});
            defer alloc.free(s);
            try buf.appendSlice(alloc, s);
        }
        if (ml := _.miter_limit) {
            const s = try std.fmt.allocPrint(alloc, " /ML {d:.4}", .{ml});
            defer alloc.free(s);
            try buf.appendSlice(alloc, s);
        }
        if (fl := _.flatness) {
            const s = try std.fmt.allocPrint(alloc, " /FL {d:.4}", .{fl});
            defer alloc.free(s);
            try buf.appendSlice(alloc, s);
        }
        if (ops := _.overprint_stroke) {
            try buf.appendSlice(alloc, if (ops) " /OP true" else " /OP false");
        }
        if (opf := _.overprint_fill) {
            try buf.appendSlice(alloc, if (opf) " /op true" else " /op false");
        }
        try buf.appendSlice(alloc, " >>");
        return buf.toOwnedSlice(alloc);
    }
}

/// Color stop for ShadingPattern gradients.
pub struct ColorStop {
    offset: f64,
    color: Color,
}

/// Shading pattern type (axial = 2, radial = 3).
pub enum ShadingType {
    Axial,
    Radial,

    pub fn pdfCode(): u8 {
        return switch (_) {
            .Axial => 2,
            .Radial => 3,
        };
    }
}

/// Shading pattern (linear / radial gradient) matching jsPDF ShadingPattern.
pub struct ShadingPattern {
    shading_type: ShadingType = ShadingType.Axial,
    /// For axial: [x0, y0, x1, y1, 0, 0]. For radial: [x0, y0, r0, x1, y1, r1].
    coords: [6]f64 = .{ 0.0, 0.0, 1.0, 0.0, 0.0, 0.0 },
    colors: []const ColorStop = &.{},
    gstate: GState? = null,
    matrix: Matrix = Matrix.identity(),

    pub static fn axial(x0: f64, y0: f64, x1: f64, y1: f64, stops: []const ColorStop): ShadingPattern {
        return .{
            .shading_type = .Axial,
            .coords = .{ x0, y0, x1, y1, 0.0, 0.0 },
            .colors = stops,
            .gstate = null,
            .matrix = Matrix.identity(),
        };
    }

    pub static fn radial(x0: f64, y0: f64, r0: f64, x1: f64, y1: f64, r1: f64, stops: []const ColorStop): ShadingPattern {
        return .{
            .shading_type = .Radial,
            .coords = .{ x0, y0, r0, x1, y1, r1 },
            .colors = stops,
            .gstate = null,
            .matrix = Matrix.identity(),
        };
    }
}

/// Tiling pattern matching jsPDF TilingPattern.
pub struct TilingPattern {
    bounding_box: [4]f64 = .{ 0.0, 0.0, 10.0, 10.0 },
    x_step: f64 = 10.0,
    y_step: f64 = 10.0,
    gstate: GState? = null,
    matrix: Matrix = Matrix.identity(),
    paint_type: u8 = 1,
    tiling_type: u8 = 1,
    stream: []const u8 = "",

    pub static fn init(bbox: [4]f64, x_step: f64, y_step: f64): TilingPattern {
        return .{
            .bounding_box = bbox,
            .x_step = x_step,
            .y_step = y_step,
        };
    }
}

/// Text alignment options.
pub enum TextAlign {
    Left,
    Center,
    Right,
    Justify,
}

/// Text vertical baseline options.
pub enum TextBaseline {
    Alphabetic,
    Ideographic,
    Bottom,
    Top,
    Middle,
    Hanging,
}

/// Text rendering mode (PDF Tr operator 0..7).
pub enum TextRenderingMode {
    Fill,
    Stroke,
    FillThenStroke,
    Invisible,
    FillAndAddForClipping,
    StrokeAndAddPathForClipping,
    FillThenStrokeAndAddToPathForClipping,
    AddToPathForClipping,

    pub fn pdfCode(): u8 {
        return switch (_) {
            .Fill => 0,
            .Stroke => 1,
            .FillThenStroke => 2,
            .Invisible => 3,
            .FillAndAddForClipping => 4,
            .StrokeAndAddPathForClipping => 5,
            .FillThenStrokeAndAddToPathForClipping => 6,
            .AddToPathForClipping => 7,
        };
    }
}

/// Options for `JsPDF.text()`.
pub struct TextOptions {
    align: TextAlign = TextAlign.Left,
    baseline: TextBaseline = TextBaseline.Alphabetic,
    angle: f64 = 0.0,
    rotation_direction: i8 = 1,
    char_space: f64 = 0.0,
    horizontal_scale: f64 = 1.0,
    line_height_factor: f64 = 1.15,
    max_width: f64 = 0.0,
    rendering_mode: TextRenderingMode = TextRenderingMode.Fill,
    is_input_visual: bool = false,
    is_output_visual: bool = false,
    is_input_rtl: bool = false,
    is_output_rtl: bool = false,
    is_symmetric: bool = false,
}

/// PDF Document Info dictionary properties.
pub struct DocumentProperties {
    title: []const u8 = "",
    subject: []const u8 = "",
    author: []const u8 = "",
    keywords: []const u8 = "",
    creator: []const u8 = "jsPDF 4.2.1 (CP)",
    producer: []const u8 = "jsPDF 4.2.1 (Pure CP)",
}

/// Zoom mode for `setDisplayMode`.
pub enum ZoomMode {
    FullWidth,
    FullHeight,
    FullPage,
    Original,
    Percent,
}

/// Page layout mode for `setDisplayMode`.
pub enum LayoutMode {
    Continuous,
    Single,
    TwoLeft,
    TwoRight,
    Two,

    pub fn asPdfName(): []const u8 {
        return switch (_) {
            .Continuous => "/OneColumn",
            .Single => "/SinglePage",
            .TwoLeft => "/TwoColumnLeft",
            .TwoRight => "/TwoColumnRight",
            .Two => "/TwoPageLeft",
        };
    }
}

/// Page mode for PDF Catalog `/PageMode`.
pub enum PageMode {
    UseNone,
    UseOutlines,
    UseThumbs,
    FullScreen,

    pub fn asPdfName(): []const u8 {
        return switch (_) {
            .UseNone => "/UseNone",
            .UseOutlines => "/UseOutlines",
            .UseThumbs => "/UseThumbs",
            .FullScreen => "/FullScreen",
        };
    }
}

/// Display mode configuration.
pub struct DisplayMode {
    zoom: ZoomMode = ZoomMode.FullWidth,
    zoom_percent: f64 = 100.0,
    layout: LayoutMode = LayoutMode.Continuous,
    page_mode: PageMode = PageMode.UseNone,
}

/// Non-FullScreenPageMode for ViewerPreferences.
pub enum NonFullScreenPageMode {
    UseNone,
    UseOutlines,
    UseThumbs,
    UseOC,

    pub fn asPdfName(): []const u8 {
        return switch (_) {
            .UseNone => "/UseNone",
            .UseOutlines => "/UseOutlines",
            .UseThumbs => "/UseThumbs",
            .UseOC => "/UseOC",
        };
    }
}

/// Reading direction for ViewerPreferences.
pub enum ReadingDirection {
    L2R,
    R2L,

    pub fn asPdfName(): []const u8 {
        return switch (_) {
            .L2R => "/L2R",
            .R2L => "/R2L",
        };
    }
}

/// Print scaling preference.
pub enum PrintScaling {
    AppDefault,
    None,

    pub fn asPdfName(): []const u8 {
        return switch (_) {
            .AppDefault => "/AppDefault",
            .None => "/None",
        };
    }
}

/// Duplex printing preference.
pub enum DuplexMode {
    Simplex,
    DuplexFlipShortEdge,
    DuplexFlipLongEdge,

    pub fn asPdfName(): []const u8 {
        return switch (_) {
            .Simplex => "/Simplex",
            .DuplexFlipShortEdge => "/DuplexFlipShortEdge",
            .DuplexFlipLongEdge => "/DuplexFlipLongEdge",
        };
    }
}

/// PDF ViewerPreferences dictionary options matching jsPDF viewerpreferences module.
pub struct ViewerPreferences {
    hide_toolbar: bool = false,
    hide_menubar: bool = false,
    hide_window_ui: bool = false,
    fit_window: bool = false,
    center_window: bool = false,
    display_doc_title: bool = false,
    non_full_screen_page_mode: NonFullScreenPageMode? = null,
    direction: ReadingDirection? = null,
    view_area: ([]const u8)? = null,
    view_clip: ([]const u8)? = null,
    print_area: ([]const u8)? = null,
    print_clip: ([]const u8)? = null,
    print_scaling: PrintScaling? = null,
    duplex: DuplexMode? = null,
    pick_tray_by_pdf_size: bool? = null,
    num_copies: u32? = null,

    pub fn isEmpty(): bool {
        return !_.hide_toolbar and
            !_.hide_menubar and
            !_.hide_window_ui and
            !_.fit_window and
            !_.center_window and
            !_.display_doc_title and
            _.non_full_screen_page_mode == null and
            _.direction == null and
            _.view_area == null and
            _.view_clip == null and
            _.print_area == null and
            _.print_clip == null and
            _.print_scaling == null and
            _.duplex == null and
            _.pick_tray_by_pdf_size == null and
            _.num_copies == null;
    }

    pub fn toPdfDict(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(alloc);
        try buf.appendSlice(alloc, "<<");
        if (_.hide_toolbar) try buf.appendSlice(alloc, " /HideToolbar true");
        if (_.hide_menubar) try buf.appendSlice(alloc, " /HideMenubar true");
        if (_.hide_window_ui) try buf.appendSlice(alloc, " /HideWindowUI true");
        if (_.fit_window) try buf.appendSlice(alloc, " /FitWindow true");
        if (_.center_window) try buf.appendSlice(alloc, " /CenterWindow true");
        if (_.display_doc_title) try buf.appendSlice(alloc, " /DisplayDocTitle true");
        if (m := _.non_full_screen_page_mode) {
            try buf.appendSlice(alloc, " /NonFullScreenPageMode ");
            try buf.appendSlice(alloc, m.asPdfName());
        }
        if (d := _.direction) {
            try buf.appendSlice(alloc, " /Direction ");
            try buf.appendSlice(alloc, d.asPdfName());
        }
        if (va := _.view_area) {
            try buf.appendSlice(alloc, " /ViewArea /");
            try buf.appendSlice(alloc, va);
        }
        if (vc := _.view_clip) {
            try buf.appendSlice(alloc, " /ViewClip /");
            try buf.appendSlice(alloc, vc);
        }
        if (pa := _.print_area) {
            try buf.appendSlice(alloc, " /PrintArea /");
            try buf.appendSlice(alloc, pa);
        }
        if (pc := _.print_clip) {
            try buf.appendSlice(alloc, " /PrintClip /");
            try buf.appendSlice(alloc, pc);
        }
        if (ps := _.print_scaling) {
            try buf.appendSlice(alloc, " /PrintScaling ");
            try buf.appendSlice(alloc, ps.asPdfName());
        }
        if (dup := _.duplex) {
            try buf.appendSlice(alloc, " /Duplex ");
            try buf.appendSlice(alloc, dup.asPdfName());
        }
        if (pt := _.pick_tray_by_pdf_size) {
            try buf.appendSlice(alloc, if (pt) " /PickTrayByPDFSize true" else " /PickTrayByPDFSize false");
        }
        if (nc := _.num_copies) {
            const s = try std.fmt.allocPrint(alloc, " /NumCopies {d}", .{nc});
            defer alloc.free(s);
            try buf.appendSlice(alloc, s);
        }
        try buf.appendSlice(alloc, " >>");
        return buf.toOwnedSlice(alloc);
    }
}

/// PDF Output format options.
pub enum OutputFormat {
    RawBytes,
    DataUriString,
    DataUrlString,
    Base64String,
}

/// PDF Line Cap styles (PDF J operator).
pub enum LineCapStyle {
    Butt,
    Round,
    ProjectingSquare,

    pub fn pdfCode(): u8 {
        return switch (_) {
            .Butt => 0,
            .Round => 1,
            .ProjectingSquare => 2,
        };
    }

    pub static fn fromString(s: []const u8): LineCapStyle {
        if (std.ascii.eqlIgnoreCase(s, "round")) return .Round;
        if (std.ascii.eqlIgnoreCase(s, "square") or std.ascii.eqlIgnoreCase(s, "project")) return .ProjectingSquare;
        return .Butt;
    }
}

/// PDF Line Join styles (PDF j operator).
pub enum LineJoinStyle {
    Miter,
    Round,
    Bevel,

    pub fn pdfCode(): u8 {
        return switch (_) {
            .Miter => 0,
            .Round => 1,
            .Bevel => 2,
        };
    }

    pub static fn fromString(s: []const u8): LineJoinStyle {
        if (std.ascii.eqlIgnoreCase(s, "round")) return .Round;
        if (std.ascii.eqlIgnoreCase(s, "bevel")) return .Bevel;
        return .Miter;
    }
}

/// Drawing paint style (S = stroke, F = fill, FD/DF = fill and stroke, etc.).
pub enum PaintStyle {
    Stroke,
    Fill,
    FillThenStroke,
    StrokeThenFill,
    FillEvenOdd,
    FillThenStrokeEvenOdd,
    None,

    pub fn pdfOperator(): []const u8 {
        return switch (_) {
            .Stroke => "S",
            .Fill => "f",
            .FillThenStroke => "B",
            .StrokeThenFill => "B",
            .FillEvenOdd => "f*",
            .FillThenStrokeEvenOdd => "B*",
            .None => "",
        };
    }

    pub static fn fromString(s: []const u8): PaintStyle {
        if (s.len == 0) return .Stroke;
        if (std.mem.eql(u8, s, "S") or std.mem.eql(u8, s, "D")) return .Stroke;
        if (std.mem.eql(u8, s, "F") or std.mem.eql(u8, s, "f")) return .Fill;
        if (std.mem.eql(u8, s, "FD") or std.mem.eql(u8, s, "DF") or std.mem.eql(u8, s, "B")) return .FillThenStroke;
        if (std.mem.eql(u8, s, "f*")) return .FillEvenOdd;
        if (std.mem.eql(u8, s, "B*")) return .FillThenStrokeEvenOdd;
        if (std.mem.eql(u8, s, "N") or std.mem.eql(u8, s, "n")) return .None;
        return .Stroke;
    }
}

/// Encryption permissions flags (PDF 1.4 Table 3.20).
pub struct EncryptionPermissions {
    print: bool = true,
    modify: bool = true,
    copy: bool = true,
    annot_forms: bool = true,

    /// Compute 32-bit P value per PDF spec (R=3 / 128-bit RC4).
    pub fn toPdfFlags(): i32 {
        let p: i32 = -3904; // bits 1-2 = 0, bits 7-8 = 1, bits 13-32 = 1
        if (_.print) p |= 4; // bit 3
        if (_.modify) p |= 8; // bit 4
        if (_.copy) p |= 16; // bit 5
        if (_.annot_forms) p |= 32; // bit 6
        return p;
    }
}

/// Encryption options passed to JsPDF constructor.
pub struct EncryptionOptions {
    user_password: []const u8 = "",
    owner_password: []const u8 = "",
    permissions: EncryptionPermissions = EncryptionPermissions{},
}

/// Constructor options for JsPDF.
pub struct JsPdfOptions {
    orientation: Orientation = Orientation.Portrait,
    unit: Unit = Unit.Mm,
    format: PageSizeSpec = PageSizeSpec.standard(PageFormat.A4),
    compress: bool = false,
    precision: u8 = 2,
    user_unit: f64 = 1.0,
    put_only_used_fonts: bool = true,
    float_precision_smart: bool = false,
    encryption: EncryptionOptions? = null,
    pdf_version: PdfVersion = PdfVersion.V1_3,
    hotfixes: bool = false,
}

/// 2D Point helper.
pub struct Point2D {
    x: f64 = 0.0,
    y: f64 = 0.0,
}

/// 2D Rectangle helper.
pub struct Rect2D {
    x: f64 = 0.0,
    y: f64 = 0.0,
    w: f64 = 0.0,
    h: f64 = 0.0,

    pub fn right(): f64 {
        return _.x + _.w;
    }

    pub fn bottom(): f64 {
        return _.y + _.h;
    }

    pub fn contains(px: f64, py: f64): bool {
        return px >= _.x and px <= _.x + _.w and py >= _.y and py <= _.y + _.h;
    }
}

/// Clamp f64 to [lo, hi].
pub fn clampF64(v: f64, lo: f64, hi: f64): f64 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/// Compare two optional f64 values with epsilon tolerance.
pub fn optF64Eql(a: f64?, b: f64?): bool {
    if (va := a) {
        if (vb := b) {
            return @abs(va - vb) < 1e-9;
        }
        return false;
    }
    return b == null;
}
