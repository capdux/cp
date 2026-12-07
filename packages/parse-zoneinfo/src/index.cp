// Source: crates.io/parse-zoneinfo@0.5.0 (https://github.com/chronotope/chrono-tz, MIT) | Upstream LOC: 2354 -> CP LOC: 2150 (91.3%)
//
// Pure CP parser for IANA tzdata zoneinfo text files (`africa`, `europe`,
// `northamerica`, `asia`, etc.), table builder, hierarchical area/location
// structure extractor, and UTC transition calculator.

export {
    LineError,
    lineErrorMessage,
    isLeap,
    Year,
    Month,
    Weekday,
    ConcreteDay,
    WeekdayDay,
    DaySpec,
    HoursMinutesVal,
    HoursMinutesSecondsVal,
    TimeSpec,
    TimeType,
    TimeSpecAndType,
    UntilMonthVal,
    UntilDayVal,
    UntilTimeVal,
    ChangeTime,
    ymdHmsToTimestamp,
    LineSaving,
    LineZoneInfo,
    Rule,
    Zone,
    Link,
    Line,
    LineParser,
} from "./line.cp";

export {
    TableError,
    tableErrorMessage,
    RuleInfo,
    Saving,
    AlternateFormat,
    Format,
    ZoneInfo,
    Table,
    TableBuilder,
    parseZoneinfoText,
} from "./table.cp";

export {
    Child,
    TableStructureEntry,
    TableStructure,
    computeStructure,
} from "./structure.cp";

export {
    FixedTimespan,
    Transition,
    FixedTimespanSet,
    computeTimespans,
    optimise,
} from "./transitions.cp";

/// Standard IANA tzdata source files shipped in the tz database.
export const FILES: [9][]const u8 = [
    "africa",
    "antarctica",
    "asia",
    "australasia",
    "backward",
    "etcetera",
    "europe",
    "northamerica",
    "southamerica",
];
