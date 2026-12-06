// Type definitions for CP

export class DsvField {
    key: &[]u8,
    value: []u8,
}

export class DsvRow {
    allocator: std.mem.Allocator,
    fields: []DsvField,
    fn get(column: &[]u8): (&[]u8)?;
    fn deinit(_: auto);
}

export class DsvTable {
    allocator: std.mem.Allocator,
    columns: [][]u8,
    rows: []DsvRow,
    fn deinit(_: auto);
}

export class DsvRows {
    allocator: std.mem.Allocator,
    rows: [][][]u8,
    fn deinit(_: auto);
}

export class IsoDate {
    year: i32,
    month: u8,
    day: u8,
    hours: u8,
    minutes: u8,
    seconds: u8,
    milliseconds: u16,
    valid: bool,
}

export fn pad(allocator: std.mem.Allocator, value: i64, width: usize): ![]u8;
export fn formatYear(allocator: std.mem.Allocator, year: i32): ![]u8;
export fn formatDate(allocator: std.mem.Allocator, date: IsoDate): ![]u8;
export fn inferColumns(allocator: std.mem.Allocator, rows: &[]DsvRow): ![]&[]u8;
export fn unescapeQuotes(allocator: std.mem.Allocator, slice: &[]u8): ![]u8;
export class DsvFormat {
    delimiter: u8,
    fn init(delimiter: u8): DsvFormat;
    fn parseRows(allocator: std.mem.Allocator, text: &[]u8): !DsvRows;
    fn nextToken(allocator: std.mem.Allocator, text: &[]u8, n: usize, idx: &mut usize, eof: &mut bool, eol: &mut bool): !Token;
    fn parse(allocator: std.mem.Allocator, text: &[]u8): !DsvTable;
    fn needsQuoting(value: &[]u8): bool;
    fn formatValue(allocator: std.mem.Allocator, value: (&[]u8)?): ![]u8;
    fn formatDateValue(allocator: std.mem.Allocator, date: IsoDate): ![]u8;
    fn formatRow(allocator: std.mem.Allocator, row: &[]&[]u8): ![]u8;
    fn formatRows(allocator: std.mem.Allocator, rows: &[]&[]&[]u8): ![]u8;
    fn formatBody(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;
    fn format(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;
}

export fn dsvFormat(delimiter: u8): DsvFormat;
export fn csvParse(allocator: std.mem.Allocator, text: &[]u8): !DsvTable;
export fn csvParseRows(allocator: std.mem.Allocator, text: &[]u8): !DsvRows;
export fn csvFormat(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;
export fn csvFormatBody(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;
export fn csvFormatRows(allocator: std.mem.Allocator, rows: &[]&[]&[]u8): ![]u8;
export fn csvFormatRow(allocator: std.mem.Allocator, row: &[]&[]u8): ![]u8;
export fn csvFormatValue(allocator: std.mem.Allocator, value: (&[]u8)?): ![]u8;
export fn tsvParse(allocator: std.mem.Allocator, text: &[]u8): !DsvTable;
export fn tsvParseRows(allocator: std.mem.Allocator, text: &[]u8): !DsvRows;
export fn tsvFormat(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;
export fn tsvFormatBody(allocator: std.mem.Allocator, rows: &[]DsvRow, columns: (&[]&[]u8)?): ![]u8;
export fn tsvFormatRows(allocator: std.mem.Allocator, rows: &[]&[]&[]u8): ![]u8;
export fn tsvFormatRow(allocator: std.mem.Allocator, row: &[]&[]u8): ![]u8;
export fn tsvFormatValue(allocator: std.mem.Allocator, value: (&[]u8)?): ![]u8;
export fn parseDigits(s: &[]u8): i32?;
export fn parseIsoDate(s: &[]u8): IsoDate?;
export fn autoTypeValue(raw: &[]u8): AutoValue;
export class AutoField {
    key: &[]u8,
    value: AutoValue,
}

export fn autoType(allocator: std.mem.Allocator, row: DsvRow): ![]AutoField;
