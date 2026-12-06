// keywords.cp — SQL reserved keyword tables and case-insensitive multi-word matchers
// 1:1 port of keyword sets from `crates.io/sqlformat@0.5.1/src/tokenizer.rs`.

const std = @import("std");

/// Returns true if byte `b` is ASCII whitespace.
pub fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0b || b == 0x0c;
}

/// Returns true if byte `b` is an ASCII alphanumeric character.
pub fn isAsciiAlnum(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9');
}

/// Returns true if byte `b` is an ASCII digit.
pub fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

/// Returns true if byte `b` is a valid SQL word character (alphanumeric, `_`, or non-ASCII UTF-8 byte).
pub fn isWordByte(b: u8): bool {
    return isAsciiAlnum(b) || b == '_' || b >= 0x80;
}

/// Convert an ASCII byte to uppercase.
pub fn toAsciiUpper(b: u8): u8 {
    if (b >= 'a' && b <= 'z') { return b - 32; }
    return b;
}

/// Convert an ASCII byte to lowercase.
pub fn toAsciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') { return b + 32; }
    return b;
}

/// Case-insensitive ASCII string equality.
pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let mut_i: usize = 0;
    while (mut_i < a.len) {
        if (toAsciiUpper(a[mut_i]) != toAsciiUpper(b[mut_i])) { return false; }
        mut_i += 1;
    }
    return true;
}

/// Case-insensitive prefix check.
pub fn startsWithIgnoreAsciiCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) { return false; }
    return eqIgnoreAsciiCase(haystack[0..prefix.len], prefix);
}

/// Match a multi-word uppercase keyword pattern (where spaces in `pattern` match 1+ whitespace
/// bytes in `input`) followed by a word boundary (EOF or non-word byte).
/// Returns the byte length matched in `input`, or `null` if no match.
pub fn matchKeywordPattern(input: []const u8, pattern: []const u8): usize? {
    let mut_in_idx: usize = 0;
    let mut_pat_idx: usize = 0;

    while (mut_pat_idx < pattern.len) {
        const pc = pattern[mut_pat_idx];
        if (pc == ' ') {
            if (mut_in_idx >= input.len || !isAsciiSpace(input[mut_in_idx])) {
                return null;
            }
            while (mut_in_idx < input.len && isAsciiSpace(input[mut_in_idx])) {
                mut_in_idx += 1;
            }
            mut_pat_idx += 1;
        } else {
            if (mut_in_idx >= input.len) { return null; }
            if (toAsciiUpper(input[mut_in_idx]) != pc) { return null; }
            mut_in_idx += 1;
            mut_pat_idx += 1;
        }
    }

    // Word boundary check (`end_of_word`): next byte must be EOF or not a word character.
    if (mut_in_idx < input.len && isWordByte(input[mut_in_idx])) {
        return null;
    }
    return mut_in_idx;
}

/// Match any pattern from `patterns` in order (longest / highest priority first).
/// Returns the matched byte length in `input`, or `null`.
pub fn matchFirstKeyword(input: []const u8, patterns: []const []const u8): usize? {
    let mut_i: usize = 0;
    while (mut_i < patterns.len) {
        if (matched := matchKeywordPattern(input, patterns[mut_i])) {
            return matched;
        }
        mut_i += 1;
    }
    return null;
}

/// Top-level reserved SQL keywords (longest prefixes ordered before shorter ones).
pub const TOP_LEVEL_KEYWORDS: []const []const u8 = &.{
    "AFTER",
    "ALTER AGGREGATE",
    "ALTER FUNCTION",
    "ALTER LANGUAGE",
    "ALTER PROCEDURE",
    "ALTER RULE",
    "ALTER TRIGGER",
    "ALTER VIEW",
    "ALTER TABLE",
    "ALTER INDEX",
    "CREATE OR REPLACE AGGREGATE",
    "CREATE OR REPLACE FUNCTION",
    "CREATE OR REPLACE LANGUAGE",
    "CREATE OR REPLACE PROCEDURE",
    "CREATE OR REPLACE RULE",
    "CREATE OR REPLACE TRIGGER",
    "CREATE OR REPLACE VIEW",
    "CREATE AGGREGATE",
    "CREATE FUNCTION",
    "CREATE LANGUAGE",
    "CREATE PROCEDURE",
    "CREATE RULE",
    "CREATE TRIGGER",
    "CREATE VIEW",
    "CREATE UNIQUE INDEX",
    "CREATE INDEX",
    "CREATE UNLOGGED TABLE",
    "CREATE GLOBAL TEMPORARY TABLE",
    "CREATE GLOBAL TEMP TABLE",
    "CREATE GLOBAL TABLE",
    "CREATE LOCAL TEMPORARY TABLE",
    "CREATE LOCAL TEMP TABLE",
    "CREATE LOCAL TABLE",
    "CREATE TABLE",
    "DELETE FROM",
    "DROP AGGREGATE IF EXISTS",
    "DROP FUNCTION IF EXISTS",
    "DROP LANGUAGE IF EXISTS",
    "DROP PROCEDURE IF EXISTS",
    "DROP RULE IF EXISTS",
    "DROP TRIGGER IF EXISTS",
    "DROP VIEW IF EXISTS",
    "DROP TABLE IF EXISTS",
    "DROP INDEX IF EXISTS",
    "DROP AGGREGATE",
    "DROP FUNCTION",
    "DROP LANGUAGE",
    "DROP PROCEDURE",
    "DROP RULE",
    "DROP TRIGGER",
    "DROP VIEW",
    "DROP TABLE",
    "DROP INDEX",
    "EXCEPT",
    "FETCH FIRST",
    "FROM",
    "FOR NO KEY UPDATE",
    "FOR KEY SHARE",
    "FOR UPDATE",
    "FOR SHARE",
    "GROUP BY",
    "GO",
    "HAVING",
    "INSERT INTO",
    "INSERT",
    "LIMIT",
    "MODIFY",
    "MERGE INTO",
    "ORDER BY",
    "ON CONFLICT",
    "PARTITION BY",
    "RETURNING",
    "SELECT DISTINCT",
    "SELECT ALL",
    "SELECT",
    "SET CURRENT SCHEMA",
    "SET SCHEMA",
    "SET",
    "UPDATE",
    "USING",
    "VALUES",
    "WHERE",
    "WINDOW",
};

/// Standard, warehouse, and special SQL JOIN keywords.
pub const JOIN_KEYWORDS: []const []const u8 = &.{
    "LEFT OUTER JOIN",
    "RIGHT OUTER JOIN",
    "FULL OUTER JOIN",
    "INNER ANY JOIN",
    "LEFT ANY JOIN",
    "RIGHT ANY JOIN",
    "LEFT SEMI JOIN",
    "RIGHT SEMI JOIN",
    "LEFT ANTI JOIN",
    "RIGHT ANTI JOIN",
    "LEFT ASOF JOIN",
    "GLOBAL INNER JOIN",
    "GLOBAL LEFT JOIN",
    "GLOBAL RIGHT JOIN",
    "GLOBAL FULL JOIN",
    "INNER JOIN",
    "LEFT JOIN",
    "RIGHT JOIN",
    "FULL JOIN",
    "CROSS JOIN",
    "ANY JOIN",
    "SEMI JOIN",
    "ASOF JOIN",
    "PASTE JOIN",
    "JOIN",
};

/// Reserved keywords that force a newline after them.
pub const NEWLINE_AFTER_KEYWORDS: []const []const u8 = &.{
    "DO UPDATE SET",
};

/// Reserved keywords that start on a new line inside a clause.
pub const NEWLINE_RESERVED_KEYWORDS: []const []const u8 = &.{
    "CROSS APPLY",
    "OUTER APPLY",
    "AND",
    "OR",
    "XOR",
    "WHEN",
    "ELSE",
    "ADD",
    "DROP",
    "ALTER",
    "VALIDATE",
    "ENABLE",
    "DISABLE",
};

/// Top-level reserved keywords that do not increase indentation.
pub const TOP_LEVEL_NO_INDENT_KEYWORDS: []const []const u8 = &.{
    "BEGIN",
    "DECLARE",
    "INTERSECT ALL",
    "INTERSECT",
    "MINUS",
    "UNION ALL",
    "UNION",
    "WITH",
    "$$",
};

/// Two-word plain reserved keywords.
pub const PLAIN_RESERVED_TWO_KEYWORDS: []const []const u8 = &.{
    "CHARACTER SET",
    "DO NOTHING",
    "ON CONFLICT",
    "ON CONSTRAINT",
    "ON DELETE",
    "ON UPDATE",
    "DISTINCT FROM",
    "PARTITIONED BY",
};

/// Single-word plain reserved SQL keywords (A..Y, 1:1 from `tokenizer.rs`).
pub const PLAIN_RESERVED_ONE_KEYWORDS: []const []const u8 = &.{
    // A
    "ACCESSIBLE", "ACTION", "AGAINST", "AGGREGATE", "ALGORITHM", "ALL", "ALTER",
    "ANALYSE", "ANALYZE", "AS", "ASC", "AUTOCOMMIT", "AUTO_INCREMENT",
    // B
    "BACKUP", "BETWEEN", "BINLOG", "BOTH",
    // C
    "CASCADE", "CASE", "CHANGE", "CHANGED", "CHARSET", "CHECK", "CHECKSUM",
    "COLLATE", "COLLATION", "COLUMN", "COLUMNS", "COMMENT", "COMMIT", "COMMITTED",
    "COMPRESSED", "CONCURRENT", "CONSTRAINT", "CONTAINS", "CONVERT", "CREATE",
    "CROSS", "CURRENT_TIMESTAMP",
    // D
    "DATABASE", "DATABASES", "DAY", "DAY_HOUR", "DAY_MINUTE", "DAY_SECOND",
    "DEFAULT", "DEFINER", "DELAYED", "DELETE", "DESC", "DESCRIBE", "DETERMINISTIC",
    "DISTINCT", "DISTINCTROW", "DIV", "DO", "DROP", "DUMPFILE", "DUPLICATE", "DYNAMIC",
    // E
    "ELSE", "ENCLOSED", "END", "ENGINE", "ENGINES", "ENGINE_TYPE", "ESCAPE",
    "ESCAPED", "EVENTS", "EXEC", "EXECUTE", "EXISTS", "EXPLAIN", "EXTENDED",
    // F
    "FAST", "FETCH", "FIELDS", "FILE", "FIRST", "FIXED", "FLUSH", "FOR",
    "FORCE", "FOREIGN", "FULL", "FULLTEXT", "FUNCTION",
    // G
    "GLOBAL", "GRANT", "GRANTS", "GROUP_CONCAT",
    // H
    "HEAP", "HIGH_PRIORITY", "HOSTS", "HOUR", "HOUR_MINUTE", "HOUR_SECOND",
    // I
    "IDENTIFIED", "IF", "IFNULL", "IGNORE", "IN", "INDEX", "INDEXES", "INFILE",
    "INSERT", "INSERT_ID", "INSERT_METHOD", "INTERVAL", "INTO", "INVOKER", "IS", "ISOLATION",
    // K
    "KEY", "KEYS", "KILL",
    // L
    "LAST_INSERT_ID", "LEADING", "LEVEL", "LIKE", "LINEAR", "LINES", "LOAD",
    "LOCAL", "LOCK", "LOCKS", "LOGS", "LOW_PRIORITY",
    // M
    "MARIA", "MASTER", "MASTER_CONNECT_RETRY", "MASTER_HOST", "MASTER_LOG_FILE",
    "MATCH", "MAX_CONNECTIONS_PER_HOUR", "MAX_QUERIES_PER_HOUR", "MAX_ROWS",
    "MAX_UPDATES_PER_HOUR", "MAX_USER_CONNECTIONS", "MEDIUM", "MERGE", "MINUTE",
    "MINUTE_SECOND", "MIN_ROWS", "MODE", "MODIFY", "MONTH", "MRG_MYISAM", "MYISAM",
    // N
    "NAMES", "NATURAL", "NOT", "NOW()", "NULL",
    // O
    "OFFSET", "ON", "ONLY", "OPEN", "OPTIMIZE", "OPTION", "OPTIONALLY", "OUTFILE",
    // P
    "PACK_KEYS", "PAGE", "PARTIAL", "PARTITION", "PARTITIONS", "PASSWORD",
    "PRIMARY", "PRIVILEGES", "PROCEDURE", "PROCESS", "PROCESSLIST", "PURGE",
    // Q
    "QUICK",
    // R
    "RAID0", "RAID_CHUNKS", "RAID_CHUNKSIZE", "RAID_TYPE", "RANGE", "READ",
    "READ_ONLY", "READ_WRITE", "REFERENCES", "REGEXP", "RELOAD", "RENAME",
    "REPAIR", "REPEATABLE", "REPLACE", "REPLICATION", "RESET", "RESTORE",
    "RESTRICT", "RETURN", "RETURNS", "REVOKE", "RLIKE", "ROLLBACK", "ROW",
    "ROWS", "ROW_FORMAT",
    // S
    "SECOND", "SECURITY", "SEPARATOR", "SERIALIZABLE", "SESSION", "SHARE",
    "SHOW", "SHUTDOWN", "SLAVE", "SONAME", "SOUNDS", "SQL", "SQL_AUTO_IS_NULL",
    "SQL_BIG_RESULT", "SQL_BIG_SELECTS", "SQL_BIG_TABLES", "SQL_BUFFER_RESULT",
    "SQL_CACHE", "SQL_CALC_FOUND_ROWS", "SQL_LOG_BIN", "SQL_LOG_OFF",
    "SQL_LOG_UPDATE", "SQL_LOW_PRIORITY_UPDATES", "SQL_MAX_JOIN_SIZE",
    "SQL_NO_CACHE", "SQL_QUOTE_SHOW_CREATE", "SQL_SAFE_UPDATES",
    "SQL_SELECT_LIMIT", "SQL_SLAVE_SKIP_COUNTER", "SQL_SMALL_RESULT",
    "SQL_WARNINGS", "START", "STARTING", "STATUS", "STOP", "STORAGE",
    "STRAIGHT_JOIN", "STRING", "STRIPED", "SUPER",
    // T
    "TABLE", "TABLES", "TEMPORARY", "TERMINATED", "THEN", "TO", "TRAILING",
    "TRANSACTIONAL", "TRUE", "TRUNCATE", "TYPE", "TYPES", "TBLPROPERTIES",
    // U
    "UNCOMMITTED", "UNIQUE", "UNLOCK", "UNSIGNED", "USAGE", "USE",
    // V
    "VARIABLES", "VIEW",
    // W
    "WHEN", "WORK", "WRITE",
    // Y
    "YEAR_MONTH",
};
