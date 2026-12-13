// cap/test/testPkgJiffTzdb.cp — Comprehensive tests for jiff-tzdb package
import { test, expect } from "cap:test";
import {
    VERSION,
    TZNAME_COUNT,
    TZNAME_TO_OFFSET,
    Ordering,
    TimeZoneEntry,
    TimeZoneNameIter,
    get,
    available,
    contains,
    count,
    cmpIgnoreAsciiCase,
} from "jiff-tzdb";

test("jiff-tzdb: version and bundled count", () => {
    expect(VERSION == "2026f").toBe(true);
    expect(count() == TZNAME_COUNT).toBe(true);
    expect(count() > 590).toBe(true);
});

test("jiff-tzdb: case-insensitive lookup and TZif magic header", () => {
    const ny1 = get("America/New_York");
    expect(ny1 != null).toBe(true);
    if (entry := ny1) {
        expect(entry.name == "America/New_York").toBe(true);
        expect(entry.data.len >= 44).toBe(true);
        expect(entry.data[0] == 84 && entry.data[1] == 90 && entry.data[2] == 105 && entry.data[3] == 102).toBe(true);
    }

    const ny2 = get("america/new_york");
    expect(ny2 != null).toBe(true);
    if (entry := ny2) {
        expect(entry.name == "America/New_York").toBe(true);
        expect(entry.data.len >= 44).toBe(true);
    }

    const tokyo = get("ASIA/TOKYO");
    expect(tokyo != null).toBe(true);
    if (entry := tokyo) {
        expect(entry.name == "Asia/Tokyo").toBe(true);
        expect(entry.data[0] == 84 && entry.data[1] == 90 && entry.data[2] == 105 && entry.data[3] == 102).toBe(true);
    }

    expect(get("America/NewYork") == null).toBe(true);
    expect(contains("UTC")).toBe(true);
    expect(contains("utc")).toBe(true);
    expect(contains("Mars/Olympus_Mons")).toBe(false);
});

test("jiff-tzdb: available iterator and sorted case-insensitive invariant", () => {
    let it = available();
    let seen: usize = 0;
    let has_utc = false;
    while (name := it.next()) {
        seen += 1;
        if (name == "UTC") {
            has_utc = true;
        }
    }
    expect(seen == count()).toBe(true);
    expect(has_utc).toBe(true);

    // Regression test from upstream: TZNAME_TO_OFFSET strictly sorted ASCII case-insensitively
    let i: usize = 0;
    while (i + 1 < TZNAME_COUNT) {
        const ord = cmpIgnoreAsciiCase(TZNAME_TO_OFFSET[i].name, TZNAME_TO_OFFSET[i + 1].name);
        expect(ord == Ordering.Less).toBe(true);
        i += 1;
    }
});
