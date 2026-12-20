// MIT License
//
// Copyright (c) 2021 Kai Zhu
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

/*
sh one-liner:
npm_config_mode_test_save=1 npm run test && git diff
sh jslint_ci.sh shCiBuildWasm
sh jslint_ci.sh shSqlmathUpdate
*/

/*jslint beta, bitwise, name, node*/
/*global FinalizationRegistry*/
"use strict";
// REVIEWED 2026-12-20 [owner]: LEAVE AS IS - the top-level import adds ~21 ms
// to each nodejs import (8 -> 29 ms), the npm package +1.48 MB incl. unused
// codemirror, and shRollupFetch pins no upstream hash.
import {XLSX} from "./asset_sqlmath_external_rollup.mjs";


const JSBATON_ARGC = 8; //jslint-ignore-line
const JSBATON_OFFSET_ALL = 512;
const JSBATON_OFFSET_ARGV = 128;
const JSBATON_OFFSET_BUFV = 192;
const JSBATON_OFFSET_FUNCNAME = 8;
const JS_MAX_SAFE_INTEGER = 0x1f_ffff_ffff_ffff;
const JS_MIN_SAFE_INTEGER = -0x1f_ffff_ffff_ffff;
const SIZEOF_BLOB_MAX = 1_000_000_000;
const SIZEOF_FUNCNAME = 16;
const SQLITE_DATATYPE_BLOB = 0x04;
const SQLITE_DATATYPE_EXTERNALBUFFER = 0x71;
const SQLITE_DATATYPE_FLOAT = 0x02;
const SQLITE_DATATYPE_INTEGER = 0x01;
const SQLITE_DATATYPE_INTEGER_0 = 0x00;
const SQLITE_DATATYPE_INTEGER_1 = 0x21;
const SQLITE_DATATYPE_NULL = 0x05;
const SQLITE_DATATYPE_TEXT = 0x03;
const SQLITE_DATATYPE_TEXT_0 = 0x13;
const SQLITE_RESPONSETYPE_LASTVALUE = 2;

const FILENAME_DBTMP = "/tmp/__dbtmp1"; //jslint-ignore-line

const LGBM_PREDICT_NORMAL = 0;  /* Normal prediction w/ transform (if needed)*/
const SQLITE_OPEN_CREATE = 0x00000004;          /* Ok for sqlite3_open_v2() */
const SQLITE_OPEN_READWRITE = 0x00000002;       /* Ok for sqlite3_open_v2() */
const SQLITE_OPEN_URI = 0x00000040;             /* Ok for sqlite3_open_v2() */

const DB_EXEC_PROFILE_DICT = {}; //jslint-ignore-line
const DB_STATE = {};
const version = "v2026.12.30";
let DB_EXEC_PROFILE_MODE;
let IS_BROWSER;
let SQLMATH_EXE;
let SQLMATH_NODE;
let cModule;
let cModulePath;
let consoleError = console.error;
let dbFinalizationRegistry;
let moduleChildProcessSpawn;
let moduleFs;
let modulePath;
let {
    npm_config_mode_debug,
    npm_config_mode_setup,
    npm_config_mode_test
} = typeof process === "object" && process.env;
let sqlMessageDict = {}; // dict of web-worker-callbacks
let sqlMessageId = 0;
let sqlWorker;

async function assertErrorThrownAsync(asyncFunc, regexp) {

// This function will assert calling <asyncFunc> throws an error.

    let err;
    try {
        await asyncFunc();
    } catch (errCaught) {
        err = errCaught;
    }
    assertOrThrow(err, "No error thrown.");
    assertOrThrow(
        !regexp || new RegExp(regexp).test(err.message),
        err
    );
}

function assertInt64(val) {
    // This function will assert <val> is within range of c99-signed-long-long.
    val = BigInt(val);
    if (!(
        -9_223_372_036_854_775_808n <= val && val <= 9_223_372_036_854_775_807n
    )) {
        throw new Error(
            `integer ${val} outside signed-64-bit inclusive-range` +
            " -9,223,372,036,854,775,808 to 9,223,372,036,854,775,807"
        );
    }
}

function assertJsonEqual(aa, bb, message) {

// This function will assert JSON.stringify(<aa>) === JSON.stringify(<bb>).

    aa = JSON.stringify(objectDeepCopyWithKeysSorted(aa), undefined, 1);
    bb = JSON.stringify(objectDeepCopyWithKeysSorted(bb), undefined, 1);
    if (aa !== bb) {
        throw new Error(
            "\n" + aa + "\n!==\n" + bb +
            (
                typeof message === "string"
                ? " - " + message
                : message
                ? " - " + JSON.stringify(message)
                : ""
            )
        );
    }
}

function assertOrThrow(condition, message) {

// This function will throw <message> if <condition> is falsy.

    if (!condition) {
        throw (
            (!message || typeof message === "string")
            ? new Error(String(message).slice(0, 2048))
            : message
        );
    }
}

async function childProcessSpawn2(command, args, {
    modeDebug
}) {

// This function will run child_process.spawn as a promise, with stdout and
// stderr inherited, and throw on a nonzero exitCode.
// r2 2026-12-18: the assert moved here; configure's caller dropped it.
// REVIEWED 2026-12-18 r1: modeCapture, its pipes and the reject-on-exitCode
// arm cut; no caller read stdout or stderr, and ciBuildExt's assert on the
// build exitCode was unreachable while a nonzero exit rejected first.

    let exitCode;
    if (modeDebug) {
        consoleError(
            `childProcessSpawn2 - ${command} ${JSON.stringify(args)}`
        );
    }
    exitCode = await new Promise(function (resolve) {
        moduleChildProcessSpawn(command, args, {
            stdio: ["ignore", 1, 2]
        // error - a failed spawn rejects by the assert below, not uncaught
        }).on("error", resolve).on("exit", resolve);
    });
    assertOrThrow(
        // === 0 - a signal-killed child exits with code null
        exitCode === 0,
        `childProcessSpawn2 - ${command} exitCode=${exitCode}`
    );
}

async function ciBuildExt() {

// This function will build sqlmath from c.

    let binNodegyp;
    binNodegyp = modulePath.resolve(
        modulePath.dirname(process.execPath),
        "node_modules/npm/node_modules/node-gyp/bin/node-gyp.js"
    ).replace("/bin/node_modules/", "/lib/node_modules/");
    if (!await fsExistsUnlessTest(cModulePath)) {
        await ciBuildExt1NodejsConfigure({
            binNodegyp
        });
    }
    consoleError(
        `ciBuildExt2Nodejs - linking lib ${modulePath.resolve(cModulePath)}`
    );
    await childProcessSpawn2(
        "sh",
        [
            "-c",
            (`
(set -e
    # rebuild binding
    node "${binNodegyp}" build --release
    # node "${binNodegyp}" build --release --loglevel=verbose
    mv build/Release/binding.node "${cModulePath}"
    mv build/Release/shell "${SQLMATH_EXE}"
)
            `)
        ],
        {modeDebug: npm_config_mode_debug}
    );
}

async function ciBuildExt1NodejsConfigure({
    binNodegyp
}) {

// This function will setup posix/win32 env for building c-extension.

    const cflagWallList = ["-Wall", "-Werror", "-Wextra"];
    const cflagWnoList = ["-Werror", "-Wno-all", "-Wno-extra"];
    consoleError(`ciBuildExt1Nodejs - configure binding.gyp`);
    await fsWriteFileUnlessTest("binding.gyp", JSON.stringify({
        "target_defaults": {
            "cflags": cflagWallList,
// https://github.com/nodejs/node-gyp/blob/v10.3.1/gyp/pylib/gyp/MSVSSettings.py
// Node 26 win is clang-cl built - drop its lto and pgo flags msvc warns on.
            "msvs_settings": {
                "VCCLCompilerTool": {
                    "AdditionalOptions/": [["exclude", "^[-/]f(lto|prof)"]],
                    "WarnAsError": "true",
                    "WarningLevel": 4
                },
                "VCLibrarianTool": {
                    "AdditionalOptions/": [["exclude", "^[-/]f(lto|prof)"]]
                },
                "VCLinkerTool": {
                    "AdditionalOptions/": [["exclude", "^[-/]f(lto|prof)"]]
                }
            },
            "xcode_settings": {
                "OTHER_CFLAGS": cflagWallList
            }
        },
        "targets": [
            {
                "cflags": cflagWnoList,
                "defines": [
                    "SRC_SQLITE_BASE_C2"
                ],
                "msvs_settings": {
                    "VCCLCompilerTool": {
                        "WarnAsError": "true",
                        "WarningLevel": 2
                    }
                },
                "sources": [
                    "sqlmath_external_sqlite.c"
                ],
                "target_name": "SRC_SQLITE_BASE",
                "type": "static_library",
                "xcode_settings": {
                    "OTHER_CFLAGS": cflagWnoList
                }
            },
            {
                "defines": [
                    "SRC_SQLMATH_BASE_C2"
                ],
                "dependencies": [
                    "SRC_SQLITE_BASE"
                ],
                "sources": [
                    "sqlmath_base.c"
                ],
                "target_name": "SRC_SQLMATH_BASE",
                "type": "static_library"
            },
            {
                "defines": [
                    "SRC_SQLMATH_NODEJS_C2"
                ],
                "dependencies": [
                    "SRC_SQLMATH_BASE"
                ],
                "sources": [
                    "sqlmath_base.c"
                ],
                "target_name": "binding"
            },
            {
                "conditions": [
                    [
                        "OS==\"win\"",
// Win shell links vcpkg zlib, never node.lib - node.exe's zlib exports are
// delay-loaded, so a shell run outside node failed 0xC06D007F on any zlib call.
                        {
                            "libraries": [
                                (
                                    "<(module_root_dir)/zlib.v1.3.1.vcpkg" +
                                    ".x64-windows-static.lib"
                                )
                            ],
                            "libraries!": [
                                "-l\"<(node_lib_file)\""
                            ],
                            "win_delay_load_hook": "false"
                        },
                        {
                            "libraries": [
                                "-lz"
                            ]
                        }
                    ]
                ],
                "defines": [
                    "SRC_SQLITE_SHELL_C2"
                ],
                "dependencies": [
                    "SRC_SQLMATH_BASE"
                ],
                "sources": [
                    "sqlmath_external_sqlite.c"
                ],
                "target_name": "shell",
                "type": "executable"
            }
        ]
    }, undefined, 4) + "\n");
    await childProcessSpawn2(
        "sh",
        [
            "-c",
            (`
(set -e
    # node "${binNodegyp}" clean
    node "${binNodegyp}" configure
)
            `)
        ],
        {modeDebug: npm_config_mode_debug}
    );
}

function csvFromListofList({
    colList,
    mode,
    rowList
}) {
// This function will convert json <rowList> with given <colList> to text
// in <mode> csv (default; an unknown mode too), json, tsv - or xlsx bytes.
// Owner rulings 2026-12-20: sync; no sql mode; tsv starts with a BOM, as
// Excel reads utf-8 only then, csv stays byte-identical without one; xlsx
// sheet "Sheet1". LEAVE AS IS: csv and tsv formula-injection (xlsx cells are
// type s); xlsx throws on a cell over 32767 chars, writes past Excel's
// 1048576 rows.
// REVIEWED 2026-12-20 squash, LEAVE AS IS: a round trip drops a NULL row of a
// 1-column tsv and an all-NULL xlsx row, and trailing NULL cells shorten an
// xlsx row. The importers skip blank lines and blank rows, by ruling.
    switch (mode) {
    // objects - byte-identical to the browser's old dbtableSaveJson
    case "json":
        return JSON.stringify(rowList.map(function (row) {
            return Object.fromEntries(colList.map(function (key, ii) {
                return [key, row[ii]];
            }));
        }));
    // NULL -> empty cell; a tab or line break in a cell becomes " "
    case "tsv":
        return "\ufeff" + [colList, ...rowList].map(function (row) {
            return row.map(function (val) {
                return String(val ?? "").replace((/[\t\n\r]/g), " ");
            }).join("\t");
        }).join("\r\n") + "\r\n";
    // Uint8Array - fs.writeFile and Blob take it; dense halves time and heap;
    // always compress [owner 2026-12-20] - 300k rows 50.5 -> 17.1 MB, and
    // faster, 5.0 -> 2.1 s (sheetjs default stores uncompressed)
    case "xlsx":
        // book_new(sheet) names it "Sheet1" [squash review 2026-12-20]
        return new Uint8Array(XLSX.write(XLSX.utils.book_new(
            XLSX.utils.aoa_to_sheet([
                colList, ...rowList
            ], {
                dense: true
            })
        ), {
            bookType: "xlsx",
            compression: true,
            type: "array"
        }));
    }
// r2 2026-12-18: per-cell quoting; the json-text replace chain leaked
// escapes such as tab as literal "\t".
// NULL -> empty cell, "" -> quoted, as sqlite3 -csv and postgres COPY
// [owner 2026-12-18]; join() writes undefined as "".
    return [colList, ...rowList].map(function (row) {
        return row.map(function (val) {
            return (
                typeof val === "string"
                ? "\"" + val.replace((
                    /\r\n|\r|\n/g
                ), " ").replaceAll("\"", "\"\"") + "\""
                : JSON.stringify(val ?? undefined)
            );
        }).join(",");
    }).join("\r\n") + "\r\n";
}

function csvToListofList({
    csv,
    headerMissing,
    mode
}) {
// This function will convert <csv> - text, or xlsx bytes - in <mode> csv
// (default), json, tsv or xlsx to json list-of-list, header row first; a
// json dict gets a rowid column. Moved from dbTableImportAsync 2026-12-20
// [owner]. A leading BOM is dropped (csv, tsv).
// xlsx: <csv> is bytes (Buffer, ArrayBuffer); also reads xls, xlsb, ods.
// Owner rulings 2026-12-19/20, as pandas does unless noted: first sheet by
// position, its own range; stored values, formulas their cached value, merged
// cells top-left only; blanks NULL (csv gives ""); blank rows skipped; dates
// ISO text, a time-only cell its time; booleans 1, 0.
// REVIEWED 2026-12-20, LEAVE AS IS: no sheet arg (pandas has sheet_name);
// cells wider than the header drop, as csv (pandas adds Unnamed); a 1904-system
// time-only cell keeps 1904-01-01; a formula with no cached value is NULL; no
// dense mode; the browser parses on the main thread; a first chart sheet gives
// an empty table. REVIEWED 2026-12-20 squash: a date-formatted number past
// year 9999 garbles or throws; [h]:mm elapsed over 24 h reads as a 1900 date;
// serial 60, Excel's 1900-02-29, is sheetjs's per format; 23:59:59.9 rounds
// to 1900-01-01.
//
// https://tools.ietf.org/html/rfc4180#section-2
// Definition of the CSV Format
// While there are various specifications and implementations for the
// CSV format (for ex. [4], [5], [6] and [7]), there is no formal
// specification in existence, which allows for a wide variety of
// interpretations of CSV files.  This section documents the format that
// seems to be followed by most implementations:
//
// 1.  Each record is located on a separate line, delimited by a line
//     break (CRLF).  For example:
//     aaa,bbb,ccc CRLF
//     zzz,yyy,xxx CRLF
//
// 2.  The last record in the file may or may not have an ending line
//     break.  For example:
//     aaa,bbb,ccc CRLF
//     zzz,yyy,xxx
//
// 3.  There maybe an optional header line appearing as the first line
//     of the file with the same format as normal record lines.  This
//     header will contain names corresponding to the fields in the file
//     and should contain the same number of fields as the records in
//     the rest of the file (the presence or absence of the header line
//     should be indicated via the optional "header" parameter of this
//     MIME type).  For example:
//     field_name,field_name,field_name CRLF
//     aaa,bbb,ccc CRLF
//     zzz,yyy,xxx CRLF
//
// 4.  Within the header and each record, there may be one or more
//     fields, separated by commas.  Each line should contain the same
//     number of fields throughout the file.  Spaces are considered part
//     of a field and should not be ignored.  The last field in the
//     record must not be followed by a comma.  For example:
//     aaa,bbb,ccc
//
// 5.  Each field may or may not be enclosed in double quotes (however
//     some programs, such as Microsoft Excel, do not use double quotes
//     at all).  If fields are not enclosed with double quotes, then
//     double quotes may not appear inside the fields.  For example:
//     "aaa","bbb","ccc" CRLF
//     zzz,yyy,xxx
//
// 6.  Fields containing line breaks (CRLF), double quotes, and commas
//     should be enclosed in double-quotes.  For example:
//     "aaa","b CRLF
//     bb","ccc" CRLF
//     zzz,yyy,xxx
//
// 7.  If double-quotes are used to enclose fields, then a double-quote
//     appearing inside a field must be escaped by preceding it with
//     another double quote.  For example:
//     "aaa","b""bb","ccc"
    let colList;
    let match;
    let quote;
    let rgx;
    let row;
    let rowList;
    let rowidList;
    let val;
    switch (mode) {
    case "json":
        rowList = JSON.parse(csv);
        break;
    case "tsv":
        rowList = [];
        // [^\n\r] - . also splits at U+2028, unlike python [r4 2026-12-18]
        // no trimEnd - it cut the last row's empty cells [r7 2026-12-18]
        csv.replace((/^\ufeff/), "").replace((/[^\n\r]+/g), function (line) {
            rowList.push(line.split("\t"));
        });
        break;
    case "xlsx":
        csv = new Uint8Array(csv);
        // zip (xlsx, xlsb, ods) or cfb (xls) magic - else csv or json text
        // imports silently as a one-cell sheet [review 2026-12-20]
        assertOrThrow((
            /^(?:80,75,3,4|208,207,17,224)$/
        ).test(csv.slice(0, 4).join()), (
            "csvToListofList - xlsx - not a spreadsheet"
        ));
        csv = XLSX.read(csv, {
            UTC: true,
            cellDates: true
        });
        rowList = XLSX.utils.sheet_to_json(
            csv.Sheets[csv.SheetNames[0]],
            {
                UTC: true,
                blankrows: false,
                header: 1
            }
        ).map(function (row) {
            // row.map keeps holes, so a blank cell stays NULL
            return row.map(function (val) {
                return (
                    // a #NULL! cell is null [review 2026-12-20]
                    Object.prototype.toString.call(val) === "[object Date]"
                    // round - 13:05:07 reads back 13:05:06.999 [2026-12-20]
                    ? new Date(
                        Math.round(val / 1000) * 1000
                    ).toISOString().slice(0, 19).replace("T", " ").replace((
                        // time-only is 1899-12-31 in every format; -30, a
                        // negative serial, stays a date in xlsx and ods, and
                        // xls and xlsb give a number [review 2026-12-20]
                        /^1899-12-31 /
                    ), "").replace((
                        / 00:00:00$/
                    ), "")
                    : val
                );
            });
        });
        break;
    default:
        // normalize "\r\n" to "\n"
        csv = csv.replace((/^\ufeff/), "").trimEnd().replace((
            /\r\n?/gu
        ), "\n") + "\n";
        // s flag - without it . stops at U+2028, and exec skips the text
        // before it [r4 2026-12-18]
        rgx = (
            /(.*?)("|,|\n)/gsu
        );
        rowList = [];
        // reset row
        row = [];
        val = "";
        while (true) {
            match = rgx.exec(csv);
            // csv ends in "\n", so no match leaves row empty unless a quote
            // is open. r1 2026-12-18: was a TypeError on match[1], or a
            // silent [].
            if (!match) {
                assertOrThrow(!quote, "csvToListofList - unterminated quote");
                break;
            }
            // build val; rfc numbers refer to the header above
            val += match[1];
            if (match[2] === "\"") {
                // rfc 5 and 7 - a quote right after a closing quote is literal
                // r2 2026-12-18: was a "" token, dropped outside a quote, so
                // a cell starting with a quote lost it
                val += (
                    (quote === false && !match[1])
                    ? "\""
                    : ""
                );
                quote = !quote;
            } else if (quote) {
                // rfc 6
                val += match[2];
            } else {
                // rfc 4 - delimit val at "," or "\n", the only others matched
                row.push(val);
                val = "";
                quote = undefined;
                if (match[2] === "\n") {
                    // rfc 1 - append row
                    rowList.push(row);
                    row = [];
                }
            }
        }
    }
    if (!(typeof rowList === "object" && rowList)) {
        rowList = [];
    }
    // normalize rowList to list
    if (!Array.isArray(rowList)) {
        rowidList = [];
        rowList = Object.entries(rowList).map(function ([
            key, val
        ]) {
            rowidList.push(key);
            return val;
        });
    }
    // headerMissing
    if (headerMissing && rowList.length > 0 && Array.isArray(rowList[0])) {
        rowList.unshift(Array.from(rowList[0]).map(function (ignore, ii) {
            return String(ii + 1);
        }));
    }
    // normalize rowList[ii] to list
    if (rowList.length === 0) {
        rowList.push([
            "undefined"
        ]);
    }
    if (!Array.isArray(rowList[0])) {
        colList = Array.from(
            new Set(
                rowList.map(function (obj) {
                    return Object.keys(obj);
                }).flat()
            )
        );
        rowList = rowList.map(function (obj) {
            return colList.map(function (key) {
                return obj[key];
            });
        });
        rowList.unshift(colList);
    }
    // preserve rowid
    if (rowidList) {
        // align from the end - a dict of arrays shifted its header row off
        // the front, which offset every rowid by one [r6 2026-12-18]
        rowidList = ["rowid", ...rowidList.slice(1 - rowList.length)];
        rowList.forEach(function (row, ii) {
            row.unshift(rowidList[ii]);
        });
    }
    return rowList;
}

async function dbCallAsync(baton, argList, mode, db) {

// This function will call c-function dbXxx() with given <funcname>
// and return [<baton>, ...argList].

    let errStack;
    let funcname;
    let id;
    let profileObj;
    let profileStart;
    let result;
    let sql;
    let timeElapsed;
    // If argList contains <db>, then mark it as busy.
    if (mode === "modeDbExec" || mode === "modeDbFile") {
        // init db
        db = argList[0];
        assertOrThrow(
            db.busy >= 0,
            `dbCallAsync - invalid db.busy = ${db.busy}`
        );
        assertOrThrow(
            db.ptrBox[0],
            `dbCallAsync - db is closed - ${db.filename}`
        );
        // increment db.busy
        db.busy += 1;
        // init profileObj
        if (DB_EXEC_PROFILE_MODE && mode === "modeDbExec") {
            profileStart = Date.now();
            sql = String(argList[1]);
            // sql-hash - remove comment
            sql = sql.replace((/\s*?--.*?$/gm), "");
            // sql-hash - remove vowel
            sql = sql.replace((/[aeiou]\b/gi), "\u0000$&");
            sql = sql.replace((/([bcdfghjklmnpqrstvwxyz])[aeiou]+/gi), "$1");
            sql = sql.replace((/\u0000([aeiou])\b/gi), "$1");
            // sql-hash - remove underscore
            sql = sql.replace((/_+/g), "");
            // sql-hash - truncate long text
            sql = sql.replace((/(\S{16})\S+/g), "$1");
            // sql-hash - remove whitespace
            sql = sql.replace((/\s+/g), " ");
            sql = sql.trim().slice(0, 256);
            DB_EXEC_PROFILE_DICT[sql] = DB_EXEC_PROFILE_DICT[sql] || {
                busy: 0,
                count: 0,
                sql,
                timeElapsed: 0
            };
            profileObj = DB_EXEC_PROFILE_DICT[sql];
            // increment profileObj.busy
            profileObj.busy += 1;
            profileObj.count += 1;
        }
        try {
            return await dbCallAsync(
                baton,
                [
                    db.ptrBox[0],
                    ...argList.slice(1)
                ],
                undefined,
                db
            );
        } finally {
            // decrement db.busy
            db.busy -= 1;
            // update profileObj
            if (profileObj) {
                // decrement profileObj.busy
                profileObj.busy -= 1;
                if (profileObj.busy === 0) {
                    profileObj.timeElapsed += Date.now() - profileStart;
                }
            }
        }
    }
    // copy argList to avoid side-effect
    argList = [...argList];
    assertOrThrow(
        argList.length <= JSBATON_ARGC,
        `dbCallAsync - argList.length must be at most ${JSBATON_ARGC}`
    );
    // pad argList to length JSBATON_ARGC
    while (argList.length < JSBATON_ARGC) {
        argList.push(0n);
    }
    // serialize js-value to c-value
    argList = argList.map(function (val, argi) {
        val = val ?? 0;
        switch (typeof val) {
        case "bigint":
        case "boolean":
        case "number":
            // check for min/max safe-integer
            assertOrThrow(
                (
                    (
                        JS_MIN_SAFE_INTEGER <= val &&
                        val <= JS_MAX_SAFE_INTEGER
                    ) ||
                    typeof val === "bigint"
                ),
                (
                    "dbCallAsync - " +
                    "non-bigint-integer must be within inclusive-range" +
                    ` ${JS_MIN_SAFE_INTEGER} to ${JS_MAX_SAFE_INTEGER}`
                )
            );
            val = BigInt(val);
            assertInt64(val);
            baton.setBigInt64(JSBATON_OFFSET_ARGV + argi * 8, val, true);
            return val;
        case "string":
            // append null-terminator; c stops at the first
            baton = jsbatonSetValue(baton, argi, val + "\u0000");
            return;
        }
        // a view is not an external buffer, so it throws below
        if (isExternalBuffer(val)) {
            return val;
        }
        throw new Error(`dbCallAsync - invalid arg-type "${typeof val}"`);
    });
    // extract funcname
    funcname = new TextDecoder().decode(
        new DataView(baton.buffer, JSBATON_OFFSET_FUNCNAME, SIZEOF_FUNCNAME)
    ).replace((/\u0000/g), "");
    // preserve stack-trace
    errStack = new Error().stack.replace((/.*$/m), "");
    try {

// Dispatch to nodejs-napi.

        if (!IS_BROWSER) {
            await cModule._jspromiseCreate(baton.buffer, argList, funcname);
            // prepend baton to argList
            return [baton, ...argList];
        }

// Dispatch to web-worker.

        // increment sqlMessageId
        sqlMessageId += 1;
        id = sqlMessageId;
        // postMessage to web-worker
        sqlWorker.postMessage(
            {
                FILENAME_DBTMP,
                JSBATON_OFFSET_ALL,
                JSBATON_OFFSET_BUFV,
                argList,
                baton,
                funcname,
                id
            },
            // transfer arraybuffer without copying
            [baton.buffer, ...argList.filter(isExternalBuffer)]
        );
        // init timeElapsed
        timeElapsed = Date.now();
        // await result from web-worker
        result = await new Promise(function (resolve) {
            sqlMessageDict[id] = resolve;
        });
        // cleanup sqlMessageDict
        delete sqlMessageDict[id];
        // debug slow postMessage
        timeElapsed = Date.now() - timeElapsed;
        if (timeElapsed > 500 || funcname === "testTimeElapsed") {
            consoleError(
                "sqlMessagePost - " +
                JSON.stringify({funcname, timeElapsed}) +
                errStack
            );
        }
        assertOrThrow(!result.errmsg, result.errmsg);
        // prepend baton to argList
        return [result.baton, ...result.argList];
    } catch (err) {
        // debug db.filename
        if (db?.filename2 || db?.filename) {
            err.message += ` (from ${db?.filename2 || db?.filename})`;
        }
        err.stack += errStack;
        assertOrThrow(undefined, err);
    }
}

async function dbCloseAsync(db) {

// This function will close sqlite-database-connection <db>.

    let ptr;
    // prevent segfault - do not close db if actions are pending
    assertOrThrow(
        db.busy === 0,
        `dbCloseAsync - cannot close db with ${db.busy} actions pending`
    );
    ptr = db.ptrBox[0];
    db.ptrBox[0] = 0n;
    await dbCallAsync(
        jsbatonCreate("_dbClose"),
        [
            ptr,
            db.filename
        ]
    );
}

async function dbExecAndReturnLastRow(option) {

// This function will exec <sql> in <db>,
// and return last-row or empty-object.

    let result = await dbExecAsync(option);
    result = result[result.length - 1] || [];
    result = result[result.length - 1] || {};
    return result;
}

async function dbExecAndReturnLastTable(option) {

// This function will exec <sql> in <db>,
// and return last-table or empty-list.

    let result = await dbExecAsync(option);
    result = result[result.length - 1] || [];
    return result;
}

function dbExecAndReturnLastValue(option) {

// This function will exec <sql> in <db>,
// and return last-json-value.

    return dbExecAsync(Object.assign({
        responseType: "lastvalue"
    }, option));
}

async function dbExecAsync({
    bindList = [],
    db,
    modeNoop,
    responseType,
    sql
}) {

// This function will exec <sql> in <db> and return <result>.

    let baton = jsbatonCreate("_dbExec");
    let bindByKey = !Array.isArray(bindList);
    let bufi = [0];
    let referenceList = [];
    let result;
    if (modeNoop) {
        return;
    }
    // one loop - entries of an array are index-ordered and skip holes, as
    // forEach does [r9 2026-12-18]
    Object.entries(bindList).forEach(function ([key, val]) {
        if (bindByKey) {
            baton = jsbatonSetValue(baton, undefined, `:${key}\u0000`);
        }
        baton = jsbatonSetValue(baton, undefined, val, bufi, referenceList);
    });
    [
        baton, ...result
    ] = await dbCallAsync(
        baton,
        [
            // 0. db
            db,
            // 1. sql
            String(sql) + "\n;\nPRAGMA noop",
            // 2. bindList.length
            Object.keys(bindList).length,
            // 3. bindByKey
            bindByKey,
            // 4. responseType
            (
                responseType === "lastvalue"
                ? SQLITE_RESPONSETYPE_LASTVALUE
                : 0
            )
        ],
        "modeDbExec"
    );
    // 1 is ignored; kept so a prebuilt addon of either age works.
    // if-shape, not a ternary: node runs every line [owner 2026-12-18]
    result = result[0];
    if (!IS_BROWSER) {
        result = cModule._jsbatonStealCbuffer(baton.buffer, 0, 1);
    }
    switch (responseType) {
    case "lastvalue":
    case "list":
        result = jsonParseArraybuffer(result);
        break;
    default:
        result = jsonParseArraybuffer(result).map(function (table) {
            let colList = table.shift();
            return table.map(function (row) {
                let dict = {};
                colList.forEach(function (key, ii) {
                    dict[key] = row[ii];
                });
                return dict;
            });
        });
    }
    return result;
}

function dbExecProfile({
    lineLength = 80,
    modeInit
}) {

// This function will profile dbExecAsync.

    let result;
    if (modeInit && !DB_EXEC_PROFILE_MODE) {
        DB_EXEC_PROFILE_MODE = Date.now();
        process.on("exit", function () {
            console.error(dbExecProfile({
                lineLength
            }));
        });
        return;
    }
    result = Object.values(DB_EXEC_PROFILE_DICT);
    result.sort(function (aa, bb) {
        return ((bb.timeElapsed - aa.timeElapsed) || (bb.count - aa.count));
    });
    result = result.slice(0, 20).map(function ({
        count,
        sql,
        timeElapsed
    }, ii) {
        return String(
            `${Number(ii + 1).toFixed(0).padStart(2, " ")}.` +
            ` ${timeElapsed.toFixed(0).padStart(4)}` +
            ` ${count.toFixed(0).padStart(3)}` +
            " " + JSON.stringify(sql)
        ).slice(0, lineLength);
    }).join("\n");
    result = (
        `\ndbExecProfile:\n` +
        ` #  time cnt sql\n` +
        `${result}\n`
    );
    return result;
}

async function dbFileLoadAsync({
    db,
    dbData,
    filename,
    modeNoop,
    modeSave = 0
}) {

// This function will load <filename> to <db>.

    let filename2;
    async function _dbFileLoad() {
        dbData = await dbCallAsync(
            jsbatonCreate("_dbFileLoad"),
            [
                // 0. sqlite3 * pInMemory
                db,
                // 1. char *zFilename
                filename,
                // 2. const int isSave
                modeSave,
                // 3. wasm-only - arraybuffer of raw sqlite-database
                dbData
            ],
            "modeDbFile"
        );
    }
    if (modeNoop) {
        return;
    }
    if (IS_BROWSER) {
        filename = FILENAME_DBTMP;
    }
    assertOrThrow(
        typeof filename === "string" && filename,
        `invalid filename ${filename}`
    );
    db.filename2 = filename;
    // Save to tmpfile and then atomically-rename to actual-filename.
    if (moduleFs && modeSave) {
        filename2 = filename;
        filename = modulePath.join(
            modulePath.dirname(filename),
            `.dbFileSaveAsync.${crypto.randomUUID()}`
        );
        try {
            await _dbFileLoad();
            await moduleFs.promises.rename(filename, filename2);
        } finally {
            await moduleFs.promises.unlink(filename).catch(noop);
        }
    } else {
        await _dbFileLoad();
    }
    return dbData[1];
}

async function dbFileSaveAsync({
    db,
    dbData,
    filename,
    modeNoop
}) {

// This function will save <db> to <filename>.

    return await dbFileLoadAsync({
        db,
        dbData,
        filename,
        modeNoop,
        modeSave: 1
    });
}

async function dbNoopAsync(...argList) {

// This function will do nothing except return <argList>.

    return await dbCallAsync(
        jsbatonCreate("_dbNoop"),
        argList
    );
}

async function dbOpenAsync({
    afterFinalization,
    filename = ":memory:"
}) {

// This function will open and return sqlite-database-connection <db>.

// int sqlite3_open_v2(
//   const char *filename,   /* Database filename (UTF-8) */
//   sqlite3 **ppDb,         /* OUT: SQLite db handle */
//   int flags,              /* Flags */
//   const char *zVfs        /* Name of VFS module to use */
// );
    // r2 2026-12-18: one handle; threadCount and its round-robin pool had
    // no caller. ptrBox is shared with the finalizer, which must not hold db.
    let db = {busy: 0, filename};
    let ptr;
    assertOrThrow(typeof filename === "string", `invalid filename ${filename}`);
    [ptr] = await dbCallAsync(
        jsbatonCreate("_dbOpen"),
        [
            // 0. const char *filename,   Database filename (UTF-8)
            filename,
            // 1. sqlite3 **ppDb,         OUT: SQLite db handle
            undefined,
            // 2. int flags,              Flags
            SQLITE_OPEN_CREATE | SQLITE_OPEN_READWRITE | SQLITE_OPEN_URI,
            // 3. int timeoutBusy
            5000
        ]
    );
    db.ptrBox = [ptr.getBigInt64(JSBATON_OFFSET_ARGV + 0, true)];
    dbFinalizationRegistry.register(db, {afterFinalization, ptr: db.ptrBox});
    if (!IS_BROWSER) {
        // LGBM_DLOPEN, once; r2 2026-12-18: init holds the promise, so a
        // concurrent open waits for the load instead of racing past it
        let libLgbm = (
            `${import.meta.dirname}/sqlmath/lib_lightgbm_` +
            libPlatformArchExt()
        );
        DB_STATE.init ??= moduleFs.promises.access(
            libLgbm
        ).then(async function () {
            await dbExecAsync({
                // bound - a quote in the install path broke the literal
                bindList: [libLgbm],
                db,
                sql: "SELECT LGBM_DLOPEN(?);"
            });
            DB_STATE.lgbm = true;
        // r1 2026-12-18: reject handler covers only a missing lib, so a
        // failing LGBM_DLOPEN surfaces here, as in the python mirror
        }, noop);
        await DB_STATE.init;
    }
    return db;
}

async function dbTableImportAsync({
    db,
    filename,
    headerMissing,
    mode,
    tableName,
    textData
}) {
// This function will create table from imported csv/json/tsv/xlsx <textData>,
// parsed by csvToListofList.
    let colList;
    let rowList;
    let tmp;
    if (filename) {
        textData = await moduleFs.promises.readFile(filename, (
            mode === "xlsx"
            ? undefined
            : "utf8"
        ));
    }
    rowList = csvToListofList({
        csv: textData,
        headerMissing,
        mode
    });
    colList = rowList.shift();
    // normalize colList
    tmp = new Set();
    // Array.from visits holes - an xlsx blank header cell - as "", named _
    colList = Array.from(colList, function (colName = "") {
        let colName2;
        let duplicate = 0;
        colName = String(colName).trim();
        colName = colName.replace((/\W/g), "_");
        colName = colName.replace((/^[^A-Z_a-z]|^$/gm), "_$&");
        while (true) {
            duplicate += 1;
            colName2 = (
                duplicate === 1
                ? colName
                : colName + "_" + duplicate
            );
            if (!tmp.has(colName2.toLowerCase())) {
                tmp.add(colName2.toLowerCase());
                return colName2;
            }
        }
    });
    // create dbtable from rowList
    await dbExecAsync({
        bindList: {
            rowList: JSON.stringify(rowList)
        },
        db,
        // an empty rowList gives the same columns, so no special case
        sql: (
            `CREATE TABLE ${tableName} AS SELECT ` +
            colList.map(function (colName, ii) {
                return "value->>" + ii + " AS \"" + colName + "\"";
            }).join(",") +
            " FROM JSON_EACH($rowList);"
        )
    });
}

function debugInline(...argList) {

// This function will print <argList> to stderr and then return <argList>[0].

    console.error("\n\ndebugInline");
    console.error(...argList);
    console.error("\n");
    return argList[0];
}

async function fsCopyFileUnlessTest(file1, file2, mode) {

// This function will copy <file1> to <file2> unless <npm_config_mode_test> = 1.

    if (npm_config_mode_test && mode !== "force") {
        return;
    }
    await moduleFs.promises.copyFile(file1, file2);
}

async function fsExistsUnlessTest(file, mode) {

// This function will test if <file> exists unless <npm_config_mode_test> = 1.

    if (npm_config_mode_test && mode !== "force") {
        return false;
    }
    try {
        await moduleFs.promises.access(file, moduleFs.promises.constants.F_OK);
        return true;
    } catch (ignore) {
        return false;
    }
}

async function fsReadFileUnlessTest(file, mode, defaultData) {

// This function will read <data> from <file> unless <npm_config_mode_test> = 1.

    if (npm_config_mode_test && mode !== "force") {
        return defaultData;
    }
    return await moduleFs.promises.readFile(
        file,
        mode && mode.replace("force", "utf8")
    );
}

async function fsWriteFileUnlessTest(file, data, mode) {

// This function will write <data> to <file> unless <npm_config_mode_test> = 1.

    if (npm_config_mode_test && mode !== "force") {
        return;
    }
    await moduleFs.promises.writeFile(file, data);
}

function isExternalBuffer(buf) {

// This function will check if <buf> is ArrayBuffer.

    return buf && buf.constructor === ArrayBuffer;
}

function jsbatonCreate(funcname) {

// This function will create buffer <baton>.

    let baton = new DataView(new ArrayBuffer(JSBATON_OFFSET_ALL));
    // init nused; c never reads nallc
    baton.setInt32(4, JSBATON_OFFSET_ALL, true);
    // copy funcname into baton
    new Uint8Array(
        baton.buffer,
        baton.byteOffset + JSBATON_OFFSET_FUNCNAME,
        SIZEOF_FUNCNAME - 1
    ).set(new TextEncoder().encode(funcname));
    return baton;
}

function jsbatonGetInt64(baton, argi) {

// This function will return int64-value from <baton> at <argi>.

    return baton.getBigInt64(JSBATON_OFFSET_ARGV + argi * 8, true);
}

function jsbatonGetString(baton, argi) {

// This function will return string-value from <baton> at <argi>.

    let offset = baton.getInt32(JSBATON_OFFSET_ARGV + argi * 8, true);
    return new TextDecoder().decode(new Uint8Array(
        baton.buffer,
        baton.byteOffset + offset + 1 + 4,
        // remove null-terminator from string
        baton.getInt32(offset + 1, true) - 1
    ));
}

function jsbatonSetValue(baton, argi, val, bufi, referenceList) {

// This function will set <val> to buffer <baton>.

    let nn;
    let nused;
    let tmp;
    let vsize;
    let vtype;
    // 10. 1.boolean
    if (val === 1 || val === 1n) {
        val = true;
    }
    switch (
        val
        ? "1." + typeof(val)
        : "0." + typeof(val)
    ) {
    //  1. 0.bigint
    case "0.bigint":
    //  2. 0.boolean
    case "0.boolean":
    //  4. 0.number
    case "0.number":
        if (Number.isNaN(val)) {
            vtype = SQLITE_DATATYPE_NULL;
            vsize = 0;
            break;
        }
        vtype = SQLITE_DATATYPE_INTEGER_0;
        vsize = 0;
        break;
    //  3. 0.function
    // case "0.function":
    //  5. 0.object
    case "0.object":
    //  7. 0.symbol
    case "0.symbol":
    //  8. 0.undefined
    case "0.undefined":
    // 11. 1.function
    case "1.function":
    // 15. 1.symbol
    case "1.symbol":
    // 16. 1.undefined
    // case "1.undefined":
        vtype = SQLITE_DATATYPE_NULL;
        vsize = 0;
        break;
    //  6. 0.string
    case "0.string":
        vtype = SQLITE_DATATYPE_TEXT_0;
        vsize = 0;
        break;
    //  9. 1.bigint
    case "1.bigint":
        vtype = SQLITE_DATATYPE_INTEGER;
        vsize = 8;
        break;
    // 10. 1.boolean
    case "1.boolean":
        vtype = SQLITE_DATATYPE_INTEGER_1;
        vsize = 0;
        break;
    // 12. 1.number
    case "1.number":
        vtype = SQLITE_DATATYPE_FLOAT;
        vsize = 8;
        break;
    // 14. 1.string
    case "1.string":
        val = new TextEncoder().encode(val);
        vtype = SQLITE_DATATYPE_TEXT;
        vsize = 4 + val.byteLength;
        break;
    // 13. 1.object
    default:
        // 18. 1.externalbuffer
        if (isExternalBuffer(val)) {
            assertOrThrow(
                !IS_BROWSER,
                "external ArrayBuffer cannot be passed directly to wasm"
            );
            vtype = SQLITE_DATATYPE_EXTERNALBUFFER;
            vsize = 4;
            break;
        }
        // 17. 1.buffer
        if (ArrayBuffer.isView(val)) {
            if (val.byteLength === 0) {
                vtype = SQLITE_DATATYPE_NULL;
                vsize = 0;
                break;
            }
            vtype = SQLITE_DATATYPE_BLOB;
            vsize = 4 + val.byteLength;
            break;
        }
        // 13. 1.object
        val = new TextEncoder().encode(
            typeof val.toJSON === "function"
            ? val.toJSON()
            : JSON.stringify(val)
        );
        vtype = SQLITE_DATATYPE_TEXT;
        vsize = 4 + val.byteLength;
    }
    nused = baton.getInt32(4, true);
    nn = nused + 1 + vsize;
    assertOrThrow(
        nn <= 0x7fff_ffff,
        "jsbaton cannot exceed 0x7fff_ffff / 2,147,483,647 bytes"
    );
    // exponentially grow baton as needed
    if (baton.byteLength < nn) {
        tmp = baton;
        baton = new DataView(new ArrayBuffer(
            Math.min(2 ** Math.ceil(Math.log2(nn)), 0x7fff_ffff)
        ));
        // copy old-baton into new-baton
        new Uint8Array(baton.buffer, baton.byteOffset, nused).set(
            new Uint8Array(tmp.buffer, tmp.byteOffset, nused)
        );
    }
    // push vtype - 1-byte
    baton.setUint8(nused, vtype);
    // update nused
    baton.setInt32(4, nused + 1 + vsize, true);
    // handle blob-value
    switch (vtype) {
    case SQLITE_DATATYPE_BLOB:
    case SQLITE_DATATYPE_TEXT:
        // set argv[ii] to blob/text location
        if (argi !== undefined) {
            baton.setInt32(JSBATON_OFFSET_ARGV + argi * 8, nused, true);
        }
        vsize -= 4;
        assertOrThrow(
            0 <= vsize && vsize <= SIZEOF_BLOB_MAX,
            (
                "sqlite-blob byte-length must be within inclusive-range" +
                ` 0 to ${SIZEOF_BLOB_MAX}`
            )
        );
        // push vsize - 4-byte
        baton.setInt32(nused + 1, vsize, true);
        // push SQLITE-BLOB/TEXT - vsize-byte
        new Uint8Array(
            baton.buffer,
            baton.byteOffset + nused + 1 + 4,
            vsize
        ).set(new Uint8Array(val.buffer, val.byteOffset, vsize));
        break;
    case SQLITE_DATATYPE_EXTERNALBUFFER:
        vsize = val.byteLength;
        assertOrThrow(
            0 <= vsize && vsize <= SIZEOF_BLOB_MAX,
            (
                "sqlite-blob byte-length must be within inclusive-range" +
                ` 0 to ${SIZEOF_BLOB_MAX}`
            )
        );
        assertOrThrow(
            bufi[0] < JSBATON_ARGC,
            `cannot pass more than ${JSBATON_ARGC} arraybuffers`
        );
        // push externalbuffer - 4-byte
        baton.setInt32(nused + 1, bufi[0], true);
        // set buffer
        cModule._jsbatonSetArraybuffer(baton.buffer, bufi[0], val);
        // increment bufi
        bufi[0] += 1;
        // add buffer to reference_list to prevent gc during db_call.
        referenceList.push(val);
        break;
    case SQLITE_DATATYPE_FLOAT:
        // push SQLITE-REAL - 8-byte
        baton.setFloat64(nused + 1, val, true);
        break;
    case SQLITE_DATATYPE_INTEGER:
        assertInt64(val);
        // push SQLITE-INTEGER - 8-byte
        baton.setBigInt64(nused + 1, val, true);
        break;
    }
    return baton;
}

function jsonParseArraybuffer(buf) {

// This function will JSON.parse arraybuffer <buf>.

    return JSON.parse(
        (
            IS_BROWSER
            ? new TextDecoder().decode(buf)
            : buf
        ) ||
        "null"
    );
}

function libPlatformArchExt() {
    let libArch = process.arch;
    let libExt = process.platform;
    let libPlatform = process.platform;
    libExt = libExt.replace("darwin", "dylib");
    libExt = libExt.replace("win32", "dll");
    libExt = libExt.replace(libPlatform, "so");
    return `${libPlatform}_${libArch}.${libExt}`;
}

function noop(value) {

// This function will do nothing except return <value>.

    return value;
}

function objectDeepCopyWithKeysSorted(obj) {

// This function will recursively deep-copy <obj> with keys sorted.

    let sorted;
    if (typeof obj !== "object" || !obj) {
        return obj;
    }

// Recursively deep-copy list with child-keys sorted.

    if (Array.isArray(obj)) {
        return obj.map(objectDeepCopyWithKeysSorted);
    }

// Recursively deep-copy obj with keys sorted.

    sorted = Object.create(null);
    Object.keys(obj).sort().forEach(function (key) {
        sorted[key] = objectDeepCopyWithKeysSorted(obj[key]);
    });
    return sorted;
}

async function sqlmathInit() {

// This function will init sqlmath.

    let moduleModule;
    dbFinalizationRegistry = new FinalizationRegistry(function ({
        afterFinalization,
        ptr
    }) {

// This function will auto-close any open sqlite3-db-pointer,
// after its js-wrapper has been garbage-collected.

        dbCallAsync(
            jsbatonCreate("_dbClose"),
            [
                ptr[0]
            ]
        );
        if (afterFinalization) {
            afterFinalization();
        }
    });

// Feature-detect nodejs.

    if (
        typeof process !== "object" ||
        typeof process.versions?.node !== "string" ||
        cModule
    ) {
        return;
    }

// Init nodejs builtin-modules.

    [
        {
            spawn: moduleChildProcessSpawn
        },
        moduleFs,
        modulePath
    ] = await Promise.all([
        import("child_process"),
        import("fs"),
        import("path")
    ]);
    SQLMATH_NODE = `_sqlmath.napi6_${process.platform}_${process.arch}.node`;
    SQLMATH_EXE = (
        `_sqlmath.shell_${process.platform}_${process.arch}` +
        process.platform.replace(
            "win32",
            ".exe"
        ).replace(
            process.platform,
            ""
        )
    );
    cModulePath = import.meta.filename.replace(
        (/\bsqlmath\.mjs$/),
        SQLMATH_NODE
    );

// Import napi c-addon.

    if (!npm_config_mode_setup) {
        moduleModule = await import("module");
        cModule = moduleModule.createRequire(cModulePath)(cModulePath);
    }
    if (npm_config_mode_test) {

// Mock consoleError.

        consoleError = noop;

// Mock moduleChildProcessSpawn.

        moduleChildProcessSpawn = function () {
            return {
                on: function (ignore, resolve) {
                    resolve(0);
                    // chainable once, as .on("error").on("exit") [r7]
                    return {on: noop};
                }
            };
        };
    }
}

function sqlmathWebworkerInit({
    db,
    modeTest
}) {

// This function will init sqlmath web-worker.

// Feature-detect browser.

    let Worker = globalThis.Worker;
    IS_BROWSER = true;
    if (modeTest) {
        Worker = function () {
            return;
        };
    }
    sqlWorker = new Worker("sqlmath_wasm.js");
    sqlWorker.onmessage = function ({
        data
    }) {
        sqlMessageDict[data.id](data);
    };
    if (modeTest) {
        sqlWorker.postMessage = function (data) {
            setTimeout(function () {
                sqlWorker.onmessage({data});
            });
        };
        // test dbCallAsync handling-behavior
        dbCallAsync(
            jsbatonCreate("testTimeElapsed"),
            [
                true
            ]
        );
        // test dbFileLoadAsync handling-behavior
        dbFileLoadAsync({db, filename: "aa"});
        // test jsonParseArraybuffer handling-behavior
        jsonParseArraybuffer(new TextEncoder().encode("0"));
        // revert IS_BROWSER
        IS_BROWSER = undefined;
    }
}

async function uvthreadpoolsizeGet() {

// This function will return how many logical-processors on current-host.
// r1 2026-12-18: was sh + uname + wmic, which newer windows lacks.

    return (await import("os")).availableParallelism();
}

function waitAsync(timeout) {

// This function will wait <timeout> ms.

    // node clamps a NaN or undefined delay to 1 ms
    return new Promise(function (resolve) {
        setTimeout(resolve, timeout * !npm_config_mode_test);
    });
}

// REVIEWED 2026-12-18 r1: init runs once; the 3-state moduleFsInit, its
// resolve list and the repeat-call guards existed only for coverage-hack calls.
// OVERTURNED in part [owner 2026-12-18]: `|| cModule` and one repeat call
// restored, so the browser early-return is covered.
await sqlmathInit();
sqlmathInit(); // coverage-hack

// REVIEWED 2026-12-19 squash review, KEPT: zero-arg IDATEFROM() now errors
// (base read argv[0] unguarded); a failed LGBM_DLOPEN rejects later opens;
// an unterminated csv quote throws; test rows CASTREALORNULL(1e999), COPYBLOB
// dropped, behaviour unchanged.
// REVIEWED 2026-12-18 review loop r8, KEPT: a whole Number other than 0 and 1
// binds REAL (2 -> "2.0" as text) - changing it is a behaviour change plus a
// branch; dbFileLoadAsync of a missing file creates it (betadog_tos cold start
// relies on it); the finalizer's second _dbClose(0n), a no-op;
// csvFromListofList writes object cells as unquoted json (scalars only).
// REVIEWED 2026-12-18 review loop r4, KEPT: dbExecProfile's overlap
// undercount (a fix needs a branch); referenceList across the await (a GC
// use-after-free not reproduced; only sqlmath's tests bind an ArrayBuffer).
// REVIEWED 2026-12-18 review loop r3, KEPT: the arraybuffer BIND path
// (cutting it rebinds an ArrayBuffer as "{}", a behaviour change, owner's
// call); dbFileLoadAsync and dbFileSaveAsync return values (windebt imports
// both); csv trimEnd of trailing blanks (python rstrip mirrors it).
// REVIEWED 2026-12-18 review loop r2, KEPT: jsbatonSetValue's two blob
// asserts (each arm computes vsize its own way); dbTableImportAsync's column
// dedupe loop; filename and headerMissing (test convenience, owner's call);
// dbExecProfile's output shape. CHANGED: csv quote and tab handling, spawn
// asserts exitCode itself, one db handle (threadCount had no caller), the
// dlopen promise is awaited by every open; arraybuffer responseType cut r3.
// REVIEWED 2026-12-18 review loop r1, KEPT: dbCallAsync's entry db.busy
// check (rejects a non-db), its safe-integer assert (clear message past
// 2^53), DB_STATE.lgbm (python's test reads its copy). LEAVE, owner's call:
// the slow-postMessage log and its testTimeElapsed probe.
// REVIEWED 2026-12-18 [owner "Fix 1-7"]: sqlmath's scope is betadog, the
// tests proving sqlmath correct, and windebt-node's minimal imports (grep
// its `from "./sqlmath.mjs"` before cutting an export); sqlmath/__init__.py
// mirrors this api. KEPT for windebt-node: csvToListofList. r3 2026-12-18:
// windebt imports 24 names across 7 files, not a minimal few - grep every
// windebt-node.dev *.mjs before cutting any export.
// CUT: assertNumericalEqual, listOrEmptyList, responseType "lastblob" (js,
// py, c), 29 LGBM_ and SQLITE_OPEN_ consts, 5 internal-only exports; c sql
// funcs lgbm_dataset*, lgbm_predictforfile, lgbm_trainfromfile,
// lgbm_trainfromdataset, normalizewith*, sqrtwithsign, squaredwithsign.
// KEPT for value round-trip tests: dbNoopAsync, jsbatonGetString,
// jsbatonGetInt64, sql copyblob, doublearray_jsonfrom, doublearray_jsonto,
// throwerror. KEPT for betadog: sqlmath_browser.mjs and wasm, the viewer of
// .tradebot_public.sqlite. LEAVE AS IS, owner's call: the sqlmath shell exe.
export {
    LGBM_PREDICT_NORMAL,
    SQLMATH_EXE,
    assertErrorThrownAsync,
    assertJsonEqual,
    assertOrThrow,
    childProcessSpawn2,
    ciBuildExt,
    csvFromListofList,
    csvToListofList,
    dbCloseAsync,
    dbExecAndReturnLastRow,
    dbExecAndReturnLastTable,
    dbExecAndReturnLastValue,
    dbExecAsync,
    dbExecProfile,
    dbFileLoadAsync,
    dbFileSaveAsync,
    dbNoopAsync,
    dbOpenAsync,
    dbTableImportAsync,
    debugInline,
    fsCopyFileUnlessTest,
    fsExistsUnlessTest,
    fsReadFileUnlessTest,
    fsWriteFileUnlessTest,
    jsbatonGetInt64,
    jsbatonGetString,
    noop,
    objectDeepCopyWithKeysSorted,
    sqlmathWebworkerInit,
    uvthreadpoolsizeGet,
    version,
    waitAsync
};
