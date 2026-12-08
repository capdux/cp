// Comprehensive test suite for packages/class-validator (class-validator@0.15.1 pure CP migration).
import {
    Value,
    ObjectEntry,
    DateValue,
    ValidationTypes,
    ValidationOptions,
    ValidatorOptions,
    ValidationArguments,
    ContextEntry,
    ValidatorConstraintInterface,
    ValidationSchema,
    ValidationSchemaProperty,
    ValidationSchemaRule,
    getMetadataStorage,
    resetMetadataStorage,
    registerDecorator,
    ValidationDecoratorOptions,
    ValidatorConstraint,
    ValidationUtils,
    validate,
    validateSchema,
    validateSync,
    registerSchema,
    // Common
    isDefined, equals, notEquals, isEmpty, isNotEmpty, isIn, isNotIn,
    isLatitude, isLongitude, isLatLong,
    IsDefined, IsOptional, Allow, ValidateIf, ValidateNested, Validate,
    Equals, NotEquals, IsEmpty, IsNotEmpty, IsIn, IsNotIn,
    // Typecheckers
    IsNumberOptions, isBoolean, isDate, isString, isNumber, isInt, isArray, isEnum, isObject,
    IsString, IsInt, IsBoolean, IsArray,
    // Number & Date
    isDivisibleBy, isPositive, isNegative, min, max, minDate, maxDate,
    Min, Max, MinDate, MaxDate,
    // Array & Object
    arrayContains, arrayNotContains, arrayNotEmpty, arrayMinSize, arrayMaxSize, arrayUnique,
    IsNotEmptyObjectOptions, isNotEmptyObject, isInstance,
    ArrayMinSize, ArrayUnique, IsNotEmptyObject, IsInstance,
    // String Part 1
    IsDecimalOptions,
    contains, notContains, isAlpha, isAlphanumeric, isAscii,
    isBase32, isBase58, isBase64, isBooleanString, isNumberString,
    isDecimal, isOctal, isHexadecimal, isByteLength, length, minLength, maxLength,
    isLowercase, isUppercase, isFullWidth, isHalfWidth, isVariableWidth,
    isMultibyte, isSurrogatePair, isHexColor, isRgbColor, isHSL, matches,
    MinLength, MaxLength, Matches,
    // String Part 2
    StrongPasswordOptions,
    isFQDN, isEmail, isUrl, isDataURI, isMagnetURI,
    isIP, isPort, isMacAddress, isUUID, isMongoId, isFirebasePushId,
    isJSON, isJWT, isMimeType, isSemVer, isHash,
    isBtcAddress, isEthereumAddress, isISO8601, isDateString,
    isRFC3339, isMilitaryTime, isTimeZone, isStrongPassword,
    IsEmail, IsUUID, IsStrongPassword,
    // String Part 3
    isCreditCard, isCurrency, isIBAN, isBIC, isEAN,
    isISBN, isISIN, isISSN, isISRC,
    isISO31661Alpha2, isISO31661Alpha3, isISO31661Numeric,
    isISO4217CurrencyCode, isISO6391, isLocale,
    isMobilePhone, isPhoneNumber, isPostalCode,
    isPassportNumber, isIdentityCard, isTaxId,
} from "../../packages/class-validator/src/index.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

fn expect(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return err.TestAssertionFailed;
    }
}

fn containsSub(hay: string, needle: string): bool {
    return std.mem.indexOf(u8, hay, needle) != null;
}

fn startsWithHello(val: Value, args: ValidationArguments): bool {
    * = args;
    return val.isString() && val.str_val.len >= 5 && strEq(val.str_val[0..5], "hello");
}

fn startsWithHelloMsg(allocator: std.mem.Allocator, args: ValidationArguments): string ! anyerror {
    * = args;
    return try allocator.dupe(u8, "$property must start with hello");
}

fn onlyIfAdmin(obj: Value, val: Value): bool {
    * = val;
    if (role := obj.getField("role")) {
        return role.isString() && strEq(role.str_val, "admin");
    }
    return false;
}

fn idExtractor(item: Value): Value {
    if (id := item.getField("id")) return id;
    return item;
}

fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    let alloc = arena.allocator();

    // 1. Common validators
    try expect(isDefined(Value.fromInt(0)), "isDefined(0)");
    try expect(!isDefined(Value.nil()), "!isDefined(null)");
    try expect(!isDefined(Value.undef()), "!isDefined(undefined)");
    try expect(equals(Value.fromString("abc"), Value.fromString("abc")), "equals");
    try expect(notEquals(Value.fromInt(1), Value.fromInt(2)), "notEquals");
    try expect(isEmpty(Value.fromString("")), "isEmpty empty string");
    try expect(isEmpty(Value.nil()), "isEmpty null");
    try expect(isNotEmpty(Value.fromString("x")), "isNotEmpty");

    let allowed_vals: [2]Value = [Value.fromString("a"), Value.fromString("b")];
    try expect(isIn(Value.fromString("a"), allowed_vals[0..2]), "isIn");
    try expect(!isIn(Value.fromString("c"), allowed_vals[0..2]), "!isIn");
    try expect(isNotIn(Value.fromString("c"), allowed_vals[0..2]), "isNotIn");

    try expect(isLatitude(Value.fromNumber(37.7749)), "isLatitude num");
    try expect(isLatitude(Value.fromString("-90")), "isLatitude str");
    try expect(!isLatitude(Value.fromNumber(91.0)), "!isLatitude");
    try expect(isLongitude(Value.fromNumber(-122.4194)), "isLongitude");
    try expect(!isLongitude(Value.fromNumber(181.0)), "!isLongitude");
    try expect(isLatLong(Value.fromString("37.7749,-122.4194")), "isLatLong");
    try expect(!isLatLong(Value.fromString("95.0,10.0")), "!isLatLong");

    // 2. Typecheckers, number, date, array, object
    try expect(isBoolean(Value.fromBool(true)), "isBoolean");
    try expect(isString(Value.fromString("hi")), "isString");
    try expect(isNumber(Value.fromNumber(3.14), IsNumberOptions{ maxDecimalPlaces: 2 }), "isNumber 2dp");
    try expect(!isNumber(Value.fromNumber(3.141), IsNumberOptions{ maxDecimalPlaces: 2 }), "!isNumber 3dp");
    try expect(isInt(Value.fromInt(42)), "isInt");
    try expect(!isInt(Value.fromNumber(42.5)), "!isInt");
    try expect(isDivisibleBy(Value.fromInt(12), 4.0), "isDivisibleBy");
    try expect(isPositive(Value.fromNumber(0.1)), "isPositive");
    try expect(isNegative(Value.fromNumber(-0.1)), "isNegative");
    try expect(min(Value.fromInt(10), 10.0), "min");
    try expect(max(Value.fromInt(10), 10.0), "max");

    let d1 = DateValue.fromYmd(2025, 1, 1);
    let d2 = DateValue.fromYmd(2026, 6, 15);
    try expect(isDate(Value.fromDate(d1)), "isDate");
    try expect(minDate(Value.fromDate(d2), d1), "minDate");
    try expect(maxDate(Value.fromDate(d1), d2), "maxDate");

    let arr_items: [3]Value = [Value.fromInt(1), Value.fromInt(2), Value.fromInt(3)];
    let arr_val = Value.fromArray(arr_items[0..3]);
    let req_items: [2]Value = [Value.fromInt(1), Value.fromInt(3)];
    let forb_items: [1]Value = [Value.fromInt(9)];
    try expect(isArray(arr_val), "isArray");
    try expect(isEnum(Value.fromInt(2), arr_items[0..3]), "isEnum");
    try expect(arrayContains(arr_val, req_items[0..2]), "arrayContains");
    try expect(arrayNotContains(arr_val, forb_items[0..1]), "arrayNotContains");
    try expect(arrayNotEmpty(arr_val), "arrayNotEmpty");
    try expect(arrayMinSize(arr_val, 3), "arrayMinSize");
    try expect(arrayMaxSize(arr_val, 3), "arrayMaxSize");
    try expect(arrayUnique(arr_val, null), "arrayUnique");

    let o1_entries: [1]ObjectEntry = [ObjectEntry{ key: "id", value: Value.fromInt(1) }];
    let o2_entries: [1]ObjectEntry = [ObjectEntry{ key: "id", value: Value.fromInt(1) }];
    let dup_objs: [2]Value = [Value.fromObject(o1_entries[0..1]), Value.fromObject(o2_entries[0..1])];
    try expect(!arrayUnique(Value.fromArray(dup_objs[0..2]), idExtractor), "!arrayUnique with idExtractor");
    try expect(isObject(Value.fromObject(o1_entries[0..1])), "isObject");
    try expect(isNotEmptyObject(Value.fromObject(o1_entries[0..1]), IsNotEmptyObjectOptions{}), "isNotEmptyObject");
    try expect(isInstance(Value.fromInstance("User", o1_entries[0..1]), "User"), "isInstance");

    // 3. String validators Part 1
    try expect(contains(Value.fromString("hello world"), "world"), "contains");
    try expect(notContains(Value.fromString("hello world"), "xyz"), "notContains");
    try expect(isAlpha(Value.fromString("Hello")), "isAlpha");
    try expect(isAlphanumeric(Value.fromString("Hello123")), "isAlphanumeric");
    try expect(isAscii(Value.fromString("Hello!123")), "isAscii");
    try expect(isBase32(Value.fromString("JBSWY3DPEBLW64TMMQ======"), false), "isBase32");
    try expect(isBase58(Value.fromString("3mJr7AoUXx2Wqd")), "isBase58");
    try expect(isBase64(Value.fromString("SGVsbG8="), false), "isBase64");
    try expect(isBooleanString(Value.fromString("true")), "isBooleanString");
    try expect(isNumberString(Value.fromString("-123.45"), false), "isNumberString");
    try expect(isDecimal(Value.fromString("12.34"), IsDecimalOptions{ force_decimal: true }), "isDecimal");
    try expect(isOctal(Value.fromString("0o755")), "isOctal");
    try expect(isHexadecimal(Value.fromString("0xDEADBEEF")), "isHexadecimal");
    try expect(isByteLength(Value.fromString("abc"), 2, 4), "isByteLength");
    try expect(length(Value.fromString("hello"), 3, 5), "length");
    try expect(minLength(Value.fromString("hello"), 5), "minLength");
    try expect(maxLength(Value.fromString("hello"), 5), "maxLength");
    try expect(isLowercase(Value.fromString("abc123")), "isLowercase");
    try expect(isUppercase(Value.fromString("ABC123")), "isUppercase");
    try expect(isFullWidth(Value.fromString("你好")), "isFullWidth");
    try expect(isHalfWidth(Value.fromString("abc")), "isHalfWidth");
    try expect(isVariableWidth(Value.fromString("abc你好")), "isVariableWidth");
    try expect(isMultibyte(Value.fromString("café")), "isMultibyte");
    try expect(isSurrogatePair(Value.fromString("😀")), "isSurrogatePair");
    try expect(isHexColor(Value.fromString("#ff00aa")), "isHexColor");
    try expect(isRgbColor(Value.fromString("rgb(255, 0, 128)"), true), "isRgbColor");
    try expect(isHSL(Value.fromString("hsl(120, 50%, 50%)")), "isHSL");
    try expect(matches(Value.fromString("Order-42"), "^order-[0-9]+$", "i"), "matches regex");
    try expect(!matches(Value.fromString("Order-42"), "^order-[0-9]+$", ""), "!matches case sensitive");

    // 4. String validators Part 2
    try expect(isEmail(Value.fromString("alice@example.com")), "isEmail");
    try expect(!isEmail(Value.fromString("not-an-email")), "!isEmail");
    try expect(isFQDN(Value.fromString("api.example.com"), true, false), "isFQDN");
    try expect(isUrl(Value.fromString("https://example.com:8443/path?q=1"), true), "isUrl");
    try expect(isDataURI(Value.fromString("data:text/plain;base64,SGVsbG8=")), "isDataURI");
    try expect(isMagnetURI(Value.fromString("magnet:?xt=urn:btih:1234567890abcdef")), "isMagnetURI");
    try expect(isIP(Value.fromString("192.168.1.1"), 4), "isIPv4");
    try expect(isIP(Value.fromString("2001:db8::1"), 6), "isIPv6");
    try expect(isPort(Value.fromString("8080")), "isPort");
    try expect(isMacAddress(Value.fromString("00:1A:2B:3C:4D:5E"), false), "isMacAddress");
    try expect(isUUID(Value.fromString("550e8400-e29b-41d4-a716-446655440000"), 4), "isUUID v4");
    try expect(isMongoId(Value.fromString("507f1f77bcf86cd799439011")), "isMongoId");
    try expect(isFirebasePushId(Value.fromString("-L9aBcDeFgHiJkLmNoPq")), "isFirebasePushId");
    try expect(isJSON(Value.fromString("{\"a\": [1, true, null]}")), "isJSON");
    try expect(!isJSON(Value.fromString("{invalid}")), "!isJSON");
    try expect(isJWT(Value.fromString("eyJhbGciOiJIUzI1NiJ9.eyJzdWIiOiIxIn0.signature123")), "isJWT");
    try expect(isMimeType(Value.fromString("application/json")), "isMimeType");
    try expect(isSemVer(Value.fromString("1.2.3-alpha.1+build.42")), "isSemVer");
    try expect(isHash(Value.fromString("d41d8cd98f00b204e9800998ecf8427e"), "md5"), "isHash md5");
    try expect(isBtcAddress(Value.fromString("1BoatSLRHtKNngkdXEeobR76b53LETtpyT")), "isBtcAddress");
    try expect(isEthereumAddress(Value.fromString("0x71C7656EC7ab88b098defB751B7401B5f6d8976F")), "isEthereumAddress");
    try expect(isISO8601(Value.fromString("2026-04-08T12:30:00Z"), true), "isISO8601");
    try expect(isDateString(Value.fromString("2026-04-08"), true), "isDateString");
    try expect(isRFC3339(Value.fromString("2026-04-08T12:30:00+08:00")), "isRFC3339");
    try expect(isMilitaryTime(Value.fromString("23:59")), "isMilitaryTime");
    try expect(isTimeZone(Value.fromString("America/New_York")), "isTimeZone");
    try expect(isStrongPassword(Value.fromString("Str0ng!Pass"), StrongPasswordOptions{}), "isStrongPassword");

    // 5. String validators Part 3
    try expect(isCreditCard(Value.fromString("4532-0151-1283-0366")), "isCreditCard Luhn");
    try expect(!isCreditCard(Value.fromString("4532-0151-1283-0367")), "!isCreditCard bad Luhn");
    try expect(isCurrency(Value.fromString("$1,234.56")), "isCurrency");
    try expect(isIBAN(Value.fromString("DE89 3704 0044 0532 0130 00")), "isIBAN");
    try expect(isBIC(Value.fromString("DEUTDEFF500")), "isBIC");
    try expect(isEAN(Value.fromString("4006381333931")), "isEAN");
    try expect(isISBN(Value.fromString("978-0-306-40615-7"), 13), "isISBN-13");
    try expect(isISBN(Value.fromString("0-306-40615-2"), 10), "isISBN-10");
    try expect(isISIN(Value.fromString("US0378331005")), "isISIN");
    try expect(isISSN(Value.fromString("0378-5955"), true), "isISSN");
    try expect(isISRC(Value.fromString("USRC17607839")), "isISRC");
    try expect(isISO31661Alpha2(Value.fromString("US")), "isISO31661Alpha2");
    try expect(isISO31661Alpha3(Value.fromString("USA")), "isISO31661Alpha3");
    try expect(isISO31661Numeric(Value.fromString("840")), "isISO31661Numeric");
    try expect(isISO4217CurrencyCode(Value.fromString("USD")), "isISO4217CurrencyCode");
    try expect(isISO6391(Value.fromString("en")), "isISO6391");
    try expect(isLocale(Value.fromString("en_US")), "isLocale");
    try expect(isMobilePhone(Value.fromString("+1-415-555-2671"), "en-US"), "isMobilePhone");
    try expect(isPhoneNumber(Value.fromString("+86 138 0013 8000"), "CN"), "isPhoneNumber");
    try expect(isPostalCode(Value.fromString("94105"), "US"), "isPostalCode US");
    try expect(isPassportNumber(Value.fromString("123456789"), "US"), "isPassportNumber US");
    try expect(isIdentityCard(Value.fromString("11010519491231002X"), "zh-CN"), "isIdentityCard CN");
    try expect(isTaxId(Value.fromString("123-45-6789"), "en-US"), "isTaxId US");

    // 6. Full MetadataStorage + Decorator + ValidationExecutor + Nested + Groups + Whitelist + Custom Constraint
    resetMetadataStorage(alloc);
    try expect(ValidationTypes.isValid(ValidationTypes.CUSTOM_VALIDATION), "ValidationTypes.isValid");

    // Register decorators for Address & User
    try IsString(alloc, "Address", "city", ValidationOptions{});
    try MinLength(alloc, "Address", "city", 2, ValidationOptions{});

    let ctx_entries: [1]ContextEntry = [ContextEntry{ key: "errorCode", value: Value.fromInt(1001) }];
    try IsEmail(alloc, "User", "email", ValidationOptions{ context: ctx_entries[0..1] });
    try IsInt(alloc, "User", "age", ValidationOptions{});
    try Min(alloc, "User", "age", 18.0, ValidationOptions{});
    try IsOptional(alloc, "User", "nickname", ValidationOptions{});
    try MinLength(alloc, "User", "nickname", 3, ValidationOptions{});
    try ValidateIf(alloc, "User", "adminCode", onlyIfAdmin, ValidationOptions{});
    try MinLength(alloc, "User", "adminCode", 6, ValidationOptions{});
    try ValidateNested(alloc, "User", "address", ValidationOptions{});
    try Allow(alloc, "User", "role", ValidationOptions{});

    // Custom constraint via ValidatorConstraint + Validate
    try ValidatorConstraint(alloc, "startsWithHello", false, startsWithHello, startsWithHelloMsg);
    try Validate(alloc, "User", "greeting", "startsWithHello", [], ValidationOptions{ groups: ["greet"] });

    // Valid User
    let addr_ok: [1]ObjectEntry = [ObjectEntry{ key: "city", value: Value.fromString("San Francisco") }];
    let user_ok_entries: [5]ObjectEntry = [
        ObjectEntry{ key: "email", value: Value.fromString("bob@example.com") },
        ObjectEntry{ key: "age", value: Value.fromInt(25) },
        ObjectEntry{ key: "role", value: Value.fromString("member") },
        ObjectEntry{ key: "adminCode", value: Value.fromString("x") },
        ObjectEntry{ key: "address", value: Value.fromInstance("Address", addr_ok[0..1]) },
    ];
    let ok_errs = try validate(alloc, Value.fromInstance("User", user_ok_entries[0..5]), ValidatorOptions{ strictGroups: true });
    try expect(ok_errs.len == 0, "valid User passes with 0 errors");

    // Invalid User: bad email, underage, nested city too short, extra non-whitelisted prop
    let addr_bad: [1]ObjectEntry = [ObjectEntry{ key: "city", value: Value.fromString("A") }];
    let user_bad_entries: [5]ObjectEntry = [
        ObjectEntry{ key: "email", value: Value.fromString("bad") },
        ObjectEntry{ key: "age", value: Value.fromInt(12) },
        ObjectEntry{ key: "role", value: Value.fromString("admin") },
        ObjectEntry{ key: "address", value: Value.fromInstance("Address", addr_bad[0..1]) },
        ObjectEntry{ key: "rogue", value: Value.fromString("oops") },
    ];
    let bad_errs = try validateSync(
        alloc,
        Value.fromInstance("User", user_bad_entries[0..5]),
        ValidatorOptions{ whitelist: true, forbidNonWhitelisted: true },
    );
    try expect(bad_errs.len >= 4, "invalid User produces email, age, adminCode, address, rogue errors");

    let found_email_ctx = false;
    let found_nested = false;
    for (e of bad_errs) {
        if (strEq(e.property, "email")) {
            try expect(e.hasConstraint("isEmail"), "email has isEmail constraint");
            if (err_ctx := e.getContext("isEmail")) {
                found_email_ctx = err_ctx.len == 1 && strEq(err_ctx[0].key, "errorCode");
            }
            let rendered = try e.toString(alloc, false, false, "", true);
            try expect(containsSub(rendered, "email must be an email"), "ValidationError.toString message");
        }
        if (strEq(e.property, "address")) {
            found_nested = e.children.len == 1 && strEq(e.children[0].property, "city");
        }
    }
    try expect(found_email_ctx, "error context preserved");
    try expect(found_nested, "nested child error reported");

    // Group validation ("greet")
    let greet_entries: [1]ObjectEntry = [ObjectEntry{ key: "greeting", value: Value.fromString("bye") }];
    let greet_errs = try validate(alloc, Value.fromInstance("User", greet_entries[0..1]), ValidatorOptions{ groups: ["greet"] });
    try expect(greet_errs.len == 1 && greet_errs[0].hasConstraint("startsWithHello"), "group custom constraint");

    // ValidationSchema registration & validation
    let schema_rules: [1]ValidationSchemaRule = [ValidationSchemaRule{ type_name: "isEmail" }];
    let schema_props: [1]ValidationSchemaProperty = [ValidationSchemaProperty{ property: "contact", rules: schema_rules[0..1] }];
    try registerSchema(alloc, ValidationSchema{ name: "ContactSchema", properties: schema_props[0..1] });
    let contact_entries: [1]ObjectEntry = [ObjectEntry{ key: "contact", value: Value.fromString("nope") }];
    let schema_errs = try validateSchema(alloc, "ContactSchema", Value.fromObject(contact_entries[0..1]), ValidatorOptions{});
    try expect(schema_errs.len == 1 && schema_errs[0].hasConstraint("isEmail"), "schema validation");

    std.debug.print("ALL class-validator tests PASSED!\n", .{});
}
