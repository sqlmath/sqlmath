# Copyright (c) 2021 Kai Zhu
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.


"""sqlmath.py."""

__version__ = "2026.12.30"
__version_info__ = ("2026", "12", "30")

import csv
import io
import json
import math
import pathlib
import platform
import re
import struct
import sys
import weakref

from . import _sqlmath

# node's csv parser has no field limit; python's is 131072. Not
# sys.maxsize, which overflows a C long on win64.
csv.field_size_limit(0x7fff_ffff)

DB_STATE = {
    "init": None,
    "lgbm": None,
}


JSBATON_ARGC = 8
JSBATON_OFFSET_ALL = 512
JSBATON_OFFSET_ARGV = 128
JSBATON_OFFSET_FUNCNAME = 8
SIZEOF_BLOB_MAX = 1_000_000_000
SQLITE_DATATYPE_BLOB = 0x04
SQLITE_DATATYPE_EXTERNALBUFFER = 0x71
SQLITE_DATATYPE_FLOAT = 0x02
SQLITE_DATATYPE_INTEGER = 0x01
SQLITE_DATATYPE_INTEGER_0 = 0x00
SQLITE_DATATYPE_INTEGER_1 = 0x21
SQLITE_DATATYPE_NULL = 0x05
SQLITE_DATATYPE_TEXT = 0x03
SQLITE_DATATYPE_TEXT_0 = 0x13


LGBM_PREDICT_NORMAL = 0         # Normal prediction w/ transform (if needed)
SQLITE_OPEN_CREATE = 0x00000004         # Ok for sqlite3_open_v2()
SQLITE_OPEN_READWRITE = 0x00000002      # Ok for sqlite3_open_v2()
SQLITE_OPEN_URI = 0x00000040            # Ok for sqlite3_open_v2()


INFINITY = float("inf")
NAN = float("nan")


# REVIEWED 2026-12-18 review loop r12, LEAVE: a lone surrogate in a str bind
# raises (node stores U+FFFD; no branch-free exact match); jsbaton_set_value's
# duplicate arms (r1 KEPT).
# REVIEWED 2026-12-18 review loop r10, KEPT: debuginline (python twin of
# node's debugInline); db_open's inline int64 read, as node does it.
# REVIEWED 2026-12-18 review loop r8, LEAVE: no "lastvalue" response_type
# (node-only, r1); int binds INTEGER where a node number binds REAL; db_call
# returns [baton] only; no "(from <file>)" error suffix; db_file_save writes
# in place.
# REVIEWED 2026-12-18 review loop r7, LEAVE: json whole-number floats (2.0)
# store REAL here, INTEGER in node (JSON.parse); json rows mixing objects and
# arrays raise here (node reads an array's keys "0", "1"), and so does a dict
# of scalars [r9]. No branch-free fix.
# REVIEWED 2026-12-18 review loop r6, LEAVE: json rows given as strings
# (node splits them by character via Object.keys; python raises - no caller);
# js trim vs str.strip on control characters at the text edges.
# REVIEWED 2026-12-18 review loop r5, KEPT: build_wheel's in-memory
# __version__ after build_ext rewrites it (first build after a bump only).
# REVIEWED 2026-12-18 review loop r3, KEPT: setup.py's second cdefine
# match and communicate() plumbing (build path, low value).
# REVIEWED 2026-12-18 review loop r2, LEAVE: NaN in assert_json_equal;
# SqlmathDb.filename; r3: json-mode header str() and integer-key order
# differ from node (no branch-free fix); r4: strict csv vs node on a stray
# quote mid-field (matching needs node's regex loop). CHANGED: strict csv,
# ascii column names, tsv lines as node's, None-not-[] rowid_list, "i" string
# offsets, CTAS always.
# REVIEWED 2026-12-18 review loop r1, KEPT: jsbaton_set_value's match
# arms (mirror node's 31 cases), INFINITY, NAN, __version_info__. LEAVE:
# node-only api (dbExecProfile, csvFromListofList, fs*UnlessTest, ...);
# porting adds code test.py alone would call.
class SqlmathDb:
    """Sqlmath database class; mirrors node's db object."""

    filename = ""
    ptr = 0


class SqlmathError(Exception):
    """Sqlmath error."""


def assert_error_thrown(func, regexp):
    """This function will assert calling <func> throws an error."""
    err = None
    try:
        func()
    except Exception as err_caught: # noqa: BLE001
        err = err_caught
    assert_or_throw(err, "No error thrown.")
    assert_or_throw(not regexp or re.search(regexp, str(err)), err)


def assert_int64(val):
    """This function will assert <val> is within c99-signed-long-long."""
    assert_or_throw(
        -9_223_372_036_854_775_808 <= val <= 9_223_372_036_854_775_807, # noqa: PLR2004
        (
            f"integer {val} outside signed-64-bit inclusive-range"
            " -9,223,372,036,854,775,808 to 9,223,372,036,854,775,807"
        ),
    )


def assert_json_equal(aa, bb, message=None):
    """This function will assert json.dumps(<aa>) == json.dumps(<bb>)."""
    aa = json.dumps(objectdeepcopywithkeyssorted(aa), indent=1)
    bb = json.dumps(objectdeepcopywithkeyssorted(bb), indent=1)
    if aa != bb:
        raise SqlmathError(
            f"\n{aa}\n!==\n{bb}"
            + (
                " - " + message
                if isinstance(message, str)
                else " - " + json.dumps(message, default=str)
                if message
                else ""
            ),
        )


def assert_or_throw(condition, message):
    """This function will throw <message> if <condition> is falsy."""
    if not condition:
        raise (
            SqlmathError(str(message)[:2048])
            if not message or isinstance(message, str)
            else message
        )


def csv_to_list_of_list(csv_text):
    """This function will convert <csv>-text to json list-of-list."""
    # strict - an unterminated quote raises, as node's does [r2 2026-12-18]
    # r3 2026-12-18, as node: a blank line is [""], and newline=None folds a
    # quoted \r\n to \n
    return [
        row or [""]
        for row in csv.reader(
            # + "\n", as node - "" is then [[""]], not []
            io.StringIO(csv_text.rstrip() + "\n", newline=None), strict=True,
        )
    ]


def db_call(baton, arglist):
    """This function will call c-function dbXxx(), return [<baton>]."""
    assert_or_throw(
        len(arglist) <= JSBATON_ARGC,
        f"db_call - len(arglist) must be at most {JSBATON_ARGC}",
    )
    # serialize js-value to c-value
    for argi, val0 in enumerate(arglist):
        val = 0 if val0 is None else val0
        if isinstance(val, (float, int)):
            # int(inf) and int(nan) raise "cannot convert float ... integer"
            assert_or_throw(
                int(val) == val,
                f"db_call - float {val} is not an integer",
            )
            assert_int64(int(val))
            # ctype-q = long-long
            struct.pack_into(
                "q", baton, JSBATON_OFFSET_ARGV + argi * 8, int(val),
            )
            continue
        if isinstance(val, str):
            # append null-terminator; c stops at the first
            baton = jsbaton_set_value(baton, argi, val + "\u0000", None, None)
            continue
        msg = f'db_call - invalid arg-type "{type(val)}"'
        raise SqlmathError(msg)
    _sqlmath.pydbCall(baton)
    return [baton]


def db_close(db):
    """This function will close sqlite-database-connection <db>."""
    # weakref.finalize runs once, so a repeat close is a no-op
    db.ptr = 0
    db.finalize()


def db_exec(
    bind_list=(),
    db=None,
    response_type=None,
    sql=None,
):
    """This function will exec <sql> in <db> and return <result>."""
    assert_or_throw(db.ptr, "db_exec - db is closed")
    baton = jsbaton_create("_dbExec")
    bind_by_key = callable(getattr(bind_list, "items", None))
    bufi = [0]
    externalbuffer_list = []
    # one loop, as node [r10 2026-12-18]
    for key, val in (
        bind_list.items() if bind_by_key else enumerate(bind_list)
    ):
        if bind_by_key:
            baton = jsbaton_set_value(baton, None, f":{key}\u0000", None, None)
        baton = jsbaton_set_value(baton, None, val, bufi, externalbuffer_list)
    # bugfix - Re-assign baton, in-case it was resized.
    [baton] = db_call(
        baton,
        [
            # 0. db
            db.ptr,
            # 1. sql
            str(sql) + "\n;\nPRAGMA noop",
            # 2. len(bind_list)
            len(bind_list),
            # 3. bind_by_key
            bind_by_key,
            # 4. response_type
            0,
        ],
    )
    result = json.loads(_sqlmath.pybatonStealCbuffer(baton, 0, 1))
    if response_type == "list":
        return result
    # on a duplicate column name the last wins, as in node
    return [
        [dict(zip(table[0], row, strict=True)) for row in table[1:]]
        for table in result
    ]


def db_file_load(
    db=None,
    filename=None,
    mode_save=0,
):
    """This function will load <filename> to <db>."""
    assert_or_throw(
        isinstance(filename, str) and filename,
        f"invalid filename {filename}",
    )
    assert_or_throw(db.ptr, "db_file_load - db is closed")
    db_call(
        jsbaton_create("_dbFileLoad"),
        [
            # 0. sqlite3 * pInMemory
            db.ptr,
            # 1. char *zFilename
            filename,
            # 2. const int isSave
            mode_save,
        ],
    )


def db_file_save(
    db=None,
    filename=None,
):
    """This function will save <db> to <filename>."""
    return db_file_load(
        db=db,
        filename=filename,
        mode_save=1,
    )


def db_noop(*arglist):
    """This function will do nothing except return <arglist>."""
    return db_call(jsbaton_create("_dbNoop"), arglist)


def db_open(filename=":memory:"):
    """
    This function will open and return sqlite-database-connection <db>.

    int sqlite3_open_v2(
        const char *filename,   /* Database filename (UTF-8) */
        sqlite3 **ppDb,         /* OUT: SQLite db handle */
        int flags,              /* Flags */
        const char *zVfs        /* Name of VFS module to use */
    )
    """
    assert_or_throw(isinstance(filename, str), f"invalid filename {filename}")
    ptr = db_call(
        jsbaton_create("_dbOpen"),
        [
            # 0. const char *filename,   Database filename (UTF-8)
            filename,
            # 1. sqlite3 **ppDb,         OUT: SQLite db handle
            None,
            # 2. int flags,              Flags
            SQLITE_OPEN_CREATE | SQLITE_OPEN_READWRITE | SQLITE_OPEN_URI,
            # 3. int timeout_busy
            5000,
        ],
    )[0]
    # ctype-q = long-long
    ptr = struct.unpack_from("q", ptr, JSBATON_OFFSET_ARGV + 0)[0]
    db = SqlmathDb()
    db.filename = filename
    db.ptr = ptr
    # Finalizer must not reference db, or db is never collected.
    db.finalize = weakref.finalize(
        db,
        db_call,
        jsbaton_create("_dbClose"),
        [ptr, filename],
    )
    if not DB_STATE["init"]:
        # LGBM_DLOPEN; init set after, so a failing dlopen raises on every
        # open, as node's awaited promise does [r3 2026-12-18]
        lib_lgbm = f"lib_lightgbm_{lib_platform_arch_ext()}"
        lib_lgbm = pathlib.Path(__file__).resolve().parent / lib_lgbm
        if lib_lgbm.exists():
            # bound, as node - a quote in the path broke the literal
            db_exec(
                bind_list=[str(lib_lgbm)],
                db=db,
                sql="SELECT LGBM_DLOPEN(?);",
            )
            DB_STATE["lgbm"] = True
        DB_STATE["init"] = True
    return db


def db_table_import( # noqa: PLR0917
    db=None,
    filename=None,
    header_missing=None,
    mode=None,
    table_name=None,
    text_data=None,
):
    """This function will create table from imported csv/json <textData>."""
    if mode == "xlsx":
        msg = "xlsx is node and browser only"
        raise NotImplementedError(msg)
    # None, not [] - a json "{}" still gets a rowid column, as in node
    rowid_list = None
    if filename:
        # replace, as node's readFile - a bad byte raised
        text_data = pathlib.Path(filename).read_text(
            encoding="utf-8", errors="replace",
        )
    if mode == "csv":
        row_list = csv_to_list_of_list(text_data)
    elif mode == "tsv":
        row_list = [
            # node's /.+/g - skip blank lines, split only on \n and \r
            line.split("\t")
            for line in re.findall(r"[^\n\r]+", text_data)
        ]
    # elif mode == "json":
    else:
        row_list = json.loads(text_data)
    # Normalize row_list if it's a dictionary
    if isinstance(row_list, dict):
        rowid_list = list(row_list.keys())
        row_list = list(row_list.values())
    if not isinstance(row_list, list):
        row_list = []
    # Handle header_missing
    # py r3 2026-12-18: restored - without it json object rows got a
    # header of NULL columns; py r2 had cut it as an extra branch
    if header_missing and row_list and isinstance(row_list[0], list):
        header = [str(i + 1) for i in range(len(row_list[0]))]
        row_list.insert(0, header)
    # Normalize empty data
    if not row_list:
        row_list = [["undefined"]]
    # Normalize objects to lists if necessary
    if not isinstance(row_list[0], list):
        # unique keys across all objects, in order; first row is headers
        col_list = list(dict.fromkeys(key for obj in row_list for key in obj))
        row_list = [
            col_list,
            *([obj.get(key) for key in col_list] for obj in row_list),
        ]
    # Extract col_list from first row
    col_list = row_list.pop(0)
    # Preserve rowid if it existed from a dict import
    if rowid_list is not None:
        # align from the end, as node [r6 2026-12-18]
        rowid_list = rowid_list[-len(row_list):]
        col_list.insert(0, "rowid")
        for i in range(len(row_list)):
            row_list[i].insert(0, rowid_list[i])
    # Normalize column names (regex sanitization)
    seen_cols = set()
    final_cols = []
    for col_name in col_list:
        # node's trim() also strips a bom, mixed in with whitespace too
        clean_name = str(col_name).replace("\ufeff", " ").strip()
        # ascii, as js /\W/ is; prefix "_" unless it starts with [A-Z_a-z]
        clean_name = re.sub(r"\W", "_", clean_name, flags=re.ASCII)
        clean_name = re.sub(r"^(?![A-Z_a-z])", "_", clean_name)
        # Handle duplicates
        suffix = 1
        candidate = clean_name
        while candidate.lower() in seen_cols:
            suffix += 1
            candidate = f"{clean_name}_{suffix}"
        seen_cols.add(candidate.lower())
        final_cols.append(candidate)
    # create dbtable from rowList
    db_exec(
        bind_list={
            # ascii-escaped on purpose - sqlite decodes \u, and raw text raised
            # on a lone surrogate node imports [r12 2026-12-18]
            "row_list": json.dumps(row_list),
        },
        db=db,
        # an empty row_list gives the same columns, so no special case
        sql=(
            f"CREATE TABLE {table_name} AS SELECT "
            + ",".join(
                [
                    f'value->>{ii} AS "{col}"'
                    for ii, col in enumerate(final_cols)
                ],
            )
            + " FROM JSON_EACH($row_list);"
        ),
    )


def debuginline(*argv):
    """This function will print <argv> to stderr and then return <argv>[0]."""
    arg0 = argv[0] if argv else None
    print("\n\ndebuginline", file=sys.stderr)
    print(*argv, file=sys.stderr)
    print("\n", file=sys.stderr)
    return arg0


def jsbaton_create(funcname):
    """This function will create buffer <baton>."""
    baton = memoryview(_sqlmath.PyBaton(JSBATON_OFFSET_ALL))
    # init nused; c never reads nallc
    struct.pack_into("i", baton, 4, JSBATON_OFFSET_ALL) # ctype-i = int
    # copy funcname into baton
    funcname = bytes(funcname, "utf-8")
    baton[
        JSBATON_OFFSET_FUNCNAME: JSBATON_OFFSET_FUNCNAME + len(funcname)
    ] = funcname
    return baton


def jsbaton_get_int64(baton, argi):
    """This function will return int64-value from <baton> at <argi>."""
    # ctype-q = long-long
    return struct.unpack_from("q", baton, JSBATON_OFFSET_ARGV + argi * 8)[0]


def jsbaton_get_string(baton, argi):
    """This function will return string-value from <baton> at <argi>."""
    # "i", as node's getInt32 - it was written as an int
    offset = struct.unpack_from("i", baton, JSBATON_OFFSET_ARGV + argi * 8)[0]
    return str(
        baton[
            offset + 1 + 4:
            # remove null-terminator from string
            # ctype-i = int
            offset + 1 + 4 + struct.unpack_from("i", baton, offset + 1)[0] - 1
        ],
        "utf-8",
    )


def jsbaton_set_value(baton, argi, val, bufi, reference_list):
    """This function will push <val> to buffer <baton>."""
    # 17. 1.bool
    if val == 1:
        val = True
    match ("1." if val else "0.") + type(val).__name__:
        #  1. 0.NoneType
        case "0.NoneType":
            vtype = SQLITE_DATATYPE_NULL
            vsize = 0
        #  2. 0.bool
        case "0.bool":
            vtype = SQLITE_DATATYPE_INTEGER_0
            vsize = 0
        #  3. 0.bytearray
        case "0.bytearray":
            vtype = SQLITE_DATATYPE_NULL
            vsize = 0
        #  4. 0.bytes
        case "0.bytes":
            vtype = SQLITE_DATATYPE_NULL
            vsize = 0
        #  5. 0.complex
        #  6. 0.dict
        #  7. 0.float
        case "0.float":
            vtype = SQLITE_DATATYPE_INTEGER_0
            vsize = 0
        #  8. 0.frozenset
        #  9. 0.int
        case "0.int":
            vtype = SQLITE_DATATYPE_INTEGER_0
            vsize = 0
        # 10. 0.list
        # 11. 0.memoryview
        case "0.memoryview":
            vtype = SQLITE_DATATYPE_NULL
            vsize = 0
        # 12. 0.range
        # 13. 0.set
        # 14. 0.str
        case "0.str":
            vtype = SQLITE_DATATYPE_TEXT_0
            vsize = 0
        # 15. 0.tuple
        # 16. 1.NoneType
        # 17. 1.bool
        case "1.bool":
            vtype = SQLITE_DATATYPE_INTEGER_1
            vsize = 0
        # 18. 1.bytearray
        case "1.bytearray":
            vtype = SQLITE_DATATYPE_BLOB
            vsize = 4 + len(val)
        # 19. 1.bytes
        case "1.bytes":
            vtype = SQLITE_DATATYPE_BLOB
            vsize = 4 + len(val)
        # 20. 1.complex
        # 21. 1.dict
        # 22. 1.float
        case "1.float":
            # sqlite3_bind_double binds NaN as NULL already
            vtype = SQLITE_DATATYPE_FLOAT
            vsize = 8
        # 23. 1.frozenset
        # 24. 1.int
        case "1.int":
            vtype = SQLITE_DATATYPE_INTEGER
            vsize = 8
        # 25. 1.list
        # 26. 1.memoryview
        case "1.memoryview":
            vtype = SQLITE_DATATYPE_EXTERNALBUFFER
            vsize = 4
        # 27. 1.range
        # 28. 1.set
        # 29. 1.str
        case "1.str":
            val = bytes(val, "utf-8")
            vtype = SQLITE_DATATYPE_TEXT
            vsize = 4 + len(val)
        # 30. 1.tuple
        # 31. json
        case _:
            # compact raw utf-8, as node's JSON.stringify [r11 2026-12-18];
            # nan and +-inf nested become null, as node [py r4 2026-12-18].
            # KEPT [py r5]: same values, but a whole float stays 1.0 (sqlite
            # real), node writes 1 (integer), and 1.5e-07 for 1.5e-7 [py r10];
            # matching it adds a branch.
            val = bytes(
                json.dumps(
                    json.loads(json.dumps(val), parse_constant=lambda _: None),
                    ensure_ascii=False,
                    separators=",:",
                ),
                "utf-8",
            )
            vtype = SQLITE_DATATYPE_TEXT
            vsize = 4 + len(val)
    nused = struct.unpack_from("i", baton, 4)[0] # ctype-i = int
    nn = nused + 1 + vsize
    assert_or_throw(
        nn <= 0x7fff_ffff, # noqa: PLR2004
        "jsbaton cannot exceed 0x7fff_ffff / 2,147,483,647 bytes",
    )
    # exponentially grow baton as needed
    if len(baton) < nn:
        tmp = baton
        baton = memoryview(_sqlmath.PyBaton(
            min(2 ** math.ceil(math.log2(nn)), 0x7fff_ffff),
        ))
        # copy old-baton into new-baton
        baton[:len(tmp)] = tmp
    # push vtype - 1-byte
    struct.pack_into("b", baton, nused, vtype) # ctype-b = signed-char
    # update nused
    struct.pack_into("i", baton, 4, nused + 1 + vsize) # ctype-i = int
    # handle blob-value
    if vtype in (SQLITE_DATATYPE_BLOB, SQLITE_DATATYPE_TEXT):
        # set argv[ii] to blob/text location
        if argi is not None:
            # ctype-i = int
            struct.pack_into("i", baton, JSBATON_OFFSET_ARGV + argi * 8, nused)
        vsize -= 4
        assert_or_throw(
            0 <= vsize <= SIZEOF_BLOB_MAX,
            (
                "sqlite-blob byte-length must be within inclusive-range"
                f" 0 to {SIZEOF_BLOB_MAX}"
            ),
        )
        # push vsize - 4-byte
        struct.pack_into("i", baton, nused + 1, vsize) # ctype-i = int
        # push SQLITE-BLOB/TEXT - vsize-byte
        baton[nused + 1 + 4:nused + 1 + 4 + vsize] = val
    elif vtype == SQLITE_DATATYPE_EXTERNALBUFFER:
        # nbytes - len counts elements of a wide-format memoryview
        vsize = val.nbytes
        assert_or_throw(
            0 <= vsize <= SIZEOF_BLOB_MAX,
            (
                "sqlite-blob byte-length must be within inclusive-range"
                f" 0 to {SIZEOF_BLOB_MAX}"
            ),
        )
        assert_or_throw(
            bufi[0] < JSBATON_ARGC,
            f"cannot pass more than {JSBATON_ARGC} arraybuffers",
        )
        # push externalbuffer - 4-byte
        struct.pack_into("i", baton, nused + 1, bufi[0]) # ctype-i = int
        # set buffer
        _sqlmath.pybatonSetMemoryview(baton, bufi[0], val)
        # increment bufi
        bufi[0] += 1
        # add buffer to reference_list to prevent gc during db_call.
        reference_list.append(val)
    elif vtype == SQLITE_DATATYPE_FLOAT:
        # push SQLITE-REAL - 8-byte
        struct.pack_into("d", baton, nused + 1, val) # ctype-d = double
    elif vtype == SQLITE_DATATYPE_INTEGER:
        assert_int64(val)
        # push SQLITE-INTEGER - 8-byte
        struct.pack_into("q", baton, nused + 1, val) # ctype-q = long-long
    return baton


def noop(val=None):
    """This function will do nothing except return <val>."""
    return val


def lib_platform_arch_ext():
    """This function will return f"{platform}_{arch}.{extension}"."""
    lib_arch = (
        platform.machine()
        .lower()
        .replace("aarch64", "arm64")
        .replace("amd64", "x64")
        .replace("x86_64", "x64")
    )
    lib_ext = {"darwin": "dylib", "win32": "dll"}.get(sys.platform, "so")
    return f"{sys.platform}_{lib_arch}.{lib_ext}"


def objectdeepcopywithkeyssorted(obj):
    """This function will recursively deep-copy <obj> with keys sorted."""
    # r1 2026-12-18: list arm was unreachable, dict values were not recursed.
    # py r7 2026-12-18: float arm cut - it made 0.0 equal 0, so int-as-real
    # bind mutants passed test_db_bind; stricter than node, which has no 1.0
    if isinstance(obj, (list, tuple)):
        return [objectdeepcopywithkeyssorted(elem) for elem in obj]
    if isinstance(obj, dict):
        return {
            str(key): objectdeepcopywithkeyssorted(obj[key])
            for key in sorted(obj, key=str)
        }
    return obj
